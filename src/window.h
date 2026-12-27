#pragma once
#include <impossible/window.h>
#include "sounds.h"
#include "appearance.h"
#include "button.h"
#include "host.h"
#include "icon.h"
#include "make.h"
#include "practice.h"
#include "controls/content_dialog.h"
#include "controls/menu.h"
#include "controls/number_box.h"
#include "scroll_pane.h"

#define PX(x) ((x)*IM_ONE)

typedef enum { NO_CONTROL, LEVEL, BACK, HINT, FLAGS, PAUSE, MORE, NEW_GAME, GRID, AGAIN, REVERSE, RESUME, ACCEPT, ALTERNATE, CONTINUE_GAME, CLOSE_HINT, WHY, DO_HINT, FORGET,
               THEME, QUESTIONS, TIMER, SOUNDS, ANIMATIONS,
               CUSTOM_WIDTH, CUSTOM_HEIGHT, CUSTOM_MINES, OFFER_PLAY, OFFER_CHANGE, CUSTOM_RETRY } Control;
typedef struct {
    const char *name;
    im_fixed x, y, width, height;
    int radius, size, weight;
    Colour ink, fill;
    im_icon_id icon;
    im_icon_style variant;
    bool faint; /* four fifths of its ink, as the page draws the mark of a list */
    Control control;
    im_button_state state;
    im_fixed inset;
} Element;

/* The button that goes on. */
static inline bool view_primary(Control id) {
    return id == AGAIN || id == RESUME || id == ACCEPT || id == WHY || id == DO_HINT || id == OFFER_PLAY || id == CUSTOM_RETRY;
}

/* What a new game is made of. */
typedef struct {
    Level size;
    int level, practice;
    Shape shape;
} Setup;

/* What the open dialog is. */
typedef enum { ASKING, STATISTICS, RULES, FORGETTING, SETTINGS, CUSTOM_BOARD } DialogKind;

/* Squares on their way from one picture to the next. */
typedef struct {
    uint64_t start;
    uint32_t length, fade; /* milliseconds, no length without a motion */
    uint16_t turn[960]; /* when each begins */
    uint8_t seen[960], was[960];
    struct Fade *fading[960]; /* the painted pair of a square on its way */
} Motion;

/* The input on the cards of the settings. Without a focus of their own the
   dialog's button has it. */
typedef struct {
    Control focus, hover, held;
    bool over; /* the pointer that holds a control is on it */
    int key;
    uint32_t pointer;
    im_fixed from;
    bool rests; /* a pointer that can hover is there, as `mouse` says */
    im_input_event mouse;
} Inside;

/* What the last picture was made of, but for the squares. */
enum { LOOKS = 128, PARTS = 256 };
typedef struct {
    Element element;
    uint64_t text, detail;
    bool ring, lit, sunk, over;
} Look;
typedef struct {
    const uint32_t *pixels; /* NULL without a picture that can be trusted */
    int width, height, title, scroll, count, menu_from;
    im_fixed scale, dialog_offset, dialog_limit, menu_offset, menu_extent;
    bool active, backdrop, transparency, notice, dialog, loading, paused;
    im_theme theme;
    DialogKind kind;
    Control menu_button;
    int caption_height, left_inset, right_inset, columns, squares, tile_size;
    unsigned caption_scale;
    im_fixed board_zoom, board_ox, board_oy;
    im_rect wrap_box;
    uint64_t pane_mark;
    Shape shape;
    uint32_t colours[MS_COUNT];
    Look looks[LOOKS];
} Picture;

/* What a dialog or a notice keeps from the controls below it. */
typedef struct {
    const char *notice;
    im_dialog_window *owner;
    Control pressed, hover, focus;
} Under;

typedef enum { FITTED, FIT_NOW, FIT_ON_RESTORE } Fit;

typedef struct {
    Game game;
    Maker maker;
    Opening offer;
    uint32_t seed, contact_time;
    uint32_t mouse_mask;
    uint64_t hold_due, resize_due;
    Practice practice;
    Hint hint;
    bool hint_open;
    uint32_t hint_budget; /* tentative assignments for one answer */
    Control hint_back; /* what had the focus before the message */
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
    Element items[64];
    int count, width, height, message;
    im_fixed scale;
    im_fixed board_width, board_height;
    struct BoardCache *cache;
    uint8_t tile_hint[960];
    Motion motion;
    int tile_hover, tile_held, tile_focus, tile_draws;
    bool retain;
    Picture picture, next_picture;
    im_dirty_rect parts[PARTS]; /* what the last paint drew, when it was not everything */
    int part_count;
    bool partial, painting, nested;
    bool whole; /* all of the window is asked for since the last paint */
    int left, top, page_width, page_height; /* where the pixels that are drawn begin in the page */
    Control focus, hover, held, pressed, last_down;
    uint32_t pointer_id;
    im_pointer_kind pointer_kind;
    bool keyboard, failed, minimized, locked;
    int64_t (*clock_ns)(void);
    void (*sound)(Sound); /* NULL where nobody listens */
    uint64_t now;
    int clock_shown;
    char flags[8], seconds[8];
    char headline[32], detail[96], lines[3][sizeof ((Hint *)0)->text];
    const char *body; /* the message that lines holds */
    const char *notice, *reason, *primary, *secondary;
    Control choice;
    bool unsaved, allow_play, loading;
    const char *explanation;
    int line_count, scroll, growth, client_height;
    int ungrown; /* the window's height that growth came on top of */
    int ungrown_top, ungrown_outer_w, ungrown_outer_h;
    bool message_shifted, resizing;
    bool resized; /* by the player, since the message came */
    im_scroll_pane board_pane;
    im_palette pane_palette;
    bool pane_ready, pane_palette_set, pane_reduced_motion, pane_always_bars, under_pass;
    bool maximized, pan_dragging, pointer_in_board;
    int tile_size, pointer_x, pointer_y, hint_cycle;
    int screen_width, screen_height;
    int pane_view_w;
    im_fixed pane_board_w, pane_board_h;
    im_rect wrap_box;
    im_fixed indent;
    im_menu menu;
    im_menu_item menu_items[6];
    im_menu_row menu_rows[6];
    im_rect menu_box;
    Control menu_button, menu_back;
    int menu_first; /* where the elements of the open menu begin, or how many there are */
    int menu_choice;
    const char *entry; /* label of the last entry that another part opens */
    im_dialog_window dialog_owner;
    im_content_dialog dialog;
    Control dialog_back;
    DialogKind dialog_kind;
    int dialog_answer;
    int text_first, text_end; /* the elements between its title and its buttons */
    im_fixed text_width;
    char figures[8][24]; /* the numbers of the statistics */
    Inside inside;
    bool asked; /* statistics were cleared or a setting changed, and it is not saved yet */
    im_event chosen; /* what brought up or closed a dialog, or asked for the reason of a hint */
    Setup next;
    bool pending_replace;
    const char *pending_question;
    im_number_box custom_boxes[3];
    im_palette custom_palette;
    bool custom_ready, custom_syncing, custom_swallow_enter, custom_mines_edited, custom_palette_set, custom_reduced_motion;
    int custom_mines_wanted, custom_captured;
    uint32_t custom_pointer_id;
    im_pointer_device custom_pointer_device;
    char custom_range[24], custom_text[3][24];
    bool offer_open, custom_error;
    int offer_asked;
    Control offer_back;
    char offer_text[96], offer_action[24];
    Fit fit;
    bool away, bar, bar_keyboard;
    bool taller; /* back from away with a height that a message no longer needs */
    Control bar_back;
    int tap;
} View;

im_rect view_bounds(const Element *e, im_fixed scale, int title);
im_rect view_placed(const View *v, const Element *e, im_fixed scale, int title);
im_rect view_snapped(const View *v, const Element *e, im_fixed scale, int title);
void view_button_draw(const View *v, im_surface *s, im_rect r, im_radii radii, im_button_state state);
bool view_draw_symbol(View *v, im_surface *surface, const Element *e, im_rect r);
Element *view_box(View *v, const char *name, im_fixed x, im_fixed y, im_fixed w, im_fixed h, Colour ink);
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
/* The pixels that show: over a backdrop those of the layer. */
uint32_t *view_pixels(const im_surface *s);
bool view_draw(View *v, im_canvas *canvas, bool active, bool backdrop, int title);
/* The same on the pixels of the last picture: only what differs from it. */
bool view_draw_over(View *v, im_canvas *canvas, bool active, bool backdrop, int title);
/* Lay out what lies below a dialog or a notice, and go back. */
Under view_under(View *v);
void view_over(View *v, const Under *under);
bool view_event(im_window *window, const im_event *event);
void view_paint(im_window *window, im_canvas *canvas);
void view_tick(im_window *window);
im_fixed view_label(View *v, const Element *e, im_surface *s, int title);
void result_show(View *v, unsigned previous, bool record);
void result_layout(View *v);
im_fixed message_layout(View *v, const char *text, const char *headline);
void hint_ask(View *v);
void hint_act(View *v, Control control);
void hint_close(View *v);
void hint_full(View *v);
void hint_layout(View *v);
bool second_press(View *v, const im_event *event);
bool view_enabled(const View *v, Control id);
im_event view_unscrolled(const View *v, const im_event *event);
void result_draw_text(View *v, Element *e, im_surface *s, int title);
Element *view_action(View *v, Control id, const char *text, im_fixed right, im_fixed y);
Element *view_action_wide(View *v, Control id, const char *text, im_fixed x, im_fixed y, im_fixed width);
bool shadow_draw(View *v, im_surface *s, im_rect box, int radius, int sigma, int offset, int opacity);
bool menu_open(View *v, Control button);
void menu_close(View *v);
void menu_layout(View *v);
bool menu_draw(View *v, im_surface s, int title);
bool menu_event(View *v, const im_event *event);
bool dialog_ask(View *v, const char *question);
bool dialog_open(View *v, DialogKind kind);
void dialog_cancel(View *v);
void dialog_layout(View *v);
bool dialog_draw(View *v, im_surface *s, int index, int title);
bool dialog_event(View *v, const im_event *event);
void overlay_close(View *v);
im_fixed reading_layout(View *v, im_fixed x, im_fixed width);
bool reading_draw(View *v, im_surface *s, int title);
extern const char *const theme_names[];
im_fixed settings_layout(View *v, im_fixed x, im_fixed width);
void settings_draw(View *v, im_surface *s, int title);
bool settings_input(View *v, const im_input_event *event, Control *chosen);
bool settings_hover(View *v);
void settings_choose(View *v, Control id);
void settings_theme(View *v, int choice);
bool custom_open_at(View *v, int initial_field, const Level *prefill);
void custom_focus_field(View *v, int field);
void custom_reveal_focused(View *v);
void custom_blur(View *v);
void custom_close(View *v);
void custom_sync_style(View *v, bool reduced_motion);
im_fixed custom_layout(View *v, im_fixed x, im_fixed width);
void custom_place_boxes(View *v);
void custom_draw(View *v, im_surface *s, int title);
bool custom_input(View *v, const im_input_event *event, bool *start_now, bool *repaint);
bool custom_step(View *v);
uint32_t custom_next_delay(const View *v);
const char *custom_field_text(const View *v, Control id);
uint64_t custom_field_mark(const View *v, Control id);
Setup custom_commit(View *v);
void custom_fail_show(View *v);
void offer_show(View *v, int asked, bool has_offer);
void offer_close(View *v);
void offer_layout(View *v);
void offer_act(View *v, Control id);
bool dialog_open_custom(View *v, int initial_field, const Level *prefill);
void theme_apply(im_window *window, const View *v);
int view_flow(View *v, const Element *e, im_fixed indent, im_surface *s, int title);
void clock_text(char *digits, unsigned seconds);
bool pause_event(View *v, const im_event *event);
bool view_pause(View *v, bool pause);
void pause_layout(View *v, const Element *board);
