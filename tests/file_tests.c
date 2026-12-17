#include "fixture.h"
#include "store_file.h"
#include <impossible/base.h>

static Game game;
static FileWork work;
static uint8_t map[100];

int im_main(void) {
    const char *path = "game.bin";
    if (im_has_argument(L"load")) {
        FileStatus status = file_load(path,&game);
        if (status != FILE_LOADED) return status;
        if (!game.board.paused || !board_pause(&game.board,0,1) ||
            board_elapsed(&game.board,1001) != 2000 || !game_move(&game,0,MARK,1002)) return 20;
        return 0;
    }
    for (int i = 0; i < 14; i++) map[i] = 1;
    if (!fixture_start(&game,board_level(EASY),EASY,0,0,map,100) || !game_move(&game,14,OPEN,10)) return 21;
    game.settings.theme = im_has_argument(L"new");
    game.extra_length = EXTRA_LIMIT;
    game.extra[0] = 1;
    game.extra[1] = (EXTRA_LIMIT-3) & 255;
    game.extra[2] = (EXTRA_LIMIT-3) >> 8;
    int loop = im_has_argument(L"loop");
    if (loop) im_print("ready\n");
    for (int i = 0; i < (loop ? 64 : 1); i++) {
        FileStatus result = file_save(path,&game,1010,&work);
        if (result != FILE_SAVED) return result;
        game.settings.theme ^= 1;
        if (loop) im_print("saved\n");
    }
    return 0;
}
