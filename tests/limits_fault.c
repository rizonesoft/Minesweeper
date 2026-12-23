#include <impossible/file.h>
#include <impossible/text.h>
#include <impossible/thread.h>
#include <impossible/window.h>

/* The real program with one fault, named by its argument, so that the checks
   of its limits can be seen to fail. main.c calls these in place of the SDK. */
static im_window program;
static bool memory, handle, restless, slow;

char **fault_args(int *count) {
    char **args = im_args(count);
    *count = 1; /* the program itself takes none */
    return args;
}

static bool event(im_window *w, const im_event *e) {
    if (e->kind == IM_KEY_DOWN || e->kind == IM_POINTER_DOWN || e->kind == IM_POINTER_MOVE) {
        if (memory && !im_alloc(128*128*4)) return false; /* a picture of a few squares that is never let go */
        im_file_reader *file;
        if (handle && im_file_reader_open("C:\\Windows\\win.ini",&file) != IM_OK) return false;
    }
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
    restless = im_has_argument(L"restless");
    slow = im_has_argument(L"slow");
    if (memory+handle+restless+slow != 1) return false;
    program = *w;
    w->event = event;
    w->tick = tick;
    w->paint = paint;
    return im_window_run(w,dark);
}
