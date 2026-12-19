#pragma once
#include "window.h"
#include "store_file.h"

typedef struct {
    View view; /* window.user points at this first member */
    im_window *window;
    bool placement_pending, restoring;
    FileWork work;
    FileStatus status;
    Control prior;
    bool pause_pending, veil_painted, closing;
    bool archived, confirming, continuing, from_load;
} Session;

bool session_init(Session *session, im_window *window);
