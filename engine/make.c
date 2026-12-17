#include "make.h"

static int pick(Maker *w, int n) {
    w->random = w->random*1664525u+1013904223u;
    return (int)(((uint64_t)w->random*n) >> 32);
}

static int prepare(Maker *w, Level l, Shape shape, int first, uint32_t seed) {
    w->first = first;
    w->random = seed;
    w->count = l.width*l.height;
    w->attempts = w->moves = w->reduced = w->recovery = 0;
    int eligible = 0;
    for (int i = 0; i < w->count; i++) {
        int near[8], n = neighbours(shape,l.width,w->count,i,near);
        w->degree[i] = n;
        w->excluded[i] = i == first;
        for (int j = 0; j < n; j++) {
            w->near[i][j] = near[j];
            if (near[j] == first) w->excluded[i] = 1;
        }
        if (!w->excluded[i]) w->order[eligible++] = i;
        w->map[i] = 0;
    }
    return eligible;
}

static void place(Maker *w, Level l, int eligible) {
    for (int i = 0; i < l.mines; i++) {
        int j = i+pick(w,eligible-i), at = w->order[j];
        w->order[j] = w->order[i];
        w->order[i] = at;
        w->map[at] = 1;
    }
    for (int i = 0; i < w->count; i++) w->initial[i] = w->map[i];
}

static void enqueue(Maker *w, int i, int *size) {
    if (!w->queued[i] && w->visible[i] >= 0) {
        w->queue[(*size)++] = i;
        w->queued[i] = 1;
    }
}

/* The layout answers reveals only. The frontier sees no covered clue or
   hidden mine. Even a zero expands by the same single-clue implication. */
static int prove(Maker *w, int mines) {
    w->attempts++;
    int actual = 0;
    for (int i = 0; i < w->count; i++) {
        if (w->map[i] > 1 || (w->map[i] && w->excluded[i])) return 0;
        actual += w->map[i];
        w->visible[i] = UNKNOWN;
        w->queued[i] = w->clue[i] = 0;
    }
    if (actual != mines) return 0;
    for (int i = 0; i < w->count; i++) if (w->map[i])
        for (int j = 0; j < w->degree[i]; j++) w->clue[w->near[i][j]]++;
    int size = 0, safe = w->count-mines-1;
    w->visible[w->first] = w->clue[w->first];
    enqueue(w,w->first,&size);
    /* Every new fact can schedule only itself and its eight neighbours. */
    for (int step = 0; size && safe && step < 9*w->count; step++) {
        int i = w->queue[--size], need = w->visible[i], covered = 0;
        w->queued[i] = 0;
        for (int j = 0; j < w->degree[i]; j++) {
            int v = w->visible[w->near[i][j]];
            need -= v == PROVEN;
            covered += v == UNKNOWN;
        }
        int mine = reason_single(need,covered);
        if (mine < 0) continue;
        for (int j = 0; j < w->degree[i]; j++) {
            int k = w->near[i][j];
            if (w->visible[k] != UNKNOWN) continue;
            if (w->map[k] != mine) return 0;
            w->visible[k] = mine ? PROVEN : w->clue[k];
            safe -= !mine;
            enqueue(w,k,&size);
            for (int a = 0; a < w->degree[k]; a++) enqueue(w,w->near[k][a],&size);
        }
    }
    return !safe;
}

static int frontier_mine(Maker *w, int eligible) {
    int from = -1, start = pick(w,eligible);
    for (int a = 0; a < eligible; a++) {
        int i = w->order[(start+a)%eligible];
        if (w->map[i] && w->visible[i] == UNKNOWN) {
            from = i;
            int touches = 0;
            for (int j = 0; j < w->degree[i]; j++) touches |= w->visible[w->near[i][j]] >= 0;
            if (touches) break;
        }
    }
    if (from < 0) {
        for (int i = 0; i < eligible; i++) if (w->map[w->order[i]]) { from = w->order[i]; break; }
    }
    return from;
}

/* Move one unresolved frontier mine to a safe cell. Prefer a square
   that had opened with a zero clue, so a local dead end cannot just swap sides. */
static void repair(Maker *w, int eligible) {
    int from = frontier_mine(w,eligible), to = -1;
    int start = pick(w,eligible);
    for (int a = 0; a < eligible; a++) {
        int i = w->order[(start+a)%eligible];
        if (w->map[i]) continue;
        to = i;
        if (!w->visible[i]) break;
    }
    w->map[from] = 0;
    w->map[to] = 1;
    w->moves++;
}

static Made publish(Maker *w, Layout *out, Level size, int level, Shape shape) {
    out->size = size;
    out->level = level;
    out->shape = shape;
    out->first = w->first;
    for (int i = 0; i < w->count; i++) out->map[i] = w->map[i];
    return w->reduced ? OFFER : MADE;
}

Made make_board(Maker *w, Layout *out, int capacity, Level l, int level,
                Shape shape, int first, uint32_t seed, int attempts) {
    if (!w || !out || (unsigned)level > CUSTOM || (unsigned)shape > HEXAGON ||
        (unsigned)attempts > MAKE_LIMIT) return BAD_REQUEST;
    Level fixed = level == CUSTOM ? board_custom(l.width,l.height,l.mines) : board_level((Difficulty)level);
    if (l.width != fixed.width || l.height != fixed.height || l.mines != fixed.mines ||
        first < 0 || first >= l.width*l.height || capacity < l.width*l.height) return BAD_REQUEST;
    int eligible = prepare(w,l,shape,first,seed);
    place(w,l,eligible);
    int lower = level == CUSTOM ? attempts/2 : 0;
    if (lower > 8*(l.mines-5)) lower = 8*(l.mines-5);
    for (int i = 0; i < attempts-lower; i++) {
        if (i) repair(w,eligible);
        if (prove(w,l.mines)) return publish(w,out,l,level,shape);
    }
    if (level != CUSTOM) {
        /* A bounded preset reserve. Pack mines against the far edge,
           protecting the whole opening. Still require the full proof. */
        w->recovery = 1;
        for (int i = 0; i < w->count; i++) {
            int d = first < w->count/2 ? w->count-1-i : i;
            w->map[i] = d <= l.mines && d != l.mines-2;
        }
        if (prove(w,l.mines)) return publish(w,out,l,level,shape);
    }
    for (int i = 0; i < lower; i++) {
        if (i%8 == 0) {
            w->map[frontier_mine(w,eligible)] = 0;
            l.mines--;
            w->reduced++;
        } else repair(w,eligible);
        if (prove(w,l.mines)) return publish(w,out,l,level,shape);
    }
    return UNPROVED;
}

static int ready(const Game *g, int first) {
    return g && g->needs_layout && g->board.state == READY && g->board.cells == g->cells &&
           g->board.count > 0 && g->board.count <= LIMIT && g->board.width >= 8 &&
           g->board.safe > 0 && g->board.safe < g->board.count &&
           g->board.width <= 40 && !(g->board.count%g->board.width) &&
           first >= 0 && first < g->board.count && g->cells[first].mark != FLAG && !game_full(g);
}

static int install(Game *g, int first, const uint8_t *map, int n, uint64_t now) {
    if (!ready(g,first) || n != g->board.count) return 0;
    Board next;
    int w = g->board.width;
    if (!board_init(&next,g->board.shape,w,n/w,g->scratch,960,map,n) ||
        (next.safe != g->board.safe && (g->level != CUSTOM || next.safe < g->board.safe || n-next.safe < 5)) ||
        next.cells[first].mine || next.cells[first].number) return 0;
    for (int i = 0; i < n; i++) {
        next.cells[i].mark = g->cells[i].mark;
        next.left -= next.cells[i].mark == FLAG;
        g->cells[i] = next.cells[i];
        if (g->entries) g->log[i] = (g->log[i] & ~1) | map[i];
    }
    next.cells = g->cells;
    g->board = next;
    g->needs_layout = 0;
    return game_move(g,first,OPEN,now);
}

Made game_first(Game *g, Maker *w, Opening *offer, int first, uint32_t seed, int attempts, uint64_t now) {
    if (!offer) return BAD_REQUEST;
    offer->owner = 0;
    if (!ready(g,first)) return BAD_REQUEST;
    Board *b = &g->board;
    Level l = {b->width,b->count/b->width,b->count-b->safe};
    Made result = make_board(w,&offer->layout,LIMIT,l,g->level,b->shape,first,seed,attempts);
    if (result == MADE && !install(g,first,offer->layout.map,b->count,now)) return BAD_REQUEST;
    if (result == OFFER) {
        offer->owner = g;
        offer->revision = g->revision;
    }
    return result;
}

int game_accept(Game *g, Maker *w, Opening *offer, uint64_t now) {
    if (!g || !w || !offer || offer->owner != g || g->revision != offer->revision || g->level != CUSTOM) return 0;
    Layout *l = &offer->layout;
    if (!ready(g,l->first) || l->shape != g->board.shape || l->level != CUSTOM ||
        l->size.width != g->board.width || l->size.height != g->board.count/g->board.width ||
        l->size.mines < 5 || l->size.mines >= g->board.count-g->board.safe) return 0;
    /* Recheck retained bytes without drawing another placement. */
    prepare(w,l->size,l->shape,l->first,0);
    for (int i = 0; i < w->count; i++) w->map[i] = l->map[i];
    if (!prove(w,l->size.mines)) return 0;
    if (!install(g,l->first,l->map,w->count,now)) return 0;
    offer->owner = 0;
    return 1;
}

void game_decline(Opening *offer) {
    if (offer) offer->owner = 0;
}
