#pragma once
#include "engine.h"

enum { HISTORY_LIMIT = 4096, ENTRY_SIZE = 10 };
enum { CUSTOM = 3, ALL_LEVELS = 3, SAVE_LIMIT = 65536, EXTRA_LIMIT = 64000 };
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
    Score scores[2][4];
    int level, practice;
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
/* New games have no mine positions until game_first. game_start loads
   an already supplied bitmap for replay and fixtures. */
int game_ready(Game *g, Level size, int level, Shape shape, int practice);
int game_start(Game *g, Level size, int level, int shape, int practice, const uint8_t *map, int n);
/* After undoing the first opening, supply a freshly proved layout for
   the new first cell. Existing pre-opening marks and undo remain live. */
int game_reopen(Game *g, int first, const uint8_t *map, int n, uint64_t now);
int game_move(Game *g, int index, Move move, uint64_t now);
int game_full(const Game *g);
int game_undo(Game *g, uint64_t now);
/* Apply a verified, ordered practice action as one undo group. */
int game_group(Game *g, const int16_t *indices, int count, Move move, uint64_t now);
int game_encode(const Game *g, uint64_t now, uint8_t *bytes, int capacity);
Decode game_decode(Game *g, const uint8_t *bytes, int length);
