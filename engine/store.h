#pragma once
#include "engine.h"

enum { CUSTOM = 3, ALL_LEVELS = 3, SAVE_LIMIT = 65536, EXTRA_LIMIT = 64000 };
typedef struct {
    uint32_t games, wins, streak, longest, best;
    uint64_t seconds;
} Score;
typedef struct { uint8_t theme, questions, timer, sounds, animations; } Settings;

/* Contains a self-reference. Use game_decode to restore into another address. */
typedef struct {
    Board board;
    Cell cells[960];
    Settings settings;
    Score scores[2][4];
    int level, shape, practice;
    uint16_t extra_length;
    uint8_t extra[EXTRA_LIMIT];
} Game;
typedef enum { SAVE_OK, SAVE_DAMAGED, SAVE_NEWER } Decode;

uint32_t average_time(const Score *score);
uint32_t win_percent(const Score *score);
/* Start with a zero-initialized Game. Starting another board retains scores and settings. */
int game_start(Game *g, Level size, int level, int shape, int practice, const uint8_t *map, int n);
int game_move(Game *g, int index, Move move, uint64_t now);
int game_encode(const Game *g, uint64_t now, uint8_t *bytes, int capacity);
Decode game_decode(Game *g, const uint8_t *bytes, int length);
