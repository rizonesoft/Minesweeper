#include "appearance.h"

static const uint8_t light[] = {
#embed "../assets/fonts/SeleniumUI-Light.ttf"
};
static const uint8_t regular[] = {
#embed "../assets/fonts/SeleniumUI-Regular.ttf"
};
static const uint8_t semibold[] = {
#embed "../assets/fonts/SeleniumUI-Semibold.ttf"
};
static const uint8_t bold[] = {
#embed "../assets/fonts/SeleniumUI-Bold.ttf"
};

bool faces_init(Faces *faces) {
    return im_font_init_face(&faces->light, light, sizeof light, 0) &&
           im_font_init_face(&faces->regular, regular, sizeof regular, 0) &&
           im_font_init_face(&faces->semibold, semibold, sizeof semibold, 0) &&
           im_font_init_face(&faces->bold, bold, sizeof bold, 0);
}

const im_font *face_for(const Faces *faces, int weight) {
    if (weight <= 300) return &faces->light;
    if (weight <= 500) return &faces->regular;
    if (weight <= 600) return &faces->semibold;
    return &faces->bold;
}

im_fixed digit_slot(const im_font *face, im_fixed size) {
    int width = 0;
    for (int digit = '0'; digit <= '9'; digit++) {
        im_glyph_metrics metrics;
        uint16_t glyph = im_font_glyph_index(face,digit);
        if (!glyph || !im_font_glyph_metrics(face,glyph,&metrics)) return 0;
        if (metrics.advance_width > width) width = metrics.advance_width;
    }
    return im_font_scale_units(face,width,size);
}
