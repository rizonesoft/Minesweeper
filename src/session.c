#include "session.h"
#include "play.h"

static const char *failure_reason(FileStatus status) {
    switch (status) {
    case FILE_UNSUPPORTED: return "This save needs a newer version.";
    case FILE_BUSY: return "Another copy is saving. Try again shortly.";
    case FILE_NO_MEMORY: return "Free some memory and try again.";
    case FILE_ARCHIVE_ERROR: return "Allow access to move the damaged file.";
    case FILE_READ_ERROR: return "Check access to your saved game.";
    default: return "Check free space and write access to";
    }
}

static void present(Session *s) {
    View *v = &s->view;
    play_cancel(v);
    v->held = v->hover = v->choice = NO_CONTROL;
    v->scroll = 0;
    if (!v->notice) s->prior = v->focus;
    v->focus = ACCEPT;
    v->keyboard = true;
    v->primary = "Retry";
    v->secondary = NULL;
    v->allow_play = false;
    v->explanation = NULL;
    if (s->archived) {
        v->notice = "Damaged save";
        v->reason = s->from_load ? "Starting fresh. Find the damaged file in" : "Find the damaged file in";
        v->explanation = "%LOCALAPPDATA%\\Minesweeper";
        v->primary = "Continue";
    } else if (s->confirming) {
        v->notice = "Close without retrying?";
        v->reason = "Your latest moves may be lost.";
        v->primary = "Go back";
        v->secondary = "Close anyway";
    } else if (v->loading) {
        v->notice = "Cannot open this game";
        v->reason = failure_reason(s->status);
        v->secondary = "Close";
        if (s->status == FILE_UNSUPPORTED) {
            v->explanation = "Your saved file is unchanged.";
            v->primary = "Check again";
        }
    } else if (s->status != FILE_SAVED) {
        v->notice = s->work.unverified ? "Save unconfirmed" : "Game not saved";
        v->reason = s->work.unverified ? "Your latest moves may not be saved." : failure_reason(s->status);
        if (s->work.unverified) v->explanation = "Try again before closing.";
        else if (s->status == FILE_WRITE_ERROR) v->explanation = "%LOCALAPPDATA%\\Minesweeper";
        v->secondary = "Close";
        v->allow_play = true;
    } else {
        v->notice = NULL;
        v->focus = s->prior;
    }
    view_layout(v);
}

static void load(im_window *w) {
    Session *s = w->user;
    View *v = &s->view;
    Game *g = &v->game;
    s->from_load = true;
    s->status = file_load(g);
    s->archived = s->status == FILE_ARCHIVED;
    v->loading = !s->archived && s->status != FILE_LOADED && s->status != FILE_MISSING;
    if (v->loading) {
        present(s);
        return;
    }
    s->status = FILE_SAVED;
    v->notice = NULL;
    v->focus = g->board.paused ? RESUME : GRID;
    view_measure(v);
    if (g->board.state >= CLEARED) {
        unsigned best = g->level == CUSTOM ? 0 : g->scores[g->board.shape][g->level].best;
        result_show(v,g->new_best ? 0 : best);
    } else view_layout(v);
    v->growth = v->message;
    s->restoring = true;
    im_window_set_min_size(w,g->practice ? 400 : 360,182);
    if (!w->state) {
        w->width = v->width;
        w->height = v->height-32;
    }
    SavedWindow saved = g->placement;
    im_window_placement placement = {saved.left,saved.top,saved.width,saved.height,saved.dpi,
        saved.maximized ? IM_WINDOW_MAXIMIZED : IM_WINDOW_NORMAL};
    bool restored = saved.width && im_window_set_placement(w,&placement);
    if (!restored && w->state && im_window_set_client_size(w,v->width,v->height-32)) {
        v->client_height = v->height-32;
    }
    s->restoring = false;
    if (s->archived) present(s);
}

/* The SDK supplies normal outer bounds even while minimized or maximized.
   Preserve the previous zoom state across a temporary minimization. */
static bool sample_placement(Session *s) {
    im_window_placement p;
    if (s->restoring || !im_window_get_placement(s->window,&p)) return false;
    SavedWindow *saved = &s->view.game.placement;
    bool zoom = p.state == IM_WINDOW_MINIMIZED ? saved->maximized : p.state == IM_WINDOW_MAXIMIZED;
    bool changed = saved->width && (saved->left != p.left || saved->top != p.top ||
        saved->width != p.width || saved->height != p.height || saved->dpi != p.dpi || saved->maximized != zoom);
    *saved = (SavedWindow){p.left,p.top,p.width,p.height,p.dpi,zoom};
    return changed;
}

static bool save(Session *s, bool explicit_request) {
    View *v = &s->view;
    s->pause_pending = s->veil_painted = false;
    s->placement_pending = false;
    sample_placement(s);
    s->from_load = false;
    s->status = file_save_recovering(&v->game,v->now,&s->work,&s->archived);
    v->unsaved = s->status != FILE_SAVED;
    if (!v->unsaved) s->continuing = false;
    if (v->unsaved && s->continuing && !explicit_request && !s->archived) return false;
    if (v->unsaved || s->archived) {
        view_pause(v,true);
        present(s);
        return false;
    }
    if (v->notice) present(s);
    return true;
}

static bool close_request(im_window *w) {
    Session *s = w->user;
    View *v = &s->view;
    if (s->pause_pending) {
        s->closing = true;
        return false;
    }
    if (v->loading) return true;
    if (v->notice) return false;
    v->now = (uint64_t)v->clock_ns()/1000000;
    if (save(s,true)) return true;
    if (w->state) im_window_invalidate(w,0,0,32767,32767);
    return false;
}

static void choose(im_window *w, Control choice) {
    Session *s = w->user;
    View *v = &s->view;
    if (choice == CONTINUE_GAME && v->allow_play) {
        s->continuing = true;
        v->notice = NULL;
        v->focus = s->prior;
        play_cancel(v);
        view_layout(v);
        return;
    }
    if (choice == NEW_GAME) {
        view_pause(v,true);
    } else if (choice == ALTERNATE) {
        if (v->loading || s->confirming) {
            im_window_close(w);
            return;
        }
        s->confirming = true;
    } else if (s->archived) s->archived = false;
    else if (s->confirming) s->confirming = false;
    else if (v->loading) { load(w); return; }
    else { save(s,true); return; }
    present(s);
}

static bool event(im_window *w, const im_event *input) {
    Session *s = w->user;
    View *v = &s->view;
    uint64_t before = v->game.revision;
    bool paused = v->game.board.paused;
    if (input->kind == IM_WINDOW_MOVED) {
        if (s->restoring || v->notice || s->pause_pending) return false;
        v->now = (uint64_t)v->clock_ns()/1000000;
        return !save(s,false);
    }
    if (!v->locked && !v->minimized && v->notice && input->kind == IM_KEY_DOWN && input->key == 27 && !input->key_repeat) {
        if (s->confirming) choose(w,ACCEPT);
        else if (v->allow_play) choose(w,CONTINUE_GAME);
        return true;
    }
    if (s->pause_pending && (input->kind == IM_KEY_DOWN || input->kind == IM_POINTER_DOWN ||
                             input->kind == IM_TOUCH_DOWN)) return true;
    bool handled = view_event(w,input);
    if (v->choice) {
        Control choice = v->choice;
        v->choice = NO_CONTROL;
        choose(w,choice);
        return true;
    }
    Board *board = &v->game.board;
    if (!paused && board->paused && !v->locked && !v->minimized) {
        /* Let the SDK present the veil before waiting on the file guard.
           Minimized windows may never paint, so save those immediately. */
        s->pause_pending = true;
    } else if (before != v->game.revision || paused != board->paused ||
               (s->pause_pending && (v->locked || v->minimized))) {
        bool close = s->closing;
        s->closing = false;
        if (save(s,false) && close) {
            im_window_close(w);
            return true;
        }
        if (paused && board->state == PLAYING && !board->paused)
            board->resumed = (uint64_t)v->clock_ns()/1000000;
    }
    return handled;
}

static void paint(im_window *w, im_canvas *canvas) {
    Session *s = w->user;
    view_paint(w,canvas);
    /* A resize or maximize need not send a move. Save once after paint,
       without doing file I/O from the painter or on every clock tick. */
    if (!s->view.notice && !s->pause_pending && !w->failed) {
        if (sample_placement(s)) s->placement_pending = true;
        if (s->placement_pending && !im_window_request_frame(w,0)) w->failed = true;
    }
    if (s->pause_pending && !s->veil_painted && !w->failed) {
        s->veil_painted = true;
        if (!im_window_request_frame(w,0)) w->failed = true;
    }
}

static void tick(im_window *w) {
    Session *s = w->user;
    if (s->veil_painted || (s->placement_pending && !s->pause_pending)) {
        bool close = s->closing;
        s->closing = false;
        if (save(s,false) && close) {
            im_window_close(w);
            return;
        }
    }
    uint64_t before = s->view.game.revision;
    view_tick(w);
    if (before != s->view.game.revision) save(s,false);
}

bool session_init(Session *s, im_window *w) {
    if (!view_init(&s->view,w,EASY,SQUARE,false)) return false;
    s->window = w;
    w->event = event;
    w->tick = tick;
    w->paint = paint;
    w->on_close = close_request;
    load(w);
    return !s->view.failed;
}
