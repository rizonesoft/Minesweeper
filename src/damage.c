#include "damage.h"
#include "board_view.h"
#include "motion.h"
#include "zoom.h"

/* FNV-1a. The text itself can lie in a buffer that is written anew. */
static uint64_t text_mark(uint64_t mark, const char *text) {
    if (!mark) mark = 14695981039346656037u;
    for (; text && *text; text++) mark = (mark^(uint8_t)*text)*1099511628211u;
    return mark;
}

static bool look_add(View *v, Picture *p, int from, int to, bool over) {
    for (int i = from; i < to; i++) {
        if (p->count == LOOKS) return false;
        const Element *e = &v->items[i];
        Look *look = &p->looks[p->count++];
        uint64_t text = text_mark(0,e->name);
        uint64_t detail = e->control >= CUSTOM_WIDTH && e->control <= CUSTOM_MINES ? custom_field_mark(v,e->control) : 0;
        if (e->name && e->name == v->body) for (int line = 0; line < v->line_count; line++) text = text_mark(text,v->lines[line]);
        size_t row = 0;
        for (int j = v->menu_first+1; j < i; j++) row += !v->items[j].size && !v->items[j].icon;
        bool menu = v->menu.open && i > v->menu_first && !e->size && !e->icon;
        /* The board has no ring of its own. That of a square is the square's. */
        *look = (Look){.element=*e,.text=text,.detail=detail,.over=over,
            .ring=menu ? v->menu.keyboard && v->menu.focus == row :
                  v->keyboard && !v->menu.open && e->control && e->control != GRID && e->control == v->focus && e->state != IM_DISABLED,
            .lit=menu && (v->menu.hover == row || v->menu.pressed == row),
            .sunk=v->pressed == NEW_GAME && (e->control == NEW_GAME || e->icon == IM_ICON_REFRESH)};
    }
    return true;
}

static bool look_same(const Look *a, const Look *b) {
    const Element *x = &a->element, *y = &b->element;
    return a->text == b->text && a->detail == b->detail && a->ring == b->ring && a->lit == b->lit && a->sunk == b->sunk && a->over == b->over &&
        x->x == y->x && x->y == y->y && x->width == y->width && x->height == y->height && x->radius == y->radius &&
        x->size == y->size && x->weight == y->weight && x->ink == y->ink && x->fill == y->fill && x->icon == y->icon &&
        x->variant == y->variant && x->faint == y->faint && x->control == y->control && x->state == y->state && x->inset == y->inset;
}

static void part_add(View *v, im_rect r, im_fixed edge) {
    im_dirty_rect a = {(int)(((int64_t)r.left-edge)>>16),(int)(((int64_t)r.top-edge)>>16),
                       (int)(((int64_t)r.right+edge+IM_ONE-1)>>16),(int)(((int64_t)r.bottom+edge+IM_ONE-1)>>16)};
    if (a.left < 0) a.left = 0;
    if (a.top < 0) a.top = 0;
    if (a.right > v->page_width) a.right = v->page_width;
    if (a.bottom > v->page_height) a.bottom = v->page_height;
    if (a.left >= a.right || a.top >= a.bottom) return;
    for (int i = 0; i < v->part_count;) {
        im_dirty_rect b = v->parts[i];
        bool apart = b.left >= a.right || a.left >= b.right || b.top >= a.bottom || a.top >= b.bottom;
        if (apart && v->part_count < PARTS) { i++; continue; }
        if (b.left < a.left) a.left = b.left;
        if (b.top < a.top) a.top = b.top;
        if (b.right > a.right) a.right = b.right;
        if (b.bottom > a.bottom) a.bottom = b.bottom;
        v->parts[i] = v->parts[--v->part_count];
        i = 0; /* it has grown and can touch one that was apart */
    }
    v->parts[v->part_count++] = a;
}

/* A menu's shadow reaches further than its box. */
static void menu_part(View *v, const Picture *p, int title) {
    if (p->menu_from < p->count) part_add(v,view_bounds(&p->looks[p->menu_from].element,v->scale,title),40*v->scale);
}

/* The squares hold the colours, the size and the activity they were drawn with. */
static bool tiles_find(View *v, int title) {
    bool changed[CAPACITY];
    if (v->game.board.paused) return true;
    if (!board_changed(v,changed)) return false;
    for (int i = 0; i < v->game.board.count; i++)
        if (changed[i]) part_add(v,tile_box(v,i,v->scale,title),v->scale+IM_ONE);
    return true;
}

static bool look_same_board(const Picture *a, const Picture *b) {
    return a->tile_size == b->tile_size && a->board_zoom == b->board_zoom &&
        a->board_ox == b->board_ox && a->board_oy == b->board_oy &&
        a->wrap_box.left == b->wrap_box.left && a->wrap_box.top == b->wrap_box.top &&
        a->wrap_box.right == b->wrap_box.right && a->wrap_box.bottom == b->wrap_box.bottom &&
        a->pane_mark == b->pane_mark;
}

static bool picture_take(View *v, Picture *p, const uint32_t *pixels, int title, bool active, bool backdrop) {
    im_fixed ox = 0, oy = 0;
    zoom_content_origin(v,&ox,&oy);
    *p = (Picture){.pixels=pixels,.width=v->page_width,.height=v->page_height,.title=title,.scroll=v->scroll,
        .scale=v->scale,.active=active,.backdrop=backdrop,.transparency=v->style.transparency,.theme=v->style.palette.theme,
        .notice=v->notice != NULL,.dialog=v->dialog.owner != NULL,.loading=v->loading,.paused=v->game.board.paused,
        .kind=v->dialog_kind,.dialog_offset=v->dialog.offset,.dialog_limit=v->dialog.layout.limit,
        .menu_button=v->menu.open ? v->menu_button : NO_CONTROL,.menu_offset=v->menu.offset,.menu_extent=v->menu.layout.extent,
        .caption_height=v->caption_height,.caption_scale=v->caption_scale,.left_inset=v->insets.left_inset,.right_inset=v->insets.right_inset,
        .shape=v->game.board.shape,.columns=v->game.board.width,.squares=v->game.board.count,
        .tile_size=zoom_base_side(v),.board_zoom=zoom_scale(v),.board_ox=ox,.board_oy=oy,
        .wrap_box=v->wrap_box,.pane_mark=zoom_pane_mark(v)};
    for (int i = 0; i < MS_COUNT; i++) p->colours[i] = v->style.colour[i];
    v->part_count = 0;
    bool kept = true, room = true, over = p->notice || p->dialog;
    if (over && !p->loading) {
        Under under = view_under(v);
        room = look_add(v,p,0,v->menu_first,false);
        kept = tiles_find(v,title+v->scroll);
        view_over(v,&under);
    } else if (!over) kept = tiles_find(v,title+v->scroll);
    room = room && look_add(v,p,0,v->menu_first,over);
    p->menu_from = p->count;
    room = room && look_add(v,p,v->menu_first,v->count,over);
    if (!room) p->pixels = NULL; /* half a picture is none for the next one either */
    return kept && room;
}

/* What moves or appears elsewhere is the whole picture. */
static bool alike(const Picture *a, const Picture *b) {
    if (a->pixels != b->pixels || a->width != b->width || a->height != b->height || a->title != b->title ||
        a->scroll != b->scroll || a->scale != b->scale || a->active != b->active || a->backdrop != b->backdrop ||
        a->transparency != b->transparency || a->theme != b->theme || a->notice != b->notice || a->dialog != b->dialog ||
        a->loading != b->loading || a->paused != b->paused || a->kind != b->kind || a->dialog_offset != b->dialog_offset ||
        a->dialog_limit != b->dialog_limit || a->caption_height != b->caption_height || a->caption_scale != b->caption_scale ||
        a->left_inset != b->left_inset || a->right_inset != b->right_inset || a->shape != b->shape ||
        a->columns != b->columns || a->squares != b->squares || a->menu_from != b->menu_from ||
        !look_same_board(a,b)) return false;
    for (int i = 0; i < MS_COUNT; i++) if (a->colours[i] != b->colours[i]) return false;
    return true;
}

void damage_forget(View *v) {
    v->picture.pixels = NULL;
}

bool damage_find(View *v, const uint32_t *pixels, int width, int height, int title, bool active, bool backdrop) {
    v->page_width = width;
    v->page_height = height;
    Picture *last = &v->picture, *now = &v->next_picture;
    bool ok = picture_take(v,now,pixels,title,active,backdrop) && last->pixels && alike(last,now);
    for (int i = 0; ok && i < now->menu_from; i++) {
        const Look *a = &last->looks[i], *b = &now->looks[i];
        if (look_same(a,b)) continue;
        /* The box of a label is as wide as its words. */
        part_add(v,view_bounds(&a->element,v->scale,title+(a->over ? 0 : v->scroll)),6*v->scale);
        part_add(v,view_bounds(&b->element,v->scale,title+(b->over ? 0 : v->scroll)),6*v->scale);
    }
    if (ok) {
        bool same = last->count == now->count && last->menu_button == now->menu_button &&
                    last->menu_offset == now->menu_offset && last->menu_extent == now->menu_extent;
        for (int i = now->menu_from; same && i < now->count; i++) same = look_same(&last->looks[i],&now->looks[i]);
        if (!same) {
            menu_part(v,last,title);
            menu_part(v,now,title);
        }
    }
    if (ok && zoom_has_bars(v)) {
        for (int i = 0; i < v->part_count; i++)
            if (zoom_bar_hits(v,v->parts[i],title)) { ok = false; break; }
    }
    *last = *now;
    return ok;
}
