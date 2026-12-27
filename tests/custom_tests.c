#define test_invalidate harness_invalidate
#define file_save_recovering harness_file_save_recovering
#include "harness.h"
#undef test_invalidate
#undef file_save_recovering
#include "damage.h"
#include "motion.h"
#include <impossible/appearance.h>

static FileStatus next_write_status = FILE_SAVED;
static bool flip_write_after_one;
FileStatus file_save_recovering(const Game *game, uint64_t now, FileWork *work, bool *archived) {
    FileStatus st = harness_file_save_recovering(game,now,work,archived);
    if (flip_write_after_one) {
        flip_write_after_one = false;
        write_status = next_write_status;
    }
    return st;
}

enum { PAGE_UP = 33, PAGE_DOWN = 34, BACKSPACE = 8, INS = 45, DEL = 46 };

#undef im_alloc
IM_MEMORY void *im_alloc(size_t bytes);
static int allocations = -1, refused;
void *test_alloc(size_t bytes) {
    if (!allocations) {
        refused++;
        return NULL;
    }
    if (allocations > 0) allocations--;
    return im_alloc(bytes);
}

static im_appearance windows_look;
bool test_appearance(const im_window *w, im_appearance *out) {
    (void)w;
    *out = windows_look;
    return true;
}
static im_appearance look_of(int kind) {
    if (kind == 2) return contrast();
    im_appearance a;
    im_appearance_defaults(&a);
    a.palette.theme = kind ? IM_LIGHT : IM_DARK;
    return a;
}

static im_dirty_rect invalid[PARTS];
static int invalid_count;
bool test_invalidate(im_window *w, int left, int top, int right, int bottom) {
    if (invalid_count < PARTS) invalid[invalid_count++] = (im_dirty_rect){left,top,right,bottom};
    return w == &window && right > left && bottom > top;
}

static int heard_count;
static Sound heard_last;
static void hear(Sound s) {
    heard_count++;
    heard_last = s;
}

/* Mock clipboard, number format, and allocation fault injector attached to v->host. */
static void *(*orig_host_alloc)(void *ctx, size_t size);
static void *(*orig_host_realloc)(void *ctx, void *ptr, size_t old_size, size_t new_size);
static void *mock_host_alloc(void *ctx, size_t size) {
    if (!allocations) {
        refused++;
        return NULL;
    }
    if (allocations > 0) allocations--;
    return orig_host_alloc(ctx,size);
}
static void *mock_host_realloc(void *ctx, void *ptr, size_t old_size, size_t new_size) {
    if (new_size > 0 && !allocations) {
        refused++;
        return NULL;
    }
    if (new_size > 0 && allocations > 0) allocations--;
    return orig_host_realloc(ctx,ptr,old_size,new_size);
}
static char clip_buf[64];
static size_t clip_len;
static bool clip_fail;
static im_number_format mock_fmt;
static im_host_result mock_clip_get(void *ctx, char *buf, size_t cap, size_t *out_len) {
    (void)ctx;
    if (clip_fail) return IM_HOST_FAILED;
    if (out_len) *out_len = clip_len;
    if (buf && cap > 0 && clip_len > 0) {
        size_t n = clip_len < cap-1 ? clip_len : cap-1;
        memcpy(buf,clip_buf,n);
        buf[n] = 0;
        if (out_len) *out_len = n;
    }
    return IM_HOST_OK;
}
static im_host_result mock_clip_set(void *ctx, const char *utf8, size_t len) {
    (void)ctx;
    if (clip_fail) return IM_HOST_FAILED;
    if (len >= sizeof clip_buf) return IM_HOST_FAILED;
    if (len) memcpy(clip_buf,utf8,len);
    clip_buf[len] = 0;
    clip_len = len;
    return IM_HOST_OK;
}
static im_host_result mock_num_fmt(void *ctx, im_number_format *out) {
    (void)ctx;
    *out = mock_fmt;
    return IM_HOST_OK;
}
static void install_mock_host(void) {
    mock_fmt = (im_number_format){.decimal_sep=".",.grouping_sep=",",.negative_sign="-",.primary_group=3,.digit_sub=IM_DIGIT_SUB_NONE};
    for (int i = 0; i < 10; i++) {
        mock_fmt.digits[i][0] = (char)('0'+i);
        mock_fmt.digits[i][1] = 0;
    }
    clip_buf[0] = 0;
    clip_len = 0;
    clip_fail = false;
    v->host.clipboard_get_utf8 = mock_clip_get;
    v->host.clipboard_set_utf8 = mock_clip_set;
    v->host.number_format = mock_num_fmt;
    if (v->host.alloc != mock_host_alloc) orig_host_alloc = v->host.alloc;
    if (v->host.realloc != mock_host_realloc) orig_host_realloc = v->host.realloc;
    v->host.alloc = mock_host_alloc;
    v->host.realloc = mock_host_realloc;
}

static void type_text(const char *s) {
    for (const char *p = s; *p; p++) letter((unsigned char)*p);
}

static void chord(int k) {
    window.event(&window,&(im_event){.kind=IM_KEY_DOWN,.key=k,.mods=IM_MOD_CTRL});
    window.event(&window,&(im_event){.kind=IM_KEY_UP,.key=k,.mods=IM_MOD_CTRL});
}

static void shift_key(int k) {
    window.event(&window,&(im_event){.kind=IM_KEY_DOWN,.key=k,.mods=IM_MOD_SHIFT});
    window.event(&window,&(im_event){.kind=IM_KEY_UP,.key=k,.mods=IM_MOD_SHIFT});
}

static void wheel_at(im_fixed x, im_fixed y, int dy) {
    im_event e = contact(MOUSE,false,x,y);
    e.kind = IM_POINTER_WHEEL;
    e.mouse_button = 0;
    e.dy = dy;
    window.event(&window,&e);
}

static void box_center(Control id, im_fixed *x, im_fixed *y) {
    Element *e = control(id);
    *x = e->x+e->width/2;
    *y = e->y+e->height/2;
}

static void pointer_ev(int action, im_pointer_kind pk, uint32_t pid, im_fixed x, im_fixed y) {
    im_event_kind kind;
    if (pk == IM_POINTER_KIND_MOUSE) {
        kind = action == 0 ? IM_POINTER_DOWN : action == 1 ? IM_POINTER_MOVE : IM_POINTER_UP;
    } else {
        kind = action == 0 ? IM_TOUCH_DOWN : action == 1 ? IM_TOUCH_MOVE : IM_TOUCH_UP;
    }
    im_event e = {
        .kind=kind,
        .x=(int)((int64_t)x*v->scale/IM_ONE/IM_ONE),
        .y=(int)((int64_t)(y-PX(32))*v->scale/IM_ONE/IM_ONE),
        .pointer_kind=pk,
        .pointer_id=pid,
        .mouse_button=pk == IM_POINTER_KIND_MOUSE && action != 1 ? IM_MOUSE_BUTTON_PRIMARY : 0,
        .mouse_buttons=pk == IM_POINTER_KIND_MOUSE && action != 2 ? IM_MOUSE_BUTTON_MASK_PRIMARY : 0,
        .timestamp_ms=(uint32_t)ms
    };
    window.event(&window,&e);
}

static bool is_custom_open(void) {
    return v->dialog.owner && v->dialog_kind == CUSTOM_BOARD && v->custom_ready;
}

static int open_custom(int device) {
    CHECK(!pick(device,LEVEL,3) && is_custom_open());
    return 0;
}

static int reset_game(int level, Shape shape, bool practice) {
    allocations = -1;
    refused = 0;
    write_status = FILE_SAVED;
    write_unread = false;
    scale = 1;
    windows_look = look_of(0);
    CHECK(!deal(board_level((Difficulty)level),level,shape,practice,AT_READY));
    v->sound = hear;
    heard_count = 0;
    install_mock_host();
    return 0;
}

static int paint_full(uint32_t *out, int *out_w, int *out_h) {
    int w = (int)(v->width*scale), h = (int)((v->height-32)*scale);
    if (w > WIDE || h > TALL) return 1;
    im_canvas c = {.full_redraw=true,.pixels=out,.scale=scale,.width=w,.height=h};
    row_length = w;
    view_paint(&window,&c);
    if (out_w) *out_w = w;
    if (out_h) *out_h = h;
    return v->failed ? 1 : 0;
}

static int limits(void) {
    /* Valid bounds and one past each limit, plus empty, letters, decimal, negative. */
    struct { const char *w, *h, *m; int ew, eh, em; } cases[] = {
        {"8","8","5",8,8,5},
        {"40","24","211",40,24,211},
        {"7","8","5",8,8,5},
        {"41","24","211",40,24,211},
        {"8","7","5",8,8,5},
        {"40","25","211",40,24,211},
        {"8","8","4",8,8,5},
        {"8","8","15",8,8,14},
        {"40","24","212",40,24,211},
        {"","12","20",8,12,20},
        {"abc","12","20",18,12,20},
        {"12.5","10","10",13,10,10},
        {"-5","10","10",8,10,10},
    };
    for (int i = 0; i < (int)(sizeof cases/sizeof cases[0]); i++) {
        CHECK(!reset_game(EASY,SQUARE,false) && !open_custom(MOUSE));
        if (cases[i].w[0]) type_text(cases[i].w); else press(DEL);
        press(TAB);
        if (cases[i].h[0]) type_text(cases[i].h); else press(DEL);
        press(TAB);
        if (cases[i].m[0]) type_text(cases[i].m); else press(DEL);
        press(TAB);
        CHECK(v->dialog.focus == IM_DIALOG_PRIMARY);
        press(ENTER);
        CASE(!is_custom_open() && g->level == CUSTOM,i,g->level,0,0);
        CASE(g->board.width == cases[i].ew && g->board.count/g->board.width == cases[i].eh,
             i,g->board.width,g->board.count/g->board.width,0);
        CASE(g->board.count-g->board.safe == cases[i].em,i,g->board.count-g->board.safe,cases[i].em,0);
        CASE(g->custom.width == cases[i].ew && g->custom.height == cases[i].eh && g->custom.mines == cases[i].em,
             i,g->custom.width,g->custom.height,g->custom.mines);
    }
    return 0;
}

static int editing(void) {
    /* Ordinary entry selects Width: immediate replacement + Enter starts board directly. */
    CHECK(!reset_game(EASY,SQUARE,false) && !open_custom(MOUSE));
    CHECK(v->inside.focus == CUSTOM_WIDTH);
    CHECK(im_equal(custom_field_text(v,CUSTOM_WIDTH),"18"));
    CHECK(im_equal(custom_field_text(v,CUSTOM_HEIGHT),"12"));
    CHECK(im_equal(custom_field_text(v,CUSTOM_MINES),"38"));
    type_text("25");
    press(ENTER);
    CHECK(!is_custom_open() && g->level == CUSTOM);
    CHECK(g->board.width == 25 && g->board.count/g->board.width == 12 && g->board.count-g->board.safe == 38);

    /* Space in a number box must not arm or activate Start/Cancel (Finding 3). */
    CHECK(!reset_game(EASY,SQUARE,false) && !open_custom(MOUSE));
    press(SPACE);
    CHECK(is_custom_open() && g->level == EASY && !v->dialog.space_pressed);

    /* Explicit entry of current clamped mine count persists when restoring Width (Finding 5). */
    type_text("8");
    press(TAB); /* commits Width=8, Height=12 -> max mines = 21 */
    press(TAB); /* focus Mines (clamped to 21) */
    CHECK(im_equal(custom_field_text(v,CUSTOM_MINES),"21"));
    type_text("21");
    shift_key(TAB);
    shift_key(TAB); /* focus Width */
    type_text("18");
    press(TAB); /* commits Width=18 -> max mines = 47; explicit 21 must stick! */
    CHECK(im_equal(custom_field_text(v,CUSTOM_MINES),"21"));
    press(ESCAPE);
    /* Without editing Mines, shrinking 18->8 and restoring 8->18 restores 38. */
    CHECK(!open_custom(MOUSE));
    type_text("8");
    press(TAB);
    CHECK(im_equal(custom_field_text(v,CUSTOM_MINES),"21"));
    shift_key(TAB);
    type_text("18");
    press(TAB);
    CHECK(im_equal(custom_field_text(v,CUSTOM_MINES),"38"));
    press(ESCAPE);

    /* Typing '4' then '0' replaces selection and leaves Mines untouched at 38. */
    CHECK(!reset_game(EASY,SQUARE,false) && !open_custom(MOUSE));
    type_text("4");
    CHECK(im_equal(custom_field_text(v,CUSTOM_WIDTH),"4"));
    CHECK(im_equal(custom_field_text(v,CUSTOM_MINES),"38"));
    type_text("0");
    CHECK(im_equal(custom_field_text(v,CUSTOM_WIDTH),"40"));
    CHECK(im_equal(custom_field_text(v,CUSTOM_MINES),"38"));

    /* Enter on out-of-range text clamps and stays open. */
    custom_focus_field(v,0);
    type_text("99");
    press(ENTER);
    CHECK(v->dialog.owner && v->dialog_kind == CUSTOM_BOARD);
    CHECK(im_equal(custom_field_text(v,CUSTOM_WIDTH),"40"));

    /* Reset Width to 18 without Enter before testing stepping and wheel. */
    custom_focus_field(v,0);
    type_text("18");
    press(TAB);
    shift_key(TAB);
    CHECK(v->dialog.owner && v->dialog_kind == CUSTOM_BOARD);
    press(UP);
    CHECK(im_equal(custom_field_text(v,CUSTOM_WIDTH),"19"));
    press(DOWN);
    CHECK(im_equal(custom_field_text(v,CUSTOM_WIDTH),"18"));
    press(PAGE_UP);
    CHECK(im_equal(custom_field_text(v,CUSTOM_WIDTH),"28"));
    press(PAGE_DOWN);
    CHECK(im_equal(custom_field_text(v,CUSTOM_WIDTH),"18"));

    /* Editing keys: End, Back, Home, Del, Ins, Left, Right. */
    press(END);
    press(BACKSPACE);
    CHECK(im_equal(custom_field_text(v,CUSTOM_WIDTH),"1"));
    type_text("6");
    CHECK(im_equal(custom_field_text(v,CUSTOM_WIDTH),"16"));
    press(HOME);
    press(DEL);
    CHECK(im_equal(custom_field_text(v,CUSTOM_WIDTH),"6"));
    press(INS);
    type_text("2");
    CHECK(im_equal(custom_field_text(v,CUSTOM_WIDTH),"2"));
    press(INS);
    type_text("6");
    CHECK(im_equal(custom_field_text(v,CUSTOM_WIDTH),"26"));
    press(LEFT);
    press(RIGHT);

    /* Wheel over focused Width box steps value. */
    im_fixed wx, wy;
    box_center(CUSTOM_WIDTH,&wx,&wy);
    wheel_at(wx,wy,120);
    CHECK(im_equal(custom_field_text(v,CUSTOM_WIDTH),"27"));
    wheel_at(wx,wy,-120);
    CHECK(im_equal(custom_field_text(v,CUSTOM_WIDTH),"26"));

    /* Shrinking to 8x8 clamps Mines from 38 down to 14 on Start. */
    custom_focus_field(v,0);
    type_text("8");
    press(TAB);
    type_text("8");
    press(TAB);
    CHECK(im_equal(custom_field_text(v,CUSTOM_MINES),"14"));
    press(TAB);
    CHECK(v->dialog.focus == IM_DIALOG_PRIMARY);
    press(ENTER);
    CHECK(!is_custom_open() && g->level == CUSTOM);
    CHECK(g->board.width == 8 && g->board.count == 64 && g->board.count-g->board.safe == 14);

    /* Shift+Tab cycles backward across the 5-control ring. */
    CHECK(!open_custom(KEYS));
    shift_key(TAB);
    CHECK(!v->inside.focus && v->dialog.focus == IM_DIALOG_CLOSE);
    shift_key(TAB);
    CHECK(v->dialog.focus == IM_DIALOG_PRIMARY);
    shift_key(TAB);
    CHECK(v->inside.focus == CUSTOM_MINES);
    press(ESCAPE);
    CHECK(!is_custom_open());
    return 0;
}

static int clipboard(void) {
    /* Practice game with one move: Ctrl+Z in dialog must undo text, never the move. */
    CHECK(!reset_game(EASY,SQUARE,true));
    v->focus = GRID;
    v->tile_focus = 0;
    press(SPACE);
    int rev = (int)g->revision;
    CHECK(g->board.state == PLAYING && rev > 0);
    CHECK(!open_custom(MOUSE));
    CHECK(is_custom_open());
    chord('A');
    chord('C');
    CHECK(im_equal(clip_buf,"18"));
    type_text("25");
    CHECK(im_equal(custom_field_text(v,CUSTOM_WIDTH),"25"));
    chord('Z');
    CHECK(g->revision == (uint64_t)rev);
    CHECK(!im_equal(custom_field_text(v,CUSTOM_WIDTH),"25"));
    chord('Y');
    CHECK(im_equal(custom_field_text(v,CUSTOM_WIDTH),"25"));
    chord('A');
    chord('X');
    CHECK(im_equal(clip_buf,"25"));
    CHECK(im_equal(custom_field_text(v,CUSTOM_WIDTH),""));
    chord('V');
    CHECK(im_equal(custom_field_text(v,CUSTOM_WIDTH),"25"));

    /* Refused clipboard leaves text and selection unchanged. */
    clip_fail = true;
    chord('A');
    chord('V');
    CHECK(im_equal(custom_field_text(v,CUSTOM_WIDTH),"25"));
    chord('X');
    CHECK(im_equal(custom_field_text(v,CUSTOM_WIDTH),"25"));
    clip_fail = false;

    /* Localized comma decimal format + live IM_NUMBER_FORMAT_CHANGED. */
    memcpy(mock_fmt.decimal_sep,",",2);
    memcpy(mock_fmt.grouping_sep,".",2);
    im_event fmt_ev = {.kind=IM_NUMBER_FORMAT_CHANGED};
    window.event(&window,&fmt_ev);
    chord('A');
    type_text("12,5");
    press(TAB);
    CHECK(im_equal(custom_field_text(v,CUSTOM_WIDTH),"13"));
    press(ESCAPE);
    CHECK(!is_custom_open() && g->revision == (uint64_t)rev);
    return 0;
}

static int appearance(void) {
    CHECK(!reset_game(EASY,SQUARE,false) && !open_custom(MOUSE));
    type_text("23");
    CHECK(im_equal(custom_field_text(v,CUSTOM_WIDTH),"23"));
    CHECK(v->inside.focus == CUSTOM_WIDTH);
    int scales[] = {100,125,150,175,200,250,300};
    for (int i = 0; i < (int)(sizeof scales/sizeof scales[0]); i++) {
        scale = (float)scales[i]/100.0f;
        windows_look = look_of(i%3);
        windows_look.text_scale_percent = (unsigned)(100+(i%3)*25);
        im_event dpi = {.kind=IM_DPI_CHANGED,.scale=scale};
        window.event(&window,&dpi);
        CHECK(!paint_full(pixels,NULL,NULL));
        CASE(is_custom_open() && v->inside.focus == CUSTOM_WIDTH,scales[i],i,v->inside.focus,0);
        CASE(im_equal(custom_field_text(v,CUSTOM_WIDTH),"23"),scales[i],i,0,0);
        Element *e = control(CUSTOM_WIDTH);
        CHECK(e && e->width == PX(84) && e->height == PX(32));
        im_rect b = v->custom_boxes[0].text.bounds;
        im_fixed dx = b.left - e->x;
        im_fixed dy = b.top - (e->y-PX(32));
        CASE(dx >= -IM_ONE && dx <= IM_ONE && dy >= -IM_ONE && dy <= IM_ONE,scales[i],dx,dy,0);
        /* Verify rendered non-uniform ink pixels inside scaled CUSTOM_WIDTH rect (Finding 7). */
        int pw = (int)(v->width*scale);
        int x0 = (int)((int64_t)e->x*v->scale/IM_ONE/IM_ONE)+2;
        int x1 = (int)((int64_t)(e->x+e->width)*v->scale/IM_ONE/IM_ONE)-2;
        int y0 = (int)((int64_t)(e->y-PX(32))*v->scale/IM_ONE/IM_ONE)+2;
        int y1 = (int)((int64_t)(e->y+e->height-PX(32))*v->scale/IM_ONE/IM_ONE)-2;
        uint32_t first_px = pixels[y0*pw+x0];
        bool diff = false;
        for (int py = y0; py < y1 && !diff; py++)
            for (int px = x0; px < x1; px++)
                if (pixels[py*pw+px] != first_px) { diff = true; break; }
        CASE(diff,scales[i],x0,y0,pw);
        /* Verify real pointer hit targets at scaled center of Height and back to Width (Finding 7). */
        im_fixed hx, hy, wx, wy;
        box_center(CUSTOM_HEIGHT,&hx,&hy);
        box_center(CUSTOM_WIDTH,&wx,&wy);
        pointer_ev(0,IM_POINTER_KIND_MOUSE,1,hx,hy);
        pointer_ev(2,IM_POINTER_KIND_MOUSE,1,hx,hy);
        CASE(v->inside.focus == CUSTOM_HEIGHT,scales[i],1,v->inside.focus,0);
        pointer_ev(0,IM_POINTER_KIND_MOUSE,1,wx,wy);
        pointer_ev(2,IM_POINTER_KIND_MOUSE,1,wx,wy);
        CASE(v->inside.focus == CUSTOM_WIDTH,scales[i],2,v->inside.focus,0);
        CASE(im_equal(custom_field_text(v,CUSTOM_WIDTH),"23"),scales[i],3,0,0);
    }
    scale = 1;
    press(ESCAPE);
    return 0;
}

static uint32_t twin_pixels[WIDE*TALL];
static int partial_draw(void) {
    CHECK(!reset_game(EASY,SQUARE,false) && !open_custom(MOUSE));
    int w = 0, h = 0;
    CHECK(!paint_full(pixels,&w,&h));
    /* Type a digit and paint incrementally. */
    invalid_count = 0;
    type_text("3");
    im_canvas inc = {.full_redraw=false,.pixels=pixels,.scale=scale,.width=w,.height=h};
    row_length = w;
    view_paint(&window,&inc);
    CHECK(!v->failed && v->partial);
    int64_t area = 0;
    for (int i = 0; i < v->part_count; i++)
        area += (int64_t)(v->parts[i].right-v->parts[i].left)*(v->parts[i].bottom-v->parts[i].top);
    int64_t total = (int64_t)w*h;
    CASE(area > 0 && area*100 < total*15,(int)area,(int)total,v->part_count,0);
    CHECK(!paint_full(twin_pixels,NULL,NULL));
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            CASE(pixels[y*w+x] == twin_pixels[y*w+x],x,y,0,0);

    /* Caret blink partial redraw also matches and stays small (Finding 9). */
    CHECK(!paint_full(pixels,NULL,NULL));
    bool was_visible = v->custom_boxes[0].text.blink.visible;
    for (int t = 0; t < 200 && v->custom_boxes[0].text.blink.visible == was_visible; t++) {
        uint32_t blink_ms = custom_next_delay(v);
        ms += blink_ms ? (int64_t)blink_ms : 50;
        window.tick(&window);
    }
    CHECK(v->custom_boxes[0].text.blink.visible != was_visible);
    im_canvas blink = {.full_redraw=false,.pixels=pixels,.scale=scale,.width=w,.height=h};
    view_paint(&window,&blink);
    CHECK(v->custom_boxes[0].text.blink.visible != was_visible);
    CHECK(!v->failed && v->partial);
    int64_t blink_area = 0;
    for (int i = 0; i < v->part_count; i++)
        blink_area += (int64_t)(v->parts[i].right-v->parts[i].left)*(v->parts[i].bottom-v->parts[i].top);
    CASE(blink_area > 0 && blink_area*100 < total*15,(int)blink_area,(int)total,v->part_count,1);
    CHECK(!paint_full(twin_pixels,NULL,NULL));
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            CASE(pixels[y*w+x] == twin_pixels[y*w+x],x,y,1,0);

    /* Non-zero (left, top) partial redraw matches full view_draw. */
    CHECK(!paint_full(pixels,NULL,NULL));
    type_text("2");
    im_canvas shifted = {.full_redraw=false,.pixels=pixels,.scale=scale,.width=w,.height=h};
    v->left = 10;
    v->top = 12;
    view_paint(&window,&shifted);
    v->left = 0;
    v->top = 0;
    CHECK(!v->failed);
    CHECK(!paint_full(twin_pixels,NULL,NULL));
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            CASE(pixels[y*w+x] == twin_pixels[y*w+x],x,y,2,0);
    press(ESCAPE);
    return 0;
}

static int pointers(void) {
    CHECK(!reset_game(EASY,SQUARE,false) && !open_custom(MOUSE));
    im_fixed wx, wy, sx, sy, cx, cy;
    box_center(CUSTOM_WIDTH,&wx,&wy);
    box_center(ACCEPT,&sx,&sy);
    box_center(ALTERNATE,&cx,&cy);

    /* Drag out of Width onto Start and release: Start must NOT fire. */
    pointer_ev(0,IM_POINTER_KIND_MOUSE,1,wx,wy);
    CHECK(v->custom_captured == 0);
    pointer_ev(1,IM_POINTER_KIND_MOUSE,1,wx-PX(12),wy);
    pointer_ev(2,IM_POINTER_KIND_MOUSE,1,sx,sy);
    CHECK(is_custom_open() && v->custom_captured == -1 && g->level == EASY);

    /* Drag out onto Cancel and release: Cancel must NOT fire. */
    pointer_ev(0,IM_POINTER_KIND_MOUSE,1,wx,wy);
    pointer_ev(2,IM_POINTER_KIND_MOUSE,1,cx,cy);
    CHECK(is_custom_open() && v->custom_captured == -1);

    /* Simultaneous touch contacts: unrelated contact is ignored. */
    pointer_ev(0,IM_POINTER_KIND_TOUCH,10,wx,wy);
    CHECK(v->custom_captured == 0);
    pointer_ev(0,IM_POINTER_KIND_TOUCH,11,cx,cy);
    pointer_ev(2,IM_POINTER_KIND_TOUCH,11,cx,cy);
    CHECK(is_custom_open() && v->custom_captured == 0);
    pointer_ev(2,IM_POINTER_KIND_TOUCH,10,wx,wy);
    CHECK(v->custom_captured == -1);

    /* Pen + mouse: unrelated mouse release does not drop pen capture. */
    pointer_ev(0,IM_POINTER_KIND_PEN,20,wx,wy);
    CHECK(v->custom_captured == 0);
    pointer_ev(2,IM_POINTER_KIND_MOUSE,1,cx,cy);
    CHECK(is_custom_open() && v->custom_captured == 0);
    pointer_ev(2,IM_POINTER_KIND_PEN,20,wx,wy);
    CHECK(v->custom_captured == -1);

    /* Mid-drag focus loss cancels capture without blurring or validating text. */
    type_text("99");
    CHECK(im_equal(custom_field_text(v,CUSTOM_WIDTH),"99"));
    pointer_ev(0,IM_POINTER_KIND_MOUSE,1,wx,wy);
    CHECK(v->custom_captured == 0);
    window.event(&window,&(im_event){.kind=IM_WINDOW_FOCUS_LOST});
    CHECK(is_custom_open() && v->custom_captured == -1);
    CHECK(v->inside.focus == CUSTOM_WIDTH);
    CHECK(im_equal(custom_field_text(v,CUSTOM_WIDTH),"99"));

    /* Finding 1: focus loss while holding Start clears dialog button capture. */
    pointer_ev(0,IM_POINTER_KIND_MOUSE,1,sx,sy);
    CHECK(v->dialog.captured);
    window.event(&window,&(im_event){.kind=IM_WINDOW_FOCUS_LOST});
    CHECK(!v->dialog.captured && is_custom_open());
    pointer_ev(2,IM_POINTER_KIND_MOUSE,1,sx,sy);
    CHECK(is_custom_open() && g->level == EASY);

    /* Finding 2: second touch on Width while holding Start cannot steal button release. */
    pointer_ev(0,IM_POINTER_KIND_TOUCH,30,sx,sy);
    CHECK(v->dialog.captured && v->custom_captured == -1);
    pointer_ev(0,IM_POINTER_KIND_TOUCH,31,wx,wy);
    CHECK(v->custom_captured == -1 && v->dialog.captured);
    pointer_ev(2,IM_POINTER_KIND_TOUCH,30,sx+PX(60),sy+PX(60));
    CHECK(!v->dialog.captured && is_custom_open());
    press(ESCAPE);

    /* Findings 10 & 11: at minimum height (360x182), Change reveals Mines and scrolled-out Width ignores wheel. */
    CHECK(!reset_game(EASY,SQUARE,false));
    v->client_height = 182;
    Level small = {8,8,14};
    CHECK(game_ready(g,small,CUSTOM,SQUARE,false));
    view_measure(v);
    v->offer.owner = g;
    v->offer.layout.size = (Level){8,8,13};
    offer_show(v,14,true);
    v->focus = OFFER_CHANGE;
    press(ENTER);
    CHECK(is_custom_open() && v->inside.focus == CUSTOM_MINES);
    Element *me = control(CUSTOM_MINES);
    const im_rect *part = &v->dialog.layout.content;
    CHECK(me && me->y-PX(32) >= part->top && me->y-PX(32)+me->height <= part->bottom);
    /* Focus Width, scroll to bottom so Width is clipped out, wheel over its raw bounds must not change text. */
    custom_focus_field(v,0);
    im_rect raw = v->custom_boxes[0].text.bounds;
    v->dialog.offset = v->dialog.layout.limit;
    view_layout(v);
    const char *before_wheel = custom_field_text(v,CUSTOM_WIDTH);
    char saved_before[24];
    size_t blen = 0;
    while (before_wheel[blen] && blen+1 < sizeof saved_before) { saved_before[blen] = before_wheel[blen]; blen++; }
    saved_before[blen] = 0;
    wheel_at((raw.left+raw.right)/2,(raw.top+raw.bottom)/2+PX(32),120);
    CHECK(im_equal(custom_field_text(v,CUSTOM_WIDTH),saved_before));
    press(ESCAPE);
    return 0;
}

static int alloc_faults(void) {
    bool saw_fail = false;
    for (int step = 0; step < 12; step++) {
        CHECK(!reset_game(EASY,SQUARE,false));
        allocations = step;
        refused = 0;
        bool opened = dialog_open(v,CUSTOM_BOARD);
        allocations = -1;
        if (opened) {
            CHECK(is_custom_open());
            press(ESCAPE);
            CHECK(!is_custom_open());
            break;
        }
        saw_fail = true;
        CHECK(refused > 0 && !v->dialog.owner && !v->custom_ready);
        CHECK(v->offer_open && v->custom_error && v->focus == CUSTOM_RETRY);
        CHECK(im_equal(v->offer_text,"Could not open Custom board. Free some memory and try again."));
        press(ENTER);
        CHECK(is_custom_open() && !v->offer_open && !v->custom_error);
        press(ESCAPE);
    }
    CHECK(saw_fail);
    /* Finding 6: memory-failure recovery controls remain usable when paused and completed. */
    int states[2] = {AT_PAUSED,AT_CLEARED};
    for (int i = 0; i < 2; i++) {
        CHECK(!deal(board_level(EASY),EASY,SQUARE,false,states[i]));
        install_mock_host();
        allocations = 0;
        refused = 0;
        CHECK(!dialog_open(v,CUSTOM_BOARD));
        allocations = -1;
        CHECK(v->offer_open && v->custom_error && control(CUSTOM_RETRY) && control(CLOSE_HINT));
        /* Close/Escape dismisses error and restores result card on AT_CLEARED. */
        press(ESCAPE);
        CHECK(!v->offer_open && !v->custom_error);
        if (states[i] == AT_CLEARED) CHECK(control(AGAIN) != NULL);
        /* Re-fail and verify Retry opens Custom board even while paused or cleared. */
        allocations = 0;
        CHECK(!dialog_open(v,CUSTOM_BOARD));
        allocations = -1;
        CHECK(v->offer_open && v->custom_error);
        press(ENTER);
        CHECK(is_custom_open() && !v->offer_open && !v->custom_error);
        press(ESCAPE);
    }
    return 0;
}

static int replacing(void) {
    CHECK(!reset_game(EASY,SQUARE,false));
    v->focus = GRID;
    v->tile_focus = 0;
    press(SPACE);
    CHECK(g->board.state == PLAYING);
    uint64_t rev = g->revision;
    Level saved_custom = g->custom;

    /* Cancel of Custom dialog keeps game and g->custom untouched. */
    CHECK(!open_custom(MOUSE));
    type_text("20");
    press(ESCAPE);
    CHECK(!is_custom_open() && g->revision == rev && g->level == EASY && g->custom.width == saved_custom.width);

    /* Cancel of confirmation question keeps game and g->custom untouched. */
    CHECK(!open_custom(MOUSE));
    type_text("20");
    press(TAB); press(TAB); press(TAB);
    press(ENTER);
    CHECK(v->dialog.owner && v->dialog_kind == ASKING);
    press(ESCAPE);
    CHECK(!v->dialog.owner && g->revision == rev && g->level == EASY && g->custom.width == saved_custom.width);

    /* Confirming Start updates g->custom and begins new game. */
    CHECK(!open_custom(MOUSE));
    type_text("20");
    press(TAB); press(TAB); press(TAB);
    press(ENTER);
    CHECK(v->dialog.owner && v->dialog_kind == ASKING);
    press(ENTER);
    CHECK(!v->dialog.owner && g->level == CUSTOM && g->board.width == 20 && g->custom.width == 20);

    /* Unsaved Ready board: Retry saves old game, resumes game_replace, and saves new board. */
    CHECK(!reset_game(EASY,SQUARE,false));
    v->unsaved = true;
    session.status = FILE_WRITE_ERROR;
    v->notice = "Game not saved";
    v->allow_play = true;
    game_replace(v,(Setup){.size=board_custom(16,12,24),.level=CUSTOM,.shape=SQUARE,.practice=0},"Start a Custom game?");
    CHECK(v->pending_replace && v->choice == NEW_GAME);
    window.event(&window,&(im_event){.kind=IM_KEY_UP,.key=0});
    CHECK(v->pending_replace && v->notice);

    /* Retry fails: pending_replace stays set. */
    write_status = FILE_WRITE_ERROR;
    int before_w = writes;
    press(ENTER);
    CHECK(writes > before_w && v->pending_replace && v->unsaved);

    /* Disk recovers: Retry saves old game, installs new Custom board, and saves it (2 writes). */
    write_status = FILE_SAVED;
    before_w = writes;
    press(ENTER);
    CHECK(writes >= before_w+2 && !v->pending_replace && !v->unsaved && g->level == CUSTOM && g->board.width == 16);

    /* Second-save failure during Retry: old game saves, new board installs, notice stays for new board. */
    CHECK(!reset_game(EASY,SQUARE,false));
    v->unsaved = true;
    session.status = FILE_WRITE_ERROR;
    v->notice = "Game not saved";
    v->allow_play = true;
    game_replace(v,(Setup){.size=board_custom(14,10,20),.level=CUSTOM,.shape=SQUARE,.practice=0},"Start a Custom game?");
    window.event(&window,&(im_event){.kind=IM_KEY_UP,.key=0});
    write_status = FILE_SAVED;
    next_write_status = FILE_WRITE_ERROR;
    flip_write_after_one = true;
    press(ENTER);
    CHECK(!v->pending_replace && g->level == CUSTOM && g->board.width == 14);
    CHECK(v->unsaved && v->notice);
    /* Subsequent Retry writes the new board cleanly. */
    write_status = FILE_SAVED;
    press(ENTER);
    CHECK(!v->unsaved && !v->notice && g->level == CUSTOM && g->board.width == 14);

    /* Play on clears pending_replace. */
    v->unsaved = true;
    session.status = FILE_WRITE_ERROR;
    v->notice = "Game not saved";
    v->allow_play = true;
    v->pending_replace = true;
    v->choice = CONTINUE_GAME;
    window.event(&window,&(im_event){.kind=IM_KEY_UP,.key=0});
    CHECK(!v->pending_replace && !v->notice);

    /* Escape clears pending_replace when Play on is allowed. */
    v->unsaved = true;
    session.status = FILE_WRITE_ERROR;
    v->notice = "Game not saved";
    v->allow_play = true;
    v->pending_replace = true;
    press(ESCAPE);
    CHECK(!v->pending_replace && !v->notice);
    return 0;
}

static int offers(void) {
    /* Offer acceptance in both SQUARE and HEXAGON, wave, sounds, mutual exclusion, Practice Undo, CST1 restart. */
    for (int shape = 0; shape < 2; shape++) {
        CHECK(!reset_game(EASY,(Shape)shape,true));
        Level crowded = {8,8,14};
        CHECK(game_ready(g,crowded,CUSTOM,(Shape)shape,true));
        g->custom = crowded;
        view_layout(v);
        int first = 12;
        /* Place a flag before first open to verify preservation across UNPROVED, OFFER and Undo. */
        g->cells[63].mark = FLAG;

        /* Deterministic UNPROVED (attempts = 1): Change focused, Escape restores GRID. */
        Made m = game_first(g,&v->maker,&v->offer,first,0,1,ms);
        CHECK(m == UNPROVED && !v->offer.owner);
        offer_show(v,crowded.mines,false);
        CHECK(v->offer_open && !v->hint_open && v->focus == OFFER_CHANGE && !v->offer_action[0]);
        /* Opening a hint closes any open offer; showing an offer closes any open hint. */
        hint_ask(v);
        CHECK(!v->offer_open && v->hint_open);
        offer_show(v,crowded.mines,false);
        CHECK(v->offer_open && !v->hint_open);
        press(ESCAPE);
        CHECK(!v->offer_open && g->board.state == READY && g->cells[63].mark == FLAG);
        CHECK(v->focus == GRID);

        /* Deterministic OFFER (attempts = 2; scan seeds 0..15 for HEXAGON if needed). */
        uint32_t offer_seed = 0;
        m = UNPROVED;
        for (uint32_t s = 0; s < 16; s++) {
            m = game_first(g,&v->maker,&v->offer,first,s,2,ms);
            if (m == OFFER) { offer_seed = s; break; }
            game_decline(&v->offer);
        }
        CHECK(m == OFFER && v->offer.owner == g);
        offer_show(v,crowded.mines,true);
        CHECK(v->offer_open && !v->hint_open);

        /* Change reopens focused on Mines with attempted dimensions and zero sound. */
        g->settings.sounds = 1;
        heard_count = 0;
        v->focus = OFFER_CHANGE;
        press(ENTER);
        CHECK(heard_count == 0);
        CHECK(is_custom_open() && v->inside.focus == CUSTOM_MINES && !v->offer_open);
        CHECK(im_equal(custom_field_text(v,CUSTOM_WIDTH),"8"));
        CHECK(im_equal(custom_field_text(v,CUSTOM_HEIGHT),"8"));
        CHECK(im_equal(custom_field_text(v,CUSTOM_MINES),"14"));
        press(ESCAPE);

        /* Finding 4: Practice Undo dismisses any open offer. */
        offer_show(v,crowded.mines,true);
        CHECK(v->offer_open);
        CHECK(game_move(g,62,MARK,ms)); /* create undoable entry while keeping board READY */
        offer_show(v,crowded.mines,true);
        CHECK(v->offer_open);
        chord('Z');
        CHECK(!v->offer_open && !v->offer.owner && g->board.state == READY);

        /* Re-show offer, snapshot retained map, test tampered rejection first. */
        m = game_first(g,&v->maker,&v->offer,first,offer_seed,2,ms);
        CHECK(m == OFFER);
        uint64_t rev_before = g->revision;
        offer_show(v,crowded.mines,true);
        v->offer.owner = NULL; /* stale/tampered offer */
        heard_count = 0;
        press(ENTER);
        CHECK(!v->offer_open && g->board.state == READY && g->revision == rev_before && heard_count == 0);
        CHECK(v->focus == GRID);

        /* Fresh offer with sounds=0: accepted silently. */
        m = game_first(g,&v->maker,&v->offer,first,offer_seed,2,ms);
        CHECK(m == OFFER);
        uint8_t saved_map[960];
        memcpy(saved_map,v->offer.layout.map,(size_t)g->board.count);
        int accepted_mines = v->offer.layout.size.mines;
        g->settings.sounds = 0;
        g->settings.animations = 0;
        heard_count = 0;
        offer_show(v,crowded.mines,true);
        CHECK(v->focus == OFFER_PLAY);
        press(ENTER);
        CHECK(!v->offer_open && g->board.state == PLAYING && heard_count == 0);
        int mine_count = 0;
        for (int i = 0; i < g->board.count; i++) mine_count += g->cells[i].mine;
        CHECK(mine_count == accepted_mines && g->board.left == accepted_mines-1);
        CHECK(g->cells[63].mark == FLAG);
        CHECK(g->cells[first].open && g->cells[first].number == 0);
        /* Verify retained map was used without regeneration. */
        for (int i = 0; i < g->board.count; i++)
            CHECK(g->cells[i].mine == saved_map[i]);
        /* Animations off suppresses wave on paint. */
        CHECK(!paint_full(pixels,NULL,NULL) && v->motion.length == 0);
        /* Undo back to Ready, verify flags, mine count, clock, and CST1 save. */
        chord('Z');
        CHECK(g->board.state == READY && g->cells[63].mark == FLAG && g->custom.mines == accepted_mines);
        CHECK(board_seconds(&g->board,ms) == 0);

        /* Accept again with sounds=1 and animations=1 to verify wave and 1 sound. */
        CHECK(game_ready(g,crowded,CUSTOM,(Shape)shape,true));
        g->cells[63].mark = FLAG;
        m = game_first(g,&v->maker,&v->offer,first,offer_seed,2,ms);
        CHECK(m == OFFER);
        accepted_mines = v->offer.layout.size.mines;
        g->settings.sounds = 1;
        g->settings.animations = 1;
        windows_look.reduced_animation = false;
        heard_count = 0;
        offer_show(v,crowded.mines,true);
        press(ENTER);
        CHECK(!v->offer_open && g->board.state == PLAYING && heard_count == 1 && (heard_last == OPEN_SOUND || heard_last == WIN_SOUND));
        CHECK(v->motion.length > 0 && v->motion.turn[first] == 0);
        int max_turn = 0;
        bool saw_mid = false;
        for (int i = 0; i < g->board.count; i++)
            if (g->cells[i].open && v->motion.turn[i] > max_turn) max_turn = v->motion.turn[i];
        CHECK(max_turn > 0);
        ms += (int64_t)(v->motion.length/2);
        v->now = (uint64_t)ms;
        for (int i = 0; i < g->board.count; i++) {
            int s = motion_share(v,i);
            if (s > 0 && s < MOVED) saw_mid = true;
        }
        CHECK(saw_mid);
        CHECK(g->custom.width == 8 && g->custom.height == 8 && g->custom.mines == accepted_mines);
        /* Save read-back. */
        length = game_encode(g,ms,disk,sizeof disk);
        CHECK(length > 0 && length <= SAVE_MAX);
        Game decoded = {0};
        CHECK(game_decode(&decoded,disk,length) == SAVE_OK);
        CHECK(decoded.custom.width == 8 && decoded.custom.height == 8 && decoded.custom.mines == accepted_mines);
        /* Undo returns to Ready with flag intact, survives restart, and allows next proved opening (Finding 8). */
        chord('Z');
        CHECK(g->board.state == READY && g->cells[63].mark == FLAG);
        length = game_encode(g,ms,disk,sizeof disk);
        CHECK(length > 0 && length <= SAVE_MAX);
        CHECK(!start());
        CHECK(g->board.state == READY && g->cells[63].mark == FLAG && g->custom.mines == accepted_mines);
        v->focus = GRID;
        v->tile_focus = first;
        press(SPACE);
        CHECK(g->board.state == PLAYING);

        /* Finding 8: Accept via mouse click, switch to Easy, restart, verify remembered accepted mines. */
        CHECK(game_ready(g,crowded,CUSTOM,(Shape)shape,true));
        g->cells[63].mark = FLAG;
        m = game_first(g,&v->maker,&v->offer,first,offer_seed,2,ms);
        CHECK(m == OFFER);
        int ptr_mines = v->offer.layout.size.mines;
        offer_show(v,crowded.mines,true);
        im_fixed px, py;
        box_center(OFFER_PLAY,&px,&py);
        pointer_ev(0,IM_POINTER_KIND_MOUSE,1,px,py);
        pointer_ev(2,IM_POINTER_KIND_MOUSE,1,px,py);
        CHECK(!v->offer_open && g->board.state == PLAYING && g->custom.mines == ptr_mines);
        CHECK(!pick(MOUSE,LEVEL,0));
        if (v->dialog.owner) press(ENTER);
        CHECK(g->level == EASY && g->custom.mines == ptr_mines);
        length = game_encode(g,ms,disk,sizeof disk);
        CHECK(length > 0 && length <= SAVE_MAX);
        CHECK(!start());
        CHECK(g->level == EASY && g->custom.mines == ptr_mines);
        CHECK(!open_custom(MOUSE));
        char exp_m[12];
        int el = 0, tmp = ptr_mines;
        char rev_m[12];
        do rev_m[el++] = (char)('0'+tmp%10); while (tmp /= 10);
        for (int k = 0; k < el; k++) exp_m[k] = rev_m[el-1-k];
        exp_m[el] = 0;
        CHECK(im_equal(custom_field_text(v,CUSTOM_MINES),exp_m));
        press(ESCAPE);

        /* Keyboard traversal and actions while a board offer is open. */
        CHECK(game_ready(g,crowded,CUSTOM,(Shape)shape,true));
        m = game_first(g,&v->maker,&v->offer,first,offer_seed,2,ms);
        CHECK(m == OFFER);
        offer_show(v,crowded.mines,true);
        CHECK(v->focus == OFFER_PLAY);
        im_event stab = {.kind=IM_KEY_DOWN,.key=TAB,.mods=IM_MOD_SHIFT};
        window.event(&window,&stab);
        window.event(&window,&(im_event){.kind=IM_KEY_UP,.key=TAB,.mods=IM_MOD_SHIFT});
        CHECK(v->focus == OFFER_CHANGE);
        press(TAB);
        CHECK(v->focus == OFFER_PLAY);
        window.event(&window,&stab);
        window.event(&window,&(im_event){.kind=IM_KEY_UP,.key=TAB,.mods=IM_MOD_SHIFT});
        CHECK(v->focus == OFFER_CHANGE);
        press(SPACE);
        CHECK(is_custom_open() && v->inside.focus == CUSTOM_MINES);
        press(ESCAPE);
        CHECK(!is_custom_open() && !v->offer_open);
        CHECK(game_ready(g,crowded,CUSTOM,(Shape)shape,true));
        m = game_first(g,&v->maker,&v->offer,first,offer_seed,2,ms);
        CHECK(m == OFFER);
        offer_show(v,crowded.mines,true);
        CHECK(v->focus == OFFER_PLAY);
        press(ESCAPE);
        CHECK(!v->offer_open && g->board.state == READY);

        /* Reduced animation of Windows suppresses wave too (on a fresh 8x8/14 board). */
        CHECK(game_ready(g,crowded,CUSTOM,(Shape)shape,true));
        g->cells[63].mark = FLAG;
        m = game_first(g,&v->maker,&v->offer,first,offer_seed,2,ms);
        CHECK(m == OFFER);
        windows_look.reduced_animation = true;
        g->settings.animations = 1;
        offer_show(v,crowded.mines,true);
        press(ENTER);
        CHECK(!v->offer_open && g->board.state == PLAYING);
        CHECK(!paint_full(pixels,NULL,NULL) && v->motion.length == 0);
        windows_look.reduced_animation = false;
        chord('Z');
        CHECK(g->board.state == READY && g->cells[63].mark == FLAG);
    }

    /* Custom -> Easy -> restart -> Custom preserves remembered CST1 independently. */
    CHECK(!reset_game(EASY,SQUARE,false) && !open_custom(MOUSE));
    type_text("22");
    press(TAB);
    type_text("14");
    press(TAB);
    type_text("45");
    press(TAB);
    press(ENTER);
    CHECK(g->level == CUSTOM && g->custom.width == 22 && g->custom.height == 14 && g->custom.mines == 45);
    CHECK(!pick(MOUSE,LEVEL,0));
    CHECK(g->level == EASY && g->custom.width == 22 && g->custom.height == 14 && g->custom.mines == 45);
    length = game_encode(g,ms,disk,sizeof disk);
    CHECK(length > 0 && length <= SAVE_MAX);
    CHECK(!start());
    CHECK(g->level == EASY && g->custom.width == 22 && g->custom.height == 14 && g->custom.mines == 45);
    CHECK(!open_custom(MOUSE));
    CHECK(im_equal(custom_field_text(v,CUSTOM_WIDTH),"22"));
    CHECK(im_equal(custom_field_text(v,CUSTOM_HEIGHT),"14"));
    CHECK(im_equal(custom_field_text(v,CUSTOM_MINES),"45"));
    press(ESCAPE);
    return 0;
}

int im_main(void) {
    CHECK(!limits());
    CHECK(!editing());
    CHECK(!clipboard());
    CHECK(!appearance());
    CHECK(!partial_draw());
    CHECK(!pointers());
    CHECK(!alloc_faults());
    CHECK(!replacing());
    CHECK(!offers());
    im_print("custom ok\n");
    return 0;
}
