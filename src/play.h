#pragma once
#include "window.h"

void play_cancel(View *v);
/* A move that the board has taken: its squares follow in a wave, and it makes
   one sound. Before it so many squares without a mine were covered. */
void play_moved(View *v, const int16_t *origin, int origins, int safe);
Setup game_setup(const View *v);
void game_replace(View *v, Setup next, const char *question);
void game_begin(View *v);
bool play_key(View *v, const im_event *event);
void play_down(View *v, const im_event *event);
void play_combine(View *v, const im_event *event, int tile);
void play_up(View *v, const im_event *event, Control over, int tile);
void play_hold(View *v);
bool play_pressed(const View *v, int index);
