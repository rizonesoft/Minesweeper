#include <impossible/file.h>

/* The SDK reports IM_FAILED on a short write or a full volume. */
im_result capture_write_failed(const char *path, const void *data, size_t size, bool replace, const char *unique) {
    (void)path; (void)data; (void)size; (void)replace; (void)unique;
    return IM_FAILED;
}
