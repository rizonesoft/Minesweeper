#include "reason.h"
#include "engine.h"

static ReasonWork work;
static Conclusion step;
static int8_t view[960];
static Shape shape;
static int seen[4][2];

#define REQUIRE(x) do { if (!(x)) return (__LINE__ % 250)+1; } while (0)

/* Reuse a populated result for every call, including every refusal. */
static ReasonResult checked_reason(const Position *p, ReasonWork *w, uint32_t budget, Conclusion *out) {
    const int8_t sample[] = {0,UNKNOWN};
    const Position seed = {2,1,0,sample,2,shape};
    if (reason(&seed,w,10,out) != DEDUCED || !out->kind || !out->targets || !out->clues) return -1;
    ReasonResult result = reason(p,w,budget,out);
    if (result != DEDUCED && (out->kind != NO_RULE || out->targets || out->clues)) return -1;
    for (int i = 1; i < out->targets; i++) if (out->target[i-1] >= out->target[i]) return -1;
    return result;
}

static int near(int i, int j, int width) {
    int dx = i%width-j%width, dy = i/width-j/width;
    if (shape == HEXAGON) {
        int x = 2*dx+(i/width%2)-(j/width%2);
        return x*x+3*dy*dy == 4;
    }
    return i != j && dx >= -1 && dx <= 1 && dy >= -1 && dy <= 1;
}

static int population(unsigned mask) {
    int count = 0;
    for (; mask; mask &= mask-1) count++;
    return count;
}

static int number(unsigned mask, int width, int i) {
    int count = 0;
    for (int j = 0; mask; j++, mask >>= 1) if ((mask&1) && near(i,j,width)) count++;
    return count;
}

/* Replay the supplied premises without looking at any hidden board. */
static int replay(const Position *p, const Conclusion *s) {
    int n = p->width*p->height;
    if (!s->targets || !s->kind || s->total != p->mines) return 0;
    int remaining = p->mines, groups = 0;
    unsigned links[16] = {0};
    for (int i = 0; i < n; i++) {
        if (p->visible[i] == PROVEN) remaining--;
        if (p->visible[i] < 0) continue;
        unsigned border = 0;
        for (int j = 0; j < n; j++)
            if (p->visible[j] < 0 && p->visible[j] != PROVEN && near(i,j,p->width)) border |= 1u<<j;
        for (int j = 0; j < n; j++) if (border>>j&1) links[j] |= border;
    }
    if (remaining != s->remaining) return 0;
    for (int k = 0; k < n; k++) for (int i = 0; i < n; i++)
        if (links[i]>>k&1) links[i] |= links[k];
    for (int i = 0; i < n; i++) {
        if (!links[i]) {
            if (s->group[i] != -1) return 0;
            continue;
        }
        int first = 0;
        while (!(links[i]>>first&1)) first++;
        int group = first == i ? groups++ : s->group[first];
        if (s->group[i] != group) return 0;
    }
    if (s->groups != groups) return 0;
    unsigned forced = (1u<<n)-1, possible = 0, worlds = 0;
    for (int i = 0; i < n; i++) if (s->visible[i] != p->visible[i]) return 0;
    for (unsigned m = 0; m < (1u<<n); m++) {
        int ok = s->kind != EXACT || population(m) == p->mines;
        for (int j = 0; j < n && ok; j++) {
            if (s->visible[j] >= 0 && (m>>j&1)) ok = 0;
            if (s->visible[j] == PROVEN && !(m>>j&1)) ok = 0;
        }
        for (int j = 0; j < s->clues && ok; j++) {
            int k = s->source[j];
            if (k < 0 || k >= n || s->visible[k] < 0 || number(m,p->width,k) != s->visible[k]) ok = 0;
        }
        if (ok) { worlds++; forced &= m; possible |= m; }
    }
    unsigned targets = 0;
    for (int i = 0; i < s->targets; i++) {
        int k = s->target[i];
        if (k < 0 || k >= n || (targets>>k&1) || p->visible[k] >= 0 ||
            p->visible[k] == PROVEN || p->visible[k] == PLAYER_FLAG) return 0;
        targets |= 1u<<k;
    }
    unsigned selectable = 0;
    for (int i = 0; i < n; i++) if (s->visible[i] == UNKNOWN || s->visible[i] == UNSURE) selectable |= 1u<<i;
    return worlds && targets == (selectable & (s->mine ? forced : ~possible));
}

static int oracle(Position *p) {
    int n = p->width*p->height;
    unsigned all = (1u<<n)-1, any = 0, unknown = 0;
    int valid = 0;
    for (int i = 0; i < n; i++) if (view[i] == UNKNOWN || view[i] == UNSURE) unknown |= 1u<<i;
    for (unsigned m = 0; m < (1u<<n); m++) {
        if (population(m) != p->mines) continue;
        int ok = 1, flags = 1;
        for (int k = 0; k < n && ok; k++) {
            if (view[k] >= 0 && ((m>>k&1) || number(m,p->width,k) != view[k])) ok = 0;
            if (view[k] == PROVEN && !(m>>k&1)) ok = 0;
            if (view[k] == PLAYER_FLAG && !(m>>k&1)) flags = 0;
        }
        if (ok) { any |= m; all &= m; valid |= flags; }
    }
    int8_t before[16];
    for (int i = 0; i < n; i++) before[i] = view[i];
    ReasonResult result = checked_reason(p,&work,100000,&step);
    for (int i = 0; i < n; i++) REQUIRE(before[i] == view[i]);
    if (!valid) REQUIRE(result == CONFLICT);
    else if (!(unknown & (all | ~any))) REQUIRE(result == AMBIGUOUS);
    else {
        REQUIRE(result == DEDUCED && replay(p,&step));
        REQUIRE(step.kind >= SINGLE && step.kind <= EXACT);
        seen[step.kind][step.mine]++;
        for (int k = 0; k < step.targets; k++) {
            unsigned bit = 1u<<step.target[k];
            REQUIRE(step.mine ? (all&bit) : !(any&bit));
        }
    }
    return 0;
}

static int disagreeing(void) {
    /* A zero makes the only square of a one safe. No square is left to
       try, and the mine would fit elsewhere, but the numbers disagree. */
    static const int8_t numbers[7] = {0,UNKNOWN,1,0,UNKNOWN,UNKNOWN,UNKNOWN};
    Position p = {7,1,1,view,7,shape};
    for (int i = 0; i < 7; i++) view[i] = numbers[i];
    REQUIRE(checked_reason(&p,&work,100,&step) == CONFLICT);
    return 0;
}

static int disconnected(void) {
    /* Two independent chains of the form a+b=b+c=1. A total of two
       mines forces both centres, three permits either allocation. */
    Position p = {10,1,2,view,10,shape};
    for (int i = 0; i < 10; i++) view[i] = i%5 == 1 || i%5 == 3 ? 1 : UNKNOWN;
    REQUIRE(checked_reason(&p,&work,100,&step) == DEDUCED && step.kind == EXACT);
    REQUIRE(step.groups == 2 && step.targets == 4 && !step.mine && step.remaining == 2);
    REQUIRE(step.group[0] == step.group[4] && step.group[5] == step.group[9] && step.group[4] != step.group[5]);
    REQUIRE(replay(&p,&step));
    step.target[0] = 2;
    REQUIRE(!replay(&p,&step));
    p.mines = 3;
    REQUIRE(checked_reason(&p,&work,100,&step) == AMBIGUOUS && step.kind == NO_RULE);
    p.mines = 1;
    REQUIRE(checked_reason(&p,&work,100,&step) == CONFLICT);
    p.mines = 3;
    p.width = p.capacity = 11;
    view[10] = UNKNOWN;
    REQUIRE(checked_reason(&p,&work,100,&step) == AMBIGUOUS);
    view[0] = view[5] = PLAYER_FLAG;
    REQUIRE(checked_reason(&p,&work,100,&step) == CONFLICT);
    /* All free squares, including more worlds than a 64-bit count holds. */
    p = (Position){40,24,211,view,960,shape};
    for (int i = 0; i < 960; i++) view[i] = UNKNOWN;
    REQUIRE(checked_reason(&p,&work,100,&step) == AMBIGUOUS);
    p.mines = 960;
    REQUIRE(checked_reason(&p,&work,100,&step) == DEDUCED && step.kind == EXACT && step.mine && step.targets == 960);
    return 0;
}

static int ordering(void) {
    Position p = {4,2,1,view,8,shape};
    for (int i = 0; i < 8; i++) view[i] = UNKNOWN;
    int right = shape == HEXAGON ? 6 : 2;
    int subset = shape == HEXAGON ? 5 : 1;
    view[1] = 1;
    view[right] = p.mines = 3;
    REQUIRE(checked_reason(&p,&work,1000,&step) == DEDUCED && step.kind == OVERLAP && !step.mine);
    REQUIRE(step.targets == 2 && step.target[0] == 0 && step.target[1] == 4);
    view[1] = view[right] = UNKNOWN;
    view[0] = view[subset] = p.mines = 1;
    REQUIRE(checked_reason(&p,&work,1000,&step) == DEDUCED && step.kind == OVERLAP);
    REQUIRE(step.clues == 2 && step.source[0] == 0 && step.source[1] == subset && !step.mine);
    REQUIRE(step.targets == 2 && step.target[0] == 2 && step.target[1] == 6 && replay(&p,&step));
    step.visible[subset] = 2;
    REQUIRE(!replay(&p,&step));
    view[subset] = p.mines = 3;
    REQUIRE(checked_reason(&p,&work,1000,&step) == DEDUCED && step.kind == OVERLAP && step.mine);
    REQUIRE(step.targets == 2 && replay(&p,&step));
    view[subset] = p.mines = 1;
    view[3] = 0;
    REQUIRE(checked_reason(&p,&work,1000,&step) == DEDUCED && step.kind == SINGLE && step.source[0] == 3);
    REQUIRE(replay(&p,&step));
    view[0] = view[subset] = p.mines = 0;
    REQUIRE(checked_reason(&p,&work,1000,&step) == DEDUCED && step.kind == SINGLE && step.source[0] == 0);
    view[subset] = p.mines = 4;
    REQUIRE(checked_reason(&p,&work,1000,&step) == CONFLICT);
    return 0;
}

int reason_tests(Shape geometry) {
    shape = geometry;
    for (int k = SINGLE; k <= EXACT; k++) seen[k][0] = seen[k][1] = 0;
    int adjacent[8];
    REQUIRE(!neighbours(shape,0,1,0,adjacent) && !neighbours(shape,1,1,-1,adjacent));
    REQUIRE(!neighbours(shape,2,3,0,adjacent) && !neighbours(shape,2,4,4,adjacent));
    Position border = {8,8,9,view,64,shape};
    for (int i = 0; i < 64; i++) {
        int x = i%8;
        view[i] = x < 3 ? 0 : x == 3 ? (i == 3 || i == 59 ? 2 : 3) : x == 4 ? PROVEN : UNKNOWN;
    }
    if (shape == HEXAGON) {
        for (int i = 3; i < 64; i += 8) view[i] = i/8%2 ? (i == 59 ? 2 : 3) : 1;
    }
    view[30] = 1;
    REQUIRE(checked_reason(&border,&work,1000,&step) == DEDUCED && step.kind == EXACT);
    REQUIRE(step.clues == 1 && step.source[0] == 30 && step.remaining == 1 && step.targets == (shape == HEXAGON ? 17 : 15));
    view[7] = PLAYER_FLAG;
    REQUIRE(checked_reason(&border,&work,1000,&step) == CONFLICT);
    int failure = disconnected();
    if (!failure) failure = disagreeing();
    if (!failure) failure = ordering();
    if (failure) return failure;
    Position p = {3,1,1,view,3,shape};
    view[0] = PLAYER_FLAG; view[1] = 1; view[2] = UNSURE;
    REQUIRE(checked_reason(&p,&work,100,&step) == AMBIGUOUS);
    view[2] = PLAYER_FLAG;
    REQUIRE(checked_reason(&p,&work,100,&step) == CONFLICT);
    view[0] = view[2] = UNKNOWN;
    for (int i = 0; i <= 4; i++) {
        REQUIRE(checked_reason(&p,&work,i,&step) == EXHAUSTED);
        REQUIRE(!step.kind && !step.targets && !step.clues);
    }
    view[0] = PROVEN;
    REQUIRE(checked_reason(&p,&work,100,&step) == DEDUCED && step.kind == SINGLE && !step.mine);
    REQUIRE(replay(&p,&step));
    step.clues = 0;
    REQUIRE(!replay(&p,&step));
    p.capacity = 2;
    REQUIRE(checked_reason(&p,&work,100,&step) == NO_SPACE && !step.targets);
    p.capacity = 3;
    p.mines = -1;
    REQUIRE(checked_reason(&p,&work,100,&step) == INVALID);
    p.mines = 1;
    p.shape = (Shape)2;
    REQUIRE(checked_reason(&p,&work,100,&step) == INVALID);
    p.shape = shape;
    view[0] = shape == HEXAGON ? 7 : 9;
    REQUIRE(checked_reason(&p,&work,100,&step) == INVALID);
    p.width = INT32_MAX;
    REQUIRE(checked_reason(&p,&work,100,&step) == INVALID);

    /* Every partially revealed 3 by 2 game, including incompatible totals. */
    p = (Position){3,2,0,view,6,shape};
    for (unsigned m = 0; m < 64; m++) for (unsigned opened = 0; opened < 64; opened++) {
        if (opened & m) continue;
        for (int k = 0; k < 6; k++) view[k] = opened>>k&1 ? number(m,3,k) : UNKNOWN;
        for (p.mines = 0; p.mines <= 6; p.mines++) {
            int failure = oracle(&p);
            if (failure) return failure;
        }
    }
    /* A centre with neighbours on both sides of an odd row. Include
       every arrangement, from zero to six (hex) or eight (square). */
    p = (Position){3,3,0,view,9,shape};
    for (unsigned m = 0; m < 512; m++) {
        if (m & (1u<<4)) continue;
        p.mines = population(m);
        for (int i = 0; i < 9; i++) view[i] = UNKNOWN;
        view[4] = number(m,3,4);
        int failure = oracle(&p);
        if (failure) return failure;
    }
    uint32_t seed = 19;
    p = (Position){4,2,0,view,8,shape};
    for (int trial = 0; trial < 100000; trial++) {
        seed = 1664525u*seed + 1013904223u;
        unsigned m = seed >> 24;
        p.mines = population(m);
        for (int i = 0; i < 8; i++) {
            int mode = (seed>>(i*3))&7;
            view[i] = (m>>i&1) ? (mode == 0 ? PROVEN : UNKNOWN) :
                      mode < 4 ? number(m,4,i) : mode == 4 ? UNSURE : UNKNOWN;
        }
        if (trial % 3 == 0 && view[trial%8] < 0) view[trial%8] = PLAYER_FLAG;
        int failure = oracle(&p);
        if (failure) return failure;
    }
    for (int k = SINGLE; k <= EXACT; k++) REQUIRE(seen[k][0] && seen[k][1]);
    return 0;
}
