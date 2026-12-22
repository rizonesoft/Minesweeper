#include "session.h"
#include "board_view.h"
#include "fixture.h"
#include "play.h"
#include <impossible/text.h>

#define CHECK(test) do { if (!(test)) { im_print(#test "\n"); return 1; } } while (0)
/* The same in a table, with the numbers of the case that failed. */
#define CASE(test,a,b,c,d) do { if (!(test)) { failed_case(a,b,c,d); im_print(#test "\n"); return 1; } } while (0)
static void failed_case(int a, int b, int c, int d) {
    const int n[] = {a,b,c,d};
    im_text line = {0};
    for (int i = 0; i < 4; i++) {
        im_add(&line,n[i] < 0 ? " -" : " ");
        im_add_number(&line,(uint64_t)(n[i] < 0 ? -(int64_t)n[i] : n[i]),1);
    }
    im_add(&line,": ");
    if (!line.failed) im_print(line.data);
    im_text_free(&line);
}
enum { TAB = 9, ENTER = 13, ALT = 18, ESCAPE = 27, SPACE = 32, END = 35, HOME = 36, LEFT = 37, UP = 38,
       RIGHT = 39, DOWN = 40, F2 = 113, F10 = 121, WIDE = 1340, TALL = 1700 };
enum { MOUSE, TOUCH, PEN, KEYS };
static Session session;
static View *const v = &session.view;
static Game *const g = &session.view.game;
static im_window window;
static uint8_t disk[SAVE_WITH_PLACEMENT];
static int length, writes;
static FileStatus write_status = FILE_SAVED;
static int64_t ms = 100000;
static uint32_t pixels[WIDE*TALL];
static int row_length;
static float scale = 1;

static uint32_t next_frame;
bool test_frame(im_window *w, uint32_t delay) {
    next_frame = delay;
    return w == &window && delay;
}
bool test_invalidate(im_window *w, int x, int y, int right, int bottom) {
    return w == &window && !x && !y && right > 0 && bottom > 0;
}
/* What Windows answers when the program asks for a size, and where it says the window is. */
static bool refuse, placed;
static int asked, asked_width, asked_height;
static im_window_state_kind placement_state;
bool test_client_size(im_window *w, int width, int height) {
    asked++;
    asked_width = width;
    asked_height = height;
    return w == &window && !refuse;
}
bool test_placement(const im_window *w, im_window_placement *p) {
    if (w != &window || !placed) return false;
    *p = (im_window_placement){100,100,400,600,96,placement_state};
    return true;
}
static int64_t sample(void) { return ms*1000000; }

FileStatus file_load(Game *game) {
    return length && game_decode(game,disk,length) == SAVE_OK ? FILE_LOADED : FILE_MISSING;
}

FileStatus file_save_recovering(const Game *game, uint64_t now, FileWork *work, bool *archived) {
    writes++;
    *archived = work->unverified = false;
    if (write_status == FILE_SAVED) length = game_encode(game,now,disk,sizeof disk);
    return length ? write_status : FILE_WRITE_ERROR;
}

/* Which game the menu finds. */
enum { AT_READY, AT_PLAYING, AT_PAUSED, AT_CLEARED, AT_LOST, SITUATIONS };

static int draw_size(int width, int height) {
    row_length = (int)(width*scale);
    im_canvas c = {.pixels=pixels,.scale=scale,.width=row_length,.height=(int)(height*scale)};
    CHECK(c.width <= WIDE && c.height <= TALL);
    CHECK(view_draw(v,&c,true,false,32) && !v->failed);
    return 0;
}

static int draw(void) { return draw_size(v->width,v->height-32); }

static int deal(Level size, int level, Shape shape, bool practice, int situation) {
    static Game made;
    static uint8_t map[960];
    memset(&made,0,sizeof made);
    int count = size.width*size.height;
    for (int i = 0; i < count; i++) map[i] = i < size.mines;
    made.settings.theme = 1;
    made.scores[1][ALL_LEVELS] = made.scores[1][MEDIUM] = (Score){5,3,2,2,71,300};
    if (situation == AT_READY) CHECK(game_ready(&made,size,level,shape,practice));
    else {
        CHECK(fixture_start(&made,size,level,shape,practice,map,count));
        CHECK(game_move(&made,size.mines+1,OPEN,ms));
        if (situation == AT_LOST) CHECK(game_move(&made,0,OPEN,ms));
        for (int i = size.mines; situation == AT_CLEARED && i < count; i++)
            if (!made.cells[i].open) CHECK(game_move(&made,i,OPEN,ms));
    }
    length = game_encode(&made,ms,disk,sizeof disk);
    CHECK(length);
    square_release(v);
    memset(&session,0,sizeof session);
    write_status = FILE_SAVED;
    CHECK(session_init(&session,&window) && g->settings.theme == 1);
    v->clock_ns = sample;
    style_update(&v->style,&(im_appearance){0},FORCE_DARK);
    v->now = (uint64_t)ms;
    if (situation == AT_PLAYING) CHECK(view_pause(v,false));
    CHECK(!v->notice && g->board.state == (situation == AT_READY ? READY : situation == AT_CLEARED ? CLEARED :
                                          situation == AT_LOST ? LOST : PLAYING));
    writes = 0;
    return draw();
}

static int easy(int situation) { return deal(board_level(EASY),EASY,SQUARE,false,situation); }

static bool key(int k, bool down) {
    return window.event(&window,&(im_event){.kind=down ? IM_KEY_DOWN : IM_KEY_UP,.key=k});
}
static void press(int k) { key(k,true); key(k,false); }
static bool letter(uint32_t c) { return window.event(&window,&(im_event){.kind=IM_TEXT_INPUT,.codepoint=c}); }

static im_event contact(int device, bool down, im_fixed x, im_fixed y) {
    return (im_event){.kind=device == MOUSE ? (down ? IM_POINTER_DOWN : IM_POINTER_UP) : down ? IM_TOUCH_DOWN : IM_TOUCH_UP,
        .x=(int)((int64_t)x*v->scale/IM_ONE/IM_ONE),.y=(int)((int64_t)(y-PX(32))*v->scale/IM_ONE/IM_ONE),
        .pointer_kind=device == TOUCH ? IM_POINTER_KIND_TOUCH : device == PEN ? IM_POINTER_KIND_PEN : IM_POINTER_KIND_MOUSE,
        .pointer_id=device,.mouse_button=device == MOUSE ? IM_MOUSE_BUTTON_PRIMARY : 0,
        .mouse_buttons=device == MOUSE && down ? IM_MOUSE_BUTTON_MASK_PRIMARY : 0};
}
static bool send(int device, bool down, im_fixed x, im_fixed y) {
    im_event e = contact(device,down,x,y);
    return window.event(&window,&e);
}
static void tap(int device, im_fixed x, im_fixed y) { send(device,true,x,y); send(device,false,x,y); }
static int timed(int device, uint32_t at, im_fixed x, im_fixed y, bool second) {
    im_event e = contact(device,true,x,y);
    e.timestamp_ms = at;
    e.is_double_click = second && device == MOUSE;
    window.event(&window,&e);
    e = contact(device,false,x,y);
    e.timestamp_ms = at+80;
    window.event(&window,&e);
    return 0;
}
static bool hover(im_fixed x, im_fixed y) {
    im_event e = contact(MOUSE,false,x,y);
    e.kind = IM_POINTER_MOVE;
    e.mouse_button = 0;
    return window.event(&window,&e);
}

static Element *control(Control id) {
    for (int i = 0; i < v->count; i++) if (v->items[i].control == id) return &v->items[i];
    return NULL;
}
static void middle(const Element *e, im_fixed *x, im_fixed *y) {
    *x = e->x+e->width/2;
    *y = e->y+e->height/2-PX(v->scroll);
}
static void push(int device, Control id) {
    im_fixed x, y;
    middle(control(id),&x,&y);
    tap(device,x,y);
}
static void row(int i, im_fixed *x, im_fixed *y) {
    const im_rect *r = &v->menu_rows[i].bounds;
    *x = v->menu_box.left+(r->left+r->right)/2;
    *y = v->menu_box.top+(r->top+r->bottom)/2-v->menu.offset;
}
static Element *named(const char *name) {
    for (int i = v->count-1; i >= 0; i--) if (im_equal(v->items[i].name,name)) return &v->items[i];
    return NULL;
}

/* Open one of the menus and choose its entry i. */
static int show(int device, Control button) {
    if (device < KEYS) push(device,button);
    else {
        press(ALT);
        if (button == MORE) press(RIGHT);
        press(ENTER);
    }
    CHECK(v->menu.open && v->menu_button == button);
    return 0;
}
static int pick(int device, Control button, int i) {
    CHECK(!show(device,button));
    if (device < KEYS) {
        im_fixed x, y;
        row(i,&x,&y);
        tap(device,x,y);
    } else {
        press(HOME);
        while (i--) press(DOWN);
        press(i & 1 ? ENTER : SPACE);
    }
    CHECK(!v->menu.open);
    return 0;
}

static const char *const level_names[] = {"Easy","Medium","Hard","Custom…","Square tiles","Hexagon tiles"};
static const char *const more_names[] = {"Practice mode","Statistics","How to play","Settings"};

static int checked(int i) {
    /* The check stands in the row's own 32 DIPs. */
    im_fixed x, y;
    row(i,&x,&y);
    for (int j = v->menu_first; j < v->count; j++) {
        const Element *e = &v->items[j];
        if (e->icon == IM_ICON_CHECKMARK && e->y < y && e->y+e->height > y) return 1;
    }
    return 0;
}

static int entries(void) {
    for (int level = 0; level <= CUSTOM; level++) for (int shape = 0; shape < 2; shape++) {
        Level size = level == CUSTOM ? board_custom(12,9,20) : board_level((Difficulty)level);
        CHECK(!deal(size,level,(Shape)shape,shape,AT_READY));
        CHECK(!show(MOUSE,LEVEL));
        for (int i = 0; i < 6; i++) {
            CHECK(im_equal(v->menu_items[i].label,level_names[i]));
            CASE(checked(i) == (i == level || i == 4+shape),level,shape,i,checked(i));
        }
        press(ESCAPE);
        CHECK(!v->menu.open && !show(MOUSE,MORE));
        for (int i = 0; i < 4; i++) CHECK(im_equal(v->menu_items[i].label,more_names[i]) && checked(i) == (!i && shape));
        press(ESCAPE);
        CHECK(!v->menu.open && !writes);
    }
    for (int device = MOUSE; device <= KEYS; device++) for (int i = 0; i < 5; i++) {
        CHECK(!easy(AT_PLAYING));
        v->entry = "none";
        CHECK(!pick(device,i < 4 ? MORE : LEVEL,i < 4 ? i : 3));
        CHECK(im_equal(v->entry,i < 4 ? more_names[i] : level_names[3]));
        CHECK(!v->dialog.owner && g->board.state == PLAYING && !g->board.paused && !writes);
        CHECK(v->keyboard == (device == KEYS));
    }
    CHECK(!easy(AT_READY) && !show(MOUSE,LEVEL));
    Element *hint = named("10 × 10 · 14 mines");
    int off = hint ? hint->width-(im_fixed)(97.47*IM_ONE) : IM_ONE;
    CHECK(off < IM_ONE/20 && off > -IM_ONE/20);
    /* A letter that the face lacks is a failure, not a gap. */
    v->menu_items[1].hint = "\xf0\x9f\x92\xa3";
    view_layout(v);
    CHECK(v->failed);
    return 0;
}

static int focused(const char *name) {
    return v->menu.open && v->menu.keyboard && v->menu.focus < v->menu.count &&
           im_equal(v->menu_items[v->menu.focus].label,name);
}

static int keyboard(void) {
    static const int taps[] = {ALT,F10};
    for (int i = 0; i < 2; i++) {
        CHECK(!easy(AT_PLAYING));
        v->tile_focus = 55;
        CHECK(key(taps[i],true) && v->focus == GRID);
        CHECK(key(taps[i],false) && v->focus == LEVEL && v->keyboard);
        press(RIGHT);
        CHECK(v->focus == MORE);
        press(RIGHT);
        CHECK(v->focus == LEVEL);
        press(LEFT);
        CHECK(v->focus == MORE);
        press(i ? ESCAPE : taps[i]);
        CHECK(v->focus == GRID && v->tile_focus == 55);
        press(LEFT);
        CHECK(v->tile_focus == 54);
        /* A tap with anything else in it is none. */
        key(taps[i],true);
        window.event(&window,&(im_event){.kind=IM_KEY_DOWN,.key='X',.mods=IM_MOD_ALT});
        window.event(&window,&(im_event){.kind=IM_KEY_UP,.key='X',.mods=IM_MOD_ALT});
        key(taps[i],false);
        CHECK(v->focus == GRID);
        key(taps[i],true);
        CHECK(!window.event(&window,&(im_event){.kind=IM_KEY_DOWN,.key=SPACE,.mods=IM_MOD_ALT}));
        CHECK(!v->action_key);
        window.event(&window,&(im_event){.kind=IM_KEY_UP,.key=SPACE,.mods=IM_MOD_ALT});
        key(taps[i],false);
        CHECK(v->focus == GRID);
        key(taps[i],true);
        send(MOUSE,true,PX(3),PX(60));
        send(MOUSE,false,PX(3),PX(60));
        key(taps[i],false);
        CHECK(v->focus != LEVEL);
        key(taps[i],true);
        window.event(&window,&(im_event){.kind=IM_WINDOW_FOCUS_LOST});
        key(taps[i],false);
        CHECK(v->focus != LEVEL);
        /* The place that Escape goes back to is forgotten once Tab has moved on. */
        v->focus = GRID;
        press(taps[i]);
        for (int j = 0; j < 20 && (!j || v->focus != LEVEL); j++) press(TAB);
        CHECK(v->focus == LEVEL);
        press(ESCAPE);
        CHECK(v->focus == LEVEL);
    }
    static const int opens[] = {ENTER,SPACE,DOWN};
    for (int i = 0; i < 3; i++) {
        CHECK(!easy(AT_PLAYING));
        press(ALT);
        CHECK(key(opens[i],true) && v->menu.open == (opens[i] == DOWN));
        key(opens[i],false);
        CHECK(focused("Easy"));
        press(ESCAPE);
        CHECK(!v->menu.open && v->focus == LEVEL && v->keyboard);
        press(ESCAPE);
        CHECK(v->focus == GRID);
    }
    press(ALT);
    press(DOWN);
    press(UP);
    CHECK(focused("Hexagon tiles"));
    press(DOWN);
    CHECK(focused("Easy"));
    press(END);
    CHECK(focused("Hexagon tiles"));
    press(HOME);
    CHECK(focused("Easy"));
    press(TAB);
    CHECK(focused("Easy"));
    CHECK(letter('m') && focused("Medium")); /* true asks Windows for a paint */
    CHECK(!letter('q') && focused("Medium"));
    letter('H');
    CHECK(focused("Hard"));
    letter('h');
    CHECK(focused("Hexagon tiles"));
    press(LEFT);
    CHECK(focused("Practice mode") && v->menu_button == MORE);
    press(DOWN);
    CHECK(focused("Statistics"));
    press(RIGHT);
    CHECK(focused("Easy") && v->menu_button == LEVEL);
    press(ALT);
    CHECK(!v->menu.open && v->focus == LEVEL);
    press(DOWN);
    CHECK(key(F10,true) && !v->menu.open);
    key(F10,false);
    CHECK(v->focus == LEVEL);
    /* Chosen once, on release, however long the key is held. */
    press(RIGHT);
    press(DOWN);
    press(DOWN);
    v->entry = NULL;
    key(ENTER,true);
    window.event(&window,&(im_event){.kind=IM_KEY_DOWN,.key=ENTER,.key_repeat=true});
    CHECK(v->menu.open && !v->entry);
    key(ENTER,false);
    CHECK(!v->menu.open && im_equal(v->entry,"Statistics") && v->focus == MORE);
    v->entry = NULL;
    key(ENTER,false);
    CHECK(!v->entry && !v->menu.open);
    /* The first arrow after a pointer opened it finds the first entry. */
    CHECK(!easy(AT_READY) && !show(MOUSE,LEVEL) && !v->menu.keyboard);
    press(DOWN);
    CHECK(focused("Easy"));
    return 0;
}

static bool untouched(int covered, uint64_t revision) {
    int open = 0;
    for (int i = 0; i < g->board.count; i++) open += g->cells[i].open || g->cells[i].mark;
    return open == covered && g->revision == revision && !v->held && !v->hold_due && !v->action_key;
}

static int pointer(void) {
    for (int device = MOUSE; device < KEYS; device++) {
        CHECK(!easy(AT_PLAYING));
        v->tile_focus = 23;
        uint64_t revision = g->revision;
        const Control beside[] = {GRID,NEW_GAME,FLAGS,LEVEL,MORE};
        for (int i = 0; i < 5; i++) {
            CHECK(!show(device,LEVEL) && v->hover == NO_CONTROL);
            im_fixed x, y;
            if (i) {
                middle(control(beside[i]),&x,&y);
                if (beside[i] == NEW_GAME) x += PX(16); /* the part that the menu leaves free */
            }
            else {
                im_rect r = tile_box(v,99,IM_ONE,0);
                x = (r.left+r.right)/2;
                y = (r.top+r.bottom)/2;
            }
            send(device,true,x,y);
            CASE(!v->menu.open && !v->held && v->focus == GRID && v->tile_focus == 23,device,i,v->focus,v->tile_focus);
            send(device,false,x,y);
            CASE(!v->menu.open && untouched(1,revision) && !v->flag_mode,device,i,v->flag_mode,v->held);
            if (!device && beside[i] != LEVEL) {
                /* Nor does the second press of a double click. */
                im_event e = contact(device,true,x,y);
                e.is_double_click = true;
                window.event(&window,&e);
                send(device,false,x,y);
                CHECK(!v->menu.open && untouched(1,revision) && !v->flag_mode);
            }
        }
        if (!device) {
            /* Also when keys opened it and the press before that was on the board. */
            im_rect r = tile_box(v,99,IM_ONE,0);
            im_fixed x = (r.left+r.right)/2, y = (r.top+r.bottom)/2;
            tap(MOUSE,x,y);
            CHECK(g->revision == revision+1);
            v->tile_focus = 23;
            CHECK(!show(KEYS,LEVEL));
            tap(MOUSE,x,y);
            CHECK(!v->menu.open);
            im_event e = contact(MOUSE,true,x-PX(39),y);
            e.is_double_click = true;
            window.event(&window,&e);
            send(MOUSE,false,x-PX(39),y);
            CHECK(g->revision == revision+1 && v->tile_focus == 23);
            CHECK(!easy(AT_PLAYING));
            revision = g->revision;
            v->tile_focus = 23;
        }
        press(RIGHT);
        CHECK(v->tile_focus == 24);
        /* A press that slides off an entry chooses nothing. */
        im_fixed x, y, x2, y2;
        v->entry = NULL;
        CHECK(!show(device,MORE));
        row(1,&x,&y);
        row(3,&x2,&y2);
        send(device,true,x,y);
        send(device,false,x2,y2);
        CHECK(v->menu.open && !v->entry);
        send(device,true,x,y);
        im_event e = contact(device,true,x,y);
        e.kind = device ? IM_TOUCH_CANCEL : IM_POINTER_CANCEL;
        window.event(&window,&e);
        send(device,false,x,y);
        CHECK(v->menu.open && !v->entry);
        press(ESCAPE);
        CHECK(v->focus == GRID && untouched(1,revision));
        /* The question ignores what is left of a double click or tap. In this
           small window its Start lies where the entry was. */
        x = PX(100);
        y = PX(187);
        for (int last = 0; last < 3; last++) {
            CHECK(!easy(AT_PLAYING) && !draw_size(360,182));
            revision = g->revision;
            CHECK(!show(device,LEVEL));
            CHECK(!timed(device,5000,x,y,false) && named("Start with square tiles?") && !draw_size(360,182));
            Element *start = control(ACCEPT);
            CHECK(x > start->x && x < start->x+start->width && y > start->y && y < start->y+start->height);
            if (last == 2) {
                /* A tap at another place is a new one, however soon it comes. */
                CHECK(!timed(device,5200,start->x+PX(4),start->y+start->height/2,false));
                CHECK(!v->dialog.owner && g->board.state == READY && g->revision != revision);
                continue;
            }
            CHECK(!timed(device,5200,x+PX(3),y-PX(3),true) && v->dialog.owner && g->revision == revision);
            if (last) {
                middle(control(ALTERNATE),&x2,&y2);
                CHECK(!timed(device,5300,x2,y2,false) && !v->dialog.owner && g->revision == revision);
            } else {
                CHECK(!timed(device,6200,x,y,false));
                CHECK(!v->dialog.owner && g->board.state == READY && g->revision != revision);
            }
        }
    }
    return 0;
}

/* Two saves of one moment: the game itself, and a copy taken before. */
static Game twin;
static uint8_t before[SAVE_WITH_PLACEMENT], after[SAVE_WITH_PLACEMENT];
static int follow(void) {
    int n = game_encode(g,ms,before,sizeof before);
    CHECK(n && game_decode(&twin,before,n) == SAVE_OK);
    if (g->board.state == PLAYING && !g->board.paused) CHECK(board_pause(&twin.board,false,ms));
    return 0;
}
static int same(void) {
    int n = game_encode(&twin,ms,before,sizeof before);
    CHECK(n && n == game_encode(g,ms,after,sizeof after) && !memcmp(before,after,n));
    CHECK(board_elapsed(&twin.board,ms) == board_elapsed(&g->board,ms));
    return 0;
}

static int modal(void) {
    static const int keys[] = {F2,'P','F','H','Z',LEFT,RIGHT,UP,DOWN,HOME,END,33,34,TAB};
    for (int question = 0; question < 2; question++) for (int held = 0; held < 4; held++) {
        CHECK(!easy(AT_PLAYING));
        v->tile_focus = 45;
        CHECK(!follow());
        im_rect r = tile_box(v,77,IM_ONE,0);
        im_fixed x = (r.left+r.right)/2, y = (r.top+r.bottom)/2;
        if (held == 1) key(SPACE,true);
        if (held > 1) send(held == 2 ? MOUSE : TOUCH,true,x,y);
        int focus = v->tile_focus;
        CHECK(menu_open(v,LEVEL) && !v->held && !v->hold_due && !v->action_key);
        Setup next = game_setup(v);
        next.size = board_level(HARD);
        next.level = HARD;
        if (question) {
            menu_close(v);
            game_replace(v,next,"Start a Hard game?");
            CHECK(v->dialog.owner);
        }
        ms += 900;
        window.tick(&window);
        for (unsigned i = 0; i < sizeof keys/sizeof *keys; i++) {
            if (!question && (keys[i] == LEFT || keys[i] == RIGHT)) continue; /* the other menu */
            press(keys[i]);
            window.event(&window,&(im_event){.kind=IM_KEY_DOWN,.key=keys[i],.mods=IM_MOD_CTRL});
            window.event(&window,&(im_event){.kind=IM_KEY_UP,.key=keys[i],.mods=IM_MOD_CTRL});
            CHECK(question ? v->dialog.owner != NULL : v->menu.open);
        }
        letter('p');
        window.event(&window,&(im_event){.kind=IM_POINTER_WHEEL,.x=50,.y=100,.dy=-120});
        if (question) dialog_cancel(v);
        else menu_close(v);
        if (held == 1) key(SPACE,false);
        if (held > 1) send(held == 2 ? MOUSE : TOUCH,false,x,y);
        ms += 900;
        window.tick(&window);
        CHECK(!same() && v->tile_focus == focus && !v->flag_mode && !v->held && !v->hold_due && !v->action_key);
        CHECK(!writes && !g->board.paused);
    }
    return 0;
}

static int interruptions(void) {
    enum { UNFOCUS, INACTIVE, SCALE, MINIMISE, LOCK, SAVE_NOTICE, RESIZE, THEME, KINDS };
    for (int question = 0; question < 2; question++) for (int from = 0; from < 3; from++) for (int kind = 0; kind < KINDS; kind++) {
        CHECK(!easy(AT_PLAYING));
        v->tile_focus = 34;
        if (from == 1) { v->focus = FLAGS; v->keyboard = true; }
        CHECK(!follow());
        if (from == 2) {
            press(ALT);
            press(DOWN);
        } else CHECK(!show(MOUSE,LEVEL));
        if (question) {
            press(HOME);
            press(DOWN);
            press(ENTER);
            CHECK(v->dialog.owner && !v->menu.open);
            press(RIGHT);
        } else { press(HOME); press(DOWN); }
        im_dialog_button button = v->dialog.focus;
        Control back = from == 1 ? FLAGS : from == 2 ? LEVEL : GRID;
        ms += 3000;
        im_event e[KINDS] = {
            [UNFOCUS]={.kind=IM_WINDOW_FOCUS_LOST},[INACTIVE]={.kind=IM_WINDOW_ACTIVE_CHANGED},
            [SCALE]={.kind=IM_DPI_CHANGED,.scale=1.5f},[MINIMISE]={.kind=IM_WINDOW_MINIMIZED_CHANGED,.minimized=true},
            [LOCK]={.kind=IM_SESSION_LOCK_CHANGED,.session_locked=true},[SAVE_NOTICE]={.kind=IM_WINDOW_MOVED},
            [THEME]={.kind=IM_THEME_CHANGED}};
        if (kind == SAVE_NOTICE) write_status = FILE_WRITE_ERROR;
        if (kind == RESIZE) CHECK(!draw_size(400,300));
        else window.event(&window,&e[kind]);
        bool stays = question ? kind != MINIMISE && kind != LOCK && kind != SAVE_NOTICE : kind >= RESIZE;
        CHECK(question ? !!v->dialog.owner == stays : v->menu.open == stays);
        if (stays) {
            if (question) {
                CHECK(v->dialog.focus == button && button == IM_DIALOG_CLOSE);
                press(ESCAPE);
            } else {
                CHECK(focused("Medium"));
                press(ESCAPE);
            }
        }
        if (kind == MINIMISE || kind == LOCK) {
            CHECK(board_pause(&twin.board,true,ms) && v->focus == RESUME);
            window.event(&window,&(im_event){.kind=e[kind].kind});
            CHECK(v->focus == RESUME);
        } else if (kind == SAVE_NOTICE) {
            CHECK(board_pause(&twin.board,true,ms) && v->notice && v->focus == ACCEPT);
            write_status = FILE_SAVED;
            press(ENTER);
            /* The notice is gone, and the pause that came with it is not. */
            CHECK(!v->notice && v->focus == RESUME && v->tile_focus == 34);
            press(SPACE);
            CHECK(!g->board.paused && v->focus == GRID && board_pause(&twin.board,false,ms));
        } else {
            CHECK(v->focus == back && v->tile_focus == 34);
            press(back == GRID ? RIGHT : SPACE);
            CHECK(back == GRID ? v->tile_focus == 35 : back == FLAGS ? v->flag_mode : v->menu.open);
        }
        CHECK(!same());
        v->scale = IM_ONE;
    }
    return 0;
}

static int question(void) {
    static const int chosen[] = {0,1,2,4,5};
    for (int s = 0; s < SITUATIONS; s++) for (int i = 0; i < 5; i++) for (int way = 0; way < 4; way++) {
        bool asks = s == AT_PLAYING || s == AT_PAUSED;
        CHECK(!easy(s));
        Control focus = v->focus;
        int tile = v->tile_focus;
        CHECK(!follow());
        CHECK(!show(way & 1 ? KEYS : MOUSE,LEVEL));
        ms += 4000;
        CHECK(!draw() && !same());
        im_fixed x, y;
        row(chosen[i],&x,&y);
        tap(MOUSE,x,y);
        CHECK(!v->menu.open && !!v->dialog.owner == asks);
        if (!asks) {
            CHECK(g->board.state == READY && g->revision && writes == 1);
            continue;
        }
        static const char *const titles[] = {"Start an Easy game?","Start a Medium game?","Start a Hard game?",NULL,
                                             "Start with square tiles?","Start with hexagon tiles?"};
        CHECK(named(titles[chosen[i]]) && named("This board and its time will be lost."));
        CHECK(im_equal(control(ACCEPT)->name,"Start") && im_equal(control(ALTERNATE)->name,"Cancel"));
        ms += 5000;
        window.tick(&window);
        CHECK(!draw() && !same() && !writes);
        /* What shows behind the question is the clock of the twin. */
        CHECK(im_equal(v->seconds,s == AT_PLAYING ? "010" : "001"));
        CHECK(board_elapsed(&g->board,ms) == (s == AT_PLAYING ? 9000u : 0u));
        if (way == 0) press(ESCAPE);
        if (way == 1) push(MOUSE,ALTERNATE);
        if (way == 2) { press(TAB); press(SPACE); }
        if (way == 3) {
            window.event(&window,&(im_event){.kind=IM_SESSION_LOCK_CHANGED,.session_locked=true});
            window.event(&window,&(im_event){.kind=IM_SESSION_LOCK_CHANGED});
            if (s == AT_PLAYING) CHECK(board_pause(&twin.board,true,ms));
            /* Only a game that this pauses gives the focus to Resume. */
            focus = s == AT_PLAYING ? RESUME : LEVEL;
        } else if (way & 1) focus = LEVEL;
        CHECK(!v->dialog.owner && !same());
        CASE(v->focus == focus && v->tile_focus == tile,s,way,v->focus,focus);
        ms += 2000;
        CHECK(!same());
    }
    return 0;
}

/* Finish the board from what the first opening shows, by reasoning alone. */
static int solve(void) {
    static ReasonWork work;
    static Conclusion found;
    static int8_t seen[LIMIT];
    const Board *b = &g->board;
    int open = 0, safe = b->count;
    for (int i = 0; i < b->count; i++) {
        seen[i] = g->cells[i].open ? (int8_t)g->cells[i].number : UNKNOWN;
        open += g->cells[i].open;
        safe -= g->cells[i].mine;
    }
    while (open < safe) {
        Position p = {b->width,b->count/b->width,b->count-safe,seen,b->count,b->shape};
        CHECK(reason(&p,&work,200000000,&found) == DEDUCED && found.targets > 0);
        for (int i = 0; i < found.targets; i++) {
            int t = found.target[i];
            CHECK(seen[t] == UNKNOWN && g->cells[t].mine == found.mine);
            seen[t] = found.mine ? PROVEN : (int8_t)g->cells[t].number;
            open += !found.mine;
        }
    }
    return 0;
}

static int replaced(void) {
    int proofs = 0;
    static const int chosen[] = {0,1,2,4,5};
    for (int start = 0; start < 4; start++) for (int i = 0; i < 5; i++) for (int from = 0; from < 2; from++) {
        int level = start == 3 ? CUSTOM : start, shape = from;
        Level size = level == CUSTOM ? board_custom(12,9,20) : board_level((Difficulty)level);
        bool practice = from && start != 3;
        CHECK(!deal(size,level,(Shape)shape,practice,(start+i)%2 ? AT_PLAYING : i%4 ? AT_CLEARED : AT_LOST));
        v->flag_mode = true;
        Settings settings = g->settings;
        Score scores[2][4];
        memcpy(scores,g->scores,sizeof scores);
        uint64_t revision = g->revision;
        CHECK(!pick(i%2 ? MOUSE : KEYS,LEVEL,chosen[i]));
        if (v->dialog.owner) push(MOUSE,ACCEPT);
        if (chosen[i] < CUSTOM) {
            level = chosen[i];
            size = board_level((Difficulty)level);
        } else shape = chosen[i]-4;
        const Board *b = &g->board;
        CHECK(!v->dialog.owner && b->state == READY && !b->paused && b->shape == (Shape)shape && g->level == level);
        CHECK(b->width == size.width && b->count == size.width*size.height && b->left == size.mines);
        CHECK(g->revision == revision+1 && writes == 1 && !v->unsaved && !g->entries && !g->new_best);
        for (int j = 0; j < b->count; j++) CHECK(!g->cells[j].open && !g->cells[j].mark && !v->tile_hint[j]);
        CHECK(!*v->headline && !*v->detail && !v->message && !v->offer.owner);
        CHECK(!memcmp(&settings,&g->settings,sizeof settings) && !memcmp(scores,g->scores,sizeof scores));
        CHECK(v->flag_mode && g->practice == practice && v->focus == GRID && !v->tile_focus);
        ms += 7000;
        CHECK(!draw() && im_equal(v->seconds,"000"));
        /* The size that the design's measures give, less its title row. */
        int across = 36*size.width+3*(size.width-1)+12, down = 36*size.height+3*(size.height-1)+12;
        CASE(shape || (v->board_width == PX(across) && v->height == 134+down+40),start,i,v->board_width/IM_ONE,v->height);
        CHECK(window.width == v->width && v->fit == FITTED);
        /* The file already holds this game, before any move. */
        CHECK(game_decode(&twin,disk,length) == SAVE_OK && twin.level == level && twin.board.shape == (Shape)shape);
        CHECK(twin.board.width == size.width && twin.board.count == b->count && twin.board.state == READY);
        v->flag_mode = false;
        v->seed = (uint32_t)(1+start*10+i*2+from);
        int first = b->count/2+size.width/2;
        im_rect r = tile_box(v,first,IM_ONE,0);
        tap(MOUSE,(r.left+r.right)/2,(r.top+r.bottom)/2);
        /* Every size here can be proved, so none may end in the offer of §17. */
        CASE(!v->offer.owner && (b->state == PLAYING || b->state == CLEARED),start,i,from,v->offer.owner != NULL);
        int mines = 0, near[8], n = neighbours((Shape)shape,size.width,b->count,first,near);
        for (int j = 0; j < b->count; j++) mines += g->cells[j].mine;
        CHECK(mines == size.mines && g->cells[first].open && !g->cells[first].mine);
        for (int j = 0; j < n; j++) CHECK(!g->cells[near[j]].mine);
        CHECK(!solve());
        proofs++;
    }
    CHECK(proofs == 4*5*2);
    return 0;
}

static int unsaved(void) {
    static const int chosen[] = {0,1,2,4,5};
    for (int i = 0; i < 5; i++) for (int late = 0; late < 2; late++) {
        CHECK(!easy(AT_PLAYING));
        if (late) CHECK(!pick(MOUSE,LEVEL,chosen[i]) && v->dialog.owner);
        /* The save fails and the player plays on without it. */
        v->unsaved = true;
        session.status = FILE_WRITE_ERROR;
        write_status = FILE_WRITE_ERROR;
        session.continuing = true;
        uint64_t revision = g->revision;
        if (late) push(MOUSE,ACCEPT);
        else CHECK(!pick(MOUSE,LEVEL,chosen[i]));
        CHECK(!v->dialog.owner && !v->menu.open && v->notice && v->focus == ACCEPT);
        CHECK(g->revision == revision && g->board.state == PLAYING && g->level == EASY);
        press(ENTER);
        CHECK(v->notice && g->revision == revision);
        write_status = FILE_SAVED;
        press(ENTER);
        CHECK(!v->notice && !v->unsaved && g->revision == revision);
        CHECK(!pick(MOUSE,LEVEL,chosen[i]) && v->dialog.owner);
        press(ENTER);
        CHECK(g->board.state == READY && g->revision == revision+1);
    }
    /* The chosen game's own first save fails, or another copy is saving. */
    const struct { FileStatus status; const char *reason; } failures[] = {
        {FILE_WRITE_ERROR,"Check free space and write access to"},{FILE_BUSY,"Another copy is saving. Try again shortly."}};
    for (int i = 0; i < 2; i++) {
        CHECK(!easy(AT_READY));
        write_status = failures[i].status;
        CHECK(!pick(MOUSE,LEVEL,1) && writes == 1 && v->notice && im_equal(v->reason,failures[i].reason));
        CHECK(game_decode(&twin,disk,length) == SAVE_OK && twin.level == EASY && twin.board.count == 100);
        CHECK(g->level == MEDIUM && v->focus == ACCEPT && im_equal(control(ACCEPT)->name,"Retry"));
        write_status = FILE_SAVED;
        press(ENTER);
        CHECK(!v->notice && writes == 2 && v->focus == GRID && !v->tile_focus);
        CHECK(game_decode(&twin,disk,length) == SAVE_OK && twin.level == MEDIUM && twin.board.count == 195);
    }
    return 0;
}

/* A paint in this state of the window, and the tick after it. */
static int repaint(im_window_state_kind state, void *handle) {
    im_canvas c = {.pixels=pixels,.scale=1,.width=v->width,.height=v->height-32};
    placement_state = state;
    window.state = NULL; /* only the paint reads the look of a real window */
    view_paint(&window,&c);
    window.state = handle;
    CHECK(!v->failed);
    window.tick(&window);
    return 0;
}

/* Chosen in a maximised window that is closed so. The size of before says
   nothing of the new board, since the player may have changed it. */
static int relaunched(void) {
    static int handle;
    for (int shape = 0; shape < 2; shape++) {
        CHECK(!deal(board_level(EASY),EASY,(Shape)shape,false,AT_READY));
        placed = refuse = true;
        /* The other way is a screen that is too small. */
        im_window_state_kind chosen_in = shape ? IM_WINDOW_NORMAL : IM_WINDOW_MAXIMIZED;
        CHECK(!repaint(chosen_in,&handle));
        CHECK(!pick(MOUSE,LEVEL,1) && v->fit == FIT_ON_RESTORE);
        CHECK(game_decode(&twin,disk,length) == SAVE_OK && twin.level == MEDIUM);
        CHECK(twin.placement.maximized == !shape && twin.placement.unfitted && twin.placement.width == 400);
        window.state = NULL;
        CHECK(window.on_close(&window));
        square_release(v);
        memset(&session,0,sizeof session);
        CHECK(session_init(&session,&window) && g->level == MEDIUM && v->fit == FIT_ON_RESTORE);
        v->clock_ns = sample;
        asked = 0;
        refuse = false;
        CHECK(!repaint(chosen_in,&handle) && !asked);
        CHECK(!repaint(shape ? IM_WINDOW_MINIMIZED : IM_WINDOW_MAXIMIZED,&handle) && !asked && !repaint(IM_WINDOW_NORMAL,&handle));
        CHECK(asked == 1 && asked_width == v->width && asked_height == v->height-32 && v->fit == FITTED);
        /* The file learns it, so a size that the player gives it later stays. */
        window.state = NULL;
        im_canvas c = {.pixels=pixels,.scale=1,.width=v->width,.height=v->height-32};
        window.paint(&window,&c);
        CHECK(!v->failed && v->resize_due);
        ms += 900;
        window.tick(&window);
        CHECK(game_decode(&twin,disk,length) == SAVE_OK && !twin.placement.unfitted && !twin.placement.maximized);
        placed = false;
    }
    return 0;
}

static int refused(void) {
    static int handle;
    for (int maximised = 0; maximised < 2; maximised++) for (int shape = 0; shape < 2; shape++) {
        CHECK(!deal(board_level(EASY),EASY,(Shape)shape,false,AT_READY));
        int width = v->width, height = v->height-32;
        placed = true;
        CHECK(!repaint(maximised ? IM_WINDOW_MAXIMIZED : IM_WINDOW_NORMAL,&handle));
        refuse = true;
        asked = 0;
        CHECK(!pick(MOUSE,LEVEL,1) && g->level == MEDIUM && asked == 1 && v->fit == FIT_ON_RESTORE);
        int want = asked_width, tall = asked_height;
        CHECK(want > width && tall > height && v->width == width);
        /* Laid out and hit in the size that the window has. */
        CHECK(!draw_size(width,height));
        v->flag_mode = true;
        int hits = 0;
        for (int i = 0; i < g->board.count; i++) {
            im_rect r = tile_box(v,i,IM_ONE,0);
            im_fixed x = (r.left+r.right)/2, y = (r.top+r.bottom)/2;
            if (x < 0 || x >= PX(width) || y >= PX(height+32)) continue;
            tap(MOUSE,x,y);
            for (int j = 0; j < g->board.count; j++) CASE(!!g->cells[j].mark == (i == j),shape,i,j,maximised);
            tap(MOUSE,x,y);
            CHECK(!g->cells[i].mark);
            hits++;
        }
        CHECK(hits >= 90 && asked == 1);
        /* Each restore asks again, and nothing else does. */
        CHECK(!repaint(IM_WINDOW_MAXIMIZED,&handle) && asked == 1);
        CHECK(!repaint(IM_WINDOW_NORMAL,&handle) && asked == 2 && v->fit == FIT_ON_RESTORE);
        CHECK(!repaint(IM_WINDOW_NORMAL,&handle) && asked == 2);
        refuse = false;
        CHECK(!repaint(IM_WINDOW_MINIMIZED,&handle) && asked == 2);
        CHECK(!repaint(IM_WINDOW_NORMAL,&handle) && asked == 3 && v->fit == FITTED);
        CHECK(asked_width == want && asked_height == tall && v->width == want);
        CHECK(!repaint(IM_WINDOW_MAXIMIZED,&handle) && !repaint(IM_WINDOW_NORMAL,&handle) && asked == 3);
        window.state = NULL;
        placed = false;
    }
    return 0;
}

static uint32_t pixel(im_fixed x, im_fixed y) {
    int px = (int)((int64_t)x*v->scale/IM_ONE/IM_ONE), py = (int)((int64_t)(y-PX(32))*v->scale/IM_ONE/IM_ONE);
    return pixels[py*row_length+px] & 0xffffff;
}
static bool within(uint32_t a, uint32_t b, int most) {
    for (int s = 0; s < 24; s += 8) {
        int d = (int)(a>>s & 255)-(int)(b>>s & 255);
        if (d > most || d < -most) return false;
    }
    return true;
}
static bool close_to(uint32_t a, uint32_t b) { return within(a,b,2); }
static uint32_t over(uint32_t below, uint32_t colour) {
    uint32_t a = colour>>24, out = 0;
    for (int s = 0; s < 24; s += 8) out |= (((colour>>s & 255)*a+(below>>s & 255)*(255-a)+127)/255)<<s;
    return out;
}

static im_appearance contrast(void) {
    im_appearance high = {0};
    high.palette.theme = IM_CONTRAST;
    high.palette.slot[IM_SLOT_COLOR_WINDOW] = 0xff101820;
    high.palette.slot[IM_SLOT_COLOR_WINDOW_TEXT] = 0xfff0f1f2;
    high.palette.slot[IM_SLOT_COLOR_BUTTON_FACE] = 0xff141414;
    high.palette.slot[IM_SLOT_COLOR_BUTTON_TEXT] = 0xffefefef;
    high.palette.slot[IM_SLOT_COLOR_HIGHLIGHT] = 0xff112299;
    high.palette.slot[IM_SLOT_COLOR_HIGHLIGHT_TEXT] = 0xffeeddbb;
    return high;
}

/* The fill of entry i, clear of its symbol and label, and its ring. */
static uint32_t fill_of(int i) {
    im_fixed x, y;
    row(i,&x,&y);
    return pixel(v->menu_box.left+PX(34),y);
}
static int ring_of(int i) {
    int width = 0;
    for (int d = 1; d <= 12; d++) {
        im_fixed x, y;
        row(i,&x,&y);
        /* From the edge of the row outwards, above its label. */
        uint32_t at = pixel(x,v->menu_box.top+v->menu_rows[i].bounds.top-v->menu.offset-PX(d)/2+IM_ONE/8);
        width += close_to(at,over(v->style.colour[MS_opaqueFlyout],v->style.colour[MS_TextFillColorPrimary]));
    }
    return width;
}

static int painted(void) {
    for (int theme = 0; theme < 3; theme++) for (int k = 0; k < 2; k++) {
        CHECK(!deal(board_level(EASY),EASY,SQUARE,false,AT_READY));
        im_appearance system = theme == 2 ? contrast() : (im_appearance){0};
        style_update(&v->style,&system,theme == 1 ? FORCE_LIGHT : theme ? FOLLOW_SYSTEM : FORCE_DARK);
        scale = k ? 2 : 1;
        CHECK(!draw() && !show(MOUSE,LEVEL) && !draw());
        const uint32_t *c = v->style.colour;
        uint32_t fly = c[MS_opaqueFlyout] & 0xffffff;
        im_fixed x, y;
        for (int i = 0; i < 6; i++) CHECK(close_to(fill_of(i),fly));
        row(1,&x,&y);
        hover(x,y);
        CHECK(!draw());
        if (theme < 2) CHECK(close_to(fill_of(1),over(fly,c[MS_SubtleFillColorSecondary])) && fill_of(1) != fly);
        else CHECK(fill_of(1) == 0x112299);
        CHECK(!ring_of(1) && close_to(fill_of(0),fly) && close_to(fill_of(2),fly));
        send(MOUSE,true,x,y);
        CHECK(!draw());
        if (theme < 2) CHECK(close_to(fill_of(1),over(fly,c[MS_SubtleFillColorTertiary])) && fill_of(1) != fly);
        else CHECK(fill_of(1) == 0x112299);
        CHECK(!ring_of(1));
        im_event e = contact(MOUSE,false,PX(1),PX(500));
        window.event(&window,&e);
        CHECK(v->menu.open);
        window.event(&window,&(im_event){.kind=IM_POINTER_LEAVE});
        press(HOME);
        press(DOWN);
        press(DOWN);
        CHECK(!draw() && ring_of(2) >= 3 && ring_of(2) <= 5 && !ring_of(0) && !ring_of(1));
        CHECK(theme == 2 ? fill_of(2) == 0x112299 && fill_of(1) == 0x101820 : close_to(fill_of(2),fly));
        if (theme == 2) {
            /* The label of the row in focus has the highlight's own text colour. */
            int ink = 0;
            Element *hard = named("Hard");
            for (int j = 0; j < 20; j++) for (int i = 0; i < 40; i++)
                ink += within(pixel(hard->x+PX(i),hard->y+PX(j)),0xeeddbb,48);
            CHECK(ink > 5);
        }
        press(ESCAPE);
    }
    scale = 1;
    return 0;
}

static bool in_view(int i) {
    const im_rect *r = &v->menu_rows[i].bounds;
    im_fixed top = r->top-v->menu.offset, bottom = r->bottom-v->menu.offset, height = v->menu.layout.height;
    bool up = v->menu.offset > 0, down = v->menu.offset < v->menu.layout.extent-height;
    return top >= (up ? PX(16) : 0) && bottom <= height-(down ? PX(16) : 0);
}

static int small(void) {
    static const float scales[] = {1,1.5f,3};
    for (int s = 0; s < 3; s++) for (int more = 0; more < 2; more++) for (int device = 0; device < 3; device++)
        for (int i = 0; i < (more ? 4 : 6); i++) {
            scale = 1;
            CHECK(!deal(board_level(EASY),EASY,HEXAGON,false,AT_READY));
            scale = scales[s];
            CHECK(!draw_size(360,182));
            CHECK(!show(device == 2 ? KEYS : device ? TOUCH : MOUSE,more ? MORE : LEVEL) && !draw_size(360,182));
            im_rect box = v->menu_box;
            CHECK(box.left >= PX(4) && box.top >= PX(36) && box.right <= PX(356) && box.bottom <= PX(210));
            im_fixed x = (box.left+box.right)/2, y = (box.top+box.bottom)/2, x2, y2;
            if (device == 2) {
                press(HOME);
                for (int j = 0; j < i; j++) { press(DOWN); CHECK(in_view(j+1)); }
                CHECK(!draw_size(360,182) && in_view(i));
                press(ENTER);
            } else {
                for (int j = 0; j < 40 && !in_view(i); j++) {
                    int sign = v->menu_rows[i].bounds.top < v->menu.offset+PX(16) ? 1 : -1;
                    if (device) {
                        /* From an entry, since the line between two is none. */
                        for (int k = 0; k < (int)v->menu.count; k++) if (in_view(k)) row(k,&x,&y);
                        send(TOUCH,true,x,y);
                        im_event e = contact(TOUCH,true,x,y+PX(sign*20));
                        e.kind = IM_TOUCH_MOVE;
                        window.event(&window,&e);
                        send(TOUCH,false,x,y+PX(sign*20));
                    } else {
                        im_event e = contact(MOUSE,false,x,y);
                        e.kind = IM_POINTER_WHEEL;
                        e.mouse_button = 0;
                        e.dy = 60*sign;
                        window.event(&window,&e);
                    }
                    CHECK(v->menu.open);
                }
                CASE(in_view(i),s,device,i,v->menu.offset/IM_ONE);
                row(i,&x2,&y2);
                tap(device,x2,y2);
            }
            CHECK(!v->menu.open);
            if (more || i == 3) CHECK(im_equal(v->entry,more ? more_names[i] : level_names[3]));
            else CHECK(i < 3 ? g->level == i : g->board.shape == (Shape)(i-4));
        }
    scale = 1;
    /* A pointer that comes straight to the edge and rests there scrolls on a still board. */
    scale = 1;
    CHECK(!easy(AT_READY) && !draw_size(360,182) && !show(MOUSE,LEVEL) && !draw_size(360,182));
    im_rect box = v->menu_box;
    hover(box.right+PX(20),box.top+PX(20));
    CHECK(hover((box.left+box.right)/2,box.bottom-PX(6)) && !v->menu.offset);
    im_canvas c = {.pixels=pixels,.scale=1,.width=360,.height=182};
    for (int i = 0; i < 40; i++) {
        next_frame = 0;
        view_paint(&window,&c);
        CHECK(!v->failed && next_frame && next_frame <= 60);
        ms += next_frame;
        window.tick(&window);
        if (v->menu.offset == v->menu.layout.extent-v->menu.layout.height) break;
    }
    CHECK(v->menu.offset == v->menu.layout.extent-v->menu.layout.height && in_view(5));
    return 0;
}

static int inked(const Element *e, uint32_t colour) {
    int n = 0;
    for (im_fixed y = e->y; y < e->y+e->height; y += IM_ONE) for (im_fixed x = e->x; x < e->x+e->width; x += IM_ONE)
        n += close_to(pixel(x,y),colour);
    return n;
}

static int dialog(void) {
    static const float scales[] = {1,1.5f,3};
    for (int s = 0; s < 3; s++) for (int low = 0; low < 2; low++) for (int device = 0; device < 4; device++)
        for (int accept = 0; accept < 2; accept++) {
            scale = 1;
            int theme = (device+s)%3;
            CHECK(!easy(AT_PLAYING));
            scale = scales[s];
            im_appearance system = theme == 2 ? contrast() : (im_appearance){0};
            style_update(&v->style,&system,theme == 1 ? FORCE_LIGHT : theme ? FOLLOW_SYSTEM : FORCE_DARK);
            const uint32_t *c = v->style.colour;
            int w = low ? 360 : v->width, h = low ? 182 : v->height-32;
            CHECK(!draw_size(w,h));
            uint32_t plain = pixel(PX(3),PX(h-3)), title_row = pixel(PX(w/2),PX(33));
            CHECK(!pick(device,LEVEL,1) && v->dialog.owner && !draw_size(w,h));
            uint64_t revision = g->revision;
            Element *panel = named("dlg"), *title = named("Start a Medium game?"), *body = named("This board and its time will be lost.");
            Element *yes = control(ACCEPT), *no = control(ALTERNATE);
            CHECK(panel->width == PX(low ? 336 : 360) && panel->x >= PX(12) && panel->x+panel->width <= PX(w-12));
            CHECK(panel->y >= PX(36) && panel->y+panel->height <= PX(h+28));
            CHECK(title->height == PX(28) && title->size == 20 && title->weight == 600 && title->x == panel->x+PX(24));
            CHECK(body->y >= title->y+title->height && body->y+body->height <= yes->y && body->size == 14);
            CHECK(yes->width == no->width && yes->height == PX(32) && no->x == yes->x+yes->width+PX(8));
            CHECK(low || (title->y == panel->y+PX(24) && yes->width == PX(152) && panel->height == PX(189)));
            CHECK(yes->x == panel->x+PX(24) && no->x+no->width == panel->x+panel->width-PX(24));
            CHECK(no->y+no->height < panel->y+panel->height);
            /* Smoke outside, the panel's own colours inside, and the words on it. */
            if (!low) CHECK(close_to(pixel(PX(3),PX(h-3)),theme == 2 ? 0x101820 : over(plain,c[MS_SmokeFillColorDefault])));
            CHECK(pixel(PX(w/2),PX(33)) != title_row || theme == 2);
            uint32_t base = c[MS_SolidBackgroundFillColorBase] & 0xffffff, upper = over(base,c[MS_dialogtop]);
            CHECK(close_to(pixel(panel->x+PX(12),title->y+PX(14)),upper));
            CHECK(close_to(pixel(panel->x+PX(12),no->y+PX(16)),base));
            uint32_t ink = over(upper,c[MS_TextFillColorPrimary]);
            CHECK(inked(title,ink) > 40 && inked(body,ink) > 20);
            /* The ring belongs to the keyboard. */
            im_fixed x, y;
            bool ring = close_to(pixel(yes->x+yes->width/2,yes->y-PX(2)),ink);
            CHECK(ring == (device == KEYS) && v->focus == ACCEPT);
            if (device == KEYS && accept) {
                /* A press on the panel takes the ring away and answers nothing. */
                tap(MOUSE,title->x+PX(4),title->y+PX(14));
                CHECK(v->dialog.owner && !v->keyboard && !draw_size(w,h));
                yes = control(ACCEPT);
                CHECK(!close_to(pixel(yes->x+yes->width/2,yes->y-PX(2)),ink));
            }
            Control wanted = accept ? ACCEPT : ALTERNATE, other = accept ? ALTERNATE : ACCEPT;
            if (device == KEYS) {
                if (!accept) {
                    press(TAB);
                    CHECK(v->focus == ALTERNATE);
                    press(LEFT);
                    CHECK(v->focus == ACCEPT);
                    press(RIGHT);
                    CHECK(v->focus == ALTERNATE && !draw_size(w,h));
                    CHECK(close_to(pixel(no->x+no->width/2,no->y-PX(2)),ink));
                }
                window.event(&window,&(im_event){.kind=IM_KEY_DOWN,.key=ENTER,.key_repeat=true});
                CHECK(v->dialog.owner);
                press(s & 1 ? SPACE : ENTER);
            } else {
                middle(control(wanted),&x,&y);
                im_fixed corner = control(wanted)->x+PX(12);
                uint32_t rest = pixel(corner,y);
                if (device == MOUSE) {
                    hover(x,y);
                    CHECK(!draw_size(w,h) && v->hover == wanted);
                    uint32_t on = pixel(corner,y);
                    send(device,true,x,y);
                    CHECK(!draw_size(w,h) && v->pressed == wanted);
                    uint32_t down = pixel(corner,y);
                    CHECK(theme == 2 || (rest != on && on != down));
                } else send(device,true,x,y);
                im_fixed x2, y2;
                middle(control(other),&x2,&y2);
                im_event e = contact(device,true,x2,y2);
                e.kind = device ? IM_TOUCH_MOVE : IM_POINTER_MOVE;
                window.event(&window,&e);
                send(device,false,x2,y2);
                CHECK(v->dialog.owner && g->revision == revision);
                send(device,true,x,y);
                e = contact(device,true,x,y);
                e.kind = device ? IM_TOUCH_CANCEL : IM_POINTER_CANCEL;
                window.event(&window,&e);
                send(device,false,x,y);
                CHECK(v->dialog.owner && g->revision == revision);
                tap(device,PX(2),PX(h));
                CHECK(v->dialog.owner && !draw_size(w,h));
                CHECK(!close_to(pixel(yes->x+yes->width/2,yes->y-PX(2)),ink));
                tap(device,x,y);
            }
            CHECK(!v->dialog.owner && g->revision == revision+accept && g->board.state == (accept ? READY : PLAYING));
            CHECK(g->level == (accept ? MEDIUM : EASY));
            if (device < KEYS) send(device,false,x,y);
            CHECK(g->revision == revision+accept);
        }
    scale = 1;
    return 0;
}

/* All parts, or only the one that is named. */
int im_main(void) {
    static const struct { const wchar_t *name; int (*run)(void); } parts[] = {
        {L"entries",entries},
        {L"keyboard",keyboard},
        {L"pointer",pointer},
        {L"modal",modal},
        {L"interruptions",interruptions},
        {L"question",question},
        {L"replaced",replaced},
        {L"unsaved",unsaved},
        {L"refused",refused},
        {L"relaunched",relaunched},
        {L"painted",painted},
        {L"small",small},
        {L"dialog",dialog},
    };
    bool one = false;
    for (unsigned i = 0; i < sizeof parts/sizeof *parts; i++) one |= im_has_argument(parts[i].name);
    for (unsigned i = 0; i < sizeof parts/sizeof *parts; i++)
        if (!one || im_has_argument(parts[i].name)) CHECK(!parts[i].run());
    square_release(v);
    return 0;
}
