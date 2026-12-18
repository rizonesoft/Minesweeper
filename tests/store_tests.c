#include "fixture.h"
#include "store.h"
#include "checksum.h"

#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)
static Game game, loaded;
static uint8_t bytes[SAVE_LIMIT], map[960];
static uint32_t seed = 32;
static uint32_t random_word(void) {
    seed = seed*1664525u+1013904223u;
    return seed;
}

static int start(int level, int shape, int practice) {
    Level l = level == CUSTOM ? board_custom(8,8,5) : board_level(level);
    int n = l.width*l.height;
    for (int i = 0; i < n; i++) map[i] = i < l.mines;
    return fixture_start(&game,l,level,shape,practice,map,n);
}

static int scores(void) {
    unsigned played[2][4] = {{0}}, wins[2][4] = {{0}}, streak[2][4] = {{0}};
    unsigned longest[2][4] = {{0}}, total[2][4] = {{0}}, best[2][4] = {{0}};
    CHECK(!win_percent(&game.scores[0][0]) && !average_time(&game.scores[0][0]));
    int custom[2] = {0};
    for (int i = 0; i < 500; i++) {
        int shape = i%2, level = (i/2)%4;
        int win = i%7 != 0, practice = i%11 == 0;
        if (level == CUSTOM && !practice) custom[shape]++;
        CHECK(start(level,shape,practice));
        int first = game.board.left;
        CHECK(game_move(&game,first,OPEN,100));
        CHECK(game.board.state == PLAYING);
        if (i%17 == 0) {
            CHECK(start(level,shape,practice));
            CHECK(game_move(&game,first,OPEN,100));
        }
        for (int j = win ? first+1 : 0; j < game.board.count && game.board.state == PLAYING; j++)
            game_move(&game,j,OPEN,100+i*1000);
        CHECK(game.board.state == (win ? CLEARED : LOST));
        CHECK(!game_move(&game,0,OPEN,999999));
        int n = game_encode(&game,0,bytes,sizeof bytes);
        CHECK(n && game_decode(&loaded,bytes,n) == SAVE_OK);
        CHECK(!game_move(&loaded,0,OPEN,999999));
        for (int s = 0; s < 2; s++) for (int k = 0; k < 4; k++) {
            if (s == shape && level != CUSTOM && !practice && (k == level || k == ALL_LEVELS)) {
                played[s][k]++;
                if (win) {
                    unsigned secs = i+1;
                    total[s][k] += secs;
                    if (!wins[s][k]++ || secs < best[s][k]) best[s][k] = secs;
                    if (++streak[s][k] > longest[s][k]) longest[s][k] = streak[s][k];
                } else streak[s][k] = 0;
            }
            Score *sco = &loaded.scores[s][k];
            CHECK(sco->games == played[s][k] && sco->wins == wins[s][k]);
            CHECK(sco->streak == streak[s][k] && sco->longest == longest[s][k]);
            CHECK(sco->best == best[s][k] && sco->seconds == total[s][k]);
            if (wins[s][k]) CHECK(average_time(sco) == total[s][k]/wins[s][k]);
            if (played[s][k]) CHECK(win_percent(sco) == 100*wins[s][k]/played[s][k]);
        }
    }
    CHECK(custom[0] && custom[1]);
    return 0;
}

static void seal(int n) {
    uint32_t crc = im_crc32(bytes,n-4);
    for (int i = 0; i < 4; i++) bytes[n-4+i] = (uint8_t)(crc >> (8*i));
}

int store_tests(void) {
    int result = scores();
    if (result) return result;
    CHECK(start(CUSTOM,0,1));
    game.settings = (Settings){2,1,1,0,1};
    game.extra_length = 4;
    game.extra[0] = 7; game.extra[1] = 1; game.extra[2] = 0; game.extra[3] = 212;
    CHECK(game_move(&game,0,MARK,0) && game_move(&game,0,MARK,0));
    CHECK(game_move(&game,5,OPEN,10000));
    int n = game_encode(&game,13000,bytes,sizeof bytes);
    CHECK(n && !game_encode(&game,13000,bytes,n-1));
    CHECK(game_decode(&loaded,bytes,n) == SAVE_OK);
    CHECK(loaded.board.paused && loaded.board.elapsed == 3000 && loaded.board.cells == loaded.cells);
    CHECK(loaded.practice && loaded.level == CUSTOM && loaded.settings.questions && loaded.settings.theme == 2);
    CHECK(loaded.cells[0].mark == QUESTION && loaded.board.left == 5);
    CHECK(board_pause(&loaded.board,0,1) && game_move(&loaded,0,MARK,2));
    CHECK(board_elapsed(&loaded.board,1001) == 4000);
    CHECK(game_encode(&loaded,1001,bytes,sizeof bytes) == n+ENTRY_SIZE);
    n += ENTRY_SIZE;
    CHECK(game_decode(&game,bytes,n) == SAVE_OK && game.extra_length == 4 && game.extra[3] == 212);
    for (int i = 0; i < n; i++) CHECK(game_decode(&loaded,bytes,i) == SAVE_DAMAGED);
    for (int i = 0; i < n; i++) {
        bytes[i] ^= 128;
        CHECK(game_decode(&loaded,bytes,n) != SAVE_OK);
        bytes[i] ^= 128;
    }
    bytes[4] += 3;
    seal(n);
    CHECK(game_decode(&loaded,bytes,n) == SAVE_UNSUPPORTED);
    bytes[4] -= 3;
    int bad[] = {5,6,7,8,9,10,11,12,13,14,15,16,17,26,n-9,n-7};
    for (unsigned i = 0; i < sizeof bad/sizeof *bad; i++) {
        int at = bad[i];
        uint8_t old = bytes[at];
        bytes[at] = 255;
        seal(n);
        CHECK(game_decode(&loaded,bytes,n) == SAVE_DAMAGED);
        bytes[at] = old;
    }
    bytes[n-8-64] = 3; /* A mine may not be open in a playing game. */
    seal(n);
    CHECK(game_decode(&loaded,bytes,n) == SAVE_DAMAGED);
    bytes[n-8-64] = 1;
    bytes[n-8] = 0;
    seal(n);
    CHECK(game_decode(&loaded,bytes,n) == SAVE_DAMAGED);
    uint8_t seen[1024] = {0};
    for (int j = 0; j < 100000; j++) {
        int length = random_word() >> 22;
        seen[length] = 1;
        for (int i = 0; i < length; i++) bytes[i] = (uint8_t)(random_word() >> 24);
        CHECK(game_decode(&loaded,bytes,length) == SAVE_DAMAGED);
    }
    for (int i = 0; i < 1024; i++) CHECK(seen[i]);
    CHECK(loaded.board.elapsed == 3000 && loaded.cells[0].mark == NONE);
    CHECK(start(EASY,0,0));
    CHECK(game_move(&game,0,MARK,0));
    n = game_encode(&game,1,bytes,sizeof bytes);
    CHECK(n && game_decode(&loaded,bytes,n) == SAVE_OK && loaded.board.state == READY);
    CHECK(loaded.board.left == 13 && loaded.cells[0].mark == FLAG);
    game.board.shape = (Shape)2;
    CHECK(!game_move(&game,1,OPEN,1) && game.board.state == READY);
    CHECK(!game_encode(&game,1,bytes,sizeof bytes));
    game.board.shape = SQUARE;
    CHECK(bytes[4] == 2);
    bytes[4] = 1;
    seal(n);
    CHECK(game_decode(&loaded,bytes,n) == SAVE_OK && loaded.board.shape == SQUARE);
    bytes[6] = 1;
    seal(n);
    CHECK(game_decode(&loaded,bytes,n) == SAVE_UNSUPPORTED && loaded.board.shape == SQUARE);
    for (int k = 0; k < 4; k++) game.scores[SQUARE][k] = (Score){0};
    Score *easy = &game.scores[SQUARE][EASY], *all = &game.scores[SQUARE][ALL_LEVELS];
    *easy = *all = (Score){3,2,0,1,1,2};
    n = game_encode(&game,1,bytes,sizeof bytes);
    CHECK(n && game_decode(&loaded,bytes,n) == SAVE_DAMAGED);
    *easy = *all = (Score){2,1,0,1,1,1};
    all->streak = 1;
    n = game_encode(&game,1,bytes,sizeof bytes);
    CHECK(n && game_decode(&loaded,bytes,n) == SAVE_DAMAGED);
    all->streak = 0;
    n = game_encode(&game,1,bytes,sizeof bytes);
    CHECK(n && game_decode(&loaded,bytes,n) == SAVE_OK);
    game.board.width = 0;
    CHECK(!game_encode(&game,0,bytes,sizeof bytes));
    return 0;
}
