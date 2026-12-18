#pragma once
#include "store.h"

typedef enum {
    FILE_LOADED, FILE_MISSING, FILE_ARCHIVED, FILE_UNSUPPORTED, FILE_DAMAGED,
    FILE_WRITE_ERROR, FILE_READ_ERROR, FILE_ARCHIVE_ERROR, FILE_SAVED, FILE_BUSY, FILE_NO_MEMORY
} FileStatus;
typedef struct { Game previous; uint8_t bytes[SAVE_LIMIT]; } FileWork;

/* Each call holds the per-user lock only for its own transaction.
   FILE_MISSING and FILE_ARCHIVED start clean. Only the caller receiving
   FILE_ARCHIVED should warn the player. Other errors require a retry. */
FileStatus file_load(Game *game);
FileStatus file_save(const Game *game, uint64_t now, FileWork *work);
