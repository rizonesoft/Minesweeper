#pragma once
#include "engine.h"

/* Only visible information crosses this boundary. PROVEN is a previously
   established mine, never a player's unsupported guess. */
enum { UNKNOWN = -1, PROVEN = -2, PLAYER_FLAG = -3, UNSURE = -4, LIMIT = 960 };
typedef struct {
    int width, height, mines;
    const int8_t *visible; /* clue 0..8 on squares, 0..6 on hexagons, or a mark above */
    int capacity;
    Shape shape;
} Position;

typedef enum { INVALID, NO_SPACE, EXHAUSTED, CONFLICT, AMBIGUOUS, DEDUCED } ReasonResult;
typedef enum { NO_RULE, SINGLE, OVERLAP, EXACT } Rule;
typedef struct {
    Rule kind;
    int mine, targets, clues, total, remaining, groups;
    int16_t target[LIMIT], source[LIMIT], group[LIMIT];
    int8_t visible[LIMIT];
} Conclusion;

typedef struct { int count, need, cell[8]; } Fact;
typedef struct {
    uint32_t unspent; /* Remaining assignment budget after a deduction. */
    Fact fact[LIMIT];
    int order[LIMIT], begin[LIMIT+1], choice[LIMIT], used[LIMIT], left[LIMIT];
    int links[LIMIT][8], degree[LIMIT], group[LIMIT];
    uint8_t settled[LIMIT]; /* cells with one value wherever the clues hold */
    /* Feasible local totals, cell values by total, and prefix sums. */
    uint8_t totals[LIMIT][LIMIT+1], values[LIMIT][LIMIT+1], prefix[LIMIT+1][LIMIT+1];
    uint8_t suffix[LIMIT+1], previous[LIMIT+1], possible[LIMIT];
} ReasonWork;

/* Use separate caller-owned storage for each argument. Put the workspace
   outside the stack. Budget counts tentative cell assignments,
   one for each cell that needs no trial. A result
   other than DEDUCED has no targets, clues or rule. */
ReasonResult reason(const Position *position, ReasonWork *work, uint32_t budget, Conclusion *out);

/* Only after DEDUCED and for an unknown cell in that position. */
int reason_certain_mine(const ReasonWork *work, int index);

/* Single-clue proof for a consistent position containing only revealed
   clues, UNKNOWN and already proven mines. Returns -1 when undecided. */
int reason_single(int need, int covered);
