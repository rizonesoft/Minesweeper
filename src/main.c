#include <impossible/text.h>
#include "board_view.h"
#include "session.h"
#include "zoom.h"

int im_main(void) {
    int argc = 0;
    char **args = im_args(&argc);
    if (!args) return 1;
    im_args_free(args);
    if (argc != 1) return 2;
    static Session session;
    im_window window = {0};
    if (!session_init(&session,&window)) return 1;
    session.view.sound = sounds_play;
    bool ok = im_window_run(&window,false) && !session.view.failed;
    sounds_end();
    zoom_destroy(&session.view);
    square_release(&session.view);
    return ok ? 0 : 1;
}
