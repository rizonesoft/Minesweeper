#include "appearance.h"

/* The backdrop canvas takes premultiplied ARGB. The ordinary canvas takes RGB. */
static uint32_t canvas_colour(uint32_t rgb, bool backdrop, bool translucent) {
    if (!backdrop) return rgb & (UINT32_MAX >> 8);
    if (!translucent) return rgb;
    uint32_t out = 204u << 24;
    for (int shift = 0; shift < 24; shift += 8)
        out |= ((((rgb >> shift) & 255u)*4+2)/5) << shift;
    return out;
}

/* The page's 160 degree gradient runs over pixel centres. Projecting them
   directly, in Q30, avoids endpoints outside the 16.16 range. */
enum { ALONG = 22415, DOWN = 61584, STEPS = 3*2*256 };

static int64_t gradient_length(int w, int h) { return (int64_t)w*ALONG+(int64_t)h*DOWN; }
static int64_t gradient_distance(int x, int y) { return (int64_t)(2*x+1)*ALONG+(int64_t)(2*y+1)*DOWN; }

static uint32_t gradient_at(const im_gradient_stop stops[3], int64_t t) {
    return im_gradient_sample_stops(stops,3,IM_SPREAD_PAD,t);
}

/* The colour is a function of the distance alone and no channel turns back
   between two stops, so the whole surface has few steps. Each has the
   distance from which its colour counts. */
static int gradient_steps(const im_gradient_stop stops[3], int64_t length, uint32_t *colours, int64_t *from) {
    int n = 0;
    int64_t t = 0;
    colours[n] = gradient_at(stops,0);
    from[n++] = 0;
    for (int stop = 1; stop < 3; stop++) {
        int64_t end = (int64_t)stops[stop].offset<<14;
        while (n < STEPS && gradient_at(stops,end) != colours[n-1]) {
            int64_t same = t;
            for (t = end; t-same > 1;) {
                int64_t middle = same+(t-same)/2;
                if (gradient_at(stops,middle) == colours[n-1]) same = middle;
                else t = middle;
            }
            colours[n] = gradient_at(stops,t);
            from[n++] = (t*length+(1<<29)-1)>>29;
        }
        t = end;
    }
    return n;
}

void surface_draw(uint32_t *pixels, int w, int h, const Style *style, bool active, bool backdrop, int title) {
    if (!pixels || title < 0 || title > 32767 || w <= 0 || h <= 0 || w > 32767 || h > 32767) return;
    surface_rows(pixels,w,h,style,active,backdrop,title,h+title);
}

void surface_rows(uint32_t *pixels, int w, int h, const Style *style, bool active, bool backdrop, int top, int total) {
    surface_part(pixels,w,w,h,style,active,backdrop,0,top,w,total);
}

void surface_part(uint32_t *pixels, int stride, int w, int h, const Style *style, bool active, bool backdrop,
                  int left, int top, int width, int total) {
    const uint32_t *c = style->colour;
    bool contrast = style->palette.theme == IM_CONTRAST;
    if (!active || contrast) {
        uint32_t plain = contrast ? style->palette.slot[IM_SLOT_COLOR_WINDOW] : c[MS_SolidBackgroundFillColorBase];
        plain = canvas_colour(plain,backdrop,false);
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) pixels[y*stride+x] = plain;
        return;
    }
    im_gradient_stop stops[] = {{0,c[MS_surfaceTop]}, {IM_ONE*55/100,c[MS_surfaceMiddle]}, {IM_ONE,c[MS_surfaceBottom]}};
    uint32_t colours[STEPS];
    int64_t from[STEPS+1];
    int n = gradient_steps(stops,gradient_length(width,total),colours,from), first = 0;
    from[n] = INT64_MAX;
    for (int i = 0; i < n; i++) colours[i] = canvas_colour(colours[i],backdrop,style->transparency);
    for (int y = 0; y < h; y++) {
        int64_t distance = gradient_distance(left,y+top);
        while (distance >= from[first+1]) first++;
        for (int x = 0, i = first; x < w; x++, distance += 2*ALONG) {
            while (distance >= from[i+1]) i++;
            pixels[y*stride+x] = colours[i];
        }
    }
}

uint32_t surface_sample(const im_gradient_stop stops[3], int w, int h, int x, int y) {
    if (w <= 0 || h <= 0 || w > 32767 || h > 65534 || x < 0 || y < 0 || x >= w || y >= h) return 0;
    return gradient_at(stops,(gradient_distance(x,y) << 29)/gradient_length(w,h));
}
