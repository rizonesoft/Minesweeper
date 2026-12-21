#pragma once
#include <impossible/window.h>
#include "appearance.h"
#include "button.h"
#include "host.h"
#include "icon.h"
#include "make.h"

#define PX(x) ((x)*IM_ONE)

typedef enum { NO_CONTROL, LEVEL, BACK, HINT, FLAGS, PAUSE, MORE, NEW_GAME, GRID, AGAIN, REVERSE, RESUME, ACCEPT, ALTERNATE, CONTINUE_GAME } Control;
typedef struct {
    const char *name;
    im_fixed x, y, width, height;
    int radius, size, weight;
    Colour ink, fill;
    im_icon_id icon;
    im_icon_style variant;
    Control control;
    im_button_state state;
    im_fixed inset;
} Element;

typedef struct {
    Game game;
    Maker maker;
    Opening offer;
    uint32_t seed, contact_time;
    uint32_t mouse_mask;
    uint64_t hold_due, resize_due;
    bool flag_mode, cancelled, key_down[256];
    int action_key, preview[8], preview_count;
    Move gesture;
    Faces faces;
    im_host host;
    Style style;
    bool caption_live;
    int caption_height;
    unsigned caption_scale;
    im_caption_metrics insets;
    im_rect title_box;
    Element items[32];
    int count, width, height, message;
    im_fixed scale;
    im_fixed board_width, board_height;
    struct BoardCache *cache;
    uint8_t tile_hint[960];
    int tile_hover, tile_held, tile_focus, tile_draws;
    bool retain;
    Control focus, hover, held, pressed, last_down;
    uint32_t pointer_id;
    im_pointer_kind pointer_kind;
    bool keyboard, failed, minimized, locked;
    int64_t (*clock_ns)(void);
    uint64_t now;
    char flags[8], seconds[8];
    char headline[32], detail[96], lines[3][96];
    const char *notice, *reason, *primary, *secondary;
    Control choice;
    bool unsaved, allow_play, loading;
    const char *explanation;
    int line_count, scroll, growth, client_height;
    im_fixed indent;
} View;

Element *view_text(View *v, const char *name, im_fixed x, im_fixed y, int h, int size, int weight, Colour ink);
Element *view_button(View *v, Control id, const char *name, im_fixed x, im_fixed width, bool disabled);
Element *view_symbol(View *v, im_icon_id id, im_fixed x, im_fixed y, int size, Colour ink);
void view_counters(View *v, im_fixed width);
void counter(char out[8], int value);
bool view_init(View *v, im_window *window, int level, Shape shape, bool practice);
int caption_height(const View *v);
bool caption_host(im_window *window);
im_caption_hit caption_hit(const im_window *window, int x, int y, unsigned dpi);
bool caption_draw(View *v, im_canvas *canvas, bool active, bool backdrop, int height);
void view_measure(View *v);
void view_layout(View *v);
bool view_draw(View *v, im_canvas *canvas, bool active, bool backdrop, int title);
bool view_event(im_window *window, const im_event *event);
void view_paint(im_window *window, im_canvas *canvas);
void view_tick(im_window *window);
im_fixed view_label(View *v, const Element *e, im_surface *s, int title);
void result_show(View *v, unsigned previous, bool record);
void result_layout(View *v);
void result_draw_text(View *v, Element *e, im_surface *s, int title);
Element *view_action(View *v, Control id, const char *text, im_fixed right, im_fixed y);
bool pause_event(View *v, const im_event *event);
bool view_pause(View *v, bool pause);
void pause_layout(View *v, const Element *board);
