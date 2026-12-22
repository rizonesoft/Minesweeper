#include "harness.h"

enum { STATS = 1, HELP, ASK_RESET };
static const char *const titles[] = {NULL,"Statistics","How to play","Reset these statistics?"};
static const char *const lost[] = {"Best times, games and streaks with square tiles will be lost.",
                                   "Best times, games and streaks with hexagon tiles will be lost."};
static const Score some = {5,3,2,2,71,300};

/* Put these scores into the game in play, as if the program had read them. */
static int score(Shape shape, const Score s[4]) {
    memset(g->scores,0,sizeof g->scores);
    memcpy(g->scores[shape],s,4*sizeof *s);
    g->scores[!shape][ALL_LEVELS] = g->scores[!shape][HARD] = some;
    bool playing = g->board.state == PLAYING && !g->board.paused;
    CHECK(!enter(g));
    CHECK(!memcmp(g->scores[shape],s,4*sizeof *s));
    if (playing) CHECK(view_pause(v,false));
    writes = 0;
    return draw();
}

static int few(Shape shape) {
    static const Score s[4] = {[MEDIUM]={5,3,2,2,71,300},[ALL_LEVELS]={5,3,2,2,71,300}};
    return score(shape,s);
}

static bool open_as(int what) { return v->dialog.owner && named(titles[what]) && v->focus == ALTERNATE; }

/* One of the three dialogs, with something to reset. */
static int reach(int device, int what) {
    CHECK(!pick(device,MORE,what == HELP ? 2 : 1) && open_as(what == HELP ? HELP : STATS));
    if (what != ASK_RESET) return 0;
    if (device < KEYS) push(device,FORGET);
    else {
        press(TAB);
        CHECK(v->focus == FORGET);
        press(SPACE);
    }
    CHECK(open_as(ASK_RESET) && named(lost[g->board.shape]));
    return 0;
}

static im_fixed natural(const Element *e) { return view_label(v,e,NULL,0); }

static int figures(void) {
    static const uint32_t most = UINT32_MAX;
    const struct { Score s[4]; const char *best[3], *played[4], *average[4]; } cases[] = {
        {{{0}},{"Not yet","Not yet","Not yet"},{"0","0","0","0"},{"Not yet","Not yet","Not yet","Not yet"}},
        {{[HARD]={3,0,0,0,0,0},[ALL_LEVELS]={3,0,0,0,0,0}},{"Not yet","Not yet","Not yet"},{"3","0 (0%)","0","0"},
         {"Not yet","Not yet","Not yet","Not yet"}},
        {{[EASY]={1,1,1,1,38,38},[ALL_LEVELS]={1,1,1,1,38,38}},{"00:38","Not yet","Not yet"},{"1","1 (100%)","1","1"},
         {"00:38","Not yet","Not yet","00:38"}},
        {{[EASY]={200,199,100,100,1,199*60+198},[ALL_LEVELS]={200,199,100,100,1,199*60+198}},
         {"00:01","Not yet","Not yet"},{"200","199 (99%)","100","100"},{"01:00","Not yet","Not yet","01:00"}},
        {{[EASY]={1,1,1,1,38,38},[MEDIUM]={3,2,2,2,171,371},[ALL_LEVELS]={4,3,3,3,38,409}},
         {"00:38","02:51","Not yet"},{"4","3 (75%)","3","3"},{"00:38","03:05","Not yet","02:16"}},
        {{[HARD]={most,most,most,most,999,999ull*most},[ALL_LEVELS]={most,most,most,most,999,999ull*most}},
         {"Not yet","Not yet","16:39"},{"4294967295","4294967295 (100%)","4294967295","4294967295"},
         {"Not yet","Not yet","16:39","16:39"}},
    };
    static const char *const names[] = {"Easy","Medium","Hard","Games played","Cleared","Current streak","Longest streak"};
    static const char *const averages[] = {"Average Easy time","Average Medium time","Average Hard time","Average time"};
    for (int i = 0; i < (int)(sizeof cases/sizeof *cases); i++) for (int shape = 0; shape < 2; shape++)
        for (int level = 0; level <= CUSTOM; level++) for (int narrow = 0; narrow < 2; narrow++) {
            Level size = level == CUSTOM ? board_custom(8,9,10) : board_level((Difficulty)level);
            CHECK(!deal(size,level,(Shape)shape,false,AT_PLAYING) && !score((Shape)shape,cases[i].s));
            CHECK(!pick(MOUSE,MORE,1) && open_as(STATS));
            if (narrow) CHECK(!draw_size(360,560));
            const Element *panel = named("dlg"), *title = named(titles[STATS]);
            im_fixed right = panel->x+panel->width-PX(24), edge = 0;
            CHECK(panel->width == PX(narrow || v->width < 384 ? v->width-24 : 360));
            for (int k = 0; k < 9; k++) {
                const Element *name = title+1+2*k, *value = name+1;
                const char *label = k == 8 ? averages[level] : k ? names[k-1] : "Level";
                const char *figure = k == 8 ? cases[i].average[level] : k > 3 ? cases[i].played[k-4] : k ? cases[i].best[k-1] : "Best";
                CASE(im_equal(name->name,label) && im_equal(value->name,figure),i,shape,level,k);
                /* Each in its column, the values at the right edge. */
                CASE(natural(name) <= name->width && name->x+name->width+PX(16) <= value->x,i,level,k,narrow);
                CHECK(value->inset >= 0 && value->x+value->width == right);
                im_fixed end = value->x+value->inset+natural(value)-right;
                CHECK(end <= 1 && end >= -1);
                CHECK(name->y == value->y && name->y > edge && name->y+name->height < panel->y+panel->height);
                edge = name->y;
            }
            CHECK((control(FORGET)->state == IM_DISABLED) == !i && control(ALTERNATE)->state == IM_REST);
        }
    return 0;
}

/* The lines of the open dialog's text, from their first to their last. */
typedef struct { im_fixed y, height; } Line;
static int lines_of(Line lines[32]) {
    int n = 0;
    for (int i = v->text_first; i < v->text_end; i++) {
        const Element *e = &v->items[i];
        if (e->weight != 400) continue; /* a value or a name in bold beside a line */
        for (im_fixed y = 0; y < e->height; y += PX(20)) lines[n++] = (Line){e->y+y,PX(20)};
    }
    return n;
}

static int text(void) {
    static const char *const words[] = {
        "Open every square that has no mine. A number tells you how many mines touch that square.",
        "with a click, a tap or Space. with a right click, a long press or F. of a finished number with a double click or Enter.",
        "You never have to guess: every board can be solved by reasoning. Practice mode explains each step."};
    static const char *const bold[] = {"Open","Flag","Open the neighbours"};
    for (int narrow = 0; narrow < 2; narrow++) {
        CHECK(!easy(AT_PLAYING) && !few(SQUARE) && !reach(MOUSE,HELP));
        if (narrow) CHECK(!draw_size(360,560));
        const Element *panel = named("dlg");
        im_fixed inner = PX(narrow ? 288 : 312), y = 0;
        CHECK(panel->width == inner+PX(48) && !control(FORGET) && control(ALTERNATE)->width == inner);
        for (int i = 0; i < 3; i++) {
            const Element *e = named(words[i]), *name = named(bold[i]);
            CHECK(e && e->width == inner && e->size == 14 && e->weight == 400 && e->y > y);
            y = e->y+e->height;
            CHECK(name && name->weight == 700 && name->x == e->x && name->size == 14);
        }
        CHECK(y < control(ALTERNATE)->y);
        const Element *box = named(words[1]);
        CHECK(named("Open")->y == box->y && named("Flag")->y == box->y+PX(20) &&
              named("Open the neighbours")->y == box->y+PX(40) && box->height == PX(80));
        /* No letter leaves the text's width. */
        CHECK(!draw_size(v->width,narrow ? 560 : v->height-32));
        uint32_t ground = pixel(panel->x+PX(12),panel->y+PX(60));
        for (im_fixed at = named(words[0])->y; at < y; at += IM_ONE) for (int x = 2; x < 22; x++)
            CASE(pixel(panel->x+PX(x),at) == ground && pixel(panel->x+panel->width-PX(x),at) == ground,narrow,x,at/IM_ONE,0);
    }
    return 0;
}

static void place(int tile, im_fixed *x, im_fixed *y) {
    im_rect r = tile_box(v,tile,IM_ONE,0);
    *x = (r.left+r.right)/2;
    *y = (r.top+r.bottom)/2;
}

/* What the text of How to play promises. */
static int ways(void) {
    for (int shape = 0; shape < 2; shape++) for (int way = 0; way < 8; way++) {
        CHECK(!deal(board_level(EASY),EASY,(Shape)shape,false,AT_PLAYING));
        im_fixed x, y;
        int tile = 88;
        while (tile && g->cells[tile].open) tile--;
        CHECK(tile > 14 && g->cells[15].open && g->cells[15].number);
        v->focus = GRID;
        v->tile_focus = way < 6 ? tile : 15;
        place(way < 6 ? tile : 15,&x,&y);
        if (way < 2) tap(way ? TOUCH : MOUSE,x,y);
        if (way == 2) press(SPACE);
        if (way < 3) CASE(g->cells[tile].open,shape,way,tile,0);
        if (way == 3) {
            im_event e = contact(MOUSE,true,x,y);
            e.mouse_button = IM_MOUSE_BUTTON_SECONDARY;
            e.mouse_buttons = IM_MOUSE_BUTTON_MASK_SECONDARY;
            window.event(&window,&e);
            e.kind = IM_POINTER_UP;
            e.mouse_buttons = 0;
            window.event(&window,&e);
        }
        if (way == 4) {
            send(TOUCH,true,x,y);
            ms += 480;
            window.tick(&window);
            send(TOUCH,false,x,y);
        }
        if (way == 5) press('F');
        if (way > 2 && way < 6) CASE(!g->cells[tile].open && g->cells[tile].mark == FLAG,shape,way,tile,0);
        if (way < 6) continue;
        for (int i = 0; i < 14; i++) CHECK(game_move(g,i,MARK,(uint64_t)ms));
        int before = 0, after = 0;
        for (int i = 0; i < 100; i++) before += g->cells[i].open;
        if (way == 6) {
            tap(MOUSE,x,y);
            im_event e = contact(MOUSE,true,x,y);
            e.is_double_click = true;
            window.event(&window,&e);
            send(MOUSE,false,x,y);
        } else press(ENTER);
        for (int i = 0; i < 100; i++) after += g->cells[i].open;
        CASE(after > before && g->cells[16].open && g->board.state != LOST,shape,way,before,after);
    }
    return 0;
}

static int opened(void) {
    static const int keys[] = {F2,'P','F','H','Z',LEFT,RIGHT,UP,DOWN,HOME,END,33,34,TAB};
    for (int s = 0; s < SITUATIONS; s++) for (int device = 0; device < 4; device++) for (int what = STATS; what <= HELP; what++)
        for (int way = 0; way < 2; way++) {
            Shape shape = (Shape)(way^(device&1));
            CHECK(!deal(board_level(EASY),EASY,shape,false,s) && !few(shape));
            v->tile_focus = 34;
            Control back = device == KEYS ? MORE : v->focus;
            CHECK(!follow() && !reach(device,what));
            CHECK(!v->menu.open && !v->held && v->keyboard == (device == KEYS));
            for (unsigned i = 0; i < sizeof keys/sizeof *keys; i++) {
                press(keys[i]);
                window.event(&window,&(im_event){.kind=IM_KEY_DOWN,.key=keys[i],.mods=IM_MOD_CTRL});
                window.event(&window,&(im_event){.kind=IM_KEY_UP,.key=keys[i],.mods=IM_MOD_CTRL});
                CASE(v->dialog.owner && v->dialog_kind == (what == STATS ? STATISTICS : RULES),s,device,what,keys[i]);
            }
            letter('p');
            im_fixed x, y;
            for (int i = 0; i < 100; i += 9) {
                /* The board, also where the dialog lies over it, and the first row. */
                place(i,&x,&y);
                const Element *a = control(FORGET), *b = control(ALTERNATE);
                if ((a && y > a->y-PX(8) && y < a->y+a->height+PX(8)) || (y > b->y-PX(8) && y < b->y+b->height+PX(8))) continue;
                tap(i%3,x,y);
            }
            tap(MOUSE,PX(30),PX(52));
            CHECK(open_as(what == STATS ? STATS : HELP) || v->focus == FORGET || v->focus == ALTERNATE);
            ms += 3000;
            window.tick(&window);
            CHECK(!draw() && !same());
            if (way) press(ESCAPE);
            else if (device < KEYS) push(device,ALTERNATE);
            else {
                while (v->focus != ALTERNATE) press(TAB);
                press(ENTER);
            }
            CASE(!v->dialog.owner && v->focus == back && v->tile_focus == 34,s,device,what,v->focus);
            CHECK(!same() && !writes && !v->held && !v->hold_due && !v->action_key && !v->flag_mode);
        }
    /* The second press on Close is not one on the square below. */
    for (int device = 0; device < KEYS; device++) for (int what = STATS; what <= HELP; what++) {
        CHECK(!easy(AT_PLAYING) && !few(SQUARE) && !reach(device,what));
        im_fixed x = 0, y = 0;
        const Element *close = control(ALTERNATE);
        int below = 99;
        for (; below; below--) {
            place(below,&x,&y);
            y -= PX(10);
            if (x > close->x && x < close->x+close->width && y > close->y && y < close->y+close->height) break;
        }
        uint64_t revision = g->revision;
        CASE(below && !g->cells[below].open,device,what,below,close->y/IM_ONE);
        CASE(!timed(device,5000,x,y,false) && !v->dialog.owner,device,what,x/IM_ONE,y/IM_ONE);
        CHECK(!timed(device,5200,x,y,true));
        CASE(g->revision == revision,device,what,0,0);
        CHECK(!timed(device,6500,x,y,false) && g->revision == revision+1 && g->cells[below].open);
    }
    return 0;
}

static int focus(void) {
    for (int what = STATS; what <= ASK_RESET; what++) for (int none = 0; none < 2; none++) for (int from = 0; from < 2; from++) {
        if (none && what == ASK_RESET) continue;
        CHECK(!easy(AT_PLAYING));
        if (!none) CHECK(!few(SQUARE));
        if (from) { v->focus = FLAGS; v->keyboard = true; }
        Control back = v->focus;
        CHECK(!reach(MOUSE,what));
        bool two = what == ASK_RESET || (what == STATS && !none);
        for (int turn = 0; turn < 4; turn++) {
            window.event(&window,&(im_event){.kind=IM_KEY_DOWN,.key=TAB,.mods=turn&1 ? IM_MOD_SHIFT : 0});
            CASE(v->focus == (two && !(turn&1) ? FORGET : ALTERNATE) && v->keyboard,what,none,turn,v->focus);
        }
        if (what == STATS && none) {
            push(MOUSE,FORGET);
            CHECK(v->dialog_kind == STATISTICS && v->focus == ALTERNATE);
        }
        if (what == ASK_RESET) {
            press(TAB);
            press(ESCAPE);
            CHECK(open_as(STATS));
        }
        /* Only a move that changes what is seen asks for a new frame. */
        im_fixed x, y, tx, ty;
        middle(control(ALTERNATE),&x,&y);
        middle(v->items+v->text_first-1,&tx,&ty);
        for (int i = 0; i < 2; i++) {
            CHECK(hover(x,y) && v->hover == ALTERNATE && !hover(x+PX(1),y));
            CHECK(hover(tx,ty) && !v->hover && !hover(tx+PX(1),ty));
        }
        press(ESCAPE);
        CASE(!v->dialog.owner && v->focus == back,what,none,from,v->focus);
    }
    return 0;
}

static int interruptions(void) {
    enum { UNFOCUS, INACTIVE, SCALE, CANCEL, THEME, MINIMISE, LOCK, SAVE_NOTICE, KINDS };
    for (int what = STATS; what <= ASK_RESET; what++) for (int kind = 0; kind < KINDS; kind++) for (int device = 0; device < 4; device++)
        for (int left = 0; left < 2; left++) {
            if (left && what == HELP) continue;
            if (kind == CANCEL && device == KEYS) continue;
            CHECK(!easy(AT_PLAYING) && !few(SQUARE) && !reach(device,what));
            Control button = left ? FORGET : ALTERNATE;
            Score scores[2][4];
            memcpy(scores,g->scores,sizeof scores);
            im_fixed x, y;
            middle(control(button),&x,&y);
            if (device < KEYS) send(device,true,x,y);
            else {
                if (left) press(TAB);
                key(SPACE,true);
            }
            CHECK(v->pressed == button);
            im_event e[KINDS] = {
                [UNFOCUS]={.kind=IM_WINDOW_FOCUS_LOST},[INACTIVE]={.kind=IM_WINDOW_ACTIVE_CHANGED},
                [SCALE]={.kind=IM_DPI_CHANGED,.scale=1.5f},[THEME]={.kind=IM_THEME_CHANGED},
                [MINIMISE]={.kind=IM_WINDOW_MINIMIZED_CHANGED,.minimized=true},
                [LOCK]={.kind=IM_SESSION_LOCK_CHANGED,.session_locked=true},[SAVE_NOTICE]={.kind=IM_WINDOW_MOVED}};
            if (device < KEYS) {
                e[CANCEL] = contact(device,true,x,y);
                e[CANCEL].kind = device ? IM_TOUCH_CANCEL : IM_POINTER_CANCEL;
            }
            if (kind == SAVE_NOTICE) write_status = FILE_WRITE_ERROR;
            window.event(&window,&e[kind]);
            bool stays = kind < MINIMISE;
            CASE(!!v->dialog.owner == stays,what,kind,device,left);
            if (kind != THEME) {
                /* The release that follows does nothing. */
                if (device < KEYS) send(device,false,x,y);
                else key(SPACE,false);
                CASE(!!v->dialog.owner == stays && (!stays || named(titles[what])),what,kind,device,left);
            }
            CHECK(!memcmp(scores,g->scores,sizeof scores));
            if (kind == SAVE_NOTICE) CHECK(v->notice && v->focus == ACCEPT);
            if (kind == MINIMISE || kind == LOCK) {
                window.event(&window,&(im_event){.kind=e[kind].kind});
                CHECK(v->focus == RESUME && g->board.paused && !v->dialog.owner);
            }
            v->scale = IM_ONE;
        }
    return 0;
}

static int unlost(const Score scores[2][4], int shape) {
    static Game file;
    static const Score none[4];
    CHECK(!memcmp(g->scores[!shape],scores[!shape],sizeof scores[0]) && !memcmp(g->scores[shape],none,sizeof none));
    CHECK(game_decode(&file,disk,length) == SAVE_OK && !memcmp(file.scores,g->scores,sizeof file.scores));
    return 0;
}

static int reset(void) {
    for (int shape = 0; shape < 2; shape++) for (int device = 0; device < 4; device++) for (int s = 0; s < SITUATIONS; s++) {
        CHECK(!deal(board_level(EASY),EASY,(Shape)shape,false,s) && !few((Shape)shape));
        Score scores[2][4];
        memcpy(scores,g->scores,sizeof scores);
        CHECK(!follow());
        /* Cancel, Escape, and Enter while nothing was chosen keep everything. */
        for (int way = 0; way < 3; way++) {
            CHECK(!reach(device,ASK_RESET));
            if (!way) push(device == KEYS ? MOUSE : device,ALTERNATE);
            else press(way == 1 ? ESCAPE : ENTER);
            CASE(open_as(STATS) && named("5") && named("3 (60%)") && control(FORGET)->state == IM_REST,shape,device,s,way);
            press(ESCAPE);
            if (device == KEYS) press(ESCAPE); /* and leave the first row */
            CHECK(!same() && !writes);
        }
        CHECK(!reach(device,ASK_RESET));
        if (device < KEYS) push(device,FORGET);
        else {
            press(LEFT);
            CHECK(v->focus == FORGET);
            press(ENTER);
        }
        CASE(open_as(STATS) && named("0") && !named("3 (60%)") && control(FORGET)->state == IM_DISABLED,shape,device,s,v->focus);
        CHECK(writes == 1 && !v->notice && !unlost(scores,shape));
        memset(twin.scores[shape],0,sizeof twin.scores[shape]);
        twin.new_best = false;
        CHECK(!same());
        press(ESCAPE);
        CHECK(!v->dialog.owner && !same() && !start() && !unlost(scores,shape));
    }
    return 0;
}

static int accidents(void) {
    for (int device = 0; device < 4; device++) for (int again = 0; again < 2; again++) {
        CHECK(!easy(AT_PLAYING) && !few(SQUARE) && !draw_size(360,182));
        Score scores[2][4];
        memcpy(scores,g->scores,sizeof scores);
        CHECK(!pick(device == KEYS ? KEYS : MOUSE,MORE,1) && !draw_size(360,182));
        im_fixed x, y;
        if (device == KEYS) {
            int k = again ? SPACE : ENTER;
            press(TAB);
            key(k,true);
            if (again) key(k,false);
            CHECK(open_as(ASK_RESET));
            for (int i = 0; i < 9; i++) window.event(&window,&(im_event){.kind=IM_KEY_DOWN,.key=k,.key_repeat=true});
            key(k,false);
            CHECK(open_as(ASK_RESET));
        } else {
            middle(control(FORGET),&x,&y);
            CHECK(!timed(device,5000,x,y,false) && open_as(ASK_RESET) && !draw_size(360,182));
            const Element *e = control(FORGET);
            CHECK(x > e->x && x < e->x+e->width && y > e->y && y < e->y+e->height);
            if (device == TOUCH) {
                /* Another finger beside the buttons does not make the second tap a new one. */
                im_fixed tx, ty;
                middle(named(titles[ASK_RESET]),&tx,&ty);
                for (int down = 1; down >= 0; down--) {
                    im_event e = contact(TOUCH,down,tx,ty);
                    e.pointer_id += 7;
                    e.timestamp_ms = 5100;
                    window.event(&window,&e);
                }
            }
            CHECK(!timed(device,5200,x,y,true) && open_as(ASK_RESET));
            /* Nor does a second press on Cancel close the statistics. */
            middle(control(ALTERNATE),&x,&y);
            CHECK(!timed(device,7000,x,y,false) && open_as(STATS) && !draw_size(360,182));
            CHECK(!timed(device,7200,x,y,true) && open_as(STATS));
        }
        CHECK(!memcmp(scores,g->scores,sizeof scores) && !writes);
    }
    return 0;
}

static int failed(void) {
    for (int shape = 0; shape < 2; shape++) for (int earlier = 0; earlier < 2; earlier++) {
        CHECK(!deal(board_level(EASY),EASY,(Shape)shape,false,AT_PLAYING) && !few((Shape)shape));
        Score scores[2][4];
        static Game file;
        memcpy(scores,g->scores,sizeof scores);
        write_status = FILE_WRITE_ERROR;
        if (earlier) {
            window.event(&window,&(im_event){.kind=IM_WINDOW_MOVED});
            CHECK(v->notice);
            push(MOUSE,CONTINUE_GAME);
            CHECK(!v->notice);
            press(SPACE); /* resume */
            CHECK(!g->board.paused && !v->notice);
        }
        CHECK(!reach(MOUSE,ASK_RESET));
        push(MOUSE,FORGET);
        CASE(v->notice && !v->dialog.owner && v->focus == ACCEPT && im_equal(v->notice,"Game not saved"),shape,earlier,0,0);
        CHECK(game_decode(&file,disk,length) == SAVE_OK && !memcmp(file.scores,scores,sizeof scores));
        write_status = FILE_SAVED;
        press(ENTER);
        CHECK(!v->notice && !unlost(scores,shape));
        CHECK(!start() && !unlost(scores,shape));
    }
    return 0;
}

/* The result that stands behind the dialog. */
static int results(void) {
    enum { RECORD, SLOWER, OWN, LOSS, KINDS };
    static const char *const said[] = {"That is your best Easy time.","Your best Easy time is 00:01.","",
                                       "Every board can be solved by reasoning. Practice mode shows you how."};
    static const Score quick[4] = {[EASY]={1,1,1,1,1,1},[ALL_LEVELS]={1,1,1,1,1,1}};
    for (int shape = 0; shape < 2; shape++) for (int kind = 0; kind < KINDS; kind++) {
        CHECK(!deal(kind == OWN ? board_custom(8,9,10) : board_level(EASY),kind == OWN ? CUSTOM : EASY,(Shape)shape,false,AT_PLAYING));
        CHECK(!score((Shape)shape,kind == RECORD ? (Score[4]){0} : quick));
        ms += 4000;
        im_fixed x, y;
        for (int i = kind == LOSS ? 0 : g->board.left; g->board.state == PLAYING; i++) {
            if (g->cells[i].open) continue;
            place(i,&x,&y);
            tap(MOUSE,x,y);
        }
        CHECK(g->board.state == (kind == LOSS ? LOST : CLEARED));
        char headline[sizeof v->headline], detail[sizeof v->detail];
        memcpy(headline,v->headline,sizeof headline);
        memcpy(detail,v->detail,sizeof detail);
        CASE(im_equal(detail,said[kind]) && *headline,shape,kind,0,0);
        CHECK(!draw() && !reach(MOUSE,ASK_RESET));
        push(MOUSE,FORGET);
        press(ESCAPE);
        CHECK(!v->dialog.owner && im_equal(v->headline,headline) && im_equal(v->detail,detail) && named(headline));
        CHECK(!start() && named(headline) && im_equal(v->headline,headline));
        CASE(im_equal(v->detail,kind == LOSS ? said[LOSS] : ""),shape,kind,1,0);
    }
    return 0;
}

static int seen(uint32_t *whole) {
    Line lines[32];
    int n = lines_of(lines);
    const im_dialog_layout *l = &v->dialog.layout;
    for (int i = 0; i < n; i++) {
        CHECK(!i || lines[i].y >= lines[i-1].y+lines[i-1].height);
        if (lines[i].y-PX(32) >= l->content.top && lines[i].y+lines[i].height-PX(32) <= l->content.bottom) *whole |= 1u<<i;
    }
    return 0;
}

static void roll(int way, int down) {
    const im_rect *r = &v->dialog.layout.content;
    im_fixed x = (r->left+r->right)/2, y = (r->top+r->bottom)/2+PX(32);
    if (way == 2) press(down ? 34 : 33);
    else if (way == 3) press(down ? DOWN : UP);
    else if (way == 1) {
        send(TOUCH,true,x,y);
        im_event e = contact(TOUCH,true,x,y+PX(down ? -20 : 20));
        e.kind = IM_TOUCH_MOVE;
        window.event(&window,&e);
        send(TOUCH,false,x,y+PX(down ? -20 : 20));
    } else {
        im_event e = contact(MOUSE,false,x,y);
        e.kind = IM_POINTER_WHEEL;
        e.mouse_button = 0;
        e.dy = down ? -120 : 120;
        window.event(&window,&e);
    }
}

static int inked(const Element *e, uint32_t colour) {
    int n = 0;
    for (im_fixed y = e->y; y < e->y+e->height; y += IM_ONE) for (im_fixed x = e->x; x < e->x+e->width; x += IM_ONE)
        n += within(pixel(x,y),colour,12);
    return n;
}

/* The text of a scrolled dialog is that of a window which shows it all. */
static uint32_t first_frame[WIDE*TALL], tall_frame[WIDE*TALL];
static int nearest(im_fixed y) { return (int)(((int64_t)y*v->scale/IM_ONE+IM_ONE/2)/IM_ONE); }
static int painted(int tall_top, int wide) {
    const im_dialog_layout *l = &v->dialog.layout;
    if (v->scale%IM_ONE) {
        const uint32_t *c = v->style.colour;
        uint32_t ink = over(over(c[MS_SolidBackgroundFillColorBase] & 0xffffff,c[MS_dialogtop]),c[MS_TextFillColorPrimary]);
        for (int i = v->text_first; i < v->text_end; i++) {
            const Element *e = &v->items[i];
            if (e->y-PX(32) >= l->content.top && e->y+e->height-PX(32) <= l->content.bottom)
                CASE(inked(e,ink) > 3,i,v->dialog.offset/IM_ONE,0,0);
        }
        return 0;
    }
    int top = nearest(l->content.top), left = nearest(l->content.left), bytes = (nearest(l->content.right)-left)*(int)sizeof *pixels;
    for (int y = top+1; y < nearest(l->content.bottom)-1; y++)
        CASE(!memcmp(pixels+y*wide+left,tall_frame+(tall_top+y-top+nearest(v->dialog.offset))*wide+left,(size_t)bytes),
             y,top,tall_top,v->dialog.offset/IM_ONE);
    return 0;
}

static int scrolled(void) {
    static const float scales[] = {1,1.5f,3};
    for (int z = 0; z < 3; z++) for (int shape = 0; shape < 2; shape++) for (int what = STATS; what <= ASK_RESET; what++)
        for (int way = 0; way < 4; way++) {
            scale = 1;
            CHECK(!deal(board_level(EASY),EASY,(Shape)shape,false,AT_PLAYING) && !few((Shape)shape) && !reach(MOUSE,what));
            scale = scales[z];
            CHECK(!draw_size(360,560) && !v->dialog.layout.limit);
            memcpy(tall_frame,pixels,sizeof tall_frame);
            int tall_top = nearest(v->dialog.layout.content.top);
            CHECK(!draw_size(360,182));
            v->keyboard = false;
            CHECK(!draw_size(360,182));
            /* Over the title or a button the wheel turns nothing. */
            const Element *still[] = {named(titles[what]),control(ALTERNATE)};
            for (int i = 0; i < 2; i++) {
                im_fixed x, y;
                middle(still[i],&x,&y);
                im_event e = contact(MOUSE,false,x,y);
                e.kind = IM_POINTER_WHEEL;
                e.mouse_button = 0;
                e.dy = -120;
                window.event(&window,&e);
                CHECK(!v->dialog.offset);
            }
            CHECK(!draw_size(360,182));
            const im_dialog_layout *l = &v->dialog.layout;
            int wide = row_length, high = (int)(182*scale);
            memcpy(first_frame,pixels,(size_t)wide*high*sizeof *pixels);
            CHECK((l->limit > 0) == (what != ASK_RESET) && !v->dialog.offset);
            Line lines[32];
            uint32_t whole = 0, all = (1u<<lines_of(lines))-1;
            const Element *title = named(titles[what]);
            for (int down = 1; down >= 0; down--) {
                for (int step = 0; step < 80; step++) {
                    CHECK(!seen(&whole));
                    im_fixed at = v->dialog.offset;
                    roll(way,down);
                    v->keyboard = false;
                    CHECK(!draw_size(360,182) && open_as(what));
                    CASE(down ? v->dialog.offset >= at : v->dialog.offset <= at,z,what,way,step);
                    title = named(titles[what]);
                    const Element *panel = named("dlg"), *close = control(ALTERNATE), *first = control(FORGET);
                    CHECK((first != NULL) == (what != HELP));
                    CHECK(title->y >= PX(32) && title->y+title->height <= l->content.top+PX(32));
                    int changed = 0;
                    for (int py = 0; py < high; py++) for (int px = 0; px < wide; px++) {
                        if (pixels[py*wide+px] == first_frame[py*wide+px]) continue;
                        im_fixed x = (im_fixed)((int64_t)PX(px)*IM_ONE/v->scale), y = (im_fixed)((int64_t)PX(py)*IM_ONE/v->scale);
                        /* Only the text's part and the mark beside it may change, and the line above it. */
                        bool line = y < l->content.top;
                        CASE(y > l->content.top-PX(2) && y < l->content.bottom && x > l->content.left-(line ? PX(25) : IM_ONE) &&
                             x < l->content.right+PX(line ? 25 : 14),z,what,px,py);
                        changed++;
                    }
                    CHECK(!!changed == !!v->dialog.offset);
                    if (v->dialog.offset) {
                        /* The line is above the text and as wide as the panel. */
                        im_fixed x = l->content.left-PX(12), y = l->content.top+PX(32)-IM_ONE/2;
                        CHECK(pixel(x,y) != pixel(x,y+PX(4)) && pixel(x,y+PX(4)) == pixel(x,y-PX(4)));
                    }
                    CHECK(!painted(tall_top,wide));
                    for (int i = 0; i < (first ? 2 : 1); i++) {
                        /* Each whole in its own part of a panel that is whole in the window. */
                        const Element *button = i ? first : close;
                        CASE(button->height == PX(32) && button->y-PX(8) >= l->commands.top+PX(32) &&
                             button->y+button->height+PX(8) <= l->commands.bottom+PX(32) &&
                             button->x >= panel->x+PX(24) && button->x+button->width <= panel->x+panel->width-PX(24),z,what,way,i);
                    }
                    CHECK(!first || first->x+first->width+PX(8) <= close->x);
                    CHECK(l->commands.top >= l->content.bottom && l->commands.bottom == panel->y+panel->height-PX(32) &&
                          panel->x >= 0 && panel->x+panel->width <= PX(v->width) && panel->y >= PX(32) && panel->y+panel->height <= PX(32+182));
                    if (v->dialog.offset == at) break;
                }
                CASE(v->dialog.offset == (down ? l->limit : 0),z,what,way,down);
                CASE(whole == all,z,what,way,(int)whole);
            }
            /* The offset keeps inside its limits when the window changes. */
            for (int i = 0; i < 20; i++) roll(3,1);
            im_fixed limit = l->limit;
            CHECK(v->dialog.offset == limit && !draw_size(360,240) && l->limit <= limit);
            CHECK(v->dialog.offset == l->limit && !draw_size(360,560) && !l->limit && !v->dialog.offset);
            CHECK(!draw_size(360,182) && !v->dialog.offset && l->limit == limit);
            for (int i = 0; i < 20; i++) roll(3,1);
            scale = scales[(z+1)%3];
            CHECK(!draw_size(360,182) && v->dialog.offset == l->limit && l->limit == limit);
        }
    scale = 1;
    return 0;
}

static int coloured(void) {
    for (int theme = 0; theme < 3; theme++) for (int what = STATS; what <= ASK_RESET; what++) for (int none = 0; none < 2; none++) {
        if (none && what != STATS) continue;
        CHECK(!easy(AT_PLAYING));
        if (!none) CHECK(!few(SQUARE));
        CHECK(!reach(KEYS,what));
        im_appearance system = theme == 2 ? contrast() : (im_appearance){0};
        system.palette.slot[IM_SLOT_COLOR_GRAY_TEXT] = 0xff7f8790;
        style_update(&v->style,&system,theme == 1 ? FORCE_LIGHT : theme ? FOLLOW_SYSTEM : FORCE_DARK);
        CHECK(!draw());
        const uint32_t *c = v->style.colour;
        const Element *panel = named("dlg"), *close = control(ALTERNATE), *first = control(FORGET);
        uint32_t base = c[MS_SolidBackgroundFillColorBase] & 0xffffff, upper = over(base,c[MS_dialogtop]);
        CASE(close_to(pixel(panel->x+PX(12),panel->y+PX(40)),upper) && close_to(pixel(panel->x+PX(12),close->y+PX(16)),base),theme,what,none,0);
        for (int i = v->text_first-1; i < v->text_end; i++)
            CASE(inked(&v->items[i],over(upper,c[MS_TextFillColorPrimary])) > 3,theme,what,none,i);
        /* The ring stands around Close alone, two wide and one away. */
        uint32_t ring = over(base,c[MS_TextFillColorPrimary]);
        CASE(v->keyboard && close_to(pixel(close->x-PX(2),close->y+PX(16)),ring) &&
             close_to(pixel(close->x+close->width+PX(2),close->y+PX(16)),ring),theme,what,none,1);
        if (!first) continue;
        CHECK(close_to(pixel(first->x-PX(2),first->y+PX(16)),base));
        CHECK((first->state == IM_DISABLED) == none);
        im_fixed x = first->x+first->inset;
        Element word = {.x=x,.y=first->y+PX(6),.width=PX(40),.height=first->height-PX(12)};
        uint32_t ground = pixel(first->x+PX(8),first->y+PX(16));
        CASE(inked(&word,over(ground,c[none ? MS_TextFillColorDisabled : MS_TextFillColorPrimary])) > 3,theme,what,none,2);
        CASE((inked(&word,over(ground,c[MS_TextFillColorPrimary])) > 3) == !none,theme,what,none,3);
        /* Neither button is the orange one. */
        CHECK(close_to(ground,pixel(close->x+PX(8),close->y+PX(16))) || none);
        CHECK(theme == 2 || !close_to(ground,c[MS_primaryTop] & 0xffffff));
    }
    return 0;
}

/* The page behind a dialog stands where it stood, and the divider of the
   buttons is of whole pixels. */
static int behind(void) {
    static const float scales[] = {1,1.25f,1.5f,2,3};
    for (int z = 0; z < 5; z++) for (int what = STATS; what <= ASK_RESET; what++) {
        scale = 1;
        CHECK(!easy(AT_CLEARED) && !few(SQUARE));
        scale = scales[z];
        im_appearance system = contrast(); /* no shadow around the panel */
        style_update(&v->style,&system,FOLLOW_SYSTEM);
        v->style.colour[MS_SmokeFillColorDefault] = 0x4d000000; /* contrast hides the page behind */
        CHECK(!draw_size(520,400) && v->scroll > 0);
        int scroll = v->scroll, wide = row_length, high = (int)(400*scale);
        memcpy(first_frame,pixels,(size_t)wide*high*sizeof *pixels);
        CHECK(!reach(KEYS,what) && !draw_size(520,400) && v->scroll == scroll);
        const Element *panel = named("dlg"), *top = named("top");
        uint32_t smoke = v->style.colour[MS_SmokeFillColorDefault];
        int edge = nearest(panel->x)-(int)(3*scale), marks = 0;
        for (int y = 0; y < high; y++) for (int x = 0; x < edge; x++) {
            CASE(within(pixels[y*wide+x],over(first_frame[y*wide+x] & 0xffffff,smoke),3),z,what,x,y);
            marks += x && first_frame[y*wide+x] != first_frame[y*wide];
        }
        CHECK(marks > 20);
        int x = nearest(panel->x+PX(12)), y = nearest(top->y+top->height-PX(32)), rows = 0;
        uint32_t line = pixels[y*wide+x], below = pixels[(y+(int)(6*scale))*wide+x];
        while (pixels[(y+rows)*wide+x] == line) rows++;
        CASE(line != below && pixels[(y+rows)*wide+x] == below && rows >= 1 && rows <= (int)(scale+1),z,what,rows,y);
    }
    scale = 1;
    return 0;
}

int im_main(void) {
    static const struct { const wchar_t *name; int (*run)(void); } parts[] = {
        {L"figures",figures}, {L"text",text}, {L"ways",ways}, {L"opened",opened}, {L"focus",focus},
        {L"interruptions",interruptions}, {L"reset",reset}, {L"accidents",accidents}, {L"failed",failed},
        {L"results",results}, {L"scrolled",scrolled}, {L"coloured",coloured}, {L"behind",behind},
    };
    bool one = false;
    for (unsigned i = 0; i < sizeof parts/sizeof *parts; i++) one |= im_has_argument(parts[i].name);
    for (unsigned i = 0; i < sizeof parts/sizeof *parts; i++)
        if (!one || im_has_argument(parts[i].name)) CHECK(!parts[i].run());
    square_release(v);
    return 0;
}
