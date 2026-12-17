#include "store_file.h"
#include <impossible/file.h>
#include <impossible/text.h>
#include <impossible/thread.h>

static FileStatus inspect(const char *path, Game *game) {
    char *data = NULL;
    size_t length = 0;
    im_result result = im_read(path,SAVE_LIMIT,&data,&length);
    if (result == IM_MISSING) return FILE_MISSING;
    if (result == IM_TOO_LARGE) return FILE_UNSUPPORTED;
    if (result != IM_OK) return FILE_READ_ERROR;
    Decode read = game_decode(game,(const uint8_t *)data,(int)length);
    im_free(data);
    if (read == SAVE_UNSUPPORTED) return FILE_UNSUPPORTED;
    return read == SAVE_OK ? FILE_LOADED : FILE_DAMAGED;
}

FileStatus file_load(const char *path, Game *game) {
    if (!game || !path) return FILE_READ_ERROR;
    FileStatus status = inspect(path,game);
    if (status != FILE_DAMAGED) return status;
    for (int i = 0; i < 1000; i++) {
        im_text archive = {0};
        im_add(&archive,path);
        im_add(&archive,".damaged");
        if (i) {
            im_add(&archive,".");
            im_add_number(&archive,i,1);
        }
        im_result moved = archive.failed ? IM_FAILED : im_move(path,archive.data);
        im_text_free(&archive);
        if (moved == IM_OK) return FILE_ARCHIVED;
        if (moved != IM_EXISTS) break;
    }
    return FILE_ARCHIVE_ERROR;
}

FileStatus file_save(const char *path, const Game *game, uint64_t now, FileWork *work) {
    if (!path || !work || game == &work->previous) return FILE_WRITE_ERROR;
    int n = game_encode(game,now,work->bytes,SAVE_LIMIT);
    if (!n) return FILE_WRITE_ERROR;
    FileStatus status = inspect(path,&work->previous);
    if (status != FILE_MISSING && status != FILE_LOADED) return status;
    im_text unique = {0};
    im_add_number(&unique,im_thread_id(),1);
    im_add(&unique,".");
    im_add_number(&unique,im_now(),1);
    im_add(&unique,".");
    im_add_number(&unique,(uint64_t)im_clock_monotonic_ns(),1);
    im_result result = unique.failed ? IM_FAILED :
        im_write(path,work->bytes,n,status == FILE_LOADED,unique.data);
    im_text_free(&unique);
    if (result != IM_OK) return FILE_WRITE_ERROR;
    char *saved = NULL;
    size_t length = 0;
    if (im_read(path,SAVE_LIMIT,&saved,&length) != IM_OK) return FILE_READ_ERROR;
    bool same = length == (size_t)n;
    for (int i = 0; same && i < n; i++) same = (uint8_t)saved[i] == work->bytes[i];
    im_free(saved);
    return same ? FILE_SAVED : FILE_WRITE_ERROR;
}
