#include "engine.h"

static int32_t clamp(int32_t n, int32_t low, int32_t high) {
    return n < low ? low : n > high ? high : n;
}

Level board_level(Difficulty difficulty) {
    static const Level levels[] = {{10,10,14}, {15,13,34}, {24,16,81}};
    return levels[(unsigned)difficulty <= HARD ? difficulty : EASY];
}

Level board_custom(int32_t width, int32_t height, int32_t mines) {
    int32_t w = clamp(width,8,40), h = clamp(height,8,24);
    return (Level){w,h,clamp(mines,5,w*h*22/100)};
}

int neighbours(Shape shape, int width, int count, int i, int out[8]) {
    if ((unsigned)shape > HEXAGON || !out || width <= 0 || width > count || count > 250000 || count % width || i < 0 || i >= count) return 0;
    int x = i % width, n = 0;
    for (int dy = -1; dy <= 1; dy++) {
        int row = i + dy*width;
        if (row < 0 || row >= count) continue;
        int shifted = shape == HEXAGON && dy;
        if (x && (!shifted || !(i/width%2))) out[n++] = row-1;
        if (dy) out[n++] = row;
        if (x+1 < width && (!shifted || i/width%2)) out[n++] = row+1;
    }
    return n;
}

int board_init(Board *b, Shape shape, int32_t width, int32_t height, Cell *cells, int32_t capacity,
               const uint8_t *bitmap, int32_t length) {
    if ((unsigned)shape > HEXAGON || !b || !cells || !bitmap || width < 1 || height < 1 || width > 500 || height > 500) return 0;
    int count = width*height, mines = 0;
    if (capacity < count || length != count) return 0;
    for (int i = 0; i < count; i++) {
        if (bitmap[i] > 1) return 0;
        mines += bitmap[i];
    }
    if (mines == count) return 0;
    *b = (Board){.shape=shape, .cells=cells, .width=width, .count=count, .safe=count-mines, .left=mines, .hit=-1};
    for (int i = 0; i < count; i++) {
        int near[8], n = neighbours(b->shape,b->width,b->count,i,near);
        cells[i] = (Cell){.mine=bitmap[i]};
        for (int j = 0; j < n; j++) cells[i].number += bitmap[near[j]];
    }
    return 1;
}

Face board_face(const Board *b, int32_t i) {
    if (i < 0 || i >= b->count) return COVERED;
    const Cell *c = b->cells+i;
    if (b->state == LOST) {
        if (i == b->hit) return HIT;
        if (c->mark == FLAG && !c->mine) return WRONG;
        if (c->mine && c->mark != FLAG) return MINE;
    }
    if (c->open) return DIGIT;
    return c->mark == FLAG ? FLAGGED : c->mark == QUESTION ? UNCERTAIN : COVERED;
}

uint64_t board_elapsed(const Board *b, uint64_t now) {
    if (b->state != PLAYING || b->paused || now <= b->resumed) return b->elapsed;
    uint64_t delta = now - b->resumed;
    return delta > UINT64_MAX-b->elapsed ? UINT64_MAX : b->elapsed+delta;
}

int board_seconds(const Board *b, uint64_t now) {
    if (b->state == READY) return 0;
    uint64_t seconds = board_elapsed(b,now)/1000;
    return seconds >= 999 ? 999 : 1+(int)seconds;
}

int board_pause(Board *b, int paused, uint64_t now) {
    if (b->state != PLAYING || b->paused == !!paused || now < b->resumed) return 0;
    b->elapsed = board_elapsed(b,now);
    b->resumed = now;
    b->paused = !!paused;
    return 1;
}

/* Mark on enqueue so each cell occupies the queue at most once.
   Only a direct move or a chord can reach a mine. */
static void reveal(Board *b, int i) {
    Cell *cells = b->cells;
    int head = i;
    cells[i].next = -1;
    cells[i].open = 1;
    cells[i].mark = NONE;
    if (cells[i].mine) {
        b->hit = i;
        return;
    }
    while (head >= 0) {
        int at = head;
        head = cells[at].next;
        cells[at].next = 0;
        b->safe--;
        if (cells[at].number) continue;
        int near[8], n = neighbours(b->shape,b->width,b->count,at,near);
        for (int j = 0; j < n; j++) {
            Cell *c = cells+near[j];
            if (c->open || c->mark == FLAG) continue;
            c->open = 1;
            c->mark = NONE;
            c->next = head;
            head = near[j];
        }
    }
}

int board_allows(const Board *b, int32_t i, Move move) {
    if (i < 0 || i >= b->count || b->paused || b->state > PLAYING) return 0;
    const Cell *c = b->cells+i;
    if (move == MARK) return !c->open;
    if (move == OPEN) return !c->open && c->mark != FLAG;
    if (move != CHORD || !c->open || !c->number) return 0;
    int near[8], flags = 0, covered = 0, n = neighbours(b->shape,b->width,b->count,i,near);
    for (int j = 0; j < n; j++) {
        const Cell *target = b->cells+near[j];
        flags += target->mark == FLAG;
        covered += !target->open && target->mark != FLAG;
    }
    return flags == c->number && covered;
}

int board_move(Board *b, int32_t i, Move move, int questions, uint64_t now) {
    if (now < b->resumed || !board_allows(b,i,move)) return 0;
    Cell *c = b->cells+i;
    if (move == MARK) {
        b->left += c->mark == FLAG;
        c->mark = (uint8_t)((c->mark+1) % (questions ? 3 : 2));
        b->left -= c->mark == FLAG;
        return 1;
    }
    int near[8] = {i}, n = move == CHORD ? neighbours(b->shape,b->width,b->count,i,near) : 1;
    for (int j = 0; j < n && b->hit < 0; j++) {
        Cell *target = b->cells+near[j];
        if (!target->open && target->mark != FLAG) reveal(b,near[j]);
    }
    if (b->state == READY) {
        b->state = PLAYING;
        b->resumed = now;
    }
    if (b->hit >= 0 || !b->safe) {
        b->elapsed = board_elapsed(b,now);
        b->state = b->hit >= 0 ? LOST : CLEARED;
        if (b->state == CLEARED) {
            for (int j = 0; j < b->count; j++) if (b->cells[j].mine) b->cells[j].mark = FLAG;
            b->left = 0;
        }
    }
    return 1;
}

int board_restore(Board *b, Shape shape, Cell *cells, Level size, State state, uint64_t elapsed, const uint8_t *packed, int n) {
    uint8_t map[960];
    if (!b || !packed || n < 1 || n > 960 || (unsigned)state > LOST) return 0;
    int opened = 0, hit = -1, mines = 0, flags = 0;
    for (int i = 0; i < n; i++) {
        int v = packed[i], mark = v >> 2;
        if (mark > QUESTION || ((v & 2) && mark)) return 0;
        map[i] = v & 1;
        mines += map[i];
        flags += mark == FLAG;
        if (state == CLEARED && map[i] && mark != FLAG) return 0;
        if (v & 2) {
            if (map[i]) {
                if (hit >= 0) return 0;
                hit = i;
            } else opened++;
        }
    }
    if (size.mines != mines || (state == LOST) != (hit >= 0) ||
        (state == READY && (elapsed || opened)) || (state == PLAYING && !opened) ||
        (state == CLEARED) != (opened+mines == n)) return 0;
    if (!board_init(b,shape,size.width,size.height,cells,960,map,n)) return 0;
    b->state = state;
    b->safe -= opened;
    b->left -= flags;
    b->hit = hit;
    b->paused = state == PLAYING;
    b->elapsed = elapsed;
    for (int i = 0; i < n; i++) {
        cells[i].open = (packed[i] >> 1) & 1;
        cells[i].mark = packed[i] >> 2;
    }
    return 1;
}
