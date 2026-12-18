#include "engine.h"

static int valid(int width, int count, int size) {
    return width > 0 && width <= 40 && count > 0 && !(count%width) && count/width <= 24 &&
           size >= 1 && size <= 256;
}

int hex_box(int width, int count, int size, int index, HexBox *out) {
    if (!out || !valid(width,count,size) || index < 0 || index >= count) return 0;
    int row = index/width, pitch = 4000*size+8000;
    out->x = index%width*pitch+(row%2)*pitch/2;
    out->y = row*(3464*size+8000);
    out->w = 4000*size;
    out->h = 4620*size;
    return 1;
}

int hex_hit(int width, int count, int size, int x, int y) {
    return hex_hit_scaled(width,count,size,x,y,1);
}

/* Preserve fractional logical pixel centres through the half-plane test.
   At the maximum scale and size the cross products fit in int64_t. */
int hex_hit_scaled(int width, int count, int size, int64_t x, int64_t y, int scale) {
    if (!valid(width,count,size) || x < 0 || y < 0 || scale < 1 || scale > 393216) return -1;
    if (x/scale > 41*(4000*size+8000) || y/scale > 25*(3464*size+8000)) return -1;
    int64_t pitch = (int64_t)(4000*size+8000)*scale;
    int row = (int)(y/scale/(3464*size+8000));
    /* Only the current row and the bottom tip of its predecessor can overlap. */
    if (row > count/width) return -1;
    for (int r = row; r >= 0 && r >= row-1; r--) {
        int64_t u = x-(r%2)*pitch/2;
        if (u < 0 || u/pitch >= width) continue;
        int i = r*width+(int)(u/pitch);
        HexBox b;
        if (!hex_box(width,count,size,i,&b)) continue;
        int64_t w = (int64_t)b.w*scale, h = (int64_t)b.h*scale;
        int64_t dx = x-(int64_t)b.x*scale, dy = y-(int64_t)b.y*scale;
        if (dx < 0 || dx > w || dy < 0 || dy > h) continue;
        if (dx > w/2) dx = w-dx;
        if (dy > h/2) dy = h-dy;
        if (2*dx*b.h+4*dy*b.w >= w*b.h) return i;
    }
    return -1;
}

int hex_arrow(int width, int count, int index, Arrow key, int shift) {
    int around[8], n = neighbours(HEXAGON,width,count,index,around);
    if (!valid(width,count,1) || index < 0 || index >= count || (unsigned)key > GO_DOWN) return -1;
    int x = index%width, y = index/width;
    if (key == GO_LEFT || key == GO_RIGHT) x += key == GO_LEFT ? -1 : 1;
    else {
        if (shift) x += y%2 ? 1 : -1;
        y += key == GO_UP ? -1 : 1;
    }
    for (int i = 0; i < n; i++) if (around[i]%width == x && around[i]/width == y) return around[i];
    return index;
}
