#pragma once
#include "window.h"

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
