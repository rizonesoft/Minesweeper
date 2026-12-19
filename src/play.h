#pragma once
#include "window.h"

void play_cancel(View *v);
bool play_key(View *v, const im_event *event);
void play_down(View *v, const im_event *event);
void play_combine(View *v, const im_event *event, int tile);
void play_up(View *v, const im_event *event, Control over, int tile);
void play_hold(View *v);
bool play_pressed(const View *v, int index);
