#include "fixture.h"
#include "store_file.h"
#include <impossible/file.h>

static Game game;
static FileWork work;
static uint8_t map[100];

int im_main(void) {
    if (!im_has_argument(L"isolated-profile")) return 24;
    if (im_has_argument(L"wait")) {
        im_print("ready\n");
        char *input = NULL;
        size_t length = 0;
        im_result result = im_read_input(4,&input,&length);
        im_free(input);
        if (result != IM_OK) return 22;
    }
    if (im_has_argument(L"load")) {
        game.settings.theme = 1;
        game.extra_length = 1;
        FileStatus status = file_load(&game);
        if ((status == FILE_ARCHIVED || status == FILE_MISSING) &&
            (game.board.state != READY || game.board.cells != game.cells || game.level != EASY ||
             game.extra_length || game.settings.theme || !game.settings.questions || !game.settings.timer ||
             game.settings.sounds || !game.settings.animations)) return 23;
        if (status != FILE_LOADED) return status;
        if (!game.board.paused || !board_pause(&game.board,0,1) ||
            board_elapsed(&game.board,1001) != 2000 || !game_move(&game,0,MARK,1002)) return 20;
        return 0;
    }
    for (int i = 0; i < 14; i++) map[i] = 1;
    if (!fixture_start(&game,board_level(EASY),EASY,0,0,map,100) || !game_move(&game,14,OPEN,10)) return 21;
    /* The game that a menu's entry puts in the place of the one in play. */
    if (im_has_argument(L"chosen") && !game_ready(&game,board_level(MEDIUM),MEDIUM,HEXAGON,0)) return 21;
    game.settings.theme = im_has_argument(L"new");
    game.extra_length = EXTRA_LIMIT;
    game.extra[0] = 1;
    game.extra[1] = (EXTRA_LIMIT-3) & 255;
    game.extra[2] = (EXTRA_LIMIT-3) >> 8;
    if (im_has_argument(L"retry")) {
        bool archived;
        FileStatus status = file_save_recovering(&game,1010,&work,&archived);
        if (archived) return status == FILE_SAVED ? 25 : 26;
        return status == FILE_SAVED ? 0 : status;
    }
    int loop = im_has_argument(L"loop");
    if (loop) im_print("ready\n");
    for (int i = 0; i < (loop ? 64 : 1); i++) {
        FileStatus result = file_save(&game,1010,&work);
        if (result != FILE_SAVED) return result;
        game.settings.theme ^= 1;
        if (loop) im_print("saved\n");
    }
    return 0;
}
