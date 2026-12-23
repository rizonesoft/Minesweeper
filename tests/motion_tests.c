#include "harness.h"
#include "../src/motion.h"
#include <impossible/appearance.h>
#include <impossible/thread.h>

/* Memory that is given out until a number of times has passed. */
#undef im_alloc
IM_MEMORY void *im_alloc(size_t bytes);
static int allocations = -1; /* no limit */
void *test_alloc(size_t bytes) {
    if (!allocations) return NULL;
    if (allocations > 0) allocations--;
    return im_alloc(bytes);
}

/* The look that Windows has. */
static im_appearance windows_look;
bool test_appearance(const im_window *w, im_appearance *out) {
    (void)w;
    *out = windows_look;
    return true;
}
static im_appearance look(int kind) {
    if (kind == 2) return contrast();
    im_appearance a;
    im_appearance_defaults(&a);
    a.palette.theme = kind ? IM_LIGHT : IM_DARK;
    return a;
}

/* A board with a square that is open in the lower left corner and one in the
   lower right that only its own move opens. Mines lie around both, in a row
   across a hard board, and from the first square on. */
static int wide, all;
static Shape form;
static uint8_t map[960];
static int lay(int level, Shape shape, bool practice, bool animated) {
    static Game made;
    memset(&made,0,sizeof made);
    memset(map,0,sizeof map);
    Level size = board_level((Difficulty)level);
    wide = size.width;
    all = size.width*size.height;
    form = shape;
    int around[8], left = size.mines;
    for (int corner = 0; corner < 2; corner++)
        for (int n = neighbours(shape,wide,all,corner ? all-1 : all-wide,around); n--;) { map[around[n]] = 1; left--; }
    if (level == HARD) for (int x = 0; x < wide; x++) { map[8*wide+x] = 1; left--; }
    for (int i = 0; left; i++) if (!map[i]) { map[i] = 1; left--; }
    made.settings = (Settings){.theme=0,.questions=1,.timer=1,.animations=animated};
    CHECK(fixture_start(&made,size,level,shape,practice,map,all) && game_move(&made,all-wide,OPEN,ms));
    length = game_encode(&made,ms,disk,sizeof disk);
    CHECK(length && !start_with(0) && view_pause(v,false) && g->board.state == PLAYING);
    return 0;
}

static int wider; /* the width that the player has dragged it to */
static int paint(void) {
    im_canvas c = {.full_redraw=true,.pixels=pixels,.scale=scale,.width=(int)((wider ? wider : v->width)*scale),.height=(int)((v->height-32)*scale)};
    row_length = c.width;
    CHECK(c.width <= WIDE && c.height <= TALL);
    next_frame = 0;
    view_paint(&window,&c);
    CHECK(!v->failed);
    return 0;
}

static void centre(int i, im_fixed *x, im_fixed *y) {
    im_rect r = tile_box(v,i,IM_ONE,0);
    *x = (r.left+r.right)/2;
    *y = (r.top+r.bottom)/2;
}
/* The frame while the move is still held down, on request. */
static uint32_t old_frame[WIDE*TALL], rest[WIDE*TALL];
static bool snap, sunk[960]; /* what is held down looks open already */
static void held(void) {
    for (int i = 0; i < all; i++) sunk[i] = play_pressed(v,i);
    if (!snap || paint()) return;
    memcpy(old_frame,pixels,sizeof pixels);
    snap = false;
}
static void push_key(int k) { key(k,true); held(); key(k,false); }
static void play(int device, int i) {
    im_fixed x, y;
    centre(i,&x,&y);
    if (device < KEYS) {
        send(device,true,x,y);
        held();
        send(device,false,x,y);
    } else {
        v->focus = GRID;
        v->tile_focus = i;
        push_key(SPACE);
    }
}
static void flag(int i) {
    v->focus = GRID;
    v->tile_focus = i;
    press('F');
}

/* The moves that the parts play. */
enum { ONE, MOST, NUMBER, HIT_MINE, WRONG_NUMBER, WIN, MOVES };
/* The first number of two mines or more that has a free square beside it. */
static int crowded(void) {
    for (int i = 0; i < all; i++) {
        int around[8], n = neighbours(form,wide,all,i,around), mines = 0;
        for (int j = 0; j < n; j++) mines += map[around[j]];
        if (!map[i] && mines > 1 && mines < n) return i;
    }
    return 0;
}
static int origin_of(int move) {
    return move == ONE ? all-1 : move == MOST ? all-wide-wide/2 : move == NUMBER || move == WRONG_NUMBER ? crowded() : move == HIT_MINE ? 0 : all-1;
}
/* All that comes before the move itself. */
static int prepare(int move) {
    int at = origin_of(move);
    if (move == WIN) {
        for (int i = 0; i < all-1; i++) if (!map[i] && !g->cells[i].open) play(KEYS,i);
        CHECK(!g->cells[at].open);
    }
    if (move == NUMBER || move == WRONG_NUMBER) {
        play(KEYS,at);
        int around[8], n = neighbours(form,wide,all,at,around), mines = 0, free = -1;
        CHECK(g->cells[at].open && g->cells[at].number > 1);
        for (int i = 0; i < n; i++) {
            if (!map[around[i]]) free = around[i];
            else if (move == NUMBER || mines++) flag(around[i]);
        }
        if (move == WRONG_NUMBER) flag(free);
    }
    ms += 1000;
    return paint();
}
static void go(int move, int device) {
    int at = origin_of(move);
    if (move != NUMBER && move != WRONG_NUMBER) play(device,at);
    else if (device == KEYS) {
        v->focus = GRID;
        v->tile_focus = at;
        push_key(ENTER);
    } else {
        im_fixed x, y;
        centre(at,&x,&y);
        im_event e = contact(MOUSE,true,x,y);
        e.mouse_button = IM_MOUSE_BUTTON_MIDDLE;
        e.mouse_buttons = IM_MOUSE_BUTTON_MASK_MIDDLE;
        window.event(&window,&e);
        held();
        e.kind = IM_POINTER_UP;
        e.mouse_buttons = 0;
        window.event(&window,&e);
    }
}

static Face looked[960];
static void remember(void) { for (int i = 0; i < all; i++) looked[i] = board_face(&g->board,i); }

/* Whether t is within 1 of `part` times way/whole, but for a ten thousandth
   that the places lose when they are divided. */
static bool about(int64_t t, int64_t part, int64_t way, int64_t whole) {
    int64_t exact = way*part, loss = whole*part/10000;
    return (t-1)*whole <= exact+loss && exact-loss <= (t+1)*whole;
}
static int64_t apart(int i, int j) {
    im_fixed x, y, a, b;
    centre(i,&x,&y);
    centre(j,&a,&b);
    int64_t dx = (x-a)/64, dy = (y-b)/64, square = dx*dx+dy*dy, low = 0, high = 1<<24; /* 1024 to a pixel */
    while (high-low > 1) {
        int64_t middle = (low+high)/2;
        if (middle*middle <= square) low = middle;
        else high = middle;
    }
    return low;
}
/* A square is one frame of 16 ms into its fade when it begins. */
static int due_share(int64_t gone, int64_t fade) {
    return gone < 0 ? 0 : gone >= fade ? 256 : (int)((gone+16)*256/(fade+16));
}
static int turns(const int16_t *from, int count, int number) {
    static int64_t far[960];
    int64_t farthest = 0, nearest = INT64_MAX;
    bool over = g->board.state >= CLEARED;
    int changed = 0;
    for (int i = 0; i < all; i++) {
        if (board_face(&g->board,i) == looked[i]) continue;
        changed++;
        far[i] = INT64_MAX;
        for (int j = 0; j < count; j++) {
            int64_t d = apart(i,from[j]);
            if (d < far[i]) far[i] = d;
        }
        if (far[i] > farthest) farthest = far[i];
        bool empty = board_face(&g->board,i) == DIGIT && !g->cells[i].number;
        if (!(empty && sunk[i]) && far[i] < nearest) nearest = far[i]; /* the first that shows something new */
    }
    if (nearest > farthest) nearest = 0;
    farthest -= nearest;
    CASE(changed > 0 && v->motion.length,number,all,(int)form,changed);
    int64_t size = (int64_t)36*1024;
    bool shorter = over || farthest*18 > size*150;
    uint32_t last = 0;
    for (int i = 0; i < all; i++) {
        uint32_t t = v->motion.turn[i];
        if (board_face(&g->board,i) == looked[i]) { CASE(t == UINT16_MAX && motion_share(v,i) == MOVED,number,i,(int)t,0); continue; }
        far[i] = far[i] > nearest ? far[i]-nearest : 0;
        if (!farthest) CHECK(!t);
        else if (shorter) CASE(about(t,over ? 400 : 150,far[i],farthest),number,i,(int)t,over);
        else CASE(about(t,18,far[i],size),number,i,(int)t,0);
        if (t > last) last = t;
    }
    CASE(v->motion.fade == (over ? 200u : 100u) && v->motion.length == last+v->motion.fade && last <= (over ? 400u : 150u),number,(int)last,(int)v->motion.length,over);
    if (over && farthest) CHECK(last == 400);
    return 0;
}
/* From the start to the end by the clock, and the share of each fade at each time. */
static int run_out(int number) {
    int64_t start = ms;
    uint32_t length = v->motion.length, fade = v->motion.fade;
    static uint16_t turn[960];
    memcpy(turn,v->motion.turn,sizeof turn);
    for (int64_t at = 0; at < length; at += 16) {
        ms = start+at;
        CHECK(!paint());
        uint32_t due = length-at < 16 ? (uint32_t)(length-at) : 16;
        if (g->board.state == PLAYING && 1000-board_elapsed(&g->board,ms)%1000 < due) due = (uint32_t)(1000-board_elapsed(&g->board,ms)%1000);
        CASE(next_frame == due,number,(int)at,(int)next_frame,(int)due);
        for (int i = 0; i < all; i++) if (turn[i] != UINT16_MAX) {
            int64_t gone = at-turn[i];
            int share = due_share(gone,fade);
            CASE(motion_share(v,i) == share,number,(int)at,i,motion_share(v,i));
        }
    }
    ms = start+length-10;
    CHECK(!paint() && v->motion.length);
    ms = start+length;
    CHECK(!paint() && !v->motion.length);
    CASE(!next_frame || next_frame == 1000-board_elapsed(&g->board,ms)%1000,number,(int)next_frame,0,0);
    ms = start;
    return 0;
}

static int waves(void) {
    for (int level = EASY; level <= HARD; level += HARD-EASY) for (int shape = 0; shape < 2; shape++)
        for (int move = 0; move <= NUMBER; move++) for (int device = 0; device < 4; device++) {
            CHECK(!lay(level,(Shape)shape,false,true) && !prepare(move));
            CHECK(!v->motion.length || ms-(int64_t)v->motion.start >= 250);
            remember();
            go(move,device);
            int number = 100*level+10*move+device;
            CASE(g->board.state == PLAYING,number,shape,0,0);
            CHECK(!turns(&(int16_t){(int16_t)origin_of(move)},1,number) && !run_out(number));
            /* A mark is there at once. */
            for (int i = 0; i < 3 && !g->cells[all-1].open; i++) {
                flag(all-1);
                CHECK(!v->motion.length);
            }
        }
    /* A practice game by its hints alone. */
    for (int board = 0, more = 20; board < 8; board++) {
        int shape = board%2, level = board/2%2 ? HARD : EASY;
        int opened[2] = {0}, marked = 0;
        static Game made; /* the program lays its mines, so that a hint is always found */
        CHECK(game_ready(&made,board_level((Difficulty)level),level,(Shape)shape,true));
        made.settings = (Settings){.questions=1,.timer=1,.animations=1};
        length = game_encode(&made,ms,disk,sizeof disk);
        CHECK(length && !start_with(0) && !paint());
        all = g->board.count;
        wide = g->board.width;
        form = (Shape)shape;
        play(MOUSE,all/2);
        CHECK(g->board.state == PLAYING);
        while (g->board.state == PLAYING && !(opened[0] && opened[1] && marked)) {
            ms += 1000;
            press('H');
            if (v->hint.stage != HINT_LOOK) break;
            for (int i = 0; i < 2; i++) {
                const Element *e = control(i ? DO_HINT : WHY);
                CHECK(e);
                im_fixed x, y;
                middle(e,&x,&y);
                if (!i) { tap(MOUSE,x,y); continue; }
                static int16_t target[960];
                int targets = v->hint.targets;
                bool mine = v->hint.mine;
                memcpy(target,v->hint.target,(size_t)targets*sizeof *target);
                CHECK(!paint());
                remember();
                tap(MOUSE,x,y);
                if (mine) { CHECK(!v->motion.length); marked++; continue; }
                CHECK(!turns(target,targets,1000+targets) && !run_out(1000+targets));
                opened[targets > 1]++;
            }
        }
        int mine = 0;
        while (mine < all && (!g->cells[mine].mine || g->cells[mine].mark == FLAG)) mine++;
        if ((g->board.state == CLEARED || mine == all) && more-- > 0) {
            board--; /* solved, or no mine left to hit, before all kinds of hints were seen */
            continue;
        }
        CHECK(mine < all);
        CASE(opened[0] && opened[1] && marked,shape,opened[0]*10+opened[1],marked,v->hint.stage*100+g->board.state);
        /* A mine is hit with a hint on the board: the wave is that of the mine. */
        ms += 1000;
        press('H');
        CHECK(v->hint_open);
        CHECK(!paint());
        remember();
        play(MOUSE,mine);
        CASE(g->board.state == LOST && g->board.hit == mine && !v->motion.turn[mine] && v->motion.length == 600,level,shape,mine,(int)v->motion.length);
        CHECK(!turns(&(int16_t){(int16_t)mine},1,2000+level) && !run_out(2000+level));
    }
    return 0;
}

static int ended(void) {
    for (int level = EASY; level <= HARD; level += HARD-EASY) for (int shape = 0; shape < 2; shape++)
        for (int move = HIT_MINE; move <= WIN; move++) for (int device = 0; device < 4; device += 3) {
            int practice = device == KEYS;
            CHECK(!lay(level,(Shape)shape,practice,true) && !prepare(move));
            remember();
            go(move,device);
            int number = 1000*practice+100*level+10*move+device;
            CASE(g->board.state == (move == WIN ? CLEARED : LOST),number,shape,g->board.state,0);
            int16_t from = (int16_t)(move == WIN ? origin_of(move) : g->board.hit);
            CHECK(!turns(&from,1,number) && v->motion.length == 600 && !v->motion.turn[from]);
            int wrong = 0, mines = 0, flags = 0;
            for (int i = 0; i < all; i++) if (v->motion.turn[i] != UINT16_MAX) {
                Face f = board_face(&g->board,i);
                wrong += f == WRONG;
                mines += f == MINE;
                flags += f == FLAGGED;
            }
            CASE(wrong == (move == WRONG_NUMBER) && (move == WIN ? flags > 5 : mines > 5),number,wrong,mines,flags);
            char said[32], left[8], took[8];
            memcpy(said,v->headline,sizeof said);
            memcpy(left,v->flags,sizeof left);
            CHECK(!paint());
            memcpy(took,v->seconds,sizeof took);
            int height = v->height, message = v->message;
            CHECK(*said && message && !run_out(number));
            CHECK(!memcmp(said,v->headline,sizeof said) && !memcmp(left,v->flags,sizeof left) && !memcmp(took,v->seconds,sizeof took) &&
                  v->height == height && v->message == message);
        }
    return 0;
}

/* The same moves without a motion, painted at this time after the move. */
static int unmoved(int level, int shape, int move, int device, int theme, int64_t later) {
    int64_t at = ms;
    windows_look = look(theme);
    CHECK(!lay(level,(Shape)shape,false,false) && !prepare(move));
    go(move,device);
    ms += later;
    CHECK(!paint() && !v->motion.length && next_frame != 16);
    memcpy(rest,pixels,(size_t)(v->width*scale)*(size_t)((v->height-32)*scale)*sizeof *rest);
    ms = at;
    return 0;
}
static int at_rest(int a, int b, int c) {
    for (int y = 0; y < (int)((v->height-32)*scale); y++) for (int x = 0; x < row_length; x++)
        CASE(pixels[y*row_length+x] == rest[y*row_length+x],a,b,1000*c+x,y);
    return 0;
}

static int blended(void) {
    static const float scales[] = {1,1.5f,3};
    for (int z = 0; z < 3; z++) for (int theme = 0; theme < 3; theme++) for (int shape = 0; shape < 2; shape++)
        for (int move = MOST; move <= WIN; move += move == MOST ? WRONG_NUMBER-MOST : 1) {
            int device = (z+theme+shape+move)%2 ? MOUSE : KEYS; /* the keys bring the ring */
            scale = scales[z];
            int number = 1000*z+100*theme+10*shape+device;
            CHECK(!unmoved(EASY,shape,move,device,theme,700) && !lay(EASY,(Shape)shape,false,true) && !prepare(move));
            int tall = v->height;
            snap = true;
            go(move,device);
            CHECK(!snap);
            int64_t start = ms;
            uint32_t fade = v->motion.fade, whole = v->motion.length;
            int seen = 0, flags = 0;
            for (int i = 0; i < all; i++) {
                uint32_t turn = v->motion.turn[i];
                if (turn == UINT16_MAX || (turn && (seen > 3 || (i%2 && move != WIN)))) continue;
                if (!turn && device == KEYS && v->focus != GRID) continue; /* the ring went to the message */
                seen++;
                flags += board_face(&g->board,i) == FLAGGED;
                im_rect r = tile_box(v,i,v->scale,32);
                int cut = shape ? 4 : 0; /* neighbours share the corners of a hexagon's box */
                int high = (r.bottom-r.top)/IM_ONE, broad = (r.right-r.left)/IM_ONE;
                for (uint32_t quarter = 0; quarter <= 4; quarter++) {
                    ms = start+turn+quarter*fade/4;
                    v->motion.length = whole; /* the last one may have ended it, and the clock goes back */
                    CHECK(!paint() && motion_share(v,i) == due_share(quarter*fade/4,fade));
                    if (v->height != tall) CHECK(move != MOST);
                    int worst = 0, share = motion_share(v,i);
                    for (int y = r.top/IM_ONE+(cut ? high/cut : 0); y < r.bottom/IM_ONE-(cut ? high/cut : 0); y++)
                        for (int x = r.left/IM_ONE+(cut ? broad/cut : 0); x < r.right/IM_ONE-(cut ? broad/cut : 0); x++) {
                            int j = y*row_length+x;
                            for (int s = 0; s < 24; s += 8) {
                                int a = old_frame[j]>>s & 255, b = rest[j]>>s & 255, c = pixels[j]>>s & 255;
                                int off = c-(a*(256-share)+b*share)/256;
                                if (off < 0) off = -off;
                                if (off > worst) worst = off;
                            }
                        }
                    CASE(worst <= (quarter < 4 ? 3 : 0),number,10*move+(int)quarter,i,worst);
                }
            }
            CHECK(seen > 2);
            if (move == WIN) CHECK(flags > 2); /* the flags of a win fade too */
            ms = start+700;
            CHECK(!paint() && !at_rest(number,move,0));
        }
    scale = 1;
    windows_look = look(0);
    return 0;
}

static int frame_size(void) { return row_length*(int)((v->height-32)*scale); }

/* The second move while the first is on its way. */
static int unhindered(void) {
    for (int shape = 0; shape < 2; shape++) for (int device = 0; device < 4; device++) for (int late = 0; late <= 250; late += 25) {
        int64_t at = ms;
        static uint8_t one[SAVE_WITH_PLACEMENT];
        int size = 0;
        for (int animated = 0; animated < 2; animated++) {
            ms = at;
            CHECK(!lay(EASY,(Shape)shape,false,animated) && !prepare(MOST));
            go(MOST,MOUSE);
            CHECK(!paint());
            bool on = animated && late < (int)v->motion.length;
            ms += late;
            CHECK(!paint() && !!v->motion.length == on);
            if (on) CHECK(motion_share(v,all-wide-wide/2) == due_share(late,100));
            remember();
            snap = !animated;
            play(device,all-1);
            CASE(!snap && g->cells[all-1].open && g->board.state == CLEARED,shape,device,late,animated);
            if (animated) {
                /* Before its first fade it has the board as it was while the move was held down,
                   with nothing left of the wave before. */
                for (int i = 0; i < all; i++) v->motion.turn[i] += v->motion.turn[i] != UINT16_MAX;
                CHECK(!paint());
                for (int i = 0; i < all; i++) {
                    if (i == all-1 && device == KEYS) continue; /* the ring went to the message */
                    im_rect r = tile_box(v,i,v->scale,32);
                    int high = shape ? (r.bottom-r.top)/4/IM_ONE : 0, broad = shape ? (r.right-r.left)/4/IM_ONE : 0;
                    for (int y = r.top/IM_ONE+high; y < r.bottom/IM_ONE-high; y++) for (int x = r.left/IM_ONE+broad; x < r.right/IM_ONE-broad; x++)
                        CASE(pixels[y*row_length+x] == old_frame[y*row_length+x],10*shape+device,late,i,y*1000+x);
                }
                for (int i = 0; i < all; i++) v->motion.turn[i] -= v->motion.turn[i] != UINT16_MAX;
            }
            int n = game_encode(g,ms,after,sizeof after);
            if (!animated) {
                size = n;
                memcpy(one,after,(size_t)n);
                ms += 700;
                CHECK(!paint());
                memcpy(rest,pixels,(size_t)frame_size()*sizeof *rest);
                continue;
            }
            one[17] = after[17]; /* the setting itself */
            CASE(n == size && !memcmp(one,after,17) && !memcmp(one+18,after+18,(size_t)n-18-4),shape,device,late,n);
            CHECK(v->motion.length == 600 || v->motion.length == 200);
            CHECK(!turns(&(int16_t){(int16_t)(all-1)},1,late) && (int64_t)v->motion.start == ms);
            ms += 700;
            CHECK(!paint() && !at_rest(shape,device,late));
        }
        ms = at;
    }
    /* What ends a motion before it is over, and what does not. */
    enum { WHEEL, NO_MEANING, BUTTON, FINGER, STILUS, MOVE, RELEASE, KEY_RELEASE, LEAVE, KINDS };
    for (int kind = 0; kind < KINDS; kind++) {
        CHECK(!unmoved(EASY,SQUARE,MOST,MOUSE,0,50) && !lay(EASY,SQUARE,false,true) && !prepare(MOST));
        go(MOST,MOUSE);
        CHECK(!paint());
        ms += 50;
        im_event e = contact(MOUSE,true,PX(3),PX(40));
        if (kind == WHEEL) e = (im_event){.kind=IM_POINTER_WHEEL,.x=30,.y=5,.dy=120};
        if (kind == NO_MEANING) e = (im_event){.kind=IM_KEY_DOWN,.key='Q'};
        if (kind == FINGER) e = contact(TOUCH,true,PX(3),PX(40));
        if (kind == STILUS) e = contact(PEN,true,PX(3),PX(40));
        if (kind == MOVE) { e.kind = IM_POINTER_MOVE; e.mouse_buttons = 0; e.mouse_button = 0; }
        if (kind == RELEASE) e.kind = IM_POINTER_UP;
        if (kind == KEY_RELEASE) e = (im_event){.kind=IM_KEY_UP,.key='Q'};
        if (kind == LEAVE) e = (im_event){.kind=IM_POINTER_LEAVE};
        window.event(&window,&e);
        CHECK(!paint());
        CASE(!!v->motion.length == (kind >= MOVE),kind,(int)v->motion.length,0,0);
        if (kind < MOVE) CHECK(!at_rest(kind,0,0));
        else CHECK(motion_share(v,all-wide-wide/2) == due_share(50,100));
    }
    return 0;
}

static int cut_short(void) {
    enum { PAUSES, MINIMISES, LOCKS, RESTARTS, RESIZES, TAKES_BACK, WAYS };
    for (int shape = 0; shape < 2; shape++) for (int way = 0; way < WAYS; way++) for (int move = MOST; move <= HIT_MINE; move += HIT_MINE-MOST)
        for (int late = 0; late < (move == MOST ? 200 : 600); late += 50) {
            int64_t at = ms;
            for (int animated = 0; animated < 2; animated++) {
                ms = at;
                CHECK(!lay(EASY,(Shape)shape,way == TAKES_BACK,animated) && !prepare(move));
                go(move,MOUSE);
                CHECK(!paint() && !!v->motion.length == animated);
                ms += late;
                CHECK(!paint() && !!v->motion.length == animated);
                if (way == PAUSES) view_pause(v,true);
                else if (way == MINIMISES) window.event(&window,&(im_event){.kind=IM_WINDOW_MINIMIZED_CHANGED,.minimized=true});
                else if (way == LOCKS) window.event(&window,&(im_event){.kind=IM_SESSION_LOCK_CHANGED,.session_locked=true});
                else if (way == RESTARTS) press(F2);
                else if (way == TAKES_BACK) { key('Z',false); window.event(&window,&(im_event){.kind=IM_KEY_DOWN,.key='Z',.mods=IM_MOD_CTRL}); }
                else {
                    v->focus = GRID;
                    g->level = MEDIUM;
                    v->next = (Setup){board_level(MEDIUM),MEDIUM,false,(Shape)(!shape)};
                    game_begin(v);
                }
                if (way == PAUSES && move == HIT_MINE) { CHECK(!!v->motion.length == animated); motion_end(v); } /* a game that is over has no pause */
                CASE(!v->motion.length,shape,way,late,move);
                CHECK(!paint() && next_frame != 16);
                if (animated) CHECK(!at_rest(way,move,late));
                else memcpy(rest,pixels,(size_t)frame_size()*sizeof *rest);
            }
            ms = at;
        }
    return 0;
}

/* The frame equals one for which nothing was kept. */
static int as_first(void) {
    static uint32_t kept[WIDE*TALL];
    memcpy(kept,pixels,(size_t)frame_size()*sizeof *kept);
    square_release(v);
    CHECK(!paint());
    CHECK(!memcmp(kept,pixels,(size_t)frame_size()*sizeof *kept));
    return 0;
}

/* The square that was taken back opens again, now from a question mark. */
static int again(void) {
    for (int shape = 0; shape < 2; shape++) {
        CHECK(!lay(EASY,(Shape)shape,true,true) && !prepare(MOST));
        int at = origin_of(MOST);
        play(KEYS,at);
        ms += 50;
        CHECK(!paint() && motion_share(v,at) == due_share(50,100));
        window.event(&window,&(im_event){.kind=IM_KEY_DOWN,.key='Z',.mods=IM_MOD_CTRL});
        key('Z',false);
        CHECK(!v->motion.length && !g->cells[at].open);
        flag(at);
        flag(at);
        CHECK(g->cells[at].mark == QUESTION);
        play(KEYS,at);
        ms += 50;
        CHECK(!paint() && motion_share(v,at) == due_share(50,100) && !as_first());
    }
    return 0;
}

static int changing(void) {
    CHECK(!again());
    /* Where outlines share pixels, the frames of a whole wave, some squares
       done and some not, are those of a first frame. */
    static const float scales[] = {1,1.25f,2.5f};
    for (int z = 0; z < 3; z++) for (int theme = 0; theme < 3; theme += 2) for (int move = MOST; move <= HIT_MINE; move += HIT_MINE-MOST) {
        scale = scales[z];
        windows_look = look(theme);
        CHECK(!lay(EASY,HEXAGON,false,true) && !prepare(move));
        go(move,KEYS);
        for (int i = 0; i < 9; i++) {
            CHECK(!paint());
            CASE(!as_first(),z,theme,move,i);
            CHECK(!paint());
            ms += move == MOST ? 32 : 77;
        }
        CHECK(!v->motion.length);
    }
    scale = 1;
    windows_look = look(0);
    enum { SCALES, LIGHT, CONTRAST, UNFOCUSED, RING, POINTER, SIZED, WAYS };
    for (int shape = 0; shape < 2; shape++) for (int way = 0; way < WAYS; way++) for (int late = 40; late < 200; late += 80) {
        int64_t at = ms;
        for (int animated = 0; animated < 2; animated++) {
            ms = at;
            scale = 1;
            wider = 0;
            windows_look = look(0);
            CHECK(!lay(EASY,(Shape)shape,false,animated) && !prepare(MOST));
            go(MOST,KEYS);
            CHECK(!paint());
            ms += late;
            CHECK(!paint());
            static Motion was;
            static int share[960];
            was = v->motion;
            for (int i = 0; i < all; i++) share[i] = motion_share(v,i);
            im_fixed x, y;
            centre(all-1,&x,&y);
            switch (way) {
            case SCALES:
                scale = 1.5f;
                window.event(&window,&(im_event){.kind=IM_DPI_CHANGED,.scale=1.5f});
                break;
            case LIGHT: case CONTRAST:
                windows_look = look(way);
                window.event(&window,&(im_event){.kind=IM_THEME_CHANGED});
                break;
            case UNFOCUSED: window.event(&window,&(im_event){.kind=IM_WINDOW_FOCUS_LOST}); break;
            case RING: v->tile_focus--; break; /* the keys that move it end the motion */
            case POINTER:
                centre(all-wide-wide/2-1,&x,&y); /* covered before, and on its way */
                hover(x,y);
                break;
            case SIZED: wider = v->width+80; break;
            }
            CHECK(!paint());
            if (animated) {
                /* What was kept of the frames before is what a first frame shows. */
                CASE(!as_first(),shape,way,late,0);
                CASE(v->motion.length == was.length && v->motion.start == was.start && !memcmp(was.turn,v->motion.turn,sizeof was.turn),shape,way,late,0);
                for (int i = 0; i < all; i++) CHECK(motion_share(v,i) == share[i]);
                /* In the new colours and the new place: each square lies between its two pictures of now. */
                static uint32_t mid[WIDE*TALL];
                memcpy(mid,pixels,(size_t)frame_size()*sizeof *mid);
                static uint16_t keep[960];
                memcpy(keep,v->motion.turn,sizeof keep);
                int64_t now = ms;
                for (int i = 0; i < all; i++) {
                    if (v->motion.turn[i] == UINT16_MAX || share[i] == 0 || share[i] == MOVED) continue;
                    im_rect r = tile_box(v,i,v->scale,32);
                    int j = (int)((r.top*3+r.bottom)/4/IM_ONE)*row_length+(int)((r.left*2+r.right)/3/IM_ONE), pair[2];
                    v->motion.start = (uint64_t)now;
                    for (int k = i, side = 0; side < 2; side++) {
                        v->motion.turn[k] = side ? 0 : 1000;
                        v->motion.length = side ? 5000 : 5000;
                        v->motion.start = (uint64_t)now-(side ? 1000 : 0);
                        CHECK(!paint());
                        pair[side] = (int)(pixels[j]>>8 & 255);
                    }
                    int exact = (pair[0]*(MOVED-share[i])+pair[1]*share[i])/MOVED, is = (int)(mid[j]>>8 & 255);
                    CASE(is-exact <= 3 && exact-is <= 3,way,i,is,exact);
                    memcpy(v->motion.turn,keep,sizeof keep);
                    v->motion.length = was.length;
                    v->motion.start = was.start;
                    break;
                }
            }
            ms = at+1000+300;
            CHECK(!paint() && !v->motion.length);
            if (animated) CHECK(!at_rest(shape,way,late));
            else memcpy(rest,pixels,(size_t)frame_size()*sizeof *rest);
        }
        ms = at;
    }
    scale = 1;
    wider = 0;
    windows_look = look(0);
    return 0;
}

static int followed(void) {
    enum { SETTING, SYSTEM, SETTING_LATE, SYSTEM_LATE, WAYS };
    for (int way = 0; way < WAYS; way++) for (int move = MOST; move <= HIT_MINE; move += HIT_MINE-MOST) {
        CHECK(!unmoved(EASY,SQUARE,move,MOUSE,0,0));
        windows_look.reduced_animation = way == SYSTEM;
        CHECK(!lay(EASY,SQUARE,false,way != SETTING) && !prepare(move));
        go(move,MOUSE);
        if (way >= SETTING_LATE) {
            CHECK(!paint() && next_frame == 16 && v->motion.length);
            if (way == SETTING_LATE) g->settings.animations = 0;
            else windows_look.reduced_animation = true;
        }
        CHECK(!paint() && !v->motion.length && next_frame != 16);
        CASE(!at_rest(way,move,0),way,move,0,0);
        CHECK(next_frame == (move == MOST ? 1000-board_elapsed(&g->board,ms)%1000 : 0));
        windows_look.reduced_animation = false;
    }
    /* What else is due keeps its time. */
    for (int kind = 0; kind < 4; kind++) for (int due = 5; due <= 300; due += 59) for (int state = 0; state < 3; state++) {
        CHECK(!lay(EASY,SQUARE,false,state > 0) && !prepare(MOST));
        go(MOST,MOUSE);
        CHECK(!paint());
        if (state == 2) motion_end(v);
        uint32_t want = (uint32_t)due;
        if (kind == 0) g->board.resumed -= (uint64_t)((1000-board_elapsed(&g->board,ms)%1000)-(uint64_t)due);
        else if (kind == 1) v->hold_due = (uint64_t)(ms+due);
        else if (kind == 2) v->resize_due = (uint64_t)(ms+due);
        else {
            menu_open(v,LEVEL); /* as if by nothing that the player did */
            v->menu.edge = 1;
            want = 60;
        }
        CHECK(!paint());
        CASE(next_frame == (state == 1 && want > 16 ? 16 : want),kind,due,state,(int)next_frame);
        v->hold_due = v->resize_due = 0;
        if (v->menu.open) overlay_close(v);
    }
    return 0;
}

static int by_clock(void) {
    for (int shape = 0; shape < 2; shape++) {
        CHECK(!unmoved(EASY,shape,MOST,MOUSE,0,60130) && !lay(EASY,(Shape)shape,false,true) && !prepare(MOST));
        go(MOST,MOUSE);
        int64_t start = ms;
        static const int times[] = {0,0,30,30,30,130,230};
        for (unsigned i = 0; i < sizeof times/sizeof *times; i++) {
            ms = start+times[i];
            CHECK(!paint());
            if (i && times[i] == times[i-1]) CHECK(!at_rest(shape,(int)i,times[i]));
            memcpy(old_frame,pixels,(size_t)frame_size()*sizeof *rest);
            /* The same time without a frame before it. */
            square_release(v);
            CHECK(!paint() && !memcmp(old_frame,pixels,(size_t)frame_size()*sizeof *rest));
            for (int k = 0; k < all; k++) {
                int gone = v->motion.turn[k] == UINT16_MAX ? 100 : times[i]-v->motion.turn[k];
                CASE(motion_share(v,k) == due_share(gone,100),shape,times[i],k,motion_share(v,k));
            }
            memcpy(rest,old_frame,(size_t)frame_size()*sizeof *rest);
        }
        ms = start;
        CHECK(!lay(EASY,(Shape)shape,false,true));
        ms = start-1000;
        CHECK(!unmoved(EASY,shape,MOST,MOUSE,0,60130) && !lay(EASY,(Shape)shape,false,true) && !prepare(MOST));
        go(MOST,MOUSE);
        CHECK(!paint() && v->motion.length);
        ms += 60130;
        CHECK(!paint() && !v->motion.length && !at_rest(shape,0,1));
    }
    return 0;
}

/* No room for the pictures: the board as it is, and no frame for a motion. */
static int short_of_memory(void) {
    for (int shape = 0; shape < 2; shape++) for (int theme = 0; theme < 3; theme += 2) for (int room = 0; room < 3; room++) {
        CHECK(!unmoved(EASY,shape,HIT_MINE,MOUSE,theme,100) && !lay(EASY,(Shape)shape,false,true) && !prepare(HIT_MINE));
        go(HIT_MINE,MOUSE);
        CHECK(!paint());
        ms += 100;
        square_release(v);
        allocations = 1+room; /* the board's own, which paths do not use */
        CHECK(!paint());
        allocations = -1;
        CASE(!v->motion.length && !next_frame && !at_rest(shape,theme,room),shape,theme,room,(int)next_frame);
    }
    windows_look = look(0);
    return 0;
}

static int sparing(void) {
    CHECK(!short_of_memory());
    /* One hexagon in a contrast theme: no more than its lines hold, to the end. */
    windows_look = look(2);
    CHECK(!lay(HARD,HEXAGON,false,true) && !prepare(ONE));
    go(ONE,MOUSE);
    CHECK(!paint());
    for (int at = 0; at <= 160; at += 16) {
        ms += 16;
        CHECK(!paint());
        CASE(v->tile_draws <= 3*wide,at,v->tile_draws,0,0);
        CHECK((v->tile_draws > 0) == (at <= 96)); /* the last at 112 */
    }
    windows_look = look(0);
    for (int level = EASY; level <= HARD; level += HARD-EASY) for (int shape = 0; shape < 2; shape++) {
        CHECK(!lay(level,(Shape)shape,false,true) && !prepare(MOST));
        go(MOST,MOUSE);
        CHECK(!paint());
        int64_t start = ms;
        for (int at = 16; at < 260; at += 16) {
            static int share[960];
            static bool near[960];
            for (int i = 0; i < all; i++) share[i] = motion_share(v,i);
            bool on = v->motion.length;
            ms = start+at;
            CHECK(!paint());
            int fades = 0, top = INT32_MAX, bottom = 0, most = 0;
            for (int i = 0; i < all; i++) {
                near[i] = on && share[i] != motion_share(v,i);
                fades += near[i];
                im_rect r = tile_box(v,i,v->scale,32);
                if (near[i] && r.top < top) top = r.top;
                if (near[i] && r.bottom > bottom) bottom = r.bottom;
            }
            for (int i = 0; i < all; i++) {
                im_rect r = tile_box(v,i,v->scale,32);
                most += fades && r.bottom+3*IM_ONE > top && r.top-3*IM_ONE < bottom;
            }
            CASE(shape ? v->tile_draws <= most && v->tile_draws >= fades : v->tile_draws == fades,level,at,v->tile_draws,shape ? most : fades);
            /* A square that rests is still redrawn when the pointer comes to it, and that alone. */
            if (at == 48) {
                im_fixed x, y;
                centre(all-1,&x,&y);
                hover(x,y);
                CHECK(!paint());
                CASE(shape ? v->tile_draws > 0 && v->tile_draws <= 3*wide : v->tile_draws == 1,level,shape,v->tile_draws,0);
                CHECK(v->motion.length);
            }
        }
    }
    CHECK(!lay(EASY,SQUARE,false,true) && !prepare(MOST));
    go(MOST,MOUSE);
    CHECK(!paint());
    scale = 1.5f;
    CHECK(!paint() && v->tile_draws == all);
    scale = 1;
    return 0;
}

/* How long a frame takes, in microseconds. Not a test: motion-tests cost. */
static int cost(void) {
    if (!im_has_argument(L"cost")) return 0;
    for (int size = 1; size <= 3; size += 2) for (int shape = 0; shape < 2; shape++) for (int animated = 0; animated < 2; animated++) {
        windows_look = look(im_has_argument(L"contrast") ? 2 : 0);
        CHECK(!lay(HARD,(Shape)shape,false,true) && !prepare(MOST));
        static uint32_t big[3600*2000];
        im_canvas c = {.full_redraw=true,.pixels=big,.scale=(float)size,.width=v->width*size,.height=(v->height-32)*size};
        view_paint(&window,&c);
        go(MOST,MOUSE);
        view_paint(&window,&c);
        if (!animated) { motion_end(v); view_paint(&window,&c); }
        int64_t start = ms, worst = 0, sum = 0;
        int frames = 0;
        for (int at = 16; at < 250; at += 16, frames++) {
            ms = start+at;
            int64_t from = im_clock_monotonic_ns();
            view_paint(&window,&c);
            int64_t took = (im_clock_monotonic_ns()-from)/1000;
            if (took > worst) worst = took;
            sum += took;
        }
        failed_case(100*size+shape,animated,(int)(sum/frames),(int)worst);
        im_print("scale and shape, motion, mean, worst\n");
    }
    return 0;
}

int im_main(void) {
    static const struct { const wchar_t *name; int (*run)(void); } parts[] = {
        {L"waves",waves}, {L"ended",ended}, {L"blended",blended}, {L"unhindered",unhindered}, {L"short",cut_short},
        {L"changing",changing}, {L"followed",followed}, {L"clock",by_clock}, {L"sparing",sparing}, {L"cost",cost},
    };
    windows_look = look(0);
    bool one = false;
    for (unsigned i = 0; i < sizeof parts/sizeof *parts; i++) one |= im_has_argument(parts[i].name);
    for (unsigned i = 0; i < sizeof parts/sizeof *parts; i++)
        if (!one || im_has_argument(parts[i].name)) CHECK(!parts[i].run());
    square_release(v);
    return 0;
}
