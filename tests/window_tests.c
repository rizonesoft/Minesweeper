#include "board_view.h"
#include "play.h"
#include "fixture.h"
#include <impossible/appearance.h>
#include <impossible/text.h>
#include <impossible/thread.h>

#define CHECK(test) do { if (!(test)) { im_print(#test "\n"); return 1; } } while (0)

static View v;
static uint32_t pixels[641*812];
static int ticks, paints;
static bool advanced;
static int holds;
static bool late_release;
static uint64_t deadline;
static im_event finger;

static void tick(im_window *window) {
    if (++ticks > 10) { im_window_close(window); return; }
    view_tick(window);
}

static void paint(im_window *window, im_canvas *canvas) {
    /* Leave a stationary contact down across the actual SDK frame timer,
       first on Ready and then with a clock deadline already pending. */
    if (!late_release) {
        v.scale = (im_fixed)(canvas->scale*IM_ONE);
        im_event touch = {.kind=IM_TOUCH_DOWN,.pointer_kind=IM_POINTER_KIND_TOUCH,.pointer_id=21,
                          .x=38*v.scale/IM_ONE,.y=126*v.scale/IM_ONE,.timestamp_ms=100};
        window->event(window,&touch);
        v.hold_due = v.now-1;
        view_paint(window,canvas);
        touch.kind = IM_TOUCH_UP;
        touch.timestamp_ms += 469;
        window->event(window,&touch);
        if (!v.game.cells[0].open) { im_window_close(window); return; }
        late_release = true;
        window->event(window,&(im_event){.kind=IM_KEY_DOWN,.key=113});
        window->event(window,&(im_event){.kind=IM_KEY_UP,.key=113});
    }
    if (holds < 2 && !deadline) {
        im_fixed scale = (im_fixed)(canvas->scale*IM_ONE);
        v.scale = scale;
        finger = (im_event){.kind=IM_TOUCH_DOWN,.pointer_kind=IM_POINTER_KIND_TOUCH,.pointer_id=42,
                            .x=(38+39*holds)*scale/IM_ONE,.y=126*scale/IM_ONE};
        window->event(window,&finger);
        deadline = v.hold_due;
    }
    view_paint(window,canvas);
    paints++;
    if (holds < 2) {
        if (v.game.cells[holds].mark != FLAG) return;
        if (v.now < deadline || v.held != GRID || v.hold_due) { im_window_close(window); return; }
        finger.kind = IM_TOUCH_UP;
        window->event(window,&finger);
        if (v.game.cells[holds].mark != FLAG) { im_window_close(window); return; }
        if (++holds == 1) {
            v.game.board.state = PLAYING;
            v.game.board.resumed = v.now;
        }
        deadline = 0;
        view_tick(window);
    } else if (ticks && board_seconds(&v.game.board,v.now) > 1) {
        advanced = v.tile_draws == 0;
        im_window_close(window);
    }
}

/* Check the first frame after each actual SDK activation transition. The
   game has a flag and no running timer, so only the SDK requests redraw. */
static im_window peer;
static enum { INITIAL, OPEN_PEER, INACTIVE, ACTIVATE_GAME, RESTORED, FINISHED } stage;
static bool mismatch;
static uint32_t first;

static void peer_paint(im_window *window, im_canvas *canvas) {
    (void)window;
    for (int i = 0; i < canvas->width*canvas->height; i++) canvas->pixels[i] = 0;
}

static void switch_window(im_window *window) {
    if (stage == OPEN_PEER) {
        stage = INACTIVE;
        if (!im_window_open(&peer,true)) mismatch = true;
    } else if (stage == ACTIVATE_GAME) {
        stage = RESTORED;
        /* Minimize the active peer before restoring the game. Showing an
           already visible game alone can leave the peer active. */
        if (!im_window_set_state(&peer,IM_WINDOW_MINIMIZED)) mismatch = true;
        if (!im_window_set_state(window,IM_WINDOW_NORMAL)) mismatch = true;
        if (!im_window_close(&peer)) mismatch = true;
    } else if (stage == FINISHED) {
        im_window_close(window);
        return;
    } else mismatch = true;
    /* Leave a wakeup requested by a synchronous paint alone. */
    if (mismatch || ((stage == INACTIVE || stage == RESTORED) && !im_window_request_frame(window,2000)))
        im_window_close(window);
}

/* Exercise the application's side of the non-client boundary on an open
   window. A captured contact can cross it even though Windows owns hits
   originating there. Deliver SDK events without global device injection. */
static int caption_contacts(im_window *window) {
    im_caption_metrics metrics;
    CHECK(im_window_caption_metrics(window,&metrics) && metrics.dpi && v.caption_live);
    int dpi = (int)metrics.dpi;
    int icon = metrics.left_inset + 24*dpi/96;
    int drag = metrics.left_inset + 150*dpi/96;
    int middle = v.caption_height*dpi/192;
    CHECK(caption_hit(window,icon,middle,dpi) == IM_CAPTION_ICON);
    CHECK(caption_hit(window,drag,middle,dpi) == IM_CAPTION_DRAG);
    uint64_t before = v.game.revision;
    bool mode = v.flag_mode;
    for (int device = IM_POINTER_KIND_MOUSE; device <= IM_POINTER_KIND_PEN; device++) {
        for (int route = 0; route < 2; route++) {
            im_event e = {.kind=device ? IM_TOUCH_DOWN : IM_POINTER_DOWN,
                .pointer_kind=device,.pointer_id=device+1,.timestamp_ms=100,
                .x=(v.width-110)*dpi/96,.y=(v.caption_height+20)*dpi/96};
            CHECK(window->event(window,&e) && v.pressed == FLAGS);
            e.x = route ? icon : drag;
            e.y = middle;
            e.kind = device ? IM_TOUCH_MOVE : IM_POINTER_MOVE;
            window->event(window,&e);
            CHECK(!v.pressed && v.held == FLAGS);
            if (route) {
                e.kind = device ? IM_TOUCH_CANCEL : IM_POINTER_CANCEL;
                window->event(window,&e);
                CHECK(!v.held);
            }
            e.kind = device ? IM_TOUCH_UP : IM_POINTER_UP;
            window->event(window,&e);
            CHECK(!v.held && !v.pressed && v.flag_mode == mode && v.game.revision == before);
            /* Even if a contact is forwarded on activation, the caption must
               never turn a pen, finger or mouse press into a game command. */
            e.kind = device ? IM_TOUCH_DOWN : IM_POINTER_DOWN;
            window->event(window,&e);
            CHECK(!v.held && !v.pressed);
            e.kind = device ? IM_TOUCH_UP : IM_POINTER_UP;
            window->event(window,&e);
            CHECK(v.flag_mode == mode && v.game.revision == before);
        }
    }
    return 0;
}

static void activation_paint(im_window *window, im_canvas *canvas) {
    bool installed = v.caption_live;
    if (!caption_host(window)) {
        mismatch = true;
        im_window_close(window);
        return;
    }
    if (!installed) return;
    view_paint(window,canvas);
    if (stage != INITIAL && stage != INACTIVE && stage != RESTORED) return;
    bool active = im_window_is_active(window);
    if (active != (stage != INACTIVE)) return;
    if (stage == INITIAL) first = canvas->pixels[0];
    if (active && caption_contacts(window)) mismatch = true;
    if (v.style.palette.theme != IM_CONTRAST && (first == canvas->pixels[0]) != active)
        mismatch = true;
    if (!im_equal(v.flags,"013") || v.game.cells[0].mark != FLAG || v.game.board.state != READY)
        mismatch = true;
    stage++;
    if (!im_window_request_frame(window,40)) im_window_close(window);
}

static int activation(void) {
    im_window window;
    CHECK(view_init(&v,&window,EASY,SQUARE,false));
    CHECK(game_move(&v.game,0,MARK,0));
    peer = (im_window){.title=L"Activation test",.width=100,.height=80,.paint=peer_paint};
    window.paint = activation_paint;
    window.tick = switch_window;
    bool ran = im_window_run(&window,false);
    if (peer.state) im_window_close(&peer);
    if (stage != FINISHED) {
        static const char *labels[] = {"initial", "opening", "inactive", "activating game", "waiting for active paint"};
        im_print(labels[stage]);
        im_print("\n");
    }
    CHECK(ran && stage == FINISHED && !mismatch && !im_window_open_count());
    return 0;
}

static int walk(im_window *window, const Control *order, int count) {
    im_event tab = {.kind=IM_KEY_DOWN,.key=9};
    for (int direction = 0; direction < 2; direction++) {
        tab.mods = direction ? IM_MOD_SHIFT : 0;
        v.focus = NO_CONTROL;
        for (int i = 0; i <= count; i++) {
            CHECK(view_event(window,&tab));
            CHECK(v.keyboard && v.focus == order[direction ? count-1-i%count : i%count]);
        }
    }
    return 0;
}

static int focus(im_window *window) {
    CHECK(!walk(window,(Control[]){LEVEL,FLAGS,MORE,NEW_GAME,GRID},5));
    v.game.practice = true;
    view_layout(&v);
    CHECK(!walk(window,(Control[]){LEVEL,HINT,FLAGS,MORE,NEW_GAME,GRID},6));
    v.game.entries = 1;
    v.game.board.state = PLAYING;
    view_layout(&v);
    CHECK(!walk(window,(Control[]){LEVEL,BACK,HINT,FLAGS,PAUSE,MORE,NEW_GAME,GRID},8));
    CHECK(game_ready(&v.game,board_level(EASY),EASY,SQUARE,false));
    view_layout(&v);
    v.focus = LEVEL;
    style_update(&v.style,&(im_appearance){0},FORCE_DARK);
    for (int scale = 1; scale <= 3; scale++) {
        im_canvas canvas = {.full_redraw=true,.pixels=pixels,.width=427*scale,.height=44*scale,.scale=(float)scale};
        CHECK(view_draw(&v,&canvas,true,false,32));
        for (int y = 0; y < 2*scale; y++)
            CHECK((pixels[y*canvas.width+30*scale] & 0xffffff) == 0xffffff);
    }
    v.scale = IM_ONE;
    return 0;
}

static int contacts(im_window *window) {
    CHECK(view_event(window,&(im_event){.kind=IM_POINTER_DOWN,.x=310,.y=13}));
    CHECK(!v.keyboard && v.focus == FLAGS && v.pressed == FLAGS);
    CHECK(view_event(window,&(im_event){.kind=IM_POINTER_CANCEL}));
    CHECK(!v.pressed);
    for (int kind = 0; kind <= 2; kind++) {
        im_event e = {.kind=kind ? IM_TOUCH_DOWN : IM_POINTER_DOWN,.pointer_id=(uint32_t)kind,
                      .pointer_kind=(im_pointer_kind)kind,.x=213,.y=66};
        CHECK(view_event(window,&e) && v.pressed == NEW_GAME);
        CHECK(!view_event(window,&(im_event){.kind=IM_POINTER_LEAVE,.pointer_id=e.pointer_id,
                                             .pointer_kind=e.pointer_kind}) && v.held == NEW_GAME);
        view_event(window,&(im_event){.kind=IM_TOUCH_DOWN,.pointer_id=9,.x=390,.y=14});
        CHECK(v.pressed == NEW_GAME && v.focus == NEW_GAME);
        view_event(window,&(im_event){.kind=IM_TOUCH_UP,.pointer_id=9});
        view_event(window,&(im_event){.kind=IM_TOUCH_CANCEL,.pointer_id=9});
        CHECK(v.pressed == NEW_GAME);
        e.kind = kind ? IM_TOUCH_MOVE : IM_POINTER_MOVE;
        e.y = 140;
        CHECK(view_event(window,&e) && !v.pressed);
        CHECK(!view_event(window,&e));
        e.y = 66;
        CHECK(view_event(window,&e) && v.pressed == NEW_GAME);
        e.kind = kind ? IM_TOUCH_UP : IM_POINTER_UP;
        CHECK(view_event(window,&e) && !v.pressed);
        CHECK(v.hover == (kind == IM_POINTER_KIND_TOUCH ? NO_CONTROL : NEW_GAME));
        e.kind = IM_POINTER_LEAVE;
        CHECK(view_event(window,&e) == (kind != IM_POINTER_KIND_TOUCH));
        CHECK(!v.hover && v.focus == NEW_GAME);
    }
    CHECK(view_event(window,&(im_event){.kind=IM_POINTER_MOVE,.x=213,.y=66}) && v.hover == NEW_GAME);
    CHECK(view_event(window,&(im_event){.kind=IM_POINTER_LEAVE}) && !v.hover && v.focus == NEW_GAME);
    im_event move = {.kind=IM_POINTER_MOVE,.x=200,.y=140};
    view_event(window,&move);
    move.x++;
    CHECK(!view_event(window,&move));
    return 0;
}

static int sizes(void) {
    for (int shape = 0; shape < 2; shape++) {
        for (int i = 0; i < 5; i++) {
            int level = i < CUSTOM ? i : CUSTOM;
            Level l = i < CUSTOM ? board_level((Difficulty)i) : board_custom(i == 3 ? 8 : 40,i == 3 ? 8 : 24,5);
            for (int practice = 0; practice <= 1; practice++) {
                CHECK(game_ready(&v.game,l,level,(Shape)shape,practice));
                v.message = 0;
                view_measure(&v);
                view_layout(&v);
                int height = v.height;
                int widths[2][5] = {{427,622,973,360,1597},{443,633,975,367,1583}};
                int expected = widths[shape][i];
                CHECK(v.width == (practice && expected < 400 ? 400 : expected));
                CHECK(v.items[v.count-4].y == 134*IM_ONE);
                v.message = 114;
                view_measure(&v);
                view_layout(&v);
                CHECK(v.height == height+114 && v.items[v.count-4].y == 134*IM_ONE);
                if (i == 0) CHECK(height == (shape ? 533 : 573));
                if (i == 1 && !shape) CHECK(height == 690);
            }
        }
    }
    v.message = 0;
    return 0;
}

static int caption(void) {
    static uint32_t original[427*32];
    static View page;
    im_window w;
    CHECK(view_init(&page,&w,EASY,SQUARE,false));
    CHECK(!caption_host(&w) && !page.caption_live);
    im_canvas c = {.full_redraw=true,.pixels=pixels,.width=427,.height=573,.scale=1};
    for (int light = 0; light < 2; light++) {
        style_update(&page.style,&(im_appearance){0},light ? FORCE_LIGHT : FORCE_DARK);
        CHECK(view_draw(&page,&c,true,false,0));
        CHECK(page.title_box.left == PX(48) && page.title_box.top >= PX(8) && page.title_box.top < PX(9));
        /* Compare both activation states over the same plain background.
           Full-strength text and icons must attenuate independently. */
        Style style = page.style;
        for (int i = MS_surfaceTop; i <= MS_surfaceBottom; i++)
            page.style.colour[i] = page.style.colour[MS_SolidBackgroundFillColorBase];
        CHECK(view_draw(&page,&c,true,false,0));
        memcpy(original,pixels,sizeof original);
        CHECK(view_draw(&page,&c,false,false,0));
        CHECK(pixels[0] == (page.style.colour[MS_SolidBackgroundFillColorBase] & 0xffffff));
        CHECK(im_brush_over(&page.style.palette,IM_BRUSH_TitleBarDeactivatedForegroundBrush,0,IM_ONE,IM_ONE)
              == page.style.colour[MS_TextFillColorTertiary]);
        int icon = 0, text = 0;
        for (int y = 0; y < 32; y++) for (int x = 0; x < 120; x++) {
            int at = y*427+x;
            for (int shift = 0; shift < 24; shift += 8) {
                int base = (pixels[0]>>shift)&255;
                int on = (int)((original[at]>>shift)&255)-base;
                int off = (int)((pixels[at]>>shift)&255)-base;
                int alpha = x < 48 ? 128 : (int)(page.style.colour[MS_TextFillColorTertiary]>>24);
                int full = x < 48 ? 255 : (int)(page.style.colour[MS_TextFillColorPrimary]>>24);
                int difference = off*full-on*alpha;
                CHECK(difference >= -3*full && difference <= 3*full);
            }
            if (pixels[at] == pixels[0]) continue;
            if (x >= 48) text++;
            else {
                CHECK(x >= 16 && x < 32 && y >= 8 && y < 24);
                icon++;
            }
        }
        CHECK(icon > 80 && text > 100);
        CHECK(view_draw(&page,&c,true,false,0) && !memcmp(pixels,original,sizeof original));
        page.style = style;
    }
    CHECK(caption_hit(&w,42,20,128) == IM_CAPTION_ICON);
    page.caption_scale = 225;
    CHECK(caption_height(&page) == 36 && view_draw(&page,&c,true,false,0));
    CHECK(page.title_box.bottom > PX(32) && page.title_box.bottom <= PX(36));
    page.caption_scale = 100;
    page.caption_live = true;
    page.caption_height = caption_height(&page);
    page.insets = (im_caption_metrics){0};
    CHECK(!view_draw(&page,&c,true,false,0));
    for (int shape = 0; shape < 2; shape++) for (int dpi = 96; dpi <= 288; dpi += 24) {
        CHECK(game_ready(&page.game,board_level(EASY),EASY,shape,false));
        view_measure(&page);
        page.insets = (im_caption_metrics){.dpi=dpi,.right_inset=138*dpi/96};
        c.scale = dpi/96.f;
        c.width = page.width*dpi/96;
        c.height = 232*dpi/96;
        c.pixels = im_alloc((size_t)c.width*c.height*4);
        CHECK(view_draw(&page,&c,true,false,0));
        im_free(c.pixels);
        CHECK(caption_hit(&w,16*dpi/96,8*dpi/96,dpi) == IM_CAPTION_ICON);
        CHECK(caption_hit(&w,32*dpi/96,8*dpi/96,dpi) == IM_CAPTION_DRAG);
        page.flag_mode = false;
        im_event e = {.kind=IM_POINTER_DOWN,.x=(page.width-110)*dpi/96,.y=52*dpi/96};
        CHECK(view_event(&w,&e));
        e.kind = IM_POINTER_UP;
        CHECK(view_event(&w,&e) && page.flag_mode);
        for (int device = 0; device < 3; device++) {
            im_rect r = tile_box(&page,device,page.scale,0);
            e = (im_event){.kind=device ? IM_TOUCH_DOWN : IM_POINTER_DOWN,
                .pointer_kind=device,.pointer_id=device,.timestamp_ms=100,
                .x=(r.left+r.right)/(2*IM_ONE),.y=(r.top+r.bottom)/(2*IM_ONE)};
            view_event(&w,&e);
            e.kind = device ? IM_TOUCH_UP : IM_POINTER_UP;
            e.timestamp_ms += 10;
            view_event(&w,&e);
            CHECK(page.game.cells[device].mark == FLAG);
        }
    }
    square_release(&page);
    return 0;
}

/* A game that is lost in a real window, with its frames and its clock. */
static struct { bool played, still, bad; uint64_t at; int seen; uint32_t before, last, rest, frame[64]; } wave;

static void wave_tick(im_window *window) {
    if (!wave.played) {
        /* Between two frames, as input comes. */
        wave.played = true;
        im_rect r = tile_box(&v,0,v.scale,v.caption_live ? 0 : 32);
        im_event e = {.kind=IM_POINTER_DOWN,.mouse_button=IM_MOUSE_BUTTON_PRIMARY,.mouse_buttons=IM_MOUSE_BUTTON_MASK_PRIMARY,
                      .x=(r.left+r.right)/2/IM_ONE,.y=(r.top+r.bottom)/2/IM_ONE};
        window->event(window,&e);
        e.kind = IM_POINTER_UP;
        e.mouse_buttons = 0;
        window->event(window,&e);
        window->event(window,&(im_event){.kind=IM_POINTER_LEAVE});
        wave.at = v.now;
        wave.bad = v.game.board.state != LOST;
        if (wave.bad) {
            im_window_close(window);
            return;
        }
    }
    view_tick(window);
}

static void wave_paint(im_window *window, im_canvas *canvas) {
    view_paint(window,canvas);
    im_rect top = tile_box(&v,0,v.scale,v.caption_live ? 0 : 32);
    im_rect end = tile_box(&v,v.game.board.count-1,v.scale,v.caption_live ? 0 : 32);
    uint32_t sum = 2166136261u;
    for (int y = top.top/IM_ONE; y < end.bottom/IM_ONE && y < canvas->height; y++)
        for (int x = top.left/IM_ONE; x < end.right/IM_ONE; x++) sum = (sum^canvas->pixels[y*canvas->width+x])*16777619u;
    if (!wave.played) {
        wave.before = sum;
        if (!im_window_request_frame(window,40)) im_window_close(window);
    } else if (v.motion.length) {
        /* A frame of the way, asked for by the program alone. */
        if (v.now > wave.at && sum != wave.last && sum != wave.before && wave.seen < 64) wave.frame[wave.seen++] = sum;
        wave.last = sum;
    } else if (v.now-wave.at < 1000) {
        if (wave.still && wave.rest && wave.rest != sum) wave.bad = true;
        wave.rest = sum;
        if (!im_window_request_frame(window,1000)) wave.bad = true;
    } else {
        if (wave.rest != sum) wave.bad = true;
        im_window_close(window);
    }
}

static int moving(void) {
    im_window window;
    uint32_t rest[2];
    for (int still = 0; still < 2; still++) {
        memset(&wave,0,sizeof wave);
        memset(&v,0,sizeof v);
        CHECK(view_init(&v,&window,EASY,SQUARE,false));
        im_appearance system;
        im_appearance_read_window(&window,&system);
        if (system.reduced_animation) im_print("Windows' own animations are off: no motion is right\n");
        uint8_t map[100] = {0};
        for (int i = 0; i < 14; i++) map[i*7] = 1;
        CHECK(v.game.board.count == 100 && fixture_start(&v.game,board_level(EASY),EASY,SQUARE,false,map,100));
        v.now = (uint64_t)v.clock_ns()/1000000;
        CHECK(game_move(&v.game,1,OPEN,v.now));
        v.game.settings.animations = !still;
        wave.still = still;
        view_layout(&v);
        window.paint = wave_paint;
        window.tick = wave_tick;
        CHECK(im_window_run(&window,false));
        CHECK(!wave.bad && wave.rest && !v.failed);
        int between = 0;
        for (int i = 0; i < wave.seen; i++) between += wave.frame[i] != wave.rest;
        CHECK(still || system.reduced_animation ? !wave.seen : between >= 2);
        rest[still] = wave.rest;
        square_release(&v);
    }
    CHECK(rest[0] == rest[1]);
    return 0;
}

/* A paint of the whole window, as it follows an event. */
static void paint_whole(im_window *window, im_canvas *canvas) {
    ((View *)window->user)->whole = true;
    view_paint(window,canvas);
}

int im_main(void) {
    CHECK(!caption());
    im_window window;
    CHECK(view_init(&v,&window,EASY,SQUARE,false));
    CHECK(im_equal(v.flags,"014") && im_equal(v.seconds,"000"));
    CHECK(!focus(&window));
    CHECK(!contacts(&window));
    CHECK(!sizes());
    CHECK(game_ready(&v.game,board_custom(40,24,5),CUSTOM,SQUARE,0));
    for (int i = 0; i < 960; i++) CHECK(game_move(&v.game,i,MARK,0));
    view_layout(&v);
    CHECK(im_equal(v.flags,"−955") && !v.failed);
    counter(v.flags,-100);
    CHECK(im_equal(v.flags,"−100"));
    counter(v.flags,-1);
    CHECK(im_equal(v.flags,"−01"));
    CHECK(game_ready(&v.game,board_level(EASY),EASY,SQUARE,0));
    view_measure(&v);
    Board *b = &v.game.board;
    b->state = PLAYING;
    for (int i = 0; i <= 999; i++) {
        v.now = i*1000;
        view_layout(&v);
        CHECK(v.items[14].width == v.items[10].width);
    }
    CHECK(im_equal(v.seconds,"999"));
    CHECK(board_pause(b,1,v.now));
    v.now += 1000;
    view_layout(&v);
    CHECK(im_equal(v.items[v.count-2].name,"Paused") && im_equal(v.seconds,"999"));
    b->paused = false;
    b->state = LOST;
    b->elapsed = 41000;
    view_layout(&v);
    CHECK(im_equal(v.seconds,"042") && im_equal(v.items[v.count-2].name,"Game over"));
    CHECK(game_ready(&v.game,board_level(EASY),EASY,SQUARE,0));
    window.active = true;
    im_canvas canvas = {.full_redraw=true,.pixels=pixels,.width=641,.height=812,.scale=1.5f};
    CHECK(view_event(&window,&(im_event){.kind=IM_DPI_CHANGED,.dpi=144,.scale=1.5f}));
    CHECK(view_event(&window,&(im_event){.kind=IM_THEME_CHANGED}));
    paint_whole(&window,&canvas);
    CHECK(!window.failed && v.scale == IM_ONE*3/2 && v.width == 427 && im_equal(v.seconds,"000"));
    int ink = 0;
    for (int y = 84; y < 114; y++) for (int x = 27; x < 57; x++)
        if ((pixels[y*641+x] & (UINT32_MAX >> 8)) == (v.style.colour[MS_flag] & (UINT32_MAX >> 8))) ink++;
    CHECK(ink > 0);
    v.style.transparency = true;
    CHECK(view_draw(&v,&canvas,true,true,32));
    for (int i = 0; i < canvas.width*canvas.height; i++) CHECK((pixels[i] >> 24) >= 204);
    paint_whole(&window,&canvas);
    uint32_t active = pixels[0];
    window.active = false;
    v.hover = v.pressed = FLAGS;
    CHECK(view_event(&window,&(im_event){.kind=IM_WINDOW_ACTIVE_CHANGED,.active=false}));
    CHECK(!v.hover && !v.pressed);
    paint_whole(&window,&canvas);
    CHECK(pixels[0] != active || v.style.palette.theme == IM_CONTRAST);
    CHECK(b->state == READY && b->left == 14);
    window.active = true;
    CHECK(!view_draw(&v,&(im_canvas){0},true,false,32));
    uint32_t sample[2];
    canvas.width = 427; canvas.height = 573; canvas.scale = 1;
    CHECK(view_draw(&v,&canvas,true,false,0));
    /* The 18 DIP action uses the authored 20 grid at its actual device size. */
    static uint32_t expected[427*573];
    surface_draw(expected,427,573,&v.style,true,false,0);
    im_surface target = {.pixels=expected,.width=427,.height=573,.stride=427,.scale=IM_ONE,.palette=v.style.palette};
    uint32_t colour = v.style.colour[MS_TextFillColorPrimary];
    CHECK(im_icon_draw_grid(&target,im_host_allocator(&v.host),IM_ICON_FLAG,IM_ICON_REGULAR,IM_ICON_GRID_20,
                            (im_rect){305*IM_ONE,43*IM_ONE,323*IM_ONE,61*IM_ONE},colour,colour,false));
    for (int y = 43; y < 61; y++) for (int x = 305; x < 323; x++)
        CHECK(pixels[y*427+x] == expected[y*427+x]);
    sample[0] = pixels[32*427]; sample[1] = pixels[330*427];
    canvas.height -= 32;
    CHECK(view_draw(&v,&canvas,true,false,32));
    CHECK(sample[0] == pixels[0] && sample[1] == pixels[298*427]);
    CHECK(im_window_run(&window,true));
    window.paint = paint;
    window.tick = tick;
    CHECK(b->state == READY);
    CHECK(im_window_run(&window,false));
    CHECK(late_release && holds == 2 && ticks && paints >= 2 && advanced && !im_window_open_count());
    square_release(&v);
    CHECK(!activation());
    square_release(&v);
    CHECK(!moving());
    return 0;
}
