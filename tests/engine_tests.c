#include "engine.h"

#define CHECK(condition) do { if (!(condition)) return (__LINE__ % 250) + 1; } while (0)
static Cell cells[250000];
static uint8_t mines[250000];
static Board b;
static Shape shape;

static Board saved;
static Cell saved_cells[250000];

static void snapshot(void) {
    saved = b;
    for (int i = 0; i < b.count; i++) saved_cells[i] = cells[i];
}

static int unchanged(void) {
    if (saved.cells != b.cells || saved.shape != b.shape || saved.width != b.width || saved.count != b.count ||
        saved.safe != b.safe || saved.left != b.left || saved.hit != b.hit || saved.state != b.state ||
        saved.paused != b.paused || saved.elapsed != b.elapsed || saved.resumed != b.resumed) return 0;
    for (int i = 0; i < b.count; i++) {
        Cell a = saved_cells[i], c = cells[i];
        if (a.mine != c.mine || a.number != c.number || a.open != c.open ||
            a.mark != c.mark || a.next != c.next) return 0;
    }
    return 1;
}

static int corrupted;

static int move_checked(int index, Move move, int questions, uint64_t now) {
    snapshot();
    int accepted = board_move(&b,index,move,questions,now);
    if (!accepted && !unchanged()) corrupted = 1;
    return accepted;
}

static int limits(void) {
    const int levels[][3] = {{10,10,14},{15,13,34},{24,16,81}};
    for (int i = 0; i < 3; i++) {
        Level l = board_level(i);
        CHECK(l.width == levels[i][0] && l.height == levels[i][1] && l.mines == levels[i][2]);
    }
    for (int w = 7; w <= 41; w++) for (int h = 7; h <= 25; h++) {
        int x = w < 8 ? 8 : w > 40 ? 40 : w, y = h < 8 ? 8 : h > 24 ? 24 : h;
        int high = x*y*22/100;
        for (int count = 4; count <= high+1; count++) {
            Level l = board_custom(w,h,count);
            int expected = count == 4 ? 5 : count > high ? high : count;
            CHECK(l.width == x && l.height == y && l.mines == expected);
        }
    }
    CHECK(board_init(&b,shape,500,500,cells,250000,mines,250000));
    CHECK(move_checked(0,OPEN,0,0) && b.state == CLEARED && b.safe == 0);
    snapshot();
    CHECK(!board_init(&b,shape,500,500,cells,249999,mines,250000));
    CHECK(!board_init(&b,shape,500,500,cells,250000,mines,249999));
    CHECK(!board_init(&b,shape,INT32_MAX,INT32_MAX,cells,250000,mines,250000));
    CHECK(!board_init(&b,shape,0,4,cells,250000,mines,250000));
    mines[1] = 2;
    CHECK(!board_init(&b,shape,2,2,cells,4,mines,4));
    CHECK(unchanged());
    mines[1] = 0;
    return 0;
}

static int marking(void) {
    const uint8_t next[2][3] = {{FLAG,NONE,FLAG},{FLAG,QUESTION,NONE}};
    mines[0] = 1;
    for (int questions = 0; questions < 2; questions++) for (int mark = 0; mark < 3; mark++) {
        CHECK(board_init(&b,shape,3,3,cells,9,mines,9));
        for (int i = 0; i < mark; i++) CHECK(move_checked(1,MARK,1,0));
        CHECK(move_checked(1,MARK,questions,0));
        CHECK(cells[1].mark == next[questions][mark]);
    }
    CHECK(board_init(&b,shape,3,3,cells,9,mines,9));
    CHECK(move_checked(1,MARK,1,0) && move_checked(8,OPEN,1,10));
    CHECK(b.safe == 1 && b.state == PLAYING && cells[1].mark == FLAG && !cells[1].open);
    CHECK(!move_checked(8,MARK,1,11) && !move_checked(8,CHORD,1,11));
    CHECK(!move_checked(1,OPEN,1,11) && !move_checked(1,CHORD,1,11));
    CHECK(board_pause(&b,1,11));
    snapshot();
    CHECK(!move_checked(0,OPEN,1,12) && !move_checked(4,CHORD,1,12));
    CHECK(unchanged());
    CHECK(board_pause(&b,0,13) && move_checked(1,MARK,1,13));
    CHECK(move_checked(1,OPEN,1,14) && b.state == CLEARED && cells[1].mark == NONE);
    mines[0] = 0;
    return 0;
}

static int examples(void) {
    const uint8_t mf[] = {1,2,30,41,47,50,52,58,65,66,68,71,80,91};
    for (int i = 0; i < 14; i++) mines[mf[i]] = 1;
    for (int win = 0; win < 2; win++) {
        CHECK(board_init(&b,shape,10,10,cells,100,mines,100));
        CHECK(board_seconds(&b,8000) == 0);
        CHECK(move_checked(44,OPEN,0,1000));
        for (int i = 0; i < 4; i++) CHECK(move_checked(mf[i],MARK,0,1100));
        if (win) {
            for (int i = 0; i < 100; i++) if (!mines[i]) move_checked(i,OPEN,0,42000);
            CHECK(b.state == CLEARED && b.safe == 0 && b.left == 0);
            for (int i = 0; i < 100; i++) CHECK(mines[i] ? cells[i].mark == FLAG : cells[i].open);
        } else {
            CHECK(move_checked(47,OPEN,0,42000) && b.state == LOST && b.hit == 47);
            CHECK(board_face(&b,47) == HIT && board_face(&b,91) == MINE);
        }
        CHECK(board_seconds(&b,90000) == 42);
        snapshot();
        for (int i = 0; i < 100; i++) for (int m = OPEN; m <= CHORD; m++)
            CHECK(!move_checked(i,m,1,90000) && unchanged());
    }
    CHECK(board_init(&b,shape,10,10,cells,100,mines,100));
    for (int i = 0; i < 15; i++) CHECK(move_checked(i,MARK,1,0));
    CHECK(b.left == -1 && !move_checked(0,OPEN,1,1000));
    CHECK(move_checked(0,MARK,1,2000) && b.left == 0 && cells[0].mark == QUESTION);
    CHECK(board_seconds(&b,3000) == 0);
    CHECK(move_checked(0,OPEN,1,3000) && cells[0].mark == NONE);
    CHECK(board_pause(&b,1,3900) && !move_checked(1,MARK,1,4200));
    CHECK(board_seconds(&b,6000) == 1 && board_pause(&b,0,6000));
    CHECK(board_seconds(&b,6099) == 1 && board_seconds(&b,6100) == 2);
    CHECK(board_seconds(&b,2000000) == 999 && board_elapsed(&b,2000000) == 1994900);
    for (int i = 0; i < 100; i++) mines[i] = 0;
    mines[0] = 1;
    if (shape == HEXAGON) { mines[0] = 0; mines[2] = 1; }
    for (int flag = 0; flag <= 1; flag++) {
        CHECK(board_init(&b,shape,3,3,cells,9,mines,9));
        CHECK(!move_checked(9,OPEN,0,1) && !move_checked(-1,OPEN,0,1));
        CHECK(move_checked(4,OPEN,0,1) && !move_checked(4,CHORD,0,1));
        CHECK(move_checked(shape == HEXAGON && !flag ? 2 : flag,MARK,0,1) && move_checked(4,CHORD,0,2));
        CHECK(b.state == (flag ? LOST : CLEARED));
        if (flag) CHECK(b.hit == (shape == HEXAGON ? 2 : 0) && board_face(&b,1) == WRONG);
    }
    return 0;
}

/* Small-board oracle. Compute adjacency by distance and expand by repeated scans. */
static uint32_t seed = 371;
static int pick(int n) {
    seed = seed * 1664525u + 1013904223u;
    return (int)((seed >> 8) % (uint32_t)n);
}

static int adjacent(int a, int c, int w) {
    int dx = a%w - c%w, dy = a/w - c/w;
    if (shape == HEXAGON) {
        int x = dx*2+(a/w%2)-(c/w%2);
        return x*x+3*dy*dy == 4;
    }
    return a != c && dx >= -1 && dx <= 1 && dy >= -1 && dy <= 1;
}

static int model(void) {
    int w = 0, n = 0, status = LOST, hit = -1;
    int visible[64], mark[64], number[64];
    for (int step = 0; step < 1000000; step++) {
        if (status == LOST || status == CLEARED || step % 100 == 0) {
            w = 2 + pick(7);
            n = w * (2 + pick(7));
            for (int i = 0; i < n; i++) {
                mines[i] = pick(5) == 0;
                visible[i] = mark[i] = number[i] = 0;
            }
            mines[0] = 1;
            mines[n-1] = 0;
            for (int i = 0; i < n; i++) for (int j = 0; j < n; j++)
                if (adjacent(i,j,w)) number[i] += mines[j];
            CHECK(board_init(&b,shape,w,n/w,cells,64,mines,n));
            status = READY;
            hit = -1;
        }
        int k = pick(n), action = pick(3), questions = pick(2);
        move_checked(k,action,questions,step);
        if (action == MARK && !visible[k]) mark[k] = (mark[k]+1) % (questions ? 3 : 2);
        int flags = 0;
        for (int i = 0; i < n; i++) flags += adjacent(k,i,w) && mark[i] == FLAG;
        int around = action == CHORD && visible[k] && number[k] && flags == number[k];
        for (int i = 0; i < n; i++) {
            if (!(around && adjacent(i,k,w)) && !(action == OPEN && i == k)) continue;
            if (visible[i] || mark[i] == FLAG) continue;
            visible[i] = 1;
            mark[i] = NONE;
            status = PLAYING;
            if (mines[i]) { status = LOST; hit = i; break; }
            int changed = 1, fresh[64] = {0};
            fresh[i] = 1;
            while (changed) {
                changed = 0;
                for (int j = 0; j < n; j++) if (fresh[j] && !number[j])
                    for (int q = 0; q < n; q++) if (!visible[q] && mark[q] != FLAG && adjacent(j,q,w)) {
                        fresh[q] = visible[q] = changed = 1;
                        mark[q] = NONE;
                    }
            }
        }
        int safe = 0, left = 0;
        for (int i = 0; i < n; i++) safe += !visible[i] && !mines[i];
        if (!safe && status != LOST) status = CLEARED;
        for (int i = 0; i < n; i++) {
            if (status == CLEARED && mines[i]) mark[i] = FLAG;
            left += mines[i] - (mark[i] == FLAG);
            CHECK(cells[i].number == number[i] && cells[i].mine == mines[i]);
            CHECK(cells[i].open == visible[i] && cells[i].mark == mark[i]);
        }
        CHECK((int)b.state == status && b.hit == hit && b.left == left && b.safe == safe);
    }
    return 0;
}

int reason_tests(Shape shape);
int hex_tests(void);
int practice_tests(void);
int make_tests(void);
int make_timings(void);
int store_tests(void);

static int rules(void) {
    for (int i = 0; i < 250000; i++) mines[i] = 0;
    seed = 371;
    int result = limits();
    if (!result) result = marking();
    if (!result) result = examples();
    if (!result) result = model();
    if (result || corrupted) return result ? result : corrupted;
    return reason_tests(shape);
}

int im_main(void) {
    int result = hex_tests();
    for (shape = SQUARE; !result && shape <= HEXAGON; shape++) result = rules();
    if (!result) result = store_tests();
    if (!result) result = practice_tests();
    if (!result) result = make_tests();
#ifdef _WIN32
    if (!result) result = make_timings();
#endif
    return result;
}
