#include "store_file.h"
#include "fixture.h"
#include <impossible/file.h>
#include <impossible/file_test.h>
#include <impossible/text.h>

static Game game, loaded;
static FileWork work;

#define CHECK(test) do { if (!(test)) { im_print(#test "\n"); return 1; } } while (0)

static void fail_verification(im_file_tx_stage stage, const char *target, const char *part, void *user) {
    (void)target; (void)part; (void)user;
    if (stage == IM_FILE_TX_AFTER_PUBLISH_BEFORE_RETURN)
        im_file_test_fail_next(IM_FILE_FAULT_READ_ALLOC,0);
}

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
    CHECK(file_save(&game,0,&work) == FILE_NO_MEMORY && !work.unverified);
    char *dir = NULL, *before = NULL, *after = NULL;
    size_t old_size = 0, new_size = 0;
    im_text path = {0};
    CHECK(im_app_data_dir("Minesweeper",&dir) == IM_OK);
    im_add(&path,dir);
    im_add(&path,"\\game.bin");
    im_free(dir);
    CHECK(!path.failed && im_read(path.data,SAVE_MAX,&before,&old_size) == IM_OK);
    game.settings.theme = 0;
    im_file_test_fail_next(IM_FILE_FAULT_DISK_FULL,0);
    CHECK(file_save(&game,0,&work) == FILE_WRITE_ERROR && !work.unverified);
    CHECK(im_file_test_get_stats().disk_full_partial_bytes > 0);
    CHECK(im_read(path.data,SAVE_MAX,&after,&new_size) == IM_OK);
    CHECK(new_size == old_size && !memcmp(before,after,old_size));
    im_free(before);
    im_free(after);
    im_text_free(&path);
    CHECK(file_load(&loaded) == FILE_LOADED && loaded.settings.theme == 1);
    CHECK(file_save(&game,0,&work) == FILE_SAVED);
    CHECK(file_load(&loaded) == FILE_LOADED && loaded.settings.theme == 0);
    /* The first save after a menu's entry replaced the game. */
    CHECK(game_ready(&game,board_level(MEDIUM),MEDIUM,HEXAGON,false));
    const im_file_fault_kind interrupted[] = {IM_FILE_FAULT_DISK_FULL,IM_FILE_FAULT_WRITE,
        IM_FILE_FAULT_FLUSH,IM_FILE_FAULT_REPLACE,IM_FILE_FAULT_ABANDON_BEFORE_REPLACE};
    for (unsigned i = 0; i < sizeof interrupted/sizeof *interrupted; i++) {
        im_file_test_reset();
        im_file_test_fail_next(interrupted[i],0);
        CHECK(file_save(&game,0,&work) == FILE_WRITE_ERROR && !work.unverified);
        CHECK(file_load(&loaded) == FILE_LOADED && loaded.level == EASY && loaded.board.shape == SQUARE &&
              loaded.board.count == 100);
    }
    im_file_test_reset();
    CHECK(file_save(&game,0,&work) == FILE_SAVED && file_load(&loaded) == FILE_LOADED);
    CHECK(loaded.level == MEDIUM && loaded.board.shape == HEXAGON && loaded.board.count == 195);
    /* Maximum-size practice save with CST1, WND1, and full extensions through real file faults. */
    CHECK(game_ready(&game,(Level){40,24,211},CUSTOM,HEXAGON,true));
    for (int i = 0; i < HISTORY_LIMIT; i++) CHECK(game_move(&game,0,MARK,i));
    game.extra_length = EXTRA_LIMIT;
    game.extra[0] = 1;
    game.extra[1] = (EXTRA_LIMIT-3) & 255;
    game.extra[2] = (EXTRA_LIMIT-3) >> 8;
    game.extra[EXTRA_LIMIT-1] = 23;
    game.custom = (Level){26,18,77};
    game.placement = (SavedWindow){12,24,640,480,96,false,false};
    CHECK(file_save(&game,5000,&work) == FILE_SAVED);
    CHECK(file_load(&loaded) == FILE_LOADED && loaded.custom.width == 26 && loaded.custom.height == 18 &&
          loaded.custom.mines == 77 && loaded.placement.width == 640 && loaded.extra[EXTRA_LIMIT-1] == 23);
    game.custom = (Level){12,10,20};
    im_file_test_fail_next(IM_FILE_FAULT_DISK_FULL,0);
    CHECK(file_save(&game,5000,&work) == FILE_WRITE_ERROR && !work.unverified);
    CHECK(file_load(&loaded) == FILE_LOADED && loaded.custom.width == 26 && loaded.custom.height == 18 &&
          loaded.custom.mines == 77);
    im_file_test_fail_next(IM_FILE_FAULT_REPLACE,0);
    CHECK(file_save(&game,5000,&work) == FILE_WRITE_ERROR && !work.unverified);
    CHECK(file_load(&loaded) == FILE_LOADED && loaded.custom.width == 26 && loaded.custom.height == 18 &&
          loaded.custom.mines == 77);
    im_file_test_set_observer(fail_verification,NULL);
    game.settings.theme = 2;
    CHECK(file_save(&game,5000,&work) == FILE_NO_MEMORY && work.unverified);
    im_file_test_set_observer(NULL,NULL);
    CHECK(file_load(&loaded) == FILE_LOADED && loaded.settings.theme == 2 && loaded.custom.width == 12 &&
          loaded.custom.height == 10 && loaded.custom.mines == 20);
    loaded.settings.theme = 0;
    CHECK(file_save(&loaded,5000,&work) == FILE_SAVED);
    CHECK(file_save(&game,5000,&work) == FILE_SAVED && !work.unverified);
    CHECK(file_load(&loaded) == FILE_LOADED && loaded.settings.theme == 2);
    /* Record-win TLV, CST1, WND1, and full unknown extensions through production writer, verifier, and reader. */
    Level hard = board_level(HARD);
    int total = hard.width*hard.height;
    uint8_t map[384];
    CHECK(total <= (int)sizeof map);
    for (int i = 0; i < total; i++) map[i] = i < hard.mines;
    memset(&game,0,sizeof game);
    CHECK(fixture_start(&game,hard,HARD,HEXAGON,0,map,total));
    for (int i = hard.mines; i < total && game.board.state <= PLAYING; i++)
        if (!game.cells[i].open) CHECK(game_move(&game,i,OPEN,5000));
    CHECK(game.board.state == CLEARED && game.new_best);
    game.extra_length = EXTRA_LIMIT;
    game.extra[0] = 1;
    game.extra[1] = (EXTRA_LIMIT-3) & 255;
    game.extra[2] = (EXTRA_LIMIT-3) >> 8;
    game.extra[EXTRA_LIMIT-1] = 42;
    game.custom = (Level){26,18,77};
    game.placement = (SavedWindow){12,24,640,480,96,false,false};
    im_file_test_reset();
    CHECK(file_save(&game,5000,&work) == FILE_SAVED && !work.unverified);
    CHECK(file_load(&loaded) == FILE_LOADED && loaded.new_best &&
          loaded.custom.width == 26 && loaded.custom.height == 18 && loaded.custom.mines == 77 &&
          loaded.placement.width == 640 && loaded.extra_length == EXTRA_LIMIT && loaded.extra[EXTRA_LIMIT-1] == 42);
    game.custom = (Level){12,10,20};
    im_file_test_fail_next(IM_FILE_FAULT_DISK_FULL,0);
    CHECK(file_save(&game,5000,&work) == FILE_WRITE_ERROR && !work.unverified);
    CHECK(file_load(&loaded) == FILE_LOADED && loaded.new_best &&
          loaded.custom.width == 26 && loaded.custom.height == 18 && loaded.custom.mines == 77 &&
          loaded.placement.width == 640 && loaded.extra_length == EXTRA_LIMIT && loaded.extra[EXTRA_LIMIT-1] == 42);
    im_file_test_fail_next(IM_FILE_FAULT_REPLACE,0);
    CHECK(file_save(&game,5000,&work) == FILE_WRITE_ERROR && !work.unverified);
    CHECK(file_load(&loaded) == FILE_LOADED && loaded.new_best &&
          loaded.custom.width == 26 && loaded.custom.height == 18 && loaded.custom.mines == 77 &&
          loaded.placement.width == 640 && loaded.extra_length == EXTRA_LIMIT && loaded.extra[EXTRA_LIMIT-1] == 42);
    im_file_test_set_observer(fail_verification,NULL);
    game.settings.theme = 1;
    CHECK(file_save(&game,5000,&work) == FILE_NO_MEMORY && work.unverified);
    im_file_test_set_observer(NULL,NULL);
    CHECK(file_load(&loaded) == FILE_LOADED && loaded.new_best && loaded.settings.theme == 1 &&
          loaded.custom.width == 12 && loaded.custom.height == 10 && loaded.custom.mines == 20 &&
          loaded.extra_length == EXTRA_LIMIT && loaded.extra[EXTRA_LIMIT-1] == 42);
    CHECK(file_save(&game,5000,&work) == FILE_SAVED && !work.unverified);
    CHECK(file_load(&loaded) == FILE_LOADED && loaded.new_best && loaded.settings.theme == 1 &&
          loaded.custom.width == 12 && loaded.custom.height == 10 && loaded.custom.mines == 20);
    return 0;
}
