#pragma once
/* A whole session on a made up window, file and clock, driven by the events
   that Windows sends. For tests that own the program's one session. */
#include "session.h"
#include "board_view.h"
#include "fixture.h"
#include "play.h"
#include <impossible/text.h>

#define CHECK(test) do { if (!(test)) { im_print(#test "\n"); return 1; } } while (0)
/* The same in a table, with the numbers of the case that failed. */
#define CASE(test,a,b,c,d) do { if (!(test)) { failed_case(a,b,c,d); im_print(#test "\n"); return 1; } } while (0)
static inline void failed_case(int a, int b, int c, int d) {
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
       RIGHT = 39, DOWN = 40, F2 = 113, F10 = 121, WIDE = 1600, TALL = 2000 };
enum { MOUSE, TOUCH, PEN, KEYS };
static Session session;
static View *const v = &session.view;
static Game *const g = &session.view.game;
static im_window window;
static uint8_t disk[SAVE_MAX];
static int length, writes;
static FileStatus write_status = FILE_SAVED;
static bool write_unread; /* the new file cannot be read back */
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
bool test_min_size(im_window *w, int width, int height) {
    w->min_width = width;
    w->min_height = height;
    return w == &window;
}
static int placement_height = 600, placement_dpi = 96;
bool test_placement(const im_window *w, im_window_placement *p) {
    if (w != &window || !placed) return false;
    *p = (im_window_placement){100,100,400,placement_height,placement_dpi,placement_state};
    return true;
}
bool test_no_monitor(unsigned index, im_monitor *out) {
    (void)index; (void)out;
    return false;
}
static inline int64_t sample(void) { return ms*1000000; }

FileStatus file_load(Game *game) {
    return length && game_decode(game,disk,length) == SAVE_OK ? FILE_LOADED : FILE_MISSING;
}

FileStatus file_save_recovering(const Game *game, uint64_t now, FileWork *work, bool *archived) {
    writes++;
    *archived = false;
    work->unverified = write_unread;
    if (write_status == FILE_SAVED) length = game_encode(game,now,disk,sizeof disk);
    return length ? write_status : FILE_WRITE_ERROR;
}

/* Which game the menu finds. */
enum { AT_READY, AT_PLAYING, AT_PAUSED, AT_CLEARED, AT_LOST, SITUATIONS };

static inline int draw_size(int width, int height) {
    row_length = (int)(width*scale);
    im_canvas c = {.full_redraw=true,.pixels=pixels,.scale=scale,.width=row_length,.height=(int)(height*scale)};
    CHECK(c.width <= WIDE && c.height <= TALL);
    CHECK(view_draw(v,&c,true,false,32) && !v->failed);
    return 0;
}

static inline int draw(void) { return draw_size(v->width,v->height-32); }

/* Start the program on the file that is there. */
static inline int start_with(int theme) {
    square_release(v);
    memset(&session,0,sizeof session);
    write_status = FILE_SAVED;
    CHECK(session_init(&session,&window) && g->settings.theme == theme);
    v->clock_ns = sample;
    style_update(&v->style,&(im_appearance){0},FORCE_DARK);
    v->now = (uint64_t)ms;
    return 0;
}

static inline int start(void) { return start_with(1); }

static inline int enter(const Game *made) {
    length = game_encode(made,ms,disk,sizeof disk);
    CHECK(length);
    return start();
}

static inline int deal(Level size, int level, Shape shape, bool practice, int situation) {
    static Game made;
    static uint8_t map[960];
    memset(&made,0,sizeof made);
    int count = size.width*size.height;
    for (int i = 0; i < count; i++) map[i] = i < size.mines;
    made.settings = (Settings){.theme=1,.questions=1,.timer=1,.animations=1};
    made.scores[1][ALL_LEVELS] = made.scores[1][MEDIUM] = (Score){5,3,2,2,71,300};
    if (situation == AT_READY) CHECK(game_ready(&made,size,level,shape,practice));
    else {
        CHECK(fixture_start(&made,size,level,shape,practice,map,count));
        CHECK(game_move(&made,size.mines+1,OPEN,ms));
        if (situation == AT_LOST) CHECK(game_move(&made,0,OPEN,ms));
        for (int i = size.mines; situation == AT_CLEARED && i < count; i++)
            if (!made.cells[i].open) CHECK(game_move(&made,i,OPEN,ms));
    }
    CHECK(!enter(&made));
    if (situation == AT_PLAYING) CHECK(view_pause(v,false));
    CHECK(!v->notice && g->board.state == (situation == AT_READY ? READY : situation == AT_CLEARED ? CLEARED :
                                          situation == AT_LOST ? LOST : PLAYING));
    writes = 0;
    return draw();
}

static inline int easy(int situation) { return deal(board_level(EASY),EASY,SQUARE,false,situation); }

static inline bool key(int k, bool down) {
    return window.event(&window,&(im_event){.kind=down ? IM_KEY_DOWN : IM_KEY_UP,.key=k});
}
static inline void press(int k) { key(k,true); key(k,false); }
static inline bool letter(uint32_t c) { return window.event(&window,&(im_event){.kind=IM_TEXT_INPUT,.codepoint=c}); }

static inline im_event contact(int device, bool down, im_fixed x, im_fixed y) {
    return (im_event){.kind=device == MOUSE ? (down ? IM_POINTER_DOWN : IM_POINTER_UP) : down ? IM_TOUCH_DOWN : IM_TOUCH_UP,
        .x=(int)((int64_t)x*v->scale/IM_ONE/IM_ONE),.y=(int)((int64_t)(y-PX(32))*v->scale/IM_ONE/IM_ONE),
        .pointer_kind=device == TOUCH ? IM_POINTER_KIND_TOUCH : device == PEN ? IM_POINTER_KIND_PEN : IM_POINTER_KIND_MOUSE,
        .pointer_id=device,.mouse_button=device == MOUSE ? IM_MOUSE_BUTTON_PRIMARY : 0,
        .mouse_buttons=device == MOUSE && down ? IM_MOUSE_BUTTON_MASK_PRIMARY : 0};
}
static inline bool send(int device, bool down, im_fixed x, im_fixed y) {
    im_event e = contact(device,down,x,y);
    return window.event(&window,&e);
}
static inline void tap(int device, im_fixed x, im_fixed y) { send(device,true,x,y); send(device,false,x,y); }
static inline int timed(int device, uint32_t at, im_fixed x, im_fixed y, bool second) {
    im_event e = contact(device,true,x,y);
    e.timestamp_ms = at;
    e.is_double_click = second && device == MOUSE;
    window.event(&window,&e);
    e = contact(device,false,x,y);
    e.timestamp_ms = at+80;
    window.event(&window,&e);
    return 0;
}
static inline bool hover(im_fixed x, im_fixed y) {
    im_event e = contact(MOUSE,false,x,y);
    e.kind = IM_POINTER_MOVE;
    e.mouse_button = 0;
    return window.event(&window,&e);
}

static inline Element *control(Control id) {
    for (int i = 0; i < v->count; i++) if (v->items[i].control == id) return &v->items[i];
    return NULL;
}
static inline void middle(const Element *e, im_fixed *x, im_fixed *y) {
    *x = e->x+e->width/2;
    *y = e->y+e->height/2-PX(v->scroll);
}
static inline void push(int device, Control id) {
    im_fixed x, y;
    middle(control(id),&x,&y);
    tap(device,x,y);
}
static inline void row(int i, im_fixed *x, im_fixed *y) {
    const im_rect *r = &v->menu_rows[i].bounds;
    *x = v->menu_box.left+(r->left+r->right)/2;
    *y = v->menu_box.top+(r->top+r->bottom)/2-v->menu.offset;
}
static inline Element *named(const char *name) {
    for (int i = v->count-1; i >= 0; i--) if (im_equal(v->items[i].name,name)) return &v->items[i];
    return NULL;
}

/* Open one of the menus and choose its entry i. */
static inline int show(int device, Control button) {
    if (device < KEYS) push(device,button);
    else {
        press(ALT);
        if (button == MORE) press(RIGHT);
        press(ENTER);
    }
    CHECK(v->menu.open && v->menu_button == button);
    return 0;
}
static inline int pick(int device, Control button, int i) {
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

static inline int checked(int i) {
    /* The check stands in the row's own 32 DIPs. */
    im_fixed x, y;
    row(i,&x,&y);
    for (int j = v->menu_first; j < v->count; j++) {
        const Element *e = &v->items[j];
        if (e->icon == IM_ICON_CHECKMARK && e->y < y && e->y+e->height > y) return 1;
    }
    return 0;
}

static Game twin;

/* A paint in this state of the window, and the tick after it. */
static inline int repaint(im_window_state_kind state, void *handle) {
    im_canvas c = {.full_redraw=true,.pixels=pixels,.scale=1,.width=v->width,.height=v->height-32};
    placement_state = state;
    window.state = NULL; /* only the paint reads the look of a real window */
    view_paint(&window,&c);
    window.state = handle;
    CHECK(!v->failed);
    window.tick(&window);
    return 0;
}

static uint8_t before[SAVE_MAX], after[SAVE_MAX];
static inline int follow(void) {
    int n = game_encode(g,ms,before,sizeof before);
    CHECK(n && game_decode(&twin,before,n) == SAVE_OK);
    if (g->board.state == PLAYING && !g->board.paused) CHECK(board_pause(&twin.board,false,ms));
    return 0;
}
static inline int same(void) {
    int n = game_encode(&twin,ms,before,sizeof before);
    CHECK(n && n == game_encode(g,ms,after,sizeof after) && !memcmp(before,after,n));
    CHECK(board_elapsed(&twin.board,ms) == board_elapsed(&g->board,ms));
    return 0;
}

static inline uint32_t pixel(im_fixed x, im_fixed y) {
    int px = (int)((int64_t)x*v->scale/IM_ONE/IM_ONE), py = (int)((int64_t)(y-PX(32))*v->scale/IM_ONE/IM_ONE);
    return pixels[py*row_length+px] & 0xffffff;
}
static inline bool within(uint32_t a, uint32_t b, int most) {
    for (int s = 0; s < 24; s += 8) {
        int d = (int)(a>>s & 255)-(int)(b>>s & 255);
        if (d > most || d < -most) return false;
    }
    return true;
}
static inline bool close_to(uint32_t a, uint32_t b) { return within(a,b,2); }
static inline uint32_t over(uint32_t below, uint32_t colour) {
    uint32_t a = colour>>24, out = 0;
    for (int s = 0; s < 24; s += 8) out |= (((colour>>s & 255)*a+(below>>s & 255)*(255-a)+127)/255)<<s;
    return out;
}

static inline im_appearance contrast(void) {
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
