#pragma once
#include "window.h"

/* Compare what is about to be drawn with the last picture, which lies in the
   same pixels, and keep it as the new last one. False when all of it has to be
   drawn. The parts that differ are in v->parts, apart from each other and in
   pixels of the page below the title bar. */
bool damage_find(View *v, const uint32_t *pixels, int width, int height, int title, bool active, bool backdrop);
/* The next picture has nothing to compare with. */
void damage_forget(View *v);
