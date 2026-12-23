#include <impossible/file.h>
#include <impossible/text.h>
#include <impossible/thread.h>
#include <impossible/window.h>

/* The real program with one fault, named by its argument, so that the checks
   of its limits can be seen to fail. main.c calls these in place of the SDK. */
static im_window program;
static bool memory, filling, handle, restless, slow, deaf;
static int inputs;

char **fault_args(int *count) {
    char **args = im_args(count);
    char *folder, game[1024];
    if (im_has_argument(L"lost") && im_app_data_dir("Minesweeper",&folder) == IM_OK) { /* a kept game that does not come back */
        size_t length = 0;
        while (folder[length] && length < sizeof game-10) { game[length] = folder[length]; length++; }
        memcpy(game+length,"\\game.bin",10);
        im_delete(game);
    }
    *count = 1; /* the program itself takes none */
    return args;
}

static bool event(im_window *w, const im_event *e) {
    if (e->kind == IM_KEY_DOWN || e->kind == IM_POINTER_DOWN || e->kind == IM_POINTER_MOVE) {
        /* A picture of a few squares that is never let go, or a store of them that is full at some time. */
        if ((memory || (filling && inputs++ < 150)) && !im_alloc(128*128*4)) return false;
        im_file_reader *file;
        if (handle && im_file_reader_open("C:\\Windows\\win.ini",&file) != IM_OK) return false;
    }
    if (deaf && (e->kind == IM_KEY_DOWN || e->kind == IM_POINTER_DOWN || e->kind == IM_POINTER_MOVE)) return false;
    return program.event(w,e);
}

static void tick(im_window *w) {
    program.tick(w);
    if (restless) im_window_request_frame(w,50);
}

static void paint(im_window *w, im_canvas *c) {
    program.paint(w,c);
    if (slow) im_thread_sleep_ms(60);
    if (restless) im_window_request_frame(w,50);
}

bool fault_run(im_window *w, bool dark) {
    memory = im_has_argument(L"memory");
    handle = im_has_argument(L"handle");
    filling = im_has_argument(L"filling");
    restless = im_has_argument(L"restless");
    deaf = im_has_argument(L"deaf");
    slow = im_has_argument(L"slow");
    if (memory+filling+handle+restless+slow+deaf+im_has_argument(L"lost") != 1) return false;
    program = *w;
    w->event = event;
    w->tick = tick;
    w->paint = paint;
    return im_window_run(w,dark);
}
