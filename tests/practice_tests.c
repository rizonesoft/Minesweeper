#include "practice.h"
#include "checksum.h"

#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)
static Game g, restored;
static Practice work;
static Hint h;
static uint8_t map[64], bytes[SAVE_LIMIT];
static const Level size = {8,8,5};

static int equal(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}

static int start(int shape, int practice) {
    for (int i = 0; i < 64; i++) map[i] = i < 5;
    return game_start(&g,size,CUSTOM,shape,practice,map,64);
}

static int history(int shape) {
    CHECK(start(shape,1) && !game_undo(&g,0));
    g.settings.questions = 1;
    for (int i = 0; i < 1000; i++) {
        CHECK(game_move(&g,i%64,MARK,i));
        CHECK(!game_move(&g,-1,MARK,i));
    }
    int n = game_encode(&g,1000,bytes,sizeof bytes);
    CHECK(n && game_decode(&restored,bytes,n) == SAVE_OK);
    for (int i = 999; i >= 0; i--) {
        CHECK(game_undo(&restored,2000));
        int left = 5;
        for (int j = 0; j < 64; j++) {
            int mark = ((i+63-j)/64)%3;
            CHECK(restored.cells[j].mark == mark && !restored.cells[j].open);
            left -= mark == FLAG;
        }
        CHECK(restored.board.left == left && restored.board.state == READY);
    }
    CHECK(!game_undo(&restored,2001));
    for (int i = 1000; i < HISTORY_LIMIT; i++) CHECK(game_move(&g,0,MARK,i));
    int prior = g.cells[0].mark;
    CHECK(!game_move(&g,0,MARK,5000) && g.cells[0].mark == prior && game_full(&g));
    CHECK(game_undo(&g,5000) && !game_full(&g));
    CHECK(start(shape,1) && !game_undo(&g,1));
    CHECK(game_move(&g,12,OPEN,20) && game_move(&g,0,OPEN,80) && g.board.state == LOST);
    n = game_encode(&g,100,bytes,sizeof bytes);
    CHECK(n && game_decode(&restored,bytes,n) == SAVE_OK && restored.board.hit == 0);
    CHECK(game_undo(&restored,3) && restored.board.state == PLAYING && restored.board.hit == -1);
    CHECK(!restored.cells[0].open && restored.cells[12].open && board_elapsed(&restored.board,13) == 70);
    CHECK(game_undo(&restored,14) && restored.board.state == READY && restored.board.safe == 59);
    CHECK(game_move(&restored,63,OPEN,15));
    bytes[26+8*28+2+64+1] = 255;
    uint32_t crc = im_crc32(bytes,n-4);
    for (int i = 0; i < 4; i++) bytes[n-4+i] = (uint8_t)(crc >> (8*i));
    CHECK(game_decode(&restored,bytes,n) == SAVE_DAMAGED && restored.cells[63].open);
    CHECK(start(shape,1));
    CHECK(game_move(&g,12,OPEN,2));
    CHECK(game_move(&g,13,MARK,3));
    if (shape == SQUARE) CHECK(game_move(&g,11,MARK,4));
    CHECK(game_move(&g,12,CHORD,5) && g.board.state == LOST);
    CHECK(game_undo(&g,10) && g.board.state == PLAYING && g.board.hit == -1 &&
          g.cells[13].mark == FLAG && g.cells[12].open && g.board.safe == 58);
    CHECK(start(shape,0) && game_move(&g,12,OPEN,1) && !game_undo(&g,2));
    CHECK(practice_ask(&g,&work,10000,&h) == HINT_DISABLED && !h.targets);
    return 0;
}

static int refusals(int shape) {
    CHECK(start(shape,1));
    CHECK(practice_ask(&g,&work,10000,&h) == HINT_FIRST && !h.targets && !h.clues);
    CHECK(equal(h.text,"Open any square first. The first one is never a mine."));
    const int mines[] = {3,7,33,19,24};
    for (int i = 0; i < 64; i++) map[i] = 0;
    for (int i = 0; i < 5; i++) map[mines[i]] = 1;
    CHECK(game_start(&g,size,CUSTOM,shape,1,map,64));
    CHECK(game_move(&g,63,OPEN,10));
    CHECK(practice_ask(&g,&work,10000,&h) == HINT_LOOK && !h.targets);
    CHECK(practice_why(&g,&work,&h) == HINT_ACTION && h.targets);
    CHECK(practice_ask(&g,NULL,1000,&h) == NO_SPACE && !h.targets && !h.clues);
    CHECK(practice_ask(&g,&work,0,&h) == EXHAUSTED && !h.targets && !h.clues);
    CHECK(practice_ask(NULL,&work,100,&h) == INVALID && !h.targets && !h.clues);
    CHECK(practice_ask(&g,&work,10000,&h) == HINT_LOOK);
    CHECK(practice_why(&g,&work,&h) == HINT_ACTION);
    CHECK(game_move(&g,3,MARK,11));
    CHECK(!practice_apply(&g,&work,&h,12) && !h.targets);
    CHECK(game_start(&g,size,CUSTOM,shape,1,map,64));
    CHECK(game_move(&g,63,OPEN,1));
    CHECK(practice_ask(&g,&work,10000,&h) == HINT_LOOK);
    CHECK(practice_why(&g,&work,&h) == HINT_ACTION && h.mine && h.targets == 1);
    int target = h.target[0];
    g.settings.questions = 1;
    CHECK(game_move(&g,target,MARK,2) && game_move(&g,target,MARK,3));
    CHECK(practice_ask(&g,&work,10000,&h) == HINT_LOOK);
    CHECK(practice_why(&g,&work,&h) == HINT_ACTION && h.target[0] == target);
    CHECK(practice_apply(&g,&work,&h,4) && g.cells[target].mark == FLAG);
    CHECK(game_undo(&g,5) && g.cells[target].mark == QUESTION);
    for (int layout = 0; layout < 2; layout++) {
        CHECK(start(shape,1));
        map[4] = map[5] = 0;
        map[5+layout] = 1;
        CHECK(game_start(&g,size,CUSTOM,shape,1,map,64));
        CHECK(game_move(&g,13,OPEN,0));
        CHECK(practice_ask(&g,&work,10000,&h) == AMBIGUOUS && !h.targets);
        CHECK(game_move(&g,6,MARK,1));
        CHECK(practice_ask(&g,&work,10000,&h) == AMBIGUOUS && !h.targets);
        CHECK(game_move(&g,5,MARK,2));
        CHECK(practice_ask(&g,&work,10000,&h) == CONFLICT && !h.targets && !h.clues);
        CHECK(equal(h.text,"Check your flags: something here does not add up."));
        CHECK(!practice_apply(&g,&work,&h,3) && g.board.left == 3);
    }
    return 0;
}

static int seen[4], buttons[2][2];

static int walk(Level l, int shape, uint8_t *layout, int undo) {
    int n = l.width*l.height;
    CHECK(game_start(&g,l,CUSTOM,shape,1,layout,n));
    CHECK(game_move(&g,n-1,OPEN,1) && g.board.state == PLAYING);
    for (int j = 0; j < n && g.board.state == PLAYING; j++) {
        CHECK(practice_ask(&g,&work,100000,&h) == HINT_LOOK && !h.targets && !h.action);
        for (int k = 0; k < h.clues; k++) CHECK(g.cells[h.source[k]].open);
        CHECK(practice_why(&g,&work,&h) == HINT_ACTION && h.targets);
        seen[h.rule]++;
        buttons[h.mine][h.targets > 1]++;
        CHECK(equal(h.action,h.mine ? (h.targets > 1 ? "Flag them" : "Flag it") :
                                     (h.targets > 1 ? "Open them" : "Open it")));
        if (h.rule == SINGLE) CHECK(h.clues == 1 && h.text[5] == '0'+g.cells[h.source[0]].number);
        if (h.rule == OVERLAP) CHECK(h.clues == 2 && h.text[12] == '0'+g.cells[h.source[0]].number &&
                                    h.text[22] == '0'+g.cells[h.source[1]].number);
        if (h.rule == EXACT) CHECK(h.text[5] == '0'+work.proof.remaining);
        int targets = h.targets, flag = h.mine, old = g.entries;
        int16_t indices[960];
        for (int i = 0; i < targets; i++) {
            indices[i] = h.target[i];
            CHECK(!g.cells[indices[i]].open && g.cells[indices[i]].mine == flag);
        }
        CHECK(practice_apply(&g,&work,&h,2+j));
        for (int i = 0; i < targets; i++) CHECK(flag ? g.cells[indices[i]].mark == FLAG : g.cells[indices[i]].open);
        if (undo) {
            int len = game_encode(&g,2+j,bytes,sizeof bytes);
            CHECK(len && game_decode(&restored,bytes,len) == SAVE_OK);
            if (restored.board.paused) CHECK(board_pause(&restored.board,0,0));
            CHECK(game_undo(&restored,1) && restored.entries == old && restored.board.state == PLAYING);
            for (int i = 0; i < targets; i++)
                CHECK(!restored.cells[indices[i]].open && restored.cells[indices[i]].mark == NONE);
        }
    }
    CHECK(g.board.state == CLEARED && !g.scores[shape][ALL_LEVELS].games);
    return 0;
}

static int lesson(void) {
    const uint8_t mf[] = {1,2,30,41,47,50,52,58,65,66,68,71,80,91};
    uint8_t layout[100] = {0};
    for (int i = 0; i < 14; i++) layout[mf[i]] = 1;
    CHECK(game_start(&g,board_level(EASY),EASY,SQUARE,1,layout,100));
    CHECK(game_move(&g,44,OPEN,1));
    for (int i = 0; i < 4; i++) CHECK(game_move(&g,mf[i],MARK,1));
    CHECK(practice_ask(&g,&work,100000,&h) == HINT_LOOK && h.source[0] == 11);
    CHECK(practice_why(&g,&work,&h) == HINT_ACTION && !h.mine);
    CHECK(equal(h.text,"This 2 already has all its mines, so its other neighbours are safe."));
    CHECK(board_pause(&g.board,1,2));
    CHECK(practice_ask(&g,&work,100000,&h) == HINT_DISABLED && !h.targets);
    return 0;
}

static int teach(int shape) {
    const int examples[][5] = {{18,38,37,28,9},{30,27,25,40,35},{39,24,40,34,36},
                                {14,3,15,6,40},{34,18,10,1,17},{3,7,33,19,24}};
    for (int k = 0; k < 4; k++) seen[k] = 0;
    for (int t = 0; t < 6; t++) {
        if ((shape == HEXAGON && t < 3) || (shape == SQUARE && (t == 3 || t == 4))) continue;
        uint8_t layout[64] = {0};
        for (int i = 0; i < 5; i++) layout[examples[t][i]] = 1;
        int failure = walk(size,shape,layout,1);
        if (failure) return failure;
    }
    CHECK(seen[SINGLE] && seen[OVERLAP] && seen[EXACT]);
    for (int t = 0; t < 5000; t++) {
        int w = 24+t%17, height = 9+(t/17)%16, x = 1+t/(17*16);
        uint8_t layout[960] = {0};
        layout[x+1] = layout[x+2] = layout[x+3] = layout[x+w+1] = layout[x+w+3] = 1;
        int failure = walk((Level){w,height,5},shape,layout,0);
        if (failure) return failure;
    }
    return 0;
}

int practice_tests(void) {
    int example = lesson();
    if (example) return example;
    for (int shape = 0; shape < 2; shape++) {
        int result = history(shape);
        if (!result) result = refusals(shape);
        if (!result) result = teach(shape);
        if (result) return result;
    }
    CHECK(buttons[0][0] && buttons[0][1] && buttons[1][0] && buttons[1][1]);
    return 0;
}
