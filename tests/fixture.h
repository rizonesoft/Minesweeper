#pragma once
#include "store.h"

/* Raw layouts are available only to the test executables. */
static int fixture_start(Game *g, Level l, int level, int shape, int practice, const uint8_t *map, int n) {
    if (!g || !map || (unsigned)shape > 1 || (unsigned)practice > 1 ||
        !game_ready(g,l,level,(Shape)shape,practice) || n != l.width*l.height) return 0;
    int mines = 0;
    for (int i = 0; i < n; i++) mines += map[i];
    if (mines != l.mines || !board_init(&g->board,(Shape)shape,l.width,l.height,g->cells,960,map,n)) return 0;
    g->needs_layout = 0;
    return 1;
}
