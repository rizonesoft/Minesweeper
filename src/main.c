#include <impossible/base.h>
#include "engine.h"
#include "appearance.h"

int im_main(void) {
    static Faces faces;
    return faces_init(&faces) ? engine_version() : 1;
}
