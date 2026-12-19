#include "appearance.h"

static const struct {
    uint32_t dark, light;
    int contrast;
} roles[] = {
    [MS_dialogtop] = {0x0dffffff, 0xffffffff, IM_SLOT_COLOR_WINDOW},
    [MS_flyout] = {0xf72b323c, 0xfaf9fbfd, IM_SLOT_COLOR_WINDOW},
    [MS_frame] = {0x804a545f, 0x4d1c3a5c, IM_SLOT_COLOR_WINDOW_TEXT},
    [MS_cyan] = {0xff6be4fb, 0xff006a86, IM_SLOT_COLOR_HIGHLIGHT},
    [MS_orange] = {0xffffa95c, 0xffb64d00, IM_SLOT_COLOR_HIGHLIGHT},
    [MS_key] = {0x14ffffff, 0xe6ffffff, IM_SLOT_COLOR_BUTTON_FACE},
    [MS_key2] = {0x0bffffff, 0x8cffffff, IM_SLOT_COLOR_BUTTON_FACE},
    [MS_hot] = {0x1cffffff, 0x66ffffff, IM_SLOT_COLOR_HIGHLIGHT},
    [MS_line] = {0x17ffffff, 0x170b2540, IM_SLOT_COLOR_WINDOW_TEXT},
    [MS_flag] = {0xffffa252, 0xffc45008, IM_SLOT_COLOR_WINDOW_TEXT},
    [MS_base] = {0xa60d1520, 0x66a9bdd0, IM_SLOT_COLOR_WINDOW},
    [MS_open] = {0x0dffffff, 0xfffbfdff, IM_SLOT_COLOR_WINDOW},
    [MS_t1] = {0xff5a728a, 0xffc3d5e6, IM_SLOT_COLOR_BUTTON_FACE},
    [MS_t2] = {0xff43586d, 0xffadc3d8, IM_SLOT_COLOR_BUTTON_FACE},
    [MS_shade] = {0xff22303f, 0xff8ba3bb, IM_SLOT_COLOR_BUTTON_TEXT},
    [MS_one] = {0xff68dafe, 0xff0062a3, IM_SLOT_COLOR_WINDOW_TEXT},
    [MS_two] = {0xff7cdfac, 0xff0a6b45, IM_SLOT_COLOR_WINDOW_TEXT},
    [MS_three] = {0xffff9287, 0xffb1271f, IM_SLOT_COLOR_WINDOW_TEXT},
    [MS_four] = {0xffc1abff, 0xff5b3fa6, IM_SLOT_COLOR_WINDOW_TEXT},
    [MS_boardFlag] = {0xffffa252, 0xffa83f00, IM_SLOT_COLOR_WINDOW_TEXT},
    [MS_surfaceTop] = {0xff1f2936, 0xffeef4fa, IM_SLOT_COLOR_WINDOW},
    [MS_surfaceMiddle] = {0xff1b232f, 0xffeaf0f7, IM_SLOT_COLOR_WINDOW},
    [MS_surfaceBottom] = {0xff1a2434, 0xffe6eef8, IM_SLOT_COLOR_WINDOW},
    [MS_opaqueFlyout] = {0xff2b323c, 0xfff9fbfd, IM_SLOT_COLOR_WINDOW},
    [MS_tileEdge] = {0x38ffffff, 0xb0ffffff, IM_SLOT_COLOR_BUTTON_TEXT},
    [MS_primaryTop] = {0xffffb267, 0xffffb267, IM_SLOT_COLOR_BUTTON_FACE},
    [MS_primaryBottom] = {0xffff9a3d, 0xffff9a3d, IM_SLOT_COLOR_BUTTON_FACE},
    [MS_primaryText] = {0xff231504, 0xff231504, IM_SLOT_COLOR_BUTTON_TEXT},
    [MS_primaryEdge] = {0x40ffffff, 0x40ffffff, IM_SLOT_COLOR_BUTTON_TEXT},
    [MS_primaryShade] = {0x2e000000, 0x2e000000, IM_SLOT_COLOR_BUTTON_TEXT},
    [MS_hit] = {0xffc42b1c, 0xffc42b1c, IM_SLOT_COLOR_HIGHLIGHT},
    [MS_hitText] = {0xffffffff, 0xffffffff, IM_SLOT_COLOR_HIGHLIGHT_TEXT},
    [MS_toggleKnob] = {0xff0b2733, 0xff0b2733, IM_SLOT_COLOR_HIGHLIGHT_TEXT},
};

static const struct { enum im_brush_id brush; int contrast; } resources[] = {
    {IM_BRUSH_TextFillColorPrimary, IM_SLOT_COLOR_WINDOW_TEXT},
    {IM_BRUSH_TextFillColorSecondary, IM_SLOT_COLOR_WINDOW_TEXT},
    {IM_BRUSH_TextFillColorTertiary, IM_SLOT_COLOR_WINDOW_TEXT},
    {IM_BRUSH_TextFillColorDisabled, IM_SLOT_COLOR_GRAY_TEXT},
    {IM_BRUSH_SubtleFillColorSecondary, IM_SLOT_COLOR_HIGHLIGHT},
    {IM_BRUSH_SubtleFillColorTertiary, IM_SLOT_COLOR_HIGHLIGHT},
    {IM_BRUSH_ControlFillColorDefault, IM_SLOT_COLOR_BUTTON_FACE},
    {IM_BRUSH_ControlFillColorSecondary, IM_SLOT_COLOR_BUTTON_FACE},
    {IM_BRUSH_ControlFillColorTertiary, IM_SLOT_COLOR_BUTTON_FACE},
    {IM_BRUSH_ControlStrokeColorDefault, IM_SLOT_COLOR_WINDOW_TEXT},
    {IM_BRUSH_ControlStrokeColorSecondary, IM_SLOT_COLOR_WINDOW_TEXT},
    {IM_BRUSH_ControlStrongStrokeColorDefault, IM_SLOT_COLOR_WINDOW_TEXT},
    {IM_BRUSH_ControlAltFillColorSecondary, IM_SLOT_COLOR_BUTTON_FACE},
    {IM_BRUSH_SolidBackgroundFillColorBase, IM_SLOT_COLOR_WINDOW},
    {IM_BRUSH_CardBackgroundFillColorDefault, IM_SLOT_COLOR_WINDOW},
    {IM_BRUSH_CardStrokeColorDefault, IM_SLOT_COLOR_WINDOW_TEXT},
    {IM_BRUSH_DividerStrokeColorDefault, IM_SLOT_COLOR_WINDOW_TEXT},
    {IM_BRUSH_SurfaceStrokeColorFlyout, IM_SLOT_COLOR_WINDOW_TEXT},
    {IM_BRUSH_SurfaceStrokeColorDefault, IM_SLOT_COLOR_WINDOW_TEXT},
    {IM_BRUSH_SmokeFillColorDefault, IM_SLOT_COLOR_WINDOW},
};

void style_update(Style *style, const im_appearance *system, ThemeChoice choice) {
    style->palette = system->palette;
    if (style->palette.theme != IM_CONTRAST && choice != FOLLOW_SYSTEM)
        style->palette.theme = choice == FORCE_LIGHT ? IM_LIGHT : IM_DARK;
    im_theme theme = style->palette.theme;
    style->transparency = system->transparency_enabled && theme != IM_CONTRAST;
    for (int i = 0; i < MS_TextFillColorPrimary; i++) {
        style->colour[i] = theme == IM_CONTRAST ? style->palette.slot[roles[i].contrast] :
                           theme == IM_LIGHT ? roles[i].light : roles[i].dark;
    }
    for (int i = MS_TextFillColorPrimary; i < MS_COUNT; i++) {
        int j = i-MS_TextFillColorPrimary;
        style->colour[i] = theme == IM_CONTRAST ? style->palette.slot[resources[j].contrast] :
                           im_brush_over(&style->palette, resources[j].brush, 0, IM_ONE, IM_ONE);
    }
}

void primary_fill(im_surface *surface, im_rect bounds, im_radii radii, const Style *style) {
    const uint32_t *c = style->colour;
    if (style->palette.theme == IM_CONTRAST) {
        im_fill_argb(surface,bounds,radii,c[MS_primaryTop]);
        return;
    }
    im_gradient_stop stops[] = {{0,c[MS_primaryTop]}, {IM_ONE,c[MS_primaryBottom]}};
    im_linear_gradient gradient = {.end_y=IM_ONE, .stops=stops, .stop_count=2};
    im_gradient_fill_rect_linear(surface,bounds,radii,&gradient);
    im_stroke_edges_argb(surface,bounds,radii,0,surface->scale,0,0,c[MS_primaryEdge]);
    im_stroke_edges_argb(surface,bounds,radii,0,0,0,surface->scale,c[MS_primaryShade]);
}

static uint32_t brighter(uint32_t colour) {
    uint32_t out = colour & 0xff000000u;
    for (int shift = 0; shift <= 16; shift += 8) {
        unsigned c = (((colour >> shift) & 255u)*106+50)/100;
        out |= (c > 255 ? 255 : c) << shift;
    }
    return out;
}

void primary_hover(im_surface *surface, im_rect bounds, im_radii radii, const Style *style) {
    Style hover = *style;
    hover.colour[MS_primaryTop] = brighter(hover.colour[MS_primaryTop]);
    hover.colour[MS_primaryBottom] = brighter(hover.colour[MS_primaryBottom]);
    primary_fill(surface,bounds,radii,&hover);
}
