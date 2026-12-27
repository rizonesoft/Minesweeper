#include "board_view.h"
#include "motion.h"
#include "play.h"
#include "zoom.h"
#include <impossible/thread.h>

enum { ENTER = 13, ALT = 18, ESCAPE = 27, SPACE = 32, PAGE_UP, PAGE_DOWN, END, HOME, LEFT, UP, RIGHT, DOWN,
       F2 = 113, F10 = 121, HOLD_MS = 470 };

void play_cancel(View *v) {
    v->cancelled = true;
    v->hold_due = 0;
    v->action_key = 0;
    v->pressed = NO_CONTROL;
}

Setup game_setup(const View *v) {
    const Game *g = &v->game;
    const Board *b = &g->board;
    int mines = b->count-b->safe;
    if (g->needs_layout != 2) {
        mines = 0;
        for (int i = 0; i < b->count; i++) mines += b->cells[i].mine;
    }
    return (Setup){{b->width,b->count/b->width,mines},g->level,g->practice,b->shape};
}

static void begin(View *v, Setup s) {
    int width = v->width, message = v->message;
    int old_cols = v->game.board.width, old_rows = old_cols ? v->game.board.count/old_cols : 0;
    Shape old_shape = v->game.board.shape;
    v->message = 0;
    view_measure(v);
    int old_width = v->width, old_height = v->height;
    v->width = width;
    if (!game_ready(&v->game,s.size,s.level,s.shape,s.practice)) {
        v->message = message;
        view_layout(v);
        return;
    }
    if (s.level == CUSTOM) v->game.custom = s.size;
    game_decline(&v->offer);
    offer_close(v);
    play_cancel(v);
    square_release(v);
    motion_end(v);
    v->held = v->hover = NO_CONTROL;
    v->tile_held = v->tile_hover = -1;
    hint_close(v);
    if (v->focus == AGAIN || v->focus == REVERSE || v->focus == RESUME) v->focus = GRID;
    v->tile_focus = 0;
    bool geom_changed = s.size.width != old_cols || s.size.height != old_rows || s.shape != old_shape;
    zoom_reset(v,geom_changed);
    if (geom_changed) v->tile_size = 36;
    view_measure(v);
    if (v->width != old_width || v->height != old_height || geom_changed) {
        v->headline[0] = v->detail[0] = 0;
        v->scroll = 0;
        v->fit = FIT_NOW;
    }
    v->width = width;
    view_layout(v);
}

/* Start the game that game_replace was asked for. A save that failed
   keeps the old one until it is saved or given up. */
void game_begin(View *v) {
    if (v->unsaved) {
        v->choice = NEW_GAME;
        return;
    }
    v->focus = GRID;
    begin(v,v->next);
}

/* The question names what was chosen, so that a slip in the menu shows. */
void game_replace(View *v, Setup next, const char *question) {
    v->next = next;
    if (v->unsaved) {
        v->pending_replace = true;
        v->pending_question = question;
        v->choice = NEW_GAME;
        return;
    }
    if (v->game.board.state != PLAYING) game_begin(v);
    else dialog_ask(v,question);
}

void play_moved(View *v, const int16_t *origin, int origins, int safe) {
    const Board *b = &v->game.board;
    motion_play(v,origin,origins);
    if (!v->sound || !v->game.settings.sounds) return;
    v->sound(b->state == LOST ? LOSS_SOUND : b->state == CLEARED ? WIN_SOUND : b->safe != safe ? OPEN_SOUND : FLAG_SOUND);
}

static void act(View *v, Control control, int tile, Move move) {
    Game *g = &v->game;
    if (v->notice) {
        if (control == ACCEPT || control == ALTERNATE || control == CONTINUE_GAME) v->choice = control;
        return;
    }
    if (control == NEW_GAME || control == AGAIN) {
        if (v->unsaved) v->choice = NEW_GAME;
        else begin(v,game_setup(v));
        return;
    }
    if (control == LEVEL || control == MORE) {
        menu_open(v,control);
        return;
    }
    if (control == PAUSE || control == RESUME) {
        view_pause(v,control == PAUSE && !g->board.paused);
        return;
    }
    if (control == CUSTOM_RETRY || (control == CLOSE_HINT && v->custom_error)) { offer_act(v,control); return; }
    if (g->board.paused) return;
    if (control == BACK || control == REVERSE) {
        if (!game_undo(g,v->now)) return;
        offer_close(v);
        hint_close(v);
        view_layout(v);
        if (control == REVERSE || v->focus == REVERSE || v->focus == AGAIN || !view_enabled(v,v->focus)) v->focus = GRID;
        return;
    }
    if (control == HINT) { hint_ask(v); return; }
    if (control == OFFER_PLAY || control == OFFER_CHANGE) { offer_act(v,control); return; }
    if (control == CLOSE_HINT || control == WHY || control == DO_HINT) { hint_act(v,control); return; }
    if (control == FLAGS) { v->flag_mode = !v->flag_mode; return; }
    if (control != GRID || tile < 0 || tile >= g->board.count || g->board.paused ||
        g->board.state > PLAYING) return;
    if (game_full(g)) {
        if (board_allows(&g->board,tile,move)) hint_full(v);
        return;
    }
    int safe = g->board.safe;
    if (move == OPEN && g->needs_layout) {
        if (g->cells[tile].mark == FLAG) return;
        if (!v->seed) v->seed = (uint32_t)im_clock_monotonic_ns();
        v->seed = v->seed*1664525u+1013904223u;
        /* Only MADE installs the proved board. Keep OFFER for the custom
           board dialog. All other refusals leave Ready available for retry. */
        Made made = game_first(g,&v->maker,&v->offer,tile,v->seed,MAKE_LIMIT,v->now);
        if (made == OFFER || made == UNPROVED) {
            offer_show(v,g->board.count-g->board.safe,made == OFFER);
            if (made == UNPROVED) v->tile_hint[tile] = TILE_CLUE;
            return;
        }
        if (made != MADE) return;
        /* The player cannot move while the solver proves the first deal. */
        v->now = (uint64_t)v->clock_ns()/1000000;
        if (g->board.state == PLAYING) g->board.resumed = v->now;
    } else if (!game_move(g,tile,move,v->now)) return;
    play_moved(v,&(int16_t){(int16_t)tile},1,safe);
    game_decline(&v->offer);
    offer_close(v);
    hint_close(v);
}

static int destination(const Board *b, int i, int key, bool shift) {
    int w = b->width, x = i%w;
    switch (key) {
    case HOME: return i-x;
    case END: return i-x+w-1;
    case PAGE_UP: return x;
    case PAGE_DOWN: return b->count-w+x;
    }
    if (b->shape == HEXAGON) {
        static const Arrow directions[] = {GO_LEFT,GO_UP,GO_RIGHT,GO_DOWN};
        return hex_arrow(w,b->count,i,directions[key-LEFT],shift);
    }
    if (key == LEFT && x) return i-1;
    if (key == RIGHT && x+1 < w) return i+1;
    if (key == UP && i >= w) return i-w;
    if (key == DOWN && i+w < b->count) return i+w;
    return i;
}

static void preview_chord(View *v, int tile) {
    const Board *b = &v->game.board;
    v->gesture = CHORD;
    v->preview_count = tile >= 0 && b->cells[tile].open && b->cells[tile].number ?
                       neighbours(b->shape,b->width,b->count,tile,v->preview) : 0;
}

/* Alt or F10 alone moves between the first row and where the focus was. */
static void bar(View *v) {
    if (v->bar && (v->focus == LEVEL || v->focus == MORE)) {
        v->bar = false;
        v->focus = v->bar_back;
        v->keyboard = v->bar_keyboard;
        return;
    }
    v->bar = true;
    v->bar_back = v->focus;
    v->bar_keyboard = v->keyboard;
    v->focus = LEVEL;
    v->keyboard = true;
}

bool play_key(View *v, const im_event *event) {
    int k = event->key;
    if ((unsigned)k >= 256 || !k) return false;
    bool alone = !(event->mods & (IM_MOD_CTRL|IM_MOD_SHIFT)) && (k == ALT || (k == F10 && !event->mods));
    if (event->kind == IM_KEY_UP) {
        v->key_down[k] = false;
        if (k == ALT || k == F10) {
            bool tap = v->tap == k && !v->held && !v->action_key && !v->notice;
            v->tap = 0;
            if (tap) bar(v);
            return true;
        }
        if (k != v->action_key) return false;
        v->action_key = 0;
        v->pressed = NO_CONTROL;
        if (!(event->mods & (IM_MOD_CTRL|IM_MOD_ALT))) act(v,v->focus,v->tile_focus,v->gesture);
        return true;
    }
    bool repeat = event->key_repeat || v->key_down[k];
    v->key_down[k] = true;
    if (k != v->tap) v->tap = 0;
    if (alone) {
        /* Taken from Windows, which would open the system menu. */
        if (!repeat) v->tap = k;
        return true;
    }
    if (k == 'Z' && event->mods == IM_MOD_CTRL) {
        if (!v->game.practice || v->notice || v->held || v->action_key) return false;
        act(v,BACK,0,OPEN);
        return true;
    }
    if (event->mods & (IM_MOD_CTRL|IM_MOD_ALT)) return false;
    if (v->notice && k != SPACE && k != ENTER) return false;
    if (k == 'P') {
        if (repeat || event->mods || !view_pause(v,!v->game.board.paused)) return false;
        v->keyboard = true;
        return true;
    }
    if (k == F2) {
        if (!repeat) { act(v,NEW_GAME,0,OPEN); v->keyboard = true; }
        return true;
    }
    if (v->held || v->action_key) return false;
    if (v->focus == LEVEL || v->focus == MORE) {
        if (k == LEFT || k == RIGHT) {
            v->focus = v->focus == LEVEL ? MORE : LEVEL;
            v->keyboard = true;
            return true;
        }
        if (k == DOWN) {
            v->keyboard = true;
            if (!repeat) menu_open(v,v->focus);
            return true;
        }
        if (k == ESCAPE && v->bar) {
            bar(v);
            return true;
        }
    }
    if (k == 'H' && !event->mods && v->game.practice && !v->game.board.paused && v->game.board.state < CLEARED) {
        if (!repeat) {
            v->keyboard = true;
            if (v->hint_open && zoom_scrollable(v)) zoom_reveal_hint(v,true);
            else act(v,HINT,0,OPEN);
        }
        return true;
    }
    if (k == ESCAPE && (v->hint_open || v->offer_open) && (v->custom_error || !v->game.board.paused)) {
        v->keyboard = true;
        if (!repeat) {
            if (v->offer_open) offer_close(v);
            else hint_close(v);
        }
        return true;
    }
    if (v->focus == GRID && k >= PAGE_UP && k <= DOWN) {
        v->tile_focus = destination(&v->game.board,v->tile_focus,k,event->mods & IM_MOD_SHIFT);
        v->keyboard = true;
        zoom_reveal_tile(v,v->tile_focus,false);
        return true;
    }
    if (k == 'F' && !v->game.board.paused) {
        if (!repeat) {
            if (v->focus == GRID) zoom_reveal_tile(v,v->tile_focus,false);
            act(v,v->focus == GRID ? GRID : FLAGS,v->tile_focus,MARK);
        }
        v->keyboard = true;
        return true;
    }
    if ((k != SPACE && k != ENTER) || !v->focus) return false;
    if (!repeat) {
        if (v->focus == GRID) zoom_reveal_tile(v,v->tile_focus,false);
        v->action_key = k;
        v->keyboard = true;
        v->pressed = v->focus;
        if (k == ENTER && v->focus == GRID && v->game.cells[v->tile_focus].open)
            preview_chord(v,v->tile_focus);
        else v->gesture = OPEN;
    }
    return true;
}

void play_down(View *v, const im_event *event) {
    v->cancelled = false;
    v->gesture = v->flag_mode ? MARK : OPEN;
    v->contact_time = event->timestamp_ms;
    v->hold_due = 0;
    v->mouse_mask = event->mouse_buttons;
    if (v->tile_held < 0) return;
    if (event->mouse_button == IM_MOUSE_BUTTON_SECONDARY) v->gesture = MARK;
    else if (event->mouse_button == IM_MOUSE_BUTTON_MIDDLE ||
             (event->is_double_click && v->game.cells[v->tile_held].open)) preview_chord(v,v->tile_held);
    if (event->pointer_kind == IM_POINTER_KIND_PEN && (event->pen_flags & IM_PEN_FLAG_BARREL)) v->gesture = MARK;
    if (event->pointer_kind == IM_POINTER_KIND_TOUCH || event->pointer_kind == IM_POINTER_KIND_PEN)
        v->hold_due = v->now+HOLD_MS;
}

/* A second button turns the pending move into one chord. Whichever
   button comes up first commits it. The trailing up has no owner. */
void play_combine(View *v, const im_event *event, int tile) {
    unsigned both = IM_MOUSE_BUTTON_MASK_PRIMARY | IM_MOUSE_BUTTON_MASK_SECONDARY;
    if (v->cancelled || v->held != GRID || tile < 0 || tile != v->tile_held ||
        event->mouse_buttons != both || (v->mouse_mask != IM_MOUSE_BUTTON_MASK_PRIMARY &&
                                         v->mouse_mask != IM_MOUSE_BUTTON_MASK_SECONDARY)) {
        play_cancel(v);
        return;
    }
    v->mouse_mask = both;
    preview_chord(v,tile);
}

void play_hold(View *v) {
    if (!v->hold_due || v->now < v->hold_due) return;
    play_cancel(v);
    act(v,GRID,v->tile_held,MARK);
}

void play_up(View *v, const im_event *event, Control over, int tile) {
    if (!v->cancelled && over == v->held && (over != GRID || tile == v->tile_held)) {
        uint32_t elapsed = event->timestamp_ms-v->contact_time;
        bool held = v->hold_due && (v->contact_time && event->timestamp_ms ?
                    elapsed >= HOLD_MS && elapsed <= INT32_MAX : v->now >= v->hold_due);
        act(v,over,tile,held ? MARK : v->gesture);
        if (over == WHY) v->chosen = view_unscrolled(v,event);
    }
    play_cancel(v);
}

bool play_pressed(const View *v, int index) {
    if (v->pressed != GRID) return false;
    const Board *b = &v->game.board;
    int tile = v->action_key ? v->tile_focus : v->tile_held;
    if (v->gesture != CHORD) return index == tile;
    if (b->cells[index].mark == FLAG) return false;
    for (int j = 0; j < v->preview_count; j++) if (v->preview[j] == index) return true;
    return false;
}
