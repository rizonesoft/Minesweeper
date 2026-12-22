#include "window.h"
#include "play.h"
#include <impossible/win_host.h>

enum { ENTER = 13, ALT = 18, SPACE = 32, SECOND_TAP_MS = 500, SECOND_TAP_REACH = 24 };

static Control control(im_dialog_button b) {
    return b == IM_DIALOG_PRIMARY ? ACCEPT : b == IM_DIALOG_CLOSE ? ALTERNATE : NO_CONTROL;
}

static im_dialog_response note(im_content_dialog *d, im_dialog_event event, im_dialog_result result,
                               uint64_t token, void *ctx) {
    (void)d; (void)token;
    View *v = ctx;
    if (event == IM_DIALOG_CLOSED) v->dialog_answer = result == IM_DIALOG_RESULT_PRIMARY ? 1 : -1;
    return IM_DIALOG_ALLOW;
}

/* Ask before v->next ends the game in play. */
bool dialog_ask(View *v, const char *question) {
    im_dialog_options options = {
        .title=question,.content="This board and its time will be lost.",
        .buttons={[IM_DIALOG_PRIMARY]={.label="Start"},[IM_DIALOG_CLOSE]={.label="Cancel"}},
        .default_button=IM_DIALOG_DEFAULT_PRIMARY,.reduced_motion=true,.notify=note,.ctx=v
    };
    Control back = v->focus;
    if (im_content_dialog_show(&v->dialog,&v->dialog_owner,&options) != IM_DIALOG_OK) return false;
    play_cancel(v);
    v->held = v->hover = NO_CONTROL;
    v->tile_held = v->tile_hover = -1;
    v->dialog_back = back;
    v->dialog_answer = 0;
    view_layout(v);
    return true;
}

static void closed(View *v) {
    v->focus = v->dialog_back;
    v->hover = v->pressed = NO_CONTROL;
    v->last_down = ACCEPT;
    view_layout(v);
}

void dialog_cancel(View *v) {
    if (!v->dialog.owner) return;
    im_content_dialog_destroy(&v->dialog);
    v->dialog_answer = 0;
    closed(v);
}

/* The measures of the contract's dialogs. The padding gives way where the
   window is too low for all of it. */
void dialog_layout(View *v) {
    im_content_dialog *d = &v->dialog;
    int client = v->client_height ? v->client_height : v->height-32;
    int pad = (client-8-93)/4;
    if (pad > 24) pad = 24;
    if (pad < 4) pad = 4;
    int width = v->width-24 < 360 ? v->width-24 : 360;
    im_fixed h = PX(93+4*pad), x = PX(v->width-width)/2, y = PX(32)+(PX(client)-h)/2;
    im_fixed left = x+PX(24), inner = PX(width-48), button = (inner-PX(8))/2;
    Colour ink = MS_TextFillColorPrimary;
    v->focus = control(d->focus);
    v->hover = control(d->hover);
    v->pressed = d->space_pressed ? v->focus : d->captured && d->hover == d->pressed ? v->hover : NO_CONTROL;
    Element *smoke = view_box(v,"smoke",0,PX(32),PX(v->width),PX(client),ink);
    smoke->fill = MS_SmokeFillColorDefault;
    Element *panel = view_box(v,"dlg",x,y,PX(width),h,ink);
    panel->radius = 8;
    panel->fill = MS_SolidBackgroundFillColorBase;
    Element *top = view_box(v,"top",x,y,PX(width),PX(60+2*pad),ink);
    top->fill = MS_dialogtop;
    Element *title = view_text(v,d->options.title,left,y+PX(pad),28,20,600,ink);
    title->width = inner;
    Element *body = view_text(v,d->options.content,left,y+PX(pad+40),20,14,400,ink);
    body->width = inner;
    im_fixed row = y+h-PX(pad+32);
    view_action_wide(v,ACCEPT,d->options.buttons[IM_DIALOG_PRIMARY].label,left,row,button);
    view_action_wide(v,ALTERNATE,d->options.buttons[IM_DIALOG_CLOSE].label,left+button+PX(8),row,button);
    im_fixed up = PX(32);
    d->layout = (im_dialog_layout){.scale=v->scale,
        .bounds={x,y-up,x+PX(width),y+h-up},
        .title={left,title->y-up,left+inner,title->y+title->height-up},
        .content={left,body->y-up,left+inner,body->y+body->height-up},
        .commands={x,row-PX(pad)-up,x+PX(width),y+h-up}};
    d->layout.buttons[IM_DIALOG_PRIMARY] = (im_rect){left,row-up,left+button,row+PX(32)-up};
    d->layout.buttons[IM_DIALOG_CLOSE] = (im_rect){left+button+PX(8),row-up,left+inner,row+PX(32)-up};
}

/* Paint the smoke with the panel's shadow and outline, or its upper part. */
bool dialog_draw(View *v, im_surface *s, int index, int title) {
    const uint32_t *colour = v->style.colour;
    const Element *e = &v->items[index];
    im_fixed scale = s->scale, a = 8*scale, b = 9*scale;
    if (e->fill == MS_dialogtop) {
        im_rect r = view_bounds(e,scale,title);
        im_fill_argb(s,r,(im_radii){a,a,0,0},colour[MS_dialogtop]);
        im_fill_argb(s,(im_rect){r.left,r.bottom,r.right,r.bottom+scale},(im_radii){0},colour[MS_CardStrokeColorDefault]);
        return true;
    }
    im_fill_argb(s,view_bounds(e,scale,title),(im_radii){0},colour[MS_SmokeFillColorDefault]);
    im_rect r = view_bounds(e+1,scale,title);
    if (v->style.palette.theme != IM_CONTRAST && !shadow_draw(v,s,r,8,32,32,0x55)) return false;
    im_stroke_argb(s,im_inset(r,-scale),(im_radii){b,b,b,b},scale,colour[MS_SurfaceStrokeColorDefault]);
    return true;
}

/* Whether this press is the second of a double click or tap whose first
   chose the menu entry or asked for the reason of a hint. Windows marks
   the clicks. A tap elsewhere is a new one. */
bool second_press(const View *v, const im_event *event) {
    const im_event *first = &v->chosen;
    if (!first->kind) return false;
    if (event->is_double_click) return true;
    int64_t reach = (int64_t)SECOND_TAP_REACH*v->scale/IM_ONE, x = event->x-first->x, y = event->y-first->y;
    return first->kind == IM_TOUCH_UP && event->kind == IM_TOUCH_DOWN && first->pointer_kind == event->pointer_kind &&
           first->timestamp_ms && event->timestamp_ms && event->timestamp_ms-first->timestamp_ms < SECOND_TAP_MS &&
           x*x+y*y <= reach*reach;
}

bool dialog_event(View *v, const im_event *event) {
    bool key = event->kind == IM_KEY_DOWN || event->kind == IM_KEY_UP;
    /* Alt alone must not open the system menu. Alt+F4 and Alt+Space are Windows'. */
    if (key && event->key == ALT) return true;
    if (key && (event->mods & IM_MOD_ALT)) return false;
    if (event->kind == IM_KEY_DOWN && event->key_repeat && (event->key == ENTER || event->key == SPACE)) return true;
    bool down = event->kind == IM_POINTER_DOWN || event->kind == IM_TOUCH_DOWN;
    if (down) {
        if (second_press(v,event)) return true;
        v->chosen = (im_event){0};
        v->keyboard = false;
    } else if (event->kind == IM_KEY_DOWN) v->keyboard = true;
    im_input_event input;
    if (!im_win_event_to_menu_input(event,&input)) return true;
    im_content_dialog_input(&v->dialog,&input,false);
    int answer = v->dialog_answer;
    v->dialog_answer = 0;
    if (!answer) {
        view_layout(v);
        return true;
    }
    closed(v);
    if (answer > 0) game_begin(v);
    return true;
}
