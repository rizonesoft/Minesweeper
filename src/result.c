#include "board_view.h"
#include <impossible/text.h>

static void clock_text(im_text *s, unsigned seconds) {
    im_add_number(s,seconds/60,2);
    im_add(s,":");
    im_add_number(s,seconds%60,2);
    im_add(s,".");
}

void result_show(View *v, unsigned previous) {
    static const char *const levels[] = {"Easy","Medium","Hard"};
    Game *g = &v->game;
    im_text head = {0}, detail = {0};
    if (g->board.state == LOST) {
        im_add(&head,"That was a mine.");
        im_add(&detail,g->practice ? "Undo takes the move back." :
               "Every board can be solved by reasoning. Practice mode shows you how.");
    } else {
        unsigned seconds = board_seconds(&g->board,v->now);
        im_add(&head,"Cleared in ");
        clock_text(&head,seconds);
        if (g->practice) im_add(&detail,"Practice games are not counted.");
        else if (g->level != CUSTOM) {
            bool record = !previous || seconds < previous;
            im_add(&detail,record ? "That is your best " : "Your best ");
            im_add(&detail,levels[g->level]);
            im_add(&detail,record ? " time." : " time is ");
            if (!record) clock_text(&detail,previous);
        }
    }
    if (head.failed || detail.failed || head.length >= sizeof v->headline || detail.length >= sizeof v->detail)
        v->failed = true;
    else {
        memcpy(v->headline,head.data,head.length+1);
        v->detail[0] = 0;
        if (detail.length) memcpy(v->detail,detail.data,detail.length+1);
    }
    im_text_free(&head);
    im_text_free(&detail);
    v->focus = AGAIN;
    v->hover = NO_CONTROL;
    v->tile_hover = -1;
    view_layout(v);
}

/* The bold introduction and the following words share the first line.
   Preserve the whole phrase as one accessible layout item. */
static void wrap(View *v, Element *body) {
    v->line_count = 1;
    const char *p = v->detail;
    im_fixed indent = v->indent;
    while (*p) {
        char *line = v->lines[v->line_count-1];
        const char *start = p;
        for (;;) {
            const char *end = p;
            while (*end && *end != ' ') end++;
            memcpy(line,start,end-start);
            line[end-start] = 0;
            Element span = *body;
            span.name = line;
            if (indent+view_label(v,&span,NULL,0) > body->width && (indent || p != start)) {
                line[p == start ? 0 : p-start-1] = 0;
                if (v->line_count == 3) { v->failed = true; return; }
                v->line_count++;
                indent = 0;
                break;
            }
            if (!*end) return;
            p = end+1;
        }
    }
}

void result_draw_text(View *v, Element *e, im_surface *s, int title) {
    for (int i = 0; i < v->line_count; i++) {
        Element line = *e;
        line.name = v->lines[i];
        line.inset = i ? 0 : v->indent;
        line.y += PX(i*20);
        line.height = PX(19);
        view_label(v,&line,s,title);
    }
}

static im_fixed action(View *v, Control id, const char *text, im_fixed right, im_fixed y) {
    bool primary = id == AGAIN;
    Element *e = view_text(v,text,0,y,32,14,primary ? 600 : 400,primary ? MS_primaryText : MS_TextFillColorPrimary);
    e->control = id;
    e->radius = 4;
    e->state = v->pressed == id ? IM_PRESSED : v->hover == id ? IM_HOVER : IM_REST;
    e->fill = primary ? MS_primaryTop : MS_ControlFillColorDefault;
    e->inset = PX(12);
    e->width += PX(24);
    e->x = right-e->width;
    return e->x-PX(8);
}

void result_layout(View *v) {
    im_fixed y = PX(BOARD_TOP+10)+v->board_height;
    Element *card = view_button(v,NO_CONTROL,"msg",PX(14),PX(v->width-28),false);
    card->y = y;
    card->fill = MS_CardBackgroundFillColorDefault;
    Element *body = *v->detail ? view_text(v,v->detail,PX(28),y+PX(12),20,14,400,MS_TextFillColorPrimary) : NULL;
    Element *head = view_text(v,v->headline,PX(28),y+PX(12),19,14,600,MS_TextFillColorPrimary);
    v->line_count = 1;
    if (body) {
        Element space = *body;
        space.name = " ";
        v->indent = head->width+view_label(v,&space,NULL,0);
        body->width = PX(v->width-56);
        wrap(v,body);
        body->height = PX(20*v->line_count);
    }
    v->message = 74+20*v->line_count;
    card->height = PX(v->message-10);
    im_fixed button_y = y+card->height-PX(44);
    im_fixed right = action(v,AGAIN,"New game",PX(v->width-28),button_y);
    if (v->game.practice && v->game.entries) action(v,REVERSE,"Undo",right,button_y);
}
