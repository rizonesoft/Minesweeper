#pragma once
#include "window.h"

enum { BOARD_TOP = 134, SIDE = 36, GAP = 3, STEP = SIDE+GAP, PAD = 6, TILE_RADIUS = 5 };

static inline int square_extent(int count) {
    return STEP*count-GAP+2*PAD;
}

static inline im_rect square_symbol(im_rect r) {
    return im_inset(r,(r.right-r.left)/4);
}

static inline im_fixed square_type(im_rect r) {
    return (r.right-r.left)*55/100;
}

typedef struct {
    Face face;
    int number;
    Colour ink, fill;
    const char *name, *text;
    bool focused, hover, pressed;
} Tile;

Tile square_tile(const View *v, int index);
im_rect square_box(const View *v, int index, im_fixed scale, int title);
int square_hit(const View *v, int x, int y);
bool square_draw(View *v, im_surface *s, int title, bool active);
void square_release(View *v);
