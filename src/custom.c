#include "window.h"
#include "board_view.h"
#include "play.h"
#include "motion.h"
#include <impossible/text.h>

enum { TAB = 9, ENTER = 13, ESCAPE = 27, SPACE = 32, PAGE_UP = 33, PAGE_DOWN = 34, END = 35, HOME = 36,
       LEFT = 37, UP = 38, RIGHT = 39, DOWN = 40, BACKSPACE = 8, DEL = 46, INS = 45,
       CARD_SIDE = 14, CARD_TEXT_GAP = 12, BOX_W = 84, BOX_H = 32, MIN_CARD = 56, CARD_GAP = 4, FIELDS = 3 };

static const Level DEFAULT_CUSTOM = {18,12,38};
static const int FIELD_MIN[FIELDS] = {8,8,5};
static const char *const FIELD_NAMES[FIELDS] = {"Width","Height","Mines"};
static const char *const FIELD_CAPTIONS[FIELDS] = {"8 to 40","8 to 24",NULL};

static int clamp_int(int n, int lo, int hi) {
    return n < lo ? lo : n > hi ? hi : n;
}

static int max_mines(int w, int h) {
    return (clamp_int(w,8,40)*clamp_int(h,8,24)*22)/100;
}

static char *write_uint(char *out, int n) {
    char back[12];
    int len = 0;
    if (n < 0) n = 0;
    do back[len++] = (char)('0'+n%10); while (n /= 10);
    while (len) *out++ = back[--len];
    *out = 0;
    return out;
}

static void write_text(char *out, size_t cap, const char *s) {
    size_t i = 0;
    while (s && s[i] && i+1 < cap) {
        out[i] = s[i];
        i++;
    }
    out[i] = 0;
}

static void set_range_text(View *v, int w, int h) {
    char *p = v->custom_range;
    memcpy(p,"5 to ",5);
    write_uint(p+5,max_mines(w,h));
}

static int im_number_to_int_rounded(im_number n, int fallback) {
    if (n.none) return fallback;
    im_number r = im_number_add(n,im_number_make(0,0));
    if (r.none) return fallback;
    int64_t d = r.digits;
    int32_t p = r.power;
    if (p > 6) return d < 0 ? INT32_MIN : INT32_MAX;
    while (p > 0) {
        d *= 10;
        p--;
    }
    if (p < -18) return 0;
    int64_t half = 0;
    while (p < 0) {
        int64_t rem = d%10;
        d /= 10;
        if (rem < 0) {
            rem += 10;
            d--;
        }
        half = rem >= 5;
        p++;
    }
    int64_t out = d+half;
    if (out > INT32_MAX) return INT32_MAX;
    if (out < INT32_MIN) return INT32_MIN;
    return (int)out;
}

static int parse_live_dim(const im_number_box *nb, int lo, int hi) {
    const char *s = nb->text.edit.text;
    size_t len = nb->text.edit.len;
    im_number num = im_number_none();
    if (!len || !im_number_read(s,len,&nb->format,&num) || num.none) return lo;
    return clamp_int(im_number_to_int_rounded(num,lo),lo,hi);
}

static int committed_field(const im_number_box *nb, int idx, int max_m) {
    int hi = idx == 0 ? 40 : idx == 1 ? 24 : max_m;
    int lo = FIELD_MIN[idx];
    if (nb->value.none) return lo;
    return clamp_int(im_number_to_int_rounded(nb->value,lo),lo,hi);
}

static void sync_text_cache(View *v) {
    for (int i = 0; i < FIELDS; i++) {
        const im_edit *e = &v->custom_boxes[i].text.edit;
        size_t n = e->len < sizeof v->custom_text[i]-1 ? e->len : sizeof v->custom_text[i]-1;
        if (n) memcpy(v->custom_text[i],e->text,n);
        v->custom_text[i][n] = 0;
    }
}

static void sync_mines_from_dims(View *v, uint32_t now_ms) {
    int w = committed_field(&v->custom_boxes[0],0,0);
    int h = committed_field(&v->custom_boxes[1],1,0);
    int max_m = max_mines(w,h);
    set_range_text(v,w,h);
    int target = clamp_int(v->custom_mines_wanted,5,max_m);
    bool prev = v->custom_syncing;
    v->custom_syncing = true;
    im_number_box_set_limits(&v->custom_boxes[2],im_number_make(5,0),im_number_make(max_m,0),now_ms);
    im_number_box_set_value(&v->custom_boxes[2],im_number_make(target,0),now_ms);
    v->custom_syncing = prev;
}

static void on_dim_text(im_text_box *tb, void *ctx) {
    (void)tb;
    View *v = ctx;
    if (!v->custom_ready || v->custom_syncing) return;
    /* Update only the dynamic Mines range caption while typing Width or Height.
       Never clamp the Mines box until the dimension itself is committed. */
    int w = parse_live_dim(&v->custom_boxes[0],8,40);
    int h = parse_live_dim(&v->custom_boxes[1],8,24);
    set_range_text(v,w,h);
    sync_text_cache(v);
}

static void on_mines_text(im_text_box *tb, void *ctx) {
    (void)tb;
    View *v = ctx;
    if (!v->custom_ready) return;
    if (!v->custom_syncing) v->custom_mines_edited = true;
    sync_text_cache(v);
}

static void commit_mines(View *v, uint32_t now_ms) {
    im_number_box *nb = &v->custom_boxes[2];
    im_number_box_validate(nb,now_ms);
    if (v->custom_mines_edited) {
        int w = committed_field(&v->custom_boxes[0],0,0);
        int h = committed_field(&v->custom_boxes[1],1,0);
        v->custom_mines_wanted = committed_field(nb,2,max_mines(w,h));
        v->custom_mines_edited = false;
    }
}

static void on_field_value(im_number_box *nb, im_number from, void *ctx) {
    (void)from;
    View *v = ctx;
    if (!v->custom_ready || v->custom_syncing) return;
    int idx = (int)(nb-v->custom_boxes);
    uint32_t now_ms = (uint32_t)v->now;
    v->custom_syncing = true;
    if (idx < 2) {
        int val = committed_field(nb,idx,0);
        im_number_box_set_value(nb,im_number_make(val,0),now_ms);
        v->custom_syncing = false;
        sync_mines_from_dims(v,now_ms);
    } else {
        int w = committed_field(&v->custom_boxes[0],0,0);
        int h = committed_field(&v->custom_boxes[1],1,0);
        int max_m = max_mines(w,h);
        int val = committed_field(nb,2,max_m);
        v->custom_mines_wanted = val;
        v->custom_mines_edited = false;
        im_number_box_set_value(nb,im_number_make(val,0),now_ms);
        v->custom_syncing = false;
    }
    sync_text_cache(v);
}

static Level remembered(const View *v) {
    if (v->game.custom.width) return v->game.custom;
    if (v->game.level == CUSTOM) {
        Setup s = game_setup(v);
        return board_custom(s.size.width,s.size.height,s.size.mines);
    }
    return DEFAULT_CUSTOM;
}

static bool init_one_box(View *v, int i, int value, int lo, int hi) {
    im_number_box *nb = &v->custom_boxes[i];
    uint32_t now_ms = (uint32_t)v->now;
    if (!im_number_box_init(nb,im_host_allocator(&v->host),&v->host,&v->style.palette)) return false;
    im_text_box_set_font(&nb->text,face_for(&v->faces,400),PX(14));
    im_number_box_set_buttons(nb,IM_NUMBER_BUTTONS_HIDDEN,now_ms);
    im_number_box_set_rules(nb,false,false,false,now_ms);
    im_number_box_set_steps(nb,im_number_make(1,0),im_number_make(10,0));
    im_number_box_set_look(nb,&(im_number_look){.whole_digits=1,.step=im_number_make(1,0)},now_ms);
    im_number_box_set_name(nb,FIELD_NAMES[i]);
    im_number_box_set_reduced_motion(nb,true,now_ms);
    im_number_box_set_limits(nb,im_number_make(lo,0),im_number_make(hi,0),now_ms);
    if (!im_number_box_set_value(nb,im_number_make(value,0),now_ms) || nb->unwritten) return false;
    nb->on_value = on_field_value;
    nb->ctx = v;
    nb->text.on_text = i < 2 ? on_dim_text : on_mines_text;
    nb->text.ctx = v;
    return true;
}

void custom_close(View *v) {
    if (!v->custom_ready) return;
    for (int i = 0; i < FIELDS; i++) im_number_box_destroy(&v->custom_boxes[i]);
    v->custom_ready = false;
    v->custom_syncing = false;
    v->custom_mines_edited = false;
    v->custom_palette_set = false;
    v->custom_captured = -1;
    v->custom_swallow_enter = false;
}

bool custom_open_at(View *v, int initial_field, const Level *prefill) {
    custom_close(v);
    Level start = prefill ? board_custom(prefill->width,prefill->height,prefill->mines) : remembered(v);
    int max_m = max_mines(start.width,start.height);
    int vals[FIELDS] = {start.width,start.height,clamp_int(start.mines,5,max_m)};
    int highs[FIELDS] = {40,24,max_m};
    v->custom_syncing = true;
    for (int i = 0; i < FIELDS; i++) {
        if (!init_one_box(v,i,vals[i],FIELD_MIN[i],highs[i])) {
            for (int j = 0; j <= i; j++) im_number_box_destroy(&v->custom_boxes[j]);
            v->custom_syncing = false;
            return false;
        }
    }
    v->custom_ready = true;
    v->custom_syncing = false;
    v->custom_mines_edited = false;
    v->custom_palette = v->style.palette;
    v->custom_reduced_motion = true;
    v->custom_palette_set = true;
    v->custom_captured = -1;
    v->custom_swallow_enter = false;
    v->custom_mines_wanted = vals[2];
    set_range_text(v,vals[0],vals[1]);
    sync_text_cache(v);
    custom_focus_field(v,clamp_int(initial_field,0,FIELDS-1));
    return true;
}

static void focus_field(View *v, int field, bool select_all) {
    if (!v->custom_ready) return;
    uint32_t now_ms = (uint32_t)v->now;
    for (int i = 0; i < FIELDS; i++) {
        if (i != field && v->custom_boxes[i].text.focused) {
            if (i == 2) commit_mines(v,now_ms);
            im_number_box_set_focus(&v->custom_boxes[i],false,now_ms);
        }
    }
    if (field >= 0 && field < FIELDS) {
        v->inside.focus = (Control)(CUSTOM_WIDTH+field);
        im_number_box_set_focus(&v->custom_boxes[field],true,now_ms);
        if (select_all) im_text_box_select(&v->custom_boxes[field].text,0,v->custom_boxes[field].text.edit.len);
    } else {
        v->inside.focus = NO_CONTROL;
    }
    sync_text_cache(v);
}

void custom_focus_field(View *v, int field) {
    focus_field(v,field,true);
}

void custom_blur(View *v) {
    custom_focus_field(v,-1);
}

static bool palette_same(const im_palette *a, const im_palette *b) {
    return a->theme == b->theme && memcmp(a->slot,b->slot,sizeof a->slot) == 0;
}

void custom_sync_style(View *v, bool reduced_motion) {
    if (!v->custom_ready) return;
    bool pal_changed = !v->custom_palette_set || !palette_same(&v->custom_palette,&v->style.palette);
    bool red_changed = !v->custom_palette_set || v->custom_reduced_motion != reduced_motion;
    if (!pal_changed && !red_changed) return;
    uint32_t now_ms = (uint32_t)v->now;
    for (int i = 0; i < FIELDS; i++) {
        if (pal_changed) im_number_box_set_palette(&v->custom_boxes[i],&v->style.palette,now_ms);
        if (red_changed) im_number_box_set_reduced_motion(&v->custom_boxes[i],reduced_motion,now_ms);
    }
    v->custom_palette = v->style.palette;
    v->custom_reduced_motion = reduced_motion;
    v->custom_palette_set = true;
}

static const Element *field_element(const View *v, Control id) {
    for (int i = v->text_first; i < v->text_end; i++)
        if (v->items[i].control == id) return &v->items[i];
    return NULL;
}

/* Convert 16.16 device pixels back to 16.16 DIPs using 64-bit intermediate rounding. */
static im_fixed to_dip(im_fixed dev_px, im_fixed scale) {
    int64_t num = (int64_t)dev_px*IM_ONE;
    int64_t half = scale/2;
    return (im_fixed)((num >= 0 ? num+half : num-half)/scale);
}

im_fixed custom_layout(View *v, im_fixed x, im_fixed width) {
    im_fixed y = 0;
    for (int i = 0; i < FIELDS; i++) {
        Control id = (Control)(CUSTOM_WIDTH+i);
        const char *caption_text = i == 2 ? v->custom_range : FIELD_CAPTIONS[i];
        Element *card = view_box(v,"card",x,y,width,0,MS_TextFillColorPrimary);
        card->radius = 4;
        card->fill = MS_CardBackgroundFillColorDefault;
        Element *title = view_text(v,FIELD_NAMES[i],x+PX(CARD_SIDE),0,19,14,400,MS_TextFillColorPrimary);
        Element *caption = view_text(v,caption_text,x+PX(CARD_SIDE),0,16,12,400,MS_TextFillColorSecondary);
        Element *field = view_box(v,FIELD_NAMES[i],x+width-PX(CARD_SIDE+BOX_W),0,PX(BOX_W),PX(BOX_H),MS_TextFillColorPrimary);
        field->control = id;
        field->radius = 4;
        field->size = 14;
        field->weight = 400;
        field->fill = MS_ControlFillColorDefault;
        caption->width = field->x-PX(CARD_TEXT_GAP)-caption->x;
        caption->height = PX(16*view_flow(v,caption,0,NULL,0));
        if (title->width > caption->width) title->width = caption->width;
        im_fixed head = PX(20*view_flow(v,title,0,NULL,0)), words = head+caption->height;
        title->height = head-IM_ONE;
        card->height = words+PX(16) > PX(MIN_CARD) ? words+PX(16) : PX(MIN_CARD);
        title->y = y+(card->height-words)/2;
        caption->y = title->y+head;
        field->y = y+(card->height-field->height)/2;
        y += card->height+PX(CARD_GAP);
    }
    if (v->custom_ready) sync_text_cache(v);
    return y;
}

void custom_place_boxes(View *v) {
    if (!v->custom_ready) return;
    uint32_t now_ms = (uint32_t)v->now;
    im_fixed scale = v->scale > 0 ? v->scale : IM_ONE;
    for (int i = 0; i < FIELDS; i++) {
        const Element *e = field_element(v,(Control)(CUSTOM_WIDTH+i));
        if (!e) continue;
        im_rect bounds = {e->x,e->y-PX(32),e->x+e->width,e->y+e->height-PX(32)};
        im_number_box_layout(&v->custom_boxes[i],bounds,scale,now_ms);
    }
    sync_text_cache(v);
}

void custom_draw(View *v, im_surface *s, int title) {
    const uint32_t *colour = v->style.colour;
    im_fixed scale = s->scale > 0 ? s->scale : IM_ONE;
    for (int i = v->text_first; i < v->text_end; i++) {
        const Element *e = &v->items[i];
        im_rect r = view_snapped(v,e,scale,title);
        im_fixed a = e->radius*scale;
        im_radii radii = {a,a,a,a};
        if (e->control >= CUSTOM_WIDTH && e->control <= CUSTOM_MINES) {
            if (!v->custom_ready) continue;
            int idx = e->control-CUSTOM_WIDTH;
            im_number_box *nb = &v->custom_boxes[idx];
            im_rect saved_bounds = nb->text.bounds;
            im_fixed saved_scale = nb->scale;
            im_rect local = {to_dip(r.left,scale),to_dip(r.top,scale),to_dip(r.right,scale),to_dip(r.bottom,scale)};
            im_number_box_layout(nb,local,scale,(uint32_t)v->now);
            im_number_box_draw(nb,s,(uint32_t)v->now);
            if (nb->text.focused && s->palette.theme != IM_CONTRAST) {
                im_fixed h = 2*scale;
                im_rect line = {r.left,r.bottom-h,r.right,r.bottom};
                im_fill_argb(s,line,(im_radii){0,0,a,a},colour[MS_cyan]);
            } else if (!nb->text.focused && s->palette.theme == IM_DARK) {
                im_stroke_argb(s,r,radii,scale,colour[MS_ControlStrokeColorDefault]);
                im_rect line = {r.left+a,r.bottom-scale,r.right-a,r.bottom};
                im_fill_argb(s,line,(im_radii){0},colour[MS_ControlStrongStrokeColorDefault]);
            }
            if (v->keyboard && !v->menu.open && e->control == v->focus) {
                im_fixed outer = a+3*scale;
                im_stroke_argb(s,im_inset(r,-3*scale),(im_radii){outer,outer,outer,outer},2*scale,colour[MS_TextFillColorPrimary]);
            }
            im_number_box_layout(nb,saved_bounds,saved_scale,(uint32_t)v->now);
            continue;
        }
        if (e->size) {
            view_flow(v,e,0,s,title);
            continue;
        }
        im_fill_argb(s,r,radii,colour[e->fill]);
        if (e->fill == MS_CardBackgroundFillColorDefault)
            im_stroke_argb(s,r,radii,scale,colour[MS_CardStrokeColorDefault]);
    }
}

static int box_at(const View *v, const im_input_event *event) {
    im_fixed scale = v->scale > 0 ? v->scale : IM_ONE;
    int64_t x = (int64_t)event->dev_x*IM_ONE/scale;
    int64_t y = (int64_t)event->dev_y*IM_ONE/scale;
    const im_rect *part = &v->dialog.layout.content;
    if (x < part->left || x >= part->right || y < part->top || y >= part->bottom) return -1;
    for (int i = 0; i < FIELDS; i++) {
        const Element *e = field_element(v,(Control)(CUSTOM_WIDTH+i));
        if (!e) continue;
        im_fixed left = e->x, top = e->y-PX(32);
        if (x >= left && x < left+e->width && y >= top && y < top+e->height) return i;
    }
    return -1;
}

static void reveal_field(View *v, int field) {
    if (field < 0 || field >= FIELDS) return;
    im_content_dialog *d = &v->dialog;
    const im_rect *part = &d->layout.content;
    const Element *e = field_element(v,(Control)(CUSTOM_WIDTH+field));
    if (!e) return;
    const Element *card = e-3;
    im_fixed room = part->bottom-part->top, top = card->y-PX(32), bottom = top+card->height;
    if (bottom-top > room) {
        top = e->y-PX(32+4);
        bottom = top+e->height+PX(8);
    }
    if (top < part->top) d->offset -= part->top-top;
    else if (bottom > part->bottom) d->offset += bottom-part->bottom;
    if (d->offset < 0) d->offset = 0;
    if (d->offset > d->layout.limit) d->offset = d->layout.limit;
}

static int focused_index(const View *v) {
    if (v->inside.focus >= CUSTOM_WIDTH && v->inside.focus <= CUSTOM_MINES)
        return v->inside.focus-CUSTOM_WIDTH;
    return -1;
}

void custom_reveal_focused(View *v) {
    reveal_field(v,focused_index(v));
}

static bool step_key(int key) {
    return key == UP || key == DOWN || key == PAGE_UP || key == PAGE_DOWN;
}

static bool edit_key(int key, uint32_t mods) {
    if (key == LEFT || key == RIGHT || key == HOME || key == END || key == BACKSPACE || key == DEL || key == INS) return true;
    if (mods & IM_INPUT_MOD_CTRL)
        return key == 'A' || key == 'C' || key == 'V' || key == 'X' || key == 'Z' || key == 'Y';
    return false;
}

bool custom_input(View *v, const im_input_event *event, bool *start_now, bool *repaint) {
    *start_now = false;
    *repaint = false;
    if (!v->custom_ready) return false;
    uint32_t now_ms = (uint32_t)v->now;
    im_fixed scale = v->scale > 0 ? v->scale : IM_ONE;
    if (event->kind == IM_INPUT_NUMBER_FORMAT_CHANGED || event->kind == IM_INPUT_CLIPBOARD_CHANGED) {
        for (int i = 0; i < FIELDS; i++) {
            bool r = false;
            im_number_box_on_event(&v->custom_boxes[i],event,v->custom_boxes[i].text.bounds,scale,NULL,now_ms,&r);
            *repaint = *repaint || r;
        }
        sync_text_cache(v);
        return false;
    }
    if (event->kind == IM_INPUT_FOCUS_LOST) {
        if (v->custom_captured >= 0) {
            im_number_box *nb = &v->custom_boxes[v->custom_captured];
            im_input_event cancel = {.kind=IM_INPUT_POINTER_CANCEL,.device=v->custom_pointer_device,.pointer_id=v->custom_pointer_id};
            bool r = false;
            im_number_box_on_event(nb,&cancel,nb->text.bounds,scale,NULL,now_ms,&r);
            *repaint = r;
            v->custom_captured = -1;
        }
        /* Return false so dialog_event forwards focus loss to im_content_dialog_input,
           clearing held dialog buttons while keeping unfinished text and focus. */
        return false;
    }
    bool is_pointer = event->kind == IM_INPUT_POINTER_MOVE || event->kind == IM_INPUT_POINTER_UP ||
                      event->kind == IM_INPUT_POINTER_CANCEL || event->kind == IM_INPUT_POINTER_DOWN ||
                      event->kind == IM_INPUT_SECONDARY_DOWN || event->kind == IM_INPUT_SECONDARY_UP;
    if (v->custom_captured < 0 && v->dialog.captured && is_pointer)
        return false;
    if (v->custom_captured >= 0 && is_pointer) {
        if (event->pointer_id != v->custom_pointer_id || event->device != v->custom_pointer_device)
            return true;
        im_number_box *nb = &v->custom_boxes[v->custom_captured];
        bool r = false;
        im_number_box_on_event(nb,event,nb->text.bounds,scale,NULL,now_ms,&r);
        *repaint = r;
        sync_text_cache(v);
        if (event->kind == IM_INPUT_POINTER_UP || event->kind == IM_INPUT_POINTER_CANCEL)
            v->custom_captured = -1;
        return true;
    }
    if (event->kind == IM_INPUT_KEY_DOWN && event->key == TAB && !(event->mods & IM_INPUT_MOD_CTRL)) {
        int cur = focused_index(v);
        int slot = cur >= 0 ? cur : (v->dialog.focus == IM_DIALOG_PRIMARY ? 3 : 4);
        slot = (slot+(event->mods & IM_INPUT_MOD_SHIFT ? 4 : 1))%5;
        v->dialog.space_pressed = false;
        if (slot < 3) {
            custom_focus_field(v,slot);
            reveal_field(v,slot);
        } else {
            custom_focus_field(v,-1);
            v->dialog.focus = slot == 3 ? IM_DIALOG_PRIMARY : IM_DIALOG_CLOSE;
        }
        *repaint = true;
        return true;
    }
    if (event->kind == IM_INPUT_KEY_DOWN && event->key == ESCAPE) {
        v->custom_swallow_enter = false;
        return false;
    }
    int cur = focused_index(v);
    if (cur >= 0 && (event->kind == IM_INPUT_KEY_DOWN || event->kind == IM_INPUT_KEY_UP) && event->key == SPACE) {
        v->dialog.space_pressed = false;
        return true;
    }
    if (cur >= 0 && event->kind == IM_INPUT_KEY_DOWN && event->key == ENTER) {
        im_number_box *nb = &v->custom_boxes[cur];
        char before[24];
        write_text(before,sizeof before,nb->text.edit.text);
        if (cur == 2) commit_mines(v,now_ms);
        else im_number_box_validate(nb,now_ms);
        sync_text_cache(v);
        if (!im_equal(before,v->custom_text[cur])) {
            v->custom_swallow_enter = true;
            *repaint = true;
            return true;
        }
        *start_now = true;
        *repaint = true;
        return true;
    }
    if (event->kind == IM_INPUT_KEY_UP && event->key == ENTER && v->custom_swallow_enter) {
        v->custom_swallow_enter = false;
        return true;
    }
    if (cur >= 0 && (event->kind == IM_INPUT_TEXT ||
        ((event->kind == IM_INPUT_KEY_DOWN || event->kind == IM_INPUT_KEY_UP) &&
         (step_key(event->key) || edit_key(event->key,event->mods))))) {
        im_number_box *nb = &v->custom_boxes[cur];
        bool r = false;
        im_number_box_on_event(nb,event,nb->text.bounds,scale,NULL,now_ms,&r);
        *repaint = r;
        sync_text_cache(v);
        return true;
    }
    if (event->kind == IM_INPUT_POINTER_WHEEL && cur >= 0 && box_at(v,event) == cur) {
        im_number_box *nb = &v->custom_boxes[cur];
        bool r = false;
        im_number_box_on_event(nb,event,nb->text.bounds,scale,NULL,now_ms,&r);
        *repaint = r;
        sync_text_cache(v);
        return true;
    }
    if (event->kind == IM_INPUT_POINTER_DOWN) {
        int hit = box_at(v,event);
        if (hit >= 0) {
            focus_field(v,hit,false);
            v->custom_captured = hit;
            v->custom_pointer_id = event->pointer_id;
            v->custom_pointer_device = event->device;
            im_number_box *nb = &v->custom_boxes[hit];
            bool r = false;
            im_number_box_on_event(nb,event,nb->text.bounds,scale,NULL,now_ms,&r);
            *repaint = true;
            sync_text_cache(v);
            return true;
        }
        if (cur >= 0) {
            if (cur == 2) commit_mines(v,now_ms);
            im_number_box_set_focus(&v->custom_boxes[cur],false,now_ms);
            v->inside.focus = NO_CONTROL;
            *repaint = true;
            sync_text_cache(v);
        }
        return false;
    }
    if (event->kind == IM_INPUT_POINTER_MOVE) {
        int hit = box_at(v,event);
        bool did = false;
        for (int i = 0; i < FIELDS; i++)
            did = im_number_box_set_hover(&v->custom_boxes[i],i == hit,now_ms) || did;
        *repaint = did;
        return false;
    }
    if (event->kind == IM_INPUT_POINTER_LEAVE) {
        bool did = false;
        for (int i = 0; i < FIELDS; i++)
            did = im_number_box_set_hover(&v->custom_boxes[i],false,now_ms) || did;
        *repaint = did;
        return false;
    }
    return false;
}

bool custom_step(View *v) {
    if (!v->custom_ready) return false;
    bool dirty = false;
    for (int i = 0; i < FIELDS; i++)
        dirty = im_number_box_step(&v->custom_boxes[i],(uint32_t)v->now) || dirty;
    sync_text_cache(v);
    return dirty;
}

uint32_t custom_next_delay(const View *v) {
    if (!v->custom_ready) return 0;
    uint32_t best = 0;
    for (int i = 0; i < FIELDS; i++) {
        uint32_t ms = 0;
        if (im_number_box_next_delay_ms(&v->custom_boxes[i],(uint32_t)v->now,&ms) && ms && (!best || ms < best))
            best = ms;
    }
    return best;
}

const char *custom_field_text(const View *v, Control id) {
    if (id < CUSTOM_WIDTH || id > CUSTOM_MINES) return "";
    return v->custom_text[id-CUSTOM_WIDTH];
}

static uint64_t mix(uint64_t h, uint64_t v) {
    return (h^v)*1099511628211u;
}

uint64_t custom_field_mark(const View *v, Control id) {
    if (!v->custom_ready || id < CUSTOM_WIDTH || id > CUSTOM_MINES) return 0;
    const im_number_box *nb = &v->custom_boxes[id-CUSTOM_WIDTH];
    const im_text_box *tb = &nb->text;
    uint64_t h = 14695981039346656037u;
    for (uint32_t i = 0; i < tb->edit.len; i++) h = mix(h,(uint8_t)tb->edit.text[i]);
    h = mix(h,tb->edit.len);
    h = mix(h,tb->edit.anchor);
    h = mix(h,tb->edit.active);
    h = mix(h,(uint64_t)tb->focused);
    h = mix(h,(uint64_t)tb->pointer_over);
    h = mix(h,(uint64_t)tb->blink.visible);
    h = mix(h,(uint64_t)tb->composed_len);
    h = mix(h,(uint64_t)tb->view.scroller.axis[0].offset);
    return h;
}

Setup custom_commit(View *v) {
    Setup next = game_setup(v);
    if (!v->custom_ready) return next;
    uint32_t now_ms = (uint32_t)v->now;
    commit_mines(v,now_ms);
    im_number_box_validate(&v->custom_boxes[0],now_ms);
    im_number_box_validate(&v->custom_boxes[1],now_ms);
    sync_mines_from_dims(v,now_ms);
    im_number_box_validate(&v->custom_boxes[2],now_ms);
    int w = committed_field(&v->custom_boxes[0],0,0);
    int h = committed_field(&v->custom_boxes[1],1,0);
    int m = committed_field(&v->custom_boxes[2],2,max_mines(w,h));
    next.size = board_custom(w,h,m);
    next.level = CUSTOM;
    return next;
}

void offer_close(View *v) {
    if (!v->offer_open) return;
    bool was_error = v->custom_error;
    game_decline(&v->offer);
    memset(v->tile_hint,0,sizeof v->tile_hint);
    v->offer_open = false;
    v->custom_error = false;
    v->offer_asked = 0;
    v->offer_text[0] = v->offer_action[0] = 0;
    v->message = 0;
    if (v->focus == OFFER_PLAY || v->focus == OFFER_CHANGE || v->focus == CUSTOM_RETRY || (was_error && v->focus == CLOSE_HINT))
        v->focus = v->offer_back ? v->offer_back : GRID;
    view_layout(v);
}

void offer_show(View *v, int asked, bool has_offer) {
    hint_close(v);
    v->custom_error = false;
    v->offer_open = true;
    v->offer_asked = asked;
    v->offer_back = GRID;
    char *p = v->offer_text;
    memcpy(p,"No board with ",14);
    p = write_uint(p+14,asked);
    memcpy(p," mines can be solved here without a guess.",43);
    if (has_offer && v->offer.owner == &v->game) {
        if (v->offer.layout.first >= 0 && v->offer.layout.first < v->game.board.count)
            v->tile_hint[v->offer.layout.first] = TILE_CLUE;
        char *a = v->offer_action;
        memcpy(a,"Play with ",10);
        write_uint(a+10,v->offer.layout.size.mines);
        v->focus = OFFER_PLAY;
    } else {
        v->offer_action[0] = 0;
        v->focus = OFFER_CHANGE;
    }
    view_layout(v);
}

void custom_fail_show(View *v) {
    hint_close(v);
    offer_close(v);
    v->custom_error = true;
    v->offer_open = true;
    v->offer_back = LEVEL;
    write_text(v->offer_text,sizeof v->offer_text,"Could not open Custom board. Free some memory and try again.");
    write_text(v->offer_action,sizeof v->offer_action,"Retry");
    v->focus = CUSTOM_RETRY;
    view_layout(v);
}

void offer_layout(View *v) {
    im_fixed y = v->wrap_box.bottom > v->wrap_box.top ? v->wrap_box.bottom+PX(10) : PX(BOARD_TOP+10)+v->board_height;
    Element *card = view_button(v,NO_CONTROL,"msg",PX(14),PX(v->width-28),false);
    card->y = y;
    card->fill = MS_CardBackgroundFillColorDefault;
    v->body = v->offer_text;
    v->indent = 0;
    Element *body = view_text(v,v->offer_text,PX(28),y+PX(12),20,14,600,MS_TextFillColorPrimary);
    Element span_all = *body;
    span_all.name = v->offer_text;
    im_fixed text_w = view_label(v,&span_all,NULL,0);
    Element btn_tmp = *body;
    btn_tmp.weight = 400;
    btn_tmp.name = v->custom_error ? "Close" : "Change";
    im_fixed secondary_w = view_label(v,&btn_tmp,NULL,0)+PX(24);
    im_fixed primary_w = 0;
    if (v->offer_action[0]) {
        btn_tmp.weight = 600;
        btn_tmp.name = v->offer_action;
        primary_w = view_label(v,&btn_tmp,NULL,0)+PX(24);
    }
    im_fixed buttons_w = secondary_w+(primary_w ? primary_w+PX(8) : 0);
    im_fixed card_inner = PX(v->width-56);
    bool one_row = text_w+PX(16)+buttons_w <= card_inner;
    im_fixed by;
    if (one_row) {
        v->line_count = 1;
        size_t len = 0;
        while (v->offer_text[len]) len++;
        if (len >= sizeof v->lines[0]) v->failed = true;
        else {
            memcpy(v->lines[0],v->offer_text,len+1);
        }
        body->width = text_w;
        body->height = PX(20);
        card->height = PX(56);
        v->message = 66;
        body->y = y+(card->height-body->height)/2;
        by = y+(card->height-PX(32))/2;
    } else {
        body->width = card_inner;
        v->line_count = 1;
        const char *p = v->offer_text;
        while (*p) {
            char *line = v->lines[v->line_count-1];
            const char *start = p;
            for (;;) {
                const char *end = p;
                while (*end && *end != ' ') end++;
                size_t len = (size_t)(end-start);
                if (len >= sizeof v->lines[0]) { v->failed = true; break; }
                memcpy(line,start,len);
                line[len] = 0;
                Element span = *body;
                span.name = line;
                if (view_label(v,&span,NULL,0) > body->width && p != start) {
                    line[p-start-1] = 0;
                    if (v->line_count == 3) { v->failed = true; break; }
                    v->line_count++;
                    break;
                }
                if (!*end) { p = end; break; }
                p = end+1;
            }
        }
        body->height = PX(20*v->line_count);
        v->message = 74+20*v->line_count;
        card->height = PX(v->message-10);
        by = y+card->height-PX(44);
    }
    im_fixed right = PX(v->width-28);
    int first = v->count;
    if (v->offer_action[0]) {
        Control primary = v->custom_error ? CUSTOM_RETRY : OFFER_PLAY;
        right = view_action(v,primary,v->offer_action,right,by)->x-PX(8);
    }
    view_action(v,v->custom_error ? CLOSE_HINT : OFFER_CHANGE,v->custom_error ? "Close" : "Change",right,by);
    if (!v->failed && v->offer_action[0]) {
        Element last = v->items[v->count-1];
        v->items[v->count-1] = v->items[first];
        v->items[first] = last;
    }
}

void offer_act(View *v, Control id) {
    if (id == CLOSE_HINT && v->custom_error) {
        offer_close(v);
        return;
    }
    if (id == CUSTOM_RETRY) {
        offer_close(v);
        dialog_open_custom(v,0,NULL);
        return;
    }
    if (id == OFFER_CHANGE) {
        const Board *b = &v->game.board;
        Level attempted = board_custom(b->width,b->count/b->width,v->offer_asked);
        if (dialog_open_custom(v,2,&attempted)) offer_close(v);
        return;
    }
    if (id != OFFER_PLAY) return;
    if (v->offer.owner != &v->game) {
        offer_close(v);
        return;
    }
    int16_t first = (int16_t)v->offer.layout.first;
    int safe = v->game.board.safe;
    int mines = v->offer.layout.size.mines;
    if (!game_accept(&v->game,&v->maker,&v->offer,v->now)) {
        offer_close(v);
        return;
    }
    v->now = (uint64_t)v->clock_ns()/1000000;
    if (v->game.board.state == PLAYING) v->game.board.resumed = v->now;
    v->game.custom = board_custom(v->game.board.width,v->game.board.count/v->game.board.width,mines);
    offer_close(v);
    play_moved(v,&first,1,safe);
}
