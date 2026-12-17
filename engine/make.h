#pragma once
#include "store.h"
#include "reason.h"

enum { MAKE_LIMIT = 512 };
typedef enum { BAD_REQUEST, UNPROVED, OFFER, MADE } Made;
typedef struct {
    Level size;
    int level, first;
    Shape shape;
    uint8_t map[LIMIT];
} Layout;

/* Supply disjoint storage off the stack. The selected layout is published
   only on MADE or OFFER. Capacity is in cells. One attempt is a full proof. */
typedef struct {
    uint32_t random;
    int count, first, moves, attempts, reduced, recovery;
    int16_t order[LIMIT], queue[LIMIT], near[LIMIT][8];
    uint8_t degree[LIMIT], excluded[LIMIT], queued[LIMIT];
    uint8_t initial[LIMIT], map[LIMIT], clue[LIMIT];
    int8_t visible[LIMIT];
} Maker;

Made make_board(Maker *w, Layout *out, int capacity, Level size, int level,
                Shape shape, int first, uint32_t seed, int attempts);

/* Keep an offer with its original game until accepted or dismissed.
   The caller never has to regenerate an offered layout. */
typedef struct {
    Layout layout;
    const Game *owner;
    uint64_t revision;
} Opening;
Made game_first(Game *g, Maker *work, Opening *offer, int first, uint32_t seed, int attempts, uint64_t now);
int game_accept(Game *g, Maker *work, Opening *offer, uint64_t now);
void game_decline(Opening *offer);
