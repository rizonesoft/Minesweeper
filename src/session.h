#pragma once
#include "window.h"
#include "store_file.h"

typedef struct {
    View view; /* window.user points at this first member */
    im_window *window;
    bool restoring;
    FileWork work;
    FileStatus status;
    Control prior;
    bool archived, confirming, continuing, from_load;
} Session;

bool session_init(Session *session, im_window *window);
