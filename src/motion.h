#pragma once
#include "window.h"

enum { MOVED = 256 }; /* all of a fade */

/* What each square looks like before an event that may play. */
void motion_watch(View *v);
/* The board has just changed. The squares that differ from what was watched
   follow in a wave from the nearest of these. A lost game's starts at its mine. */
void motion_play(View *v, const int16_t *origin, int origins);
void motion_end(View *v);
/* End a motion that is over or not wanted. Returns how long until the next
   frame of one that goes on, and 0 without one. */
uint32_t motion_next(View *v, bool wanted);
/* How much of its new picture a square shows. */
bool motion_moves(const View *v, int index);
int motion_share(const View *v, int index);
