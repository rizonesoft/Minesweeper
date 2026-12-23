#include <impossible/text.h>
#include "appearance.h"

static const char *names[] = {
    [MS_dialogtop] = "dialogtop",
    [MS_flyout] = "flyout",
    [MS_frame] = "frame",
    [MS_cyan] = "cyan",
    [MS_orange] = "orange",
    [MS_key] = "key",
    [MS_key2] = "key2",
    [MS_hot] = "hot",
    [MS_line] = "line",
    [MS_flag] = "flag",
    [MS_base] = "base",
    [MS_open] = "open",
    [MS_t1] = "t1",
    [MS_t2] = "t2",
    [MS_shade] = "shade",
    [MS_one] = "one",
    [MS_two] = "two",
    [MS_three] = "three",
    [MS_four] = "four",
    [MS_boardFlag] = "boardFlag",
    [MS_surfaceTop] = "surfaceTop",
    [MS_surfaceMiddle] = "surfaceMiddle",
    [MS_surfaceBottom] = "surfaceBottom",
    [MS_opaqueFlyout] = "opaqueFlyout",
    [MS_tileEdge] = "tileEdge",
    [MS_primaryTop] = "primaryTop",
    [MS_primaryBottom] = "primaryBottom",
    [MS_primaryText] = "primaryText",
    [MS_primaryEdge] = "primaryEdge",
    [MS_primaryShade] = "primaryShade",
    [MS_hit] = "hit",
    [MS_hitText] = "hitText",
    [MS_toggleKnob] = "toggleKnob",
    [MS_TextFillColorPrimary] = "TextFillColorPrimary",
    [MS_TextFillColorSecondary] = "TextFillColorSecondary",
    [MS_TextFillColorTertiary] = "TextFillColorTertiary",
    [MS_TextFillColorDisabled] = "TextFillColorDisabled",
    [MS_SubtleFillColorSecondary] = "SubtleFillColorSecondary",
    [MS_SubtleFillColorTertiary] = "SubtleFillColorTertiary",
    [MS_ControlFillColorDefault] = "ControlFillColorDefault",
    [MS_ControlFillColorSecondary] = "ControlFillColorSecondary",
    [MS_ControlFillColorTertiary] = "ControlFillColorTertiary",
    [MS_ControlStrokeColorDefault] = "ControlStrokeColorDefault",
    [MS_ControlStrokeColorSecondary] = "ControlStrokeColorSecondary",
    [MS_ControlStrongStrokeColorDefault] = "ControlStrongStrokeColorDefault",
    [MS_ControlAltFillColorSecondary] = "ControlAltFillColorSecondary",
    [MS_SolidBackgroundFillColorBase] = "SolidBackgroundFillColorBase",
    [MS_CardBackgroundFillColorDefault] = "CardBackgroundFillColorDefault",
    [MS_CardStrokeColorDefault] = "CardStrokeColorDefault",
    [MS_DividerStrokeColorDefault] = "DividerStrokeColorDefault",
    [MS_SurfaceStrokeColorFlyout] = "SurfaceStrokeColorFlyout",
    [MS_SurfaceStrokeColorDefault] = "SurfaceStrokeColorDefault",
    [MS_SmokeFillColorDefault] = "SmokeFillColorDefault",
};

static im_text output;
static Faces faces;
static uint32_t pixels[64*80];

static void number(uint32_t value) {
    im_add(&output, " ");
    im_add_number(&output,value,1);
}

static void row(const char *name, const uint32_t *values, int n) {
    im_add(&output,name);
    for (int i = 0; i < n; i++) number(values[i]);
    im_add(&output,"\n");
}

static void frame(const char *name, const Style *style, bool active, bool backdrop) {
    surface_draw(pixels,64,80,style,active,backdrop,0);
    row(name,pixels,64*80);
}

/* The ground goes by steps. Each pixel has to be that of the gradient itself,
   and a part has to be that part of the whole. */
static uint32_t ground[401*303], part[401*303];
static bool ground_is_the_gradient(const Style *style) {
    static const int sizes[][2] = {{401,303},{303,401},{64,80},{401,1},{1,303}};
    const uint32_t *c = style->colour;
    im_gradient_stop stops[] = {{0,c[MS_surfaceTop]}, {IM_ONE*55/100,c[MS_surfaceMiddle]}, {IM_ONE,c[MS_surfaceBottom]}};
    for (int i = 0; i < 5; i++) for (int far = 0; far < 2; far++) {
        int w = sizes[i][0], h = sizes[i][1], total = h+far*1700;
        surface_rows(ground,w,h,style,true,false,far*900,total);
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++)
            if (ground[y*w+x] != (surface_sample(stops,w,total,x,y+far*900) & (UINT32_MAX>>8))) return false;
        surface_rows(ground,w,h,style,true,true,far*900,total);
        int left = w/3, top = h/4, wide = w-left-w/5, high = h-top-h/7;
        for (int j = 0; j < wide*high; j++) part[j] = 0;
        surface_part(part,wide,wide,high,style,true,true,left,far*900+top,w,total);
        for (int y = 0; y < high; y++) for (int x = 0; x < wide; x++)
            if (part[y*wide+x] != ground[(y+top)*w+x+left]) return false;
    }
    return true;
}

int im_main(void) {
    if (!faces_init(&faces)) return 1;
    int weights[] = {300,400,600,700,900};
    int extra[] = {183,215,8230};
    for (int i = 0; i < 5; i++) {
        const im_font *face = face_for(&faces,weights[i]);
        im_add_number(&output,weights[i],1);
        for (int j = 0; j < 98; j++) {
            int cp = j < 95 ? 32+j : extra[j-95];
            im_glyph_metrics metrics;
            uint16_t glyph = im_font_glyph_index(face,cp);
            if (!glyph || !im_font_glyph_metrics(face,glyph,&metrics)) return 2;
            number(im_font_scale_units(face,metrics.advance_width,IM_ONE));
        }
        im_add(&output,"\n");
        im_add(&output,"digits");
        im_add_number(&output,weights[i],1);
        number(digit_slot(face,IM_ONE));
        im_add(&output,"\n");
    }

    im_appearance system;
    im_appearance_defaults(&system);
    for (int i = 0; i < IM_SLOT_COUNT; i++) system.palette.slot[i] = 0xff123400u+i;
    row("window", &system.palette.slot[IM_SLOT_COLOR_WINDOW],1);
    row("highlight", &system.palette.slot[IM_SLOT_COLOR_HIGHLIGHT],1);
    row("text", &system.palette.slot[IM_SLOT_COLOR_WINDOW_TEXT],1);
    row("button", &system.palette.slot[IM_SLOT_COLOR_BUTTON_FACE],1);
    row("buttonText", &system.palette.slot[IM_SLOT_COLOR_BUTTON_TEXT],1);
    row("highlightText", &system.palette.slot[IM_SLOT_COLOR_HIGHLIGHT_TEXT],1);
    row("grey", &system.palette.slot[IM_SLOT_COLOR_GRAY_TEXT],1);
    Style style;
    uint32_t colours[MS_COUNT][3];
    for (int i = 0; i < 3; i++) {
        system.palette.theme = (im_theme)i;
        system.transparency_enabled = false;
        style_update(&style,&system,FOLLOW_SYSTEM);
        for (int j = 0; j < MS_COUNT; j++) colours[j][i] = style.colour[j];
        im_surface button = {.pixels=pixels, .width=16, .height=32, .stride=16, .palette=style.palette, .scale=IM_ONE};
        primary_fill(&button,(im_rect){0,0,16*IM_ONE,32*IM_ONE},(im_radii){0},&style);
        row(i == IM_CONTRAST ? "contrastprimary" : i ? "lightprimary" : "darkprimary",pixels,512);
        if (i == IM_CONTRAST) {
            style_update(&style,&system,FORCE_LIGHT);
            if (style.palette.theme != IM_CONTRAST) return 3;
            frame("contrast",&style,true,true);
            continue;
        }
        frame(i ? "lightopaque" : "darkopaque",&style,true,true);
        system.transparency_enabled = true;
        style_update(&style,&system,FOLLOW_SYSTEM);
        frame(i ? "lightmica" : "darkmica",&style,true,true);
        if (!ground_is_the_gradient(&style)) return 6;
        frame(i ? "lightinactive" : "darkinactive",&style,false,true);
        frame(i ? "lightrestored" : "darkrestored",&style,true,true);
        frame(i ? "lightfallback" : "darkfallback",&style,true,false);
    }
    system.palette.theme = IM_DARK;
    system.palette.slot[IM_SLOT_ACCENT]++;
    style_update(&style,&system,FORCE_LIGHT);
    if (style.palette.theme != IM_LIGHT || style.palette.slot[IM_SLOT_ACCENT] != system.palette.slot[IM_SLOT_ACCENT] ||
        style.colour[MS_cyan] != colours[MS_cyan][IM_LIGHT]) return 4;
    for (int j = 0; j < MS_COUNT; j++) row(names[j],colours[j],3);
    uint32_t manual[6];
    for (int i = 0; i < 6; i++) {
        system.palette.theme = i%3 == 1 ? IM_CONTRAST : i < 3 ? IM_LIGHT : IM_DARK;
        style_update(&style,&system,i < 3 ? FORCE_DARK : FORCE_LIGHT);
        manual[i] = style.palette.theme;
    }
    row("manual",manual,6);
    im_gradient_stop stops[] = {{0,colours[MS_surfaceTop][0]}, {IM_ONE*55/100,colours[MS_surfaceMiddle][0]},
                                {IM_ONE,colours[MS_surfaceBottom][0]}};
    uint32_t ends[] = {surface_sample(stops,30000,30000,0,0),surface_sample(stops,30000,30000,29999,29999)};
    row("corners",ends,2);
    bool ok = !output.failed && im_print(output.data);
    im_text_free(&output);
    return ok ? 0 : 5;
}
