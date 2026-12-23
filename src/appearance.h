#pragma once
#include "font.h"
#include "gradient.h"

typedef struct { im_font light, regular, semibold, bold; } Faces;
bool faces_init(Faces *faces);
const im_font *face_for(const Faces *faces, int weight);

/* Centre changing digits in one slot without stretching their outlines. */
im_fixed digit_slot(const im_font *face, im_fixed size);
uint32_t surface_sample(const im_gradient_stop stops[3], int w, int h, int x, int y);

typedef enum { FOLLOW_SYSTEM, FORCE_LIGHT, FORCE_DARK } ThemeChoice;
typedef enum {
    MS_dialogtop,
    MS_flyout,
    MS_frame,
    MS_cyan,
    MS_orange,
    MS_key,
    MS_key2,
    MS_hot,
    MS_line,
    MS_flag,
    MS_base,
    MS_open,
    MS_t1,
    MS_t2,
    MS_shade,
    MS_one,
    MS_two,
    MS_three,
    MS_four,
    MS_boardFlag,
    MS_surfaceTop,
    MS_surfaceMiddle,
    MS_surfaceBottom,
    MS_opaqueFlyout,
    MS_tileEdge,
    MS_primaryTop,
    MS_primaryBottom,
    MS_primaryText,
    MS_primaryEdge,
    MS_primaryShade,
    MS_hit,
    MS_hitText,
    MS_toggleKnob,
    MS_TextFillColorPrimary,
    MS_TextFillColorSecondary,
    MS_TextFillColorTertiary,
    MS_TextFillColorDisabled,
    MS_SubtleFillColorSecondary,
    MS_SubtleFillColorTertiary,
    MS_ControlFillColorDefault,
    MS_ControlFillColorSecondary,
    MS_ControlFillColorTertiary,
    MS_ControlStrokeColorDefault,
    MS_ControlStrokeColorSecondary,
    MS_ControlStrongStrokeColorDefault,
    MS_ControlAltFillColorSecondary,
    MS_SolidBackgroundFillColorBase,
    MS_CardBackgroundFillColorDefault,
    MS_CardStrokeColorDefault,
    MS_DividerStrokeColorDefault,
    MS_SurfaceStrokeColorFlyout,
    MS_SurfaceStrokeColorDefault,
    MS_SmokeFillColorDefault,
    MS_COUNT
} Colour;
typedef struct {
    im_palette palette;
    uint32_t colour[MS_COUNT];
    bool transparency;
} Style;

void style_update(Style *style, const im_appearance *system, ThemeChoice choice);
void surface_rows(uint32_t *pixels, int w, int h, const Style *style, bool active, bool backdrop, int top, int total);
/* A part of a surface of width by total pixels that begins at left and top. */
void surface_part(uint32_t *pixels, int stride, int w, int h, const Style *style, bool active, bool backdrop,
                  int left, int top, int width, int total);
void surface_draw(uint32_t *pixels, int width, int height, const Style *style, bool active, bool backdrop, int title);
void primary_fill(im_surface *surface, im_rect bounds, im_radii radii, const Style *style);
void primary_hover(im_surface *surface, im_rect bounds, im_radii radii, const Style *style);
