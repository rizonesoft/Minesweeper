#include "make.h"
#include "fixture.h"
#include "checksum.h"

#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)
static Maker work;
static Layout layout;
static Cell cells[960];
static Game game;

/* Independent replay using player moves. Count only known flags and
   covered cells. No mine lookup participates in choosing the next move. */
static int solve(Board *b, int first) {
    if (!board_move(b,first,OPEN,0,0)) return 0;
    for (int pass = 0; pass < b->count && b->state == PLAYING; pass++) {
        int changed = 0;
        for (int i = 0; i < b->count && b->state == PLAYING; i++) {
            if (!b->cells[i].open) continue;
            int near[8], n = neighbours(b->shape,b->width,b->count,i,near);
            int flags = 0, hidden = 0;
            for (int j = 0; j < n; j++) {
                flags += board_face(b,near[j]) == FLAGGED;
                hidden += board_face(b,near[j]) == COVERED;
            }
            int need = b->cells[i].number-flags;
            if (!hidden || (need && need != hidden)) continue;
            for (int j = 0; j < n && b->state == PLAYING; j++) if (board_face(b,near[j]) == COVERED)
                changed += board_move(b,near[j],need ? MARK : OPEN,0,0);
        }
        if (!changed) break;
    }
    return b->state == CLEARED;
}

static int verify(Level l, int level, int shape, int first) {
    Board b;
    int n = l.width*l.height;
    CHECK(layout.size.width == l.width && layout.size.height == l.height && layout.size.mines == l.mines);
    CHECK(layout.first == first && (int)layout.shape == shape && layout.level == level);
    CHECK(board_init(&b,shape,l.width,l.height,cells,960,layout.map,n) && b.left == l.mines);
    CHECK(!cells[first].mine && !cells[first].number);
    for (int i = 0; i < n; i++) {
        int row = i/l.width, col = i%l.width, count = 0;
        for (int y = row-1; y <= row+1; y++) for (int x = col-1; x <= col+1; x++) {
            if (x < 0 || x >= l.width || y < 0 || y >= l.height || (x == col && y == row)) continue;
            int dx = 2*(x-col)+(y%2)-(row%2), dy = y-row;
            if (shape == SQUARE || dx*dx+3*dy*dy == 4) count += layout.map[y*l.width+x];
        }
        CHECK(count == cells[i].number);
    }
    CHECK(solve(&b,first));
    return 0;
}

static Opening offer;
static Game loaded;
static uint8_t bytes[SAVE_MAX];

static uint32_t hash(int n) {
    uint32_t h = 2166136261u;
    for (int i = 0; i < n; i++) h = (h^layout.map[i])*16777619u;
    return h;
}

static int openings(int shape) {
    Level l = board_level(EASY);
    for (int practice = 0; practice <= 1; practice++) {
        CHECK(game_ready(&game,l,EASY,shape,practice));
        CHECK(game_move(&game,0,MARK,1) && !game_move(&game,1,OPEN,2));
        CHECK(game_first(&game,&work,&offer,0,1,MAKE_LIMIT,20) == BAD_REQUEST);
        CHECK(game.board.state == READY && game.board.left == 13 && !game.board.elapsed);
        int len = game_encode(&game,100,bytes,sizeof bytes);
        CHECK(len && game_decode(&loaded,bytes,len) == SAVE_OK && loaded.board.left == 13);
        CHECK(loaded.needs_layout && loaded.cells[0].mark == FLAG && loaded.board.safe == 86);
        for (int i = 0; i < 100; i++) CHECK(!loaded.cells[i].mine);
        CHECK(game_first(&loaded,&work,&offer,55,UINT32_MAX,0,200) == MADE);
        CHECK(loaded.board.state == PLAYING && loaded.cells[55].open && loaded.cells[0].mark == FLAG);
        CHECK(board_elapsed(&loaded.board,300) == 100);
        CHECK(game_first(&loaded,&work,&offer,56,1,MAKE_LIMIT,301) == BAD_REQUEST);
        if (practice) {
            CHECK(game_undo(&loaded,302) && loaded.needs_layout && loaded.cells[0].mark == FLAG);
            CHECK(game_first(&loaded,&work,&offer,99,42,MAKE_LIMIT,303) == MADE);
            CHECK(loaded.cells[99].open && !loaded.cells[99].number && loaded.cells[0].mark == FLAG);
        }
    }
    CHECK(make_board(&work,&layout,99,l,EASY,shape,0,1,1) == BAD_REQUEST);
    CHECK(make_board(&work,&layout,960,l,EASY,shape,100,1,1) == BAD_REQUEST);
    CHECK(make_board(&work,&layout,960,l,EASY,shape,-1,1,1) == BAD_REQUEST);
    CHECK(make_board(&work,&layout,960,l,EASY,(Shape)2,0,1,1) == BAD_REQUEST);
    CHECK(make_board(0,&layout,960,l,EASY,shape,0,1,1) == BAD_REQUEST);
    l.height = INT32_MAX;
    CHECK(make_board(&work,&layout,960,l,CUSTOM,shape,0,1,1) == BAD_REQUEST);
    return 0;
}

static int safety(void) {
    Level small = {8,8,5};
    CHECK(game_ready(&game,(Level){8,8,6},CUSTOM,SQUARE,1));
    /* An altered offer cannot install a stalled layout, even at a safe first cell. */
    offer = (Opening){.owner=&game,.revision=game.revision,
                      .layout={.size=small,.level=CUSTOM,.first=63,.shape=SQUARE,
                               .map={1,1,[9]=1,[16]=1,[17]=1}}};
    CHECK(!game_accept(&game,&work,&offer,1) && game.board.state == READY);
    game.extra_length = EXTRA_LIMIT;
    game.extra[0] = 1;
    game.extra[1] = (EXTRA_LIMIT-3)%256;
    game.extra[2] = (EXTRA_LIMIT-3)/256;
    game.extra[EXTRA_LIMIT-1] = 23;
    CHECK(fixture_start(&game,small,CUSTOM,SQUARE,0,offer.layout.map,64));
    int previous = game_encode(&game,0,bytes,sizeof bytes);
    CHECK(previous && game_decode(&game,bytes,previous) == SAVE_OK);
    CHECK(game_ready(&game,(Level){40,24,211},CUSTOM,HEXAGON,1));
    for (int i = 0; i < HISTORY_LIMIT; i++) CHECK(game_move(&game,0,MARK,i));
    int n = game_encode(&game,5000,bytes,sizeof bytes);
    CHECK(n == SAVE_LIMIT && game_decode(&loaded,bytes,n) == SAVE_OK);
    CHECK(loaded.extra_length == EXTRA_LIMIT && loaded.extra[EXTRA_LIMIT-1] == 23 && loaded.entries == HISTORY_LIMIT);
    game.placement = (SavedWindow){-812,77,640,450,144,true,true};
    CHECK(!game_encode(&game,5000,bytes,SAVE_LIMIT));
    n = game_encode(&game,5000,bytes,sizeof bytes);
    CHECK(n == SAVE_WITH_PLACEMENT && game_decode(&loaded,bytes,n) == SAVE_OK);
    for (int cut = SAVE_LIMIT+1; cut < n; cut++) CHECK(game_decode(&loaded,bytes,cut) == SAVE_DAMAGED);
    CHECK(loaded.extra_length == EXTRA_LIMIT && loaded.extra[EXTRA_LIMIT-1] == 23 && loaded.entries == HISTORY_LIMIT);
    CHECK(loaded.placement.left == -812 && loaded.placement.top == 77 && loaded.placement.width == 640 &&
          loaded.placement.height == 450 && loaded.placement.dpi == 144 && loaded.placement.maximized &&
          loaded.placement.unfitted);
    for (int state = 0; state < 4; state++) {
        game.placement.maximized = state & 1;
        game.placement.unfitted = state>>1;
        CHECK(game_encode(&game,5000,bytes,sizeof bytes) == n && bytes[n-5] == state);
        CHECK(game_decode(&loaded,bytes,n) == SAVE_OK);
        CHECK(loaded.placement.maximized == (state & 1) && loaded.placement.unfitted == (state>>1));
    }
    /* Remembered custom board (CST1) alongside max history, extensions, and placement. */
    game.custom = (Level){7,8,5};
    CHECK(!game_encode(&game,5000,bytes,sizeof bytes));
    game.custom = (Level){30,20,110};
    CHECK(!game_encode(&game,5000,bytes,SAVE_WITH_PLACEMENT));
    n = game_encode(&game,5000,bytes,sizeof bytes);
    CHECK(n == SAVE_MAX && game_decode(&loaded,bytes,n) == SAVE_OK);
    CHECK(loaded.custom.width == 30 && loaded.custom.height == 20 && loaded.custom.mines == 110);
    CHECK(loaded.extra_length == EXTRA_LIMIT && loaded.extra[EXTRA_LIMIT-1] == 23 && loaded.entries == HISTORY_LIMIT);
    CHECK(loaded.placement.width == 640 && loaded.placement.height == 450);
    for (int cut = SAVE_WITH_PLACEMENT+1; cut < n; cut++) CHECK(game_decode(&loaded,bytes,cut) == SAVE_DAMAGED);
    /* Invalid CST1 payload returns SAVE_UNSUPPORTED without overwriting loaded. */
    bytes[n-4-PLACEMENT_BYTES-CUSTOM_BYTES+7] = 7;
    {
        uint32_t crc = im_crc32(bytes,n-4);
        for (int i = 0; i < 4; i++) bytes[n-4+i] = (uint8_t)(crc >> (8*i));
    }
    CHECK(game_decode(&loaded,bytes,n) == SAVE_UNSUPPORTED && loaded.custom.width == 30);
    /* Record-win TLV, CST1, WND1, and full unknown extensions coexist cleanly. */
    game.placement = (SavedWindow){0};
    game.custom = (Level){0};
    game.extra_length = 0;
    game.scores[SQUARE][EASY] = (Score){0};
    CHECK(fixture_start(&game,board_level(EASY),EASY,SQUARE,0,
                        (const uint8_t[100]){1,1,1,1,1,1,1,1,1,1,1,1,1,1},100));
    for (int i = 14; i < 100 && game.board.state <= PLAYING; i++)
        if (!game.cells[i].open) CHECK(game_move(&game,i,OPEN,5000));
    CHECK(game.board.state == CLEARED && game.new_best);
    game.custom = (Level){18,12,38};
    game.placement = (SavedWindow){10,20,427,573,96,false,false};
    game.extra_length = EXTRA_LIMIT;
    game.extra[0] = 1;
    game.extra[1] = (EXTRA_LIMIT-3)%256;
    game.extra[2] = (EXTRA_LIMIT-3)/256;
    game.extra[EXTRA_LIMIT-1] = 42;
    n = game_encode(&game,5000,bytes,sizeof bytes);
    CHECK(n && game_decode(&loaded,bytes,n) == SAVE_OK && loaded.new_best);
    CHECK(loaded.custom.width == 18 && loaded.custom.height == 12 && loaded.custom.mines == 38);
    CHECK(loaded.placement.width == 427 && loaded.placement.height == 573);
    CHECK(loaded.extra_length == EXTRA_LIMIT && loaded.extra[EXTRA_LIMIT-1] == 42);
    game.placement = (SavedWindow){0};
    game.custom = (Level){0};
    game.extra_length = 0;
    return 0;
}

static int custom(void) {
    Level l = {8,8,14};
    CHECK(game_ready(&game,l,CUSTOM,SQUARE,1));
    uint64_t prior = game.revision;
    CHECK(game_first(&game,&work,&offer,12,0,0,1) == UNPROVED && !offer.owner);
    CHECK(game_first(&game,&work,&offer,12,0,1,1) == UNPROVED && !offer.owner);
    CHECK(game_first(&game,&work,&offer,12,0,2,1) == OFFER);
    CHECK(game.board.state == READY && game.revision == prior && game.board.left == 14);
    CHECK(work.attempts == 2 && work.reduced == 1 && offer.layout.size.mines == 13);
    game_decline(&offer);
    CHECK(!game_accept(&game,&work,&offer,1) && game.revision == prior && game.board.left == 14);
    CHECK(game_first(&game,&work,&offer,12,0,2,1) == OFFER);
    CHECK(game_move(&game,63,MARK,1) && !game_accept(&game,&work,&offer,2));
    CHECK(game_move(&game,63,MARK,2));
    CHECK(game_first(&game,&work,&offer,12,0,2,3) == OFFER);
    CHECK(game_accept(&game,&work,&offer,4) && !game_accept(&game,&work,&offer,5));
    CHECK(game.cells[12].open && !game.cells[12].number);
    for (int i = 0; i < 64; i++) CHECK(game.cells[i].mine == offer.layout.map[i]);
    layout = offer.layout;
    l.mines = 13;
    return verify(l,CUSTOM,SQUARE,12);
}

static int in_time(int level, int64_t ns) {
    return ns > 0 && (level == CUSTOM ? ns <= 2000000000 : ns < 100000000);
}

int make_tests(void) {
    CHECK(in_time(HARD,99999999) && !in_time(HARD,100000000));
    CHECK(in_time(CUSTOM,2000000000) && !in_time(CUSTOM,2000000001));
    const uint32_t vectors[2][3] = {{3697058835u,3412930413u,595753348u},{3986255129u,272697401u,3288722824u}};
    for (int shape = 0; shape < 2; shape++) {
        int result = openings(shape);
        if (result) return result;
    }
    int result = safety();
    if (!result) result = custom();
    if (result) return result;
    for (int shape = 0; shape < 2; shape++) for (int level = EASY; level <= HARD; level++) {
        Level l = board_level(level);
        int count = l.width*l.height;
        uint32_t hashes[100];
        int distinct = 0;
        for (int first = 0; first < count; first++) {
            CHECK(make_board(&work,&layout,960,l,level,shape,first,UINT32_MAX,0) == MADE && work.recovery);
            int failure = verify(l,level,shape,first);
            if (failure) return failure;
        }
        for (int seed = 0; seed < 10000; seed++) {
            int first = seed < 100 ? 0 : seed%count;
            CHECK(make_board(&work,&layout,960,l,level,shape,first,seed,MAKE_LIMIT) == MADE);
            if (!seed) CHECK(hash(count) == vectors[shape][level]);
            if (seed < 100) {
                uint32_t key = hash(count);
                int i = 0;
                while (i < distinct && hashes[i] != key) i++;
                if (i == distinct) hashes[distinct++] = key;
            }
            int failure = verify(l,level,shape,first);
            if (failure) return failure;
        }
        CHECK(distinct >= 95);
    }
    Level l = board_level(EASY);
    CHECK(make_board(&work,&layout,960,l,EASY,SQUARE,6,6,MAKE_LIMIT) == MADE);
    CHECK(work.moves == 1 && work.attempts == 2 && !work.recovery);
    Board b;
    CHECK(board_init(&b,SQUARE,10,10,cells,960,work.initial,100) && !solve(&b,6));
    int changed = 0;
    for (int i = 0; i < 100; i++) changed += work.initial[i] != layout.map[i];
    CHECK(changed == 2);
    CHECK(!verify(l,EASY,SQUARE,6));
    return 0;
}

#ifdef _WIN32
#include <impossible/thread.h>
#include <impossible/text.h>

/* Timings belong to the host test, never to seeded generation. */
static int measure(int shape, int level, int allowance) {
    Level l = level == CUSTOM ? board_custom(40,24,211) : board_level(level);
    int64_t samples[100];
    int full = 0, offers = 0, recovered = 0;
    for (int seed = 0; seed < 100; seed++) {
        int first = seed*97%(l.width*l.height);
        int64_t start = im_clock_monotonic_ns();
        Made result = make_board(&work,&layout,960,l,level,shape,first,seed,allowance);
        int64_t elapsed = im_clock_monotonic_ns()-start;
        CHECK(elapsed > 0 && result != BAD_REQUEST);
        recovered += work.recovery;
        full += result == MADE;
        offers += result == OFFER;
        if (result == MADE || result == OFFER) {
            Level expected = l;
            expected.mines -= work.reduced;
            CHECK((result == MADE) == (work.reduced == 0));
            CHECK(!verify(expected,level,shape,first));
        } else CHECK(level == CUSTOM && work.attempts == MAKE_LIMIT);
        int j = seed;
        while (j > 0 && samples[j-1] > elapsed) { samples[j] = samples[j-1]; j--; }
        samples[j] = elapsed;
    }
    im_text line = {0};
    im_add(&line,shape == HEXAGON ? "hex " : "square ");
    im_add_number(&line,level,1);
    im_add(&line," attempts ");
    im_add_number(&line,allowance,1);
    im_add(&line," recovered ");
    im_add_number(&line,recovered,1);
    im_add(&line," made ");
    im_add_number(&line,full,1);
    im_add(&line," offered ");
    im_add_number(&line,offers,1);
    im_add(&line," p99 / worst us ");
    im_add_number(&line,samples[98]/1000,1);
    im_add(&line," / ");
    im_add_number(&line,samples[99]/1000,1);
    im_add(&line,"\n");
    int ok = !line.failed && im_print(line.data);
    im_text_free(&line);
    CHECK(ok && full >= (level == CUSTOM ? 1 : 100) && full+offers == 100);
    if (!allowance) CHECK(recovered == 100);
    if (allowance == 1) CHECK(recovered > 0);
    CHECK(in_time(level,samples[98]));
    return 0;
}

int make_timings(void) {
    for (int shape = 0; shape < 2; shape++) for (int level = EASY; level <= CUSTOM; level++) {
        int result = measure(shape,level,MAKE_LIMIT);
        if (!result && level != CUSTOM) result = measure(shape,level,0);
        if (!result && level != CUSTOM) result = measure(shape,level,1);
        if (result) return result;
    }
    return 0;
}
#endif
