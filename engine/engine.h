#pragma once
#include <stdint.h>

int32_t engine_version(void);

typedef enum { SQUARE, HEXAGON } Shape;
typedef enum { EASY, MEDIUM, HARD } Difficulty;
typedef enum { NONE, FLAG, QUESTION } Mark;
typedef enum { READY, PLAYING, CLEARED, LOST } State;
typedef enum { OPEN, MARK, CHORD } Move;
typedef enum { COVERED, FLAGGED, UNCERTAIN, DIGIT, HIT, MINE, WRONG } Face;

typedef struct { int32_t width, height, mines; } Level;
typedef struct {
    uint8_t mine, number, open, mark;
    int32_t next; /* Intrusive queue during expansion. */
} Cell;

/* Caller owns the cells for the life of the board. Only board functions
   mutate this state. Pass monotonic milliseconds, excluding no pauses. */
typedef struct {
    Cell *cells;
    int32_t width, count, safe, left, hit;
    Shape shape;
    State state;
    int paused;
    uint64_t elapsed, resumed;
} Board;

Level board_level(Difficulty difficulty);
Level board_custom(int32_t width, int32_t height, int32_t mines);
/* The supplied bitmap and destination must be disjoint. Generation and
   player-facing size limits are separate from this low-level constructor. */
int board_init(Board *b, Shape shape, int32_t width, int32_t height, Cell *cells, int32_t capacity,
               const uint8_t *bitmap, int32_t length);
/* Whether this move would change the board. */
int board_allows(const Board *b, int32_t i, Move move);
int board_move(Board *b, int32_t index, Move move, int questions, uint64_t now);
Face board_face(const Board *b, int32_t index);
int board_pause(Board *b, int paused, uint64_t now);
uint64_t board_elapsed(const Board *b, uint64_t now);
int board_seconds(const Board *b, uint64_t now);
int neighbours(Shape shape, int width, int count, int i, int out[8]);

/* Rebuild from compact cells (bit 0 mine, bit 1 open, bits 2 and 3 mark).
   As with board_init, the caller supplies disjoint storage. */
int board_restore(Board *b, Shape shape, Cell *cells, Level size, State state, uint64_t elapsed, const uint8_t *packed, int n);

/* Board-local coordinates in 1/4000 logical pixels, after padding.
   Tile size is an integer width in logical pixels from 1 through 256. */
typedef struct { int x, y, w, h; } HexBox;
typedef enum { GO_LEFT, GO_RIGHT, GO_UP, GO_DOWN } Arrow;
int hex_box(int width, int count, int size, int index, HexBox *out);
/* x and y are scaled board-local coordinates with the given common denominator. */
int hex_hit_scaled(int width, int count, int size, int64_t x, int64_t y, int scale);
int hex_hit(int width, int count, int size, int x, int y);
/* Invalid input returns -1. An arrow at an edge keeps the current index.
   Vertical arrows keep the column. Shift selects the other diagonal. */
int hex_arrow(int width, int count, int index, Arrow key, int shift);
