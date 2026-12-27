/* Tests for D01 T01 §24: variable tile sizes, unified zoom transform,
   scrolling, touch pinch/drag, work-area fitting, maximised centring,
   bounded message growth, off-screen hints, OOM recovery, and design renders. */
#define test_frame harness_frame
#include "harness.h"
#undef test_frame
#include "zoom.h"
#include "motion.h"
#include "png.h"
#include <impossible/file.h>
#include <impossible/thread.h>

#undef im_alloc
IM_MEMORY void *im_alloc(size_t bytes);

static int iabs(int x) { return x < 0 ? -x : x; }

static int alloc_limit = -1, alloc_refused;
void *test_alloc(size_t bytes) {
    if (!alloc_limit) {
        alloc_refused++;
        return NULL;
    }
    if (alloc_limit > 0) alloc_limit--;
    return im_alloc(bytes);
}

static void *test_host_alloc(void *ctx, size_t bytes) {
    (void)ctx;
    return test_alloc(bytes);
}

static im_appearance win_look;
bool test_appearance(const im_window *w, im_appearance *out) {
    (void)w;
    *out = win_look;
    return true;
}

bool test_frame(im_window *w, uint32_t delay) {
    next_frame = delay;
    return w == &window && delay;
}

/* Mock monitors and placement for work-area / multi-monitor / refusal tests. */
static im_monitor mock_mons[2];
static unsigned mock_mon_count;
static im_window_placement mock_place;
static bool mock_place_active, mock_place_refuse;
static int mock_place_calls, mock_reduce_w, mock_reduce_h, mock_extra_w;

bool test_monitor(unsigned index, im_monitor *out) {
    if (!mock_mon_count || index >= mock_mon_count || !out) return false;
    *out = mock_mons[index];
    return true;
}

static uint64_t dummy_state_buf[256];
static void *const dummy_state = dummy_state_buf;

static void reset_mocks(void) {
    memset(dummy_state_buf,0,sizeof dummy_state_buf);
    mock_mon_count = 0;
    mock_place_active = false;
    mock_place_refuse = false;
    mock_place_calls = 0;
    mock_reduce_w = mock_reduce_h = mock_extra_w = 0;
    refuse = false;
    asked = 0;
    placed = false;
    placement_state = IM_WINDOW_NORMAL;
    alloc_limit = -1;
    alloc_refused = 0;
    im_appearance_defaults(&win_look);
    win_look.transparency_enabled = false;
}

static void set_single_monitor(int w, int h) {
    mock_mon_count = 1;
    mock_mons[0] = (im_monitor){0,0,w,h,60,true};
}

static bool clamp_to_mock_mon(const im_window_placement *req, im_window_placement *out) {
    if (!mock_mon_count) { *out = *req; return true; }
    int dpi = req->dpi >= 96 ? req->dpi : 96;
    int cx = req->left+req->width/2, cy = req->top+req->height/2;
    im_monitor m = mock_mons[0];
    for (unsigned i = 0; i < mock_mon_count; i++) {
        if (cx >= mock_mons[i].x && cx < mock_mons[i].x+mock_mons[i].width &&
            cy >= mock_mons[i].y && cy < mock_mons[i].y+mock_mons[i].height) {
            m = mock_mons[i];
            break;
        }
    }
    int task = (int)(((int64_t)48*dpi+48)/96);
    int wl = m.x, wt = m.y, wr = m.x+m.width, wb = m.y+m.height-task;
    int w = req->width, h = req->height;
    if (mock_reduce_w > 0 && w > mock_reduce_w) w = mock_reduce_w;
    if (mock_reduce_h > 0 && h > mock_reduce_h) h = mock_reduce_h;
    if (mock_extra_w > 0) w += mock_extra_w;
    if (w > wr-wl) w = wr-wl;
    if (h > wb-wt) h = wb-wt;
    int l = req->left, t = req->top;
    if (l+w > wr) l = wr-w;
    if (l < wl) l = wl;
    if (t+h > wb) t = wb-h;
    if (t < wt) t = wt;
    *out = (im_window_placement){l,t,w,h,dpi,req->state == IM_WINDOW_MINIMIZED ? IM_WINDOW_NORMAL : req->state};
    return true;
}

bool test_set_placement(im_window *w, const im_window_placement *p) {
    mock_place_calls++;
    if (w != &window || !p || mock_place_refuse) return false;
    im_window_placement clamped;
    if (!clamp_to_mock_mon(p,&clamped)) return false;
    int old_h = mock_place_active ? mock_place.height : clamped.height;
    mock_place = clamped;
    mock_place_active = true;
    placed = true;
    placement_state = clamped.state;
    placement_dpi = clamped.dpi;
    placement_height = clamped.height;
    if (w->height > 0 && clamped.height != old_h) {
        int dh = (int)(((int64_t)(clamped.height-old_h)*96)/clamped.dpi);
        w->height += dh;
    }
    return true;
}

bool test_place_read(const im_window *w, im_window_placement *p) {
    if (mock_place_active && w == &window) { *p = mock_place; return true; }
    return test_placement(w,p);
}

static bool ctrl_key(int vk, uint32_t extra_mods) {
    window.event(&window,&(im_event){.kind=IM_KEY_DOWN,.key=vk,.mods=IM_MOD_CTRL|extra_mods});
    return window.event(&window,&(im_event){.kind=IM_KEY_UP,.key=vk,.mods=IM_MOD_CTRL|extra_mods});
}

static bool wheel(int x, int y, int dx, int dy, uint32_t mods) {
    return window.event(&window,&(im_event){.kind=IM_POINTER_WHEEL,.x=x,.y=y,.dx=dx,.dy=dy,.mods=mods,.timestamp_ms=(uint32_t)ms});
}

static int64_t expected_sq_extent(int count, int side) {
    return (int64_t)(side+3)*count-3+12;
}

static int64_t expected_hex_w(int cols, int side) {
    int pitch = side+2;
    return (int64_t)cols*pitch+pitch/2+16;
}

static int64_t expected_hex_h(int rows, int side) {
    return 16+2*rows+(int64_t)side*(866*rows+300)/1000;
}

static int setup_board(Level size, int level, Shape shape, bool practice, int cw, int ch, float sc, bool max_state) {
    reset_mocks();
    scale = 1;
    CHECK(!deal(size,level,shape,practice,AT_READY));
    scale = sc;
    v->scale = (im_fixed)(sc*IM_ONE);
    v->maximized = max_state;
    v->screen_width = cw;
    v->screen_height = ch;
    v->width = cw;
    v->client_height = ch;
    if (max_state) {
        placement_state = IM_WINDOW_MAXIMIZED;
        v->tile_size = zoom_tile_size(shape,size.width,size.height,cw-28,ch-142,true);
    } else {
        v->tile_size = zoom_tile_size(shape,size.width,size.height,cw-28,ch-142,false);
    }
    view_measure(v);
    v->width = cw;
    v->client_height = ch;
    view_layout(v);
    return 0;
}

/* 1. Table of 36 board/screen/DPI/shape/normal/maximised sizing cases. */
static int size_table(void) {
    static const struct { Shape shape; int cols, rows, rw, rh; bool max; int want_min, want_max; } cases[] = {
        {SQUARE,10,10,0,0,false,36,36},
        {HEXAGON,10,10,0,0,false,36,36},
        {SQUARE,10,10,1892,858,true,52,52},
        {HEXAGON,10,10,1892,858,true,52,52},
        {SQUARE,15,13,1892,858,true,52,52},
        {HEXAGON,15,13,1892,858,true,52,52},
        {SQUARE,24,16,1892,858,true,50,52},
        {HEXAGON,24,16,1892,858,true,50,52},
        {SQUARE,40,24,1892,858,true,32,36},
        {HEXAGON,40,24,1892,858,true,32,37},
        {SQUARE,40,24,1236,522,false,24,24},
        {HEXAGON,40,24,1236,522,false,24,24},
        {SQUARE,24,16,1236,522,false,28,32},
        {HEXAGON,24,16,1236,522,false,28,33},
        {SQUARE,24,16,1236,522,true,28,32},
        {SQUARE,10,10,300,300,false,28,28},
        {HEXAGON,10,10,300,300,false,28,28},
        {SQUARE,15,13,300,300,false,28,28},
        {SQUARE,16,12,300,300,false,24,24},
        {HEXAGON,16,12,300,300,false,24,24},
        {SQUARE,8,8,1000,900,true,52,52},
        {HEXAGON,8,8,1000,900,true,52,52},
        {SQUARE,8,8,1000,900,false,36,36},
        {HEXAGON,8,8,1000,900,false,36,36},
        {SQUARE,24,16,800,450,false,24,28},
        {SQUARE,20,14,1236,522,false,33,36},
        {HEXAGON,20,14,1236,522,false,33,36},
        {SQUARE,15,13,600,500,false,32,36},
        {HEXAGON,15,13,600,500,false,32,36},
        {SQUARE,12,12,500,500,false,36,36},
        {HEXAGON,12,12,500,500,false,36,36},
        {SQUARE,30,20,1236,522,false,24,26},
        {SQUARE,30,20,1892,858,true,39,42},
        {SQUARE,10,10,450,450,true,40,42},
        {HEXAGON,10,10,450,450,true,39,43},
        {SQUARE,40,24,600,400,false,24,24}
    };
    int count = (int)(sizeof cases/sizeof *cases);
    CHECK(count >= 30);
    for (int i = 0; i < count; i++) {
        int s = zoom_tile_size(cases[i].shape,cases[i].cols,cases[i].rows,cases[i].rw,cases[i].rh,cases[i].max);
        int floor_s = cases[i].cols >= 16 ? 24 : 28;
        int ceil_s = cases[i].max ? 52 : 36;
        CASE(s >= floor_s && s <= ceil_s,i,s,floor_s,ceil_s);
        CASE(s >= cases[i].want_min && s <= cases[i].want_max,i,s,cases[i].want_min,cases[i].want_max);
        im_fixed bw, bh;
        zoom_board_size(cases[i].shape,cases[i].cols,cases[i].rows,s,&bw,&bh);
        if (cases[i].shape == SQUARE) {
            CASE(bw == PX(expected_sq_extent(cases[i].cols,s)) && bh == PX(expected_sq_extent(cases[i].rows,s)),i,bw/IM_ONE,bh/IM_ONE,s);
        } else {
            CASE(bw == PX(expected_hex_w(cases[i].cols,s)) && bh/IM_ONE == expected_hex_h(cases[i].rows,s),i,bw/IM_ONE,bh/IM_ONE,s);
        }
        if (cases[i].rw > 0 && s > floor_s) {
            CASE(bw <= PX(cases[i].rw) && bh <= PX(cases[i].rh),i,s,bw/IM_ONE,bh/IM_ONE);
        }
        if (cases[i].rw > 0 && s < ceil_s) {
            im_fixed nw, nh;
            zoom_board_size(cases[i].shape,cases[i].cols,cases[i].rows,s+1,&nw,&nh);
            CASE(nw > PX(cases[i].rw) || nh > PX(cases[i].rh),i,s,nw/IM_ONE,nh/IM_ONE);
        }
    }
    return 0;
}

/* 2. Keyboard, wheel, and two-finger pinch zoom with anchor invariance & modal suppression. */
static int zoom_inputs(void) {
    CHECK(!setup_board(board_level(MEDIUM),MEDIUM,SQUARE,false,622,658,1,false));
    im_fixed base_z = zoom_scale(v);
    CHECK(base_z == IM_ONE);
    CHECK(!zoom_scrollable(v));
    /* Ctrl+Plus increases zoom and actually grows tile box. */
    im_rect before = tile_box(v,0,IM_ONE,0);
    ctrl_key(0xBB,0);
    CHECK(zoom_scale(v) > base_z && zoom_scrollable(v));
    im_rect after = tile_box(v,0,IM_ONE,0);
    CHECK(after.right-after.left > before.right-before.left);
    /* Ctrl+Minus shrinks back; Ctrl+0 recovers exact 1.0x immediately in 1 key. */
    ctrl_key(0x6B,0);
    CHECK(zoom_scale(v) > IM_ONE*3/2);
    ctrl_key(0xBD,0);
    ctrl_key(0x6D,0);
    CHECK(zoom_scale(v) < IM_ONE*13/10);
    ctrl_key('0',0);
    CHECK(zoom_scale(v) == IM_ONE && !zoom_scrollable(v));
    /* Ctrl+Shift+Plus (= / + key with Shift) and Numpad 0 also work. */
    ctrl_key(0xBB,IM_MOD_SHIFT);
    CHECK(zoom_scale(v) > IM_ONE);
    ctrl_key(0x60,0);
    CHECK(zoom_scale(v) == IM_ONE);

    /* Wheel zoom keeps the tile under the pointer stationary on overflowing axes. */
    int target_tile = 7*15+8;
    im_rect t0 = tile_box(v,target_tile,IM_ONE,32);
    int px = (t0.left+t0.right)/(2*IM_ONE), py = (t0.top+t0.bottom)/(2*IM_ONE);
    wheel(px,py,0,120,IM_MOD_CTRL);
    wheel(px,py,0,120,IM_MOD_CTRL);
    CHECK(zoom_scale(v) > IM_ONE*115/100 && zoom_scrollable(v));
    im_rect t1 = tile_box(v,target_tile,IM_ONE,32);
    int cx1 = (t1.left+t1.right)/(2*IM_ONE), cy1 = (t1.top+t1.bottom)/(2*IM_ONE);
    CASE(iabs(cx1-px) <= 4 && iabs(cy1-py) <= 4,px,py,cx1,cy1);

    /* Boundary clamp: zoom in repeatedly -> tile never exceeds 108 DIPs; zoom out -> never below 18 DIPs. */
    for (int i = 0; i < 20; i++) ctrl_key(0xBB,0);
    im_rect big = tile_box(v,0,IM_ONE,0);
    CHECK((big.right-big.left)/IM_ONE <= 109);
    for (int i = 0; i < 30; i++) ctrl_key(0xBD,0);
    im_rect tiny = tile_box(v,0,IM_ONE,0);
    CHECK((tiny.right-tiny.left)/IM_ONE >= 17);
    ctrl_key('0',0);
    CHECK(zoom_scale(v) == IM_ONE);

    /* Two-finger touch pinch zooms slowly around a non-centre midpoint (no 3% snap stuck at 1.0x) and reverses. */
    int p_tile = 4*15+10;
    im_rect pt0 = tile_box(v,p_tile,IM_ONE,32);
    int mx = (pt0.left+pt0.right)/(2*IM_ONE), my = (pt0.top+pt0.bottom)/(2*IM_ONE);
    window.event(&window,&(im_event){.kind=IM_TOUCH_DOWN,.pointer_kind=IM_POINTER_KIND_TOUCH,.pointer_id=1,.x=mx-40,.y=my,.timestamp_ms=100});
    window.event(&window,&(im_event){.kind=IM_TOUCH_DOWN,.pointer_kind=IM_POINTER_KIND_TOUCH,.pointer_id=2,.x=mx+40,.y=my,.timestamp_ms=105});
    uint32_t ts = 110;
    for (int step = 1; step <= 20; step++) {
        window.event(&window,&(im_event){.kind=IM_TOUCH_MOVE,.pointer_kind=IM_POINTER_KIND_TOUCH,.pointer_id=1,.x=mx-40-step,.y=my,.timestamp_ms=ts});
        ts += 10;
        window.event(&window,&(im_event){.kind=IM_TOUCH_MOVE,.pointer_kind=IM_POINTER_KIND_TOUCH,.pointer_id=2,.x=mx+40+step,.y=my,.timestamp_ms=ts});
        ts += 10;
    }
    im_fixed peak_z = zoom_scale(v);
    CHECK(peak_z > IM_ONE*125/100 && zoom_scrollable(v));
    im_rect pt1 = tile_box(v,p_tile,IM_ONE,32);
    int pmx1 = (pt1.left+pt1.right)/(2*IM_ONE), pmy1 = (pt1.top+pt1.bottom)/(2*IM_ONE);
    CASE(iabs(pmx1-mx) <= 4 && iabs(pmy1-my) <= 4,mx,my,pmx1,pmy1);
    for (int step = 19; step >= 0; step--) {
        window.event(&window,&(im_event){.kind=IM_TOUCH_MOVE,.pointer_kind=IM_POINTER_KIND_TOUCH,.pointer_id=1,.x=mx-40-step,.y=my,.timestamp_ms=ts});
        ts += 10;
        window.event(&window,&(im_event){.kind=IM_TOUCH_MOVE,.pointer_kind=IM_POINTER_KIND_TOUCH,.pointer_id=2,.x=mx+40+step,.y=my,.timestamp_ms=ts});
        ts += 10;
    }
    CHECK(zoom_scale(v) < peak_z*85/100);
    window.event(&window,&(im_event){.kind=IM_TOUCH_UP,.pointer_kind=IM_POINTER_KIND_TOUCH,.pointer_id=1,.x=mx-40,.y=my,.timestamp_ms=ts});
    window.event(&window,&(im_event){.kind=IM_TOUCH_UP,.pointer_kind=IM_POINTER_KIND_TOUCH,.pointer_id=2,.x=mx+40,.y=my,.timestamp_ms=ts+5});
    ctrl_key('0',0);
    CHECK(zoom_scale(v) == IM_ONE);

    /* Zoom is suppressed while paused or under a menu/dialog/notice. */
    v->focus = GRID;
    v->keyboard = true;
    v->tile_focus = 0;
    press(ENTER);
    CHECK(g->board.state == PLAYING);
    im_fixed held_z = zoom_scale(v);
    CHECK(view_pause(v,true));
    ctrl_key(0xBB,0);
    CHECK(zoom_scale(v) == held_z);
    CHECK(view_pause(v,false));
    CHECK(menu_open(v,LEVEL));
    ctrl_key(0xBD,0);
    CHECK(zoom_scale(v) == held_z);
    menu_close(v);
    CHECK(dialog_open(v,SETTINGS));
    ctrl_key(0xBD,0);
    CHECK(zoom_scale(v) == held_z);
    dialog_cancel(v);
    return 0;
}

/* 3. Unified hexagon geometry and hit testing across fractional zooms and 100..300% DPI. */
static int hex_precision(void) {
    static const float scales[] = {1,1.5f,2,3};
    static const im_fixed zooms[] = {IM_ONE,IM_ONE*5/4,IM_ONE*4/3,IM_ONE*3/2,IM_ONE*2,IM_ONE*3};
    for (int si = 0; si < 4; si++) {
        CHECK(!setup_board(board_level(EASY),EASY,HEXAGON,false,600,600,scales[si],false));
        for (int zi = 0; zi < 6; zi++) {
            zoom_apply(v,zooms[zi],IM_FIXED_AUTO,IM_FIXED_AUTO,false);
            im_rect vp = zoom_tile_viewport(v);
            im_rect wr = view_bounds(&(Element){.x=vp.left,.y=vp.top,
                .width=vp.right-vp.left,.height=vp.bottom-vp.top},v->scale,32);
            /* Every visible hexagon centre (odd and even rows) hits itself cleanly. */
            int checked = 0;
            for (int row = 0; row < 10; row++) for (int col = 0; col < 10; col++) {
                int i = row*10+col;
                im_rect r = tile_box(v,i,v->scale,32);
                int cx = (r.left+r.right)/(2*IM_ONE), cy = (r.top+r.bottom)/(2*IM_ONE);
                if (PX(cx) < wr.left+2*v->scale || PX(cx) >= wr.right-2*v->scale ||
                    PX(cy) < wr.top+2*v->scale || PX(cy) >= wr.bottom-2*v->scale) continue;
                int hit = tile_hit(v,cx,cy);
                CASE(hit == i,si,zi,i,hit);
                checked++;
            }
            CHECK(checked > 0);
        }
    }
    return 0;
}

/* 4. Large board scrolling (wheel, Shift+wheel, touch drag/fling, scrollbar, focus) with fixed chrome. */
static int scrolling(void) {
    Level big = {40,24,180};
    CHECK(!setup_board(big,CUSTOM,SQUARE,false,1236,522,1,false));
    CHECK(zoom_scrollable(v) && v->scroll == 0);
    Element *nav_level = control(LEVEL), *foot_nav = named("Ready");
    im_fixed nav_y = nav_level->y, foot_y = foot_nav->y;
    CHECK(nav_y > 0 && foot_y > v->wrap_box.bottom-PX(1));

    /* Scrollbar appearance sync with always_show_scroll_bars. */
    win_look.always_show_scroll_bars = true;
    zoom_sync_style(v,&win_look);
    ms += 500;
    v->now = (uint64_t)ms;
    zoom_step(v);
    view_layout(v);
    CHECK(zoom_has_bars(v));
    /* Vertical scrollbar has a dedicated gutter outside the tile viewport and expands to show track. */
    im_rect vp = zoom_tile_viewport(v);
    im_rect vb = v->board_pane.bars[1].bounds;
    CHECK(vp.right <= vb.left);
    CHECK(im_engine_states_sample_fixed(&v->board_pane.bars[1].sm,"VerticalTrackRect","Opacity",(uint32_t)v->now,0) > 0);
    /* Dirty rect overlapping a visible scrollbar forces full redraw; far rect does not. */
    int bx = (int)((vb.left+vb.right)/(2*IM_ONE));
    int by = (int)((vb.top+vb.bottom)/(2*IM_ONE));
    CHECK(zoom_bar_hits(v,(im_dirty_rect){bx,by,bx+1,by+1},32));
    CHECK(!zoom_bar_hits(v,(im_dirty_rect){0,0,10,10},32));
    /* Non-maximised narrower board counters align with board outer edges (including gutter). */
    Element *flag_text = named(v->flags), *time_text = named(v->seconds);
    CHECK(flag_text && time_text);
    CHECK(iabs((flag_text->x-(v->wrap_box.left+PX(32)))/IM_ONE) <= 1);
    CHECK(iabs((time_text->x+time_text->width-(v->wrap_box.right-PX(4)))/IM_ONE) <= 1);
    /* Bottom-edge MS_line outline is preserved over clipped tiles, and track stays transparent (not #2C2C2C). */
    {
        im_canvas c = {.pixels=pixels,.width=1236,.height=522,.scale=1,.full_redraw=true,.dirty={0,0,1236,522}};
        v->retain = false;
        CHECK(view_draw(v,&c,true,false,32));
        v->retain = true;
        int ex = (int)((v->wrap_box.left+v->wrap_box.right)/(2*IM_ONE));
        int ey = (int)(v->wrap_box.bottom/IM_ONE)-32-1;
        uint32_t edge = pixels[ey*c.width+ex];
        uint32_t base = v->style.colour[MS_base];
        CHECK((edge & 0xffffffu) != (base & 0xffffffu));
        CHECK((edge & 0xffffffu) != (v->style.colour[MS_t1] & 0xffffffu));
        im_rect thumb = {0};
        CHECK(im_scroll_bar_thumb_ink(&v->board_pane.bars[1],(uint32_t)v->now,&thumb));
        int tx = (int)((thumb.left+thumb.right)/(2*IM_ONE));
        int ty = (int)((thumb.top+thumb.bottom)/(2*IM_ONE));
        int gy = (int)(vb.bottom/IM_ONE)-20;
        if (gy > (int)(thumb.bottom/IM_ONE)+2) {
            uint32_t track_px = pixels[gy*c.width+tx];
            CHECK((track_px & 0xffffffu) != 0x2c2c2cu);
            CHECK((pixels[ty*c.width+tx] & 0xffffffu) != (track_px & 0xffffffu));
        }
    }

    /* Mouse wheel forward & reverse. */
    int wx = (v->wrap_box.left+v->wrap_box.right)/(2*IM_ONE);
    int wy = (v->wrap_box.top+v->wrap_box.bottom)/(2*IM_ONE)-32;
    im_fixed y0 = v->board_pane.view.scroller.axis[1].offset;
    wheel(wx,wy,0,-240,0);
    ms += 300; window.tick(&window);
    CHECK(v->board_pane.view.scroller.axis[1].offset > y0);
    wheel(wx,wy,0,240,0);
    ms += 300; window.tick(&window);
    CHECK(v->board_pane.view.scroller.axis[1].offset == y0);

    /* Shift+vertical wheel pans horizontally forward & reverse. */
    im_fixed x0 = v->board_pane.view.scroller.axis[0].offset;
    if (im_scroller_max(&v->board_pane.view.scroller,0) > 0) {
        wheel(wx,wy,0,-240,IM_MOD_SHIFT);
        ms += 300; window.tick(&window);
        CHECK(v->board_pane.view.scroller.axis[0].offset > x0);
        wheel(wx,wy,0,240,IM_MOD_SHIFT);
        ms += 300; window.tick(&window);
        CHECK(v->board_pane.view.scroller.axis[0].offset == x0);
    }

    /* Keyboard focus moves reveal the focused square (first & last) while chrome stays put. */
    v->focus = GRID;
    v->keyboard = true;
    v->tile_focus = 0;
    press(END);
    press(34); /* Page Down -> bottom-right corner */
    CHECK(v->tile_focus == 40*24-1);
    im_rect last = tile_box(v,v->tile_focus,IM_ONE,0);
    CHECK(last.right <= v->wrap_box.right+PX(2) && last.bottom <= v->wrap_box.bottom+PX(2));
    CHECK(control(LEVEL)->y == nav_y && named("Ready")->y == foot_y && v->scroll == 0);

    /* Navigate back to first tile. */
    press(HOME);
    press(33); /* Page Up */
    CHECK(v->tile_focus == 0);
    im_rect first = tile_box(v,0,IM_ONE,0);
    CHECK(first.left >= v->wrap_box.left-PX(2) && first.top >= v->wrap_box.top-PX(2));

    /* Rounded-corner hit testing: scrolled tile behind the clipped top-left corner returns -1. */
    im_scroll_pane_scroll_to(&v->board_pane,PX(10),PX(10),IM_SCROLLER_PAST_POINTS,(uint32_t)v->now);
    view_layout(v);
    CHECK(tile_hit(v,v->wrap_box.left/IM_ONE+1,v->wrap_box.top/IM_ONE-32+1) == -1);
    im_scroll_pane_scroll_to(&v->board_pane,0,0,IM_SCROLLER_PAST_POINTS,(uint32_t)v->now);
    view_layout(v);

    /* Non-maximised scrolling board reserves space for messages so action buttons stay reachable. */
    v->message = 72;
    view_layout(v);
    CHECK(v->wrap_box.bottom+PX(v->message+40) <= PX(v->client_height+32+v->scroll+1));
    v->message = 0;
    view_layout(v);

    /* Scrollbars auto-hide timer sleeps until IM_SCROLL_VIEW_HIDE_MS instead of 16 ms polling. */
    win_look.always_show_scroll_bars = false;
    win_look.reduced_animation = true;
    zoom_sync_style(v,&win_look);
    zoom_cancel(v);
    ms += 1000;
    window.tick(&window);
    v->board_pane.view.hiding = true;
    v->board_pane.view.hide_ms = (uint32_t)v->now;
    uint32_t d = zoom_next_delay(v);
    CHECK(d > 500 && d <= IM_SCROLL_VIEW_HIDE_MS);
    return 0;
}

/* 5. Pending tile action / chord preview cancelled by zoom, scroll, pinch, pause, or overlay. */
static int interruptions(void) {
    CHECK(!setup_board(board_level(MEDIUM),MEDIUM,SQUARE,false,500,500,1,false));
    im_rect t = tile_box(v,0,IM_ONE,32);
    int tx = (t.left+t.right)/(2*IM_ONE), ty = (t.top+t.bottom)/(2*IM_ONE);
    /* Hold tile with primary button, then Ctrl+wheel zoom -> press cancelled, no open on release. */
    window.event(&window,&(im_event){.kind=IM_POINTER_DOWN,.pointer_kind=IM_POINTER_KIND_MOUSE,.mouse_button=IM_MOUSE_BUTTON_PRIMARY,.mouse_buttons=1,.x=tx,.y=ty,.timestamp_ms=10});
    CHECK(v->held == GRID && v->tile_held == 0);
    wheel(tx,ty,0,120,IM_MOD_CTRL);
    CHECK(v->held == NO_CONTROL && v->tile_held == -1);
    window.event(&window,&(im_event){.kind=IM_POINTER_UP,.pointer_kind=IM_POINTER_KIND_MOUSE,.mouse_button=IM_MOUSE_BUTTON_PRIMARY,.mouse_buttons=0,.x=tx,.y=ty,.timestamp_ms=20});
    CHECK(!g->cells[0].open && g->board.state == READY);

    /* Touch hold cancelled by drag -> no flag at 470 ms deadline. */
    window.event(&window,&(im_event){.kind=IM_TOUCH_DOWN,.pointer_kind=IM_POINTER_KIND_TOUCH,.pointer_id=7,.x=tx,.y=ty,.timestamp_ms=100});
    window.event(&window,&(im_event){.kind=IM_TOUCH_MOVE,.pointer_kind=IM_POINTER_KIND_TOUCH,.pointer_id=7,.x=tx-40,.y=ty-40,.timestamp_ms=130});
    ms += 600; window.tick(&window);
    CHECK(!g->cells[0].mark && !g->cells[0].open);
    window.event(&window,&(im_event){.kind=IM_TOUCH_UP,.pointer_kind=IM_POINTER_KIND_TOUCH,.pointer_id=7,.x=tx-40,.y=ty-40,.timestamp_ms=160});

    /* Single-finger tap still opens tile cleanly. */
    ctrl_key('0',0);
    zoom_reveal_tile(v,0,false);
    t = tile_box(v,0,IM_ONE,32);
    tx = (t.left+t.right)/(2*IM_ONE); ty = (t.top+t.bottom)/(2*IM_ONE);
    CHECK(!v->pan_dragging && tile_hit(v,tx,ty) == 0);
    /* Stationary second touch starts pinch immediately and cancels pending tile press/hold. */
    window.event(&window,&(im_event){.kind=IM_TOUCH_DOWN,.pointer_kind=IM_POINTER_KIND_TOUCH,.pointer_id=10,.x=tx,.y=ty,.timestamp_ms=200});
    window.event(&window,&(im_event){.kind=IM_TOUCH_DOWN,.pointer_kind=IM_POINTER_KIND_TOUCH,.pointer_id=11,.x=tx+60,.y=ty,.timestamp_ms=210});
    ms += 600; window.tick(&window);
    window.event(&window,&(im_event){.kind=IM_TOUCH_UP,.pointer_kind=IM_POINTER_KIND_TOUCH,.pointer_id=10,.x=tx,.y=ty,.timestamp_ms=820});
    window.event(&window,&(im_event){.kind=IM_TOUCH_UP,.pointer_kind=IM_POINTER_KIND_TOUCH,.pointer_id=11,.x=tx+60,.y=ty,.timestamp_ms=825});
    CHECK(!g->cells[0].mark && !g->cells[0].open && g->board.state == READY);

    /* Focus loss cancels a held scrollbar thumb press so subsequent clicks work normally. */
    Level big = {40,24,180};
    CHECK(!setup_board(big,CUSTOM,SQUARE,false,1236,522,1,false));
    win_look.always_show_scroll_bars = true;
    zoom_sync_style(v,&win_look);
    ms += 500; v->now = (uint64_t)ms; zoom_step(v); view_layout(v);
    im_rect vb = v->board_pane.bars[1].bounds;
    int sx = (int)((vb.left+vb.right)/(2*IM_ONE)), sy = (int)((vb.top+vb.bottom)/(2*IM_ONE));
    window.event(&window,&(im_event){.kind=IM_POINTER_DOWN,.pointer_kind=IM_POINTER_KIND_MOUSE,.mouse_button=IM_MOUSE_BUTTON_PRIMARY,.mouse_buttons=1,.x=sx,.y=sy,.timestamp_ms=900});
    window.event(&window,&(im_event){.kind=IM_WINDOW_FOCUS_LOST});
    CHECK(!zoom_bar_held(v));

    /* Single-finger tap on fresh board still opens tile cleanly. */
    CHECK(!setup_board(board_level(MEDIUM),MEDIUM,SQUARE,false,500,500,1,false));
    t = tile_box(v,0,IM_ONE,32);
    tx = (t.left+t.right)/(2*IM_ONE); ty = (t.top+t.bottom)/(2*IM_ONE);
    window.event(&window,&(im_event){.kind=IM_TOUCH_DOWN,.pointer_kind=IM_POINTER_KIND_TOUCH,.pointer_id=8,.x=tx,.y=ty,.timestamp_ms=500});
    window.event(&window,&(im_event){.kind=IM_TOUCH_UP,.pointer_kind=IM_POINTER_KIND_TOUCH,.pointer_id=8,.x=tx,.y=ty,.timestamp_ms=540});
    CHECK(g->cells[0].open && g->board.state == PLAYING);
    return 0;
}

/* 6. Work-area fitting: offset window, secondary monitor, Hard at 150% 1920x1080, refusal & reduced size. */
static int screen_fit(void) {
    reset_mocks();
    scale = 1.5f;
    CHECK(!deal(board_level(EASY),EASY,SQUARE,false,AT_READY));
    v->scale = (im_fixed)(1.5f*IM_ONE);
    set_single_monitor(1920,1080);
    /* Place Easy near the bottom-right corner of the desktop. */
    mock_place = (im_window_placement){1400,600,450,580,144,IM_WINDOW_NORMAL};
    mock_place_active = true;
    placed = true;
    placement_dpi = 144;
    void *dummy = dummy_state;
    window.state = dummy;
    CHECK(!pick(KEYS,LEVEL,2)); /* Choose Hard from Level menu */
    CHECK(mock_place_calls > 0);
    CHECK(g->level == HARD && g->board.width == 24 && g->board.count == 384);
    /* Resulting outer window must sit completely inside work area [0..1920, 0..1008]. */
    int wb = 1080-(int)(((int64_t)48*144+48)/96);
    CHECK(mock_place.left >= 0 && mock_place.top >= 0);
    CHECK(mock_place.left+mock_place.width <= 1920 && mock_place.top+mock_place.height <= wb);
    /* Both first and last squares must be reachable and markable/openable by keys. */
    v->focus = GRID;
    v->keyboard = true;
    v->tile_focus = 0;
    press('F');
    CHECK(g->cells[0].mark == FLAG);
    press('F'); press('F');
    press(END); press(34);
    CHECK(v->tile_focus == 24*16-1);
    press('F');
    CHECK(g->cells[24*16-1].mark == FLAG);
    /* Refused placement records FIT_ON_RESTORE. */
    mock_place_refuse = true;
    mock_place.left = 1500;
    CHECK(!pick(KEYS,LEVEL,1));
    CHECK(v->fit == FIT_ON_RESTORE);
    /* Refused tightening inside the placement branch also records FIT_ON_RESTORE. */
    mock_place_refuse = false;
    mock_extra_w = 150;
    mock_place = (im_window_placement){1400,600,1920,1008,144,IM_WINDOW_NORMAL};
    refuse = true;
    CHECK(!pick(KEYS,LEVEL,0));
    CHECK(v->fit == FIT_ON_RESTORE);
    mock_extra_w = 0;
    refuse = false;
    window.state = NULL;
    return 0;
}

/* 7. Maximised Easy at 1920x1080: 52 px tiles centred horizontally and vertically. */
static int maximised(void) {
    CHECK(!setup_board(board_level(EASY),EASY,SQUARE,false,1920,1000,1,true));
    CHECK(v->tile_size == 52);
    im_rect t0 = tile_box(v,0,IM_ONE,0);
    CHECK((t0.right-t0.left)/IM_ONE == 52);
    int wrap_w = (v->wrap_box.right-v->wrap_box.left)/IM_ONE;
    int wrap_h = (v->wrap_box.bottom-v->wrap_box.top)/IM_ONE;
    CHECK(wrap_w == 559 && wrap_h == 559);
    int left_gap = v->wrap_box.left/IM_ONE;
    int right_gap = v->width-v->wrap_box.right/IM_ONE;
    CHECK(iabs(left_gap-right_gap) <= 1);
    int avail_h = 1000-142;
    int top_gap = v->wrap_box.top/IM_ONE-BOARD_TOP;
    int bot_gap = avail_h-wrap_h-top_gap;
    CHECK(iabs(top_gap-bot_gap) <= 1);
    CHECK(named("Ready")->y == PX(1000+32-40+10));
    /* Maximised counter row aligns with board width instead of far window corners. */
    Element *flag_text = named(v->flags), *time_text = named(v->seconds);
    CHECK(flag_text && time_text);
    CHECK(iabs((flag_text->x-(v->wrap_box.left+PX(32)))/IM_ONE) <= 1);
    CHECK(iabs((time_text->x+time_text->width-(v->wrap_box.right-PX(4)))/IM_ONE) <= 1);
    CHECK(flag_text->x > PX(46) && time_text->x+time_text->width < PX(v->width-18));
    /* Clicking bottom-right tile hits square 99 cleanly. */
    im_rect last = tile_box(v,99,IM_ONE,32);
    int lx = (last.left+last.right)/(2*IM_ONE), ly = (last.top+last.bottom)/(2*IM_ONE);
    CHECK(tile_hit(v,lx,ly) == 99);
    /* Same window size keeps footer at the same y whether or not the board scrolls. */
    CHECK(!setup_board(board_level(HARD),HARD,SQUARE,false,1260,680,1.5f,false));
    im_fixed hard_foot_y = named("Ready")->y;
    CHECK(!setup_board((Level){40,24,180},CUSTOM,SQUARE,false,1260,680,1.5f,false));
    im_fixed large_foot_y = named("Ready")->y;
    CHECK(hard_foot_y == PX(680+32-40+10) && large_foot_y == hard_foot_y);
    return 0;
}

/* 8. OOM clip/cache failure and nested paint safety. */
static int oom_and_nested(void) {
    Level big = {40,24,180};
    CHECK(!setup_board(big,CUSTOM,SQUARE,false,1236,522,1,false));
    /* Cache OOM still draws cleanly without caching. */
    square_release(v);
    im_host saved_host = v->host;
    v->host.alloc = test_host_alloc;
    alloc_limit = 0;
    im_canvas c = {.pixels=pixels,.width=1236,.height=522,.scale=1,.full_redraw=true};
    v->retain = false;
    bool ok = view_draw(v,&c,true,false,32);
    /* With clip layer alloc refused, scrollable draw must fail cleanly instead of drawing unclipped tiles. */
    CHECK(!ok && v->failed && alloc_refused > 0);
    alloc_limit = -1;
    v->host = saved_host;
    v->retain = true;
    CHECK(view_draw(v,&c,true,false,32) && !v->failed);
    /* Nested view copy rebinds scroll bar ctx without pointing at live pane. */
    View *copy = im_alloc(sizeof *copy);
    CHECK(copy);
    *copy = *v;
    zoom_rebind_copy(copy);
    CHECK(copy->board_pane.bars[0].ctx == &copy->board_pane && copy->board_pane.bars[1].ctx == &copy->board_pane);
    im_free(copy);
    return 0;
}

/* 9. Hint message growth and Escape restore on a 1024x768 monitor. */
static int hint_resize_restore(void) {
    void *dummy = dummy_state;
    /* Case 1: Fitted practice Easy near bottom shifts up on hint and restores exact top and height on Escape. */
    reset_mocks();
    scale = 1;
    CHECK(!deal(board_level(EASY),EASY,SQUARE,true,AT_PLAYING));
    v->scale = IM_ONE;
    set_single_monitor(1024,768);
    int pre_cw = v->width, pre_ch = v->height-32;
    int pre_ow = pre_cw+16, pre_oh = pre_ch+39;
    window.state = dummy;
    window.width = pre_cw;
    window.height = pre_ch;
    v->client_height = pre_ch;
    mock_place = (im_window_placement){100,120,pre_ow,pre_oh,96,IM_WINDOW_NORMAL};
    mock_place_active = true;
    placed = true;
    placement_dpi = 96;
    CHECK(!draw_size(pre_cw,pre_ch));
    window.event(&window,&(im_event){.kind=IM_KEY_DOWN,.key='H',.timestamp_ms=10});
    window.event(&window,&(im_event){.kind=IM_KEY_UP,.key='H',.timestamp_ms=20});
    CHECK(v->hint_open && v->message > 0 && v->message_shifted && mock_place_calls == 1);
    CHECK(mock_place.top < 120 && mock_place.height > pre_oh);
    CHECK(!draw_size(pre_cw,mock_place.height-39));
    CHECK(!v->resized && v->growth > 0);
    window.event(&window,&(im_event){.kind=IM_KEY_DOWN,.key=ESCAPE,.timestamp_ms=30});
    window.event(&window,&(im_event){.kind=IM_KEY_UP,.key=ESCAPE,.timestamp_ms=40});
    CHECK(!v->hint_open && !v->message && v->growth == 0 && !v->resized && !v->message_shifted);
    CHECK(mock_place.top == 120 && mock_place.height == pre_oh && mock_place.width == pre_ow);
    CHECK(!draw_size(pre_cw,pre_ch));
    window.state = NULL;

    /* Case 2: Wide practice Hard hexagon window (> 1024 px) does not call set_placement to clamp width. */
    reset_mocks();
    scale = 1;
    CHECK(!deal(board_level(HARD),HARD,HEXAGON,true,AT_PLAYING));
    v->scale = IM_ONE;
    set_single_monitor(1024,768);
    pre_cw = v->width; pre_ch = v->height-32;
    pre_ow = 1192; pre_oh = pre_ch+39;
    window.state = dummy;
    window.width = pre_cw;
    window.height = pre_ch;
    v->client_height = pre_ch;
    mock_place = (im_window_placement){0,40,pre_ow,pre_oh,96,IM_WINDOW_NORMAL};
    mock_place_active = true;
    placed = true;
    placement_dpi = 96;
    CHECK(!draw_size(pre_cw,pre_ch));
    window.event(&window,&(im_event){.kind=IM_KEY_DOWN,.key='H',.timestamp_ms=10});
    window.event(&window,&(im_event){.kind=IM_KEY_UP,.key='H',.timestamp_ms=20});
    CHECK(v->hint_open && v->message > 0 && mock_place_calls == 0 && asked == 1);
    int grown_h = asked_height;
    CHECK(grown_h > pre_ch);
    CHECK(!draw_size(pre_cw,grown_h));
    CHECK(!v->resized && v->growth > 0);
    window.event(&window,&(im_event){.kind=IM_KEY_DOWN,.key=ESCAPE,.timestamp_ms=30});
    window.event(&window,&(im_event){.kind=IM_KEY_UP,.key=ESCAPE,.timestamp_ms=40});
    CHECK(!v->hint_open && !v->message && v->growth == 0 && !v->resized && asked == 2 && asked_height == pre_ch);
    CHECK(!draw_size(pre_cw,pre_ch));
    window.state = NULL;

    /* Case 3: 24x16 Hard hexagons on 1024x768 where window height (747) already exceeds work area (720):
       do not shrink on hint open; scroll message into view and restore exact pixels on Escape. */
    reset_mocks();
    scale = 1;
    CHECK(!deal(board_level(HARD),HARD,HEXAGON,true,AT_PLAYING));
    v->scale = IM_ONE;
    set_single_monitor(1024,768);
    pre_cw = v->width; pre_ch = 747-39;
    pre_ow = 991; pre_oh = 747;
    window.state = dummy;
    window.width = pre_cw;
    window.height = pre_ch;
    v->client_height = pre_ch;
    v->keyboard = true;
    v->focus = GRID;
    mock_place = (im_window_placement){0,0,pre_ow,pre_oh,96,IM_WINDOW_NORMAL};
    mock_place_active = true;
    placed = true;
    placement_dpi = 96;
    CHECK(!draw_size(pre_cw,pre_ch));
    size_t frame_bytes = (size_t)pre_cw*(size_t)pre_ch*sizeof(uint32_t);
    uint32_t *before = im_alloc(frame_bytes);
    CHECK(before);
    memcpy(before,pixels,frame_bytes);
    window.event(&window,&(im_event){.kind=IM_KEY_DOWN,.key='H',.timestamp_ms=10});
    window.event(&window,&(im_event){.kind=IM_KEY_UP,.key='H',.timestamp_ms=20});
    CHECK(v->hint_open && v->message > 0 && mock_place_calls == 0 && asked == 0);
    CHECK(mock_place.height == 747 && v->growth == 0 && !v->message_shifted);
    CHECK(!draw_size(pre_cw,pre_ch));
    CHECK(!v->resized && v->scroll > 0);
    window.event(&window,&(im_event){.kind=IM_KEY_DOWN,.key=ESCAPE,.timestamp_ms=30});
    window.event(&window,&(im_event){.kind=IM_KEY_UP,.key=ESCAPE,.timestamp_ms=40});
    CHECK(!v->hint_open && !v->message && v->growth == 0 && !v->resized && mock_place.height == 747);
    CHECK(!draw_size(pre_cw,pre_ch));
    CHECK(v->scroll == 0);
    int diff_px = 0, first_diff = -1;
    for (size_t i = 0; i < (size_t)pre_cw*(size_t)pre_ch; i++) {
        if (before[i] != pixels[i]) { if (first_diff < 0) first_diff = (int)i; diff_px++; }
    }
    CASE(!diff_px,diff_px,first_diff >= 0 ? first_diff%pre_cw : -1,first_diff >= 0 ? first_diff/pre_cw : -1,v->scroll);
    im_free(before);
    window.state = NULL;
    return 0;
}

static bool tile_in_vp(const View *vw, int index) {
    im_rect r = tile_box(vw,index,IM_ONE,0);
    im_rect vp = zoom_tile_viewport(vw);
    return r.left >= vp.left && r.top >= vp.top && r.right <= vp.right && r.bottom <= vp.bottom;
}

static int open_corner_set(Shape sh, Level sz, int lvl, int mon_w, int mon_h, float sc) {
    void *dummy = dummy_state;
    int dpi = (int)(sc*96+0.5f);
    int task = (int)(((int64_t)48*dpi+48)/96);
    int count = sz.width*sz.height;
    for (int c = 0; c < 4; c++) {
        reset_mocks();
        scale = sc;
        CHECK(!deal(board_level(EASY),EASY,sh,false,AT_READY));
        v->scale = (im_fixed)(sc*IM_ONE);
        set_single_monitor(mon_w,mon_h);
        if (lvl == HARD) {
            mock_place = (im_window_placement){100,100,450,580,dpi,IM_WINDOW_NORMAL};
            mock_place_active = true;
            placed = true;
            placement_dpi = dpi;
            window.state = dummy;
            CHECK(!pick(KEYS,LEVEL,2));
            CHECK(mock_place_calls > 0 || asked > 0);
            CHECK(v->tile_size < 36);
        } else {
            mock_place = (im_window_placement){100,100,443,594,dpi,IM_WINDOW_NORMAL};
            mock_place_active = true;
            placed = true;
            placement_dpi = dpi;
            CHECK(!pick(KEYS,LEVEL,3));
            CHECK(v->dialog.owner && v->dialog_kind == CUSTOM_BOARD);
            letter('4'); letter('0'); press(TAB);
            letter('2'); letter('4'); press(TAB);
            letter('1'); letter('8'); letter('0'); press(TAB);
            window.state = dummy;
            press(ENTER);
            CHECK(mock_place_calls > 0 || asked > 0);
            CHECK(g->level == CUSTOM && g->board.width == sz.width && g->board.count == count && g->custom.mines == sz.mines && g->board.left == sz.mines);
            CHECK(v->tile_size == 24 && zoom_scrollable(v));
        }
        CHECK(mock_place.left >= 0 && mock_place.top >= 0 &&
              mock_place.left+mock_place.width <= mon_w && mock_place.top+mock_place.height <= mon_h-task);
        CHECK(g->board.state == READY && g->board.width == sz.width && g->board.count == count);
        int idx = c < 2 ? 0 : count-1;
        v->focus = GRID;
        v->keyboard = true;
        if (c < 2) { press(HOME); press(33); }
        else { press(END); press(34); }
        CHECK(v->tile_focus == idx && tile_in_vp(v,idx));
        if (c%2 == 0) {
            press(SPACE);
        } else {
            im_rect t = tile_box(v,idx,v->scale,32);
            int cx = (t.left+t.right)/(2*IM_ONE), cy = (t.top+t.bottom)/(2*IM_ONE);
            window.event(&window,&(im_event){.kind=IM_POINTER_DOWN,.pointer_kind=IM_POINTER_KIND_MOUSE,.mouse_button=IM_MOUSE_BUTTON_PRIMARY,.mouse_buttons=1,.x=cx,.y=cy,.timestamp_ms=10});
            window.event(&window,&(im_event){.kind=IM_POINTER_UP,.pointer_kind=IM_POINTER_KIND_MOUSE,.mouse_button=IM_MOUSE_BUTTON_PRIMARY,.mouse_buttons=0,.x=cx,.y=cy,.timestamp_ms=20});
        }
        CASE(g->cells[idx].open && g->board.state == PLAYING,lvl,mon_w,idx,c);
        window.state = NULL;
    }
    return 0;
}

/* 9b. 8-combination opening matrix: Hard 150% 1920x1080 and 40x24 100% 1280x720. */
static int open_corners_matrix(void) {
    CHECK(!open_corner_set(SQUARE,board_level(HARD),HARD,1920,1080,1.5f));
    CHECK(!open_corner_set(SQUARE,(Level){40,24,180},CUSTOM,1280,720,1.0f));
    return 0;
}

/* 9c. Repeated H skips already-visible highlights and brings the next off-screen one into view in 1 press. */
static int hint_offscreen_cycle(void) {
    for (int si = 0; si < 2; si++) {
        Shape sh = si ? HEXAGON : SQUARE;
        for (int sti = 0; sti < 2; sti++) {
            int st = sti ? HINT_ACTION : HINT_LOOK;
            CHECK(!setup_board(board_level(MEDIUM),MEDIUM,sh,true,600,500,1,false));
            CHECK(zoom_apply(v,IM_ONE*2,IM_FIXED_AUTO,IM_FIXED_AUTO,false));
            im_scroll_pane_scroll_to(&v->board_pane,0,0,IM_SCROLLER_PAST_POINTS,(uint32_t)v->now);
            view_layout(v);
            int last = g->board.count-1;
            CASE(zoom_scrollable(v) && tile_in_vp(v,0) && tile_in_vp(v,1) && !tile_in_vp(v,last),si,sti,0,0);
            v->hint_open = true;
            v->hint_cycle = 0;
            v->hint = (Hint){0};
            v->hint.stage = st;
            if (st == HINT_ACTION) {
                v->hint.action = "Open";
                v->hint.targets = 3;
                v->hint.target[0] = 0;
                v->hint.target[1] = 1;
                v->hint.target[2] = last;
            } else {
                v->hint.clues = 3;
                v->hint.source[0] = 0;
                v->hint.source[1] = 1;
                v->hint.source[2] = last;
            }
            press('H');
            CASE(v->hint_cycle == 2 && tile_in_vp(v,last),si,sti,v->hint_cycle,last);
        }
    }
    return 0;
}

/* 9d. Combined restart, transient zoom/scroll reset, failed save, monitor change, maximised restore, and unfitted clearing. */
static int restart_and_recovery(void) {
    void *dummy = dummy_state;
    Game decoded;
    reset_mocks();
    scale = 1.5f;
    CHECK(!deal(board_level(MEDIUM),MEDIUM,SQUARE,false,AT_PLAYING));
    v->scale = (im_fixed)(1.5f*IM_ONE);
    set_single_monitor(1920,1080);
    mock_place = (im_window_placement){200,120,700,720,144,IM_WINDOW_NORMAL};
    mock_place_active = true;
    placed = true;
    placement_dpi = 144;
    window.state = dummy;
    v->width = 466;
    v->client_height = 440;
    view_layout(v);
    /* Zoom and pan away from origin. */
    CHECK(zoom_apply(v,IM_ONE*2,IM_FIXED_AUTO,IM_FIXED_AUTO,false));
    im_scroll_pane_scroll_to(&v->board_pane,PX(80),PX(60),IM_SCROLLER_PAST_POINTS,(uint32_t)v->now);
    view_layout(v);
    im_fixed ox = 0, oy = 0;
    zoom_content_origin(v,&ox,&oy);
    CHECK(zoom_scale(v) > IM_ONE && (ox < v->wrap_box.left || oy < v->wrap_box.top));
    /* Refused resize marks FIT_ON_RESTORE and persists unfitted=true with DPI and normal bounds. */
    mock_place_refuse = true;
    refuse = true;
    CHECK(!pick(KEYS,LEVEL,2));
    if (v->dialog.owner) press(ENTER);
    CHECK(v->fit == FIT_ON_RESTORE);
    CHECK(window.on_close(&window));
    CHECK(game_decode(&decoded,disk,length) == SAVE_OK);
    CHECK(decoded.placement.unfitted && decoded.placement.dpi == 144);
    CHECK(decoded.placement.left == 200 && decoded.placement.top == 120 && decoded.placement.width == 700 && decoded.placement.height == 720);
    int saved_len = length;
    /* Failed save opens recovery notice and leaves prior valid saved placement intact; retry clears notice. */
    write_status = FILE_WRITE_ERROR;
    int saved_writes = writes;
    v->focus = GRID;
    v->keyboard = true;
    v->tile_focus = 0;
    press('F');
    ms += 900;
    window.tick(&window);
    CHECK(writes > saved_writes && v->unsaved && v->notice != NULL && length == saved_len);
    CHECK(game_decode(&decoded,disk,length) == SAVE_OK && decoded.placement.unfitted && decoded.placement.width == 700);
    write_status = FILE_SAVED;
    v->focus = ACCEPT;
    press(ENTER);
    CHECK(!v->unsaved && !v->notice);
    /* Re-apply non-default zoom and non-zero scroll on the Hard board immediately before close/restart. */
    CHECK(zoom_apply(v,IM_ONE*2,IM_FIXED_AUTO,IM_FIXED_AUTO,false));
    im_scroll_pane_scroll_to(&v->board_pane,PX(80),PX(60),IM_SCROLLER_PAST_POINTS,(uint32_t)v->now);
    view_layout(v);
    CHECK(zoom_scale(v) > IM_ONE &&
          v->board_pane.view.scroller.axis[0].offset > 0 &&
          v->board_pane.view.scroller.axis[1].offset > 0);
    /* Maximise preserves normal outer bounds alongside maximized=true and unfitted=true. */
    mock_place.state = IM_WINDOW_MAXIMIZED;
    mock_place.left = 200; mock_place.top = 120; mock_place.width = 700; mock_place.height = 720; mock_place.dpi = 144;
    CHECK(zoom_scale(v) > IM_ONE &&
          v->board_pane.view.scroller.axis[0].offset > 0 &&
          v->board_pane.view.scroller.axis[1].offset > 0);
    CHECK(window.on_close(&window));
    CHECK(game_decode(&decoded,disk,length) == SAVE_OK);
    CHECK(decoded.placement.maximized && decoded.placement.unfitted);
    CHECK(decoded.placement.left == 200 && decoded.placement.top == 120 && decoded.placement.width == 700 && decoded.placement.height == 720);
    /* Monitor change to 1280x720 at 96 DPI and restart: transient zoom/scroll reset, clamped bounds, FIT_ON_RESTORE kept. */
    set_single_monitor(1280,720);
    mock_place_refuse = false;
    refuse = false;
    mock_place_active = false;
    placed = false;
    window.state = NULL;
    CHECK(!start());
    CHECK(zoom_scale(v) == IM_ONE && !v->board_pane.view.scroller.axis[0].offset && !v->board_pane.view.scroller.axis[1].offset);
    CHECK(v->maximized && v->fit == FIT_ON_RESTORE);
    CHECK(mock_place_active && mock_place.left >= 0 && mock_place.top >= 0 &&
          mock_place.left+mock_place.width <= 1280 && mock_place.top+mock_place.height <= 720-48);
    /* Restore from maximised runs FIT_ON_RESTORE -> FIT_NOW -> fit(), clearing unfitted and maximized in the save. */
    window.state = dummy;
    im_canvas c = {.full_redraw=true,.pixels=pixels,.scale=1,.width=v->width,.height=v->height-32};
    view_paint(&window,&c);
    CHECK(!v->failed && v->away && v->fit == FIT_ON_RESTORE);
    mock_place.state = IM_WINDOW_NORMAL;
    placement_state = IM_WINDOW_NORMAL;
    view_paint(&window,&c);
    CHECK(!v->failed && v->fit == FIT_NOW);
    ms += 900;
    window.tick(&window);
    CHECK(v->fit == FITTED && !v->maximized);
    CHECK(window.on_close(&window));
    CHECK(game_decode(&decoded,disk,length) == SAVE_OK && !decoded.placement.unfitted && !decoded.placement.maximized);
    CHECK(mock_place.left >= 0 && mock_place.top >= 0 &&
          mock_place.left+mock_place.width <= 1280 && mock_place.top+mock_place.height <= 720-48);
    window.state = NULL;
    return 0;
}

static bool save_png(const char *folder, const char *name, const char *theme, const im_canvas *c) {
    im_allocator memory = im_host_allocator(&v->host);
    im_png_alloc alloc = {memory.alloc,memory.free,memory.ctx};
    uint32_t w = (uint32_t)c->width, h = (uint32_t)c->height;
    for (uint32_t i = 0; i < w*h; i++) c->pixels[i] |= 255u<<24;
    im_image img = {w,h,w*4,IM_PIXEL_BGRA8,(uint8_t *)c->pixels,w*h*4};
    uint8_t *png = NULL;
    size_t sz = 0;
    if (im_png_encode(&img,NULL,&alloc,&png,&sz) != IM_IMAGE_OK) return false;
    im_text path = {0}, uniq = {0};
    im_add(&path,folder); im_add(&path,"/"); im_add(&path,name); im_add(&path,"-"); im_add(&path,theme); im_add(&path,".png");
    im_add_number(&uniq,im_thread_id(),1); im_add(&uniq,"."); im_add_number(&uniq,(uint64_t)im_clock_monotonic_ns(),1);
    bool ok = !path.failed && !uniq.failed && im_write(path.data,png,sz,false,uniq.data) == IM_OK;
    im_text_free(&path); im_text_free(&uniq);
    alloc.free(alloc.ctx,png,sz);
    return ok;
}

static int render_state(const char *folder, const char *name, bool light, int w, int h, float sc, Level sz, int lvl, Shape sh, bool max_st, im_fixed zoom_f, bool always_bars) {
    CHECK(!setup_board(sz,lvl,sh,false,w,h,sc,max_st));
    win_look.always_show_scroll_bars = always_bars;
    win_look.transparency_enabled = false;
    win_look.palette.theme = light ? IM_LIGHT : IM_DARK;
    style_update(&v->style,&win_look,light ? FORCE_LIGHT : FORCE_DARK);
    zoom_sync_style(v,&win_look);
    if (zoom_f != IM_ONE) zoom_apply(v,zoom_f,IM_FIXED_AUTO,IM_FIXED_AUTO,false);
    ms += 500;
    v->now = (uint64_t)ms;
    zoom_step(v);
    v->retain = false;
    int pw = (int)(w*sc), ph = (int)((h+32)*sc);
    uint32_t *buf = im_alloc((size_t)pw*(size_t)ph*sizeof(uint32_t));
    CHECK(buf);
    im_canvas c = {.pixels=buf,.width=pw,.height=ph,.scale=sc,.full_redraw=true,.dirty={0,0,pw,ph}};
    bool ok = view_draw(v,&c,true,false,0) && save_png(folder,name,light ? "light" : "dark",&c);
    im_free(buf);
    return ok ? 0 : 1;
}

int im_main(void) {
    int argc = 0;
    char **args = im_args(&argc);
    if (args && argc == 3 && im_equal(args[1],"--render")) {
        const char *out = args[2];
        int rc = 0;
        for (int light = 0; light < 2 && !rc; light++) {
            rc |= render_state(out,"maximised-easy",light,1920,1000,1,board_level(EASY),EASY,SQUARE,true,IM_ONE,false);
            rc |= render_state(out,"large-scrolled",light,1280,680,1,(Level){40,24,180},CUSTOM,SQUARE,false,IM_ONE,true);
            rc |= render_state(out,"zoomed-bars",light,622,658,1,board_level(MEDIUM),MEDIUM,SQUARE,false,IM_ONE*3/2,true);
            rc |= render_state(out,"hard-150",light,1260,680,1.5f,board_level(HARD),HARD,SQUARE,false,IM_ONE,true);
            rc |= render_state(out,"large-150",light,1260,680,1.5f,(Level){40,24,180},CUSTOM,SQUARE,false,IM_ONE,true);
        }
        im_args_free(args);
        return rc;
    }
    if (args) im_args_free(args);
    static const struct { const wchar_t *name; int (*fn)(void); } tests[] = {
        {L"size_table",size_table},{L"zoom_inputs",zoom_inputs},{L"hex_precision",hex_precision},
        {L"scrolling",scrolling},{L"interruptions",interruptions},{L"screen_fit",screen_fit},
        {L"maximised",maximised},{L"oom_and_nested",oom_and_nested},{L"hint_resize_restore",hint_resize_restore},
        {L"open_corners_matrix",open_corners_matrix},{L"hint_offscreen_cycle",hint_offscreen_cycle},
        {L"restart_and_recovery",restart_and_recovery}
    };
    for (size_t i = 0; i < sizeof tests/sizeof *tests; i++) {
        if (tests[i].fn()) {
            CASE(false,(int)i,0,0,0);
            return 1;
        }
    }
    im_print("zoom-tests: OK\n");
    return 0;
}
