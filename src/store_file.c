#include "store_file.h"
#include <impossible/file.h>
#include <impossible/text.h>

static FileStatus failure(im_result result, FileStatus other) {
    if (result == IM_NO_MEMORY) return FILE_NO_MEMORY;
    if (result == IM_BUSY) return FILE_BUSY;
    return other;
}

/* Keep the absolute target and its sidecar guard together. Never use the
   process working directory, even if the user's profile is unavailable. */
static im_result acquire(im_file_lock **lock, uint32_t wait_ms) {
    char *directory = NULL;
    im_result result = im_app_data_dir("Minesweeper",&directory);
    if (result != IM_OK) return result;
    im_text path = {0};
    im_add(&path,directory);
    im_add(&path,"\\game.bin");
    im_free(directory);
    result = path.failed ? IM_NO_MEMORY : im_file_lock_acquire(path.data,wait_ms,lock);
    im_text_free(&path);
    return result;
}

static FileStatus inspect(const char *path, Game *game) {
    char *data = NULL;
    size_t length = 0;
    im_result result = im_read(path,SAVE_WITH_PLACEMENT,&data,&length);
    if (result == IM_MISSING) return FILE_MISSING;
    if (result == IM_TOO_LARGE) return FILE_UNSUPPORTED;
    if (result != IM_OK) return failure(result,FILE_READ_ERROR);
    Decode read = game_decode(game,(const uint8_t *)data,(int)length);
    im_free(data);
    if (read == SAVE_UNSUPPORTED) return FILE_UNSUPPORTED;
    return read == SAVE_OK ? FILE_LOADED : FILE_DAMAGED;
}

static FileStatus quarantine(const char *path) {
    for (int i = 0; i < 1000; i++) {
        im_text archive = {0};
        im_add(&archive,path);
        im_add(&archive,".damaged");
        if (i) {
            im_add(&archive,".");
            im_add_number(&archive,i,1);
        }
        im_result moved = archive.failed ? IM_NO_MEMORY : im_move(path,archive.data);
        im_text_free(&archive);
        if (moved == IM_OK) return FILE_ARCHIVED;
        if (moved != IM_EXISTS) return failure(moved,FILE_ARCHIVE_ERROR);
    }
    return FILE_ARCHIVE_ERROR;
}

FileStatus file_load(Game *game) {
    if (!game) return FILE_READ_ERROR;
    im_file_lock *lock = NULL;
    im_result result = acquire(&lock,2000);
    if (result != IM_OK) return failure(result,FILE_READ_ERROR);
    const char *path = im_file_lock_path(lock);
    FileStatus status = inspect(path,game);
    if (status == FILE_DAMAGED) status = quarantine(path);
    im_file_lock_release(lock);
    if (status == FILE_MISSING || status == FILE_ARCHIVED) {
        memset(game,0,sizeof *game);
        game->settings = (Settings){.questions=1, .timer=1, .animations=1};
        game_ready(game,board_level(EASY),EASY,SQUARE,false);
    }
    return status;
}

static FileStatus replace_game(im_file_lock *lock, FileWork *work, int n, bool *archived) {
    const char *path = im_file_lock_path(lock);
    FileStatus status = inspect(path,&work->previous);
    if (status == FILE_DAMAGED && archived) {
        status = quarantine(path);
        if (status != FILE_ARCHIVED) return status;
        *archived = true;
        status = FILE_MISSING;
    }
    if (status != FILE_MISSING && status != FILE_LOADED) return status;
    im_result result = im_file_lock_write(lock,work->bytes,n,status == FILE_LOADED);
    if (result != IM_OK) return failure(result,FILE_WRITE_ERROR);
    work->unverified = true;
    char *saved = NULL;
    size_t length = 0;
    result = im_read(path,SAVE_WITH_PLACEMENT,&saved,&length);
    if (result != IM_OK) return failure(result,FILE_READ_ERROR);
    bool same = length == (size_t)n && !memcmp(saved,work->bytes,length);
    im_free(saved);
    work->unverified = !same;
    return same ? FILE_SAVED : FILE_WRITE_ERROR;
}

FileStatus file_save_recovering(const Game *game, uint64_t now, FileWork *work, bool *archived) {
    if (work) work->unverified = false;
    if (archived) *archived = false;
    if (!game || !work || game == &work->previous) return FILE_WRITE_ERROR;
    int n = game_encode(game,now,work->bytes,SAVE_WITH_PLACEMENT);
    if (!n) return FILE_WRITE_ERROR;
    im_file_lock *lock = NULL;
    /* A paused board must not wait behind another instance before the
       veil can paint. A busy guard leaves the save pending for Retry. */
    im_result result = acquire(&lock,game->board.paused ? 0 : 2000);
    if (result != IM_OK) return failure(result,FILE_WRITE_ERROR);
    FileStatus status = replace_game(lock,work,n,archived);
    im_file_lock_release(lock);
    return status;
}

FileStatus file_save(const Game *game, uint64_t now, FileWork *work) {
    return file_save_recovering(game,now,work,NULL);
}
