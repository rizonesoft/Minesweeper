#include "board_view.h"
#include "play.h"
#include "png.h"
#include <impossible/file.h>
#include <impossible/text.h>
#include <impossible/thread.h>

#define CHECK(test) do { if (!(test)) { im_print(#test "\n"); return 1; } } while (0)
static View v;
static im_window window;

static bool key(int k, bool down) {
    return window.event(&window,&(im_event){.kind=down ? IM_KEY_DOWN : IM_KEY_UP,.key=k});
}

static void press(int k) {
    key(k,true);
    key(k,false);
}

static im_event point(int i, int kind, int device, uint32_t time) {
    im_rect r = tile_box(&v,i,v.scale,32);
    return (im_event){.kind=kind,.x=(r.left+r.right)/(2*IM_ONE),.y=(r.top+r.bottom)/(2*IM_ONE),
        .pointer_kind=device,.pointer_id=device,.timestamp_ms=time};
}

static void click(int i, int device, uint32_t duration) {
    im_event e = point(i,device ? IM_TOUCH_DOWN : IM_POINTER_DOWN,device,100);
    window.event(&window,&e);
    e.kind = device ? IM_TOUCH_UP : IM_POINTER_UP;
    e.timestamp_ms += duration;
    window.event(&window,&e);
}

static int finish(int device) {
    press(113);
    CHECK(v.game.board.state == READY && v.game.needs_layout == 2);
    if (device >= 3) {
        CHECK(window.event(&window,&(im_event){.kind=IM_KEY_DOWN,.key=9,.mods=IM_MOD_SHIFT}));
        for (int j = 0; j < 10 && v.focus != GRID; j++) press(9);
        CHECK(v.focus == GRID);
        press(36);
        press(33);
    }
    for (int i = 0; i < 100; i++) {
        if (device >= 3) {
            if (i && !(i%10)) { press(36); press(40); }
            else if (i) press(39);
            CHECK(v.tile_focus == i);
        }
        if (v.game.cells[i].mine || v.game.cells[i].open) continue;
        if (device < 3) click(i,device,20);
        else press(device == 3 ? 32 : 13);
        CHECK(v.game.cells[i].open && !v.game.needs_layout);
        if (v.game.board.state == CLEARED) break;
    }
    CHECK(v.game.board.state == CLEARED && !v.game.board.left);
    CHECK(v.message > 0 && v.focus == AGAIN);
    return 0;
}

static uint32_t pixels[450*710];

static int draw(void) {
    im_canvas c = {.full_redraw=true,.pixels=pixels,.scale=1,.width=v.width,.height=v.height-32};
    CHECK(view_draw(&v,&c,true,false,32));
    return 0;
}

static int snapshot(const char *square, const char *hex) {
    if (!im_has_argument(L"frames")) return 0;
    im_allocator memory = im_host_allocator(&v.host);
    im_png_alloc alloc = {memory.alloc,memory.free,memory.ctx};
    int h = v.height-32;
    for (int i = 0; i < h*v.width; i++) pixels[i] |= 0xff000000u;
    im_image image = {v.width,h,v.width*4,IM_PIXEL_BGRA8,(uint8_t *)pixels,sizeof pixels};
    uint8_t *bytes;
    size_t size;
    CHECK(im_png_encode(&image,NULL,&alloc,&bytes,&size) == IM_IMAGE_OK);
    im_result result = im_write(v.game.board.shape == HEXAGON ? hex : square,bytes,size,false,"frame");
    alloc.free(alloc.ctx,bytes,size);
    CHECK(result == IM_OK);
    return 0;
}

static void button(int x,int y) {
    im_event e = {.kind=IM_POINTER_DOWN,.x=x,.y=y};
    window.event(&window,&e);
    e.kind = IM_POINTER_UP;
    window.event(&window,&e);
}

static int controls(void) {
    press(113);
    CHECK(!draw() && im_equal(v.seconds,"000"));
    uint32_t idle[18*18];
    for (int y = 0; y < 18; y++)
        memcpy(idle+18*y,pixels+(11+y)*v.width+v.width-122,18*sizeof *pixels);
    button(v.width-110,20);
    CHECK(v.flag_mode && v.focus == FLAGS && !draw());
    CHECK(v.items[4].icon == IM_ICON_FLAG && v.items[4].ink == MS_cyan);
    Style old = v.style;
    im_appearance system = {0};
    system.palette.theme = IM_CONTRAST;
    style_update(&v.style,&system,FOLLOW_SYSTEM);
    view_layout(&v);
    CHECK(v.items[4].variant == IM_ICON_FILLED);
    v.style = old;
    int changed = 0;
    for (int y = 0; y < 18; y++)
        changed += memcmp(idle+18*y,pixels+(11+y)*v.width+v.width-122,18*sizeof *pixels) != 0;
    CHECK(changed > 5);
    click(0,1,10);
    CHECK(v.game.cells[0].mark == FLAG && !draw() && im_equal(v.flags,"013"));
    CHECK(!snapshot("flag-square.png","flag-hex.png"));
    key('F',true);
    key('F',true);
    key('F',false);
    CHECK(v.game.cells[0].mark == QUESTION && v.flag_mode);
    press('F');
    CHECK(v.game.cells[0].mark == NONE && !draw() && im_equal(v.flags,"014"));
    button(v.width-110,20);
    CHECK(!v.flag_mode);
    press(32);
    CHECK(v.flag_mode);
    press(13);
    CHECK(!v.flag_mode);
    press('F');
    CHECK(v.flag_mode);
    press('F');
    CHECK(!v.flag_mode);
    click(0,1,469);
    CHECK(v.game.cells[0].open);
    uint32_t seed = v.seed;
    button(v.width/2,66);
    CHECK(v.focus == NEW_GAME && !draw() && im_equal(v.seconds,"000") && v.game.needs_layout == 2);
    click(0,2,12);
    CHECK(v.game.cells[0].open && v.seed != seed);
    button(v.width/2,66);
    for (int k = 13; k <= 32; k += 19) {
        CHECK(game_move(&v.game,0,MARK,v.now));
        press(k);
        CHECK(!v.game.cells[0].mark && v.game.board.left == 14);
    }
    press(9);
    CHECK(v.focus == GRID);
    press(37); press(38);
    CHECK(v.tile_focus == 0);
    press(35); press(39);
    CHECK(v.tile_focus == 9);
    press(34); press(40);
    CHECK(v.tile_focus == 99);
    press(36); press(39); press(38);
    CHECK(v.tile_focus == 81);
    press(33); press(40);
    CHECK(v.tile_focus == 11);
    if (v.game.board.shape == HEXAGON) {
        window.event(&window,&(im_event){.kind=IM_KEY_DOWN,.key=40,.mods=IM_MOD_SHIFT});
        CHECK(v.tile_focus == 22);
        window.event(&window,&(im_event){.kind=IM_KEY_DOWN,.key=38,.mods=IM_MOD_SHIFT});
        CHECK(v.tile_focus == 11);
    }
    return 0;
}

static int focus_repeat(void) {
    const int actions[] = {'F',113,32,13};
    for (int i = 0; i < 4; i++) {
        press(113);
        v.focus = GRID;
        v.tile_focus = 0;
        int k = actions[i];
        CHECK(key(k,true));
        CHECK(window.event(&window,&(im_event){.kind=IM_WINDOW_FOCUS_LOST}));
        CHECK(window.event(&window,&(im_event){.kind=IM_WINDOW_ACTIVE_CHANGED,.active=true}));
        if (k == 113) CHECK(game_move(&v.game,1,MARK,v.now));
        uint64_t revision = v.game.revision;
        window.event(&window,&(im_event){.kind=IM_KEY_DOWN,.key=k,.key_repeat=true});
        CHECK(!v.action_key && !v.pressed);
        key(k,false);
        CHECK(v.game.revision == revision);
        press(k);
        if (k == 'F') CHECK(v.game.cells[0].mark == QUESTION);
        else if (k == 113) CHECK(!v.game.cells[1].mark);
        else CHECK(v.game.cells[0].open);

        CHECK(key(k,true));
        window.event(&window,&(im_event){.kind=IM_WINDOW_FOCUS_LOST});
        window.event(&window,&(im_event){.kind=IM_WINDOW_ACTIVE_CHANGED,.active=true});
        /* The physical key was released while another window had focus. */
        if (k == 113) CHECK(game_move(&v.game,1,MARK,v.now));
        v.tile_focus = 1;
        if (k == 32 || k == 13) CHECK(game_ready(&v.game,board_level(EASY),EASY,v.game.board.shape,0));
        press(k);
        if (k == 'F') CHECK(v.game.cells[1].mark == FLAG);
        else if (k == 113) CHECK(!v.game.cells[1].mark);
        else CHECK(v.game.cells[1].open);
    }
    return 0;
}

static int transitions(void) {
    press(113);
    CHECK(window.event(&window,&(im_event){.kind=IM_DPI_CHANGED,.scale=2,.dpi=192}));
    im_event e = point(4,IM_TOUCH_DOWN,1,100);
    CHECK(v.scale == PX(2));
    CHECK(window.event(&window,&e) && v.tile_held == 4);
    e.kind = IM_TOUCH_UP;
    e.timestamp_ms += 470;
    window.event(&window,&e);
    CHECK(v.game.cells[4].mark == FLAG);
    window.event(&window,&(im_event){.kind=IM_DPI_CHANGED,.scale=1,.dpi=96});
    CHECK(!draw());
    button(v.width-110,20);
    CHECK(v.flag_mode);
    press(113);
    CHECK(v.flag_mode);
    click(0,1,10);
    CHECK(v.game.cells[0].mark == FLAG);
    button(v.width/2,66);
    CHECK(v.flag_mode && !v.game.cells[0].mark);
    button(v.width-110,20);
    CHECK(!v.flag_mode);

    v.focus = GRID;
    v.tile_focus = 0;
    CHECK(key(32,true) && v.action_key);
    click(6,0,0);
    CHECK(!v.keyboard && !v.action_key && v.tile_focus == 6 && v.game.cells[6].open);
    uint64_t revision = v.game.revision;
    key(32,false);
    CHECK(v.game.revision == revision);

    press(113);
    e = point(0,IM_POINTER_DOWN,0,100);
    CHECK(window.event(&window,&e));
    v.now = 1;
    uint64_t before = (uint64_t)im_clock_monotonic_ns()/1000000;
    e.kind = IM_POINTER_UP;
    play_up(&v,&e,GRID,0);
    CHECK(v.game.board.state == PLAYING && v.game.board.resumed >= before);
    press(113);
    return 0;
}

static int cancellation(void) {
    press(113);
    for (int d = 0; d < 3; d++) {
        im_event down = point(0,d ? IM_TOUCH_DOWN : IM_POINTER_DOWN,d,100);
        im_event up = point(0,d ? IM_TOUCH_UP : IM_POINTER_UP,d,700);
        im_event move = point(1,d ? IM_TOUCH_MOVE : IM_POINTER_MOVE,d,105);
        uint64_t revision = v.game.revision;
        for (int n = 0; n < 6; n++) {
            CHECK(window.event(&window,&down));
            im_event second = point(3,IM_TOUCH_DOWN,1,105);
            second.pointer_id = 90;
            if (d == 1) {
                /* A second touch contact starts a pinch and cancels pending single-touch play. */
                CHECK(window.event(&window,&second));
                CHECK(!v.held && v.tile_held == -1 && !board_tile(&v,0).pressed);
                second.kind = IM_TOUCH_UP;
                CHECK(window.event(&window,&second));
                window.event(&window,&up);
                CHECK(!v.hold_due && !v.pressed && v.game.revision == revision &&
                      !v.game.entries && v.game.board.left == 14 && !v.game.board.elapsed);
                CHECK(window.event(&window,&down));
            } else {
                CHECK(!window.event(&window,&second));
                second.kind = IM_TOUCH_UP;
                CHECK(!window.event(&window,&second));
                CHECK(v.tile_held == 0 && board_tile(&v,0).pressed);
            }
            if (n == 5) {
                im_rect first = tile_box(&v,0,v.scale,32);
                im_event gap = move;
                gap.x = (first.right+tile_box(&v,1,v.scale,32).left)/(2*IM_ONE);
                gap.y = down.y;
                CHECK(tile_hit(&v,gap.x,gap.y) == -1);
                CHECK(window.event(&window,&gap));
                gap.x = down.x;
                window.event(&window,&gap);
                CHECK(!v.pressed && !v.hold_due);
            } else if (n < 2) {
                CHECK(window.event(&window,&move));
                if (n) window.event(&window,&(im_event){.kind=move.kind,.pointer_id=d,
                                                        .pointer_kind=d,.x=down.x,.y=down.y});
                CHECK(!board_tile(&v,0).pressed);
            } else {
                im_event e = down;
                e.kind = n == 2 ? IM_WINDOW_FOCUS_LOST : n == 3 ? IM_DPI_CHANGED :
                         d ? IM_TOUCH_CANCEL : IM_POINTER_CANCEL;
                CHECK(window.event(&window,&e));
            }
            window.event(&window,&up);
            CHECK(!v.hold_due && !v.pressed && v.game.revision == revision &&
                  !v.game.entries && v.game.board.left == 14 && !v.game.board.elapsed);
        }
        window.event(&window,&down);
        press(113);
        CHECK(!window.event(&window,&up) && v.game.board.state == READY && !v.game.cells[0].mark);
    }
    return 0;
}

static int holds(void) {
    for (int d = 1; d <= 2; d++) {
        for (int questions = 0; questions < 2; questions++) {
            press(113);
            v.game.settings.questions = questions;
            click(2,d,470);
            CHECK(v.game.cells[2].mark == FLAG && v.game.board.left == 13);
            click(2,d,1);
            CHECK(v.game.board.state == READY && v.game.cells[2].mark == FLAG);
            click(2,d,900);
            CHECK(v.game.cells[2].mark == (questions ? QUESTION : NONE));
            if (questions) click(2,d,470);
            CHECK(v.game.cells[2].mark == NONE && v.game.board.left == 14);
        }
        im_event e = point(2,IM_TOUCH_DOWN,d,UINT32_MAX-100);
        CHECK(window.event(&window,&e) && v.hold_due == v.now+470);
        v.now += 469;
        play_hold(&v);
        CHECK(v.game.board.left == 14);
        v.now++;
        play_hold(&v);
        CHECK(v.held == GRID && !v.pressed && v.game.cells[2].mark == FLAG);
        e.kind = IM_TOUCH_UP;
        e.timestamp_ms += 720;
        window.event(&window,&e);
        CHECK(v.game.cells[2].mark == FLAG && v.game.board.state == READY);
    }
    /* A pen flags with its button held, however short the touch, and opens without it. */
    for (int held = 1; held >= 0; held--) {
        press(113);
        im_event pen = point(2,IM_TOUCH_DOWN,IM_POINTER_KIND_PEN,100);
        pen.pen_flags = held ? IM_PEN_FLAG_BARREL : 0;
        window.event(&window,&pen);
        pen.kind = IM_TOUCH_UP;
        pen.timestamp_ms += 10;
        window.event(&window,&pen);
        CHECK(v.game.cells[2].mark == (held ? FLAG : NONE) && v.game.cells[2].open == !held);
    }
    return 0;
}

static bool mouse(int tile, int button, unsigned mask, bool down, bool twice) {
    im_event e = point(tile,down ? IM_POINTER_DOWN : IM_POINTER_UP,0,1234);
    e.mouse_button = button;
    e.mouse_buttons = mask;
    e.is_double_click = twice;
    return window.event(&window,&e);
}

static void toggle_flags(int device) {
    if (device == 3) {
        v.focus = FLAGS;
        press('F');
        return;
    }
    im_event e = point(0,device ? IM_TOUCH_DOWN : IM_POINTER_DOWN,device,100);
    e.x = v.width-110;
    e.y = 20;
    window.event(&window,&e);
    e.kind = device ? IM_TOUCH_UP : IM_POINTER_UP;
    window.event(&window,&e);
}

static int mark_cycles(void) {
    for (int device = 0; device < 4; device++) {
        for (int q = 0; q <= 1; q++) {
            press(113);
            v.game.settings.questions = q;
            toggle_flags(device);
            CHECK(v.flag_mode && !draw() && v.items[4].ink == MS_cyan);
            for (int i = 0; i < 2+q; i++) {
                if (device == 3) {
                    v.focus = GRID;
                    v.tile_focus = 0;
                    press('F');
                } else click(0,device,10);
                CHECK(v.game.cells[0].mark == (i+1)%(2+q));
                CHECK(v.game.board.left == (i ? 14 : 13) && v.game.board.state == READY);
            }
            toggle_flags(device);
            CHECK(!v.flag_mode && !draw() && v.items[4].ink != MS_cyan);
            if (device == 3) { v.focus = GRID; press(32); }
            else click(0,device,10);
            CHECK(v.game.cells[0].open);
        }
    }
    return 0;
}

static int outside_release(void) {
    press(113);
    for (int d = 0; d < 3; d++) {
        im_event e = point(0,d ? IM_TOUCH_DOWN : IM_POINTER_DOWN,d,100);
        if (!d) {
            e.mouse_button = IM_MOUSE_BUTTON_PRIMARY;
            e.mouse_buttons = IM_MOUSE_BUTTON_MASK_PRIMARY;
        }
        uint64_t revision = v.game.revision;
        CHECK(window.event(&window,&e) && board_tile(&v,0).pressed);
        e.kind = d ? IM_TOUCH_UP : IM_POINTER_UP;
        e.mouse_buttons = 0;
        e.x = -1;
        e.timestamp_ms += 470;
        CHECK(window.event(&window,&e));
        CHECK(!v.held && !v.pressed && !v.hold_due && !board_tile(&v,0).pressed);
        CHECK(v.game.revision == revision && v.game.board.state == READY && !v.game.entries &&
              !v.game.board.elapsed && v.game.board.left == 14 && !v.game.cells[0].mark && !v.game.cells[0].open);
    }
    return 0;
}

static int right_click(void) {
    press(113);
    for (int q = 0; q <= 1; q++) {
        v.game.settings.questions = q;
        for (int i = 0; i < 2+q; i++) {
            CHECK(mouse(0,IM_MOUSE_BUTTON_SECONDARY,IM_MOUSE_BUTTON_MASK_SECONDARY,true,i == 1));
            CHECK(v.game.cells[0].mark == i);
            CHECK(mouse(0,IM_MOUSE_BUTTON_SECONDARY,0,false,false));
            CHECK(v.game.cells[0].mark == (i+1)%(2+q));
            CHECK(v.game.board.state == READY && v.game.board.left == (i ? 14 : 13));
        }
    }
    CHECK(mouse(0,IM_MOUSE_BUTTON_SECONDARY,IM_MOUSE_BUTTON_MASK_SECONDARY,true,false));
    CHECK(!mouse(0,IM_MOUSE_BUTTON_PRIMARY,IM_MOUSE_BUTTON_MASK_SECONDARY,false,false));
    im_event stray = point(0,IM_TOUCH_UP,IM_POINTER_KIND_TOUCH,1240);
    stray.pointer_id = v.pointer_id;
    CHECK(!window.event(&window,&stray));
    CHECK(v.held == GRID && !v.game.cells[0].mark);
    CHECK(mouse(1,IM_MOUSE_BUTTON_SECONDARY,0,false,false));
    CHECK(!v.game.cells[0].mark && !v.game.cells[1].mark);
    /* The other button on another square ends the press: neither release moves. */
    for (int second = 0; second < 2; second++) {
        press(113);
        int buttons[] = {IM_MOUSE_BUTTON_PRIMARY,IM_MOUSE_BUTTON_SECONDARY};
        unsigned masks[] = {IM_MOUSE_BUTTON_MASK_PRIMARY,IM_MOUSE_BUTTON_MASK_SECONDARY};
        uint64_t revision = v.game.revision;
        CHECK(mouse(0,buttons[!second],masks[!second],true,false) && board_tile(&v,0).pressed);
        CHECK(mouse(3,buttons[second],masks[0]|masks[1],true,false));
        CHECK(!v.pressed && !board_tile(&v,0).pressed && !board_tile(&v,3).pressed);
        mouse(3,buttons[second],masks[!second],false,false);
        mouse(0,buttons[!second],0,false,false);
        CHECK(!v.held && v.game.revision == revision && v.game.board.state == READY);
    }
    return 0;
}

static void around(int route, bool down) {
    int left = IM_MOUSE_BUTTON_PRIMARY, right = IM_MOUSE_BUTTON_SECONDARY;
    unsigned primary = IM_MOUSE_BUTTON_MASK_PRIMARY, secondary = IM_MOUSE_BUTTON_MASK_SECONDARY;
    if (!route) { key(13,down); return; }
    if (route <= 2) {
        if (down && route == 1) click(1,0,10);
        mouse(1,route == 1 ? left : IM_MOUSE_BUTTON_MIDDLE,
              down ? (route == 1 ? primary : IM_MOUSE_BUTTON_MASK_MIDDLE) : 0,down,down && route == 1);
        return;
    }
    int first = (down ? route >= 5 : route%2 == 0) ? right : left;
    int other = first == left ? right : left;
    mouse(1,first,(down ? first : other) == left ? primary : secondary,down,false);
    mouse(1,other,down ? primary | secondary : 0,down,false);
}

static int chords(int route, int wrong) {
    press(113);
    Board *b = &v.game.board;
    uint8_t mines[100] = {1};
    for (int i = 87; i < 100; i++) mines[i] = 1;
    CHECK(board_init(b,b->shape,10,10,v.game.cells,960,mines,100));
    v.game.needs_layout = 0;
    CHECK(game_move(&v.game,1,OPEN,v.now));
    v.focus = GRID;
    v.tile_focus = 1;
    int safe = b->safe;
    CHECK(!draw());
    for (int marked = 0; marked <= 1; marked++) {
        if (marked) CHECK(game_move(&v.game,wrong ? 2 : 0,MARK,v.now));
        if (marked && route >= 3) {
            for (int cancel = 0; cancel < 2; cancel++) {
                around(route,true);
                im_event stop = point(2,cancel ? IM_POINTER_CANCEL : IM_POINTER_MOVE,0,1240);
                window.event(&window,&stop);
                CHECK(!board_tile(&v,2).pressed);
                around(route,false);
                CHECK(!v.held && b->safe == safe && b->state == PLAYING);
            }
        }
        around(route,true);
        int near[8], n = neighbours(b->shape,10,100,1,near);
        for (int j = 0; j < n; j++) {
            int i = near[j];
            CHECK(board_tile(&v,i).pressed == (v.game.cells[i].mark != FLAG));
        }
        CHECK(!draw());
        if (!route && !wrong && marked) CHECK(!snapshot("around-square.png","around-hex.png"));
        im_rect r = tile_box(&v,2,v.scale,32);
        int centre = (r.top+r.bottom)/(2*IM_ONE)*v.width+(r.left+r.right)/(2*IM_ONE);
        uint32_t pressed = pixels[centre];
        uint64_t revision = v.game.revision;
        around(route,false);
        CHECK(v.game.revision == revision+marked);
        if (!marked) {
            CHECK(b->safe == safe && b->state == PLAYING);
            CHECK(!draw() && pixels[centre] != pressed);
        }
        else if (wrong) CHECK(b->state == LOST && b->hit == 0);
        else {
            CHECK(b->safe < safe && b->cells[0].mark == FLAG);
            for (int j = 0; j < n; j++) CHECK(!near[j] || b->cells[near[j]].open);
        }
    }
    return 0;
}

static int last_chord(int route) {
    press(113);
    Board *b = &v.game.board;
    uint8_t packed[100] = {5};
    for (int i = 1; i < 100; i++) packed[i] = i >= 87 ? 1 : i == 2 ? 0 : 2;
    CHECK(board_restore(b,b->shape,v.game.cells,board_level(EASY),PLAYING,5000,packed,100));
    v.game.needs_layout = 0;
    CHECK(board_pause(b,0,v.now));
    v.focus = GRID;
    v.tile_focus = 1;
    uint32_t wins = v.game.scores[b->shape][EASY].wins;
    around(route,true);
    if (!route) key(13,true);
    CHECK(b->safe == 1 && board_tile(&v,2).pressed);
    around(route,false);
    if (!route) key(13,false);
    CHECK(b->state == CLEARED && b->left == 0 && v.game.scores[b->shape][EASY].wins == wins+1);
    if (!route) CHECK(!draw() && !snapshot("focus-square.png","focus-hex.png"));
    button(v.width/2,66);
    CHECK(b->state == READY && v.game.scores[b->shape][EASY].wins == wins+1);
    return 0;
}

static Element *control(Control id) {
    for (int i = 0; i < v.count; i++) if (v.items[i].control == id) return &v.items[i];
    return NULL;
}

static int result_pixels(void) {
    int original = v.width;
    im_canvas narrow = {.full_redraw=true,.pixels=pixels,.scale=1,.width=360,.height=v.height-32};
    v.growth = v.message;
    CHECK(view_draw(&v,&narrow,true,false,32));
    CHECK(v.line_count >= 2);
    const char *part = v.detail;
    for (int i = 0; i < v.line_count; i++) {
        for (const char *p = v.lines[i]; *p; p++) CHECK(*p == *part++);
        if (*part) CHECK(*part++ == ' ');
        int y = (control(AGAIN)->y/IM_ONE)-32-8-(v.line_count-i)*20;
        int ink = 0;
        for (int j = y+3; j < y+18; j++) for (int x = 28; x < 332; x++)
            ink += pixels[j*360+x] != pixels[j*360+24];
        CHECK(ink > 10);
    }
    CHECK(!*part);
    narrow.height -= v.message;
    CHECK(view_draw(&v,&narrow,true,false,32) && !v.growth);
    v.width = original;
    Style old = v.style;
    im_appearance high = {0};
    high.palette.theme = IM_CONTRAST;
    high.palette.slot[IM_SLOT_COLOR_BUTTON_FACE] = 0xff141414;
    high.palette.slot[IM_SLOT_COLOR_BUTTON_TEXT] = 0xffefefef;
    high.palette.slot[IM_SLOT_COLOR_HIGHLIGHT] = 0xff112233;
    high.palette.slot[IM_SLOT_COLOR_HIGHLIGHT_TEXT] = 0xffeeddbb;
    style_update(&v.style,&high,FOLLOW_SYSTEM);
    v.hover = AGAIN;
    for (int pressed = 0; pressed < 2; pressed++) {
        v.pressed = pressed ? AGAIN : NO_CONTROL;
        CHECK(!draw());
        Element *e = control(AGAIN);
        int x = e->x/IM_ONE+6, y = e->y/IM_ONE-32+6;
        uint32_t background = pixels[y*v.width+x];
        int ink = 0;
        for (int j = y; j < y+20; j++) for (int k = x+6; k < x+74; k++)
            ink += pixels[j*v.width+k] != background;
        CHECK(ink > 50);
    }
    v.hover = v.pressed = NO_CONTROL;
    v.style = old;
    CHECK(!draw());
    return 0;
}

/* What the player would hear, and how often. */
static int rung[SOUND_COUNT+1], bells;
static void ring(Sound sound) { rung[sound]++; bells++; }
static bool rang(Sound sound) {
    bool only = bells == 1 && rung[sound] == 1;
    memset(rung,0,sizeof rung);
    bells = 0;
    return only;
}
static bool still(void) { return !bells; }

/* The practice game Easy in play, or Hard before its first square. */
static int dealt(Difficulty size, const uint8_t *packed) {
    Shape shape = v.game.board.shape;
    CHECK(game_ready(&v.game,board_level(size),size,shape,size == EASY));
    v.game.settings.sounds = v.game.settings.questions = 1;
    Level l = board_level(size);
    int count = l.width*l.height;
    if (size == EASY) CHECK(board_restore(&v.game.board,shape,v.game.cells,l,PLAYING,0,packed,count) && board_pause(&v.game.board,0,v.now));
    else CHECK(board_init(&v.game.board,shape,l.width,l.height,v.game.cells,960,packed,count));
    v.game.needs_layout = 0;
    view_measure(&v);
    view_layout(&v); /* nothing here is drawn, and Hard has no room in pixels */
    return 0;
}

static int sounded(void) {
    enum { COVER = 0, SAFE_OPEN = 2 };
    static uint8_t packed[960];
    v.sound = ring;
    v.game.settings.sounds = v.game.settings.questions = 1;
    press(113);
    CHECK(still());
    click(0,0,10);
    CHECK(v.game.cells[0].open && rang(OPEN_SOUND));
    click(0,0,10);
    CHECK(still());
    press(113);
    for (int i = 0; i < 3; i++) { /* flag, question mark, empty */
        click(2,1,470);
        CHECK(rang(FLAG_SOUND));
        if (!i) { click(2,1,1); CHECK(still()); } /* a flag keeps its square closed */
    }
    press('P'); press('P');
    CHECK(still());

    memset(packed,SAFE_OPEN,100);
    packed[0] = 1;
    for (int i = 87; i < 100; i++) packed[i] = 1;
    packed[2] = packed[50] = COVER;
    CHECK(!dealt(EASY,packed));
    click(2,0,10);
    CHECK(v.game.board.state == PLAYING && rang(OPEN_SOUND));
    window.event(&window,&(im_event){.kind=IM_KEY_DOWN,.key='Z',.mods=IM_MOD_CTRL});
    key('Z',false);
    CHECK(!v.game.cells[2].open && still()); /* the move was taken back, and without a sound */
    click(0,1,470);
    CHECK(v.game.cells[0].mark == FLAG && rang(FLAG_SOUND));
    im_rect one = tile_box(&v,1,v.scale,32); /* around the number */
    im_event e = {.kind=IM_POINTER_DOWN,.is_double_click=true,.x=(one.left+one.right)/(2*IM_ONE),.y=(one.top+one.bottom)/(2*IM_ONE)};
    v.tile_focus = 1;
    v.focus = GRID;
    window.event(&window,&e);
    e.kind = IM_POINTER_UP;
    window.event(&window,&e);
    CHECK(v.game.cells[2].open && v.game.board.state == PLAYING && rang(OPEN_SOUND));
    click(50,0,10);
    CHECK(v.game.board.state == CLEARED && rang(WIN_SOUND));
    CHECK(!dealt(EASY,packed));
    click(0,0,10);
    CHECK(v.game.board.state == LOST && rang(LOSS_SOUND));
    CHECK(!dealt(EASY,packed));
    v.game.settings.sounds = 0;
    click(2,0,10);
    CHECK(v.game.cells[2].open && still());
    v.game.settings.sounds = 1;
    click(50,0,10);
    CHECK(rang(WIN_SOUND));

    /* The last square is walled in, so more than 200 open at once and the game goes on. */
    Level hard = board_level(HARD);
    int count = hard.width*hard.height, mines = hard.mines, near[8];
    memset(packed,COVER,(size_t)count);
    int walls = neighbours(v.game.board.shape,hard.width,count,count-1,near);
    for (int i = 0; i < walls; i++) packed[near[i]] = 1;
    for (int i = count-2; mines > walls; i--) if (!packed[i]) { packed[i] = 1; walls++; }
    CHECK(!dealt(HARD,packed));
    int before = v.game.board.safe;
    click(0,0,10);
    CHECK(before-v.game.board.safe > 200 && v.game.board.state == PLAYING && rang(OPEN_SOUND));
    v.sound = NULL;
    v.game.settings.sounds = v.game.settings.questions = 0;
    CHECK(game_ready(&v.game,board_level(EASY),EASY,v.game.board.shape,0));
    view_measure(&v);
    return !draw() ? 0 : 1;
}

static uint64_t milliseconds;
static int64_t clock_sample(void) { return milliseconds*1000000; }

static void activate(Control id) {
    Element *e = control(id);
    button((e->x+e->width/2)/IM_ONE,(e->y+e->height/2)/IM_ONE-32);
}

static int cancel_button(Control id) {
    Element *e = control(id);
    CHECK(e);
    im_event p = {.kind=IM_POINTER_DOWN,.x=(e->x+e->width/2)/IM_ONE,.y=(e->y+e->height/2)/IM_ONE-32};
    bool paused = v.game.board.paused;
    CHECK(window.event(&window,&p) && v.held == id);
    p.kind = IM_POINTER_CANCEL;
    CHECK(window.event(&window,&p));
    p.kind = IM_POINTER_UP;
    window.event(&window,&p);
    CHECK(!v.held && v.game.board.paused == paused);
    return 0;
}

static int paused_game(void) {
    static uint32_t hidden[450*710];
    press(113);
    Control focus = v.focus;
    press('P');
    Board *b = &v.game.board;
    CHECK(!b->paused && v.focus == focus && b->state == READY);
    v.clock_ns = clock_sample;
    milliseconds = 1000000;
    click(0,0,10);
    CHECK(b->state == PLAYING && !draw() && v.cache);
    uint64_t revision = v.game.revision;
    uint64_t elapsed = 0;
    CHECK(!cancel_button(PAUSE));
    v.tile_focus = 12;
    for (int route = 0; route < 5; route++) {
        milliseconds += 463;
        elapsed += 463;
        CHECK(control(PAUSE));
        if (!route) {
            im_event e = point(12,IM_TOUCH_DOWN,1,100);
            CHECK(window.event(&window,&e) && v.hold_due);
            CHECK(key('P',true));
            key('P',true);
            key('P',false);
            e.kind = IM_TOUCH_UP;
            e.timestamp_ms += 700;
            CHECK(!window.event(&window,&e));
        } else if (route <= 2) activate(PAUSE);
        else {
            for (int i = 0; i < 10 && v.focus != PAUSE; i++) press(9);
            CHECK(v.focus == PAUSE);
            press(route == 3 ? 13 : 32);
        }
        CHECK(b->paused && v.focus == RESUME && !v.held && !v.hold_due && !v.cache);
        CHECK(b->elapsed == elapsed && !view_pause(&v,true));
        CHECK(!control(GRID) && control(RESUME) && tile_hit(&v,38,126) < 0);
        CHECK(!draw() && !v.tile_draws && !v.cache);
        if (!route) {
            CHECK(!snapshot("paused-square.png","paused-hex.png"));
            CHECK(!draw());
            size_t bytes = v.width*(v.height-32)*sizeof *pixels;
            memcpy(hidden,pixels,bytes);
            Cell saved[100];
            memcpy(saved,v.game.cells,sizeof saved);
            memset(v.game.cells,0,sizeof saved);
            CHECK(!draw() && !memcmp(pixels,hidden,bytes));
            memcpy(v.game.cells,saved,sizeof saved);
            for (int i = 0; i < 100; i++) {
                Tile tile = board_tile(&v,i);
                CHECK(!tile.name && !tile.text && !tile.number && !tile.focused && !tile.hint);
            }
            for (int i = 0; i < 12; i++) { press(9); CHECK(v.focus != GRID); }
            button(38,126);
            CHECK(b->paused);
            window.event(&window,&(im_event){.kind=IM_WINDOW_ACTIVE_CHANGED,.active=true});
            window.event(&window,&(im_event){.kind=IM_KEY_DOWN,.key='P',.key_repeat=true});
            key('P',false);
            window.event(&window,&(im_event){.kind=IM_KEY_DOWN,.key='P',.mods=IM_MOD_CTRL});
            key('P',false);
        }
        milliseconds += 600000;
        CHECK(b->paused && board_elapsed(b,milliseconds) == elapsed);
        if (!route) press('P');
        else if (route == 1) {
            CHECK(!cancel_button(RESUME));
            Element *e = control(RESUME);
            im_event again = {.kind=IM_POINTER_DOWN,.is_double_click=true,
                .x=(e->x+PX(18))/IM_ONE,.y=(e->y+e->height/2)/IM_ONE-32};
            activate(RESUME);
            CHECK(!window.event(&window,&again) && !v.held);
            again.kind = IM_POINTER_UP;
            CHECK(!window.event(&window,&again));
        }
        else if (route == 2) activate(PAUSE);
        else press(route == 3 ? 32 : 13);
        CHECK(!b->paused && v.focus == GRID && v.tile_focus == 12 && !control(RESUME));
        CHECK(v.game.revision == revision && board_elapsed(b,milliseconds) == elapsed);
        milliseconds += 100;
        elapsed += 100;
        CHECK(board_elapsed(b,milliseconds) == elapsed && !draw());
    }
    key(32,true);
    press('P');
    key(32,false);
    CHECK(b->paused && v.game.revision == revision);
    im_canvas small = {.full_redraw=true,.pixels=pixels,.width=360,.height=182,.scale=1};
    CHECK(view_draw(&v,&small,true,false,32));
    Element *resume = control(RESUME);
    CHECK(resume && resume->y+resume->height+PX(4) <= PX(214));
    activate(RESUME);
    CHECK(!b->paused);
    press('P');
    press(113);
    CHECK(!b->paused && !control(RESUME) && b->state == READY && v.focus == GRID);
    v.clock_ns = im_clock_monotonic_ns;
    v.now = (uint64_t)v.clock_ns()/1000000;
    return 0;
}

static int results(void) {
    Shape shape = v.game.board.shape;
    for (int test = 0; test < 8; test++) {
        bool practice = test == 5 || test == 7;
        bool loss = test >= 6;
        CHECK(game_ready(&v.game,board_level(EASY),test == 4 ? CUSTOM : EASY,shape,practice));
        view_measure(&v);
        int height = v.height;
        unsigned best[] = {0,50,42,38,0,0,0,0};
        Score *score = &v.game.scores[shape][EASY];
        score->best = best[test];
        v.game.scores[shape][ALL_LEVELS].best = 10;
        uint32_t wins = score->wins;
        uint8_t packed[100] = {1};
        for (int i = 1; i < 100; i++) packed[i] = i >= 87 ? 1 : i == 2 ? 0 : 2;
        Board *b = &v.game.board;
        CHECK(board_restore(b,shape,v.game.cells,board_level(EASY),PLAYING,41000,packed,100));
        v.game.needs_layout = 0;
        CHECK(board_pause(b,0,v.now) && !draw());
        im_rect prior = tile_box(&v,2,v.scale,32);
        click(loss ? 0 : 2,0,10);
        CHECK(b->state == (loss ? LOST : CLEARED) && v.focus == AGAIN && !draw());
        uint64_t end_time = b->elapsed;
        press('P');
        CHECK(!b->paused && b->elapsed == end_time && v.focus == AGAIN);
        CHECK(v.height == height+v.message && tile_box(&v,2,v.scale,32).top == prior.top);
        CHECK(im_equal(v.headline,loss ? "That was a mine." : "Cleared in 00:42."));
        const char *details[] = {"That is your best Easy time.","That is your best Easy time.",
            "Your best Easy time is 00:42.","Your best Easy time is 00:38.","","Practice games are not counted.",
            "Every board can be solved by reasoning. Practice mode shows you how.","Undo takes the move back."};
        CHECK(im_equal(v.detail,details[test]) && !!control(REVERSE) == practice);
        if (practice) CHECK(control(HINT) && control(HINT)->state == IM_DISABLED);
        CHECK(score->wins == wins+(test < 4));
        CHECK(control(AGAIN) && control(AGAIN)->y > PX(BOARD_TOP)+v.board_height);
        if (test == 6) CHECK(!result_pixels());
        if (test == 5) CHECK(!snapshot("practice-win-square.png","practice-win-hex.png"));
        if (test == 7) CHECK(!snapshot("practice-loss-square.png","practice-loss-hex.png"));
        /* The minimum client leaves only part of the board above the card.
           Retain only visible rows, including a partially visible first row. */
        im_canvas small = {.full_redraw=true,.pixels=pixels,.scale=1,.width=v.width,.height=182};
        CHECK(view_draw(&v,&small,true,false,32));
        CHECK(v.tile_draws < 30 && v.tile_draws > 0);
        CHECK(view_draw(&v,&small,true,false,32) && !v.tile_draws);
        CHECK(control(AGAIN)->y+PX(32) <= PX(182+32+v.scroll));
        small.height = height-32;
        CHECK(view_draw(&v,&small,true,false,32) && v.scroll == v.message);
        Element *next = control(AGAIN);
        CHECK(next->y+next->height <= PX(height+v.scroll));
        if (practice) {
            CHECK(window.event(&window,&(im_event){.kind=IM_KEY_DOWN,.key=9}));
            CHECK(v.focus == REVERSE && !draw() && v.focus == REVERSE);
            press(13);
            CHECK(b->state == PLAYING && b->safe == 1 && !v.game.entries);
        } else {
            if (test == 1 || test == 6) button((next->x+PX(10))/IM_ONE,next->y/IM_ONE-32-v.scroll+15);
            else press(test == 2 ? 113 : 13);
            CHECK(b->state == READY);
        }
        CHECK(!v.message && !v.scroll && v.height == height && v.focus == GRID && !control(AGAIN));
        CHECK(score->wins == wins+(test < 4));
    }
    return 0;
}

static int history(void) {
    Shape shape = v.game.board.shape;
    CHECK(game_ready(&v.game,board_level(EASY),EASY,shape,true));
    view_measure(&v);
    view_layout(&v);
    click(2,1,500);
    click(0,0,10);
    CHECK(v.game.entries == 2 && v.game.cells[2].mark == FLAG);
    CHECK(game_undo(&v.game,v.now) && v.game.needs_layout == 1);
    press(32);
    CHECK(v.game.cells[0].open && v.game.entries == 2);
    press(113);
    CHECK(!v.game.entries && v.game.practice && v.game.board.shape == shape);
    for (int i = 0; i < HISTORY_LIMIT; i++) CHECK(game_move(&v.game,1,MARK,v.now));
    CHECK(game_full(&v.game));
    click(0,0,10);
    CHECK(v.game.board.state == READY && v.game.entries == HISTORY_LIMIT);
    press(113);
    click(0,0,10);
    CHECK(v.game.cells[0].open && v.game.entries == 1);
    return 0;
}

/* Exercise actual SDK delivery. The Windows observer sends the button
   messages. Each deal has one unmarked mine and one last safe neighbour. */
static int wins, previews, restarts, normal_height;
static bool bad_input;

static bool mouse_deal(void) {
    uint8_t packed[100] = {1};
    for (int i = 1; i < 100; i++) packed[i] = i >= 87 ? 1 : i == 2 ? 0 : 2;
    v.game.needs_layout = 0;
    return board_restore(&v.game.board,SQUARE,v.game.cells,board_level(EASY),PLAYING,0,packed,100) &&
           board_pause(&v.game.board,0,v.now);
}

static bool mouse_event(im_window *host, const im_event *e) {
    Board *b = &v.game.board;

    State before = b->state;
    bool result = view_event(host,e);
    if (e->kind == IM_POINTER_DOWN && board_tile(&v,2).pressed) previews++;
    if (e->kind == IM_POINTER_UP && before == PLAYING && b->state == CLEARED) {
        wins++;
        if (v.focus != AGAIN || host->height != normal_height+v.message) { im_print("growth failed\n"); bad_input = true; }
    }
    if (e->kind == IM_KEY_UP && before == CLEARED && b->state == READY) {
        restarts++;
        if (host->height != normal_height || v.message || !mouse_deal()) { im_print("restart failed\n"); bad_input = true; }
    }
    return result;
}

static int live_mouse(void) {
    CHECK(view_init(&v,&window,EASY,SQUARE,false));
    CHECK(mouse_deal());
    normal_height = window.height;
    window.event = mouse_event;
    CHECK(im_window_run(&window,false));
    CHECK(!bad_input); CHECK(!v.held); CHECK(wins == 6); CHECK(restarts == wins);
    CHECK(previews == wins && v.game.scores[SQUARE][EASY].wins == 6);
    square_release(&v);
    return 0;
}

int im_main(void) {
    if (im_has_argument(L"mouse")) return live_mouse();
    for (int shape = 0; shape < 2; shape++) {
        CHECK(view_init(&v,&window,EASY,shape,false));
        style_update(&v.style,&(im_appearance){0},shape ? FORCE_LIGHT : FORCE_DARK);
        for (int d = 0; d < 5; d++) CHECK(!finish(d));
        CHECK(!controls());
        CHECK(!focus_repeat());
        CHECK(!transitions());
        CHECK(!cancellation());
        CHECK(!holds());
        CHECK(!mark_cycles());
        CHECK(!outside_release());
        CHECK(!right_click());
        for (int route = 0; route < 7; route++) {
            CHECK(!chords(route,0));
            CHECK(!chords(route,1));
            CHECK(!last_chord(route));
        }
        CHECK(!sounded());
        CHECK(!paused_game());
        CHECK(!results());
        CHECK(!history());
        CHECK(!draw() && !snapshot("open-square.png","open-hex.png"));
        square_release(&v);
    }
    return 0;
}
