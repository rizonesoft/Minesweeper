#pragma once
#include "reason.h"
#include "store.h"

/* Refusals retain the ReasonResult codes. Only HINT_ACTION exposes targets. */
enum { HINT_DISABLED = DEDUCED+1, HINT_FIRST, HINT_LOOK, HINT_ACTION };
typedef struct {
    int stage, clues, targets, mine;
    Rule rule;
    int16_t source[LIMIT], target[LIMIT];
    char text[256];
    const char *action;
} Hint;

/* One caller-owned workspace per session, outside the stack. */
typedef struct {
    ReasonWork solver;
    Conclusion proof;
    int8_t view[LIMIT];
    const Game *owner;
    const Hint *display;
    uint64_t revision;
    int stage;
} Practice;

int practice_ask(const Game *game, Practice *work, uint32_t budget, Hint *hint);
/* The contract's one sentence for a board that gives no answer. */
void practice_refuse(Hint *hint);
int practice_why(const Game *game, Practice *work, Hint *hint);
int practice_apply(Game *game, Practice *work, Hint *hint, uint64_t now);
