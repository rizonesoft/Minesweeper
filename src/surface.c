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

void surface_draw(uint32_t *pixels, int w, int h, const Style *style, bool active, bool backdrop, int title) {
    if (!pixels || title < 0 || title > 32767 || w <= 0 || h <= 0 || w > 32767 || h > 32767) return;
    surface_rows(pixels,w,h,style,active,backdrop,title,h+title);
}

void surface_rows(uint32_t *pixels, int w, int h, const Style *style, bool active, bool backdrop, int top, int total) {
    const uint32_t *c = style->colour;
    bool contrast = style->palette.theme == IM_CONTRAST;
    if (!active || contrast) {
        uint32_t plain = contrast ? style->palette.slot[IM_SLOT_COLOR_WINDOW] : c[MS_SolidBackgroundFillColorBase];
        for (int i = 0; i < w*h; i++) pixels[i] = canvas_colour(plain,backdrop,false);
        return;
    }
    im_gradient_stop stops[] = {{0,c[MS_surfaceTop]}, {IM_ONE*55/100,c[MS_surfaceMiddle]}, {IM_ONE,c[MS_surfaceBottom]}};
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        uint32_t colour = surface_sample(stops,w,total,x,y+top);
        pixels[y*w+x] = canvas_colour(colour,backdrop,style->transparency);
    }
}

uint32_t surface_sample(const im_gradient_stop stops[3], int w, int h, int x, int y) {
    if (w <= 0 || h <= 0 || w > 32767 || h > 65534 || x < 0 || y < 0 || x >= w || y >= h) return 0;
    /* Project pixel centres directly onto the 160 degree CSS gradient.
       Q30 avoids storing projected endpoints outside the 16.16 range. */
    const int64_t dx = 22415, dy = 61584;
    int64_t length = w*dx + h*dy;
    int64_t distance = (2*x+1)*dx + (2*y+1)*dy;
    return im_gradient_sample_stops(stops,3,IM_SPREAD_PAD,(distance << 29)/length);
}
