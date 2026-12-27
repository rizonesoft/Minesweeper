#pragma once
#include "engine.h"

enum { HISTORY_LIMIT = 4096, ENTRY_SIZE = 10 };
enum { CUSTOM = 3, ALL_LEVELS = 3, EXTRA_LIMIT = 64000 };
/* Header and scores, log count, initial and current cells, actions, extensions, CRC. */
enum { SAVE_LIMIT = 250+2+2*960+ENTRY_SIZE*HISTORY_LIMIT+EXTRA_LIMIT+4 };
enum { PLACEMENT_BYTES = 22, SAVE_WITH_PLACEMENT = SAVE_LIMIT+PLACEMENT_BYTES };
enum { CUSTOM_BYTES = 11, SAVE_MAX = SAVE_WITH_PLACEMENT+CUSTOM_BYTES };
typedef struct {
    int32_t left, top;
    uint16_t width, height, dpi;
    bool maximized, unfitted; /* unfitted: the next restore gives it the size of its board */
} SavedWindow;

typedef struct {
    uint32_t games, wins, streak, longest, best;
    uint64_t seconds;
} Score;
typedef struct { uint8_t theme, questions, timer, sounds, animations; } Settings;

/* Contains a self-reference. Use game_decode to restore into another address. */
typedef struct {
    Board board;
    Cell cells[960], scratch[960];
    Settings settings;
    SavedWindow placement;
    Level custom;
    Score scores[2][4];
    int level, practice;
    bool new_best;
    int needs_layout; /* 0 dealt, 1 after undo, 2 before placement */
    uint64_t revision;
    uint16_t entries;
    /* Initial packed cells followed by ten bytes per accepted submove. */
    uint8_t log[960+ENTRY_SIZE*HISTORY_LIMIT];
    uint16_t extra_length;
    uint8_t extra[EXTRA_LIMIT];
} Game;
typedef enum { SAVE_OK, SAVE_DAMAGED, SAVE_UNSUPPORTED } Decode;

uint32_t average_time(const Score *score);
uint32_t win_percent(const Score *score);
/* Start with a zero-initialized Game. Starting another board retains scores and settings. */
/* New games have no mine positions until game_first. */
int game_ready(Game *g, Level size, int level, Shape shape, int practice);
int game_move(Game *g, int index, Move move, uint64_t now);
/* Clear the scores of one shape. */
void game_forget(Game *g, Shape shape);
int game_full(const Game *g);
int game_undo(Game *g, uint64_t now);
/* Apply a verified, ordered practice action as one undo group. */
int game_group(Game *g, const int16_t *indices, int count, Move move, uint64_t now);
int game_encode(const Game *g, uint64_t now, uint8_t *bytes, int capacity);
Decode game_decode(Game *g, const uint8_t *bytes, int length);
