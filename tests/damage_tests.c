/* A partial paint against a twin that draws everything, with kept squares of
   its own, at the same moment. */
#define test_frame harness_frame
#include "harness.h"
#undef test_frame
#include "damage.h"
#include "motion.h"
#include "zoom.h"

#undef im_alloc
IM_MEMORY void *im_alloc(size_t bytes);
static int allocations = -1, refused; /* no limit */
static bool alone; /* one request is refused, and not those after it */
void *test_alloc(size_t bytes) {
    if (!allocations) {
        refused++;
        if (alone) allocations = -1;
        return NULL;
    }
    if (allocations > 0) allocations--;
    return im_alloc(bytes);
}

/* A paint within a paint, where the program calls Windows. */
enum { NOWHERE, AT_START, AT_MIDDLE, AT_END };
static int nest;
static void nest_here(int place);

bool test_frame(im_window *w, uint32_t delay) {
    nest_here(AT_END);
    return harness_frame(w,delay);
}

static im_appearance windows_look;
bool test_appearance(const im_window *w, im_appearance *out) {
    (void)w;
    nest_here(AT_START);
    *out = windows_look;
    return true;
}

static im_dirty_rect asked_for[PARTS];
static int asks, refuse_ask = -1;
bool test_damage(im_window *w, int left, int top, int right, int bottom) {
    if (asks == refuse_ask) return false;
    if (asks < PARTS) asked_for[asks++] = (im_dirty_rect){left,top,right,bottom};
    return w == &window;
}

enum { FRAME = WIDE*TALL };
static uint32_t twin_pixels[FRAME];
static uint32_t elsewhere[FRAME];
static uint32_t *buffer = pixels;
static int wide, high; /* of the client, in pixels */
static uint32_t seed;
static unsigned chance(unsigned n) {
    seed ^= seed<<13; seed ^= seed>>17; seed ^= seed<<5;
    return seed%n;
}

static im_appearance look(int theme) {
    im_appearance a = {0};
    if (theme < 2) {
        im_appearance_defaults(&a);
        a.palette.theme = theme ? IM_LIGHT : IM_DARK;
        return a;
    }
    /* Windows' own four, by their window, text, button, highlight, highlighted text and grey. */
    static const uint32_t four[][6] = {
        {0x2d3236,0xffffff,0x2d3236,0xd6b4fd,0x2b2b2b,0xa6a6a6}, {0x000000,0xffffff,0x000000,0x8ee3f0,0x263b50,0xa6a6a6},
        {0x202020,0xffffff,0x202020,0x7ed1ff,0x202020,0xa6a6a6}, {0xfffaef,0x3d3d3d,0xfffaef,0x903909,0xfff5e3,0x676767}};
    const uint32_t *c = four[theme-2];
    im_appearance_defaults(&a);
    a.palette.theme = IM_CONTRAST;
    static const int slots[] = {IM_SLOT_COLOR_WINDOW,IM_SLOT_COLOR_WINDOW_TEXT,IM_SLOT_COLOR_BUTTON_FACE,
                                IM_SLOT_COLOR_HIGHLIGHT,IM_SLOT_COLOR_HIGHLIGHT_TEXT,IM_SLOT_COLOR_GRAY_TEXT};
    for (int i = 0; i < 6; i++) a.palette.slot[slots[i]] = c[i] | 255u<<24;
    a.palette.slot[IM_SLOT_COLOR_BUTTON_TEXT] = c[1] | 255u<<24;
    return a;
}

static im_canvas canvas(void);
static uint32_t inner[FRAME];
static int nested;
static void nest_here(int place) {
    if (nest != place) return;
    nest = NOWHERE;
    nested++;
    im_canvas c = canvas();
    c.pixels = inner;
    view_paint(&window,&c);
}
static void *(*real_alloc)(void *ctx, size_t size);
static void *nesting_alloc(void *ctx, size_t size) {
    nest_here(AT_MIDDLE);
    return real_alloc(ctx,size);
}

static im_canvas canvas(void) {
    return (im_canvas){.pixels=buffer,.width=wide,.height=high,.scale=scale,.full_redraw=true,.dirty={0,0,wide,high}};
}

/* What one paint has to look like. Nothing of the program's state is left changed. */
static bool draw_twin(uint32_t *to) {
    static Picture kept;
    static struct Fade *fading[960];
    kept = v->picture;
    struct BoardCache *cache = v->cache;
    bool partial = v->partial, retain = v->retain;
    int parts = v->part_count, draws = v->tile_draws;
    static im_dirty_rect was[PARTS];
    memcpy(was,v->parts,sizeof was);
    memcpy(fading,v->motion.fading,sizeof fading);
    memset(v->motion.fading,0,sizeof fading);
    v->cache = NULL;
    v->retain = false;
    im_canvas c = canvas();
    c.pixels = to;
    bool ok = view_draw(v,&c,window.active,window.backdrop_active,v->caption_live ? 0 : 32);
    square_release(v);
    v->retain = retain;
    v->cache = cache;
    memcpy(v->motion.fading,fading,sizeof fading);
    memcpy(v->parts,was,sizeof was);
    v->picture = kept;
    v->partial = partial;
    v->part_count = parts;
    v->tile_draws = draws;
    return ok;
}

static int differs(const uint32_t *a, const uint32_t *b) {
    for (int i = 0; i < wide*high; i++) if (a[i] != b[i]) return i+1;
    return 0;
}

static int64_t drawn_pixels(void) {
    int64_t n = 0;
    for (int i = 0; i < v->part_count; i++)
        n += (int64_t)(v->parts[i].right-v->parts[i].left)*(v->parts[i].bottom-v->parts[i].top);
    return v->partial ? n : (int64_t)wide*high;
}

static int partials, wholes;
static int paint(void) {
    im_canvas c = canvas();
    view_paint(&window,&c);
    CHECK(!v->failed && !window.failed);
    if (v->partial) partials++; else wholes++;
    for (int i = 0; i < v->part_count && v->partial; i++) for (int j = 0; j < i; j++) {
        im_dirty_rect a = v->parts[i], b = v->parts[j];
        CHECK(a.left >= b.right || b.left >= a.right || a.top >= b.bottom || b.top >= a.bottom);
    }
    return 0;
}

static int same_as_twin(int step, int what) {
    CHECK(draw_twin(twin_pixels));
    int at = differs(buffer,twin_pixels);
    CASE(!at,step,what,at ? (at-1)%wide : 0,at ? (at-1)/wide : 0);
    return 0;
}

static int check(int step, int what) {
    CHECK(!paint() && !same_as_twin(step,what));
    return 0;
}

static void fit_client(void) {
    wide = (int)(v->width*scale);
    high = (int)((v->height-32+(v->caption_live ? v->caption_height : 0))*scale);
    if (wide > WIDE) wide = WIDE;
    if (high > TALL) high = TALL;
}

static int begin(Level size, int level, Shape shape, bool practice, int situation) {
    scale = 1;
    buffer = pixels;
    windows_look = look(0);
    CHECK(!deal(size,level,shape,practice,situation));
    window.active = true; /* a start clears the window */
    window.backdrop_active = false;
    g->settings.theme = 0; /* as Windows has it */
    fit_client();
    return check(0,0);
}

static bool at_point(int kind, int x, int y, int device, int button, int held) {
    im_event e = {.kind=(im_event_kind)kind,.x=x,.y=y,.pointer_id=(uint32_t)device,.scale=scale,
        .pointer_kind=device == TOUCH ? IM_POINTER_KIND_TOUCH : device == PEN ? IM_POINTER_KIND_PEN : IM_POINTER_KIND_MOUSE,
        .mouse_button=(im_mouse_button)button,.mouse_buttons=(uint32_t)held,.timestamp_ms=(uint32_t)ms};
    return window.event(&window,&e);
}

static void anywhere(int *x, int *y) {
    im_rect r = {0};
    unsigned kind = chance(8);
    if (kind < 4 && !v->notice && !v->dialog.owner) {
        r = tile_box(v,(int)chance((unsigned)g->board.count),v->scale,32);
    } else if (kind < 7 && v->count) {
        for (int tries = 0; tries < 20; tries++) {
            const Element *e = &v->items[chance((unsigned)v->count)];
            r = view_bounds(e,v->scale,32);
            if (e->control && e->control != GRID) break;
        }
    } else r = (im_rect){0,0,PX(wide),PX(high)};
    *x = r.left/IM_ONE+(int)chance((unsigned)((r.right-r.left)/IM_ONE)+1);
    *y = r.top/IM_ONE+(int)chance((unsigned)((r.bottom-r.top)/IM_ONE)+1)+
         (v->caption_live ? (int)(v->caption_height*scale) : 0);
}

static int down_x, down_y, down_device = -1, down_button;
static void something(int what) {
    static const int keys[] = {TAB,ENTER,ESCAPE,SPACE,LEFT,UP,RIGHT,DOWN,LEFT,UP,RIGHT,DOWN,HOME,END,'F','P','H','Z',F10,ALT};
    int x, y;
    anywhere(&x,&y);
    if (what < 40) at_point(IM_POINTER_MOVE,x,y,MOUSE,0,0);
    else if (what < 62) {
        down_device = what < 56 ? MOUSE : what < 59 ? TOUCH : PEN;
        down_button = down_device == MOUSE ? (chance(3) ? IM_MOUSE_BUTTON_PRIMARY : IM_MOUSE_BUTTON_SECONDARY) : 0;
        down_x = x; down_y = y;
        at_point(down_device == MOUSE ? IM_POINTER_DOWN : IM_TOUCH_DOWN,x,y,down_device,down_button,
                 down_button == IM_MOUSE_BUTTON_PRIMARY ? IM_MOUSE_BUTTON_MASK_PRIMARY : down_button ? IM_MOUSE_BUTTON_MASK_SECONDARY : 0);
    } else if (what < 78) {
        if (down_device < 0) return;
        if (!chance(6)) { down_x = x; down_y = y; }
        at_point(down_device == MOUSE ? IM_POINTER_UP : IM_TOUCH_UP,down_x,down_y,down_device,down_button,0);
        down_device = -1;
    } else if (what < 92) press(keys[chance(sizeof keys/sizeof *keys)]);
    else if (what == 92) press(F2);
    else if (what == 93) at_point(IM_POINTER_LEAVE,0,0,MOUSE,0,0);
    else if (what == 94) {
        window.active = !window.active;
        window.event(&window,&(im_event){.kind=IM_WINDOW_ACTIVE_CHANGED,.active=window.active});
    } else if (what == 95) windows_look = look((int)chance(6));
    else if (what == 96) {
        static const float scales[] = {1,1.25f,1.5f,3};
        scale = scales[chance(g->board.width > 10 ? 3 : 4)]; /* a larger board at 300 percent is no window */
        window.event(&window,&(im_event){.kind=IM_DPI_CHANGED,.scale=scale});
        fit_client();
    } else if (what == 97) {
        if (chance(2)) fit_client();
        else { high = high*(int)(75+chance(35))/100; if (high > TALL) high = TALL; if (high < 260*scale) high = (int)(260*scale); }
    } else if (what == 98) {
        if (chance(2)) windows_look.transparency_enabled = !windows_look.transparency_enabled;
        else window.backdrop_active = !window.backdrop_active;
    } else windows_look.reduced_animation = !windows_look.reduced_animation;
}

/* Any input in any order, several before one paint or none. */
static int chances(void) {
    for (int run = 0; run < 6; run++) {
        seed = 2463534242u+(uint32_t)run*7919;
        int level = run/2;
        CHECK(!begin(board_level((Difficulty)level),level,(Shape)(run%2),run >= 4,AT_READY));
        partials = wholes = 0;
        if (run%3 == 1) {
            v->caption_live = true;
            v->caption_height = 36;
            v->insets = (im_caption_metrics){.right_inset=138,.dpi=96};
            fit_client();
        }
        for (int i = 0; i < 170; i++) {
            for (unsigned n = 1+chance(3); n--;) {
                int what = (int)chance(100);
                something(what);
                if (chance(3)) ms += chance(4) ? chance(40) : chance(700);
            }
            if (next_frame && !chance(3)) { ms += next_frame; window.tick(&window); }
            if (check(run*10000+i,0)) return 1;
        }
        CASE(partials > 60 && wholes > 3,run,partials,wholes,0);
    }
    return 0;
}

/* How little is drawn, for what a player does most. */
static int little(void) {
    static const float scales[] = {1,1.5f};
    for (int level = 0; level < 3; level++) for (int shape = 0; shape < 2; shape++) for (int j = 0; j < 2; j++) {
        CHECK(!begin(board_level((Difficulty)level),level,(Shape)shape,false,AT_READY));
        scale = scales[j];
        fit_client();
        CHECK(!check(1,0) && v->partial == !j); /* at 1 it is the picture that is there */
        im_rect r = tile_box(v,0,v->scale,32);
        int64_t side = (r.right-r.left)/IM_ONE+6;
        at_point(IM_POINTER_MOVE,(r.left+r.right)/2/IM_ONE,(r.top+r.bottom)/2/IM_ONE,MOUSE,0,0);
        CHECK(!check(2,0));
        CASE(v->partial && drawn_pixels() <= 2*side*side && drawn_pixels() > 0,level,shape,(int)drawn_pixels(),(int)(side*side));
        CHECK(!check(3,0) && v->partial && !v->part_count);
        at_point(IM_POINTER_DOWN,(r.left+r.right)/2/IM_ONE,(r.top+r.bottom)/2/IM_ONE,MOUSE,1,1);
        CHECK(!check(4,0));
        CASE(v->partial && v->part_count && drawn_pixels() <= 4*side*side,level,shape,(int)drawn_pixels(),(int)(side*side));
        /* From the pointer to the keys and back only the ring of the square comes and goes. */
        im_rect other = tile_box(v,5,v->scale,32);
        for (int turn = 0; turn < 3; turn++) {
            at_point(IM_POINTER_UP,(other.left+other.right)/2/IM_ONE,(other.top+other.bottom)/2/IM_ONE,MOUSE,1,0); /* no move: let go elsewhere */
            CHECK(!check(5,turn) && !v->keyboard);
            press(RIGHT);
            CHECK(!check(6,turn) && v->keyboard);
            CASE(v->partial && v->part_count && drawn_pixels() <= 4*side*side,level,shape,turn,(int)(drawn_pixels()/(side*side)));
            at_point(IM_POINTER_DOWN,(r.left+r.right)/2/IM_ONE,(r.top+r.bottom)/2/IM_ONE,MOUSE,1,1);
            CHECK(!check(7,turn) && !v->keyboard);
            CASE(v->partial && v->part_count && drawn_pixels() <= 4*side*side,level,shape,turn,(int)(drawn_pixels()/(side*side)));
        }
    }
    /* A new board between two paints can show another number, or another picture on its way out, on the same square. */
    CHECK(!begin(board_level(EASY),EASY,SQUARE,false,AT_PLAYING));
    CHECK(g->cells[15].open && g->cells[15].number == 3 && !check(5,0));
    g->cells[15].number = 5;
    CHECK(!check(6,0) && v->partial && v->part_count);
    g->settings.animations = 1;
    v->focus = GRID;
    v->tile_focus = 99;
    press(ENTER);
    CHECK(!check(7,0));
    for (int i = 0; i < 3; i++) { ms += 30; window.tick(&window); CHECK(!check(8,i)); }
    int moving = 0;
    for (int i = 0; i < g->board.count; i++) if (motion_share(v,i) > 0 && motion_share(v,i) < MOVED && !v->motion.was[i]) {
        v->motion.was[i] = FLAG;
        moving++;
    }
    CASE(moving,moving,0,0,0);
    CHECK(!check(9,0));
    return 0;
}

/* Pixels that are not those of the last picture. */
static int not_the_last(void) {
    CHECK(!begin(board_level(EASY),EASY,SQUARE,false,AT_READY));
    CHECK(!check(1,0) && v->partial);
    buffer = elsewhere;
    CHECK(!check(2,0) && !v->partial && !check(3,0) && v->partial);
    buffer = pixels;
    CHECK(!check(4,0) && !v->partial);
    /* A failed paint, and the next one. */
    im_host host = v->host;
    v->host.alloc = NULL;
    windows_look = look(1);
    im_canvas c = canvas();
    view_paint(&window,&c);
    CHECK(window.failed && v->failed);
    window.failed = false;
    v->host = host;
    CHECK(!check(5,0) && !v->partial);
    return 0;
}

/* A menu stands on its shadow, over a backdrop too. */
static int shadow(void) {
    for (int backdrop = 0; backdrop < 2; backdrop++) {
        CHECK(!begin(board_level(EASY),EASY,SQUARE,false,AT_READY));
        window.backdrop_active = backdrop;
        CHECK(!check(1,backdrop));
        memcpy(elsewhere,pixels,(size_t)wide*high*sizeof *pixels);
        CHECK(!show(MOUSE,LEVEL) && !check(2,backdrop));
        im_rect r = view_bounds(&v->items[v->menu_first],v->scale,32);
        int at = (r.bottom/IM_ONE+6)*wide+(r.left+r.right)/2/IM_ONE;
        CASE((pixels[at] & 255) < (elsewhere[at] & 255),backdrop,at,0,0);
        press(ESCAPE);
        CHECK(!v->menu.open && !check(3,backdrop) && pixels[at] == elsewhere[at]);
    }
    return 0;
}

/* What lies beside the parts is not touched, whatever it is. */
static int spoilt(void) {
    for (int shape = 0; shape < 2; shape++) for (int backdrop = 0; backdrop < 2; backdrop++) {
        CHECK(!begin(board_level(EASY),EASY,(Shape)shape,false,AT_READY));
        window.backdrop_active = backdrop;
        CHECK(!check(1,0));
        const uint32_t mark = 123456;
        for (int i = 0; i < wide*high; i++) pixels[i] = mark;
        im_rect r = tile_box(v,44,v->scale,32);
        at_point(IM_POINTER_MOVE,(r.left+r.right)/2/IM_ONE,(r.top+r.bottom)/2/IM_ONE,MOUSE,0,0);
        CHECK(!paint() && v->partial && v->part_count > 0 && draw_twin(twin_pixels));
        for (int y = 0; y < high; y++) for (int x = 0; x < wide; x++) {
            bool in = false;
            for (int i = 0; i < v->part_count; i++) {
                im_dirty_rect p = v->parts[i];
                in = in || (x >= p.left && x < p.right && y >= p.top && y < p.bottom);
            }
            CASE(pixels[y*wide+x] == (in ? twin_pixels[y*wide+x] : mark),shape,backdrop,x,y);
        }
    }
    return 0;
}

/* A win and a loss, wave and all, with something in the middle of it. */
enum { NOTHING, LATE, BROKEN, STILL, GLASS, SCALED, WIDER, NESTED_START, NESTED_MIDDLE, NESTED_END, CASES };
static int waves(void) {
    static uint8_t map[960];
    for (int shape = 0; shape < 2; shape++) for (int odd = 0; odd < CASES; odd++) {
        int lost = (odd+shape)%2; /* each case is won on one shape and lost on the other */
        CHECK(!begin(board_level(EASY),EASY,(Shape)shape,false,AT_READY));
        memset(map,0,sizeof map);
        for (int i = 0; i < 10; i++) map[i] = 1;
        for (int i = 0; i < 4; i++) map[40+i] = 1;
        CHECK(fixture_start(g,board_level(EASY),EASY,(Shape)shape,false,map,100) && game_move(g,30,OPEN,ms));
        view_layout(v);
        CHECK(!check(1,odd));
        im_rect r = tile_box(v,lost ? 0 : 99,v->scale,32);
        int x = (r.left+r.right)/2/IM_ONE, y = (r.top+r.bottom)/2/IM_ONE, moving = 0;
        at_point(IM_POINTER_DOWN,x,y,MOUSE,IM_MOUSE_BUTTON_PRIMARY,IM_MOUSE_BUTTON_MASK_PRIMARY);
        CHECK(!check(2,odd));
        at_point(IM_POINTER_UP,x,y,MOUSE,IM_MOUSE_BUTTON_PRIMARY,0);
        for (int i = 0; i < 45; i++) {
            if (i == 6) switch (odd) {
            case LATE: ms += 100; break;
            case BROKEN: press(F2); break;
            case STILL: windows_look.reduced_animation = true; break;
            case GLASS: window.backdrop_active = true; windows_look.transparency_enabled = true; break;
            case SCALED: scale = 1.5f; window.event(&window,&(im_event){.kind=IM_DPI_CHANGED,.scale=scale}); fit_client(); break;
            case WIDER: wide += 40; break;
            case NESTED_START: case NESTED_MIDDLE: case NESTED_END: nest = odd-NESTED_START+AT_START; break;
            }
            if (i == 9 && odd == WIDER) wide -= 40;
            if (i == 9 && odd == GLASS) window.backdrop_active = false;
            nested = 0;
            real_alloc = v->host.alloc;
            if (nest == AT_MIDDLE) v->host.alloc = nesting_alloc;
            CHECK(!paint());
            v->host.alloc = real_alloc;
            CASE(nest == NOWHERE,shape,odd,lost,i);
            CHECK(!same_as_twin(i,odd));
            if (nested) CASE(!differs(inner,twin_pixels),shape,odd,lost,i);
            moving += v->motion.length != 0;
            ms += 16;
            window.tick(&window);
        }
        CASE(moving > 3 && !v->motion.length && v->partial,shape,odd,lost,moving);
        CASE(g->board.state == (odd == BROKEN ? READY : lost ? LOST : CLEARED),shape,odd,lost,g->board.state);
    }
    return 0;
}

/* What Windows shows: only what it was asked for, with holes between, while the canvas tells one box around it all. */
static uint32_t *const shown_pixels = elsewhere;
static im_dirty_rect region[PARTS];
static int regions;
static im_dirty_rect cut(im_dirty_rect r) {
    return (im_dirty_rect){r.left < 0 ? 0 : r.left,r.top < 0 ? 0 : r.top,r.right > wide ? wide : r.right,r.bottom > high ? high : r.bottom};
}

/* Paints until nothing is asked for. Returns how many, 0 when one failed. */
static int deliver(void) {
    int turns = 0;
    while (regions && turns < 9) {
        im_canvas c = canvas();
        c.dirty = cut(region[0]);
        for (int i = 1; i < regions; i++) {
            im_dirty_rect r = cut(region[i]);
            if (r.left < c.dirty.left) c.dirty.left = r.left;
            if (r.top < c.dirty.top) c.dirty.top = r.top;
            if (r.right > c.dirty.right) c.dirty.right = r.right;
            if (r.bottom > c.dirty.bottom) c.dirty.bottom = r.bottom;
        }
        c.full_redraw = !c.dirty.left && !c.dirty.top && c.dirty.right == wide && c.dirty.bottom == high;
        asks = 0;
        turns++;
        view_paint(&window,&c);
        allocations = -1;
        if (window.failed) return 0;
        for (int i = 0; i < regions; i++) {
            im_dirty_rect r = cut(region[i]);
            for (int y = r.top; y < r.bottom; y++)
                memcpy(shown_pixels+y*wide+r.left,pixels+y*wide+r.left,(size_t)(r.right-r.left)*sizeof *pixels);
        }
        regions = asks;
        memcpy(region,asked_for,sizeof region);
    }
    return turns;
}

static int opened_corner(int shape) {
    static uint8_t map[960];
    CHECK(!begin(board_level(EASY),EASY,(Shape)shape,false,AT_READY));
    memset(map,0,sizeof map);
    for (int i = 0; i < 14; i++) map[i] = 1;
    CHECK(fixture_start(g,board_level(EASY),EASY,(Shape)shape,false,map,100));
    view_layout(v);
    CHECK(!check(1,0));
    im_rect r = tile_box(v,99,v->scale,32);
    int x = (r.left+r.right)/2/IM_ONE, y = (r.top+r.bottom)/2/IM_ONE;
    at_point(IM_POINTER_DOWN,x,y,MOUSE,IM_MOUSE_BUTTON_PRIMARY,IM_MOUSE_BUTTON_MASK_PRIMARY);
    at_point(IM_POINTER_UP,x,y,MOUSE,IM_MOUSE_BUTTON_PRIMARY,0);
    CHECK(!check(2,0) && v->motion.length);
    return 0;
}

/* Windows uncovers a part while a wave runs, before the frame that is asked for: what changed beside it is shown too. */
static int uncovered(void) {
    enum { ONE_SQUARE, STRIPS, CORNERS, PLACES };
    enum { FINE, NO_MEMORY, REFUSED, FAULTS };
    for (int shape = 0; shape < 2; shape++) for (int place = 0; place < PLACES; place++) for (int fault = 0; fault < FAULTS; fault++) {
        int again = 0, ended = 0;
        for (int late = 1; late < (fault == NO_MEMORY ? 12 : 2); late++) {
            CHECK(!opened_corner(shape));
            memcpy(shown_pixels,pixels,(size_t)wide*high*sizeof *pixels);
            v->whole = false;
            im_rect r = tile_box(v,99,v->scale,32);
            int l = r.left/IM_ONE, t = r.top/IM_ONE, e = r.right/IM_ONE+1, b = r.bottom/IM_ONE+1;
            for (int i = 0; i < (fault == NO_MEMORY ? late+3 : 40); i++) {
                ms += 16;
                if (place == ONE_SQUARE) { region[0] = (im_dirty_rect){l+8,t+8,e-8,b-8}; regions = 1; }
                else if (place == STRIPS) {
                    region[0] = (im_dirty_rect){0,9,wide,20}; /* above and below the board, and short of the edges */
                    region[1] = (im_dirty_rect){0,high-20,wide,high-9};
                    regions = 2;
                } else {
                    region[0] = (im_dirty_rect){0,0,9,9};
                    region[1] = (im_dirty_rect){wide-9,high-9,wide,high};
                    regions = 2;
                }
                bool moving = v->motion.length;
                if (fault == NO_MEMORY && i == late) allocations = refused = 0;
                refuse_ask = fault == REFUSED && i == 4 ? 0 : -1;
                int turns = deliver();
                if (refuse_ask == 0) {
                    CASE(!turns && window.failed && v->failed,shape,place,i,turns);
                    window.failed = v->failed = false;
                    break;
                }
                CASE(turns && turns <= 2,shape,place,i,turns); /* it never asks without end */
                again += turns > 1;
                ended += fault == NO_MEMORY && i == late && refused && moving && !v->motion.length;
                CHECK(draw_twin(twin_pixels));
                int at = differs(shown_pixels,twin_pixels);
                CASE(!at,shape*100+place*10+fault,i,at ? (at-1)%wide : 0,at ? (at-1)/wide : 0);
            }
            CASE(fault || !v->motion.length,shape,place,fault,late);
        }
        refuse_ask = -1;
        CASE(fault == REFUSED || again > 5,shape,place,fault,again);
        CASE(fault != NO_MEMORY || ended > 2,shape,place,fault,ended);
    }
    /* What Windows shows whole anyway costs no second paint. */
    CHECK(!begin(board_level(EASY),EASY,SQUARE,false,AT_PLAYING) && !check(1,0));
    im_rect r = tile_box(v,40,v->scale,32);
    for (int i = 0; i < 4; i++) {
        at_point(IM_POINTER_MOVE,(r.left+r.right)/2/IM_ONE+(i%2)*40,(r.top+r.bottom)/2/IM_ONE,MOUSE,0,0);
        asks = 0;
        CASE(!check(2,i) && v->part_count && !asks,i,v->part_count,asks,0);
        ms += 1000;
        window.tick(&window);
        CASE(asks == 1,i,asks,0,0);
        asks = 0;
        CASE(!check(3,i) && v->part_count && !asks,i,v->part_count,asks,0);
    }
    /* The SDK does not show the window again after Windows changed its look, so the program asks. */
    memcpy(shown_pixels,pixels,(size_t)wide*high*sizeof *pixels);
    windows_look = look(1);
    asks = 0;
    CHECK(window.event(&window,&(im_event){.kind=IM_THEME_CHANGED}) && asks == 1);
    region[0] = asked_for[0];
    regions = 1;
    CHECK(deliver() == 1 && draw_twin(twin_pixels) && !differs(shown_pixels,twin_pixels));
    return 0;
}

/* The same count for the memory of the SDK's drawing: layers, letters and symbols. */
static void *short_alloc(void *ctx, size_t size) {
    if (!allocations) {
        refused++;
        if (alone) allocations = -1;
        return NULL;
    }
    if (allocations > 0) allocations--;
    return real_alloc(ctx,size);
}
static void *(*real_realloc)(void *ctx, void *at, size_t old, size_t size);
static void *short_realloc(void *ctx, void *at, size_t old, size_t size) {
    if (!allocations) {
        refused++;
        if (alone) allocations = -1;
        return NULL;
    }
    if (allocations > 0) allocations--;
    return real_realloc(ctx,at,old,size);
}

/* Memory that runs out at each place of a partial paint, once or for good. */
static int little_memory(void) {
    for (int shape = 0; shape < 2; shape++) for (int glass = 0; glass < 2; glass++) for (int once = 0; once < 2; once++) {
        int room = 0, drawn = 0, failed = 0;
        static Game before;
        CHECK(!begin(board_level(EASY),EASY,(Shape)shape,false,AT_PLAYING));
        window.backdrop_active = glass;
        if (glass) windows_look.transparency_enabled = true;
        before = *g;
        for (;; room++) {
            *g = before;
            motion_end(v);
            CHECK(!paint());
            if (room%8 == 0) CASE(!check(3,room) && v->partial,shape,glass,once,room);
            /* One square on its way, one flag with its symbol, and the letters of the counter. */
            int number = 0, flag = 0;
            while (g->cells[number].open || g->cells[number].mine || !g->cells[number].number) number++;
            while (g->cells[flag].open || !g->cells[flag].mine) flag++;
            im_rect r = tile_box(v,number,v->scale,32);
            int x = (r.left+r.right)/2/IM_ONE, y = (r.top+r.bottom)/2/IM_ONE;
            at_point(IM_POINTER_DOWN,x,y,MOUSE,IM_MOUSE_BUTTON_PRIMARY,IM_MOUSE_BUTTON_MASK_PRIMARY);
            at_point(IM_POINTER_UP,x,y,MOUSE,IM_MOUSE_BUTTON_PRIMARY,0);
            CHECK(v->motion.length && game_move(g,flag,MARK,(uint64_t)ms));
            ms += 40;
            real_alloc = v->host.alloc;
            real_realloc = v->host.realloc;
            v->host.alloc = short_alloc;
            v->host.realloc = short_realloc;
            alone = once;
            refused = 0;
            allocations = room;
            im_canvas c = canvas();
            view_paint(&window,&c);
            allocations = -1;
            alone = false;
            v->host.alloc = real_alloc;
            v->host.realloc = real_realloc;
            if (!refused) break;
            CASE(room < 2000,shape,glass,once,room);
            CASE(v->failed == window.failed && (!once || !v->failed),shape,glass,once,room);
            if (v->failed) { /* the window closes with its error */
                failed++;
                window.failed = v->failed = false;
                continue;
            }
            drawn++;
            /* Squares that had no room are kept by the next paint, and used by the one after. */
            CASE(!same_as_twin(shape,room),shape,glass,once,room);
        }
        CASE(!v->failed && room > 40 && (once ? drawn : failed) == room,shape,glass,once,room);
    }
    return 0;
}

/* A paint that draws nothing still asks for what comes next. */
static int clockwork(void) {
    CHECK(!begin(board_level(EASY),EASY,SQUARE,false,AT_PLAYING));
    CHECK(!check(1,0));
    next_frame = 0;
    CHECK(!check(2,0) && v->partial && !v->part_count && next_frame > 0 && next_frame <= 1000);
    ms += next_frame;
    window.tick(&window);
    CHECK(!check(3,0) && v->partial && v->part_count == 1 && drawn_pixels() < 60*50);
    im_rect r = tile_box(v,50,v->scale,32);
    at_point(IM_TOUCH_DOWN,(r.left+r.right)/2/IM_ONE,(r.top+r.bottom)/2/IM_ONE,TOUCH,0,0);
    CHECK(!check(4,0));
    next_frame = 0;
    CHECK(!check(5,0) && !v->part_count && next_frame > 0 && next_frame <= 500);
    at_point(IM_TOUCH_UP,(r.left+r.right)/2/IM_ONE,(r.top+r.bottom)/2/IM_ONE,TOUCH,0,0);
    ms += 1100; /* past the wave of that square */
    window.tick(&window);
    CHECK(!check(5,1) && !v->motion.length);
    v->resize_due = v->now+30;
    next_frame = 0;
    CHECK(!check(6,0) && !check(7,0) && !v->part_count && next_frame == 30);
    v->resize_due = 0;
    CHECK(!begin(board_level(EASY),EASY,SQUARE,false,AT_READY));
    key(F2,true);
    CHECK(!check(8,0));
    for (int i = 0; i < 5; i++) {
        window.event(&window,&(im_event){.kind=IM_KEY_DOWN,.key=F2,.key_repeat=true});
        CHECK(!check(9,i) && v->partial && !v->part_count);
    }
    return 0;
}

/* Every kept field counts: with another value in the last picture the same window is drawn again. */
#define KEPT(field,live) do { \
    CHECK(!paint() && !paint() && v->partial && !v->part_count); \
    if (v->picture.field != (live)) { im_print("not taken: " #field "\n"); return 1; } \
    v->picture.field = (typeof(v->picture.field))!v->picture.field; \
    CHECK(!paint()); \
    if (v->partial && !v->part_count) { im_print("left out: " #field "\n"); return 1; } \
} while (0)

/* A window that is too small for a message under the board scrolls to its end. */
static int scrolled(void) {
    for (int shape = 0; shape < 2; shape++) for (int glass = 0; glass < 2; glass++) {
        CHECK(!begin(board_level(EASY),EASY,(Shape)shape,false,AT_LOST));
        window.backdrop_active = glass;
        high -= 60;
        for (int i = 0; i < 3; i++) { ms += 1000; window.tick(&window); CHECK(!check(i,0)); }
        CASE(v->scroll > 0 && v->message,shape,glass,v->scroll,v->message);
        for (int i = 0; i < 4; i++) {
            press(i%2 ? LEFT : TAB);
            CHECK(!check(10+i,0) && v->partial);
        }
        press(ALT);
        press(RIGHT);
        press(ENTER);
        CHECK(v->menu.open && !check(20,0) && !check(21,0));
        KEPT(scroll,v->scroll);
        /* A dialog stands still over the board that has scrolled. */
        press(HOME);
        for (int i = 0; i < 3; i++) press(DOWN);
        press(ENTER);
        CHECK(v->dialog.owner && v->scroll > 0 && !check(30,0));
        for (int i = 0; i < 4; i++) {
            press(TAB);
            CHECK(!check(31+i,0) && v->partial && v->part_count);
        }
        press(ESCAPE);
        CHECK(!v->dialog.owner && !check(22,0));
        high += 60;
        CHECK(!check(23,0) && !v->scroll);
    }
    return 0;
}

/* The squares that a hint marks: the look at it, its reason, another one, and the move itself. */
static int hints(void) {
    for (int shape = 0; shape < 2; shape++) {
        /* A board that reasoning opens, unlike the one of the other cases. */
        static const uint8_t mines[2][14] = {{1,2,30,41,47,50,52,58,65,66,68,71,80,91},{26,28,35,41,46,47,56,63,68,74,83,87,89,96}};
        static uint8_t map[100];
        static Game made;
        CHECK(!begin(board_level(EASY),EASY,(Shape)shape,true,AT_PLAYING));
        memset(map,0,sizeof map);
        for (int i = 0; i < 14; i++) map[mines[shape][i]] = 1;
        memset(&made,0,sizeof made);
        made.settings = g->settings;
        CHECK(fixture_start(&made,board_level(EASY),EASY,(Shape)shape,1,map,100) && game_move(&made,44,OPEN,(uint64_t)ms));
        length = game_encode(&made,(uint64_t)ms,disk,sizeof disk);
        CHECK(length && !start_with(0) && view_pause(v,false));
        window.active = true;
        high += 200; /* room for each message without scrolling */
        int marked = 0, parts = 0;
        for (int i = 0; i < 24 && g->board.state == PLAYING; i++) {
            press('H');
            for (int j = 0; j < 3; j++) { /* its reason, then the move */
                CHECK(!check(i,j));
                parts += v->partial && v->part_count;
                marked += v->hint_open && v->hint.targets > 0;
                if (j < 2) press(ENTER);
                if (j == 0 && i%2) press('H');
            }
            ms += 1000;
            window.tick(&window);
            CHECK(!check(i,9));
        }
        CASE(marked > 3 && parts > 3,shape,marked,parts,0);
    }
    return 0;
}

/* More changes than there is room for become fewer, larger ones. */
static int crowd(void) {
    for (int shape = 0; shape < 2; shape++) {
        CHECK(!begin(board_custom(40,24,180),CUSTOM,(Shape)shape,false,AT_PLAYING));
        scale = 2;
        fit_client();
        CHECK(!check(1,0) && !check(2,0));
        v->focus = GRID;
        im_rect vp = zoom_tile_viewport(v);
        im_rect wr = view_bounds(&(Element){.x=vp.left,.y=vp.top,
            .width=vp.right-vp.left,.height=vp.bottom-vp.top},v->scale,32);
        int flags = 0, seen = 0;
        for (int i = 0; i < g->board.count; i++) if (!g->cells[i].open) {
            im_rect r = tile_box(v,i,v->scale,32);
            bool in_view = r.left >= 0 && r.top >= 0 && r.right <= wide*IM_ONE && r.bottom <= high*IM_ONE;
            seen += in_view;
            if (in_view && r.left >= wr.left && r.top >= wr.top && r.right <= wr.right && r.bottom <= wr.bottom) {
                v->tile_focus = i;
                press('F');
            } else {
                CHECK(game_move(g,i,MARK,ms));
            }
            flags += g->cells[i].mark == FLAG;
        }
        CASE(flags > 800 && seen > PARTS,shape,flags,seen,0);
        CHECK(!check(3,0) && v->partial && v->part_count > 1 && v->part_count <= PARTS);
        ms += 1000;
        CHECK(!check(4,0));
    }
    return 0;
}

/* A save that fails is seen at once, with its reason, and so is each way out. */
static int failed_saves(void) {
    static const struct { FileStatus status; bool unread; const char *title, *reason; } kinds[] = {
        {FILE_BUSY,false,"Game not saved","Another copy is saving. Try again shortly."},
        {FILE_WRITE_ERROR,false,"Game not saved","Check free space and write access to"},
        {FILE_ARCHIVE_ERROR,false,"Game not saved","Allow access to move the damaged file."},
        {FILE_WRITE_ERROR,true,"Save unconfirmed","Your latest moves may not be saved."}};
    enum { RETRY, PLAY_ON, WAY_BACK, CLOSING, WAYS };
    for (int kind = 0; kind < 4; kind++) for (int way = 0; way < WAYS; way++) for (int ticked = 0; ticked < 2; ticked++) {
        int at = kind*100+way*10+ticked;
        CHECK(!begin(board_level(EASY),EASY,way%2 ? HEXAGON : SQUARE,false,AT_PLAYING));
        ms += 2000;
        window.tick(&window);
        CHECK(!check(at,1));
        write_status = kinds[kind].status;
        write_unread = kinds[kind].unread;
        if (ticked) { /* the save of a settled size */
            v->resize_due = (uint64_t)ms+10;
            ms += 20;
            window.tick(&window);
        } else {
            v->focus = GRID;
            v->tile_focus = 99;
            press('F');
            CASE(g->cells[99].mark == FLAG,at,0,0,0);
        }
        CHECK(!check(at,2));
        CASE(v->notice && im_equal(v->notice,kinds[kind].title) && im_equal(v->reason,kinds[kind].reason),at,0,0,0);
        CASE(named("Retry") && named("Close") && named(kinds[kind].title),at,0,0,0);
        if (way == CLOSING) {
            CHECK(!window.on_close(&window) && !check(at,3));
            press(TAB);
            CHECK(!check(at,4));
        }
        if (way == PLAY_ON) {
            press(ESCAPE);
            CHECK(!v->notice && !check(at,5));
            press(RIGHT);
            CHECK(!check(at,6));
        } else if (way == WAY_BACK) {
            push(MOUSE,ALTERNATE);
            CHECK(im_equal(v->notice,"Close without retrying?") && !check(at,7));
            press(ESCAPE);
            CHECK(im_equal(v->notice,kinds[kind].title) && !check(at,8));
        }
        if (way == RETRY && !kinds[kind].unread) { /* it fails again, for each other reason */
            for (int other = 0; other < 3; other++) {
                write_status = kinds[(kind+other)%3].status;
                push(MOUSE,ACCEPT);
                CASE(im_equal(v->reason,kinds[(kind+other)%3].reason),at,other,0,0);
                CHECK(!check(at,20+other));
            }
        }
        write_status = FILE_SAVED;
        write_unread = false;
        if (way == PLAY_ON) {
            CHECK(window.on_close(&window) && !check(at,9));
        } else {
            push(MOUSE,ACCEPT);
            CASE(!v->notice,at,0,0,0);
            CHECK(!check(at,10));
        }
        uint8_t mark = g->cells[99].mark;
        CHECK(mark == (ticked ? 0 : FLAG));
        CHECK(!start_with(0) && g->cells[99].mark == mark && g->board.state == PLAYING);
    }
    return 0;
}

static int picture_fields(void) {
    KEPT(width,v->page_width); KEPT(height,v->page_height); KEPT(title,32); KEPT(scroll,v->scroll);
    KEPT(menu_from,v->picture.menu_from); /* with the board below a dialog */ KEPT(scale,v->scale);
    KEPT(dialog_offset,v->dialog.offset); KEPT(dialog_limit,v->dialog.layout.limit);
    if (v->menu.open) {
        KEPT(count,v->count);
        KEPT(menu_offset,v->menu.offset); KEPT(menu_extent,v->menu.layout.extent); KEPT(menu_button,v->menu_button);
    }
    KEPT(active,window.active); KEPT(backdrop,window.backdrop_active); KEPT(transparency,v->style.transparency);
    KEPT(theme,v->style.palette.theme); KEPT(notice,v->notice != NULL); KEPT(dialog,v->dialog.owner != NULL);
    KEPT(loading,v->loading); KEPT(paused,g->board.paused); KEPT(kind,v->dialog_kind);
    KEPT(caption_height,v->caption_height); KEPT(caption_scale,v->caption_scale);
    KEPT(left_inset,v->insets.left_inset); KEPT(right_inset,v->insets.right_inset);
    KEPT(shape,g->board.shape); KEPT(columns,g->board.width); KEPT(squares,g->board.count);
    for (int i = 0; i < MS_COUNT; i++) KEPT(colours[i],v->style.colour[i]);
    return 0;
}
/* In a menu, a dialog that has scrolled, a pause, a save that failed and a game that cannot be opened,
   so that each field has a value of its own in one of them. */
static int fields(void) {
    CHECK(!begin(board_level(EASY),EASY,HEXAGON,false,AT_PLAYING));
    windows_look = look(2);
    window.backdrop_active = true;
    v->caption_live = true;
    v->caption_height = 36;
    v->caption_scale = 100;
    v->insets = (im_caption_metrics){.left_inset=4,.right_inset=138,.dpi=96};
    fit_client();
    high = 300;
    press(ALT); press(RIGHT); press(ENTER); press(HOME); press(DOWN); press(DOWN); press(ENTER);
    CHECK(!check(0,1));
    press(DOWN);
    CHECK(!check(1,0) && v->dialog.owner && v->dialog_kind);
    CASE(v->dialog.offset > 0 && v->dialog.layout.limit > 0 && v->style.palette.theme,v->dialog.offset/IM_ONE,v->dialog.layout.limit/IM_ONE,0,0);
    CHECK(!picture_fields());
    CHECK(!begin(board_level(EASY),EASY,SQUARE,false,AT_PAUSED));
    CHECK(g->board.paused && !picture_fields());
    CHECK(!begin(board_level(EASY),EASY,SQUARE,false,AT_PLAYING));
    write_status = FILE_BUSY;
    v->focus = GRID;
    v->tile_focus = 99;
    press('F');
    CHECK(v->notice && !picture_fields());
    v->loading = true;
    CHECK(!picture_fields());
    v->loading = false;
    write_status = FILE_SAVED;
    CHECK(!begin(board_level(EASY),EASY,SQUARE,false,AT_PLAYING));
    high = 150; /* the menu has more than fits and scrolls to its end */
    press(ALT); press(RIGHT); press(ENTER);
    CHECK(!check(2,0));
    press(END);
    CHECK(!check(3,0) && v->menu.open && v->menu.offset > 0 && !picture_fields());
    CHECK(!begin(board_level(EASY),EASY,SQUARE,false,AT_PLAYING));
    push(MOUSE,MORE);
    CHECK(v->menu.open && !check(1,0) && !picture_fields());
    for (int i = 0; i < v->count; i++) {
        const Element *e = &v->items[i];
        if (!e->width || !e->height) continue;
        KEPT(looks[i].element.x,e->x); KEPT(looks[i].element.y,e->y);
        KEPT(looks[i].element.width,e->width); KEPT(looks[i].element.height,e->height);
        KEPT(looks[i].element.radius,e->radius); KEPT(looks[i].element.size,e->size);
        KEPT(looks[i].element.weight,e->weight); KEPT(looks[i].element.ink,e->ink);
        KEPT(looks[i].element.fill,e->fill); KEPT(looks[i].element.icon,e->icon);
        KEPT(looks[i].element.variant,e->variant); KEPT(looks[i].element.faint,e->faint);
        KEPT(looks[i].element.control,e->control); KEPT(looks[i].element.state,e->state);
        KEPT(looks[i].element.inset,e->inset);
        KEPT(looks[i].text,v->picture.looks[i].text); KEPT(looks[i].ring,v->picture.looks[i].ring);
        KEPT(looks[i].lit,v->picture.looks[i].lit); KEPT(looks[i].sunk,v->picture.looks[i].sunk);
        KEPT(looks[i].over,false);
    }
    v->picture.pixels++;
    CHECK(!paint() && !v->partial);
    return 0;
}

int im_main(void) {
    static const struct { const wchar_t *name; int (*run)(void); } parts[] = {
        {L"fields",fields},
        {L"little",little},
        {L"not_the_last",not_the_last},
        {L"shadow",shadow},
        {L"spoilt",spoilt},
        {L"waves",waves},
        {L"uncovered",uncovered},
        {L"little_memory",little_memory},
        {L"clockwork",clockwork},
        {L"scrolled",scrolled},
        {L"hints",hints},
        {L"crowd",crowd},
        {L"failed_saves",failed_saves},
        {L"chances",chances},
    };
    /* chances takes as long as all others together. "apart" runs it, and "others" everything else. */
    bool one = false, apart = im_has_argument(L"apart"), others = im_has_argument(L"others");
    int result = 0;
    for (size_t i = 0; i < sizeof parts/sizeof *parts; i++) one |= im_has_argument(parts[i].name);
    for (size_t i = 0; !result && i < sizeof parts/sizeof *parts; i++) if (
            one ? im_has_argument(parts[i].name) : apart == others || apart == (parts[i].run == chances)) {
        result = parts[i].run();
        if (result) CASE(false,(int)i,0,0,0);
    }
    square_release(v);
    if (!result) im_print("damage-tests: OK\n");
    return result;
}
