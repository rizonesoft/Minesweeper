#include "board_view.h"
#include "play.h"
#include "zoom.h"
#include "layer.h"
#include <impossible/win_host.h>

enum { ROW = 32, EDGE = 16, F10 = 121, LEFT = 37, RIGHT = 39 };

/* Chrome blurs with three box filters, each 15/8 of the deviation wide. An
   edge becomes this cubic, and a point this square, from -1.5 to 1.5 widths. */
static int blurred_edge(int64_t distance, im_fixed width) {
    int64_t t = distance*IM_ONE/width, u = t < 0 ? -t : t;
    if (u >= 3*IM_ONE/2) return t < 0 ? 0 : IM_ONE;
    if (u <= IM_ONE/2) return (int)(IM_ONE/2+3*t/4-t*t/IM_ONE*t/IM_ONE/3);
    u = 3*IM_ONE/2-u;
    int tail = (int)(u*u/IM_ONE*u/IM_ONE/6);
    return t < 0 ? tail : IM_ONE-tail;
}

static int blurred_point(int64_t distance, im_fixed width) {
    int64_t t = distance*IM_ONE/width, u = t < 0 ? -t : t;
    if (u >= 3*IM_ONE/2) return 0;
    if (u <= IM_ONE/2) return (int)(3*IM_ONE/4-u*u/IM_ONE);
    u = 3*IM_ONE/2-u;
    return (int)(u*u/IM_ONE/2);
}

/* The black shadow of a rounded box, as CSS blurs it. Corners are the product
   of the two edges less the part that the rounding takes away. The pixels are
   premultiplied, and darken by the browser's own rounding, which is down. */
bool shadow_draw(View *v, im_surface *s, im_rect box, int radius, int sigma, int offset, int opacity) {
    im_fixed width = 15*sigma*s->scale/8, reach = 3*width/2;
    box.top += offset*s->scale;
    box.bottom += offset*s->scale;
    int left = box.left-reach < 0 ? 0 : (box.left-reach)/IM_ONE;
    int top = box.top-reach < 0 ? 0 : (box.top-reach)/IM_ONE;
    int right = (box.right+reach)/IM_ONE+1, bottom = (box.bottom+reach)/IM_ONE+1;
    if (right > s->width) right = s->width;
    if (bottom > s->height) bottom = s->height;
    int w = right-left, h = bottom-top;
    if (w <= 0 || h <= 0) return true;
    im_allocator memory = im_host_allocator(&v->host);
    size_t bytes = (size_t)w*2*sizeof(int);
    int *across = memory.alloc(memory.ctx,bytes);
    if (!across) return false;
    im_fixed inset = (im_fixed)((int64_t)radius*s->scale*2234/10000);
    int64_t corner = (int64_t)14064*64*radius*radius/(225*sigma*sigma);
    for (int x = 0; x < w; x++) {
        im_fixed p = PX(left+x)+IM_ONE/2;
        across[2*x] = blurred_edge(p-box.left,width)-blurred_edge(p-box.right,width);
        across[2*x+1] = blurred_point(p-box.left-inset,width)+blurred_point(p-box.right+inset,width);
    }
    const uint32_t red_blue = 255u<<16 | 255u, green = 255u<<8;
    for (int y = 0; y < h; y++) {
        im_fixed p = PX(top+y)+IM_ONE/2;
        int64_t down = blurred_edge(p-box.top,width)-blurred_edge(p-box.bottom,width);
        int64_t edge = blurred_point(p-box.top-inset,width)+blurred_point(p-box.bottom+inset,width);
        edge = edge*corner/IM_ONE;
        uint32_t *line = view_pixels(s)+(size_t)(top+y)*s->stride+left;
        for (int x = 0; x < w; x++) {
            int64_t shade = (down*across[2*x]-edge*across[2*x+1])/IM_ONE*opacity;
            if (shade < IM_ONE/2) continue;
            uint32_t a = (uint32_t)((shade+IM_ONE/2)/IM_ONE), below = line[x], keep = 256-a;
            uint32_t alpha = a+((below>>24)*(255-a)+127)/255;
            line[x] = alpha<<24 | ((below & red_blue)*keep>>8 & red_blue) | ((below & green)*keep>>8 & green);
        }
    }
    memory.free(memory.ctx,across,bytes);
    return true;
}

/* The menu's own callback only takes note. The choice is carried out when
   the presenter has returned. */
static bool note(im_menu *menu, im_menu_action action, size_t index, void *ctx) {
    (void)menu;
    View *v = ctx;
    if (action == IM_MENU_EXECUTE) v->menu_choice = (int)index+1;
    if (action == IM_MENU_DISMISS) v->menu_choice = -1;
    return true;
}

bool menu_open(View *v, Control button) {
    const Game *g = &v->game;
    int count;
    if (button == LEVEL) {
        static const im_menu_item levels[] = {
            {.kind=IM_MENU_RADIO,.label="Easy",.hint="10 × 10 · 14 mines"},
            {.kind=IM_MENU_RADIO,.label="Medium",.hint="15 × 13 · 34 mines"},
            {.kind=IM_MENU_RADIO,.label="Hard",.hint="24 × 16 · 81 mines"},
            {.kind=IM_MENU_RADIO,.label="Custom…"},
            {.kind=IM_MENU_RADIO,.label="Square tiles",.group=1},
            {.kind=IM_MENU_RADIO,.label="Hexagon tiles",.group=1}
        };
        count = 6;
        memcpy(v->menu_items,levels,sizeof levels);
        v->menu_items[g->level].checked = true;
        v->menu_items[4+g->board.shape].checked = true;
    } else if (button == THEME) {
        count = 3;
        for (int i = 0; i < count; i++)
            v->menu_items[i] = (im_menu_item){.kind=IM_MENU_RADIO,.label=theme_names[i],.checked=g->settings.theme == i};
    } else {
        static const im_menu_item more[] = {
            {.kind=IM_MENU_TOGGLE,.label="Practice mode"},
            {.label="Statistics",.icon=IM_ICON_LIST},
            {.label="How to play",.icon=IM_ICON_HELP},
            {.label="Settings",.icon=IM_ICON_SETTINGS}
        };
        count = 4;
        memcpy(v->menu_items,more,sizeof more);
        v->menu_items[0].checked = g->practice;
    }
    im_menu_options options = {.alloc=im_host_allocator(&v->host),.font=face_for(&v->faces,400),
        .palette=v->style.palette,.max_width=PX(32767),.max_height=PX(32767),.text_scale=100};
    if (!im_menu_show(&v->menu,&options,v->menu_items,count,v->menu_rows,note,v)) return false;
    play_cancel(v);
    zoom_cancel(v);
    v->held = v->hover = NO_CONTROL;
    v->tile_held = v->tile_hover = -1;
    v->entry = NULL;
    v->menu_choice = 0;
    v->menu_button = button;
    if (v->keyboard) v->menu_back = v->focus;
    v->menu.keyboard = v->keyboard;
    if (!v->keyboard) v->menu.focus = SIZE_MAX; /* the first arrow finds the first entry */
    v->menu.layout.height = 0; /* arranged by menu_layout, not by WinUI's measures */
    view_layout(v);
    return true;
}

void menu_close(View *v) {
    if (!v->menu.open) return;
    im_menu_close(&v->menu);
    v->focus = v->menu_back;
    v->last_down = v->menu_button;
    view_layout(v);
    if (!v->dialog.owner && !v->notice && v->focus == GRID) zoom_reveal_tile(v,v->tile_focus,false);
}

void overlay_close(View *v) {
    menu_close(v); /* first, since its button can be in the dialog */
    dialog_cancel(v);
}

static bool lit(const View *v, size_t row) {
    const im_menu *m = &v->menu;
    return v->style.palette.theme == IM_CONTRAST &&
           (m->hover == row || m->pressed == row || (m->keyboard && m->focus == row));
}

void menu_layout(View *v) {
    static const int level_rows[] = {6,40,74,108,149,183}, more_rows[] = {6,47,81,115}, theme_rows[] = {6,40,74};
    im_menu *m = &v->menu;
    bool level = v->menu_button == LEVEL, theme = v->menu_button == THEME;
    const int *rows = level ? level_rows : theme ? theme_rows : more_rows;
    im_fixed w = PX(level ? 216 : theme ? 184 : 176), extent = PX(level ? 221 : theme ? 112 : 153);
    const Element *button = v->items;
    while (button->control != v->menu_button) button++;
    int client = v->client_height ? v->client_height : v->height-32;
    im_fixed h = extent < PX(client-8) ? extent : PX(client-8);
    im_fixed x = level ? button->x : button->x+button->width-w;
    im_fixed y = button->y+button->height+PX(4-(theme ? 0 : v->scroll));
    if (x > PX(v->width-4)-w) x = PX(v->width-4)-w;
    if (x < PX(4)) x = PX(4);
    if (y > PX(client+28)-h) y = PX(client+28)-h;
    if (y < PX(36)) y = PX(36);
    v->menu_box = (im_rect){x,y,x+w,y+h};
    for (size_t i = 0; i < m->count; i++) {
        im_rect r = {PX(4),PX(rows[i]),w-PX(4),PX(rows[i]+ROW)};
        m->rows[i] = (im_menu_row){.bounds=r,.primary=r};
    }
    bool resized = m->layout.height != h;
    m->layout = (im_menu_layout){w,h,extent,false,false,{0,0,w,h}};
    if (m->offset > extent-h) m->offset = extent-h;
    if (resized && m->focus < m->count && h < extent) {
        /* Keep the entry in focus clear of the two scrolling edges. */
        im_rect r = m->rows[m->focus].bounds;
        if (r.bottom-m->offset > h-PX(EDGE)) m->offset = r.bottom-h+PX(EDGE);
        if (r.top-m->offset < PX(EDGE)) m->offset = r.top-PX(EDGE);
        if (m->offset > extent-h) m->offset = extent-h;
        if (m->offset < 0) m->offset = 0;
    }
    v->menu_first = v->count;
    Element *fly = view_box(v,"fly",x,y,w,h,MS_TextFillColorPrimary);
    fly->radius = 8;
    fly->fill = MS_opaqueFlyout;
    for (size_t i = 0; i < m->count; i++) {
        const im_menu_item *item = &m->items[i];
        im_fixed top = y+PX(rows[i])-m->offset;
        Colour ink = lit(v,i) ? MS_hitText : MS_TextFillColorPrimary;
        Element *row = view_box(v,"button",x+PX(4),top,w-PX(8),PX(ROW),ink);
        row->radius = 4;
        row->state = m->pressed == i ? IM_PRESSED : m->hover == i ? IM_HOVER : IM_REST;
        if (item->checked || item->icon)
            view_symbol(v,item->checked ? IM_ICON_CHECKMARK : item->icon,x+PX(11),top+PX(8),16,ink);
        Element *label = view_text(v,item->label,x+PX(41),top+PX(6),20,14,400,ink);
        label->width = w-PX(62);
        if (!item->hint) continue;
        Element *hint = view_text(v,item->hint,0,top+PX(6),20,12,400,lit(v,i) ? ink : MS_TextFillColorSecondary);
        hint->x = x+w-PX(15)-hint->width;
        label->width = hint->x-PX(6)-label->x;
    }
}

static im_radii rounded(im_fixed r) {
    return (im_radii){r,r,r,r};
}

static bool rows_draw(View *v, im_surface *s, int title) {
    const uint32_t *colour = v->style.colour;
    const im_menu *m = &v->menu;
    im_fixed scale = s->scale;
    size_t row = 0;
    for (int i = v->menu_first+1; i < v->count; i++) {
        Element *e = &v->items[i];
        im_rect r = view_placed(v,e,scale,title);
        if (e->size) view_label(v,e,s,title);
        else if (e->icon) {
            if (!view_draw_symbol(v,s,e,r)) return false;
        } else {
            size_t at = row++;
            bool focused = m->keyboard && m->focus == at;
            if (lit(v,at)) im_fill_argb(s,r,rounded(4*scale),colour[MS_hit]);
            else if (e->state != IM_REST)
                im_fill_argb(s,r,rounded(4*scale),colour[e->state == IM_PRESSED ?
                             MS_SubtleFillColorTertiary : MS_SubtleFillColorSecondary]);
            if (focused) im_stroke_argb(s,im_inset(r,-3*scale),rounded(7*scale),2*scale,colour[MS_TextFillColorPrimary]);
        }
    }
    if (v->menu_button == THEME) return !v->failed;
    /* One divider, above the first row that stands apart from the last. */
    size_t after = v->menu_button == LEVEL ? 4 : 1;
    Element line = v->items[v->menu_first];
    line.y += m->rows[after].bounds.top-PX(5)-m->offset;
    line.height = IM_ONE;
    im_fill_argb(s,view_placed(v,&line,scale,title),(im_radii){0},colour[MS_DividerStrokeColorDefault]);
    return !v->failed;
}

/* A flyout taller than the window scrolls by the two edges, as WinUI's does. */
static bool edges_draw(View *v, im_surface *s, int title) {
    const im_menu *m = &v->menu;
    im_fixed scale = s->scale;
    for (int side = 0; side < 2; side++) {
        if (side ? m->offset >= m->layout.extent-m->layout.height : m->offset <= 0) continue;
        Element e = v->items[v->menu_first];
        if (side) e.y += e.height-PX(EDGE);
        e.height = PX(EDGE);
        im_fill_argb(s,view_placed(v,&e,scale,title),(im_radii){0},v->style.colour[MS_opaqueFlyout]);
        e.x += (e.width-PX(EDGE))/2;
        e.width = PX(EDGE);
        e.icon = side ? IM_ICON_CHEVRON_DOWN_SMALL : IM_ICON_CHEVRON_UP_SMALL;
        if (!view_draw_symbol(v,s,&e,view_placed(v,&e,scale,title))) return false;
    }
    return true;
}

bool menu_draw(View *v, im_surface s, int title) {
    const uint32_t *colour = v->style.colour;
    const im_menu *m = &v->menu;
    im_fixed scale = s.scale;
    im_rect r = view_placed(v,&v->items[v->menu_first],scale,title);
    if (v->style.palette.theme != IM_CONTRAST && !shadow_draw(v,&s,r,8,8,8,0x4d)) return false;
    im_stroke_argb(&s,im_inset(r,-scale),rounded(9*scale),scale,colour[MS_SurfaceStrokeColorFlyout]);
    im_fill_argb(&s,r,rounded(8*scale),colour[MS_opaqueFlyout]);
    if (m->layout.height >= m->layout.extent) return rows_draw(v,&s,title);
    im_layer_ctx clips;
    bool own = !s.layers;
    if (own && !im_layer_init(&clips,&s,im_host_allocator(&v->host),0)) return false;
    bool ok = im_layer_push_clip_rounded(s.layers,r,rounded(8*scale));
    if (ok) {
        ok = rows_draw(v,&s,title) && edges_draw(v,&s,title);
        im_layer_pop_clip(s.layers);
    }
    if (own) im_layer_destroy(&clips);
    return ok;
}

static void choose(View *v, int i) {
    static const char *const questions[] = {"Start an Easy game?","Start a Medium game?","Start a Hard game?",NULL,
                                            "Start with square tiles?","Start with hexagon tiles?"};
    if (v->menu_button == THEME) {
        settings_theme(v,i);
        return;
    }
    Setup next = game_setup(v);
    if (v->menu_button == MORE && !i) {
        next.practice = !next.practice;
        game_replace(v,next,next.practice ? "Start with practice mode?" : "Start without practice mode?");
        return;
    }
    if (v->menu_button == MORE) {
        dialog_open(v,i == 1 ? STATISTICS : i == 2 ? RULES : SETTINGS);
        return;
    }
    if (i == CUSTOM) {
        dialog_open(v,CUSTOM_BOARD);
        return;
    }
    if (i < CUSTOM) {
        next.size = board_level((Difficulty)i);
        next.level = i;
    } else next.shape = i == 4 ? SQUARE : HEXAGON;
    game_replace(v,next,questions[i]);
}

bool menu_event(View *v, const im_event *event) {
    im_menu *m = &v->menu;
    bool key = event->kind == IM_KEY_DOWN || event->kind == IM_KEY_UP;
    if (event->kind == IM_KEY_DOWN && (event->key == LEFT || event->key == RIGHT)) {
        if (v->menu_button == THEME) return true;
        Control other = v->menu_button == LEVEL ? MORE : LEVEL, back = v->menu_back;
        menu_close(v);
        v->keyboard = true;
        menu_open(v,other);
        v->menu_back = back == LEVEL || back == MORE ? other : back;
        return true;
    }
    im_fixed x = PX(event->x), y = PX(event->y);
    im_rect box = {(im_fixed)((int64_t)v->menu_box.left*v->scale/IM_ONE),
                   (im_fixed)((int64_t)(v->menu_box.top-PX(32))*v->scale/IM_ONE),
                   (im_fixed)((int64_t)v->menu_box.right*v->scale/IM_ONE),
                   (im_fixed)((int64_t)(v->menu_box.bottom-PX(32))*v->scale/IM_ONE)};
    if ((event->kind == IM_POINTER_DOWN || event->kind == IM_TOUCH_DOWN) &&
        (x < box.left || x >= box.right || y < box.top || y >= box.bottom)) {
        /* It closes the menu and does nothing else. No control holds the
           press, so its release has no owner. */
        v->keyboard = false;
        if (v->dialog.owner) v->chosen = *event; /* nor does its second press */
        menu_close(v);
        return true;
    }
    im_input_event input;
    if (!im_win_event_to_menu_input(event,&input)) return true;
    input.dev_x -= box.left;
    input.dev_y -= box.top;
    input.timestamp_ms = (uint32_t)v->now;
    if (event->kind == IM_KEY_DOWN && event->key == F10) input.key = IM_VK_MENU;
    im_menu old = *m;
    im_menu_input(m,&input,v->scale);
    int choice = v->menu_choice;
    v->menu_choice = 0;
    if (choice) {
        v->keyboard = key;
        v->chosen = *event;
        menu_close(v);
        if (choice > 0) choose(v,choice-1);
    } else view_layout(v);
    /* Everything that menu_draw or its timer reads. */
    return choice || key || old.hover != m->hover || old.pressed != m->pressed || old.offset != m->offset ||
           old.edge != m->edge || old.focus != m->focus || old.keyboard != m->keyboard;
}
