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

/* Enumerate every chronological history through six finishes. For each
   distinct set of level records, try every aggregate current/longest pair. */
static int histories(void) {
    enum { LIMIT = 6, SEQUENCES = 6*6*6*6*6*6 };
    static struct { Score level[3]; uint64_t possible; } groups[SEQUENCES];
    for (int size = 1, sequences = 6; size <= LIMIT; size++, sequences *= 6) {
        int used = 0;
        for (int i = 0; i < sequences; i++) {
            Score record[4] = {0};
            int events = i;
            for (int j = 0; j < size; j++, events /= 6) {
                for (int bucket = 0; bucket < 2; bucket++) {
                    int k = bucket ? ALL_LEVELS : events%6/2;
                    Score *r = &record[k];
                    r->games++;
                    if (events%2) {
                        r->wins++;
                        r->best = 1;
                        r->seconds++;
                        if (++r->streak > r->longest) r->longest = r->streak;
                    } else r->streak = 0;
                }
            }
            int group = 0;
            for (; group < used; group++) {
                int same = 1;
                for (int k = 0; k < ALL_LEVELS; k++) {
                    Score a = groups[group].level[k], b = record[k];
                    if (a.games != b.games || a.wins != b.wins || a.streak != b.streak || a.longest != b.longest) same = 0;
                }
                if (same) break;
            }
            if (group == used) {
                for (int k = 0; k < ALL_LEVELS; k++) groups[group].level[k] = record[k];
                groups[used++].possible = 0;
            }
            Score all = record[ALL_LEVELS];
            groups[group].possible |= 1ull << (all.streak*7+all.longest);
        }
        for (int i = 0; i < used; i++) {
            Score total = {.games=size};
            for (int k = 0; k < ALL_LEVELS; k++) {
                game.scores[SQUARE][k] = groups[i].level[k];
                total.wins += groups[i].level[k].wins;
            }
            total.seconds = total.wins;
            total.best = total.wins != 0;
            for (total.streak = 0; total.streak <= total.wins; total.streak++)
                for (total.longest = total.streak; total.longest <= total.wins; total.longest++) {
                    game.scores[SQUARE][ALL_LEVELS] = total;
                    int n = game_encode(&game,1,bytes,sizeof bytes);
                    int expected = (groups[i].possible >> (total.streak*7+total.longest)) & 1;
                    CHECK(n && (game_decode(&loaded,bytes,n) == SAVE_OK) == expected);
                }
        }
    }
    return 0;
}

static int alike(const void *a, const void *b, unsigned n) {
    const uint8_t *x = a, *y = b;
    while (n && *x == *y) x++, y++, n--;
    return !n;
}

/* A reset takes the scores of one shape and nothing else. */
static int forgotten(void) {
    static Game before;
    for (int shape = 0; shape < 2; shape++) for (int level = 0; level <= CUSTOM; level++) for (int state = READY; state <= LOST; state++) {
        for (int s = 0; s < 2; s++) for (int k = 0; k < 4; k++) game.scores[s][k] = (Score){0};
        game.settings = (Settings){2,1,1,0,1};
        CHECK(start(level,shape,0));
        if (state != READY) CHECK(game_move(&game,game.board.left,OPEN,100));
        if (state == LOST) CHECK(game_move(&game,0,OPEN,5100));
        for (int i = game.board.left; state == CLEARED && i < game.board.count; i++) if (!game.cells[i].open) game_move(&game,i,OPEN,5100);
        CHECK(game.board.state == (State)state && game.new_best == (state == CLEARED && level != CUSTOM));
        for (int s = 0; s < 2; s++) if (s != shape || state < CLEARED)
            game.scores[s][HARD] = game.scores[s][ALL_LEVELS] = (Score){5,3,2,2,71,300};
        uint8_t *to = (uint8_t *)&before;
        const uint8_t *from = (const uint8_t *)&game;
        for (unsigned i = 0; i < sizeof game; i++) to[i] = from[i];
        game_forget(&game,(Shape)shape);
        CHECK(game.revision == before.revision+1);
        before.revision++;
        before.new_best = false;
        for (int k = 0; k < 4; k++) before.scores[shape][k] = (Score){0};
        CHECK(alike(&before,&game,sizeof game));
        int n = game_encode(&game,6000,bytes,sizeof bytes);
        CHECK(n && game_decode(&loaded,bytes,n) == SAVE_OK && !loaded.new_best && loaded.board.state == game.board.state);
        CHECK(alike(loaded.scores,game.scores,sizeof game.scores));
    }
    return 0;
}

int store_tests(void) {
    int result = scores();
    if (!result) result = forgotten();
    if (result) return result;
    CHECK(start(CUSTOM,0,1));
    game.settings = (Settings){2,1,1,0,1};
    game.extra_length = 4;
    game.extra[0] = 7; game.extra[1] = 1; game.extra[2] = 0; game.extra[3] = 212;
    CHECK(game_move(&game,0,MARK,0) && game_move(&game,0,MARK,0));
    CHECK(game_move(&game,5,OPEN,10000));
    int n = game_encode(&game,13000,bytes,sizeof bytes);
    CHECK(n && !game_encode(&game,13000,bytes,n-1));
    loaded.settings = (Settings){0,0,0,1,0};
    CHECK(game_decode(&loaded,bytes,n) == SAVE_OK);
    CHECK(loaded.board.paused && loaded.board.elapsed == 3000 && loaded.board.cells == loaded.cells);
    CHECK(loaded.practice && loaded.level == CUSTOM && loaded.settings.questions && loaded.settings.theme == 2);
    CHECK(loaded.settings.timer == game.settings.timer && loaded.settings.sounds == game.settings.sounds &&
          loaded.settings.animations == game.settings.animations);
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
    result = histories();
    if (result) return result;
    /* Two final runs must share the slots before the last loss.
       The later level needs all its wins in one slot. */
    for (uint32_t wins = 2; wins <= 1000000000; wins *= 2) {
        Score *levels = game.scores[SQUARE];
        levels[EASY] = levels[MEDIUM] = (Score){wins+1,wins,wins,wins,1,wins};
        levels[HARD] = (Score){.games=1};
        levels[ALL_LEVELS] = (Score){2*wins+3,2*wins,0,wins-1,1,2*wins};
        n = game_encode(&game,1,bytes,sizeof bytes);
        CHECK(n && game_decode(&loaded,bytes,n) == SAVE_DAMAGED);
        levels[ALL_LEVELS].longest = wins;
        n = game_encode(&game,1,bytes,sizeof bytes);
        CHECK(n && game_decode(&loaded,bytes,n) == SAVE_OK);
    }
    game.board.width = 0;
    CHECK(!game_encode(&game,0,bytes,sizeof bytes));
    return 0;
}
