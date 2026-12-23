#include "motion.h"
#include "board_view.h"
#include "play.h"

enum { STILL = UINT16_MAX, FRAME = 16, FACE = 7, SUNK = 8, HINT_BIT = 4,
       PACE = 18, LATEST = 150, FADE = 100, END_LATEST = 400, END_FADE = 200 };

void motion_watch(View *v) {
    const Board *b = &v->game.board;
    for (int i = 0; i < b->count; i++)
        v->motion.seen[i] = (uint8_t)(board_face(b,i) | (play_pressed(v,i) ? SUNK : 0) | v->tile_hint[i]<<HINT_BIT);
}

void motion_end(View *v) {
    v->motion.length = 0;
}

static uint32_t root(uint64_t n) {
    uint64_t r = 0;
    for (uint64_t bit = 1ull<<31; bit; bit >>= 1) if ((r+bit)*(r+bit) <= n) r += bit;
    return (uint32_t)r;
}

void motion_play(View *v, const int16_t *origin, int origins) {
    Motion *m = &v->motion;
    const Board *b = &v->game.board;
    bool over = b->state >= CLEARED, opened = false;
    int16_t hit = (int16_t)b->hit;
    if (b->state == LOST) {
        origin = &hit;
        origins = 1;
    }
    static uint32_t away[sizeof m->turn/sizeof *m->turn];
    uint32_t farthest = 0, nearest = UINT32_MAX;
    for (int i = 0; i < b->count; i++) {
        Face face = board_face(b,i);
        m->turn[i] = STILL;
        m->was[i] = m->seen[i];
        if (face == (Face)(m->was[i] & FACE)) continue;
        opened |= face == DIGIT || over;
        m->turn[i] = 0;
        im_rect r = tile_box(v,i,IM_ONE,0);
        uint64_t least = UINT64_MAX;
        for (int j = 0; j < origins; j++) {
            im_rect o = tile_box(v,origin[j],IM_ONE,0);
            int64_t x = ((int64_t)r.left+r.right-o.left-o.right)/2, y = ((int64_t)r.top+r.bottom-o.top-o.bottom)/2;
            uint64_t square = (uint64_t)(x*x+y*y);
            if (square < least) least = square;
        }
        away[i] = root(least);
        if (away[i] > farthest) farthest = away[i];
        /* An empty square that was held down looks the same when it is open. */
        bool shows = face != DIGIT || b->cells[i].number || !(m->was[i] & SUNK);
        if (shows && away[i] < nearest) nearest = away[i];
    }
    motion_end(v);
    if (!opened) return; /* a mark, or nothing */
    /* The first picture answers the input, so the wave starts at the nearest square that shows something new. */
    if (nearest > farthest) nearest = 0;
    for (int i = 0; i < b->count; i++) away[i] = away[i] > nearest ? away[i]-nearest : 0;
    farthest -= nearest;
    /* So many milliseconds for so far, unless the last would come too late. */
    im_rect r = tile_box(v,0,IM_ONE,0);
    uint64_t time = PACE, way = (uint64_t)(r.right-r.left);
    if (farthest && (over || farthest*time > LATEST*way)) {
        time = over ? END_LATEST : LATEST;
        way = farthest;
    }
    for (int i = 0; i < b->count; i++) if (m->turn[i] != STILL) m->turn[i] = (uint16_t)(away[i]*time/way);
    m->fade = over ? END_FADE : FADE;
    m->length = (uint32_t)(farthest*time/way)+m->fade;
    m->start = v->now;
}

uint32_t motion_next(View *v, bool wanted) {
    Motion *m = &v->motion;
    if (!m->length) return 0;
    uint64_t gone = v->now-m->start;
    if (!wanted || gone >= m->length) {
        motion_end(v);
        return 0;
    }
    uint32_t left = m->length-(uint32_t)gone;
    return left < FRAME ? left : FRAME;
}

bool motion_moves(const View *v, int index) {
    return v->motion.length && v->motion.turn[index] != STILL;
}

int motion_share(const View *v, int index) {
    const Motion *m = &v->motion;
    if (!motion_moves(v,index)) return MOVED;
    uint64_t gone = v->now-m->start, turn = m->turn[index];
    if (gone < turn) return 0;
    /* A fade begins one frame in: at its very start the square looks as it did before. */
    return gone-turn >= m->fade ? MOVED : (int)((gone-turn+FRAME)*MOVED/(m->fade+FRAME));
}

/* The square as it was, under the focus ring and the pointer of now. */
Tile motion_before(const View *v, int index) {
    int was = v->motion.was[index];
    Tile now = board_tile(v,index), t = tile_look((Face)(was & FACE),0);
    t.hint = was>>HINT_BIT;
    t.focused = now.focused;
    t.pressed = was & SUNK;
    t.hover = !t.pressed && index == v->tile_hover;
    return tile_state(v,t);
}
