#include <impossible/file.h>
#include <impossible/text.h>
#include <impossible/thread.h>
#include <impossible/window.h>

/* The real program with one fault, named by its argument, so that the checks
   of its limits can be seen to fail. main.c calls these in place of the SDK. */
static im_window program;
static bool memory, filling, handle, creeping, user, bloated, spin, restless, slow, deaf, stuck, forgetful, full, refused, held;
static void *bloat;
static int inputs, presses;

static void noop_paint(im_window *w, im_canvas *c) { (void)w; (void)c; }

char **fault_args(int *count) {
    char **args = im_args(count);
    char *folder, game[1024];
    bool lost = im_has_argument(L"lost"), elsewhere = im_has_argument(L"elsewhere");
    if ((lost || elsewhere) && im_app_data_dir("Minesweeper",&folder) == IM_OK) {
        size_t length = 0;
        while (folder[length] && length < sizeof game-10) { game[length] = folder[length]; length++; }
        memcpy(game+length,"\\game.bin",10);
        im_delete(game); /* a kept game that does not come back */
        im_text other = {0};
        im_add(&other,args[*count-1]);
        im_add(&other,"\\Minesweeper\\game.bin");
        char *data; size_t size;
        if (elsewhere && im_read(other.data,4096,&data,&size) == IM_OK) im_write(game,data,size,true,"fault"); /* the game of another profile */
        im_text_free(&other);
    }
    *count = 1; /* the program itself takes none */
    return args;
}

/* store_file.c calls these. A disk that is full, a file that Windows does not replace, and one that another program holds. */
im_result fault_write(im_file_lock *lock, const void *data, size_t length, bool replace) {
    if (full && inputs > 30) return IM_FAILED;
    if (refused && inputs > 30) return IM_ACCESS_DENIED;
    return im_file_lock_write(lock,data,length,replace);
}

im_result fault_acquire(const char *path, uint32_t wait_ms, im_file_lock **lock) {
    static im_file_lock *other;
    if (held && inputs > 30 && !other) im_file_lock_acquire(path,0,&other);
    return im_file_lock_acquire(path,wait_ms < 50 ? wait_ms : 50,lock);
}

static bool event(im_window *w, const im_event *e) {
    if (e->kind == IM_KEY_DOWN || e->kind == IM_POINTER_DOWN || e->kind == IM_POINTER_MOVE) {
        inputs++;
        if (stuck && inputs > 60) return true; /* draws again and does nothing else */
        if (forgetful && inputs%11 == 0) return true;
        /* A picture of a few squares that is never let go, or a store of them that is full at some time. */
        if ((memory || (filling && inputs < 150)) && !im_alloc(128*128*4)) return false;
        im_file_reader *file;
        bool leaks = handle || (creeping && e->kind == IM_POINTER_DOWN && ++presses%150 == 0); /* once in 50 flags */
        if (leaks && im_file_reader_open("C:\\Windows\\win.ini",&file) != IM_OK) return false;
        if (user && e->kind == IM_POINTER_DOWN && ++presses%15 == 0) {
            im_window *extra = im_alloc(sizeof *extra);
            if (!extra) return false;
            memset(extra, 0, sizeof *extra);
            extra->title = L"";
            extra->width = 64;
            extra->height = 64;
            extra->paint = noop_paint;
            if (!im_window_open(extra, false)) return false;
            (void)im_window_set_state(extra, IM_WINDOW_MINIMIZED);
        }
    }
    if (deaf && (e->kind == IM_KEY_DOWN || e->kind == IM_POINTER_DOWN || e->kind == IM_POINTER_MOVE)) return false;
    return program.event(w,e);
}

static void tick(im_window *w) {
    program.tick(w);
    if (spin) {
        int64_t end = im_clock_monotonic_ns()+12000000LL;
        while (im_clock_monotonic_ns() < end) {}
    }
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
    creeping = im_has_argument(L"creeping");
    user = im_has_argument(L"user");
    bloated = im_has_argument(L"bloated");
    spin = im_has_argument(L"spin");
    stuck = im_has_argument(L"stuck");
    forgetful = im_has_argument(L"forgetful");
    full = im_has_argument(L"full");
    refused = im_has_argument(L"refused");
    held = im_has_argument(L"held");
    filling = im_has_argument(L"filling");
    restless = im_has_argument(L"restless");
    deaf = im_has_argument(L"deaf");
    slow = im_has_argument(L"slow");
    if (memory+filling+handle+creeping+user+bloated+spin+restless+slow+deaf+stuck+forgetful+full+refused+held+im_has_argument(L"lost")+im_has_argument(L"elsewhere") != 1) return false;
    if (bloated) {
        const size_t bytes = 20*1024*1024;
        bloat = im_alloc(bytes);
        if (!bloat) return false;
        memset(bloat,1,bytes);
    }
    program = *w;
    w->event = event;
    w->tick = tick;
    w->paint = paint;
    return im_window_run(w,dark);
}
