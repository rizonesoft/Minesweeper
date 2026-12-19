#pragma once
#include "store.h"

typedef enum {
    FILE_LOADED, FILE_MISSING, FILE_ARCHIVED, FILE_UNSUPPORTED, FILE_DAMAGED,
    FILE_WRITE_ERROR, FILE_READ_ERROR, FILE_ARCHIVE_ERROR, FILE_SAVED, FILE_BUSY, FILE_NO_MEMORY
} FileStatus;
typedef struct { Game previous; uint8_t bytes[SAVE_WITH_PLACEMENT]; bool unverified; } FileWork;

/* Each call holds the per-user lock only for its own transaction.
   FILE_MISSING and FILE_ARCHIVED start clean. Warn on FILE_ARCHIVED only.
   A normal save refuses damaged files without touching them. */
FileStatus file_load(Game *game);
FileStatus file_save(const Game *game, uint64_t now, FileWork *work);

/* Retry after FILE_DAMAGED with the live game intact. Pass a non-null
   archive flag to allow recovery. Warn once if set, even on write failure. */
FileStatus file_save_recovering(const Game *game, uint64_t now, FileWork *work, bool *archived);
