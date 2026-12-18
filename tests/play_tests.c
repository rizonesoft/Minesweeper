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
    }
    CHECK(v.game.board.state == CLEARED && !v.game.board.left);
    return 0;
}

static uint32_t pixels[450*550];

static int draw(void) {
    im_canvas c = {.pixels=pixels,.scale=1,.width=v.width,.height=v.height-32};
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

static int cancellation(void) {
    press(113);
    for (int d = 0; d < 3; d++) {
        im_event down = point(0,d ? IM_TOUCH_DOWN : IM_POINTER_DOWN,d,100);
        im_event up = point(0,d ? IM_TOUCH_UP : IM_POINTER_UP,d,700);
        im_event move = point(1,d ? IM_TOUCH_MOVE : IM_POINTER_MOVE,d,105);
        uint64_t revision = v.game.revision;
        for (int n = 0; n < 5; n++) {
            CHECK(window.event(&window,&down));
            CHECK(!window.event(&window,&(im_event){.kind=IM_TOUCH_UP,.pointer_id=90}));
            if (n < 2) {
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
    return 0;
}

static int chords(int mouse, int wrong) {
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
    im_event down = point(1,IM_POINTER_DOWN,0,250);
    im_event up = point(1,IM_POINTER_UP,0,270);
    v.double_ms = 300;
    for (int marked = 0; marked <= 1; marked++) {
        if (marked) CHECK(game_move(&v.game,wrong ? 2 : 0,MARK,v.now));
        if (mouse) {
            click(1,0,10);
            CHECK(window.event(&window,&down));
        } else CHECK(key(13,true));
        int near[8], n = neighbours(b->shape,10,100,1,near);
        for (int j = 0; j < n; j++) {
            int i = near[j];
            CHECK(board_tile(&v,i).pressed == (v.game.cells[i].mark != FLAG));
        }
        CHECK(!draw());
        if (!mouse && !wrong && marked) CHECK(!snapshot("around-square.png","around-hex.png"));
        im_rect r = tile_box(&v,2,v.scale,32);
        int centre = (r.top+r.bottom)/(2*IM_ONE)*v.width+(r.left+r.right)/(2*IM_ONE);
        uint32_t pressed = pixels[centre];
        uint64_t revision = v.game.revision;
        if (mouse) CHECK(window.event(&window,&up));
        else CHECK(key(13,false));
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

static int last_chord(void) {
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
    key(13,true);
    key(13,true);
    CHECK(b->safe == 1 && board_tile(&v,2).pressed);
    key(13,false);
    key(13,false);
    CHECK(b->state == CLEARED && b->left == 0 && v.game.scores[b->shape][EASY].wins == wins+1);
    button(v.width/2,66);
    CHECK(b->state == READY && v.game.scores[b->shape][EASY].wins == wins+1);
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

int im_main(void) {
    for (int shape = 0; shape < 2; shape++) {
        CHECK(view_init(&v,&window,EASY,shape,false));
        style_update(&v.style,&(im_appearance){0},shape ? FORCE_LIGHT : FORCE_DARK);
        for (int d = 0; d < 5; d++) CHECK(!finish(d));
        CHECK(!controls());
        CHECK(!cancellation());
        CHECK(!holds());
        for (int i = 0; i < 4; i++) CHECK(!chords(i/2,i%2));
        CHECK(!last_chord());
        CHECK(!history());
        CHECK(!draw() && !snapshot("open-square.png","open-hex.png"));
        square_release(&v);
    }
    return 0;
}
