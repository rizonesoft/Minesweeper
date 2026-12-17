#include "fixture.h"
#include "engine.h"
#include "store.h"

#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)

static int topology(void) {
    for (int trial = 0; trial < 1000; trial++) {
        int w = 1+trial%40, n = w*(1+(trial/40)%24);
        for (int shape = 0; shape < 2; shape++) for (int i = 0; i < n; i++) {
            int out[8], count = neighbours(shape,w,n,i,out), expected = 0;
            int row = i/w, col = i%w;
            for (int y = row-1; y <= row+1; y++) for (int x = col-1; x <= col+1; x++) {
                int j = y*w+x;
                if (x < 0 || x >= w || j < 0 || j >= n || j == i) continue;
                int dx = 2*(x-col)+(y%2)-(row%2), dy = y-row;
                if (shape == HEXAGON && dx*dx+3*dy*dy != 4) continue;
                CHECK(expected < count && out[expected++] == j);
                int other[8], m = neighbours(shape,w,n,j,other), found = 0;
                for (int k = 0; k < m; k++) found += other[k] == i;
                CHECK(found == 1);
            }
            CHECK(expected == count);
            const Arrow keys[] = {GO_LEFT,GO_RIGHT,GO_UP,GO_DOWN};
            if (shape == HEXAGON) for (int k = 0; k < 4; k++) for (int shift = 0; shift < 2; shift++) {
                Arrow key = keys[k];
                int x = col, y = row;
                if (key == GO_LEFT || key == GO_RIGHT) x += key == GO_RIGHT ? 1 : -1;
                else {
                    y += key == GO_UP ? -1 : 1;
                    if (shift) x += row%2 ? 1 : -1;
                }
                int want = x < 0 || x >= w || y < 0 || y >= n/w ? i : y*w+x;
                CHECK(hex_arrow(w,n,i,key,shift) == want);
            }
        }
    }
    return 0;
}

/* Independent half-plane test against the six vertices of the CSS polygon. */
static int contains(int64_t x, int64_t y, int w, int h) {
    int vx[] = {w/2,w,w,w/2,0,0}, vy[] = {0,h/4,3*h/4,h,3*h/4,h/4};
    for (int i = 0; i < 6; i++) {
        int j = (i+1)%6;
        if ((vx[j]-vx[i])*(y-vy[i]) < (vy[j]-vy[i])*(x-vx[i])) return 0;
    }
    return 1;
}

static int geometry(void) {
    uint32_t seed = 85;
    for (int t = 0; t < 1000000; t++) {
        int size = 8+t%73, w = 4000*size, h = 4620*size;
        int px = w+8000, py = 3464*size+8000;
        seed = 1664525u*seed+1013904223u;
        int x = (int)((seed >> 4) % (px*6))-px;
        seed = 1664525u*seed+1013904223u;
        int y = (int)((seed >> 4) % (py*6))-py;
        int hit = -1, nearest = -1;
        int64_t best = INT64_MAX;
        for (int i = 0; i < 16; i++) {
            int a = x-(i%4)*px-(i/4%2)*px/2, b = y-i/4*py;
            int64_t dx = a-w/2, dy = b-h/2, d = dx*dx+dy*dy;
            if (d < best) { best = d; nearest = i; }
            if (contains(a,b,w,h)) hit = i;
        }
        CHECK(hit < 0 || hit == nearest);
        CHECK(hex_hit(4,16,size,x,y) == hit);
    }
    for (int i = 0; i < 6; i++) {
        HexBox b;
        CHECK(hex_box(3,6,20,i,&b));
        CHECK(b.x == (i%3)*88000+(i/3)*44000 && b.y == (i/3)*77280 && b.w == 80000 && b.h == 92400);
        CHECK(hex_hit(3,6,20,b.x,b.y) == (i < 3 ? -1 : i-3));
        CHECK(hex_hit(3,6,20,b.x+40000,b.y) == i);
        CHECK(hex_hit(3,6,20,b.x+20000,b.y+11550) == i);
        CHECK(hex_hit(3,6,20,b.x+20000,b.y+11549) == -1);
        CHECK(hex_hit(3,6,20,b.x+80001,b.y+46200) == -1);
    }
    HexBox last;
    CHECK(hex_box(40,960,256,959,&last));
    CHECK(hex_hit(40,960,256,last.x+last.w/2,last.y+last.h) == 959);
    CHECK(hex_hit(40,960,256,INT32_MAX,INT32_MAX) == -1);
    CHECK(hex_hit(3,6,20,INT32_MAX,INT32_MIN) == -1);
    CHECK(hex_hit(3,6,INT32_MAX,0,0) == -1);
    CHECK(hex_arrow(3,6,0,4,0) == -1);
    return 0;
}

static Game g, copy;
static uint8_t data[SAVE_LIMIT];

int hex_tests(void) {
    int failure = topology();
    if (!failure) failure = geometry();
    if (failure) return failure;
    uint8_t map[64] = {1,1,1,1,1};
    Level l = {8,8,5};
    CHECK(!fixture_start(&g,l,CUSTOM,2,0,map,64));
    CHECK(fixture_start(&g,l,CUSTOM,HEXAGON,0,map,64));
    CHECK(g.cells[12].number == 1 && game_move(&g,12,OPEN,10));
    int n = game_encode(&g,20,data,sizeof data);
    CHECK(n && game_decode(&copy,data,n) == SAVE_OK && copy.board.shape == HEXAGON);
    CHECK(board_pause(&copy.board,0,20));
    CHECK(game_move(&g,4,MARK,30) && game_move(&copy,4,MARK,30));
    CHECK(game_move(&g,12,CHORD,40) && game_move(&copy,12,CHORD,40));
    for (int i = 0; i < 64; i++) {
        CHECK(g.cells[i].number == copy.cells[i].number);
        CHECK(board_face(&g.board,i) == board_face(&copy.board,i));
    }
    return 0;
}
