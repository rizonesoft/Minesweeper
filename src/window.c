#include "window.h"
#include <impossible/thread.h>
#include <impossible/win_host.h>
#include <impossible/appearance.h>
#include "tree.h"
#include "layer.h"

#define PX(x) ((x)*IM_ONE)
#define PRIMARY MS_TextFillColorPrimary

static im_fixed scaled(im_fixed x, im_fixed scale) {
    return (im_fixed)(((int64_t)x*scale+IM_ONE/2)/IM_ONE);
}

static im_fixed label(View *v, const Element *e, im_surface *s, int title) {
    const im_font *font = face_for(&v->faces,e->weight);
    im_fixed scale = s ? s->scale : IM_ONE;
    im_fixed size = e->size*scale;
    im_fixed slot = e->weight == 900 ? digit_slot(font,size) : 0;
    im_font_metrics line = im_font_get_metrics(font);
    im_fixed baseline = scaled(e->y+e->height/2-PX(title),scale) +
                        im_font_scale_units(font,line.ascent+line.descent,size)/2;
    im_fixed start = scaled(e->x+e->inset,scale), pen = start;
    uint16_t prev = 0;
    /* All window strings are ASCII except the counter's U+2212. */
    for (const unsigned char *p = (const unsigned char *)e->name; *p; p++) {
        unsigned code = *p;
        if (code == 0xe2) { code = 0x2212; p += 2; }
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
    v->board_width = PX(w*39+9);
    v->board_height = PX(h*39+9);
    if (b->shape == HEXAGON) {
        v->board_width = PX(w*38+19+16);
        v->board_height = PX(16+2*h)+(im_fixed)((int64_t)PX(36)*(866*h+300)/1000);
    }
    int minimum = v->game.practice ? 400 : 360;
    v->width = v->board_width/IM_ONE+28;
    if (v->width < minimum) v->width = minimum;
    v->height = 32+40+62+(v->board_height+IM_ONE/2)/IM_ONE+v->message+40;
}

static Element *box(View *v, const char *name, im_fixed x, im_fixed y, im_fixed w, im_fixed h, Colour ink) {
    Element *e = &v->items[v->count++];
    *e = (Element){.name=name,.x=x,.y=y,.width=w,.height=h,.ink=ink,.fill=MS_COUNT};
    return e;
}

static Element *text(View *v, const char *name, im_fixed x, im_fixed y, int h, int size, int weight, Colour ink) {
    Element *e = box(v,name,x,y,0,PX(h),ink);
    e->size = size;
    e->weight = weight;
    e->width = label(v,e,NULL,0);
    return e;
}

static void symbol(View *v, im_icon_id id, im_fixed x, im_fixed y, int size, Colour ink) {
    Element *e = box(v,"symbol",x,y,PX(size),PX(size),ink);
    e->icon = id;
    if (ink == MS_flag) e->variant = IM_ICON_FILLED;
}

static Element *button(View *v, Control id, const char *name, im_fixed x, im_fixed width, bool disabled) {
    bool reset = id == NEW_GAME;
    Element *e = box(v,name,x,PX(reset ? 76 : 34),width,PX(reset ? 44 : 36),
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
    Element *level = button(v,LEVEL,"Difficulty",PX(6),0,false);
    Element *title = text(v,levels[v->game.level],PX(16),PX(40),24,18,600,PRIMARY);
    level->width = title->width+PX(46);
    symbol(v,IM_ICON_CHEVRON_DOWN_SMALL,PX(24)+title->width,PX(43),18,PRIMARY);
    for (int i = v->game.practice ? 0 : 2; i < 5; i++) {
        im_fixed x = width-PX(49+(4-i)*42);
        bool disabled = (!i && !v->game.entries) || (i == 3 && v->game.board.state != PLAYING);
        Element *e = button(v,(Control)(BACK+i),names[i],x,PX(40),disabled);
        symbol(v,icons[i],x+PX(11),PX(43),18,e->ink);
    }
}

static void counters(View *v, im_fixed width) {
    Board *board = &v->game.board;
    counter(v->flags,board->left);
    counter(v->seconds,board_seconds(board,v->now));
    symbol(v,IM_ICON_FLAG,PX(18),PX(88),20,MS_flag);
    text(v,v->flags,PX(46),PX(83),30,24,900,PRIMARY);
    button(v,NEW_GAME,"New game (F2)",width/2-PX(22),PX(44),false);
    symbol(v,IM_ICON_REFRESH,width/2-PX(10),PX(88),20,MS_cyan);
    Element *clock = box(v,"symbol",0,PX(88),PX(20),PX(20),MS_cyan);
    clock->icon = IM_ICON_CLOCK;
    Element *time = text(v,v->seconds,0,PX(83),30,24,900,PRIMARY);
    time->x = width-PX(18)-time->width;
    clock->x = time->x-PX(28);
}

void view_layout(View *v) {
    static const char *const states[] = {"Ready","Playing","Cleared","Game over"};
    Board *b = &v->game.board;
    im_fixed width = PX(v->width);
    v->count = 0;
    navigation(v,width);
    counters(v,width);
    Element *wrap = box(v,"wrap",(width-v->board_width)/2,PX(134),v->board_width,v->board_height,PRIMARY);
    wrap->fill = MS_base;
    wrap->radius = 8;
    wrap->control = GRID;
    im_fixed y = PX(134+v->message)+v->board_height;
    const char *mark = v->game.practice ? "Practice: hints and undo, not counted" : "No guessing needed";
    Element *foot = text(v,mark,0,y,40,12,400,MS_TextFillColorSecondary);
    foot->inset = width-PX(18)-foot->width;
    foot->width = width;
    text(v,b->paused ? "Paused" : states[b->state],PX(18),y+PX(10),20,13,600,MS_cyan);
    symbol(v,v->game.practice ? IM_ICON_LIGHTBULB : IM_ICON_STATUS_CIRCLE_CHECKMARK,
           foot->inset-PX(23),y+PX(25)/2,15,MS_cyan);
}

static im_rect bounds(Element *e, im_fixed scale, int title) {
    return (im_rect){scaled(e->x,scale),scaled(e->y-PX(title),scale),
                     scaled(e->x+e->width,scale),scaled(e->y+e->height-PX(title),scale)};
}

static bool draw_symbol(View *v, im_surface *surface, Element *e, im_rect r) {
    im_surface device = *surface;
    device.scale = IM_ONE; /* bounds already converted to device pixels */
    uint32_t ink = v->style.colour[e->ink];
    im_allocator memory = im_host_allocator(&v->host);
    if (im_icon_select_grid(r,NULL,IM_ONE) == 20)
        return im_icon_draw(&device,memory,e->icon,e->variant,r,ink,ink,false);

    /* WORKAROUND: SDK request 1797486178801474-05ebbd. At 18 px and below
       the control cannot select the design's 20-grid artwork. Render the SDK
       symbol at twice the device size and composite its coverage at 1:1. */
    int size = (r.right-r.left)/IM_ONE*2;
    if (size < 20 || size > 38) return false;
    uint32_t pixels[38*38] = {0};
    uint8_t coverage[38*38];
    im_surface mask = {.pixels=pixels,.width=size,.height=size,.stride=size,.scale=IM_ONE};
    im_rect full = {0,0,PX(size),PX(size)};
    if (!im_icon_draw(&mask,memory,e->icon,e->variant,full,UINT32_MAX,UINT32_MAX,false)) return false;
    for (int i = 0; i < size*size; i++) coverage[i] = (uint8_t)pixels[i];
    im_draw_alpha_mask(&device,r,coverage,size,size,size,ink);
    return true;
}

static bool draw_controls(View *v, im_surface s, int title) {
    im_fixed scale = s.scale;
    for (int i = 0; i < v->count; i++) {
        Element *e = &v->items[i];
        im_rect r = bounds(e,scale,title);
        if (v->pressed == NEW_GAME && (e->control == NEW_GAME || e->icon == IM_ICON_REFRESH)) {
            im_fixed inset = (r.right-r.left)*3/100;
            r = im_inset(r,inset);
        }
        im_fixed a = e->radius*scale;
        im_radii radii = {a,a,a,a};
        if (e->size) label(v,e,&s,title);
        else if (e->icon) {
            /* Snap the edges of the symbol viewport once at the target DPI. */
            r.left = ((int64_t)r.left+IM_ONE/2)/IM_ONE*IM_ONE;
            r.top = ((int64_t)r.top+IM_ONE/2)/IM_ONE*IM_ONE;
            r.right = ((int64_t)r.right+IM_ONE/2)/IM_ONE*IM_ONE;
            r.bottom = ((int64_t)r.bottom+IM_ONE/2)/IM_ONE*IM_ONE;
            if (!draw_symbol(v,&s,e,r)) return false;
        } else if (e->control == GRID) im_fill_argb(&s,r,radii,v->style.colour[e->fill]);
        else if (e->control == NEW_GAME) {
            im_fixed radius = PX(e->radius);
            /* The circular reset control fills through its inset one-pixel border. */
            im_resource_override resources[] = {
                {.kind=2,.id=IM_VALUE_ControlCornerRadius,.val={radius,radius,radius,radius}},
                {.kind=1,.id=IM_BRUSH_AccentButtonBackground,.argb=v->style.colour[e->fill]},
                {.kind=1,.id=IM_BRUSH_AccentButtonBorderBrush,
                 .argb=v->style.colour[e->state == IM_REST ? MS_ControlStrokeColorDefault : MS_cyan]}
            };
            im_node node = {.res_overrides=resources,.res_override_count=3};
            im_fixed x = ((int64_t)r.left+IM_ONE/2)/IM_ONE*IM_ONE;
            r.right += x-r.left;
            r.left = x;
            im_draw_button_for_node(&s,&node,&s.palette,r,IM_BUTTON_ACCENT,IM_REST);
        } else im_draw_button(&s,r,IM_BUTTON_SUBTLE,e->state);
        if (v->keyboard && e->control && e->control == v->focus && e->state != IM_DISABLED) {
            im_fixed gap = 3*scale;
            im_rect ring = {r.left-gap,r.top-gap,r.right+gap,r.bottom+gap};
            im_stroke_argb(&s,ring,radii,2*scale,v->style.colour[PRIMARY]);
        }
    }
    return !v->failed;
}

bool view_draw(View *v, im_canvas *canvas, bool active, bool backdrop, int title) {
    int w = canvas->width, h = canvas->height;
    if (!canvas->pixels || w < 1 || h < 1 || w > 32767 || h > 32767 || canvas->scale < 1 || canvas->scale > 6) return false;
    im_fixed scale = (im_fixed)(canvas->scale*IM_ONE);
    v->scale = scale;
    v->width = (int)(((int64_t)w*IM_ONE+scale/2)/scale);
    view_layout(v);
    im_surface s = {.pixels=canvas->pixels,.width=w,.height=h,.stride=w,.scale=scale,.palette=v->style.palette};
    if (!backdrop) {
        surface_draw(canvas->pixels,w,h,&v->style,active,false,(title*scale+IM_ONE/2)/IM_ONE);
        return draw_controls(v,s,title);
    }

    /* A plain SDK surface is RGB. Compose into the SDK's premultiplied
       layer for Mica and present that layer directly to the window. */
    im_layer_ctx layers;
    if (!im_layer_init(&layers,&s,im_host_allocator(&v->host),(size_t)w*h*4)) return false;
    bool ok = im_layer_push(&layers,(im_rect){0,0,PX(w),PX(h)},255,false,(im_radii){0}) == IM_LAYER_OK;
    if (ok) {
        uint32_t *argb = layers.frames[0].pixels;
        surface_draw(argb,w,h,&v->style,active,true,(title*scale+IM_ONE/2)/IM_ONE);
        ok = draw_controls(v,s,title);
        if (ok) for (int i = 0; i < w*h; i++) canvas->pixels[i] = argb[i];
    }
    im_layer_destroy(&layers);
    return ok;
}

static Control hit(View *v, int x, int y) {
    if (x < 0 || y < 0 || x > 32767 || y > 32767) return NO_CONTROL;
    for (int i = 0; i < v->count; i++) {
        Element *e = &v->items[i];
        if (!e->control || e->state == IM_DISABLED) continue;
        im_rect r = bounds(e,v->scale,32);
        if (PX(x) >= r.left && PX(x) < r.right && PX(y) >= r.top && PX(y) < r.bottom) return e->control;
    }
    return NO_CONTROL;
}

bool view_event(im_window *window, const im_event *event) {
    View *v = window->user;
    if (event->kind == IM_THEME_CHANGED || event->kind == IM_DPI_CHANGED) return true;
    if (event->kind == IM_KEY_DOWN && event->key == 9) {
        int i = 0;
        while (i < v->count && v->items[i].control != v->focus) i++;
        int direction = event->mods & IM_MOD_SHIFT ? -1 : 1;
        if (!v->focus || i == v->count) i = direction > 0 ? -1 : v->count;
        for (int j = 0; j < v->count; j++) {
            i = (i+direction+v->count)%v->count;
            if (v->items[i].control && v->items[i].state != IM_DISABLED) {
                v->focus = v->items[i].control;
                v->keyboard = true;
                return true;
            }
        }
    }
    switch (event->kind) {
    case IM_WINDOW_ACTIVE_CHANGED:
        if (!event->active) v->hover = v->pressed = NO_CONTROL;
        return true;
    case IM_POINTER_CANCEL: case IM_TOUCH_CANCEL:
        v->hover = v->pressed = NO_CONTROL;
        return true;
    case IM_POINTER_DOWN: case IM_TOUCH_DOWN:
        v->keyboard = false;
        v->pressed = v->focus = hit(v,event->x,event->y);
        return true;
    case IM_POINTER_UP: case IM_TOUCH_UP:
        v->pressed = NO_CONTROL;
        return true;
    case IM_POINTER_MOVE:
        v->hover = hit(v,event->x,event->y);
        return true;
    default: return false;
    }
}

void view_tick(im_window *window) {
    View *v = window->user;
    if (!im_window_invalidate(window,0,0,32767,32767)) v->failed = window->failed = true;
}

void view_paint(im_window *window, im_canvas *canvas) {
    View *v = window->user;
    v->now = (uint64_t)im_clock_monotonic_ns()/1000000;
    im_appearance system;
    im_appearance_read_window(window,&system);
    style_update(&v->style,&system,FOLLOW_SYSTEM);
    Board *b = &v->game.board;
    bool timing = b->state == PLAYING && !b->paused && board_seconds(b,v->now) < 999;
    if (!view_draw(v,canvas,window->active,window->backdrop_active,32) ||
        (timing && !im_window_request_frame(window,1000-(uint32_t)(board_elapsed(b,v->now)%1000)))) {
        v->failed = window->failed = true;
    }
}

bool view_init(View *v, im_window *window, int level, Shape shape, bool practice) {
    if (!faces_init(&v->faces) || !game_ready(&v->game,board_level((Difficulty)level),level,shape,practice)) return false;
    v->scale = IM_ONE;
    view_measure(v);
    *window = (im_window){.title=L"Minesweeper",.width=v->width,.height=v->height-32,.user=v,
        .min_width=practice ? 400 : 360,.min_height=182,
        .paint=view_paint,.event=view_event,.tick=view_tick,.backdrop=IM_BACKDROP_MICA};
    im_win_host_init(&v->host,window);
    view_layout(v);
    return !v->failed;
}
