#include "board_view.h"
#include <impossible/text.h>

/* All clocks are 00:01 through 16:39. Five digits and colon in place,
   so showing a time never needs a heap allocation. */
void clock_text(char *digits, unsigned seconds) {
    digits[0] = '0'+seconds/600;
    digits[1] = '0'+seconds/60%10;
    digits[2] = ':';
    digits[3] = '0'+seconds%60/10;
    digits[4] = '0'+seconds%10;
}

static void timed(char *out, const char *text, unsigned seconds) {
    size_t length = im_length(text);
    memcpy(out,text,length+1);
    clock_text(out+length-6,seconds);
}

void result_show(View *v, unsigned previous, bool record) {
    static const char *const records[] = {
        "That is your best Easy time.","That is your best Medium time.","That is your best Hard time."
    };
    static const char *const best[] = {
        "Your best Easy time is 00:00.","Your best Medium time is 00:00.","Your best Hard time is 00:00."
    };
    Game *g = &v->game;
    const char *detail = "";
    if (g->board.state == LOST) {
        memcpy(v->headline,"That was a mine.",sizeof "That was a mine.");
        detail = g->practice ? "Undo takes the move back." :
                 "Every board can be solved by reasoning. Practice mode shows you how.";
    } else {
        unsigned seconds = board_seconds(&g->board,v->now);
        timed(v->headline,"Cleared in 00:00.",seconds);
        if (g->practice) detail = "Practice games are not counted.";
        else if (g->level != CUSTOM) {
            if (record) detail = records[g->level];
            else if (previous) {
                timed(v->detail,best[g->level],previous);
                detail = NULL;
            }
        }
    }
    if (detail) memcpy(v->detail,detail,im_length(detail)+1);
    v->focus = AGAIN;
    v->hover = NO_CONTROL;
    v->tile_hover = -1;
    view_layout(v);
}

/* Set a text in lines as wide as its box, 20 apart or 16 for small print, the first after `indent`.
   Draws them when there is a surface. Returns how many there are. */
int view_flow(View *v, const Element *e, im_fixed indent, im_surface *s, int title) {
    char line[128];
    Element part = *e;
    part.name = line;
    int step = e->size == 12 ? 16 : 20;
    part.height = PX(step == 20 ? 19 : step);
    int lines = 0;
    const char *p = e->name;
    do {
        size_t fit = 0, from = 0;
        for (;;) {
            size_t end = from;
            while (p[end] && p[end] != ' ') end++;
            if (end >= sizeof line) { v->failed = true; return lines; }
            memcpy(line,p,end);
            line[end] = 0;
            if (indent+view_label(v,&part,NULL,0) > e->width && (fit || indent)) break;
            fit = end;
            if (!p[end]) break;
            from = end+1;
        }
        line[fit] = 0;
        part.inset = e->inset+indent;
        if (s) view_label(v,&part,s,title);
        part.y += PX(step);
        indent = 0;
        lines++;
        p += fit;
        while (*p == ' ') p++;
    } while (*p);
    return lines;
}

/* The bold introduction and the following words share the first line.
   Preserve the whole phrase as one accessible layout item. */
static void wrap(View *v, Element *body) {
    v->line_count = 1;
    const char *p = v->body;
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

Element *view_action(View *v, Control id, const char *text, im_fixed right, im_fixed y) {
    bool primary = view_primary(id);
    Element *e = view_text(v,text,0,y,32,14,primary ? 600 : 400,primary ? MS_primaryText : MS_TextFillColorPrimary);
    e->control = id;
    e->radius = 4;
    e->state = v->pressed == id ? IM_PRESSED : v->hover == id ? IM_HOVER : IM_REST;
    e->fill = primary ? MS_primaryTop : MS_ControlFillColorDefault;
    if (primary && v->style.palette.theme == IM_CONTRAST && e->state != IM_REST) {
        e->fill = MS_hit;
        e->ink = MS_hitText;
    }
    e->inset = PX(12);
    e->width += PX(24);
    e->x = right-e->width;
    return e;
}

Element *view_action_wide(View *v, Control id, const char *text, im_fixed x, im_fixed y, im_fixed width) {
    Element *e = view_action(v,id,text,x+width,y);
    e->inset += (width-e->width)/2;
    e->width = width;
    e->x = x;
    return e;
}

/* The card under the board, as tall as its lines. Returns where its buttons stand. */
im_fixed message_layout(View *v, const char *text, const char *headline) {
    im_fixed y = v->wrap_box.bottom > v->wrap_box.top ? v->wrap_box.bottom+PX(10) : PX(BOARD_TOP+10)+v->board_height;
    Element *card = view_button(v,NO_CONTROL,"msg",PX(14),PX(v->width-28),false);
    card->y = y;
    card->fill = MS_CardBackgroundFillColorDefault;
    v->body = text;
    v->indent = 0;
    v->line_count = 1;
    Element *body = *text ? view_text(v,text,PX(28),y+PX(12),20,14,400,MS_TextFillColorPrimary) : NULL;
    Element *head = headline ? view_text(v,headline,PX(28),y+PX(12),19,14,600,MS_TextFillColorPrimary) : NULL;
    if (body) {
        if (head) {
            Element space = *body;
            space.name = " ";
            v->indent = head->width+view_label(v,&space,NULL,0);
        }
        body->width = PX(v->width-56);
        wrap(v,body);
        body->height = PX(20*v->line_count);
    }
    v->message = 74+20*v->line_count;
    card->height = PX(v->message-10);
    return y+card->height-PX(44);
}

void result_layout(View *v) {
    im_fixed y = message_layout(v,v->detail,v->headline);
    Element *next = view_action(v,AGAIN,"New game",PX(v->width-28),y);
    if (v->game.practice && v->game.entries) view_action(v,REVERSE,"Undo",next->x-PX(8),y);
}
