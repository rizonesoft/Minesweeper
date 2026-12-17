#include <impossible/text.h>
#include "window.h"

int im_main(void) {
    int argc = 0;
    char **args = im_args(&argc);
    if (!args) return 1;
    im_args_free(args);
    if (argc != 1) return 2;
    static View view;
    im_window window = {0};
    if (!view_init(&view,&window,EASY,SQUARE,false)) return 1;
    return im_window_run(&window,false) && !view.failed ? 0 : 1;
}
