#include "session.h"
#include "board_view.h"
#include "fixture.h"
#include "png.h"
#include <impossible/file.h>
#include <impossible/text.h>

#define CHECK(test) do { if (!(test)) { im_print(#test "\n"); return 1; } } while (0)
static Session session;
static im_window window;
static uint8_t disk[SAVE_WITH_PLACEMENT];
static int length, writes;
static FileStatus read_status, write_status = FILE_SAVED;
static bool archive, uncertain;
static uint32_t delay;
static bool invalidated;
static int asked_at; /* how many saves there were when a picture was last asked for */
static int stall;
bool test_frame(im_window *w, uint32_t ms) {
    if (w != &window) return false;
    delay = ms;
    return true;
}
bool test_invalidate(im_window *w, int x, int y, int right, int bottom) {
    invalidated = w == &window && !x && !y && right > 0 && bottom > 0;
    if (invalidated) asked_at = writes;
    return invalidated;
}
static int painted, painted_at; /* how often, and how many saves there were by then */
static bool unpainted; /* a window that is hidden or painting already */
bool test_paint_now(im_window *w) {
    if (w != &window || !invalidated || unpainted) return false;
    painted++;
    painted_at = writes;
    return true;
}
static int64_t ms = 100000;
static int64_t sample(void) { return ms*1000000; }

FileStatus file_load(Game *game) {
    if (read_status != FILE_LOADED) return read_status;
    return game_decode(game,disk,length) == SAVE_OK ? FILE_LOADED : FILE_READ_ERROR;
}

FileStatus file_save_recovering(const Game *g, uint64_t now, FileWork *work, bool *archived) {
    writes++;
    ms += stall;
    *archived = archive;
    archive = false;
    work->unverified = uncertain;
    if (write_status == FILE_SAVED || uncertain) {
        length = game_encode(g,now,disk,sizeof disk);
        if (!length) return FILE_WRITE_ERROR;
    }
    return write_status;
}

static int start(void) {
    square_release(&session.view);
    memset(&session,0,sizeof session);
    CHECK(session_init(&session,&window));
    session.view.clock_ns = sample;
    style_update(&session.view.style,&(im_appearance){0},FORCE_DARK);
    return 0;
}

static void press(int key) {
    window.event(&window,&(im_event){.kind=IM_KEY_DOWN,.key=key});
    window.event(&window,&(im_event){.kind=IM_KEY_UP,.key=key});
}

static Element *control(Control id) {
    View *v = &session.view;
    for (int i = 0; i < v->count; i++) if (v->items[i].control == id) return &v->items[i];
    return NULL;
}

static int click(Control id) {
    Element *e = control(id);
    CHECK(e);
    im_event p = {.kind=IM_POINTER_DOWN,.x=(e->x+e->width/2)/IM_ONE,.y=(e->y+e->height/2)/IM_ONE-32};
    window.event(&window,&p);
    p.kind = IM_POINTER_UP;
    window.event(&window,&p);
    return 0;
}

static int frame(const char *name) {
    View *v = &session.view;
    static uint32_t pixels[450*710];
    int h = v->height-32;
    im_canvas c = {.full_redraw=true,.pixels=pixels,.scale=1,.width=v->width,.height=h};
    CHECK(v->width <= 450 && h <= 710 && view_draw(v,&c,true,false,32));
    if (v->notice) {
        for (int i = 0; i < v->count; i++) {
            Element *e = &v->items[i];
            CHECK(e->x >= 0 && e->x+e->width <= PX(v->width));
        }
    }
    if (!im_has_argument(L"frames")) return 0;
    im_allocator memory = im_host_allocator(&v->host);
    im_png_alloc alloc = {memory.alloc,memory.free,memory.ctx};
    for (int i = 0; i < h*v->width; i++) pixels[i] |= 0xff000000u;
    im_image image = {v->width,h,v->width*4,IM_PIXEL_BGRA8,(uint8_t *)pixels,sizeof pixels};
    uint8_t *bytes;
    size_t size;
    CHECK(im_png_encode(&image,NULL,&alloc,&bytes,&size) == IM_IMAGE_OK);
    im_result result = im_write(name,bytes,size,false,"frame");
    alloc.free(alloc.ctx,bytes,size);
    CHECK(result == IM_OK);
    return 0;
}

static int failures(void) {
    View *v = &session.view;
    read_status = FILE_UNSUPPORTED;
    CHECK(!start() && v->notice && v->focus == ACCEPT && !frame("protected.png"));
    press(113);
    press('F');
    CHECK(!writes && window.on_close(&window) && !control(GRID));
    read_status = FILE_MISSING;
    press(13);
    CHECK(!v->notice && v->focus == GRID && v->game.board.left == 14);
    write_status = FILE_WRITE_ERROR;
    archive = true;
    press('F');
    CHECK(writes == 1 && v->notice && !v->secondary && !frame("archive.png"));
    CHECK(!click(ACCEPT) && v->secondary && !frame("failed.png"));
    CHECK(!window.on_close(&window) && !window.on_close(&window));
    CHECK(!control(NEW_GAME) && !control(AGAIN) && !control(GRID));
    press(113);
    press('F');
    press('P');
    press(9);
    press(32);
    CHECK(session.confirming && !frame("confirm.png"));
    press(13);
    CHECK(!session.confirming && v->notice && writes == 1 && v->game.cells[0].mark == FLAG);
    CHECK(!click(CONTINUE_GAME) && v->unsaved && !v->notice);
    static uint32_t small[360*182];
    im_canvas compact = {.full_redraw=true,.pixels=small,.width=360,.height=182,.scale=1};
    CHECK(view_draw(v,&compact,true,false,32));
    bool visible = false;
    for (int i = 0; i < v->count; i++) {
        Element *e = &v->items[i];
        if (im_equal(e->name,"Not saved") && e->y >= PX(32) && e->y+e->height <= PX(214)) visible = true;
    }
    CHECK(visible);
    press('F');
    CHECK(!v->notice && v->unsaved && v->game.cells[0].mark == QUESTION);
    press(113);
    CHECK(v->notice && v->game.cells[0].mark == QUESTION);
    press(27);
    CHECK(!v->notice && v->unsaved);
    press('F');
    press('F');
    CHECK(v->game.cells[0].mark == FLAG && !window.on_close(&window) && v->notice);
    FileStatus errors[] = {FILE_ARCHIVE_ERROR, FILE_BUSY, FILE_NO_MEMORY, FILE_READ_ERROR, FILE_UNSUPPORTED};
    for (unsigned i = 0; i < sizeof errors/sizeof *errors; i++) {
        write_status = errors[i];
        press(13);
        CHECK(v->notice && !session.archived && !window.on_close(&window));
    }
    write_status = FILE_NO_MEMORY;
    uncertain = true;
    press(13);
    CHECK(v->notice && session.work.unverified && !frame("unverified.png"));
    uncertain = false;
    read_status = FILE_LOADED;
    CHECK(!start() && !v->notice && v->game.cells[0].mark == FLAG);
    int pictures = painted, held = writes;
    press('F');
    CHECK(unpainted ? !painted : painted > pictures && painted_at == held); /* also of a move that cannot be saved */
    CHECK(v->notice && v->game.cells[0].mark == QUESTION);
    write_status = FILE_SAVED;
    CHECK(!click(ACCEPT) && !v->notice && v->focus == GRID);
    CHECK(!start() && v->game.cells[0].mark == QUESTION);
    im_rect tile = tile_box(v,2,IM_ONE,32);
    im_event touch = {.kind=IM_TOUCH_DOWN,.pointer_kind=IM_POINTER_KIND_TOUCH,.pointer_id=1,
        .x=(tile.left+tile.right)/(2*IM_ONE),.y=(tile.top+tile.bottom)/(2*IM_ONE)};
    CHECK(window.event(&window,&touch));
    int before = writes;
    ms += 470;
    window.tick(&window);
    CHECK(unpainted ? !painted : painted && painted_at == before); /* the picture comes before its save */
    CHECK(writes == before+1 && !start() && v->game.cells[2].mark == FLAG);
    /* A long press that cannot be saved tells it, though nothing else comes. */
    for (int i = 0; i < 2; i++) {
        write_status = i ? FILE_WRITE_ERROR : FILE_BUSY;
        CHECK(v->game.cells[2].mark == (i ? QUESTION : FLAG));
        CHECK(window.event(&window,&touch));
        before = writes;
        ms += 470;
        window.tick(&window);
        CHECK(unpainted || painted_at == before);
        CHECK(writes == before+1 && v->notice && asked_at == writes); /* the notice is still to be drawn */
        im_event up = touch;
        up.kind = IM_TOUCH_UP;
        window.event(&window,&up);
        write_status = FILE_SAVED;
        CHECK(!click(ACCEPT) && !v->notice && !v->unsaved);
        CHECK(!start() && v->game.cells[2].mark == (i ? NONE : QUESTION));
    }
    write_status = FILE_BUSY;
    CHECK(!window.on_close(&window) && v->notice);
    write_status = FILE_SAVED;
    press(13);
    CHECK(!v->notice && window.on_close(&window));
    return 0;
}

static int running(Shape shape) {
    View *v = &session.view;
    Game *g = &v->game;
    uint8_t map[100] = {0};
    for (int i = 0; i < 14; i++) map[i] = 1;
    CHECK(fixture_start(g,board_level(EASY),EASY,shape,false,map,100));
    CHECK(game_move(g,0,MARK,ms) && game_move(g,15,OPEN,ms));
    ms += 1234;
    CHECK(window.on_close(&window));
    ms += 200000;
    CHECK(!start() && v->focus == RESUME && !control(GRID) && control(RESUME));
    CHECK(g->board.paused && g->board.elapsed == 1234 && g->board.shape == shape);
    CHECK(im_equal(v->flags,"013") && im_equal(v->seconds,"002"));
    CHECK(!frame(shape ? "restore-hex.png" : "restore-square.png"));
    int before = writes;
    press(13);
    CHECK(writes == before+1 && !g->board.paused);
    im_event minimize = {.kind=IM_WINDOW_MINIMIZED_CHANGED,.minimized=true};
    im_event lock = {.kind=IM_SESSION_LOCK_CHANGED,.session_locked=true};
    for (int i = 0; i < 2; i++) {
        window.event(&window,&(im_event){.kind=IM_WINDOW_ACTIVE_CHANGED,.active=false});
        CHECK(!g->board.paused);
        ms += 250;
        int count = writes;
        press(39);
        window.event(&window,&(im_event){.kind=IM_KEY_DOWN,.key=13});
        CHECK(window.event(&window,i ? &lock : &minimize));
        CHECK(g->board.paused && v->focus == RESUME && !v->cache && !v->action_key);
        window.event(&window,&(im_event){.kind=IM_KEY_UP,.key=13});
        window.event(&window,&lock);
        window.event(&window,&minimize);
        ms += 600000;
        window.event(&window,&(im_event){.kind=IM_WINDOW_MINIMIZED_CHANGED});
        press('P');
        press(113);
        CHECK(g->board.paused && g->board.state == PLAYING);
        window.event(&window,&(im_event){.kind=IM_SESSION_LOCK_CHANGED});
        CHECK(g->board.paused && writes == count+1 && board_elapsed(&g->board,ms) == 1484u+250u*i);
        press('P');
        CHECK(!g->board.paused && writes == count+2);
    }
    before = writes;
    ms += 123;
    press('P');
    CHECK(writes == before+1 && g->board.paused && !start() && g->board.elapsed == 1857);
    static uint32_t surface[450*710];
    im_canvas canvas = {.full_redraw=true,.pixels=surface,.width=v->width,.height=v->height-32,.scale=1};
    delay = 99;
    window.paint(&window,&canvas);
    CHECK(!window.failed && delay == 99 && !v->tile_draws && !v->cache && writes == before+1);
    window.tick(&window);
    CHECK(writes == before+1 && !start() && g->board.elapsed == 1857);
    stall = 1900;
    press('P');
    stall = 0;
    window.paint(&window,&canvas);
    CHECK(!window.failed && delay == 143 && im_equal(v->seconds,"002"));
    ms += delay;
    invalidated = false;
    window.tick(&window);
    CHECK(invalidated);
    window.paint(&window,&canvas);
    CHECK(delay == 1000 && im_equal(v->seconds,"003"));
    press('F');
    CHECK(!start() && g->cells[0].mark == QUESTION);
    return 0;
}

static int endings(Shape shape) {
    View *v = &session.view;
    Game *g = &v->game;
    static const char *details[] = {"That is your best Easy time.","That is your best Easy time.",
        "Your best Easy time is 00:42.","Your best Easy time is 00:38.","","Practice games are not counted.",
        "Every board can be solved by reasoning. Practice mode shows you how.","Undo takes the move back."};
    for (int test = 0; test < 8; test++) {
        bool practice = test == 5 || test == 7;
        bool loss = test >= 6;
        uint8_t map[100] = {0};
        for (int i = 0; i < 14; i++) map[i] = 1;
        memset(g,0,sizeof *g);
        CHECK(fixture_start(g,board_level(EASY),test == 4 ? CUSTOM : EASY,shape,practice,map,100));
        unsigned best[] = {0,50,42,38,0,0,0,0};
        if (best[test]) g->scores[shape][ALL_LEVELS] = g->scores[shape][EASY] =
            (Score){1,1,1,1,best[test],best[test]};
        g->extra_length = 4;
        g->extra[0] = 7;
        g->extra[1] = 1;
        g->extra[3] = 212;
        CHECK(game_move(g,15,OPEN,ms));
        ms += 41000;
        if (loss) CHECK(game_move(g,0,OPEN,ms));
        else for (int i = 14; i < 100; i++)
            if (!g->cells[i].open) CHECK(game_move(g,i,OPEN,ms));
        CHECK(g->board.state == (loss ? LOST : CLEARED));
        Score prior = g->scores[shape][EASY];
        CHECK(window.on_close(&window) && !start() && !v->notice && v->focus == AGAIN);
        CHECK(im_equal(v->headline,loss ? "That was a mine." : "Cleared in 00:42."));
        CHECK(im_equal(v->detail,details[test]) && !!control(REVERSE) == practice);
        CHECK(g->extra_length == 4 && g->extra[3] == 212);
        Score now = g->scores[shape][EASY];
        CHECK(prior.games == now.games && prior.wins == now.wins && prior.streak == now.streak &&
              prior.longest == now.longest && prior.best == now.best && prior.seconds == now.seconds);
        CHECK(loss ? g->board.hit == 0 : g->cells[99].open);
        if (!test) {
            CHECK(!frame(shape ? "won-hex.png" : "won-square.png"));
            CHECK(v->growth == v->message && v->growth > 0);
            g->placement = (SavedWindow){-101,230,626,811,144,true,false};
            g->extra_length = EXTRA_LIMIT;
            g->extra[1] = (EXTRA_LIMIT-3)%256;
            g->extra[2] = (EXTRA_LIMIT-3)/256;
            g->extra[EXTRA_LIMIT-1] = 87;
            CHECK(window.on_close(&window) && !start() && g->new_best && g->extra_length == EXTRA_LIMIT);
            CHECK(g->extra[EXTRA_LIMIT-1] == 87 && window.has_initial_placement);
            CHECK(window.initial_placement.left == -101 && window.initial_placement.state == IM_WINDOW_MAXIMIZED);
            g->new_best = false;
            CHECK(window.on_close(&window) && !start() && im_equal(v->detail,details[2]));
            memset(g->scores,0,sizeof g->scores);
            CHECK(window.on_close(&window) && !start() && !*v->detail);
        }
        if (test == 1) {
            static uint32_t short_frame[700*360];
            v->caption_live = true;
            v->caption_height = 32;
            v->insets = (im_caption_metrics){.right_inset=207,.dpi=144};
            im_canvas c = {.full_redraw=true,.pixels=short_frame,.width=v->width*3/2,.height=360,.scale=1.5f};
            CHECK(c.width <= 700 && view_draw(v,&c,true,false,0) && v->scroll > 0);
            Element *again = control(AGAIN);
            CHECK(again);
            im_event e = {.kind=IM_POINTER_DOWN,.x=(again->x+again->width/2)*3/(2*IM_ONE),
                .y=((again->y+again->height/2)/IM_ONE-v->scroll)*3/2};
            CHECK(e.y >= 48 && e.y < 360 && window.event(&window,&e));
            e.kind = IM_POINTER_UP;
            CHECK(window.event(&window,&e) && g->board.state == READY);
        } else if (practice) CHECK(!click(REVERSE) && g->board.state == PLAYING);
        else { press(13); CHECK(g->board.state == READY && !g->new_best); }
    }
    return 0;
}

int im_main(void) {
    unpainted = im_has_argument(L"unpainted");
    CHECK(!failures());
    CHECK(!running(SQUARE) && !running(HEXAGON));
    CHECK(!endings(SQUARE) && !endings(HEXAGON));
    square_release(&session.view);
    return 0;
}
