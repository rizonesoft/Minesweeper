#pragma once
#include "store.h"

typedef enum {
    FILE_LOADED, FILE_MISSING, FILE_ARCHIVED, FILE_UNSUPPORTED, FILE_DAMAGED,
    FILE_WRITE_ERROR, FILE_READ_ERROR, FILE_ARCHIVE_ERROR, FILE_SAVED
} FileStatus;
typedef struct { Game previous; uint8_t bytes[SAVE_LIMIT]; } FileWork;

/* The caller must hold exclusive access to a private ordinary save path
   for the entire call, including archival. Only FILE_LOADED publishes a game. */
FileStatus file_load(const char *path, Game *game);
FileStatus file_save(const char *path, const Game *game, uint64_t now, FileWork *work);
