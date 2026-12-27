#include "window.h"
#include "play.h"
#include "zoom.h"
#include <impossible/win_host.h>

enum { ENTER = 13, ALT = 18, SPACE = 32, PAGE_UP = 33, PAGE_DOWN = 34, UP = 38, DOWN = 40, SECOND_TAP_MS = 500,
       SECOND_TAP_REACH = 24, LINE = 20, NOTCH = 48 };

/* Only the start of a game is the button that goes on. */
static Control control(const View *v, im_dialog_button b) {
    return b == IM_DIALOG_PRIMARY ? (v->dialog_kind == ASKING || v->dialog_kind == CUSTOM_BOARD ? ACCEPT : FORGET) :
           b == IM_DIALOG_CLOSE ? ALTERNATE : NO_CONTROL;
}

static im_dialog_response note(im_content_dialog *d, im_dialog_event event, im_dialog_result result,
                               uint64_t token, void *ctx) {
    (void)d; (void)token;
    View *v = ctx;
    if (event == IM_DIALOG_CLOSED) v->dialog_answer = result == IM_DIALOG_RESULT_PRIMARY ? 1 : -1;
    return IM_DIALOG_ALLOW;
}

static bool show(View *v, DialogKind kind, const char *title, const char *content) {
    static const char *const first[] = {"Start","Reset…",NULL,"Reset",NULL,"Start"},
                      *const last[] = {"Cancel","Close","Close","Cancel","Close","Cancel"};
    const Score *all = &v->game.scores[v->game.board.shape][ALL_LEVELS];
    im_dialog_options options = {
        .title=title,.content=content,
        .buttons={[IM_DIALOG_PRIMARY]={.label=first[kind],.disabled=kind == STATISTICS && !all->games},
                  [IM_DIALOG_CLOSE]={.label=last[kind]}},
        .default_button=kind == ASKING || kind == CUSTOM_BOARD ? IM_DIALOG_DEFAULT_PRIMARY : IM_DIALOG_DEFAULT_CLOSE,
        .reduced_motion=true,.notify=note,.ctx=v
    };
    if (im_content_dialog_show(&v->dialog,&v->dialog_owner,&options) != IM_DIALOG_OK) return false;
    v->dialog_kind = kind;
    v->dialog_answer = 0;
    v->inside = (Inside){0};
    return true;
}

static bool open(View *v, DialogKind kind, const char *title, const char *content) {
    Control back = v->focus;
    if (!show(v,kind,title,content)) return false;
    play_cancel(v);
    zoom_cancel(v);
    v->held = v->hover = NO_CONTROL;
    v->tile_held = v->tile_hover = -1;
    v->dialog_back = back;
    view_layout(v);
    return true;
}

/* Ask before v->next ends the game in play. */
bool dialog_ask(View *v, const char *question) {
    return open(v,ASKING,question,"This board and its time will be lost.");
}

bool dialog_open_custom(View *v, int initial_field, const Level *prefill) {
    Control back = v->offer_open ? (v->offer_back ? v->offer_back : GRID) : v->focus;
    if (!custom_open_at(v,initial_field,prefill)) {
        if (!v->offer_open || v->custom_error) custom_fail_show(v);
        return false;
    }
    if (!show(v,CUSTOM_BOARD,"Custom board",NULL)) {
        custom_close(v);
        if (!v->offer_open || v->custom_error) custom_fail_show(v);
        return false;
    }
    play_cancel(v);
    v->held = v->hover = NO_CONTROL;
    v->tile_held = v->tile_hover = -1;
    v->dialog_back = back;
    if (initial_field >= 0 && initial_field < 3) v->inside.focus = (Control)(CUSTOM_WIDTH+initial_field);
    view_layout(v);
    im_fixed off = v->dialog.offset;
    custom_reveal_focused(v);
    if (v->dialog.offset != off) view_layout(v);
    return true;
}

bool dialog_open(View *v, DialogKind kind) {
    if (kind == CUSTOM_BOARD) return dialog_open_custom(v,0,NULL);
    return open(v,kind,kind == STATISTICS ? "Statistics" : kind == RULES ? "How to play" : "Settings",NULL);
}

static void closed(View *v) {
    if (v->dialog_kind == CUSTOM_BOARD) custom_close(v);
    v->focus = v->dialog_back;
    v->hover = v->pressed = NO_CONTROL;
    v->last_down = ACCEPT;
    view_layout(v);
    if (!v->notice && v->focus == GRID) zoom_reveal_tile(v,v->tile_focus,false);
}

void dialog_cancel(View *v) {
    if (!v->dialog.owner) {
        custom_close(v);
        return;
    }
    custom_close(v);
    im_content_dialog_destroy(&v->dialog);
    v->dialog_answer = 0;
    closed(v);
}

static void scroll(im_content_dialog *d, int64_t to) {
    d->offset = to < 0 ? 0 : to > d->layout.limit ? d->layout.limit : (im_fixed)to;
}

/* The measures of the contract's dialogs. The padding gives way first where
   the window is too low for all of it, then what is between the title and
   the buttons scrolls. */
void dialog_layout(View *v) {
    im_content_dialog *d = &v->dialog;
    int client = v->client_height ? v->client_height : v->height-32;
    int width = v->width-24 < 360 ? v->width-24 : 360;
    im_fixed x = PX(v->width-width)/2, left = x+PX(24), inner = PX(width-48), up = PX(32);
    Colour ink = MS_TextFillColorPrimary;
    v->focus = control(v,d->focus);
    v->hover = control(v,d->hover);
    v->pressed = d->space_pressed ? v->focus : d->captured && d->hover == d->pressed ? v->hover : NO_CONTROL;
    if (v->dialog_kind == SETTINGS || v->dialog_kind == CUSTOM_BOARD) {
        Inside *in = &v->inside;
        if (d->captured && (d->pressed == IM_DIALOG_CLOSE || (v->dialog_kind == CUSTOM_BOARD && d->pressed == IM_DIALOG_PRIMARY)))
            in->focus = NO_CONTROL;
        if (in->focus) v->focus = in->focus;
        if (in->hover) v->hover = in->hover;
        if (v->dialog_kind == SETTINGS) {
            if (in->key) v->pressed = in->focus;
            else if (in->held) v->pressed = in->over ? in->held : NO_CONTROL;
        }
    }
    v->text_width = inner;
    Element *smoke = view_box(v,"smoke",0,up,PX(v->width),PX(client),ink);
    smoke->fill = MS_SmokeFillColorDefault;
    Element *panel = view_box(v,"dlg",x,0,PX(width),0,ink);
    panel->radius = 8;
    panel->fill = MS_SolidBackgroundFillColorBase;
    Element *top = view_box(v,"top",x,0,PX(width),0,ink);
    top->fill = MS_dialogtop;
    Element *title = view_text(v,d->options.title,left,0,28,20,600,ink);
    title->width = inner;
    im_fixed all = reading_layout(v,left,inner), room = PX(client-8-73);
    int pad = (room-all)/PX(4);
    if (pad > 24) pad = 24;
    if (pad < 8) pad = 8;
    room -= PX(4*pad);
    im_fixed high = all < room ? all : room;
    im_fixed h = high+PX(73+4*pad), y = up+(PX(client)-h)/2;
    panel->y = top->y = y;
    panel->height = h;
    top->height = high+PX(40+2*pad);
    title->y = y+PX(pad);
    im_fixed text = title->y+PX(40), row = y+h-PX(pad+32);
    im_fixed offset = d->offset;
    d->layout = (im_dialog_layout){.scale=v->scale,.limit=all-high,
        .bounds={x,y-up,x+PX(width),y+h-up},
        .title={left,title->y-up,left+inner,title->y+title->height-up},
        .content={left,text-up,left+inner,text+high-up},
        .commands={x,row-PX(pad)-up,x+PX(width),y+h-up}};
    scroll(d,offset);
    for (int i = v->text_first; i < v->text_end; i++) v->items[i].y += text-d->offset;
    if (v->dialog_kind == CUSTOM_BOARD) custom_place_boxes(v);
    const im_dialog_action *first = &d->options.buttons[IM_DIALOG_PRIMARY];
    im_fixed button = first->label ? (inner-PX(8))/2 : inner;
    if (first->label) {
        Element *e = view_action_wide(v,control(v,IM_DIALOG_PRIMARY),first->label,left,row,button);
        if (first->disabled) {
            e->state = IM_DISABLED;
            e->ink = MS_TextFillColorDisabled;
        }
        d->layout.buttons[IM_DIALOG_PRIMARY] = (im_rect){left,row-up,left+button,row};
    }
    view_action_wide(v,ALTERNATE,d->options.buttons[IM_DIALOG_CLOSE].label,left+inner-button,row,button);
    d->layout.buttons[IM_DIALOG_CLOSE] = (im_rect){left+inner-button,row-up,left+inner,row};
}

/* Paint the smoke with the panel's shadow and outline, or its upper part. */
bool dialog_draw(View *v, im_surface *s, int index, int title) {
    const uint32_t *colour = v->style.colour;
    const Element *e = &v->items[index];
    im_fixed scale = s->scale, a = 8*scale, b = 9*scale;
    if (e->fill == MS_dialogtop) {
        im_rect r = view_snapped(v,e,scale,title);
        im_fill_argb(s,r,(im_radii){a,a,0,0},colour[MS_dialogtop]);
        Element line = *e;
        line.y += line.height;
        line.height = IM_ONE;
        im_fill_argb(s,view_snapped(v,&line,scale,title),(im_radii){0},colour[MS_CardStrokeColorDefault]);
        return true;
    }
    im_fill_argb(s,view_snapped(v,e,scale,title),(im_radii){0},colour[MS_SmokeFillColorDefault]);
    im_rect r = view_snapped(v,e+1,scale,title);
    if (v->style.palette.theme != IM_CONTRAST && !shadow_draw(v,s,r,8,32,32,0x55)) return false;
    im_stroke_argb(s,im_inset(r,-scale),(im_radii){b,b,b,b},scale,colour[MS_SurfaceStrokeColorDefault]);
    return true;
}

/* Whether this press is the second of a double click or tap whose first
   brought up or closed a dialog or asked for the reason of a hint. Windows marks
   the clicks, and any other click ends the pair. A tap elsewhere is a new one,
   and another finger between the two taps changes nothing. */
bool second_press(View *v, const im_event *event) {
    im_event *first = &v->chosen;
    if (!first->kind) return false;
    if (event->is_double_click) return true;
    if (first->kind == IM_TOUCH_UP && first->timestamp_ms && event->timestamp_ms &&
        event->timestamp_ms-first->timestamp_ms < SECOND_TAP_MS) {
        int64_t reach = (int64_t)SECOND_TAP_REACH*v->scale/IM_ONE, x = event->x-first->x, y = event->y-first->y;
        return event->kind == IM_TOUCH_DOWN && first->pointer_kind == event->pointer_kind && x*x+y*y <= reach*reach;
    }
    *first = (im_event){0};
    return false;
}

bool dialog_event(View *v, const im_event *event) {
    bool key = event->kind == IM_KEY_DOWN || event->kind == IM_KEY_UP;
    /* Alt alone must not open the system menu. Alt+F4 and Alt+Space are Windows'. */
    if (key && event->key == ALT) return true;
    if (event->kind == IM_KEY_DOWN && event->key == DOWN && event->mods & IM_MOD_ALT && v->focus == THEME) {
        v->keyboard = true;
        settings_choose(v,THEME);
        return true;
    }
    if (key && (event->mods & IM_MOD_ALT)) return false;
    if (event->kind == IM_KEY_DOWN && event->key_repeat && (event->key == ENTER || event->key == SPACE)) return true;
    bool down = event->kind == IM_POINTER_DOWN || event->kind == IM_TOUCH_DOWN;
    if (down) {
        if (second_press(v,event)) return true;
        v->keyboard = false;
    } else if (event->kind == IM_KEY_DOWN) v->keyboard = true;
    im_input_event input;
    if (!im_win_event_to_menu_input(event,&input)) return true;
    im_content_dialog *d = &v->dialog;
    im_dialog_button hover = d->hover;
    Inside in = v->inside;
    Control chosen = NO_CONTROL;
    im_fixed offset = d->offset;
    bool captured = d->captured;
    im_fixed page = d->layout.content.bottom-d->layout.content.top-PX(LINE), notch = page < PX(NOTCH) ? page : PX(NOTCH);
    bool start_now = false, custom_repaint = false;
    if (v->dialog_kind == CUSTOM_BOARD && custom_input(v,&input,&start_now,&custom_repaint)) {
        scroll(d,d->offset);
        if (start_now) v->dialog_answer = 1;
    } else if (v->dialog_kind == SETTINGS && settings_input(v,&input,&chosen)) {
        scroll(d,d->offset);
    } else if (event->kind == IM_KEY_DOWN && (event->key == PAGE_UP || event->key == PAGE_DOWN || event->key == UP || event->key == DOWN)) {
        /* A line of the page before stays, so that each is whole at one time. */
        im_fixed step = event->key == PAGE_UP || event->key == PAGE_DOWN ? page : PX(LINE);
        scroll(d,(int64_t)d->offset+(event->key == PAGE_UP || event->key == UP ? -step : step));
    } else if (input.kind == IM_INPUT_POINTER_WHEEL) {
        /* As in the SDK's dialog, the wheel turns the text that it is over. */
        const im_rect *r = &d->layout.content;
        int64_t x = (int64_t)input.dev_x*IM_ONE/v->scale, y = (int64_t)input.dev_y*IM_ONE/v->scale;
        if (x >= r->left && x < r->right && y >= r->top && y < r->bottom)
            scroll(d,d->offset-(int64_t)input.wheel_dy*notch/120);
    }
    else im_content_dialog_input(d,&input,false);
    if (chosen) settings_choose(v,chosen);
    if (v->dialog_kind == SETTINGS) settings_hover(v);
    int answer = v->dialog_answer;
    v->dialog_answer = 0;
    if (!answer) {
        /* A pointer that goes over the same place changes nothing. */
        if (!custom_repaint && (event->kind == IM_POINTER_MOVE || event->kind == IM_TOUCH_MOVE) && hover == d->hover && offset == d->offset &&
            captured == d->captured && in.hover == v->inside.hover && in.held == v->inside.held && in.over == v->inside.over) return false;
        view_layout(v);
        if (v->dialog_kind == SETTINGS && settings_hover(v)) view_layout(v);
        return true;
    }
    if (event->kind == IM_POINTER_UP || event->kind == IM_TOUCH_UP) v->chosen = *event;
    DialogKind kind = v->dialog_kind;
    if (kind == CUSTOM_BOARD && answer > 0) {
        Control back = v->dialog_back;
        Setup next = custom_commit(v);
        custom_close(v);
        im_content_dialog_destroy(&v->dialog);
        v->dialog_answer = 0;
        game_replace(v,next,"Start a Custom game?");
        if (v->dialog.owner) v->dialog_back = back;
        else {
            v->focus = back;
            view_layout(v);
        }
        return true;
    }
    if (kind == FORGETTING || (kind == STATISTICS && answer > 0)) {
        static const char *const lost[] = {"Best times, games and streaks with square tiles will be lost.",
                                           "Best times, games and streaks with hexagon tiles will be lost."};
        Shape shape = v->game.board.shape;
        if (kind == FORGETTING && answer > 0) {
            game_forget(&v->game,shape);
            v->asked = true;
        }
        bool next = kind == STATISTICS ? show(v,FORGETTING,"Reset these statistics?",lost[shape]) : show(v,STATISTICS,"Statistics",NULL);
        if (next) {
            view_layout(v);
            return true;
        }
    }
    closed(v);
    if (kind == ASKING && answer > 0) game_begin(v);
    return true;
}
