#include "motion.h"
#include "board_view.h"
#include "damage.h"
#include "play.h"
#include "zoom.h"
#include <impossible/thread.h>
#include <impossible/win_host.h>
#include <impossible/appearance.h>
#include <impossible/text.h>
#include "tree.h"
#include "layer.h"

#define PRIMARY MS_TextFillColorPrimary

static im_fixed scaled(im_fixed x, im_fixed scale) {
    return (im_fixed)(((int64_t)x*scale+IM_ONE/2)/IM_ONE);
}

static int whole(im_fixed x) {
    return (int)(((int64_t)x+IM_ONE/2) >> 16);
}

im_fixed view_label(View *v, const Element *e, im_surface *s, int title) {
    const im_font *font = face_for(&v->faces,e->weight);
    im_fixed scale = s ? s->scale : IM_ONE;
    im_fixed size = e->size*scale;
    im_fixed slot = e->weight == 900 ? digit_slot(font,size) : 0;
    im_font_metrics line = im_font_get_metrics(font);
    /* Whole pixels, as the browser places a line in its box: the ascent and
       descent rounded, the space above them rounded down. */
    int up = whole(im_font_scale_units(font,line.ascent,size)), down = whole(-im_font_scale_units(font,line.descent,size));
    int room = whole(scaled(e->height,scale))-up-down;
    im_fixed baseline = PX(whole(scaled(e->y-PX(title),scale))+(room-(room & 1))/2+up-v->top);
    im_fixed start = scaled(e->x+e->inset,scale)-PX(v->left), pen = start;
    uint16_t prev = 0;
    size_t left = im_length(e->name);
    for (const char *p = e->name; left;) {
        uint32_t code;
        size_t used = im_utf8_decode(p,left,&code);
        p += used;
        left -= used;
        uint16_t id = im_font_glyph_index(font,code);
        im_glyph_metrics glyph;
        if (!id || !im_font_glyph_metrics(font,id,&glyph)) { v->failed = true; return 0; }
        if (prev && !slot) pen += im_font_scale_units(font,im_font_kerning(font,prev,id),size);
        im_fixed advance = im_font_scale_units(font,glyph.advance_width,size);
        im_fixed step = slot ? slot : advance;
        if (s && code != ' ' && !im_font_draw_glyph(s,im_host_allocator(&v->host),font,id,
                pen+(step-advance)/2,baseline,size,v->style.colour[e->ink])) v->failed = true;
        pen += step;
        prev = id;
    }
    return pen-start;
}

void view_measure(View *v) {
    Board *b = &v->game.board;
    int w = b->width, h = b->count/w;
    zoom_board_size(b->shape,w,h,zoom_base_side(v),&v->board_width,&v->board_height);
    int minimum = v->game.practice ? 400 : 360;
    v->width = v->board_width/IM_ONE+28;
    if (v->width < minimum) v->width = minimum;
    v->height = BOARD_TOP+(v->board_height+IM_ONE/2)/IM_ONE+v->message+40;
}

Element *view_box(View *v, const char *name, im_fixed x, im_fixed y, im_fixed w, im_fixed h, Colour ink) {
    if (v->count >= (int)(sizeof v->items/sizeof *v->items)) {
        v->failed = true;
        return &v->items[v->count-1];
    }
    Element *e = &v->items[v->count++];
    *e = (Element){.name=name,.x=x,.y=y,.width=w,.height=h,.ink=ink,.fill=MS_COUNT};
    return e;
}

Element *view_text(View *v, const char *name, im_fixed x, im_fixed y, int h, int size, int weight, Colour ink) {
    Element *e = view_box(v,name,x,y,0,PX(h),ink);
    e->size = size;
    e->weight = weight;
    e->width = view_label(v,e,NULL,0);
    return e;
}

Element *view_symbol(View *v, im_icon_id id, im_fixed x, im_fixed y, int size, Colour ink) {
    Element *e = view_box(v,"symbol",x,y,PX(size),PX(size),ink);
    e->icon = id;
    if (ink == MS_flag) e->variant = IM_ICON_FILLED;
    return e;
}

Element *view_button(View *v, Control id, const char *name, im_fixed x, im_fixed width, bool disabled) {
    bool reset = id == NEW_GAME;
    Element *e = view_box(v,name,x,PX(reset ? 76 : 34),width,PX(reset ? 44 : 36),
                     disabled ? MS_TextFillColorDisabled : PRIMARY);
    e->control = id;
    e->state = disabled ? IM_DISABLED : v->pressed == id ? IM_PRESSED : v->hover == id ? IM_HOVER : IM_REST;
    e->radius = reset ? 22 : 4;
    if (reset) e->fill = e->state == IM_REST ? MS_ControlFillColorDefault : MS_ControlFillColorSecondary;
    return e;
}

static void navigation(View *v, im_fixed width) {
    static const char *const levels[] = {"Easy","Medium","Hard","Custom"};
    static const char *const names[] = {"Undo (Ctrl+Z)","Hint (H)","Flag with a tap (F)","Pause (P)","More"};
    static const im_icon_id icons[] = {IM_ICON_UNDO,IM_ICON_LIGHTBULB,IM_ICON_FLAG,IM_ICON_PAUSE,IM_ICON_MORE};
    Element *level = view_button(v,LEVEL,"Difficulty",PX(6),0,false);
    Element *title = view_text(v,levels[v->game.level],PX(16),PX(40),24,18,600,PRIMARY);
    level->width = title->width+PX(46);
    view_symbol(v,IM_ICON_CHEVRON_DOWN_SMALL,PX(24)+title->width,PX(43),18,PRIMARY);
    for (int i = v->game.practice ? 0 : 2; i < 5; i++) {
        im_fixed x = width-PX(49+(4-i)*42);
        bool disabled = (i < 2 && v->game.board.paused) || (!i && !v->game.entries) || (i == 1 && v->game.board.state >= CLEARED) ||
                        (i == 3 && v->game.board.state != PLAYING);
        Element *e = view_button(v,(Control)(BACK+i),names[i],x,PX(40),disabled);
        bool selected = e->control == FLAGS && v->flag_mode;
        Element *symbol = view_symbol(v,icons[i],x+PX(11),PX(43),18,selected ? MS_cyan : e->ink);
        if (selected && v->style.palette.theme == IM_CONTRAST) symbol->variant = IM_ICON_FILLED;
    }
}

void view_layout(View *v) {
    static const char *const states[] = {"Ready","Playing","Cleared","Game over"};
    Board *b = &v->game.board;
    im_fixed width = PX(v->width);
    v->count = 0;
    if (v->notice) {
        int h = v->client_height ? v->client_height : v->height-32;
        im_fixed y = PX(32+h/2-82);
        im_fixed span = width < PX(376) ? width-PX(16) : PX(360);
        im_fixed left = (width-span)/2;
        Element *panel = view_box(v,"Recovery",left,y,span,PX(164),PRIMARY);
        panel->radius = 8;
        panel->fill = MS_opaqueFlyout;
        view_symbol(v,IM_ICON_WARNING,left+PX(16),y+PX(19),20,MS_orange);
        view_text(v,v->notice,left+PX(46),y+PX(14),28,20,600,PRIMARY);
        view_text(v,v->reason,left+PX(16),y+PX(49),20,14,400,PRIMARY);
        if (v->explanation) view_text(v,v->explanation,left+PX(16),y+PX(70),20,14,400,MS_TextFillColorSecondary);
        int n = v->allow_play ? 3 : v->secondary ? 2 : 1;
        im_fixed button = (span-PX(32+8*(n-1)))/n;
        Control actions[] = {ACCEPT,ALTERNATE,CONTINUE_GAME};
        const char *labels[] = {v->primary,v->secondary,"Play on"};
        for (int i = 0; i < n; i++) {
            im_fixed right = left+PX(16)+button+i*(button+PX(8));
            view_action_wide(v,actions[i],labels[i],right-button,y+PX(114),button);
        }
        v->menu_first = v->count;
        return;
    }
    if (v->dialog.owner) {
        dialog_layout(v);
        v->menu_first = v->count;
        if (v->menu.open) menu_layout(v);
        return;
    }
    navigation(v,width);
    if (v->unsaved && v->client_height && v->client_height+32 < v->height) {
        /* The footer can be clipped. Keep the warning in the counter row
           between the flag count and the central reset control. */
        Element *warning = view_text(v,"Not saved",0,PX(88),20,11,600,MS_orange);
        warning->x = width/2-PX(27)-warning->width;
    }
    zoom_layout(v);
    view_counters(v,width);
    Element *wrap = view_box(v,"wrap",v->wrap_box.left,v->wrap_box.top,
                             v->wrap_box.right-v->wrap_box.left,v->wrap_box.bottom-v->wrap_box.top,PRIMARY);
    wrap->fill = MS_base;
    wrap->radius = 8;
    if (b->paused) pause_layout(v,wrap);
    else wrap->control = GRID;
    if (v->offer_open && v->custom_error) offer_layout(v);
    else if (b->state >= CLEARED && *v->headline) result_layout(v);
    else if (v->offer_open) offer_layout(v);
    else if (v->hint_open) hint_layout(v);
    v->height = BOARD_TOP+(v->board_height+IM_ONE/2)/IM_ONE+v->message+40;
    bool clamped = v->wrap_box.bottom > v->wrap_box.top && v->wrap_box.bottom < PX(BOARD_TOP)+v->board_height;
    im_fixed content_y = (clamped ? v->wrap_box.bottom : PX(BOARD_TOP)+v->board_height)+PX(v->message);
    im_fixed bottom_y = v->client_height ? PX(v->client_height+32-40) : content_y;
    bool pin_bottom = v->client_height && (v->maximized || clamped || (!v->message && bottom_y >= content_y+IM_ONE/2));
    im_fixed y = pin_bottom ? bottom_y : content_y;
    const char *mark = v->unsaved ? "Not saved" : v->game.practice ? "Practice: hints and undo, not counted" : "No guessing needed";
    Element *foot = view_text(v,mark,0,y,40,12,400,MS_TextFillColorSecondary);
    foot->inset = width-PX(18)-foot->width;
    foot->width = width;
    view_text(v,b->paused ? "Paused" : states[b->state],PX(18),y+PX(10),20,13,600,MS_cyan);
    view_symbol(v,v->unsaved ? IM_ICON_WARNING : v->game.practice ? IM_ICON_LIGHTBULB : IM_ICON_STATUS_CIRCLE_CHECKMARK,
           foot->inset-PX(23),y+PX(25)/2,15,MS_cyan);
    v->menu_first = v->count;
    if (v->menu.open && v->menu_button != THEME) menu_layout(v); /* that button is in the dialog above */
}

im_rect view_bounds(const Element *e, im_fixed scale, int title) {
    return (im_rect){scaled(e->x,scale),scaled(e->y-PX(title),scale),
                     scaled(e->x+e->width,scale),scaled(e->y+e->height-PX(title),scale)};
}

/* The pixels that are drawn can begin inside the page, always at a whole one. */
im_rect view_placed(const View *v, const Element *e, im_fixed scale, int title) {
    im_rect r = view_bounds(e,scale,title);
    im_fixed x = PX(v->left), y = PX(v->top);
    return (im_rect){r.left-x,r.top-y,r.right-x,r.bottom-y};
}

/* Whole pixels of the device, each edge rounded once. */
static im_rect snapped(im_rect r) {
    return (im_rect){PX(whole(r.left)),PX(whole(r.top)),PX(whole(r.right)),PX(whole(r.bottom))};
}

im_rect view_snapped(const View *v, const Element *e, im_fixed scale, int title) {
    return snapped(view_placed(v,e,scale,title));
}

bool view_draw_symbol(View *v, im_surface *surface, const Element *e, im_rect r) {
    im_surface device = *surface;
    device.scale = IM_ONE; /* bounds already converted to device pixels */
    uint32_t ink = v->style.colour[e->ink];
    if (e->faint && v->style.palette.theme != IM_CONTRAST) ink = ink<<8>>8 | ((ink>>24)*4+2)/5<<24;
    return im_icon_draw_grid(&device,im_host_allocator(&v->host),e->icon,e->variant,
                             IM_ICON_GRID_20,r,ink,ink,false);
}

/* The SDK's button has its outline. The page has a second line on the lower edge. */
void view_button_draw(const View *v, im_surface *s, im_rect r, im_radii radii, im_button_state state) {
    im_draw_button(s,r,IM_BUTTON,state);
    im_stroke_edges_argb(s,r,radii,0,0,0,s->scale,v->style.colour[MS_ControlStrokeColorDefault]);
}

static bool draw_controls(View *v, im_surface s, int title, bool active) {
    im_fixed scale = s.scale;
    for (int i = 0; i < v->menu_first; i++) {
        Element *e = &v->items[i];
        if (v->dialog.owner && i == v->text_first) {
            if (!reading_draw(v,&s,title)) return false;
            i = v->text_end-1;
            continue;
        }
        if (e->fill == MS_SmokeFillColorDefault || e->fill == MS_dialogtop) {
            if (!dialog_draw(v,&s,i,title)) return false;
            continue;
        }
        im_rect r = v->dialog.owner ? view_snapped(v,e,scale,title) : view_placed(v,e,scale,title);
        /* The longest reach is a focus ring's, and lines of text go on below their box. */
        im_fixed reach = 8*scale;
        if (!v->dialog.owner && !v->notice && e->name != v->body && (r.left-reach >= PX(s.width) || r.top-reach >= PX(s.height) ||
            r.right+reach <= 0 || r.bottom+reach <= 0)) continue;
        if (v->pressed == NEW_GAME && (e->control == NEW_GAME || e->icon == IM_ICON_REFRESH)) {
            im_fixed inset = (r.right-r.left)*3/100;
            r = im_inset(r,inset);
        }
        im_fixed a = e->radius*scale;
        im_radii radii = {a,a,a,a};
        bool primary = view_primary(e->control);
        if (primary || e->control == REVERSE || e->control == ALTERNATE ||
            e->control == CONTINUE_GAME || e->control == CLOSE_HINT || e->control == FORGET ||
            e->control == OFFER_CHANGE) {
            if (primary && e->state != IM_DISABLED) {
                if (v->style.palette.theme == IM_CONTRAST) {
                    im_fill_argb(&s,r,radii,v->style.colour[e->fill]);
                    im_stroke_argb(&s,r,radii,e->state == IM_PRESSED ? 2*scale : scale,v->style.colour[e->ink]);
                } else if (e->state == IM_HOVER) {
                    primary_hover(&s,r,radii,&v->style);
                } else {
                    primary_fill(&s,r,radii,&v->style);
                    if (e->state == IM_PRESSED) im_fill_argb(&s,r,radii,v->style.colour[MS_primaryShade]);
                }
            } else {
                view_button_draw(v,&s,r,radii,e->state);
            }
            view_label(v,e,&s,title);
        } else if (e->fill == MS_SolidBackgroundFillColorBase) {
            im_fill_argb(&s,r,radii,v->style.colour[e->fill]);
        } else if (e->fill == MS_CardBackgroundFillColorDefault || e->fill == MS_opaqueFlyout) {
            im_fill_argb(&s,r,radii,v->style.colour[e->fill]);
            im_stroke_argb(&s,r,radii,scale,v->style.colour[MS_CardStrokeColorDefault]);
        } else if (e->name == v->body) result_draw_text(v,e,&s,title);
        else if (e->size) view_label(v,e,&s,title);
        else if (e->icon) {
            /* Snap the edges of the symbol viewport once at the target DPI. */
            if (!view_draw_symbol(v,&s,e,snapped(r))) return false;
        } else if (e->fill == MS_base) {
            if (!zoom_draw_board(v,&s,e,title,active)) return false;
            continue;
        } else if (e->control == NEW_GAME) {
            im_fixed radius = PX(e->radius);
            /* The circular reset control fills through its inset one-pixel border. */
            im_resource_override resources[] = {
                {.kind=2,.id=IM_VALUE_ControlCornerRadius,.val={radius,radius,radius,radius}},
                {.kind=1,.id=IM_BRUSH_AccentButtonBackground,.argb=v->style.colour[e->fill]},
                {.kind=1,.id=IM_BRUSH_AccentButtonBorderBrush,
                 .argb=v->style.colour[e->state == IM_REST ? MS_ControlStrokeColorDefault : MS_cyan]}
            };
            im_node node = {.res_overrides=resources,.res_override_count=3};
            im_fixed x = PX(whole(r.left));
            r.right += x-r.left;
            r.left = x;
            im_draw_button_for_node(&s,&node,&s.palette,r,IM_BUTTON_ACCENT,IM_REST);
        } else im_draw_button(&s,r,IM_BUTTON_SUBTLE,e->state);
        if (v->keyboard && !v->menu.open && e->control && e->control == v->focus && e->state != IM_DISABLED) {
            im_fixed gap = 3*scale;
            im_rect ring = {r.left-gap,r.top-gap,r.right+gap,r.bottom+gap};
            /* Only two DIPs separate the first row from the system title.
               Keep the full stroke on the client side of that boundary. */
            if (ring.top < -PX(v->top)) ring.top = -PX(v->top);
            im_stroke_argb(&s,ring,radii,2*scale,v->style.colour[PRIMARY]);
        }
    }
    return !v->failed;
}

uint32_t *view_pixels(const im_surface *s) {
    return s->layers && s->layers->frame_count ? s->layers->frames[0].pixels : s->pixels;
}

Under view_under(View *v) {
    Under u = {v->notice,v->dialog.owner,v->pressed,v->hover,v->focus};
    v->notice = NULL;
    v->dialog.owner = NULL;
    v->pressed = v->hover = v->focus = NO_CONTROL;
    v->under_pass = true;
    view_layout(v);
    return u;
}

void view_over(View *v, const Under *under) {
    v->notice = under->notice;
    v->dialog.owner = under->owner;
    v->pressed = under->pressed;
    v->hover = under->hover;
    v->focus = under->focus;
    v->under_pass = false;
    view_layout(v);
}

static bool draw_client(View *v, im_surface s, int title, bool active) {
    if (v->notice || v->dialog.owner) {
        /* The underlying controls are paint-only. Only the dialog participates
           in hit testing, traversal and keyboard activation between frames. */
        if (!v->loading) {
            Under under = view_under(v);
            bool ok = draw_controls(v,s,title+v->scroll,active);
            view_over(v,&under);
            if (!ok) return false;
        }
        if (v->notice) im_fill_argb(&s,(im_rect){-PX(v->left),scaled(PX(32-title),s.scale)-PX(v->top),
                                    PX(v->page_width-v->left),PX(v->page_height-v->top)},(im_radii){0},
                                    v->style.colour[MS_SmokeFillColorDefault]);
        else return draw_controls(v,s,title,active) && (!v->menu.open || menu_draw(v,s,title));
    }
    return draw_controls(v,s,title+v->scroll,active) && (!v->menu.open || menu_draw(v,s,title));
}

/* One part of the page, from the ground up. The SDK draws the same scene on a
   surface that begins there, so each pixel is that of the whole. */
static bool draw_part(View *v, uint32_t *pixels, int stride, im_dirty_rect part, bool active, bool backdrop, int title) {
    int w = part.right-part.left, h = part.bottom-part.top, above = (title*v->scale+IM_ONE/2)/IM_ONE;
    im_surface s = {.pixels=pixels+(size_t)part.top*stride+part.left,.width=w,.height=h,.stride=stride,
        .scale=v->scale,.palette=v->style.palette};
    v->left = part.left;
    v->top = part.top;
    bool ok;
    if (!backdrop) {
        surface_part(s.pixels,stride,w,h,&v->style,active,false,part.left,part.top+above,v->page_width,v->page_height+above);
        ok = draw_client(v,s,title,active);
    } else {
        /* A plain SDK surface is RGB. Compose into the SDK's premultiplied
           layer for Mica and present that layer directly to the window. */
        s.stride = w; /* that of the layer, which is as large as the part */
        im_layer_ctx layers;
        ok = im_layer_init(&layers,&s,im_host_allocator(&v->host),(size_t)w*h*4);
        if (ok) {
            ok = im_layer_push(&layers,(im_rect){0,0,PX(w),PX(h)},255,false,(im_radii){0}) == IM_LAYER_OK;
            if (ok) {
                uint32_t *argb = layers.frames[0].pixels;
                surface_part(argb,w,w,h,&v->style,active,true,part.left,part.top+above,v->page_width,v->page_height+above);
                ok = draw_client(v,s,title,active);
                if (ok) for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) s.pixels[y*stride+x] = argb[y*w+x];
            }
            im_layer_destroy(&layers);
        }
    }
    v->left = v->top = 0;
    return ok;
}

static bool render(View *v, im_canvas *canvas, bool active, bool backdrop, int title, bool over) {
    int w = canvas->width, h = canvas->height;
    if (!canvas->pixels || w < 1 || h < 1 || w > 32767 || h > 32767 || canvas->scale < 1 || canvas->scale > 6) return false;
    im_fixed scale = (im_fixed)(canvas->scale*IM_ONE);
    v->scale = scale;
    v->width = (int)(((int64_t)w*IM_ONE+scale/2)/scale);
    uint32_t *page = canvas->pixels;
    int strip = 0;
    if (!title) {
        /* The page has its own canvas so scrolling, a recovery veil or a
           cached board can never overwrite the non-client strip. */
        strip = (caption_height(v)*scale+IM_ONE/2)/IM_ONE;
        if (h <= strip) return false;
        if (!v->caption_live) v->insets = (im_caption_metrics){.right_inset=(138*scale+IM_ONE/2)/IM_ONE,
            .dpi=(unsigned)((96*scale+IM_ONE/2)/IM_ONE)};
        h -= strip;
        page += (size_t)strip*w;
        title = 32;
    }
    int client = (int)(((int64_t)h*IM_ONE+scale/2)/scale);
    /* The player has sized it. The size of a maximized window is not theirs. */
    if (v->client_height && client != v->client_height && !v->away && !v->resizing) {
        v->growth = 0;
        v->resized = v->message != 0;
    }
    v->client_height = client;
    view_layout(v);
    int used_h = zoom_scrollable(v) ? (int)((v->wrap_box.bottom+IM_ONE/2)/IM_ONE)+v->message+40 : v->height;
    int excess = used_h-title-v->client_height;
    /* In pause the buttons of a message are off, and Resume has to be seen. */
    int scroll = !v->notice && !v->game.board.paused && v->message && !v->maximized && excess > 0 ? excess : 0;
    if (scroll != v->scroll) {
        v->scroll = scroll;
        if (v->menu.open || zoom_scrollable(v)) view_layout(v); /* it hangs below a button that scrolls */
    }
    v->partial = damage_find(v,page,w,h,title,active,backdrop) && over;
    if (v->partial) {
        for (int i = 0; i < v->part_count; i++)
            if (!draw_part(v,page,w,v->parts[i],active,backdrop,title)) return false;
        /* In the pixels of the canvas, for whoever shows them. */
        for (int i = 0; i < v->part_count; i++) {
            v->parts[i].top += strip;
            v->parts[i].bottom += strip;
        }
        return true;
    }
    if (strip) {
        surface_rows(canvas->pixels,w,strip,&v->style,active,backdrop,0,h+strip);
        if (!caption_draw(v,canvas,active,backdrop,strip)) return false;
    }
    return draw_part(v,page,w,(im_dirty_rect){0,0,w,h},active,backdrop,title);
}

/* Failure belongs to this frame. The host records a failed live paint
   independently, and a retry must never reuse an incomplete frame. */
static bool draw(View *v, im_canvas *canvas, bool active, bool backdrop, int title, bool over) {
    v->failed = false;
    v->tile_draws = 0;
    if (render(v,canvas,active,backdrop,title,over)) return true;
    square_release(v);
    damage_forget(v);
    v->failed = true;
    return false;
}

bool view_draw(View *v, im_canvas *canvas, bool active, bool backdrop, int title) {
    return draw(v,canvas,active,backdrop,title,false);
}

bool view_draw_over(View *v, im_canvas *canvas, bool active, bool backdrop, int title) {
    /* A part that could not be drawn leaves nothing to build on. */
    return draw(v,canvas,active,backdrop,title,true) || (v->partial && draw(v,canvas,active,backdrop,title,false));
}

static Control hit(View *v, int x, int y) {
    if (x < 0 || y < 0 || x > 32767 || y > 32767) return NO_CONTROL;
    for (int i = 0; i < v->count; i++) {
        Element *e = &v->items[i];
        if (!e->control || e->state == IM_DISABLED) continue;
        im_rect r = view_bounds(e,v->scale,32);
        if (PX(x) >= r.left && PX(x) < r.right && PX(y) >= r.top && PX(y) < r.bottom) {
            if (e->control == GRID && !zoom_point_in_tiles(v,PX(x)+IM_ONE/2,PX(y)+IM_ONE/2)) continue;
            return e->control;
        }
    }
    return NO_CONTROL;
}

static bool ask_whole(im_window *window) {
    View *v = window->user;
    return v->whole = im_window_invalidate(window,0,0,32767,32767);
}

static bool dispatch(im_window *window, const im_event *event) {
    View *v = window->user;
    if (event->kind != IM_POINTER_MOVE && event->kind != IM_TOUCH_MOVE)
        v->now = (uint64_t)v->clock_ns()/1000000;
    if (event->kind == IM_WINDOW_MINIMIZED_CHANGED || event->kind == IM_SESSION_LOCK_CHANGED)
        return pause_event(v,event);
    if (event->kind == IM_THEME_CHANGED) {
        ask_whole(window); /* the one handled event after which the SDK does not; it repeats a refused one */
        return true;
    }
    if (event->kind == IM_DPI_CHANGED || event->kind == IM_WINDOW_FOCUS_LOST ||
        (event->kind == IM_WINDOW_ACTIVE_CHANGED && !event->active)) {
        v->tile_hover = v->tile_held = -1;
        v->held = v->hover = v->pressed = NO_CONTROL;
        play_cancel(v);
        zoom_cancel(v);
        menu_close(v);
        if (v->dialog.owner) dialog_event(v,&(im_event){.kind=IM_WINDOW_FOCUS_LOST});
        v->tap = 0;
        if (event->kind == IM_DPI_CHANGED) {
            if (event->scale >= 1 && event->scale <= 6) v->scale = (im_fixed)(event->scale*IM_ONE);
            view_layout(v);
        } else {
            v->keyboard = false;
            memset(v->key_down,0,sizeof v->key_down);
        }
        return true;
    }
    if (v->minimized || v->locked) return false;
    if (!v->notice && (v->dialog.owner || v->menu.open)) {
        /* An open menu or question owns all input. Keys are still followed,
           so that one held across its closing counts as a repeat. */
        if ((event->kind == IM_KEY_DOWN || event->kind == IM_KEY_UP) && (unsigned)event->key < 256)
            v->key_down[event->key] = event->kind == IM_KEY_DOWN;
        return v->menu.open ? menu_event(v,event) : dialog_event(v,event);
    }
    if (event->kind == IM_POINTER_DOWN || event->kind == IM_TOUCH_DOWN) {
        v->tap = 0;
        v->bar = false;
    }
    if (event->kind == IM_KEY_DOWN && event->key == 9) {
        v->tap = 0;
        v->bar = false;
        play_cancel(v);
        int i = 0;
        while (i < v->count && v->items[i].control != v->focus) i++;
        int direction = event->mods & IM_MOD_SHIFT ? -1 : 1;
        if (!v->focus || i == v->count) i = direction > 0 ? -1 : v->count;
        for (int j = 0; j < v->count; j++) {
            i = (i+direction+v->count)%v->count;
            if (v->items[i].control && v->items[i].state != IM_DISABLED) {
                v->focus = v->items[i].control;
                v->keyboard = true;
                if (v->focus == GRID) zoom_reveal_tile(v,v->tile_focus,false);
                return true;
            }
        }
    }
    if (event->kind == IM_WINDOW_ACTIVE_CHANGED) return true;
    if (event->kind == IM_KEY_DOWN && zoom_key(v,event)) return true;
    if (event->kind == IM_POINTER_WHEEL) return zoom_wheel(v,event);
    if (event->kind == IM_KEY_DOWN || event->kind == IM_KEY_UP) return play_key(v,event);
    if (v->action_key) {
        if (event->kind != IM_POINTER_DOWN && event->kind != IM_TOUCH_DOWN) return false;
        play_cancel(v);
    }
    bool zoom_consumed = false;
    bool zoom_dirty = zoom_pointer(v,event,&zoom_consumed);
    if (zoom_consumed) return zoom_dirty;
    if (v->held && event->pointer_id != v->pointer_id) return zoom_dirty;
    if (v->held && event->pointer_kind != v->pointer_kind &&
        event->kind != IM_TOUCH_CANCEL && event->kind != IM_POINTER_CANCEL) return false;
    int old_tile = v->tile_hover;
    Control held = v->held;
    Control before = v->pressed, hover = v->hover;
    switch (event->kind) {
    case IM_POINTER_LEAVE:
        /* A delayed exit from another device must not erase a newer hover. */
        if (v->held || event->pointer_kind != v->pointer_kind || event->pointer_id != v->pointer_id) return false;
        v->hover = NO_CONTROL;
        v->tile_hover = -1;
        break;
    case IM_POINTER_CANCEL: case IM_TOUCH_CANCEL:
        if (event->pointer_id != v->pointer_id) return false;
        play_cancel(v);
        v->tile_hover = v->tile_held = -1;
        v->held = v->hover = v->pressed = NO_CONTROL;
        break;
    case IM_POINTER_DOWN: case IM_TOUCH_DOWN: {
        if (v->held) {
            if (event->kind != IM_POINTER_DOWN || v->pointer_kind != IM_POINTER_KIND_MOUSE) return false;
            play_combine(v,event,tile_hit(v,event->x,event->y));
            return true;
        }
        im_event place = view_unscrolled(v,event);
        if (second_press(v,&place)) return true;
        if (event->kind == IM_POINTER_DOWN) {
            /* A second press still belongs to the original control, even
               when the first release exposed a tile under the pointer. */
            Control last = v->last_down;
            v->last_down = hit(v,event->x,event->y);
            if (event->is_double_click && last && last != v->last_down) return false;
            if (event->mouse_button > IM_MOUSE_BUTTON_PRIMARY && hit(v,event->x,event->y) != GRID) return false;
            if (event->mouse_buttons & (event->mouse_buttons-1)) return false;
        }
        v->keyboard = false;
        v->pointer_id = event->pointer_id;
        v->pointer_kind = event->pointer_kind;
        v->hover = NO_CONTROL;
        v->held = v->pressed = hit(v,event->x,event->y);
        if (v->held == LEVEL || v->held == MORE) v->menu_back = v->focus;
        v->focus = v->held;
        v->tile_hover = v->tile_held = v->held == GRID ?
                                      tile_hit(v,event->x,event->y) : -1;
        if (v->tile_held >= 0) v->tile_focus = v->tile_held;
        play_down(v,event);
        return true;
    }
    case IM_POINTER_UP: case IM_TOUCH_UP:
        if (!v->held) return false;
        if (event->kind == IM_POINTER_UP && v->mouse_mask &&
            (event->mouse_button < IM_MOUSE_BUTTON_PRIMARY || event->mouse_button > IM_MOUSE_BUTTON_MIDDLE ||
             !(v->mouse_mask & (1u << (event->mouse_button-1))))) return false;
        play_up(v,event,hit(v,event->x,event->y),tile_hit(v,event->x,event->y));
        v->held = v->pressed = NO_CONTROL;
        v->hover = event->kind == IM_POINTER_UP || event->pointer_kind == IM_POINTER_KIND_PEN ?
                   hit(v,event->x,event->y) : NO_CONTROL;
        if (v->menu.open || v->dialog.owner) v->hover = NO_CONTROL;
        v->tile_held = -1;
        v->tile_hover = v->hover == GRID ? tile_hit(v,event->x,event->y) : -1;
        break;
    case IM_POINTER_MOVE: case IM_TOUCH_MOVE: {
        Control over = hit(v,event->x,event->y);
        bool tracking = v->held || event->kind == IM_POINTER_MOVE || event->pointer_kind == IM_POINTER_KIND_PEN;
        if (tracking) v->tile_hover = over == GRID ?
                                      tile_hit(v,event->x,event->y) : -1;
        if (v->held == GRID && (over != GRID || v->tile_hover != v->tile_held)) play_cancel(v);
        if (v->held) v->pressed = !v->cancelled && over == v->held ? over : NO_CONTROL;
        else if (tracking) {
            v->pointer_id = event->pointer_id;
            v->pointer_kind = event->pointer_kind;
            v->hover = over;
        }
        break;
    }
    default: return zoom_dirty;
    }
    return zoom_dirty || held != v->held || before != v->pressed || hover != v->hover || old_tile != v->tile_hover;
}

static int px_of_dip(int dip, int dpi) {
    return (int)(((int64_t)dip*dpi+48)/96);
}

/* Give the window the size of its board, shrinking tiles and clamping inside
   the monitor work area when the screen is too small. */
static void fit(im_window *window, View *v) {
    int width = v->width, old_tile = v->tile_size;
    int room_w = 0, room_h = 0, wl = 0, wt = 0, wr = 0, wb = 0, dpi = 96;
    bool have_work = zoom_work_area(window,v,&wl,&wt,&wr,&wb,&dpi);
    if (have_work) zoom_screen_room(window,v,&room_w,&room_h);
    Board *b = &v->game.board;
    int cols = b->width, rows = cols ? b->count/cols : 1;
    v->tile_size = have_work && room_w > 0 && room_h > 0
        ? zoom_tile_size(b->shape,cols,rows,room_w-28,room_h-142,false)
        : 36;
    view_measure(v);
    v->growth = 0;
    v->message_shifted = false;
    v->resized = false;
    v->fit = FITTED;
    if (!window->state) {
        window->width = v->width;
        window->height = v->height-32;
        view_layout(v);
        return;
    }
    int target_w = v->width, target_h = v->height-32+v->caption_height;
    if (have_work && room_w > 0 && target_w > room_w) target_w = room_w;
    if (have_work && room_h > 0 && target_h > room_h) target_h = room_h;
    im_window_placement cur;
    bool have_cur = im_window_get_placement(window,&cur);
    if (have_work && have_cur && cur.state == IM_WINDOW_NORMAL) {
        int fw = window->width > 0 ? cur.width-px_of_dip(window->width,cur.dpi) : 0;
        int fh = window->height > 0 ? cur.height-px_of_dip(window->height,cur.dpi) : 0;
        if (fw < 0 || fw > px_of_dip(64,dpi)) fw = px_of_dip(16,dpi);
        if (fh < 0 || fh > px_of_dip(120,dpi)) fh = px_of_dip(39,dpi);
        int want_ow = px_of_dip(target_w,dpi)+fw;
        int want_oh = px_of_dip(target_h,dpi)+fh;
        bool outside = cur.left+want_ow > wr || cur.top+want_oh > wb || cur.left < wl || cur.top < wt;
        if (outside) {
            im_window_placement req = {cur.left,cur.top,want_ow,want_oh,dpi,IM_WINDOW_NORMAL};
            if (im_window_set_placement(window,&req)) {
                im_window_placement got;
                if (im_window_get_placement(window,&got) && got.state == IM_WINDOW_NORMAL) {
                    int actual_cw = (int)(((int64_t)(got.width-fw)*96)/dpi);
                    int actual_ch = (int)(((int64_t)(got.height-fh)*96)/dpi);
                    int min_w = v->game.practice ? 400 : 360;
                    if (actual_cw < min_w) actual_cw = min_w;
                    if (actual_ch < 182) actual_ch = 182;
                    v->width = actual_cw;
                    v->client_height = actual_ch-v->caption_height;
                    v->tile_size = zoom_tile_size(b->shape,cols,rows,actual_cw-28,v->client_height-142,false);
                    view_measure(v);
                    int tight_w = v->width < actual_cw ? v->width : actual_cw;
                    int tight_h = v->height-32+v->caption_height < actual_ch ? v->height-32+v->caption_height : actual_ch;
                    if (tight_w < actual_cw || tight_h < actual_ch) {
                        if (im_window_set_client_size(window,tight_w,tight_h)) {
                            v->width = tight_w;
                            v->client_height = tight_h-v->caption_height;
                        } else {
                            v->width = actual_cw;
                            v->fit = FIT_ON_RESTORE;
                        }
                    } else {
                        v->width = actual_cw;
                    }
                    view_layout(v);
                    return;
                }
            }
            v->width = width;
            v->tile_size = old_tile;
            v->fit = FIT_ON_RESTORE;
            view_layout(v);
            return;
        }
    }
    if (im_window_set_client_size(window,target_w,target_h)) {
        v->width = target_w;
        v->client_height = target_h-v->caption_height;
    } else {
        v->width = width;
        v->tile_size = old_tile;
        v->fit = FIT_ON_RESTORE;
    }
    view_layout(v);
}

/* Whether this control is there and takes input. */
bool view_enabled(const View *v, Control id) {
    for (int i = 0; i < v->count; i++) if (v->items[i].control == id) return v->items[i].state != IM_DISABLED;
    return false;
}

/* A page that scrolls moves its input. This is the place on the window. */
im_event view_unscrolled(const View *v, const im_event *event) {
    im_event place = *event;
    place.y -= (v->scroll*v->scale+IM_ONE/2)/IM_ONE;
    return place;
}

/* The window grows by the message and gives back no more than it took.
   When sizing is refused or bounded by the work area, render scrolls the message into view. */
static void resize(im_window *window, View *v, int delta) {
    bool theirs = v->resized;
    if (!v->message) v->resized = false;
    if (theirs) return; /* the size that the player chose stays */
    if (delta < -v->growth) delta = -v->growth;
    if (!window->state || (!delta && !(v->message_shifted && !v->message))) return;
    int height = v->client_height ? v->client_height : window->height-v->caption_height;
    int growth = v->growth;
    int wl = 0, wt = 0, wr = 0, wb = 0, dpi = 96;
    im_window_placement cur;
    if (zoom_work_area(window,v,&wl,&wt,&wr,&wb,&dpi) && im_window_get_placement(window,&cur) &&
        cur.state == IM_WINDOW_NORMAL && cur.width <= wr-wl) {
        if (delta > 0) {
            if (cur.height >= wb-wt) return;
            int want_h = cur.height+px_of_dip(delta,dpi);
            if (cur.top+want_h > wb) {
                int clamped_h = want_h > wb-wt ? wb-wt : want_h;
                if (clamped_h <= cur.height) return;
                int want_top = wb-clamped_h;
                if (want_top < wt) want_top = wt;
                if (!v->message_shifted) {
                    v->ungrown_top = cur.top;
                    v->ungrown_outer_w = cur.width;
                    v->ungrown_outer_h = cur.height;
                    v->message_shifted = want_top != cur.top;
                }
                im_window_placement req = {cur.left,want_top,cur.width,clamped_h,dpi,IM_WINDOW_NORMAL};
                v->resizing = true;
                bool ok = im_window_set_placement(window,&req);
                v->resizing = false;
                if (ok) {
                    int new_client = window->height > v->caption_height ? window->height-v->caption_height
                        : height+(int)(((int64_t)(clamped_h-cur.height)*96)/dpi);
                    int actual_d = new_client > height ? new_client-height : 0;
                    v->client_height = new_client;
                    v->growth = growth+actual_d;
                    v->ungrown = height+v->caption_height-growth;
                    return;
                }
                v->message_shifted = false;
            }
        } else if (v->message_shifted && growth+delta == 0) {
            int req_w = v->ungrown_outer_w > 0 ? v->ungrown_outer_w : cur.width;
            im_window_placement req = {cur.left,v->ungrown_top,req_w,v->ungrown_outer_h,dpi,IM_WINDOW_NORMAL};
            v->resizing = true;
            bool ok = im_window_set_placement(window,&req);
            v->resizing = false;
            if (ok) {
                v->message_shifted = false;
                v->client_height = window->height > v->caption_height ? window->height-v->caption_height : height+delta;
                v->growth = 0;
                v->ungrown = height+v->caption_height-growth;
                return;
            }
        }
    }
    v->resizing = true;
    bool ok = im_window_set_client_size(window,v->width,height+delta+v->caption_height);
    v->resizing = false;
    if (ok) {
        /* A second input can arrive before the first resized paint. */
        v->client_height = height+delta;
        v->growth = growth+delta;
        v->ungrown = height+v->caption_height-growth;
    }
}

/* Windows draws the frame, the caption buttons and the material in the chosen theme. */
void theme_apply(im_window *window, const View *v) {
    static const im_window_theme_mode modes[] = {
        [FOLLOW_SYSTEM]=IM_WINDOW_THEME_AUTO,[FORCE_LIGHT]=IM_WINDOW_THEME_LIGHT,[FORCE_DARK]=IM_WINDOW_THEME_DARK};
    im_window_theme_mode mode = modes[v->game.settings.theme];
    if (window->theme_mode != mode) im_window_set_theme_mode(window,mode);
}

static bool respond(im_window *window, const im_event *event) {
    View *v = window->user;
    Game *g = &v->game;
    bool over = g->board.state >= CLEARED;
    int message = v->message;
    unsigned best = g->level == CUSTOM ? 0 : g->scores[g->board.shape][g->level].best;
    im_event input = *event;
    if (v->caption_live && input.y >= 0 && input.y < 32767)
        input.y -= (v->caption_height*v->scale+IM_ONE/2)/IM_ONE;
    if (v->scroll && !v->menu.open && !v->dialog.owner && input.y >= 0 && input.y < 32767)
        input.y += (v->scroll*v->scale+IM_ONE/2)/IM_ONE;
    if (input.kind == IM_KEY_DOWN || input.kind == IM_POINTER_DOWN || input.kind == IM_TOUCH_DOWN || input.kind == IM_POINTER_WHEEL)
        motion_end(v);
    motion_watch(v);
    bool handled = dispatch(window,&input);
    theme_apply(window,v);
    int least = g->practice ? 400 : 360;
    if (window->min_width != least) im_window_set_min_size(window,least,182+v->caption_height);
    if (v->fit == FIT_NOW) {
        fit(window,v);
        return true;
    }
    if (!over && g->board.state >= CLEARED)
        result_show(v,best,!best || (unsigned)board_seconds(&g->board,v->now) < best);
    else if (over && g->board.state < CLEARED) {
        v->headline[0] = v->detail[0] = 0;
        v->message = v->scroll = 0;
        view_layout(v);
    } else if (message == v->message) return handled;
    resize(window,v,v->message-message);
    return true;
}

bool view_event(im_window *window, const im_event *event) {
    View *v = window->user;
    bool handled = respond(window,event);
    if (handled) v->clock_shown = -1;
    /* The SDK asks for the whole window then. */
    if (handled && event->kind != IM_THEME_CHANGED) v->whole = true;
    return handled;
}

void view_tick(im_window *window) {
    View *v = window->user;
    v->now = (uint64_t)v->clock_ns()/1000000;
    bool other = v->hold_due || v->resize_due || v->taller || v->menu.open || v->fit == FIT_NOW || v->motion.length != 0 ||
                 zoom_next_delay(v) != 0 || (v->dialog.owner && v->dialog_kind == CUSTOM_BOARD);
    int message = v->message;
    play_hold(v);
    resize(window,v,v->message-message);
    if (v->taller) {
        v->taller = false;
        if (v->growth > v->message) resize(window,v,v->message-v->growth);
    }
    if (v->menu.open) im_menu_tick(&v->menu,v->menu.generation,(uint32_t)v->now);
    if (v->dialog.owner && v->dialog_kind == CUSTOM_BOARD) custom_step(v);
    (void)zoom_step(v);
    if (v->fit == FIT_NOW) fit(window,v);
    const Board *b = &v->game.board;
    bool timing = v->game.settings.timer && b->state == PLAYING && !b->paused && board_seconds(b,v->now) < 999;
    if (!other && v->message == message && timing && v->clock_shown == (int)board_seconds(b,v->now)) {
        uint32_t left = 1000-(uint32_t)(board_elapsed(b,v->now)%1000);
        if (left <= 25) {
            if (!im_window_request_frame(window,left)) v->failed = window->failed = true;
            return;
        }
    }
    if (!ask_whole(window)) v->failed = window->failed = true;
}

/* A paint within a paint has pixels of its own. It draws a copy to which
   nothing is kept, so the one around it goes on undisturbed. */
static bool paint_within(const View *v, im_canvas *canvas, bool active, bool backdrop) {
    View *copy = im_alloc(sizeof *copy);
    if (!copy) return false;
    *copy = *v;
    zoom_rebind_copy(copy);
    copy->cache = NULL;
    copy->retain = false;
    copy->left = copy->top = 0;
    memset(copy->motion.fading,0,sizeof copy->motion.fading);
    damage_forget(copy);
    bool ok = view_draw(copy,canvas,active,backdrop,v->caption_live ? 0 : 32);
    square_release(copy);
    im_free(copy);
    return ok;
}

void view_paint(im_window *window, im_canvas *canvas) {
    View *v = window->user;
    if (v->painting) {
        v->nested = true;
        if (!paint_within(v,canvas,window->active,window->backdrop_active)) v->failed = window->failed = true;
        return;
    }
    v->painting = true;
    bool whole = v->whole;
    v->whole = false;
    v->now = (uint64_t)v->clock_ns()/1000000;
    im_appearance system;
    im_appearance_read_window(window,&system);
    style_update(&v->style,&system,(ThemeChoice)v->game.settings.theme);
    zoom_sync_style(v,&system);
    if (v->dialog.owner && v->dialog_kind == CUSTOM_BOARD) custom_sync_style(v,system.reduced_animation);
    Board *b = &v->game.board;
    bool timing = v->game.settings.timer && b->state == PLAYING && !b->paused && board_seconds(b,v->now) < 999;
    uint32_t delay = timing ? 1000-(uint32_t)(board_elapsed(b,v->now)%1000) : 0;
    /* A synchronous paint can precede queued input. Only a positive-delay
       SDK timer runs after that input, including an earlier short release. */
    if (v->hold_due) {
        uint32_t hold = v->hold_due > v->now ? (uint32_t)(v->hold_due-v->now) : 1;
        if (!delay || hold < delay) delay = hold;
    }
    uint32_t motion = motion_next(v,v->game.settings.animations && !system.reduced_animation);
    uint32_t zdelay = zoom_next_delay(v);
    if (zdelay && (!delay || zdelay < delay)) delay = zdelay;
    if (v->resize_due) {
        uint32_t resize = v->resize_due > v->now ? (uint32_t)(v->resize_due-v->now) : 1;
        if (!delay || resize < delay) delay = resize;
    }
    if (v->menu.open && v->menu.edge && (!delay || delay > 60)) delay = 60;
    if (v->dialog.owner && v->dialog_kind == CUSTOM_BOARD) {
        uint32_t box_delay = custom_next_delay(v);
        if (box_delay && (!delay || box_delay < delay)) delay = box_delay;
    }
    im_window_placement placement;
    if (im_window_get_placement(window,&placement)) {
        bool away = placement.state != IM_WINDOW_NORMAL;
        bool was_max = v->maximized;
        v->maximized = placement.state == IM_WINDOW_MAXIMIZED;
        if (v->maximized || was_max) {
            int cols = b->width, rows = cols ? b->count/cols : 1;
            int rw = 0, rh = 0;
            if (v->maximized) {
                im_fixed sc = (im_fixed)(canvas->scale*IM_ONE);
                int cw = (int)(((int64_t)canvas->width*IM_ONE+sc/2)/sc);
                int ch = (int)(((int64_t)canvas->height*IM_ONE+sc/2)/sc);
                int cap = v->caption_live ? v->caption_height : 0;
                rw = cw; rh = ch-cap;
            } else zoom_screen_room(window,v,&rw,&rh);
            if (rw > 0 && rh > 0) {
                int want_tile = zoom_tile_size(b->shape,cols,rows,rw-28,rh-142,v->maximized);
                if (want_tile != v->tile_size) {
                    int anchor = v->tile_focus;
                    im_rect before = tile_box(v,anchor,IM_ONE,0);
                    im_fixed bx = (before.left+before.right)/2, by = (before.top+before.bottom)/2;
                    v->width = rw;
                    v->client_height = rh;
                    v->tile_size = want_tile;
                    view_measure(v);
                    v->width = rw;
                    view_layout(v);
                    zoom_preserve_anchor(v,anchor,bx,by);
                }
            }
        }
        if (v->away && !away && v->fit == FIT_ON_RESTORE) {
            v->fit = FIT_NOW;
            delay = 1;
        }
        if (v->away && !away) {
            v->client_height = 0; /* the size of before, not one of the player's */
            v->taller = v->growth > v->message;
            if (v->taller) delay = 1;
        }
        v->away = away;
    }
    bool drawn = view_draw_over(v,canvas,window->active,window->backdrop_active,v->caption_live ? 0 : 32);
    /* Windows shows only what it asked for, which can have holes that the canvas
       does not tell. What a change drew elsewhere needs one paint of the whole. */
    if (drawn && !whole && (!v->partial || v->part_count) && !ask_whole(window)) drawn = false;
    v->clock_shown = drawn && timing && !v->nested ? (int)board_seconds(b,v->now) : -1;
    /* Without room for its pictures the motion has ended in this frame. */
    if (v->motion.length && (!delay || motion < delay)) delay = motion;
    if (!drawn ||
        (delay && !im_window_request_frame(window,delay))) {
        v->failed = window->failed = true;
    }
    /* The SDK does not show a paint that had another within it. */
    if (v->nested) damage_forget(v);
    v->painting = v->nested = false;
}

bool view_init(View *v, im_window *window, int level, Shape shape, bool practice) {
    custom_close(v);
    if (!faces_init(&v->faces) || !game_ready(&v->game,board_level((Difficulty)level),level,shape,practice)) return false;
    v->clock_ns = im_clock_monotonic_ns;
    v->scale = IM_ONE;
    v->hint_budget = 2000000;
    v->game.settings = (Settings){.questions=1,.timer=1,.animations=1};
    v->tile_hover = v->tile_held = -1;
    v->clock_shown = -1;
    v->retain = true;
    zoom_init(v);
    view_measure(v);
    *window = (im_window){.title=L"Minesweeper",.width=v->width,.height=v->height-32,.user=v,
        .min_width=practice ? 400 : 360,.min_height=182,
        .paint=view_paint,.event=view_event,.tick=view_tick,.backdrop=IM_BACKDROP_MICA};
    im_win_host_init(&v->host,window);
    view_layout(v);
    return !v->failed;
}
