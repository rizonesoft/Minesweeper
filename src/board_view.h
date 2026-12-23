#pragma once
#include "window.h"

enum { TILE_NONE, TILE_CLUE, TILE_TARGET };
enum { HEX_PAD = 8, BOARD_TOP = 134, SIDE = 36, GAP = 3, STEP = SIDE+GAP, PAD = 6, TILE_RADIUS = 5 };

static inline int square_extent(int count) {
    return STEP*count-GAP+2*PAD;
}

static inline im_rect tile_symbol(im_rect r) {
    im_fixed side = (r.right-r.left)/2;
    im_fixed x = (r.left+r.right-side)/2, y = (r.top+r.bottom-side)/2;
    return (im_rect){x,y,x+side,y+side};
}

static inline im_fixed tile_type(const View *v, im_rect r) {
    return (r.right-r.left)*(v->game.board.shape == HEXAGON ? 48 : 55)/100;
}

enum { CAPACITY = 960 }; /* squares of the largest board */

typedef struct {
    Face face;
    int number, hint;
    Colour ink, fill;
    const char *name, *text;
    bool focused, hover, pressed;
    int share; /* of this picture, the rest is the one before */
    int from; /* tells the one before from others, 0 when none shows */
} Tile;

/* A face alone, and what its marks and the pointer make of it. */
Tile tile_look(Face face, int number);
Tile tile_state(const View *v, Tile t);
Tile motion_before(const View *v, int index);
Tile board_tile(const View *v, int index);
im_rect tile_box(const View *v, int index, im_fixed scale, int title);
int tile_hit(const View *v, int x, int y);
bool board_draw(View *v, im_surface *s, int title, bool active);
/* Which squares no longer look as in the kept pictures. False when nothing
   that is kept fits. */
bool board_changed(const View *v, bool *changed);
void square_release(View *v);
