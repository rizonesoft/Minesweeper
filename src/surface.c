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

void surface_draw(uint32_t *pixels, int w, int h, const Style *style, bool active, bool backdrop) {
    if (!pixels || w <= 0 || h <= 0 || w > 32767 || h > 32767) return;
    const uint32_t *c = style->colour;
    bool contrast = style->palette.theme == IM_CONTRAST;
    if (!active || contrast) {
        uint32_t plain = contrast ? style->palette.slot[IM_SLOT_COLOR_WINDOW] : c[MS_SolidBackgroundFillColorBase];
        for (int i = 0; i < w*h; i++) pixels[i] = canvas_colour(plain,backdrop,false);
        return;
    }
    /* Project the corners on the CSS 160 degree gradient axis. */
    const int64_t dx = 22415, dy = 61584;
    int64_t length = w*dx + h*dy;
    im_gradient_stop stops[] = {{0,c[MS_surfaceTop]}, {IM_ONE*55/100,c[MS_surfaceMiddle]}, {IM_ONE,c[MS_surfaceBottom]}};
    im_linear_gradient ramp = {
        .start_x = (im_fixed)((w*IM_ONE - length*dx/IM_ONE)/2),
        .start_y = (im_fixed)((h*IM_ONE - length*dy/IM_ONE)/2),
        .mapping = IM_MAPPING_ABSOLUTE, .stops = stops, .stop_count = 3
    };
    ramp.end_x = w*IM_ONE - ramp.start_x;
    ramp.end_y = h*IM_ONE - ramp.start_y;
    im_rect rect = {0,0,w*IM_ONE,h*IM_ONE};
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        uint32_t colour = im_linear_gradient_eval(&ramp,rect,IM_ONE,(int64_t)(2*x+1)<<29,(int64_t)(2*y+1)<<29);
        pixels[y*w+x] = canvas_colour(colour,backdrop,style->transparency);
    }
}
