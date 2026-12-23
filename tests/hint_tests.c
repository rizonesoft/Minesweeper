#include "harness.h"
#include <impossible/thread.h>

static int handle;
static struct im_window_state *const real = (void *)&handle; /* only asked for whether it is there */
static ReasonWork *const solver = &session.view.practice.solver;

/* All that a step of undo gives back. */
typedef struct {
    Cell cells[960];
    int left, safe, hit, entries;
    State state;
    uint64_t elapsed;
} Snapshot;
static Snapshot shots[8];
static void snap(Snapshot *s) {
    memcpy(s->cells,g->cells,sizeof s->cells);
    s->left = g->board.left;
    s->safe = g->board.safe;
    s->hit = g->board.hit;
    s->entries = g->entries;
    s->state = g->board.state;
    s->elapsed = board_elapsed(&g->board,(uint64_t)ms);
}
static int back_at(const Snapshot *s) {
    for (int i = 0; i < g->board.count; i++) {
        const Cell *a = &g->cells[i], *b = &s->cells[i];
        CASE(a->open == b->open && a->mark == b->mark && a->mine == b->mine,i,a->open,b->open,a->mark);
    }
    CHECK(g->board.left == s->left && g->board.safe == s->safe && g->board.hit == s->hit);
    CHECK(g->entries == s->entries && g->board.state == s->state);
    CHECK(board_elapsed(&g->board,(uint64_t)ms) == s->elapsed);
    return 0;
}

static int marked(int kind) {
    int n = 0;
    for (int i = 0; i < 960; i++) n += v->tile_hint[i] == kind;
    return n;
}
static bool silent(void) {
    return !v->hint_open && !v->message && !marked(TILE_CLUE) && !marked(TILE_TARGET) &&
           !control(CLOSE_HINT) && !control(WHY) && !control(DO_HINT);
}
static bool warned(const char *text) {
    return v->hint_open && v->message >= 94 && named(text) && !marked(TILE_CLUE) && !marked(TILE_TARGET) &&
           control(CLOSE_HINT) && !control(WHY) && !control(DO_HINT) && !!control(REVERSE) == (v->hint.stage == HINT_DISABLED);
}
static const char no_square[] = "Open any square first. The first one is never a mine.";
static const char bad_flags[] = "Check your flags: something here does not add up.";
static const char no_room[] = "The history of moves is full. Undo some to play on.";

static void chord_key(int k, unsigned mods, bool repeat) {
    window.event(&window,&(im_event){.kind=IM_KEY_DOWN,.key=k,.mods=mods,.key_repeat=repeat});
}
static void undo_key(void) {
    chord_key('Z',IM_MOD_CTRL,false);
    key('Z',false);
}
static void at(int tile, im_fixed *x, im_fixed *y) {
    im_rect r = tile_box(v,tile,IM_ONE,0);
    *x = (r.left+r.right)/2;
    *y = (r.top+r.bottom)/2-PX(v->scroll);
}
static void touch_tile(int device, int tile) {
    im_fixed x, y;
    at(tile,&x,&y);
    tap(device,x,y);
}
static void ask(int device) {
    if (device == KEYS) press('H');
    else push(device,HINT);
}
static void go(int device, Control id) {
    if (device == KEYS) press(ENTER);
    else push(device,id);
}

/* One hint from the button to the move, compared at each step with what the
   engine says and with a twin in which the marked squares were moved. */
static int64_t slowest;
static uint32_t dearest;
static unsigned seen[2]; /* rule by opening or flag by one or more */
static unsigned clues[2];
static int heard[SOUND_COUNT+1], calls;
static void ring(Sound sound) { heard[sound]++; calls++; }
static int step(int device) {
    v->sound = ring;
    g->settings.sounds = 1;
    memset(heard,0,sizeof heard);
    calls = 0;
    int64_t begun = im_clock_monotonic_ns();
    ask(device);
    int64_t took = im_clock_monotonic_ns()-begun;
    if (took > slowest) slowest = took;
    if (v->hint_budget-solver->unspent > dearest) dearest = v->hint_budget-solver->unspent;
    const Hint *h = &v->hint;
    CASE(v->hint_open && h->stage == HINT_LOOK && !marked(TILE_TARGET),(int)h->stage,(int)v->practice.stage,(int)solver->unspent,g->board.safe);
    for (int i = 0; i < h->clues; i++) CHECK(v->tile_hint[h->source[i]] == TILE_CLUE && g->cells[h->source[i]].open);
    CHECK(marked(TILE_CLUE) == h->clues);
    CHECK(named(!h->clues ? "Look at the mines left." : h->clues == 1 ? "Look at the marked number." : "Look at the marked numbers."));
    CHECK(im_equal(control(WHY)->name,"Why?") && im_equal(control(CLOSE_HINT)->name,"Close") && !control(DO_HINT));
    CHECK(device != KEYS || v->focus == WHY);
    clues[g->board.shape] |= 1u<<(h->clues > 2 ? 2 : h->clues);
    int from = h->clues;
    go(device,WHY);
    /* Exactly the squares of the solver's own conclusion, on the board and in the move. */
    const Conclusion *proof = &v->practice.proof;
    CHECK(h->targets == proof->targets && h->mine == proof->mine);
    for (int i = 0; i < proof->targets; i++) CHECK(v->tile_hint[proof->target[i]] == TILE_TARGET);
    CHECK(h->stage == HINT_ACTION && marked(TILE_TARGET) == h->targets && h->targets && marked(TILE_CLUE) == from);
    CHECK(named(h->text) && !control(WHY) && control(CLOSE_HINT) && (device != KEYS || v->focus == DO_HINT));
    static const char *const labels[2][2] = {{"Open it","Open them"},{"Flag it","Flag them"}};
    CHECK(im_equal(control(DO_HINT)->name,labels[h->mine][h->targets > 1]));
    seen[g->board.shape] |= 1u<<((h->rule-1)*4+h->mine*2+(h->targets > 1));
    int16_t target[960];
    int n = 0;
    for (int i = 0; i < g->board.count; i++) if (v->tile_hint[i] == TILE_TARGET) {
        CHECK(!g->cells[i].open && g->cells[i].mine == h->mine);
        target[n++] = (int16_t)i;
    }
    CHECK(!follow() && game_group(&twin,target,n,h->mine ? MARK : OPEN,(uint64_t)ms));
    bool flags = h->mine;
    CHECK(!calls);
    go(device,DO_HINT);
    CHECK(calls == 1 && heard[flags ? FLAG_SOUND : g->board.state == CLEARED ? WIN_SOUND : OPEN_SOUND] == 1);
    g->settings.sounds = twin.settings.sounds;
    CHECK(!same() && !v->hint_open && !marked(TILE_CLUE) && !marked(TILE_TARGET));
    CHECK(g->board.state == CLEARED ? v->message && named("Practice games are not counted.") : silent());
    return 0;
}

static int opened(Level size, int level, Shape shape, uint32_t seed, int device) {
    CHECK(!deal(size,level,shape,true,AT_READY));
    v->seed = seed;
    int first = (int)(seed*7919u%(uint32_t)g->board.count);
    if (device == KEYS) {
        v->tile_focus = first;
        press(SPACE);
    } else touch_tile(device,first);
    /* The densest boards cannot always be proved. Fewer mines are offered. */
    if (g->board.state == READY && v->offer.owner) CHECK(game_accept(g,&v->maker,&v->offer,(uint64_t)ms) && !draw());
    CASE(g->board.state == PLAYING || g->board.state == CLEARED,level,(int)seed,v->offer.owner != NULL,g->board.state);
    return 0;
}

static void say(const char *name, uint64_t n) {
    im_text line = {0};
    im_add(&line,name);
    im_add_number(&line,n,1);
    im_add(&line,"\n");
    if (!line.failed) im_print(line.data);
    im_text_free(&line);
}

static int walk(void) {
    uint32_t seed = 1;
    int moves = 0;
    for (int shape = 0; shape < 2; shape++) for (int level = 0; level < 5; level++) for (int i = 0; i < 20; i++, seed++) {
        Level size = level < CUSTOM ? board_level((Difficulty)level) : level == CUSTOM ? board_custom(8,8,5) : board_custom(40,24,211);
        CHECK(!opened(size,level > CUSTOM ? CUSTOM : level,(Shape)shape,seed,i%4));
        while (g->board.state == PLAYING) {
            CASE(!step(i%4),shape,level,i,moves);
            moves++;
            ms += 10;
        }
        CHECK(g->board.state == CLEARED && v->focus == AGAIN);
    }
    say("hints followed: ",(uint64_t)moves);
    say("slowest answer, microseconds: ",(uint64_t)slowest/1000);
    say("most trials for an answer: ",dearest);
    say("trials allowed: ",v->hint_budget);
    CHECK(slowest < 250000000 && dearest < v->hint_budget/2);
    return 0;
}

/* Boards that nobody proved need every rule. What reasoning cannot give is
   opened here, so each is played to its end. */
static int rules(void) {
    static uint8_t map[960];
    static Game made;
    uint32_t random = 11;
    for (int shape = 0; shape < 2; shape++) {
        seen[shape] = clues[shape] = 0;
        for (int i = 0; i < 600+shape; i++) {
            Level size = board_custom(8,8,i < 600 ? 5+i%10 : 14);
            /* On hexagons several flags by all arrangements are rare: a board that has them. */
            if (i == 600) random = 850327237;
            memset(map,0,sizeof map);
            for (int n = 0; n < size.mines;) {
                random = random*1664525u+1013904223u;
                int tile = (int)((random>>8)%64);
                if (!map[tile]) map[tile] = 1, n++;
            }
            memset(&made,0,sizeof made);
            made.settings.theme = 1;
            int first = 0;
            while (map[first]) first++;
            CHECK(fixture_start(&made,size,CUSTOM,shape,1,map,64) && game_move(&made,first,OPEN,(uint64_t)ms));
            CHECK(!enter(&made));
            if (g->board.state == PLAYING) CHECK(view_pause(v,false));
            while (g->board.state == PLAYING) {
                ask(i%4);
                if (v->hint.stage == HINT_LOOK) {
                    CASE(!step(i%4),shape,i,g->entries,0);
                    continue;
                }
                CHECK(warned(bad_flags) && v->practice.stage == INVALID);
                int tile = 0;
                while (g->cells[tile].open || g->cells[tile].mine) tile++;
                touch_tile(MOUSE,tile);
            }
        }
        /* Each of the three rules opened and flagged one square and several;
           none, one and several numbers were marked. */
        CASE(seen[shape] == 0xfff && clues[shape] == 7,shape,(int)seen[shape],(int)clues[shape],0);
    }
    return 0;
}

/* A board on which a square is safe by one number, by the page's own deal. */
static int lesson(Shape shape) {
    static const uint8_t square[] = {1,2,30,41,47,50,52,58,65,66,68,71,80,91}, hex[] = {26,28,35,41,46,47,56,63,68,74,83,87,89,96};
    static uint8_t map[100];
    static Game made;
    memset(map,0,sizeof map);
    for (int i = 0; i < 14; i++) map[shape ? hex[i] : square[i]] = 1;
    memset(&made,0,sizeof made);
    made.settings.theme = 1;
    made.settings.questions = 1;
    CHECK(fixture_start(&made,board_level(EASY),EASY,shape,1,map,100) && game_move(&made,44,OPEN,(uint64_t)ms));
    CHECK(!enter(&made) && view_pause(v,false));
    writes = 0;
    return draw();
}

static int refusals(void) {
    for (int shape = 0; shape < 2; shape++) for (int device = 0; device < 4; device++) {
        CHECK(!deal(board_level(EASY),EASY,(Shape)shape,true,AT_READY) && !follow());
        ask(device);
        CHECK(warned(no_square) && !same() && (device != KEYS || v->focus == CLOSE_HINT));
        go(device,CLOSE_HINT);
        CHECK(silent() && !same());
        /* Every neighbour of a number flagged. */
        CHECK(!lesson((Shape)shape));
        int number = 0, near[8], n;
        for (;; number++) {
            const Cell *c = &g->cells[number];
            if (!c->open || !c->number) continue;
            n = neighbours((Shape)shape,10,100,number,near);
            int covered = 0;
            for (int i = 0; i < n; i++) covered += !g->cells[near[i]].open;
            if (covered > c->number) break;
        }
        v->flag_mode = true;
        for (int i = 0; i < n; i++) if (!g->cells[near[i]].open) touch_tile(MOUSE,near[i]);
        v->flag_mode = false;
        CHECK(!follow());
        ask(device);
        CHECK(warned(bad_flags) && !same());
        go(device,CLOSE_HINT);
        CHECK(silent());
    }
    /* A file that no reasoning can finish, and answers that cost too much. */
    static uint8_t map[64];
    static Game made;
    memset(&made,0,sizeof made);
    made.settings.theme = 1;
    static const int ids[] = {3,5,33,19,24};
    memset(map,0,sizeof map);
    for (int i = 0; i < 5; i++) map[ids[i]] = 1;
    CHECK(fixture_start(&made,board_custom(8,8,5),CUSTOM,SQUARE,1,map,64) && game_move(&made,13,OPEN,(uint64_t)ms));
    CHECK(!enter(&made) && view_pause(v,false) && !draw() && !follow());
    ask(KEYS);
    CHECK(v->practice.stage == INVALID && warned(bad_flags) && !same());
    press(ESCAPE);
    CHECK(silent());
    touch_tile(MOUSE,63);
    CHECK(g->cells[63].open);
    CHECK(!lesson(SQUARE));
    v->hint_budget = 1;
    CHECK(!follow());
    ask(MOUSE);
    CHECK(warned(bad_flags) && !same());
    /* With a flag that is certain the solver runs twice. Stop it in the second run. */
    static Practice work;
    static Hint hint;
    v->hint_budget = 2000000;
    push(MOUSE,CLOSE_HINT);
    bool flagged = false;
    while (!flagged) {
        ask(MOUSE);
        push(MOUSE,WHY);
        flagged = v->hint.mine;
        push(MOUSE,DO_HINT);
    }
    CHECK(practice_ask(g,&work,2000000,&hint) == HINT_LOOK);
    uint32_t spent = 2000000-work.solver.unspent;
    CHECK(spent > 1);
    v->hint_budget = spent-1;
    CHECK(!follow());
    ask(KEYS);
    CHECK(warned(bad_flags) && !same());
    press(ESCAPE);
    v->hint_budget = spent;
    ask(KEYS);
    CHECK(v->hint.stage == HINT_LOOK && marked(TILE_CLUE));
    return 0;
}

/* A history with room for this many more squares, before a hint about several. */
static int fill(int room, int more) {
    CHECK(!lesson(SQUARE));
    for (;;) {
        ask(MOUSE);
        push(MOUSE,WHY);
        int targets = v->hint.targets;
        push(MOUSE,targets > more ? CLOSE_HINT : DO_HINT);
        if (targets > more) break;
    }
    /* Two marks or three bring a square back to none. */
    int left = HISTORY_LIMIT-room-g->entries, two = left%2 ? 3 : 0;
    g->settings.questions = 1;
    for (int i = 0; i < two; i++) CHECK(game_move(g,0,MARK,(uint64_t)ms));
    g->settings.questions = 0;
    for (int i = two; i < left; i++) CHECK(game_move(g,0,MARK,(uint64_t)ms));
    CHECK(g->entries == HISTORY_LIMIT-room && !g->cells[0].mark);
    return draw();
}

static int full(void) {
    CHECK(!fill(0,1) && game_full(g) && !follow());
    touch_tile(MOUSE,90);
    CHECK(!same() && warned(no_room));
    push(MOUSE,CLOSE_HINT);
    /* What would move nothing anyway says nothing, and keeps a hint. */
    int flagged = 0, number = 0;
    CHECK(!fill(1,1));
    while (!g->cells[flagged].mine || g->cells[flagged].mark) flagged++;
    CHECK(game_move(g,flagged,MARK,(uint64_t)ms) && game_full(g) && !draw());
    while (!g->cells[number].open || !g->cells[number].number || board_allows(&g->board,number,CHORD)) number++;
    ask(MOUSE);
    CHECK(v->hint.stage == HINT_LOOK && !follow());
    touch_tile(MOUSE,flagged);
    touch_tile(MOUSE,44);
    im_fixed x, y;
    at(number,&x,&y);
    timed(MOUSE,10,x,y,false);
    timed(MOUSE,150,x,y,true);
    CHECK(v->hint.stage == HINT_LOOK && marked(TILE_CLUE) && !same());
    CHECK(!fill(1,1) && !game_full(g) && !follow());
    v->focus = FLAGS;
    ask(KEYS);
    press(ENTER);
    CHECK(v->hint.targets > 1);
    press(ENTER);
    CHECK(!same() && warned(no_room) && v->focus == REVERSE);
    press(ESCAPE);
    CHECK(silent() && !same() && v->focus == FLAGS);
    ask(KEYS);
    press(ENTER);
    press(ENTER);
    CHECK(!same() && warned(no_room) && v->focus == REVERSE);
    press(ENTER); /* Undo, from the message itself */
    CHECK(silent() && game_undo(&twin,(uint64_t)ms) && !same() && v->focus == GRID);
    for (int i = 0; i < 11; i++) push(MOUSE,BACK); /* an even number of marks */
    CHECK(silent());
    CHECK(!step(KEYS));
    /* Refused whole until there is room for every square of the hint. */
    CHECK(!fill(0,2));
    int refused = 0;
    for (int free = 0;; free += 2) {
        ask(MOUSE);
        push(MOUSE,WHY);
        int targets = v->hint.targets, entries = g->entries;
        CHECK(targets > 2 && HISTORY_LIMIT-entries == free && !follow());
        push(MOUSE,DO_HINT);
        if (free >= targets) {
            CHECK(silent() && g->entries == entries+targets);
            break;
        }
        CHECK(!same() && warned(no_room));
        refused++;
        push(MOUSE,REVERSE);
        push(MOUSE,BACK);
        CHECK(silent());
    }
    CHECK(refused > 1);
    return 0;
}

/* Take the last step back by the button, the key or the result's own button. */
static void take_back(int way) {
    if (way == 0) push(MOUSE,BACK);
    if (way == 1) undo_key();
    if (way == 2) push(MOUSE,REVERSE);
}

static int undone(void) {
    for (int shape = 0; shape < 2; shape++) for (int way = 0; way < 3; way++) {
        CHECK(!lesson((Shape)shape));
        int base = g->entries;
        if (way < 2) {
            while (g->entries) take_back(way);
            CHECK(!draw() && g->board.state == READY && control(BACK)->state == IM_DISABLED && !v->message);
            CHECK(!lesson((Shape)shape));
            int mine = 0, safe = 0;
            while (!g->cells[mine].mine) mine++;
            while (g->cells[safe].mine || g->cells[safe].open) safe++;
            for (int move = 0; move < 4; move++) {
                snap(&shots[move]);
                if (move == 0) { v->flag_mode = true; touch_tile(MOUSE,mine); v->flag_mode = false; }
                if (move == 1) touch_tile(MOUSE,safe);
                if (move == 2) CHECK(!step(way ? KEYS : MOUSE));
                if (move == 3) {
                    /* A number whose mines are all flagged, by a double click. */
                    int near[8], tile = -1;
                    for (int i = 0; i < 100 && tile < 0; i++) if (g->cells[i].open && g->cells[i].number) {
                        int n = neighbours((Shape)shape,10,100,i,near), covered = 0;
                        for (int j = 0; j < n; j++) covered += !g->cells[near[j]].open && !g->cells[near[j]].mine;
                        if (!covered) continue;
                        for (int j = 0; j < n; j++) if (g->cells[near[j]].mine && !g->cells[near[j]].mark)
                            CHECK(game_move(g,near[j],MARK,(uint64_t)ms));
                        tile = i;
                    }
                    CHECK(tile >= 0);
                    snap(&shots[move]);
                    im_fixed x, y;
                    at(tile,&x,&y);
                    timed(MOUSE,10,x,y,false);
                    timed(MOUSE,150,x,y,true);
                    CHECK(g->entries == shots[move].entries+1);
                }
                ms += 700;
            }
            ask(MOUSE);
            CHECK(v->hint_open);
            take_back(way);
            CHECK(silent());
            ms -= 700;
            CHECK(!back_at(&shots[3]));
            while (g->entries > shots[2].entries) take_back(way);
            CHECK(g->entries == shots[2].entries && g->board.left == shots[2].left);
            take_back(way);
            take_back(way);
            CHECK(g->entries == shots[0].entries && g->board.left == shots[0].left && g->board.safe == shots[0].safe);
        }
        /* An ending of either kind. */
        for (int won = 0; won < 2; won++) {
            CHECK(!lesson((Shape)shape));
            snap(&shots[0]);
            if (won) while (g->board.state == PLAYING) {
                snap(&shots[0]);
                CHECK(!step(MOUSE));
            } else {
                int mine = 0;
                while (!g->cells[mine].mine) mine++;
                touch_tile(MOUSE,mine);
            }
            CHECK(!draw() && g->board.state == (won ? CLEARED : LOST) && v->message && control(REVERSE));
            CHECK(control(HINT)->state == IM_DISABLED && control(BACK)->state != IM_DISABLED);
            v->keyboard = true;
            CHECK(!follow());
            press('H');
            CHECK(!same() && !v->hint_open);
            take_back(way);
            CHECK(!back_at(&shots[0]) && silent() && v->focus != AGAIN && v->focus != REVERSE);
            CHECK(!draw() && control(HINT)->state != IM_DISABLED);
        }
        CHECK(base == 1);
    }
    return 0;
}

static int keys(void) {
    /* Counted games know neither key nor button. */
    for (int s = 0; s < SITUATIONS; s++) {
        CHECK(!easy(s) && !follow());
        CHECK(!control(BACK) && !control(HINT));
        press('H');
        undo_key();
        CHECK(!same() && !v->hint_open && !writes);
    }
    for (int wait = 0; wait < 7; wait++) {
        CHECK(!lesson(SQUARE));
        im_fixed x, y;
        at(99,&x,&y);
        if (wait == 0) CHECK(view_pause(v,true));
        if (wait == 1) send(MOUSE,true,x,y);
        if (wait == 2) CHECK(!show(MOUSE,MORE));
        if (wait == 3) CHECK(!pick(MOUSE,LEVEL,1) && v->dialog.owner);
        if (wait == 4) {
            write_status = FILE_WRITE_ERROR;
            v->flag_mode = true;
            touch_tile(MOUSE,99);
            CHECK(v->notice);
        }
        CHECK(!follow());
        unsigned mods = wait == 5 ? IM_MOD_ALT : wait == 6 ? IM_MOD_SHIFT : 0;
        chord_key('H',mods,false);
        key('H',false);
        chord_key('Z',IM_MOD_CTRL|mods,false);
        key('Z',false);
        CASE(!same() && !v->hint_open,wait,0,0,0);
        write_status = FILE_SAVED;
    }
    CHECK(!lesson(SQUARE));
    for (int i = 0; i < 5; i++) press('F');
    CHECK(g->entries == 6);
    for (int i = 0; i < 9; i++) chord_key('Z',IM_MOD_CTRL,i > 0);
    CHECK(!g->entries && g->board.state == READY);
    key('Z',false);
    CHECK(!lesson(SQUARE));
    chord_key('H',0,false);
    CHECK(v->hint.stage == HINT_LOOK);
    press(ENTER);
    chord_key('H',0,true); /* still held: it does not ask anew */
    CHECK(v->hint.stage == HINT_ACTION);
    key('H',false);
    press('H');
    CHECK(v->hint.stage == HINT_LOOK);
    return 0;
}

static int paused(void) {
    CHECK(!lesson(SQUARE));
    ask(KEYS);
    press(ENTER);
    int targets = marked(TILE_TARGET), message = v->message;
    CHECK(targets && view_pause(v,true));
    CHECK(v->hint_open && v->message == message && !follow());
    static const Control off[] = {BACK,HINT,CLOSE_HINT,DO_HINT};
    for (int i = 0; i < 4; i++) {
        CHECK(control(off[i])->state == IM_DISABLED);
        push(MOUSE,off[i]);
    }
    for (int i = 0; i < 12; i++) {
        press(TAB);
        for (int j = 0; j < 4; j++) CHECK(v->focus != off[j]);
    }
    press(ESCAPE);
    CHECK(!draw() && v->hint_open && !same());
    CHECK(view_pause(v,false) && marked(TILE_TARGET) == targets && control(DO_HINT)->state != IM_DISABLED);
    push(MOUSE,DO_HINT);
    CHECK(silent() && g->entries == 1+targets);
    /* A page that scrolls to its hint still shows Resume in pause. */
    for (int shape = 0; shape < 2; shape++) for (int away = 0; away < 2; away++) for (int high = 190; high <= 490; high += 100) {
        CHECK(!lesson((Shape)shape));
        ask(MOUSE);
        CHECK(!draw_size(v->width,high) && v->scroll);
        int scroll = v->scroll;
        if (away) for (int k = 1; k >= 0; k--) window.event(&window,&(im_event){.kind=IM_WINDOW_MINIMIZED_CHANGED,.minimized=k});
        else press('P');
        CHECK(g->board.paused && !draw_size(v->width,high) && v->hint_open);
        const Element *e = control(RESUME);
        CASE(e->y-PX(v->scroll) >= PX(32) && e->y+e->height-PX(v->scroll) <= PX(32+high),shape,away,high,v->scroll);
        push(MOUSE,RESUME);
        CHECK(!g->board.paused && !draw_size(v->width,high) && v->scroll == scroll && v->hint.stage == HINT_LOOK);
    }
    return 0;
}

static int ended(void) {
    /* What leaves the hint, then what takes it away. */
    for (int i = 0; i < 20; i++) for (int stage = 0; stage < 2; stage++) {
        CHECK(!lesson(SQUARE));
        window.state = real;
        int tall = v->client_height;
        ask(MOUSE);
        if (stage) push(MOUSE,WHY);
        CHECK(v->client_height == tall+v->message);
        int message = v->message, marks = marked(TILE_CLUE)+marked(TILE_TARGET);
        im_fixed x, y;
        at(44,&x,&y);
        bool stays = i < 9 || i == 18;
        window.state = NULL;
        switch (i) {
        case 0: tap(MOUSE,x,y); break; /* an open square without a number */
        case 1: push(MOUSE,FLAGS); break;
        case 2: CHECK(!show(MOUSE,LEVEL)); press(ESCAPE); break;
        case 3: CHECK(!pick(MOUSE,LEVEL,1)); push(MOUSE,ALTERNATE); break;
        case 4: CHECK(!draw_size(v->width+60,v->client_height+40)); tall += 40; break;
        case 5: window.event(&window,&(im_event){.kind=IM_THEME_CHANGED}); break;
        case 6: { /* another screen, and back */
            int high = v->client_height;
            for (int k = 1; k >= 0; k--) {
                scale = k ? 1.5f : 1;
                window.event(&window,&(im_event){.kind=IM_DPI_CHANGED,.scale=scale});
                CHECK(!draw_size(v->width,high) && v->scale == (im_fixed)(scale*IM_ONE));
                CHECK(v->hint_open && v->message == message && marked(TILE_CLUE)+marked(TILE_TARGET) == marks && !v->scroll);
            }
            break;
        }
        case 7: window.event(&window,&(im_event){.kind=IM_WINDOW_FOCUS_LOST}); break;
        case 8: window.event(&window,&(im_event){.kind=IM_SESSION_LOCK_CHANGED,.session_locked=true});
                window.event(&window,&(im_event){.kind=IM_SESSION_LOCK_CHANGED}); break;
        case 9: window.state = real; push(MOUSE,CLOSE_HINT); break;
        case 10: window.state = real; press(ESCAPE); break;
        case 11: window.state = real; touch_tile(MOUSE,99); break;
        case 12: window.state = real; v->flag_mode = true; touch_tile(MOUSE,99); break;
        case 13: window.state = real; push(MOUSE,BACK); break;
        case 14: window.state = real; undo_key(); break;
        case 15: window.state = real; push(MOUSE,NEW_GAME); break;
        case 16: window.state = real; press(F2); break;
        case 17: window.state = real; if (stage) push(MOUSE,DO_HINT); else push(MOUSE,CLOSE_HINT); break;
        case 18: /* a close whose save fails asks first */
            write_status = FILE_WRITE_ERROR;
            v->unsaved = true;
            CHECK(!window.on_close(&window) && v->notice && !v->hint_open == !message);
            push(MOUSE,CONTINUE_GAME);
            CHECK(!v->notice);
            write_status = FILE_SAVED;
            break;
        case 19: { /* the end of the game puts its result there */
            window.state = real;
            int mine = 0;
            while (!g->cells[mine].mine || g->cells[mine].mark) mine++;
            touch_tile(MOUSE,mine);
            CHECK(g->board.state == LOST && !v->hint_open && !marked(TILE_CLUE) && !marked(TILE_TARGET));
            CHECK(v->client_height == tall+v->message && !control(CLOSE_HINT));
            window.state = NULL;
            continue;
        }
        }
        window.state = NULL;
        if (stays) CASE(v->hint_open && v->message == message && marked(TILE_CLUE)+marked(TILE_TARGET) == marks &&
                        v->client_height == tall+message,i,stage,v->message,v->client_height);
        else CASE(silent() && v->client_height == tall,i,stage,v->message,v->client_height);
    }
    return 0;
}

static int sized(void) {
    for (int way = 0; way < 4; way++) {
        CHECK(!lesson(SQUARE));
        int tall = v->client_height, wide = v->width;
        window.state = real;
        refuse = way & 1;
        for (int device = 0; device < 2; device++) for (int part = 0; part < 6; part++) {
            int before_it = v->client_height;
            if (part == 0) ask(device ? KEYS : MOUSE);
            if (part == 1) push(MOUSE,WHY);
            if (part == 2) push(MOUSE,CLOSE_HINT);
            if (part == 3) { ask(MOUSE); push(MOUSE,WHY); push(MOUSE,DO_HINT); }
            if (part == 4) {
                int mine = 0;
                while (!g->cells[mine].mine || g->cells[mine].mark) mine++;
                touch_tile(MOUSE,mine);
                CHECK(g->board.state == LOST);
            }
            if (part == 5) push(MOUSE,REVERSE);
            CHECK(!draw_size(wide,v->client_height));
            if (refuse) CHECK(v->client_height == before_it && v->scroll == v->message);
            else CASE(v->client_height == tall+v->message && !v->scroll,way,device,part,v->client_height);
            /* Each button of the message is inside, and a square is hit where it is drawn. */
            static const Control buttons[] = {CLOSE_HINT,WHY,DO_HINT,AGAIN,REVERSE};
            for (int i = 0; i < 5; i++) if (control(buttons[i])) {
                const Element *e = control(buttons[i]);
                CHECK(e->y+e->height-PX(v->scroll) <= PX(v->client_height+32) && e->y-PX(v->scroll) >= PX(32));
            }
            if (g->board.state == PLAYING) {
                im_fixed x, y;
                at(57,&x,&y);
                hover(x,y);
                CHECK(v->tile_hover == 57);
            }
        }
        if (way >= 2 && !refuse) {
            /* Sized by the player while the message is there: nothing is given back. */
            ask(MOUSE);
            CHECK(!draw_size(wide,v->client_height+70));
            int height = v->client_height, first = v->message;
            /* Nor is anything taken when the reason has more lines. */
            push(MOUSE,WHY);
            CHECK(v->message > first && v->client_height == height && !draw_size(wide,height));
            push(MOUSE,CLOSE_HINT);
            CHECK(v->client_height == height && !draw_size(wide,height));
            /* The next message is a new one. */
            ask(MOUSE);
            CHECK(v->client_height == height+v->message && !draw_size(wide,v->client_height));
            push(MOUSE,CLOSE_HINT);
            CHECK(v->client_height == height);
        }
        window.state = NULL;
        refuse = false;
    }
    return 0;
}

/* The window's own paint in this state and size. */
static int painted_as(im_window_state_kind state, int width, int height) {
    im_canvas c = {.full_redraw=true,.pixels=pixels,.scale=1,.width=width,.height=height};
    placement_state = state;
    window.state = NULL; /* only the paint reads the look of a real window */
    view_paint(&window,&c);
    window.state = real;
    CHECK(!v->failed);
    return 0;
}

/* What the timer and a maximized window do to the height. */
static int owed(void) {
    CHECK(!lesson(SQUARE));
    window.state = real;
    int tall = v->client_height, wide = v->width;
    ask(MOUSE);
    CHECK(!draw_size(wide,v->client_height) && v->client_height == tall+v->message);
    im_fixed x, y;
    at(99,&x,&y);
    send(TOUCH,true,x,y);
    ms += 1000;
    window.tick(&window);
    CHECK(g->cells[99].mark == FLAG && silent() && v->client_height == tall && !v->growth);
    send(TOUCH,false,x,y);
    undo_key();
    for (int again_open = 0; again_open < 2; again_open++) {
        ask(MOUSE);
        int message = v->message;
        CHECK(!draw_size(wide,v->client_height));
        placed = true;
        CHECK(!painted_as(IM_WINDOW_MAXIMIZED,1400,900));
        refuse = true;
        push(MOUSE,CLOSE_HINT);
        window.state = NULL;
        window.event(&window,&(im_event){.kind=IM_WINDOW_MOVED});
        CASE(game_decode(&twin,disk,length) == SAVE_OK && twin.placement.height == 600-message,twin.placement.height,message,v->growth,writes);
        window.state = real;
        if (again_open) ask(MOUSE);
        refuse = false;
        CHECK(!painted_as(IM_WINDOW_NORMAL,wide,tall+message));
        window.tick(&window);
        CASE(v->client_height == tall+(again_open ? message : 0) && v->growth == v->message && !v->taller,again_open,v->client_height,tall,message);
        if (again_open) push(MOUSE,CLOSE_HINT);
        CHECK(silent() && v->client_height == tall);
        placed = false;
    }
    window.state = NULL;
    return 0;
}

/* The height in the file is that of a window without the hint. */
static int stored(void) {
    CHECK(!lesson(SQUARE));
    placed = true;
    placement_state = IM_WINDOW_NORMAL;
    window.state = real;
    ask(MOUSE);
    int growth = v->message;
    window.state = NULL;
    window.event(&window,&(im_event){.kind=IM_WINDOW_MOVED});
    CHECK(game_decode(&twin,disk,length) == SAVE_OK && twin.placement.height == 600-growth);
    push(MOUSE,CLOSE_HINT);
    /* Windows counts in pixels: what comes off is what the hint put on. */
    static const int dpis[] = {96,120,144,168,192,288};
    for (int i = 0; i < 6; i++) for (int more = 0; more < 4; more++) {
        CHECK(!lesson(SQUARE) && !draw_size(v->width,v->client_height+more));
        placement_dpi = dpis[i];
        int normal = v->client_height+v->caption_height;
        window.state = real;
        ask(MOUSE);
        window.state = NULL;
        placement_height = ((normal+v->message)*dpis[i]+48)/96;
        window.event(&window,&(im_event){.kind=IM_WINDOW_MOVED});
        CHECK(game_decode(&twin,disk,length) == SAVE_OK);
        CASE(twin.placement.height == (normal*dpis[i]+48)/96,dpis[i],more,twin.placement.height,(normal*dpis[i]+48)/96);
        push(MOUSE,CLOSE_HINT);
    }
    placement_dpi = 96;
    placement_height = 600;
    placed = false;
    return 0;
}

static int again(bool closed) {
    if (closed) CHECK(window.on_close(&window));
    CHECK(!start() && !draw() && !v->hint_open && !marked(TILE_CLUE) && !marked(TILE_TARGET));
    if (g->board.paused) CHECK(view_pause(v,false));
    return 0;
}

/* A practice game of someone who has numbers to lose. */
static int played_before(Shape shape) {
    CHECK(!lesson(shape));
    for (int k = 0; k < 2; k++) g->scores[k][ALL_LEVELS] = g->scores[k][MEDIUM] = (Score){5+k,3,2,2,71,300};
    ms += 3000;
    return 0;
}

/* The reference is copied once, before the first restart and before a save
   fails. From then on only the engine moves it, never the file, the session
   or the game under test, so nothing that those lose can be expected. */
static int outlived(Shape shape, bool closed, int end, bool failing) {
    CHECK(!played_before(shape));
    if (end == 0) CHECK(!step(MOUSE) && !step(MOUSE));
    else if (end == 1) while (g->board.state == PLAYING) CHECK(!step(MOUSE));
    else {
        CHECK(!step(MOUSE));
        int mine = 0;
        while (!g->cells[mine].mine || g->cells[mine].mark == FLAG) mine++;
        touch_tile(MOUSE,mine);
    }
    CHECK(g->board.state == (end == 0 ? PLAYING : end == 1 ? CLEARED : LOST));
    twin = *g;
    twin.board.cells = twin.cells;
    if (failing) {
        ask(MOUSE);
        push(MOUSE,WHY);
        int16_t target[960];
        int n = v->hint.targets;
        for (int i = 0; i < n; i++) target[i] = (int16_t)v->hint.target[i];
        CHECK(game_group(&twin,target,n,v->hint.mine ? MARK : OPEN,(uint64_t)ms));
        write_status = FILE_WRITE_ERROR;
        push(MOUSE,DO_HINT);
        CHECK(v->notice && v->unsaved);
        write_status = FILE_SAVED;
        push(MOUSE,ACCEPT);
        CHECK(!v->notice && !v->unsaved);
    } else if (!end) ask(MOUSE);
    for (;;) {
        CHECK(!again(closed));
        CASE(twin.entries == g->entries && !memcmp(twin.scores,g->scores,sizeof twin.scores) && !same(),shape,end,twin.entries,g->entries);
        if (!twin.entries) return 0;
        undo_key();
        CHECK(game_undo(&twin,(uint64_t)ms) && !same());
        if (closed) ms += 700; /* a killed program has the time of its last save */
    }
}

static int restarted(void) {
    for (int shape = 0; shape < 2; shape++) for (int closed = 0; closed < 2; closed++) {
        for (int end = 0; end < 3; end++) CHECK(!outlived((Shape)shape,closed,end,false));
        CHECK(!outlived((Shape)shape,closed,0,true));
    }
    return 0;
}

static int focus(void) {
    CHECK(!opened(board_level(EASY),EASY,SQUARE,5,KEYS));
    v->tile_focus = 33;
    while (g->board.state == PLAYING) {
        press('H');
        CHECK(v->focus == WHY && v->keyboard);
        press(ENTER);
        CHECK(v->focus == DO_HINT);
        press(ENTER);
        CHECK(v->focus == (g->board.state == PLAYING ? GRID : AGAIN) && v->tile_focus == 33);
    }
    /* Undo of the first move disables Pause, with a hint open and without. */
    for (int hint = 0; hint < 2; hint++) {
        CHECK(!lesson(SQUARE));
        while (v->focus != PAUSE) press(TAB);
        if (hint) press('H');
        undo_key();
        CHECK(g->board.state == READY && silent() && v->focus == GRID && v->keyboard);
    }
    /* A loss gives the focus to New game too, and Undo gives it to the board. */
    CHECK(!lesson(SQUARE));
    int mine = 0;
    while (!g->cells[mine].mine) mine++;
    press('H');
    press(ESCAPE);
    v->focus = GRID;
    v->tile_focus = mine;
    press(SPACE);
    CHECK(g->board.state == LOST && v->focus == AGAIN && v->keyboard);
    undo_key();
    CHECK(g->board.state == PLAYING && v->focus == GRID && v->tile_focus == mine);
    CHECK(!lesson(SQUARE));
    press(TAB);
    while (v->focus != FLAGS) press(TAB);
    press('H');
    press(ESCAPE);
    CHECK(v->focus == FLAGS && v->keyboard && silent());
    while (v->focus != GRID) press(TAB);
    press('H');
    CHECK(v->focus == WHY);
    im_event tab = {.kind=IM_KEY_DOWN,.key=TAB,.mods=IM_MOD_SHIFT};
    window.event(&window,&tab);
    CHECK(v->focus == CLOSE_HINT);
    window.event(&window,&tab);
    CHECK(v->focus == GRID);
    press(TAB);
    CHECK(v->focus == CLOSE_HINT);
    press(TAB);
    CHECK(v->focus == WHY);
    press(TAB);
    CHECK(v->focus == LEVEL);
    while (v->focus != CLOSE_HINT) press(TAB);
    press(SPACE);
    CHECK(silent() && v->focus == GRID);
    /* The button that Undo leaves with nothing to do. */
    while (v->focus != BACK) press(TAB);
    press('H');
    CHECK(v->focus == WHY);
    undo_key();
    CHECK(!g->entries && v->focus == GRID && silent());
    CHECK(!lesson(SQUARE));
    while (v->focus != BACK) press(TAB);
    press(SPACE);
    CHECK(!g->entries && v->focus == GRID);
    /* A second press on the place of Why? is not an answer to what came there. */
    for (int device = MOUSE; device <= TOUCH; device++) {
        CHECK(!lesson(SQUARE));
        push(device,HINT);
        CHECK(!v->keyboard);
        im_fixed x, y;
        middle(control(WHY),&x,&y);
        int entries = g->entries;
        timed(device,1000,x,y,false);
        /* The card is a line taller now, and its button lower. */
        y = control(DO_HINT)->y+PX(4);
        CHECK(x > control(DO_HINT)->x);
        timed(device,1200,x,y,true);
        CHECK(v->hint.stage == HINT_ACTION && g->entries == entries);
        timed(device,2500,x,y,false);
        CASE(silent() && g->entries > entries,device,v->hint.stage,g->entries,(int)v->hint_open);
        /* Also where the window cannot grow and the card moves the page. */
        CHECK(!lesson(SQUARE) && !draw_size(v->width,300));
        push(device,HINT);
        CHECK(!draw_size(v->width,300) && v->scroll);
        middle(control(WHY),&x,&y);
        y = control(WHY)->y+PX(30);
        entries = g->entries;
        im_fixed shown = y-PX(v->scroll);
        timed(device,4000,x,shown,false);
        CHECK(v->hint.stage == HINT_ACTION && !draw_size(v->width,300));
        CHECK(shown+PX(v->scroll) >= control(DO_HINT)->y);
        timed(device,4200,x,shown,true);
        CHECK(v->hint.stage == HINT_ACTION && g->entries == entries);
        /* A click, then Enter: the key does what now stands there. */
        press(ENTER);
        CHECK(silent() && g->entries > entries);
    }
    return 0;
}

static uint32_t edge(int tile, int pixels_in, bool top) {
    im_rect r = tile_box(v,tile,v->scale,32);
    int x = (r.left+IM_ONE/2)/IM_ONE, y = (r.top+IM_ONE/2)/IM_ONE, half = (int)((r.right-r.left)/IM_ONE/2);
    if (top) y += pixels_in, x += half;
    else x += pixels_in, y += half;
    return pixels[y*row_length+x] & 0xffffff;
}
/* How many pixels of this colour follow each other from here on. */
static int thick(int tile, int from, bool top, uint32_t colour) {
    int n = 0;
    while (n < 12*(int)scale && close_to(edge(tile,from+n,top),colour & 0xffffff)) n++;
    return n;
}

static int ringed(void) {
    static uint32_t kept[WIDE*TALL];
    static const float scales[] = {1,1.5f,3};
    for (int theme = 0; theme < 3; theme++) for (int k = 0; k < 3; k++) {
        CHECK(!lesson(SQUARE));
        im_appearance system = theme == 2 ? contrast() : (im_appearance){0};
        style_update(&v->style,&system,theme == 1 ? FORCE_LIGHT : theme ? FOLLOW_SYSTEM : FORCE_DARK);
        const uint32_t *c = v->style.colour;
        scale = scales[k];
        CHECK(!draw());
        /* At 150 percent an edge can fall between two pixels. */
        int two = k == 1 ? 2 : (int)(2*scale), three = k == 1 ? 4 : (int)(3*scale), more = k == 1;
        ask(MOUSE);
        push(MOUSE,WHY);
        CHECK(!draw());
        int clue = v->hint.source[0], target = v->hint.target[0];
        for (int top = 0; top < 2; top++) {
            CASE(thick(clue,0,top,c[MS_cyan]) >= two && thick(clue,0,top,c[MS_cyan]) <= two+more,theme,k,top,thick(clue,0,top,c[MS_cyan]));
            CASE(thick(target,0,top,c[MS_flag]) >= three && thick(target,0,top,c[MS_flag]) <= three+more,theme,k,top,thick(target,0,top,c[MS_flag]));
        }
        im_fixed x, y;
        at(target,&x,&y);
        hover(x,y);
        CHECK(!draw() && thick(target,0,false,c[MS_flag]) >= three);
        v->keyboard = true;
        v->focus = GRID;
        for (int i = 0; i < 2; i++) {
            int tile = v->tile_focus = i ? target : clue;
            CHECK(!draw());
            int outer = 0, from;
            while (outer < 24 && close_to(edge(tile,outer,false),edge(tile,0,false))) outer++;
            from = outer+(k == 1);
            if (c[i ? MS_flag : MS_cyan] == c[MS_TextFillColorPrimary]) { /* the two rings are one there */
                CASE(outer >= two+(i ? three : two)-more,theme,k,i,outer);
                continue;
            }
            CASE(outer >= two && outer <= two+more,theme,k,i,outer);
            CASE(thick(tile,from,false,c[i ? MS_flag : MS_cyan]) >= two-more || thick(tile,outer,false,c[i ? MS_flag : MS_cyan]) >= two,theme,k,i,from);
        }
        v->keyboard = false;
        send(MOUSE,true,x,y);
        CHECK(!draw() && !thick(target,0,false,c[MS_flag]));
        im_event away = contact(MOUSE,false,PX(2),PX(60));
        away.kind = IM_POINTER_MOVE;
        window.event(&window,&away);
        CHECK(!draw() && thick(target,0,false,c[MS_flag]) >= three);
        send(MOUSE,false,PX(2),PX(60));
        CHECK(v->hint_open);
        push(MOUSE,CLOSE_HINT);
        window.event(&window,&(im_event){.kind=IM_POINTER_LEAVE});
        v->hover = NO_CONTROL;
        v->tile_hover = -1;
        CHECK(!draw());
        memcpy(kept,pixels,sizeof kept);
        square_release(v);
        CHECK(!draw() && !memcmp(kept,pixels,sizeof(uint32_t)*(size_t)(row_length*(int)((v->height-32)*scale))));
    }
    scale = 1;
    /* On hexagons the fill says it. */
    for (int theme = 0; theme < 2; theme++) {
        CHECK(!lesson(HEXAGON));
        style_update(&v->style,&(im_appearance){0},theme ? FORCE_LIGHT : FORCE_DARK);
        CHECK(!draw());
        const uint32_t *c = v->style.colour;
        memcpy(kept,pixels,sizeof kept);
        ask(MOUSE);
        push(MOUSE,WHY);
        CHECK(!draw());
        int clue = v->hint.source[0], target = v->hint.target[0];
        im_rect r = tile_box(v,clue,IM_ONE,32);
        int spot = (r.top+r.bottom)/2/IM_ONE*row_length+r.left/IM_ONE+5;
        uint32_t cyan = pixels[spot] & 0xffffff;
        CHECK(thick(target,5,false,c[MS_flag]) >= 4);
        CHECK(cyan != (kept[spot] & 0xffffff) && !close_to(cyan,c[MS_flag] & 0xffffff));
        for (int s = 0; s < 24; s += 8) {
            /* 35 percent of cyan over the board's own colour. */
            int part = (int)(cyan>>s & 255)-(int)((c[MS_cyan]>>s & 255)*89/255);
            CHECK(part >= -1 && part <= 255*166/255+1);
        }
        im_fixed x, y;
        at(target,&x,&y);
        send(MOUSE,true,x,y);
        CHECK(!draw() && !thick(target,5,false,c[MS_flag]));
        window.event(&window,&(im_event){.kind=IM_POINTER_CANCEL,.pointer_id=MOUSE});
        CHECK(!draw() && thick(target,5,false,c[MS_flag]) >= 4 && v->hint_open);
        push(MOUSE,CLOSE_HINT);
        window.event(&window,&(im_event){.kind=IM_POINTER_LEAVE});
        v->hover = NO_CONTROL;
        v->tile_hover = -1;
        CHECK(!draw() && !memcmp(kept,pixels,sizeof(uint32_t)*(size_t)(row_length*(v->height-32))));
    }
    return 0;
}

static int lines(void) {
    /* The longest sentences that practice_why builds, with the largest numbers. */
    static const char *const reasons[] = {
        "This 8 has exactly as many covered neighbours as mines left, so all of them are mines.",
        "This 8 already has all its mines, so its other neighbours are safe.",
        "Compare the 8 and the 8. Even with all their shared mines, the marked squares must also be mines.",
        "Compare the 8 and the 8. The shared squares account for all the mines on one side, so the marked squares are safe.",
        "With 211 mines left for 960 squares, every arrangement that fits the marked numbers leaves the marked squares safe.",
        "With 211 mines left for 960 squares, every arrangement that fits the marked numbers puts mines on the marked squares.",
        no_square,bad_flags,no_room};
    for (int wide = 0; wide < 2; wide++) for (unsigned i = 0; i < sizeof reasons/sizeof *reasons; i++) {
        CHECK(!deal(wide ? board_custom(40,8,20) : board_custom(8,8,5),CUSTOM,SQUARE,true,AT_READY));
        CHECK(v->width == (wide ? 1597 : 400));
        ask(MOUSE);
        memcpy(v->hint.text,reasons[i],im_length(reasons[i])+1);
        view_layout(v);
        const Element *body = named(reasons[i]);
        CASE(body && !v->failed && v->line_count >= 1 && v->line_count <= 3 && v->message == 74+20*v->line_count,wide,(int)i,v->line_count,0);
        CHECK(!wide || v->line_count == 1);
        size_t total = 0;
        for (int j = 0; j < v->line_count; j++) {
            Element line = *body;
            line.name = v->lines[j];
            CHECK(view_label(v,&line,NULL,0) <= PX(v->width-56));
            total += im_length(v->lines[j])+1;
        }
        CHECK(total == im_length(reasons[i])+1);
    }
    CHECK(!deal(board_custom(8,8,5),CUSTOM,SQUARE,true,AT_READY));
    ask(MOUSE);
    for (int i = 0; i < 255; i++) v->hint.text[i] = i%5 == 4 ? ' ' : 'm';
    v->hint.text[255] = 0;
    view_layout(v);
    CHECK(v->failed);
    return 0;
}

static int switched(void) {
    for (int s = 0; s < SITUATIONS; s++) for (int on = 0; on < 2; on++) for (int way = 0; way < 2; way++) for (int custom = 0; custom < 2; custom++) {
        Level size = custom ? board_custom(8,9,10) : board_level(EASY);
        CHECK(!deal(size,custom ? CUSTOM : EASY,(Shape)way,!on,s));
        int device = way ? KEYS : MOUSE; /* and nothing else from here to the new game */
        if (!on && s == AT_PLAYING) ask(device);
        CHECK(!show(device,MORE) && checked(0) == !on);
        press(ESCAPE);
        if (way) press(ESCAPE);
        Settings settings = g->settings;
        Score scores[2][4];
        memcpy(scores,g->scores,sizeof scores);
        bool asks = s == AT_PLAYING || s == AT_PAUSED;
        CHECK(!!control(BACK) == !on && !!control(HINT) == !on);
        if (asks) {
            CHECK(!follow() && !pick(device,MORE,0) && v->dialog.owner);
            CHECK(named(on ? "Start with practice mode?" : "Start without practice mode?"));
            ms += 4000;
            CHECK(!draw() && !same());
            press(ESCAPE);
            if (way) press(ESCAPE);
            CHECK(!v->dialog.owner && !same() && g->practice == !on && !writes);
        }
        uint64_t revision = g->revision;
        CHECK(!pick(device,MORE,0));
        if (asks) {
            CHECK(v->dialog.owner && v->keyboard == (way == 1) && (!way || v->focus == ACCEPT));
            go(device,ACCEPT);
        }
        CASE(g->practice == on && !v->dialog.owner && g->board.state == READY && !g->board.paused,s,on,way,custom);
        CHECK(g->level == (custom ? CUSTOM : EASY) && g->board.shape == (Shape)way && silent());
        CHECK(g->board.width == size.width && g->board.count == size.width*size.height && g->board.left == size.mines);
        for (int i = 0; i < g->board.count; i++) CHECK(!g->cells[i].open && !g->cells[i].mark);
        CHECK(!g->entries && !*v->headline && !*v->detail && g->revision == revision+1 && writes == 1);
        CHECK(!memcmp(&settings,&g->settings,sizeof settings) && !memcmp(scores,g->scores,sizeof scores));
        CHECK(window.min_width == (on ? 400 : 360) && (!custom || v->width == (on ? 400 : way ? 367 : 360)));
        CHECK(!!control(BACK) == on && !!control(HINT) == on && !draw() && im_equal(v->seconds,"000"));
        CHECK(named(on ? "Practice: hints and undo, not counted" : "No guessing needed"));
        CHECK(!show(device,MORE) && checked(0) == on);
        press(ESCAPE);
        CHECK(!again(false) && g->practice == on && g->board.state == READY && !g->entries && window.min_width == (on ? 400 : 360));
    }
    /* A save that fails goes first. */
    CHECK(!easy(AT_PLAYING));
    write_status = FILE_WRITE_ERROR;
    v->flag_mode = true;
    touch_tile(MOUSE,99);
    CHECK(v->notice);
    push(MOUSE,CONTINUE_GAME);
    CHECK(!pick(MOUSE,MORE,0) && v->notice && !g->practice && g->board.state == PLAYING);
    /* The save of the new game itself fails. */
    for (int on = 0; on < 2; on++) {
        write_status = FILE_SAVED;
        CHECK(!deal(board_level(EASY),EASY,SQUARE,!on,AT_READY));
        write_status = FILE_WRITE_ERROR;
        CHECK(!pick(MOUSE,MORE,0) && v->notice && v->unsaved);
        CHECK(g->practice == on && g->board.state == READY && !g->entries);
        CHECK(game_decode(&twin,disk,length) == SAVE_OK && twin.practice == !on);
        write_status = FILE_SAVED;
        push(MOUSE,ACCEPT);
        CHECK(!v->notice && !v->unsaved && g->practice == on);
        CHECK(!again(false) && g->practice == on && g->board.state == READY && window.min_width == (on ? 400 : 360));
    }
    return 0;
}

static int counted(void) {
    for (int shape = 0; shape < 2; shape++) {
        CHECK(!lesson((Shape)shape));
        Score scores[2][4];
        for (int s = 0; s < 2; s++) g->scores[s][ALL_LEVELS] = g->scores[s][MEDIUM] = (Score){5,3,2,2,71,300};
        memcpy(scores,g->scores,sizeof scores);
        for (int i = 0; i < 13; i++) {
            if (i < 10) while (g->board.state == PLAYING) CHECK(!step(i%4));
            else {
                int mine = 0;
                while (!g->cells[mine].mine || g->cells[mine].mark) mine++;
                touch_tile(MOUSE,mine);
            }
            CHECK(g->board.state == (i < 10 ? CLEARED : LOST) && !memcmp(scores,g->scores,sizeof scores));
            CHECK(!!named("Practice games are not counted.") == (i < 10));
            CHECK(named("Practice: hints and undo, not counted"));
            undo_key();
            CHECK(g->board.state == PLAYING && !memcmp(scores,g->scores,sizeof scores));
            if (i%2) {
                press(F2);
                v->seed = (uint32_t)i;
                touch_tile(MOUSE,45);
            }
        }
        CHECK(!memcmp(scores,g->scores,sizeof scores));
    }
    return 0;
}

int im_main(void) {
    static const struct { const wchar_t *name; int (*run)(void); } parts[] = {
        {L"walk",walk}, {L"rules",rules}, {L"refusals",refusals}, {L"full",full}, {L"undone",undone}, {L"keys",keys},
        {L"paused",paused}, {L"ended",ended}, {L"sized",sized}, {L"owed",owed}, {L"stored",stored}, {L"restarted",restarted},
        {L"focus",focus}, {L"ringed",ringed}, {L"lines",lines}, {L"switched",switched}, {L"counted",counted},
    };
    bool one = false;
    for (unsigned i = 0; i < sizeof parts/sizeof *parts; i++) one |= im_has_argument(parts[i].name);
    for (unsigned i = 0; i < sizeof parts/sizeof *parts; i++)
        if (!one || im_has_argument(parts[i].name)) CHECK(!parts[i].run());
    square_release(v);
    return 0;
}
