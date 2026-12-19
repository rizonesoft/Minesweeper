#include "store_file.h"
#include <impossible/file_test.h>

static Game game, loaded;
static FileWork work;

#define CHECK(test) do { if (!(test)) { im_print(#test "\n"); return 1; } } while (0)

int im_main(void) {
    if (!im_has_argument(L"isolated-profile")) return 24;
    CHECK(game_ready(&game,board_level(EASY),EASY,SQUARE,false));
    bool archived = false;
    im_file_test_fail_next(IM_FILE_FAULT_FLUSH,0);
    CHECK(file_save_recovering(&game,0,&work,&archived) == FILE_WRITE_ERROR && archived);
    CHECK(file_save_recovering(&game,0,&work,&archived) == FILE_SAVED && !archived);
    game.settings.theme = 1;
    const im_file_fault_kind failures[] = {IM_FILE_FAULT_WRITE,IM_FILE_FAULT_WRITE_ZERO,
        IM_FILE_FAULT_FLUSH,IM_FILE_FAULT_REPLACE,IM_FILE_FAULT_ABANDON_BEFORE_REPLACE};
    for (unsigned i = 0; i < sizeof failures/sizeof *failures; i++) {
        im_file_test_reset();
        im_file_test_fail_next(failures[i],0);
        CHECK(file_save(&game,0,&work) == FILE_WRITE_ERROR);
        CHECK(file_load(&loaded) == FILE_LOADED && loaded.settings.theme == 0);
    }
    im_file_test_fail_next(IM_FILE_FAULT_READ_ALLOC,0);
    CHECK(file_load(&loaded) == FILE_NO_MEMORY);
    im_file_test_fail_next(IM_FILE_FAULT_READ_ALLOC,0);
    CHECK(file_save(&game,0,&work) == FILE_NO_MEMORY);
    CHECK(file_load(&loaded) == FILE_LOADED && loaded.settings.theme == 0);
    im_file_test_reset();
    im_file_test_fail_next(IM_FILE_FAULT_WRITE_SHORT,0);
    CHECK(file_save(&game,0,&work) == FILE_SAVED);
    CHECK(im_file_test_get_stats().write_calls >= 2);
    CHECK(file_load(&loaded) == FILE_LOADED && loaded.settings.theme == 1);
    im_file_test_fail_next(IM_FILE_FAULT_STAGE_EXISTS,0);
    CHECK(file_save(&game,0,&work) == FILE_SAVED);
    CHECK(im_file_test_get_stats().collision_retries == 1);
    im_file_test_fail_next(IM_FILE_FAULT_READ_ALLOC,1);
    game.settings.theme = 2;
    CHECK(file_save(&game,0,&work) == FILE_NO_MEMORY && work.unverified);
    CHECK(file_load(&loaded) == FILE_LOADED && loaded.settings.theme == 2);
    CHECK(file_save(&game,0,&work) == FILE_SAVED && !work.unverified);
    return 0;
}
