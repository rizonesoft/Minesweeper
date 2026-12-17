#include "fixture.h"
#include "store_file.h"
#include <impossible/file.h>

static Game g;
static FileWork work;
static int reported;

/* The SDK reports IM_FAILED for short or failed writes and failed flushes.
   Also exercise a success acknowledgement without a committed file. */
im_result fault_write(const char *path, const void *data, size_t length, bool replace, const char *unique) {
    (void)path; (void)data; (void)length; (void)replace; (void)unique;
    return reported ? IM_OK : IM_FAILED;
}

int im_main(void) {
    uint8_t map[100] = {0};
    for (int i = 0; i < 14; i++) map[i] = 1;
    if (!fixture_start(&g,board_level(EASY),EASY,0,0,map,100)) return 1;
    if (file_save("absent.bin",&g,1,&work) != FILE_WRITE_ERROR) return 2;
    reported = 1;
    if (file_save("absent.bin",&g,1,&work) != FILE_READ_ERROR) return 3;
    return 0;
}
