#include "zoom.h"
#include "board_view.h"
#include "motion.h"
#include "play.h"
#include "layer.h"
#include <impossible/win_host.h>

enum {
    VK_ADD_KEY = 0x6B,
    VK_SUBTRACT_KEY = 0x6D,
    VK_NUMPAD0_KEY = 0x60,
    VK_OEM_PLUS_KEY = 0xBB,
    VK_OEM_MINUS_KEY = 0xBD,
    TILE_MIN_DIP = 18,
    TILE_MAX_DIP = 108,
    TILE_DEFAULT = 36,
    TILE_FLOOR_SMALL = 28,
    TILE_FLOOR_LARGE = 24,
    TILE_MAX_CEIL = 52,
    WIN_SIDE_MARGIN = 28,
    WIN_TOP_BOTTOM_CHROME = 142, /* BOARD_TOP (134) - title (32) + footer (40) */
    MON_FRAME_W = 16,
    MON_TASKBAR_H = 48,
    MON_FRAME_H = 8,
    BAR_CLEAR = 12,
    BAR_GUTTER = 14, /* ScrollBarSize (12) + 2 * ScrollViewScrollBarsMargin (2) */
    SCROLL_FRAME_MS = 16
};

static im_fixed mul_fixed(im_fixed a, im_fixed b) {
    int64_t p = (int64_t)a*b;
    return (im_fixed)(p >= 0 ? (p+IM_ONE/2)/IM_ONE : (p-IM_ONE/2)/IM_ONE);
}

static im_fixed div_fixed(int64_t a, im_fixed b, im_fixed c) {
    if (c <= 0) return 0;
    int64_t p = a*b;
    return (im_fixed)(p >= 0 ? (p+c/2)/c : (p-c/2)/c);
}

static im_fixed clamp_fixed(int64_t value, im_fixed low, im_fixed high) {
    if (value < low) return low;
    if (value > high) return high;
    return (im_fixed)value;
}

static bool palette_same(const im_palette *a, const im_palette *b) {
    return a->theme == b->theme && memcmp(a->slot,b->slot,sizeof a->slot) == 0;
}

static bool pane_enabled(const View *v) {
    return !v->game.board.paused && !v->notice && !v->dialog.owner && !v->menu.open;
}

static int64_t zoom_anchor_keep(im_fixed offset, im_fixed most) {
    if (offset < 0) return 0;
    if (offset > most) return most;
    return offset;
}

void zoom_board_size(Shape shape, int cols, int rows, int side, im_fixed *out_w, im_fixed *out_h) {
    if (cols < 1) cols = 1;
    if (rows < 1) rows = 1;
    if (side < 1) side = 1;
    im_fixed w, h;
    if (shape == HEXAGON) {
        int pitch = side+2;
        w = PX(cols*pitch+pitch/2+HEX_PAD*2);
        h = PX(HEX_PAD*2+2*rows)+(im_fixed)((int64_t)PX(side)*(866*rows+300)/1000);
    } else {
        int step = side+GAP;
        w = PX(step*cols-GAP+2*PAD);
        h = PX(step*rows-GAP+2*PAD);
    }
    if (out_w) *out_w = w;
    if (out_h) *out_h = h;
}

int zoom_tile_size(Shape shape, int cols, int rows, int room_w, int room_h, bool maximized) {
    int floor_side = cols >= 16 ? TILE_FLOOR_LARGE : TILE_FLOOR_SMALL;
    int ceil_side = maximized ? TILE_MAX_CEIL : TILE_DEFAULT;
    if (room_w <= 0 || room_h <= 0) return maximized ? floor_side : TILE_DEFAULT;
    im_fixed max_w = PX(room_w), max_h = PX(room_h);
    for (int side = ceil_side; side >= floor_side; side--) {
        im_fixed bw, bh;
        zoom_board_size(shape,cols,rows,side,&bw,&bh);
        if (bw <= max_w && bh <= max_h) return side;
    }
    return floor_side;
}

bool zoom_work_area(const im_window *window, const View *v, int *left, int *top, int *right, int *bottom, int *out_dpi) {
    int dpi = 96;
    if (v->scale >= IM_ONE) dpi = (int)(((int64_t)v->scale*96+IM_ONE/2)/IM_ONE);
    if (v->screen_width > 0 && v->screen_height > 0) {
        if (left) *left = 0;
        if (top) *top = 0;
        if (right) *right = (int)(((int64_t)v->screen_width*dpi+48)/96);
        if (bottom) *bottom = (int)(((int64_t)v->screen_height*dpi+48)/96);
        if (out_dpi) *out_dpi = dpi;
        return true;
    }
    if (!window || !window->state) return false;
    im_window_placement p;
    bool have_p = im_window_get_placement(window,&p);
    if (have_p && p.dpi >= 96 && p.dpi <= 480) dpi = p.dpi;
    im_monitor best = {0};
    bool found = false;
    if (have_p) {
        int cx = p.left+p.width/2, cy = p.top+p.height/2;
        im_monitor m;
        for (unsigned i = 0; im_window_monitor(i,&m); i++) {
            if (cx >= m.x && cx < m.x+m.width && cy >= m.y && cy < m.y+m.height) {
                best = m;
                found = true;
                break;
            }
            if (!found) { best = m; found = true; }
        }
    }
    if (!found && !im_window_monitor(0,&best)) return false;
    int px_task = (int)(((int64_t)MON_TASKBAR_H*dpi+48)/96);
    if (left) *left = best.x;
    if (top) *top = best.y;
    if (right) *right = best.x+best.width;
    if (bottom) *bottom = best.y+best.height-px_task;
    if (out_dpi) *out_dpi = dpi;
    return true;
}

void zoom_screen_room(const im_window *window, const View *v, int *out_w, int *out_h) {
    int l, t, r, b, dpi;
    if (!zoom_work_area(window,v,&l,&t,&r,&b,&dpi)) {
        if (out_w) *out_w = 0;
        if (out_h) *out_h = 0;
        return;
    }
    int mw = (int)(((int64_t)(r-l)*96)/dpi);
    int mh = (int)(((int64_t)(b-t)*96)/dpi);
    int min_w = v->game.practice ? 400 : 360;
    int cap_h = v->caption_live ? v->caption_height : 0;
    int usable_w = mw-MON_FRAME_W;
    int usable_h = mh-cap_h-MON_FRAME_H;
    if (usable_w < min_w) usable_w = min_w;
    if (usable_h < 182) usable_h = 182;
    if (out_w) *out_w = usable_w;
    if (out_h) *out_h = usable_h;
}

void zoom_init(View *v) {
    if (v->pane_ready) return;
    im_scroll_pane_init(&v->board_pane,&v->style.palette);
    v->board_pane.view.centred = true;
    v->board_pane.view.scroller.zoom_enabled = true;
    v->board_pane.view.scroller.rails = false;
    v->board_pane.view.bar_visibility[0] = IM_SCROLL_BAR_AUTO;
    v->board_pane.view.bar_visibility[1] = IM_SCROLL_BAR_AUTO;
    v->pane_ready = true;
    v->pane_palette_set = false;
    v->tile_size = TILE_DEFAULT;
    zoom_update_limits(v);
}

void zoom_destroy(View *v) {
    if (!v->pane_ready) return;
    im_scroll_pane_destroy(&v->board_pane);
    v->pane_ready = false;
}

void zoom_rebind_copy(View *copy) {
    if (!copy->pane_ready) return;
    for (int i = 0; i < 2; i++) copy->board_pane.bars[i].ctx = &copy->board_pane;
    copy->board_pane.ended = NULL;
    copy->board_pane.view.ended = NULL;
    for (int i = 0; i < 2; i++) copy->board_pane.bars[i].ended = NULL;
}

int zoom_base_side(const View *v) {
    return v->tile_size >= 1 ? v->tile_size : TILE_DEFAULT;
}

im_fixed zoom_scale(const View *v) {
    if (!v->pane_ready) return IM_ONE;
    im_fixed z = v->board_pane.view.scroller.zoom;
    return z > 0 ? z : IM_ONE;
}

void zoom_update_limits(View *v) {
    if (!v->pane_ready) return;
    int base = zoom_base_side(v);
    im_scroller *s = &v->board_pane.view.scroller;
    im_fixed min_z = div_fixed(TILE_MIN_DIP,IM_ONE,base);
    im_fixed max_z = div_fixed(TILE_MAX_DIP,IM_ONE,base);
    if (min_z > IM_ONE) min_z = IM_ONE;
    if (max_z < IM_ONE) max_z = IM_ONE;
    s->min_zoom = min_z;
    s->max_zoom = max_z;
    s->zoom = clamp_fixed(s->zoom,min_z,max_z);
}

void zoom_reset(View *v, bool reset_zoom) {
    if (!v->pane_ready) zoom_init(v);
    im_scroller *s = &v->board_pane.view.scroller;
    im_scroller_stop(s);
    if (reset_zoom) {
        s->zoom = IM_ONE;
        s->zooming = false;
    }
    s->axis[0].offset = s->axis[1].offset = 0;
    s->axis[0].wheel_rest = s->axis[1].wheel_rest = 0;
    v->pan_dragging = false;
    v->hint_cycle = 0;
    im_gesture_init(&v->board_pane.view.gesture,0u);
    im_scroll_pane_scroll_to(&v->board_pane,0,0,IM_SCROLLER_PAST_POINTS,(uint32_t)v->now);
}

void zoom_cancel(View *v) {
    if (!v->pane_ready) return;
    im_scroller_stop(&v->board_pane.view.scroller);
    for (int i = 0; i < 2; i++) {
        im_scroll_bar *bar = &v->board_pane.bars[i];
        if (bar->pressed != IM_SCROLL_BAR_NOTHING) {
            im_input_event cancel = {.kind=IM_INPUT_POINTER_CANCEL,.device=bar->pressed_touch ? IM_DEVICE_TOUCH : IM_DEVICE_MOUSE,
                                     .pointer_id=bar->pointer,.dev_x=0,.dev_y=0,.timestamp_ms=(uint32_t)v->now};
            (void)im_scroll_bar_on_event(bar,&cancel,v->board_pane.scale,(uint32_t)v->now);
        }
        bar->pressed = IM_SCROLL_BAR_NOTHING;
        bar->hot = IM_SCROLL_BAR_NOTHING;
        bar->over = false;
        bar->pressed_touch = false;
    }
    im_scroll_view_drag_bar(&v->board_pane.view,false,(uint32_t)v->now);
    v->pan_dragging = false;
    im_gesture_init(&v->board_pane.view.gesture,0u);
}

void zoom_sync_style(View *v, const im_appearance *system) {
    if (!v->pane_ready || !system) return;
    bool pal_changed = !v->pane_palette_set || !palette_same(&v->pane_palette,&v->style.palette);
    bool red_changed = !v->pane_palette_set || v->pane_reduced_motion != system->reduced_animation;
    bool bar_changed = !v->pane_palette_set || v->pane_always_bars != system->always_show_scroll_bars;
    if (!pal_changed && !red_changed && !bar_changed) return;
    im_appearance look = *system;
    look.palette = v->style.palette;
    uint32_t at = !v->pane_palette_set ? 0u : (uint32_t)v->now;
    im_scroll_pane_set_appearance(&v->board_pane,&look,at);
    v->pane_palette = v->style.palette;
    v->pane_reduced_motion = system->reduced_animation;
    v->pane_always_bars = system->always_show_scroll_bars;
    v->pane_palette_set = true;
}

static bool has_client_bounds(const View *v) {
    return v->client_height > 0 && v->width > 0;
}

static int avail_board_height(const View *v) {
    int h = v->client_height-WIN_TOP_BOTTOM_CHROME;
    return h < 40 ? 40 : h;
}

void zoom_preserve_anchor(View *v, int anchor_tile, im_fixed before_x, im_fixed before_y) {
    if (!v->pane_ready || anchor_tile < 0 || anchor_tile >= v->game.board.count) return;
    if (!im_scroller_max(&v->board_pane.view.scroller,0) && !im_scroller_max(&v->board_pane.view.scroller,1)) return;
    im_rect after = tile_box(v,anchor_tile,IM_ONE,0);
    im_fixed dx = (after.left+after.right)/2-before_x;
    im_fixed dy = (after.top+after.bottom)/2-before_y;
    im_scroller *s = &v->board_pane.view.scroller;
    im_fixed nx = clamp_fixed((int64_t)s->axis[0].offset+dx,0,im_scroller_max(s,0));
    im_fixed ny = clamp_fixed((int64_t)s->axis[1].offset+dy,0,im_scroller_max(s,1));
    im_scroll_pane_scroll_to(&v->board_pane,nx,ny,IM_SCROLLER_PAST_POINTS,(uint32_t)v->now);
}

void zoom_layout(View *v) {
    if (!v->pane_ready) zoom_init(v);
    Board *b = &v->game.board;
    int cols = b->width, rows = cols ? b->count/cols : 1;
    int base = zoom_base_side(v);
    im_fixed bw, bh;
    zoom_board_size(b->shape,cols,rows,base,&bw,&bh);
    v->board_width = bw;
    v->board_height = bh;
    zoom_update_limits(v);
    im_fixed z = zoom_scale(v);
    im_fixed zw = mul_fixed(bw,z), zh = mul_fixed(bh,z);
    im_fixed wrap_w = zw, wrap_h = zh;
    im_fixed wrap_x = (PX(v->width)-wrap_w)/2;
    im_fixed wrap_y = PX(BOARD_TOP);
    bool clamp = false;
    bool over_x = false, over_y = false;
    if (has_client_bounds(v)) {
        int room_w = v->width-WIN_SIDE_MARGIN;
        int room_h = avail_board_height(v);
        if (room_w < 40) room_w = 40;
        bool zoomed = z != IM_ONE;
        bool shrunk = base < TILE_DEFAULT;
        bool wide_over = zw > PX(room_w+2);
        bool tall_over = zh > PX(room_h+2);
        clamp = v->maximized || zoomed || shrunk || wide_over || (tall_over && !v->message && v->client_height >= 360);
        if (clamp) {
            int max_h_room = room_h;
            /* When a message is open inside a clamped window and would push the
               footer off-screen, reserve message height so controls stay reachable. */
            if (v->message) {
                max_h_room = room_h-v->message;
                if (max_h_room < 40) max_h_room = 40;
            }
            if (wrap_w > PX(room_w)) wrap_w = PX(room_w);
            if (wrap_h > PX(max_h_room)) wrap_h = PX(max_h_room);
            over_x = zw > wrap_w;
            over_y = zh > wrap_h;
            for (int pass = 0; pass < 2; pass++) {
                if (over_y) {
                    wrap_w = zw+PX(BAR_GUTTER) <= PX(room_w) ? zw+PX(BAR_GUTTER) : PX(room_w);
                }
                if (over_x) {
                    wrap_h = zh+PX(BAR_GUTTER) <= PX(max_h_room) ? zh+PX(BAR_GUTTER) : PX(max_h_room);
                }
                over_x = zw > wrap_w-(over_y ? PX(BAR_GUTTER) : 0);
                over_y = zh > wrap_h-(over_x ? PX(BAR_GUTTER) : 0);
            }
            wrap_x = (PX(v->width)-wrap_w)/2;
            if (v->maximized) {
                im_fixed slack = PX(room_h)-wrap_h;
                wrap_y = PX(BOARD_TOP)+(slack > 0 ? slack/2 : 0);
                if (v->message && wrap_y+wrap_h+PX(v->message) > PX(BOARD_TOP+room_h)) {
                    wrap_y = PX(BOARD_TOP+room_h-v->message)-wrap_h;
                    if (wrap_y < PX(BOARD_TOP)) wrap_y = PX(BOARD_TOP);
                }
            }
        }
    }
    v->wrap_box = (im_rect){wrap_x,wrap_y,wrap_x+wrap_w,wrap_y+wrap_h};
    v->board_pane.view.padding[0] = 0;
    v->board_pane.view.padding[1] = 0;
    v->board_pane.view.padding[2] = over_y ? PX(BAR_GUTTER) : 0;
    v->board_pane.view.padding[3] = over_x ? PX(BAR_GUTTER) : 0;
    v->pane_view_w = v->width;
    v->pane_board_w = bw;
    v->pane_board_h = bh;
    im_rect client_bounds = {wrap_x,wrap_y-PX(32+v->scroll),wrap_x+wrap_w,wrap_y+wrap_h-PX(32+v->scroll)};
    if (!v->under_pass) im_scroll_pane_set_enabled(&v->board_pane,pane_enabled(v),(uint32_t)v->now);
    im_scroll_pane_layout(&v->board_pane,client_bounds,clamp ? bw : wrap_w,clamp ? bh : wrap_h,v->scale >= IM_ONE ? v->scale : IM_ONE,(uint32_t)v->now);
}

void zoom_content_origin(const View *v, im_fixed *out_x, im_fixed *out_y) {
    if (!v->pane_ready || v->pane_view_w != v->width || v->pane_board_w != v->board_width || v->pane_board_h != v->board_height) {
        if (out_x) *out_x = (PX(v->width)-v->board_width)/2;
        if (out_y) *out_y = PX(BOARD_TOP);
        return;
    }
    im_fixed ox = 0, oy = 0;
    im_scroll_view_origin(&v->board_pane.view,&ox,&oy);
    if (out_x) *out_x = ox;
    if (out_y) *out_y = v->wrap_box.top+(oy-v->board_pane.view.bounds.top);
}

im_rect zoom_tile_viewport(const View *v) {
    im_rect vp = v->wrap_box;
    if (v->pane_ready) {
        vp.right -= v->board_pane.view.padding[2];
        vp.bottom -= v->board_pane.view.padding[3];
    }
    if (vp.right < vp.left) vp.right = vp.left;
    if (vp.bottom < vp.top) vp.bottom = vp.top;
    return vp;
}

static im_fixed scale_px(im_fixed dip, im_fixed scale);

bool zoom_point_in_tiles(const View *v, im_fixed cx, im_fixed cy) {
    im_rect vp = zoom_tile_viewport(v);
    if (!v->pane_ready || vp.right <= vp.left || vp.bottom <= vp.top) return true;
    im_fixed scale = v->scale >= IM_ONE ? v->scale : IM_ONE;
    im_fixed wl = scale_px(vp.left,scale)-PX(v->left);
    im_fixed wt = scale_px(vp.top-PX(32),scale)-PX(v->top);
    im_fixed wr = scale_px(vp.right,scale)-PX(v->left);
    im_fixed wb = scale_px(vp.bottom-PX(32),scale)-PX(v->top);
    if (!zoom_scrollable(v)) return cx >= wl && cx < wr && cy >= wt && cy < wb;
    bool has_v = v->board_pane.view.padding[2] > 0;
    bool has_h = v->board_pane.view.padding[3] > 0;
    im_fixed cl = wl+scale, ct = wt+scale;
    im_fixed cr = has_v ? wr : wr-scale, cb = has_h ? wb : wb-scale;
    if (cx < cl || cx >= cr || cy < ct || cy >= cb) return false;
    im_fixed rad = 7*scale;
    int64_t r2 = (int64_t)rad*rad;
    if (cx < cl+rad && cy < ct+rad) {
        int64_t dx = (int64_t)(cl+rad)-cx, dy = (int64_t)(ct+rad)-cy;
        if (dx*dx+dy*dy > r2) return false;
    }
    if (!has_v && cx > cr-rad && cy < ct+rad) {
        int64_t dx = (int64_t)cx-(cr-rad), dy = (int64_t)(ct+rad)-cy;
        if (dx*dx+dy*dy > r2) return false;
    }
    if (!has_v && !has_h && cx > cr-rad && cy > cb-rad) {
        int64_t dx = (int64_t)cx-(cr-rad), dy = (int64_t)cy-(cb-rad);
        if (dx*dx+dy*dy > r2) return false;
    }
    if (!has_h && cx < cl+rad && cy > cb-rad) {
        int64_t dx = (int64_t)(cl+rad)-cx, dy = (int64_t)cy-(cb-rad);
        if (dx*dx+dy*dy > r2) return false;
    }
    return true;
}

bool zoom_scrollable(const View *v) {
    if (!v->pane_ready) return false;
    return im_scroller_max(&v->board_pane.view.scroller,0) > 0 ||
           im_scroller_max(&v->board_pane.view.scroller,1) > 0;
}

bool zoom_has_bars(const View *v) {
    if (!v->pane_ready) return false;
    return zoom_scrollable(v) && im_scroll_view_indicator(&v->board_pane.view,(uint32_t)v->now) != IM_SCROLL_INDICATOR_NONE;
}

bool zoom_bar_held(const View *v) {
    if (!v->pane_ready) return false;
    return v->board_pane.bars[0].pressed != IM_SCROLL_BAR_NOTHING ||
           v->board_pane.bars[1].pressed != IM_SCROLL_BAR_NOTHING;
}

static bool rect_overlaps_dip(im_dirty_rect part, im_rect r, im_fixed scale, int title) {
    int64_t l = (((int64_t)r.left*scale)/IM_ONE)>>16;
    int64_t t = (((int64_t)(r.top+PX(32-title))*scale)/IM_ONE)>>16;
    int64_t rt = (((int64_t)r.right*scale)/IM_ONE+IM_ONE-1)>>16;
    int64_t bt = (((int64_t)(r.bottom+PX(32-title))*scale)/IM_ONE+IM_ONE-1)>>16;
    return part.left < rt && part.right > l && part.top < bt && part.bottom > t;
}

bool zoom_bar_hits(const View *v, im_dirty_rect part, int title) {
    if (!zoom_has_bars(v)) return false;
    for (int i = 0; i < 2; i++) {
        im_rect b = v->board_pane.bars[i].bounds;
        if (b.right <= b.left || b.bottom <= b.top) continue;
        if (rect_overlaps_dip(part,b,v->scale,title)) return true;
    }
    return false;
}

static uint64_t mix64(uint64_t h, uint64_t val) {
    return (h^val)*1099511628211u;
}

uint64_t zoom_pane_mark(const View *v) {
    if (!v->pane_ready || !zoom_scrollable(v)) return 0;
    uint32_t now = (uint32_t)v->now;
    const im_scroll_view *sv = &v->board_pane.view;
    uint64_t h = 14695981039346656037u;
    h = mix64(h,(uint64_t)im_scroll_view_indicator(sv,now));
    for (int i = 0; i < 2; i++) {
        const im_scroll_bar *bar = &v->board_pane.bars[i];
        im_rect thumb = {0};
        (void)im_scroll_bar_thumb_ink(bar,now,&thumb);
        h = mix64(h,(uint64_t)bar->bounds.left);
        h = mix64(h,(uint64_t)bar->bounds.top);
        h = mix64(h,(uint64_t)bar->bounds.right);
        h = mix64(h,(uint64_t)bar->bounds.bottom);
        h = mix64(h,(uint64_t)bar->value);
        h = mix64(h,(uint64_t)bar->mode);
        h = mix64(h,(uint64_t)bar->hot);
        h = mix64(h,(uint64_t)bar->pressed);
        h = mix64(h,(uint64_t)thumb.left);
        h = mix64(h,(uint64_t)thumb.top);
        h = mix64(h,(uint64_t)thumb.right);
        h = mix64(h,(uint64_t)thumb.bottom);
    }
    return h;
}

static bool scroller_moving(const im_scroll_pane *p, uint32_t now) {
    const im_scroller *s = &p->view.scroller;
    if (s->zooming) return true;
    for (int i = 0; i < 2; i++) {
        if (s->axis[i].motion != IM_SCROLLER_REST) return true;
        if (p->bars[i].pressed != IM_SCROLL_BAR_NOTHING && p->bars[i].pressed != IM_SCROLL_BAR_THUMB) return true;
        if (im_engine_states_is_animating(&p->bars[i].sm,now)) return true;
    }
    return im_engine_states_is_animating(&p->view.sm,now);
}

uint32_t zoom_next_delay(const View *v) {
    if (!v->pane_ready || (!zoom_scrollable(v) && !v->board_pane.view.scroller.zooming)) return 0;
    uint32_t now = (uint32_t)v->now;
    if (scroller_moving(&v->board_pane,now)) return SCROLL_FRAME_MS;
    if (v->board_pane.view.hiding) {
        uint32_t waited = now-v->board_pane.view.hide_ms;
        if (waited >= IM_SCROLL_VIEW_HIDE_MS) return 1;
        return IM_SCROLL_VIEW_HIDE_MS-waited;
    }
    return 0;
}

bool zoom_step(View *v) {
    if (!v->pane_ready) return false;
    im_scroll_indicator before = im_scroll_view_indicator(&v->board_pane.view,(uint32_t)v->now);
    bool busy = im_scroll_pane_step(&v->board_pane,(uint32_t)v->now);
    if (busy || im_scroll_view_indicator(&v->board_pane.view,(uint32_t)v->now) != before) view_layout(v);
    return busy;
}

static im_fixed scale_px(im_fixed dip, im_fixed scale) {
    return (im_fixed)(((int64_t)dip*scale+IM_ONE/2)>>16);
}

static uint32_t fade_argb(uint32_t argb, im_fixed opacity) {
    im_fixed op = clamp_fixed(opacity,0,IM_ONE);
    uint32_t alpha = (uint32_t)(((int64_t)(argb>>24)*op+IM_ONE/2)>>16);
    return (argb<<8>>8) | (alpha<<24);
}

static bool draw_board_bar(const View *v, const im_scroll_bar *bar, im_surface *s, im_allocator alloc, uint32_t now) {
    if (v->style.palette.theme == IM_CONTRAST) return im_scroll_bar_draw(bar,s,alloc,now);
    im_palette p;
    if (!im_engine_states_palette(&bar->sm,&p)) return false;
    im_fixed all = im_engine_states_sample_fixed(&bar->sm,"Root","Opacity",now,IM_ONE);
    bool mouse = bar->always_show || bar->mode == IM_SCROLL_BAR_MOUSE_INDICATOR;
    if (!mouse) {
        im_rect lr;
        if (im_scroll_bar_line_rect(bar,&lr)) {
            const char *line_name = bar->horizontal ? "HorizontalPanningRoot" : "VerticalPanningRoot";
            im_fixed o = im_engine_states_sample_fixed(&bar->sm,line_name,"Opacity",now,0);
            im_fixed op = (im_fixed)((int64_t)o*all/IM_ONE);
            enum im_brush_id id = bar->is_enabled ? IM_BRUSH_ScrollBarPanningThumbBackground :
                                                    IM_BRUSH_ScrollBarPanningThumbBackgroundDisabled;
            uint32_t ink = fade_argb(im_brush_over(&p,id,0,IM_ONE,IM_ONE),op);
            if (ink>>24) {
                im_rect pr = {scale_px(lr.left,s->scale),scale_px(lr.top,s->scale),
                              scale_px(lr.right,s->scale),scale_px(lr.bottom,s->scale)};
                im_fill_argb(s,pr,(im_radii){0},ink);
            }
        }
        return true;
    }
    /* Keep track transparent in dark/light themes so gutters and corner read as one L-shaped MS_base surface. */
    bool ok = true;
    for (int more = 0; more < 2; more++) {
        im_scroll_bar_part part = more ? IM_SCROLL_BAR_SMALL_INCREASE : IM_SCROLL_BAR_SMALL_DECREASE;
        const char *part_name = bar->horizontal ? (more ? "HorizontalSmallIncrease" : "HorizontalSmallDecrease") :
                                                  (more ? "VerticalSmallIncrease" : "VerticalSmallDecrease");
        im_rect ar;
        if (!im_scroll_bar_part_rect(bar,part,&ar)) continue;
        im_fixed o = im_engine_states_sample_fixed(&bar->sm,part_name,"Opacity",now,0);
        im_fixed op = (im_fixed)((int64_t)o*all/IM_ONE);
        if (op <= 0) continue;
        enum im_brush_id brush = !bar->is_enabled ? IM_BRUSH_ScrollBarButtonArrowForegroundDisabled :
            (bar->pressed == part && bar->hot == part) ? IM_BRUSH_ScrollBarButtonArrowForegroundPressed :
            bar->hot == part ? IM_BRUSH_ScrollBarButtonArrowForegroundPointerOver :
            IM_BRUSH_ScrollBarPanningThumbBackground;
        uint32_t ink = fade_argb(im_brush_over(&p,brush,0,IM_ONE,IM_ONE),op);
        if (!(ink>>24)) continue;
        im_icon_id icon = bar->horizontal ? (more ? IM_ICON_CARET_RIGHT_SOLID_8 : IM_ICON_CARET_LEFT_SOLID_8) :
                                            (more ? IM_ICON_CARET_DOWN_SOLID_8 : IM_ICON_CARET_UP_SOLID_8);
        im_fixed cx = (ar.left+ar.right)/2, cy = (ar.top+ar.bottom)/2, half = 8*IM_ONE;
        im_rect pr = {scale_px(cx-half,s->scale),scale_px(cy-half,s->scale),
                      scale_px(cx+half,s->scale),scale_px(cy+half,s->scale)};
        im_surface dev = *s;
        dev.scale = IM_ONE;
        ok = im_icon_draw_grid(&dev,alloc,icon,IM_ICON_REGULAR,IM_ICON_GRID_20,pr,ink,ink,false) && ok;
    }
    im_rect tr;
    if (bar->is_enabled && im_scroll_bar_thumb_ink(bar,now,&tr)) {
        const char *thumb_name = bar->horizontal ? "HorizontalThumb" : "VerticalThumb";
        im_fixed o = im_engine_states_sample_fixed(&bar->sm,thumb_name,"Opacity",now,0);
        im_fixed op = (im_fixed)((int64_t)o*all/IM_ONE);
        uint32_t ink = im_engine_states_sample_color(&bar->sm,thumb_name,"Background",now,
                                                     im_brush_over(&p,IM_BRUSH_ScrollBarPanningThumbBackground,0,IM_ONE,IM_ONE));
        uint32_t col = fade_argb(ink,op);
        if (col>>24) {
            im_rect pr = {scale_px(tr.left,s->scale),scale_px(tr.top,s->scale),
                          scale_px(tr.right,s->scale),scale_px(tr.bottom,s->scale)};
            im_fixed pw = pr.right-pr.left, ph = pr.bottom-pr.top, rad = (pw < ph ? pw : ph)/2;
            im_fill_argb(s,pr,(im_radii){rad,rad,rad,rad},col);
        }
    }
    return ok;
}

bool zoom_draw_board(View *v, im_surface *s, const Element *wrap, int title, bool active) {
    im_fixed scale = s->scale;
    im_rect r = view_placed(v,wrap,scale,title);
    im_radii radii = {8*scale,8*scale,8*scale,8*scale};
    im_fill_argb(s,r,radii,v->style.colour[MS_base]);
    if (v->game.board.paused) {
        im_stroke_argb(s,r,radii,scale,v->style.colour[MS_line]);
        return true;
    }
    bool need_clip = zoom_scrollable(v);
    bool ok = true;
    if (need_clip) {
        bool has_v = v->board_pane.view.padding[2] > 0;
        bool has_h = v->board_pane.view.padding[3] > 0;
        im_rect vp = zoom_tile_viewport(v);
        im_fixed vp_r = (im_fixed)(((int64_t)vp.right*scale+IM_ONE/2)>>16)-PX(v->left);
        im_fixed vp_b = (im_fixed)(((int64_t)(vp.bottom-PX(title))*scale+IM_ONE/2)>>16)-PX(v->top);
        im_rect clip_r = {r.left+scale,r.top+scale,has_v ? vp_r : r.right-scale,has_h ? vp_b : r.bottom-scale};
        im_fixed cr = 7*scale;
        im_radii clip_radii = {cr,has_v ? 0 : cr,(has_v || has_h) ? 0 : cr,has_h ? 0 : cr};
        im_layer_ctx clips;
        bool own = !s->layers;
        if (own && !im_layer_init(&clips,s,im_host_allocator(&v->host),0)) return false;
        bool clipped = im_layer_push_clip_rounded(s->layers,clip_r,clip_radii);
        if (!clipped) {
            if (own) im_layer_destroy(&clips);
            return false;
        }
        ok = board_draw(v,s,title,active);
        im_layer_pop_clip(s->layers);
        if (own) im_layer_destroy(&clips);
    } else {
        ok = board_draw(v,s,title,active);
    }
    im_stroke_argb(s,r,radii,scale,v->style.colour[MS_line]);
    if (ok && zoom_has_bars(v) && !v->partial) {
        im_allocator alloc = im_host_allocator(&v->host);
        uint32_t now = (uint32_t)v->now;
        im_fixed shift = PX(32-title);
        for (int i = 0; i < 2; i++) {
            im_scroll_bar copy = v->board_pane.bars[i];
            if (copy.bounds.right <= copy.bounds.left || copy.bounds.bottom <= copy.bounds.top) continue;
            copy.peer_tree = NULL;
            copy.peer_id = IM_PEER_NONE;
            copy.ended = NULL;
            copy.bounds.top += shift;
            copy.bounds.bottom += shift;
            ok = draw_board_bar(v,&copy,s,alloc,now) && ok;
        }
    }
    return ok;
}

static bool can_zoom_or_pan(const View *v) {
    return !v->game.board.paused && !v->notice && !v->dialog.owner && !v->menu.open;
}

static void abort_pending_play(View *v) {
    play_cancel(v);
    v->held = v->pressed = NO_CONTROL;
    v->tile_held = -1;
}

static im_fixed client_dip(const View *v, int dev_px) {
    im_fixed scale = v->scale >= IM_ONE ? v->scale : IM_ONE;
    return div_fixed(PX(dev_px),IM_ONE,scale);
}

static bool zoom_apply_ex(View *v, im_fixed new_zoom, im_fixed anchor_page_x, im_fixed anchor_page_y, bool animate, bool allow_snap) {
    (void)animate;
    if (!v->pane_ready || !can_zoom_or_pan(v)) return false;
    zoom_update_limits(v);
    im_scroller *s = &v->board_pane.view.scroller;
    im_fixed old_zoom = s->zoom > 0 ? s->zoom : IM_ONE;
    im_fixed target = clamp_fixed(new_zoom,s->min_zoom,s->max_zoom);
    /* Snap discrete steps approaching 1.0x within 3% so repeated zoom in/out returns cleanly to fitted view. */
    bool toward_one = (old_zoom > IM_ONE && target < old_zoom) || (old_zoom < IM_ONE && target > old_zoom);
    if (allow_snap && toward_one && target != IM_ONE && target > IM_ONE-IM_ONE*3/100 && target < IM_ONE+IM_ONE*3/100) target = IM_ONE;
    if (target == old_zoom && !s->zooming) return false;
    abort_pending_play(v);
    im_scroller_stop(s);

    im_fixed old_ox = 0, old_oy = 0;
    zoom_content_origin(v,&old_ox,&old_oy);
    im_fixed ax = anchor_page_x, ay = anchor_page_y;
    if (ax == IM_FIXED_AUTO || ay == IM_FIXED_AUTO) {
        if (v->keyboard && v->focus == GRID && v->tile_focus >= 0 && v->tile_focus < v->game.board.count) {
            im_rect tr = tile_box(v,v->tile_focus,IM_ONE,0);
            ax = (tr.left+tr.right)/2;
            ay = (tr.top+tr.bottom)/2;
        } else if (v->pointer_in_board) {
            ax = client_dip(v,v->pointer_x);
            ay = client_dip(v,v->pointer_y)+PX(32+v->scroll);
        } else {
            ax = (v->wrap_box.left+v->wrap_box.right)/2;
            ay = (v->wrap_box.top+v->wrap_box.bottom)/2;
        }
    }
    /* Compute the exact unzoomed content coordinate under the anchor point. */
    im_fixed u = div_fixed((int64_t)ax-old_ox,IM_ONE,old_zoom);
    im_fixed w = div_fixed((int64_t)ay-old_oy,IM_ONE,old_zoom);

    s->zoom = target;
    view_layout(v);

    /* Place anchor directly at the same viewport-relative point on overflowing axes. */
    im_fixed vp_x = ax-v->wrap_box.left;
    im_fixed vp_y = ay-v->wrap_box.top;
    im_fixed most_x = im_scroller_max(s,0);
    im_fixed most_y = im_scroller_max(s,1);
    im_fixed want_x = mul_fixed(u,target)-vp_x;
    im_fixed want_y = mul_fixed(w,target)-vp_y;
    im_fixed off_x = most_x > 0 ? (im_fixed)zoom_anchor_keep(want_x,most_x) : 0;
    im_fixed off_y = most_y > 0 ? (im_fixed)zoom_anchor_keep(want_y,most_y) : 0;
    im_scroll_pane_scroll_to(&v->board_pane,off_x,off_y,IM_SCROLLER_PAST_POINTS,(uint32_t)v->now);
    view_layout(v);
    return true;
}

bool zoom_apply(View *v, im_fixed new_zoom, im_fixed anchor_page_x, im_fixed anchor_page_y, bool animate) {
    return zoom_apply_ex(v,new_zoom,anchor_page_x,anchor_page_y,animate,true);
}

static bool point_in_wrap(const View *v, int dev_x, int dev_y) {
    im_rect r = view_bounds(&(Element){.x=v->wrap_box.left,.y=v->wrap_box.top,
        .width=v->wrap_box.right-v->wrap_box.left,.height=v->wrap_box.bottom-v->wrap_box.top},v->scale,32+v->scroll);
    return PX(dev_x) >= r.left && PX(dev_x) < r.right && PX(dev_y) >= r.top && PX(dev_y) < r.bottom;
}

static bool is_zoom_in_key(const im_event *e) {
    if (e->key == VK_ADD_KEY) return e->mods == IM_MOD_CTRL;
    return e->key == VK_OEM_PLUS_KEY && (e->mods == IM_MOD_CTRL || e->mods == (IM_MOD_CTRL|IM_MOD_SHIFT));
}

static bool is_zoom_out_key(const im_event *e) {
    if (e->key == VK_SUBTRACT_KEY) return e->mods == IM_MOD_CTRL;
    return e->key == VK_OEM_MINUS_KEY && e->mods == IM_MOD_CTRL;
}

static bool is_zoom_reset_key(const im_event *e) {
    return (e->key == '0' || e->key == VK_NUMPAD0_KEY) && e->mods == IM_MOD_CTRL;
}

bool zoom_key(View *v, const im_event *event) {
    if (event->kind != IM_KEY_DOWN || !can_zoom_or_pan(v)) return false;
    im_fixed cur = zoom_scale(v);
    bool changed = false;
    if (is_zoom_in_key(event)) {
        changed = zoom_apply(v,div_fixed(cur,5,4),IM_FIXED_AUTO,IM_FIXED_AUTO,false);
        if (changed && v->keyboard && v->focus == GRID) zoom_reveal_tile(v,v->tile_focus,false);
        return true;
    }
    if (is_zoom_out_key(event)) {
        changed = zoom_apply(v,div_fixed(cur,4,5),IM_FIXED_AUTO,IM_FIXED_AUTO,false);
        if (changed && v->keyboard && v->focus == GRID) zoom_reveal_tile(v,v->tile_focus,false);
        return true;
    }
    if (is_zoom_reset_key(event)) {
        abort_pending_play(v);
        zoom_apply(v,IM_ONE,IM_FIXED_AUTO,IM_FIXED_AUTO,false);
        if (v->keyboard && v->focus == GRID) zoom_reveal_tile(v,v->tile_focus,false);
        return true;
    }
    return false;
}

bool zoom_wheel(View *v, const im_event *event) {
    if (event->kind != IM_POINTER_WHEEL || !can_zoom_or_pan(v) || !v->pane_ready) return false;
    if (!point_in_wrap(v,event->x,event->y)) return false;
    v->pointer_in_board = true;
    v->pointer_x = event->x;
    v->pointer_y = event->y;
    if (event->mods & IM_MOD_CTRL) {
        if (!event->dy) return true;
        int64_t step = (int64_t)event->dy*IM_ONE/1200; /* 10% per 120-unit notch */
        im_fixed cur = zoom_scale(v);
        im_fixed next = step >= 0 ? mul_fixed(cur,(im_fixed)(IM_ONE+step)) : div_fixed(cur,IM_ONE,(im_fixed)(IM_ONE-step));
        (void)zoom_apply(v,next,client_dip(v,event->x),client_dip(v,event->y)+PX(32+v->scroll),false);
        return true;
    }
    if (!zoom_scrollable(v)) return false;
    abort_pending_play(v);
    int32_t dx = event->dx, dy = event->dy;
    if ((event->mods & IM_MOD_SHIFT) && !dx && dy) {
        dx = dy;
        dy = 0;
    }
    im_input_event in = {
        .kind=IM_INPUT_POINTER_WHEEL,.device=IM_DEVICE_MOUSE,.pointer_id=event->pointer_id,
        .dev_x=PX(event->x),.dev_y=PX(event->y),.wheel_dx=dx,.wheel_dy=dy,
        .wheel_is_precise=event->wheel_is_precise,.timestamp_ms=(uint32_t)v->now
    };
    bool used = im_scroll_pane_on_event(&v->board_pane,&in);
    view_layout(v);
    return used;
}

static bool to_pane_input(const View *v, const im_event *event, im_input_event *out) {
    *out = (im_input_event){0};
    out->device = event->pointer_kind == IM_POINTER_KIND_TOUCH ? IM_DEVICE_TOUCH :
                  event->pointer_kind == IM_POINTER_KIND_PEN ? IM_DEVICE_PEN : IM_DEVICE_MOUSE;
    out->pointer_id = event->pointer_id;
    out->dev_x = PX(event->x);
    out->dev_y = PX(event->y);
    out->timestamp_ms = event->timestamp_ms ? event->timestamp_ms : (uint32_t)v->now;
    switch (event->kind) {
    case IM_POINTER_MOVE: case IM_TOUCH_MOVE: out->kind = IM_INPUT_POINTER_MOVE; return true;
    case IM_POINTER_DOWN: case IM_TOUCH_DOWN: out->kind = IM_INPUT_POINTER_DOWN; return true;
    case IM_POINTER_UP: case IM_TOUCH_UP: out->kind = IM_INPUT_POINTER_UP; return true;
    case IM_POINTER_CANCEL: case IM_TOUCH_CANCEL: out->kind = IM_INPUT_POINTER_CANCEL; return true;
    case IM_POINTER_LEAVE: out->kind = IM_INPUT_POINTER_LEAVE; return true;
    default: return false;
    }
}

bool zoom_pointer(View *v, const im_event *event, bool *consumed) {
    *consumed = false;
    if (!v->pane_ready || !can_zoom_or_pan(v)) return false;
    if (event->kind == IM_POINTER_LEAVE) {
        v->pointer_in_board = false;
        im_input_event in;
        if (to_pane_input(v,event,&in)) (void)im_scroll_pane_on_event(&v->board_pane,&in);
        return false;
    }
    bool in_wrap = point_in_wrap(v,event->x,event->y);
    if (event->kind == IM_POINTER_MOVE) {
        v->pointer_in_board = in_wrap;
        if (in_wrap) { v->pointer_x = event->x; v->pointer_y = event->y; }
    }
    bool bar_held = zoom_bar_held(v);
    bool bar_over = false;
    if (zoom_has_bars(v)) {
        im_fixed dip_x = client_dip(v,event->x);
        im_fixed dip_y = client_dip(v,event->y);
        for (int i = 0; i < 2; i++) {
            im_rect b = v->board_pane.bars[i].bounds;
            if (dip_x >= b.left && dip_x < b.right && dip_y >= b.top && dip_y < b.bottom) bar_over = true;
        }
    }
    im_input_event in;
    if (!to_pane_input(v,event,&in)) return false;

    /* Scrollbar press/drag/release owns the pointer exclusively. */
    if (bar_held || (bar_over && event->kind == IM_POINTER_DOWN)) {
        abort_pending_play(v);
        bool used = im_scroll_pane_on_event(&v->board_pane,&in);
        view_layout(v);
        *consumed = true;
        return used;
    }

    /* Touch contacts feed the pane gesture recognizer so drag, fling,
       and two-finger pinch work while single-finger tap, 470 ms hold,
       and mouse holds stay undisturbed until movement actually begins. */
    if (event->pointer_kind == IM_POINTER_KIND_TOUCH &&
        (!v->held || v->pointer_kind == IM_POINTER_KIND_TOUCH) &&
        (in_wrap || v->pan_dragging || v->board_pane.view.gesture.active_count > 0)) {
        im_fixed before_z = zoom_scale(v);
        im_fixed before_x = v->board_pane.view.scroller.axis[0].offset;
        im_fixed before_y = v->board_pane.view.scroller.axis[1].offset;
        bool was_drag = v->pan_dragging;
        (void)im_scroll_pane_on_event(&v->board_pane,&in);
        bool moved = before_z != zoom_scale(v) || before_x != v->board_pane.view.scroller.axis[0].offset ||
                     before_y != v->board_pane.view.scroller.axis[1].offset;
        bool multi = v->board_pane.view.gesture.active_count > 1 || v->board_pane.view.gesture.pinch_active;
        if (moved || multi) {
            if (!was_drag) abort_pending_play(v);
            v->pan_dragging = true;
            /* Enforce unified anchor-aware clamping when pinch changed zoom without snapping slow increments. */
            if (before_z != zoom_scale(v)) {
                im_fixed cx = v->board_pane.view.gesture.pinch_last_cx;
                im_fixed cy = v->board_pane.view.gesture.pinch_last_cy;
                im_fixed next_z = zoom_scale(v);
                v->board_pane.view.scroller.zoom = before_z;
                v->board_pane.view.scroller.axis[0].offset = before_x;
                v->board_pane.view.scroller.axis[1].offset = before_y;
                zoom_apply_ex(v,next_z,cx,cy+PX(32+v->scroll),false,false);
            } else {
                view_layout(v);
            }
            *consumed = true;
            return true;
        }
        if (was_drag && (event->kind == IM_TOUCH_UP || event->kind == IM_TOUCH_CANCEL)) {
            if (!v->board_pane.view.gesture.active_count) v->pan_dragging = false;
            view_layout(v);
            *consumed = true;
            return true;
        }
        if (was_drag) {
            *consumed = true;
            return true;
        }
        return false;
    }

    /* Let the mouse wake auto-hiding scrollbars without stealing tile input. */
    if (event->pointer_kind == IM_POINTER_KIND_MOUSE && zoom_scrollable(v) && event->kind == IM_POINTER_MOVE) {
        im_scroll_indicator before = im_scroll_view_indicator(&v->board_pane.view,(uint32_t)v->now);
        (void)im_scroll_pane_on_event(&v->board_pane,&in);
        return before != im_scroll_view_indicator(&v->board_pane.view,(uint32_t)v->now);
    }
    return false;
}

void zoom_reveal_tile(View *v, int index, bool animate) {
    if (!v->pane_ready || index < 0 || index >= v->game.board.count) return;
    if (!zoom_scrollable(v)) return;
    im_fixed ox = 0, oy = 0;
    zoom_content_origin(v,&ox,&oy);
    im_fixed z = zoom_scale(v);
    im_rect drawn = tile_box(v,index,IM_ONE,0);
    im_fixed pad = mul_fixed(PX(PAD),z);
    /* Convert drawn page rect into unzoomed content coordinates. */
    im_rect target = {
        div_fixed((int64_t)drawn.left-pad-ox,IM_ONE,z),
        div_fixed((int64_t)drawn.top-pad-oy,IM_ONE,z),
        div_fixed((int64_t)drawn.right+pad+PX(zoom_has_bars(v) ? BAR_CLEAR : 0)-ox,IM_ONE,z),
        div_fixed((int64_t)drawn.bottom+pad+PX(zoom_has_bars(v) ? BAR_CLEAR : 0)-oy,IM_ONE,z)
    };
    im_scroller_view_options opts = {
        .ratio_x=IM_FIXED_AUTO,.ratio_y=IM_FIXED_AUTO,.offset_x=0,.offset_y=0,
        .animate=animate && v->game.settings.animations && !v->pane_reduced_motion,.snap=false
    };
    if (im_scroll_view_bring_into_view(&v->board_pane.view,target,&opts,(uint32_t)v->now)) view_layout(v);
}

static bool tile_in_view(const View *v, int index) {
    im_rect r = tile_box(v,index,IM_ONE,0);
    im_rect vp = zoom_tile_viewport(v);
    return r.left >= vp.left && r.top >= vp.top && r.right <= vp.right && r.bottom <= vp.bottom;
}

void zoom_reveal_hint(View *v, bool cycle) {
    if (!v->hint_open || !zoom_scrollable(v)) return;
    const Hint *h = &v->hint;
    int list[16], n = 0;
    if (h->stage == HINT_ACTION) {
        for (int i = 0; i < h->targets && n < 16; i++) list[n++] = h->target[i];
        for (int i = 0; i < h->clues && n < 16; i++) list[n++] = h->source[i];
    } else {
        for (int i = 0; i < h->clues && n < 16; i++) list[n++] = h->source[i];
        for (int i = 0; i < h->targets && n < 16; i++) list[n++] = h->target[i];
    }
    if (!n) return;
    if (!cycle) {
        for (int i = 0; i < n; i++) {
            if (!tile_in_view(v,list[i])) {
                v->hint_cycle = i;
                zoom_reveal_tile(v,list[i],false);
                return;
            }
        }
        v->hint_cycle = 0;
        return;
    }
    for (int step = 1; step <= n; step++) {
        int idx = (v->hint_cycle+step)%n;
        if (!tile_in_view(v,list[idx])) {
            v->hint_cycle = idx;
            zoom_reveal_tile(v,list[idx],false);
            return;
        }
    }
    v->hint_cycle = (v->hint_cycle+1)%n;
}
