#pragma once
#include "window.h"

/* Pure board and tile sizing rules from design/SPEC.md "Layout". */
void zoom_board_size(Shape shape, int cols, int rows, int side, im_fixed *out_w, im_fixed *out_h);
int zoom_tile_size(Shape shape, int cols, int rows, int room_w, int room_h, bool maximized);
void zoom_screen_room(const im_window *window, const View *v, int *out_w, int *out_h);
bool zoom_work_area(const im_window *window, const View *v, int *left, int *top, int *right, int *bottom, int *out_dpi);

/* Lifecycle and appearance synchronization. */
void zoom_init(View *v);
void zoom_destroy(View *v);
void zoom_reset(View *v, bool reset_zoom);
void zoom_sync_style(View *v, const im_appearance *system);
void zoom_update_limits(View *v);
void zoom_cancel(View *v);
void zoom_rebind_copy(View *copy);

/* Unified transform accessors (unzoomed base tile size + fixed-point zoom scale). */
int zoom_base_side(const View *v);
im_fixed zoom_scale(const View *v);
void zoom_content_origin(const View *v, im_fixed *out_x, im_fixed *out_y);
im_rect zoom_tile_viewport(const View *v);
bool zoom_point_in_tiles(const View *v, im_fixed cx, im_fixed cy);
bool zoom_scrollable(const View *v);
bool zoom_has_bars(const View *v);
bool zoom_bar_held(const View *v);
bool zoom_bar_hits(const View *v, im_dirty_rect part, int title);
uint64_t zoom_pane_mark(const View *v);
uint32_t zoom_next_delay(const View *v);
bool zoom_step(View *v);

/* Layout, drawing, zooming, panning, and visibility. */
void zoom_layout(View *v);
bool zoom_draw_board(View *v, im_surface *s, const Element *wrap, int title, bool active);
bool zoom_apply(View *v, im_fixed new_zoom, im_fixed anchor_page_x, im_fixed anchor_page_y, bool animate);
bool zoom_key(View *v, const im_event *event);
bool zoom_wheel(View *v, const im_event *event);
bool zoom_pointer(View *v, const im_event *event, bool *consumed);
void zoom_reveal_tile(View *v, int index, bool animate);
void zoom_reveal_hint(View *v, bool cycle);
void zoom_preserve_anchor(View *v, int anchor_tile, im_fixed before_x, im_fixed before_y);
