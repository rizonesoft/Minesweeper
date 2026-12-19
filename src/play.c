#include "play.h"
#include <impossible/thread.h>

enum { ENTER = 13, SPACE = 32, PAGE_UP, PAGE_DOWN, END, HOME, LEFT, UP, RIGHT, DOWN,
       F2 = 113, HOLD_MS = 470 };

void play_cancel(View *v) {
    v->cancelled = true;
    v->hold_due = 0;
    v->action_key = 0;
    v->pressed = NO_CONTROL;
}

static void restart(View *v) {
    Game *g = &v->game;
    Board *b = &g->board;
    int mines = b->count-b->safe;
    if (g->needs_layout != 2) {
        mines = 0;
        for (int i = 0; i < b->count; i++) mines += b->cells[i].mine;
    }
    Level size = {b->width,b->count/b->width,mines};
    if (!game_ready(g,size,g->level,b->shape,g->practice)) return;
    game_decline(&v->offer);
    play_cancel(v);
    v->held = v->hover = NO_CONTROL;
    v->tile_held = v->tile_hover = -1;
    if (v->focus == AGAIN || v->focus == REVERSE || v->focus == RESUME) v->focus = GRID;
    v->tile_focus = v->message = 0;
    memset(v->tile_hint,0,sizeof v->tile_hint);
    view_layout(v);
}

static void act(View *v, Control control, int tile, Move move) {
    Game *g = &v->game;
    if (v->notice) {
        if (control == ACCEPT || control == ALTERNATE || control == CONTINUE_GAME) v->choice = control;
        return;
    }
    if (control == NEW_GAME || control == AGAIN) {
        if (v->unsaved) v->choice = NEW_GAME;
        else restart(v);
        return;
    }
    if (control == PAUSE || control == RESUME) {
        view_pause(v,control == PAUSE && !g->board.paused);
        return;
    }
    if (g->board.paused) return;
    if (control == REVERSE && game_undo(g,v->now)) { v->focus = GRID; return; }
    if (control == FLAGS) { v->flag_mode = !v->flag_mode; return; }
    if (control != GRID || tile < 0 || tile >= g->board.count || g->board.paused ||
        g->board.state > PLAYING || game_full(g)) return;
    if (move == OPEN && g->needs_layout) {
        if (g->cells[tile].mark == FLAG) return;
        if (!v->seed) v->seed = (uint32_t)im_clock_monotonic_ns();
        v->seed = v->seed*1664525u+1013904223u;
        /* Only MADE installs the proved board. Keep OFFER for the custom
           board dialog. All other refusals leave Ready available for retry. */
        if (game_first(g,&v->maker,&v->offer,tile,v->seed,MAKE_LIMIT,v->now) != MADE) return;
        /* The player cannot move while the solver proves the first deal. */
        v->now = (uint64_t)v->clock_ns()/1000000;
        if (g->board.state == PLAYING) g->board.resumed = v->now;
    } else if (!game_move(g,tile,move,v->now)) return;
    game_decline(&v->offer);
    memset(v->tile_hint,0,sizeof v->tile_hint);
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

bool play_key(View *v, const im_event *event) {
    int k = event->key;
    if ((unsigned)k >= 256 || !k) return false;
    if (event->kind == IM_KEY_UP) {
        v->key_down[k] = false;
        if (k != v->action_key) return false;
        v->action_key = 0;
        v->pressed = NO_CONTROL;
        if (!(event->mods & (IM_MOD_CTRL|IM_MOD_ALT))) act(v,v->focus,v->tile_focus,v->gesture);
        return true;
    }
    bool repeat = event->key_repeat || v->key_down[k];
    v->key_down[k] = true;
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
    if (v->focus == GRID && k >= PAGE_UP && k <= DOWN) {
        v->tile_focus = destination(&v->game.board,v->tile_focus,k,event->mods & IM_MOD_SHIFT);
        v->keyboard = true;
        return true;
    }
    if (k == 'F' && !v->game.board.paused) {
        if (!repeat) act(v,v->focus == GRID ? GRID : FLAGS,v->tile_focus,MARK);
        v->keyboard = true;
        return true;
    }
    if ((k != SPACE && k != ENTER) || (v->focus != FLAGS && v->focus != GRID && v->focus != NEW_GAME &&
        v->focus != AGAIN && v->focus != REVERSE && v->focus != PAUSE && v->focus != RESUME &&
        v->focus != ACCEPT && v->focus != ALTERNATE && v->focus != CONTINUE_GAME)) return false;
    if (!repeat) {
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
