#include <stddef.h>
#include "practice.h"

static char *add(char *p, const char *s) {
    while (*s) *p++ = *s++;
    *p = 0;
    return p;
}

static char *number(char *p, int n) {
    if (n >= 100) *p++ = '0'+n/100;
    if (n >= 10) *p++ = '0'+n/10%10;
    *p++ = '0'+n%10;
    *p = 0;
    return p;
}

static int clear(Practice *w, Hint *h, int status) {
    if (w) { w->owner = NULL; w->display = NULL; w->stage = INVALID; }
    if (!h) return INVALID;
    h->stage = status;
    h->clues = h->targets = h->mine = 0;
    h->rule = NO_RULE;
    h->action = NULL;
    h->text[0] = 0;
    if (status == CONFLICT) add(h->text,"Check your flags: something here does not add up.");
    if (status == HINT_FIRST) add(h->text,"Open any square first. The first one is never a mine.");
    return status;
}

void practice_refuse(Hint *h) {
    clear(NULL,h,CONFLICT);
}

int practice_ask(const Game *g, Practice *w, uint32_t budget, Hint *h) {
    if (!h || !g) return clear(w,h,INVALID);
    if (!w) return clear(w,h,NO_SPACE);
    const Board *b = &g->board;
    if (!g->practice || b->paused || b->state >= CLEARED) return clear(w,h,HINT_DISABLED);
    if (b->state == READY) return clear(w,h,HINT_FIRST);
    if (b->cells != g->cells || b->width < 1 || b->count < 1 || b->count > LIMIT || b->count%b->width)
        return clear(w,h,INVALID);
    Position p = {b->width,b->count/b->width,b->left,w->view,LIMIT,b->shape};
    for (int i = 0; i < b->count; i++) {
        const Cell *c = b->cells+i;
        p.mines += c->mark == FLAG;
        w->view[i] = c->open ? (int)c->number : c->mark == FLAG ? PLAYER_FLAG :
                     c->mark == QUESTION ? UNSURE : UNKNOWN;
    }
    ReasonResult result = reason(&p,&w->solver,budget,&w->proof);
    if (result != DEDUCED) return clear(w,h,result);
    /* Prefer a direct explanation when an existing flag is itself certain.
       Possibilities in the first pass include worlds that ignore flags. */
    int proved = 0;
    for (int i = 0; i < b->count; i++) {
        if (w->view[i] == PLAYER_FLAG && reason_certain_mine(&w->solver,i)) {
            w->view[i] = PROVEN;
            proved++;
        }
    }
    if (proved) {
        result = reason(&p,&w->solver,w->solver.unspent,&w->proof);
        if (result != DEDUCED) return clear(w,h,result);
    }
    clear(w,h,HINT_LOOK);
    w->owner = g;
    w->display = h;
    w->revision = g->revision;
    w->stage = HINT_LOOK;
    h->clues = w->proof.clues;
    for (int i = 0; i < h->clues; i++) h->source[i] = w->proof.source[i];
    add(h->text,!h->clues ? "Look at the mines left." :
        h->clues == 1 ? "Look at the marked number." : "Look at the marked numbers.");
    return HINT_LOOK;
}

static int current(const Game *g, const Practice *w, const Hint *h, int stage) {
    return g && w && h && g->practice && !g->board.paused && g->board.state == PLAYING &&
           w->owner == g && w->display == h && g->revision == w->revision && w->stage == stage && h->stage == stage;
}

int practice_why(const Game *g, Practice *w, Hint *h) {
    if (!current(g,w,h,HINT_LOOK)) return clear(w,h,INVALID);
    const Conclusion *p = &w->proof;
    h->rule = p->kind;
    h->targets = p->targets;
    h->mine = p->mine;
    for (int i = 0; i < h->targets; i++) h->target[i] = p->target[i];
    h->action = p->mine ? (p->targets == 1 ? "Flag it" : "Flag them") :
                          (p->targets == 1 ? "Open it" : "Open them");
    char *s = h->text;
    if (p->kind == SINGLE) {
        s = number(add(s,"This "),p->visible[p->source[0]]);
        add(s,p->mine ? " has exactly as many covered neighbours as mines left, so all of them are mines." :
                        " already has all its mines, so its other neighbours are safe.");
    } else if (p->kind == OVERLAP) {
        s = number(add(s,"Compare the "),p->visible[p->source[0]]);
        s = number(add(s," and the "),p->visible[p->source[1]]);
        add(s,p->mine ? ". Even with all their shared mines, the marked squares must also be mines." :
                        ". The shared squares account for all the mines on one side, so the marked squares are safe.");
    } else {
        s = number(add(s,"With "),p->remaining);
        int covered = 0;
        for (int i = 0; i < g->board.count; i++) covered += w->view[i] < 0 && w->view[i] != PROVEN;
        s = number(add(s,p->remaining == 1 ? " mine left for " : " mines left for "),covered);
        s = add(s,covered == 1 ? " square, " : " squares, ");
        s = add(s,p->clues ? "every arrangement that fits the marked numbers " : "every possible arrangement ");
        add(s,p->mine ? "puts mines on the marked squares." : "leaves the marked squares safe.");
    }
    return w->stage = h->stage = HINT_ACTION;
}

int practice_apply(Game *g, Practice *w, Hint *h, uint64_t now) {
    int ok = current(g,w,h,HINT_ACTION) &&
        game_group(g,w->proof.target,w->proof.targets,w->proof.mine ? MARK : OPEN,now);
    clear(w,h,INVALID);
    return ok;
}
