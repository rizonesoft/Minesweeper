#pragma once
#include <impossible/window.h>
#include "appearance.h"
#include "button.h"
#include "host.h"
#include "icon.h"
#include "make.h"

#define PX(x) ((x)*IM_ONE)

typedef enum { NO_CONTROL, LEVEL, BACK, HINT, FLAGS, PAUSE, MORE, NEW_GAME, GRID } Control;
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
    uint32_t double_ms, last_down;
    int last_tile;
    uint64_t hold_due;
    bool flag_mode, cancelled, key_down[256];
    int action_key;
    Move gesture;
    Faces faces;
    im_host host;
    Style style;
    Element items[32];
    int count, width, height, message;
    im_fixed scale;
    im_fixed board_width, board_height;
    struct BoardCache *cache;
    uint8_t tile_hint[960];
    int tile_hover, tile_held, tile_focus, tile_draws;
    bool retain;
    Control focus, hover, held, pressed;
    uint32_t pointer_id;
    im_pointer_kind pointer_kind;
    bool keyboard, failed;
    uint64_t now;
    char flags[8], seconds[8];
} View;

Element *view_text(View *v, const char *name, im_fixed x, im_fixed y, int h, int size, int weight, Colour ink);
Element *view_button(View *v, Control id, const char *name, im_fixed x, im_fixed width, bool disabled);
Element *view_symbol(View *v, im_icon_id id, im_fixed x, im_fixed y, int size, Colour ink);
void view_counters(View *v, im_fixed width);
void counter(char out[8], int value);
bool view_init(View *v, im_window *window, int level, Shape shape, bool practice);
void view_measure(View *v);
void view_layout(View *v);
bool view_draw(View *v, im_canvas *canvas, bool active, bool backdrop, int title);
bool view_event(im_window *window, const im_event *event);
void view_paint(im_window *window, im_canvas *canvas);
void view_tick(im_window *window);
