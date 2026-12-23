#include "window.h"
#include "controls/toggle.h"

enum { TAB = 9, ENTER = 13, ESCAPE = 27, SPACE = 32, DOWN = 40, COUNT = 5, GAP = 12, SIDE = 14, REACH = 44, SLIDE = 8,
       TRACK = IM_TOGGLE_TRACK_WIDTH_DIP, HIGH = IM_TOGGLE_TRACK_HEIGHT_DIP };

/* The switches have the measures of the SDK's and are drawn and pressed here.
   The page has them in cyan with a knob of its own, which the SDK draws in the
   accent of Windows. In a dialog that scrolls, Enter turns them too, a finger
   has more room than the track, and one that slides away turns none. */

static const struct { const char *title, *caption; } cards[COUNT] = {
    {"App theme","Follows Windows unless you choose one"},
    {"Question marks","Right click goes flag, question mark, empty"},
    {"Show the timer","It still counts for statistics"},
    {"Sounds","Opening, flagging and the end of a game"},
    {"Animations","Tiles open in a wave"}
};
const char *const theme_names[] = {"Use system setting","Light","Dark"};

static uint8_t *switched(View *v, Control id) {
    Settings *s = &v->game.settings;
    return id == QUESTIONS ? &s->questions : id == TIMER ? &s->timer : id == SOUNDS ? &s->sounds : &s->animations;
}

/* The knob of a switch. It grows under the pointer, and a press draws it out
   to the middle. */
static void knob_layout(View *v, const Element *e) {
    bool on = e->fill == MS_cyan;
    int high = e->state == IM_REST ? 12 : 14, wide = e->state == IM_PRESSED ? 17 : high;
    int left = e->state == IM_PRESSED ? 3 : (HIGH-wide)/2;
    if (on) left = TRACK-left-wide;
    Element *knob = view_box(v,"knob",e->x+PX(left),e->y+PX((HIGH-high)/2),PX(wide),PX(high),MS_TextFillColorPrimary);
    knob->radius = high/2;
    knob->fill = on ? MS_toggleKnob : MS_TextFillColorSecondary;
}

/* The cards from the height 0 down. The words wrap beside the control, and
   the card grows by them. Returns how high all are. */
im_fixed settings_layout(View *v, im_fixed x, im_fixed width) {
    im_fixed y = 0;
    for (int i = 0; i < COUNT; i++) {
        Control id = (Control)(THEME+i);
        const char *choice = theme_names[v->game.settings.theme];
        Element *card = view_box(v,"card",x,y,width,0,MS_TextFillColorPrimary);
        card->radius = 4;
        card->fill = MS_CardBackgroundFillColorDefault;
        Element *title = view_text(v,cards[i].title,x+PX(SIDE),0,19,14,400,MS_TextFillColorPrimary);
        Element *caption = view_text(v,cards[i].caption,x+PX(SIDE),0,16,12,400,MS_TextFillColorSecondary);
        Element *e = view_box(v,i ? cards[i].title : "btn",0,0,PX(TRACK),PX(i ? HIGH : 32),MS_TextFillColorPrimary);
        e->control = id;
        e->radius = i ? HIGH/2 : 4;
        e->state = v->pressed == id ? IM_PRESSED : v->hover == id ? IM_HOVER : IM_REST;
        e->fill = !i ? MS_ControlFillColorDefault : *switched(v,id) ? MS_cyan : MS_ControlAltFillColorSecondary;
        Element *label = i ? NULL : view_text(v,choice,0,0,20,14,400,MS_TextFillColorPrimary);
        if (label) e->width = label->width+PX(46);
        e->x = x+width-PX(SIDE)-e->width;
        caption->width = e->x-PX(GAP)-caption->x;
        caption->height = PX(16*view_flow(v,caption,0,NULL,0));
        if (title->width > caption->width) title->width = caption->width;
        im_fixed head = PX(20*view_flow(v,title,0,NULL,0)), words = head+caption->height;
        title->height = head-IM_ONE;
        card->height = words+PX(16) > PX(56) ? words+PX(16) : PX(56);
        title->y = y+(card->height-words)/2;
        caption->y = title->y+head;
        e->y = y+(card->height-e->height)/2;
        if (label) {
            label->x = e->x+PX(12);
            label->y = e->y+PX(6);
            view_symbol(v,IM_ICON_CHEVRON_DOWN_SMALL,e->x+e->width-PX(26),e->y+PX(9),14,MS_TextFillColorPrimary)->faint = true;
        }
        if (i) knob_layout(v,e);
        y += card->height+PX(4);
    }
    return y;
}

void settings_draw(View *v, im_surface *s, int title) {
    const uint32_t *colour = v->style.colour;
    im_fixed scale = s->scale;
    for (int i = v->text_first; i < v->text_end; i++) {
        const Element *e = &v->items[i];
        im_rect r = view_snapped(v,e,scale,title);
        im_fixed a = e->radius*scale;
        im_radii radii = {a,a,a,a};
        if (e->icon) {
            if (!view_draw_symbol(v,s,e,r)) v->failed = true;
        } else if (e->size) view_flow(v,e,0,s,title);
        else if (e->control == THEME) {
            view_button_draw(v,s,r,radii,e->state);
        } else {
            im_fill_argb(s,r,radii,colour[e->fill]);
            if (e->fill == MS_CardBackgroundFillColorDefault) im_stroke_argb(s,r,radii,scale,colour[MS_CardStrokeColorDefault]);
            else if (e->fill == MS_ControlAltFillColorSecondary)
                im_stroke_argb(s,r,radii,scale,colour[MS_ControlStrongStrokeColorDefault]);
        }
        if (!e->control || !v->keyboard || v->menu.open || e->control != v->focus) continue;
        a += 3*scale;
        im_stroke_argb(s,im_inset(r,-3*scale),(im_radii){a,a,a,a},2*scale,colour[MS_TextFillColorPrimary]);
    }
}

static const Element *element(const View *v, Control id) {
    int i = v->text_first;
    while (v->items[i].control != id) i++;
    return &v->items[i];
}

/* The control at this place of the part that shows the cards. A finger has
   at least 44 by 44 around the middle of each. */
static Control at(const View *v, const im_input_event *event) {
    int64_t x = (int64_t)event->dev_x*IM_ONE/v->scale, y = (int64_t)event->dev_y*IM_ONE/v->scale;
    const im_rect *part = &v->dialog.layout.content;
    if (x < part->left || x >= part->right || y < part->top || y >= part->bottom) return NO_CONTROL;
    for (int i = 0; i < COUNT; i++) {
        const Element *e = element(v,(Control)(THEME+i));
        im_fixed w = e->width, h = e->height;
        if (event->device == IM_DEVICE_TOUCH) {
            if (w < PX(REACH)) w = PX(REACH);
            if (h < PX(REACH)) h = PX(REACH);
        }
        im_fixed left = e->x-(w-e->width)/2, top = e->y-PX(32)-(h-e->height)/2;
        if (x >= left && x < left+w && y >= top && y < top+h) return e->control;
    }
    return NO_CONTROL;
}

/* Bring the card of the focus into view, or its control where the card is too high. */
static void reveal(View *v) {
    if (!v->inside.focus) return;
    im_content_dialog *d = &v->dialog;
    const im_rect *part = &d->layout.content;
    const Element *e = element(v,v->inside.focus), *card = e-3;
    im_fixed room = part->bottom-part->top, top = card->y-PX(32), bottom = top+card->height;
    if (bottom-top > room) {
        top = e->y-PX(32+5);
        bottom = top+e->height+PX(10);
    }
    if (top < part->top) d->offset -= part->top-top;
    else if (bottom > part->bottom) d->offset += bottom-part->bottom;
}

/* Cards that move under a pointer at rest bring another control below it. */
bool settings_hover(View *v) {
    Inside *in = &v->inside;
    Control over = in->rests && !in->held && !v->dialog.captured ? at(v,&in->mouse) : NO_CONTROL;
    bool changed = over != in->hover;
    in->hover = over;
    return changed;
}

/* Where the pointer rests. A finger that is not down is nowhere. */
static void rests(View *v, const im_input_event *event) {
    v->inside.rests = event && event->device != IM_DEVICE_TOUCH;
    if (v->inside.rests) v->inside.mouse = *event;
}

static void let_go(View *v) {
    v->inside.held = NO_CONTROL;
    v->inside.over = false;
    v->inside.key = 0;
}

/* What the cards do with an event of the dialog. Returns whether the rest of
   the dialog must not see it, and in `chosen` the control that acts. */
bool settings_input(View *v, const im_input_event *event, Control *chosen) {
    Inside *in = &v->inside;
    int key = event->key;
    switch (event->kind) {
    case IM_INPUT_FOCUS_LOST:
        rests(v,NULL);
        let_go(v);
        return false;
    case IM_INPUT_KEY_DOWN:
        if (key == TAB && !(event->mods & IM_INPUT_MOD_CTRL)) {
            int i = in->focus ? in->focus-THEME+1 : 0;
            i = (i+(event->mods & IM_INPUT_MOD_SHIFT ? COUNT : 1))%(COUNT+1);
            let_go(v);
            v->dialog.space_pressed = false;
            in->focus = i ? (Control)(THEME+i-1) : NO_CONTROL;
            reveal(v);
            return true;
        }
        if (key == ESCAPE && (in->held || in->key)) {
            let_go(v);
            return true;
        }
        if (!in->focus || (key != ENTER && key != SPACE)) return false;
        if (event->mods & IM_INPUT_MOD_CTRL || in->held || in->key) return true;
        in->key = key;
        return true;
    case IM_INPUT_KEY_UP:
        if (!in->key || key != in->key) return false;
        in->key = 0;
        *chosen = in->focus;
        return true;
    case IM_INPUT_POINTER_LEAVE:
        rests(v,NULL);
        return false;
    case IM_INPUT_POINTER_CANCEL:
        if (in->held && event->pointer_id == in->pointer) let_go(v);
        rests(v,NULL);
        return false;
    case IM_INPUT_POINTER_DOWN: case IM_INPUT_POINTER_MOVE: case IM_INPUT_POINTER_UP: break;
    default: return false;
    }
    if (in->held && event->pointer_id != in->pointer) return true;
    if (event->device == IM_DEVICE_PEN && event->pointer_valid_mask & IM_POINTER_HAS_PEN_FLAGS &&
        event->pen_flags & (IM_PEN_FLAG_BARREL|IM_PEN_FLAG_ERASER)) {
        rests(v,NULL);
        let_go(v);
        return false;
    }
    rests(v,event);
    Control over = at(v,event);
    if (event->kind == IM_INPUT_POINTER_DOWN) {
        if (v->dialog.captured) return false;
        let_go(v);
        if (!over) return false;
        in->held = in->focus = over;
        in->over = true;
        in->pointer = event->pointer_id;
        in->from = event->dev_y;
        return false;
    }
    if (!in->held) return false;
    in->over = over == in->held;
    int64_t moved = ((int64_t)event->dev_y-in->from)*IM_ONE/v->scale;
    if (event->device == IM_DEVICE_TOUCH && v->dialog.layout.limit > 0 && (moved > PX(SLIDE) || moved < -PX(SLIDE))) {
        let_go(v); /* it turns the page */
        return false;
    }
    /* Until then it may still be a tap, and the page stays under it. */
    if (event->kind == IM_INPUT_POINTER_MOVE) return event->device == IM_DEVICE_TOUCH;
    if (in->over) *chosen = in->held;
    let_go(v);
    return false;
}

/* The setting is there at once and is kept by the session. */
void settings_choose(View *v, Control id) {
    if (id == THEME) {
        /* The list would take the release of what is still down. */
        if (v->inside.held || v->inside.key || v->dialog.captured) return;
        if (!menu_open(v,THEME)) v->failed = true;
        return;
    }
    uint8_t *value = switched(v,id);
    *value = !*value;
    if (id == SOUNDS && !*value && v->sound) v->sound(NO_SOUND);
    v->asked = true;
}

void settings_theme(View *v, int choice) {
    if (v->game.settings.theme == choice) return;
    v->game.settings.theme = (uint8_t)choice;
    v->asked = true;
    view_layout(v);
}
