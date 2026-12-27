#include "board_view.h"
#include "motion.h"
#include "play.h"
#include "zoom.h"

static void mark(View *v) {
    const Hint *h = &v->hint;
    for (int i = 0; i < h->clues; i++) v->tile_hint[h->source[i]] = TILE_CLUE;
    for (int i = 0; i < h->targets; i++) v->tile_hint[h->target[i]] = TILE_TARGET;
}

static bool ours(Control id) {
    return id == WHY || id == DO_HINT || id == CLOSE_HINT || id == REVERSE;
}

/* A pressed button that its answer replaces hands the focus on, so Enter
   after a click does what the message now offers. */
static void focus(View *v) {
    if (v->keyboard || ours(v->focus)) v->focus = v->hint.stage == HINT_LOOK ? WHY : v->hint.stage == HINT_ACTION ? DO_HINT :
                               v->hint.stage == HINT_DISABLED ? REVERSE : CLOSE_HINT;
}

void hint_close(View *v) {
    memset(v->tile_hint,0,sizeof v->tile_hint);
    if (!v->hint_open) return;
    v->hint_open = false;
    v->message = 0;
    if (ours(v->focus)) v->focus = v->hint_back;
    view_layout(v);
}

/* Close comes first for Tab, as it stands first on the page. */
void hint_layout(View *v) {
    const Hint *h = &v->hint;
    im_fixed y = message_layout(v,h->text,NULL), right = PX(v->width-28);
    int first = v->count;
    Control id = h->stage == HINT_LOOK ? WHY : h->stage == HINT_ACTION ? DO_HINT : h->stage == HINT_DISABLED ? REVERSE : NO_CONTROL;
    if (id) right = view_action(v,id,id == WHY ? "Why?" : id == DO_HINT ? h->action : "Undo",right,y)->x-PX(8);
    view_action(v,CLOSE_HINT,"Close",right,y);
    if (v->failed) return;
    Element last = v->items[v->count-1];
    v->items[v->count-1] = v->items[first];
    v->items[first] = last;
    if (v->game.board.paused) for (int i = first; i < v->count; i++) {
        v->items[i].state = IM_DISABLED;
        v->items[i].ink = MS_TextFillColorDisabled;
        v->items[i].fill = MS_ControlFillColorDefault;
    }
}

static void open(View *v) {
    v->hint_open = true;
    v->hint_back = v->focus;
    mark(v);
    focus(v);
    view_layout(v);
    zoom_reveal_hint(v,false);
}

void hint_ask(View *v) {
    Game *g = &v->game;
    if (!g->practice || g->board.paused || g->board.state >= CLEARED) return;
    offer_close(v);
    hint_close(v);
    int stage = practice_ask(g,&v->practice,v->hint_budget,&v->hint);
    /* The page has one sentence for every board that gives no answer. */
    if (stage != HINT_LOOK && stage != HINT_FIRST) practice_refuse(&v->hint);
    open(v);
}

/* A move that the history has no room for, by hand or by a hint. */
void hint_full(View *v) {
    static const char text[] = "The history of moves is full. Undo some to play on.";
    offer_close(v);
    hint_close(v);
    v->hint = (Hint){.stage=HINT_DISABLED};
    memcpy(v->hint.text,text,sizeof text);
    open(v);
}

void hint_act(View *v, Control control) {
    if (!v->hint_open || v->game.board.paused) return;
    if (control == WHY && practice_why(&v->game,&v->practice,&v->hint) == HINT_ACTION) {
        mark(v);
        focus(v);
        view_layout(v);
        zoom_reveal_hint(v,false);
        return;
    }
    if (control == DO_HINT) {
        int16_t target[LIMIT]; /* the hint forgets them */
        int targets = v->hint.targets, safe = v->game.board.safe;
        memcpy(target,v->hint.target,(size_t)targets*sizeof *target);
        if (!practice_apply(&v->game,&v->practice,&v->hint,v->now)) {
            hint_full(v);
            return;
        }
        play_moved(v,target,targets,safe);
    }
    hint_close(v);
}
