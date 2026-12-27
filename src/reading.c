#include "window.h"
#include <impossible/text.h>
#include "layer.h"

enum { LINE = 20, STEP = 26, PARAGRAPH = 10, BLOCK = 127, RULE = 112 };

/* The ways of the three moves, below each other on the page and one text
   for those who only hear it. */
#define OPEN_WAYS "with a click, a tap or Space."
#define FLAG_WAYS "with a right click, a long press or F."
#define AROUND_WAYS "of a finished number with a double click or Enter."

static const char *const rules[] = {
    "Open every square that has no mine. A number tells you how many mines touch that square.",
    OPEN_WAYS " " FLAG_WAYS " " AROUND_WAYS,
    "You never have to guess: every board can be solved by reasoning. Practice mode explains each step."
};
/* The second rule: the name of a move in bold, and the ways to make it. */
static const char *const moves[][2] = {
    {"Open",OPEN_WAYS},
    {"Flag",FLAG_WAYS},
    {"Open the neighbours",AROUND_WAYS}
};

static char *digits(char *out, uint32_t n) {
    char back[10];
    int count = 0;
    do back[count++] = (char)('0'+n%10); while (n /= 10);
    while (count) *out++ = back[--count];
    return out;
}

static const char *number(char *out, uint32_t n) {
    *digits(out,n) = 0;
    return out;
}

static const char *length(char *out, uint32_t seconds) {
    if (!seconds) return "Not yet";
    clock_text(out,seconds);
    out[5] = 0;
    return out;
}

/* Rows of a name and a value. The values share a column as wide as the widest. */
static void rows(View *v, const char *const (*cells)[2], int count, im_fixed x, im_fixed y, im_fixed width) {
    int first = v->count;
    im_fixed column = 0;
    for (int i = 0; i < count; i++, y += PX(STEP)) {
        view_text(v,cells[i][0],x,y,LINE,14,400,MS_TextFillColorPrimary);
        im_fixed w = view_text(v,cells[i][1],x,y,LINE,14,600,MS_TextFillColorPrimary)->width;
        if (w > column) column = w;
    }
    for (int i = first; i < v->count; i += 2) {
        Element *value = &v->items[i+1];
        v->items[i].width = width-PX(16)-column;
        value->inset = column-value->width;
        value->x = x+width-column;
        value->width = column;
    }
}

static im_fixed statistics(View *v, im_fixed x, im_fixed width) {
    static const char *const names[] = {"Average Easy time","Average Medium time","Average Hard time","Average time"};
    const Score *s = v->game.scores[v->game.board.shape], *all = &s[ALL_LEVELS];
    int level = v->game.level;
    char (*f)[sizeof *v->figures] = v->figures;
    const char *cleared = "0";
    if (all->games) {
        char *end = digits(f[4],all->wins);
        *end++ = ' ';
        *end++ = '(';
        end = digits(end,win_percent(all));
        memcpy(end,"%)",3);
        cleared = f[4];
    }
    const char *const best[][2] = {
        {"Level","Best"}, {"Easy",length(f[0],s[EASY].best)}, {"Medium",length(f[1],s[MEDIUM].best)},
        {"Hard",length(f[2],s[HARD].best)}
    };
    const char *const played[][2] = {
        {"Games played",number(f[3],all->games)}, {"Cleared",cleared},
        {"Current streak",number(f[5],all->streak)}, {"Longest streak",number(f[6],all->longest)},
        {names[level],length(f[7],average_time(level == CUSTOM ? all : &s[level]))}
    };
    rows(v,best,4,x,0,width);
    rows(v,played,5,x,PX(BLOCK),width);
    return PX(BLOCK+4*STEP+LINE);
}

/* Lay out the three moves below each other from the top of the box, and
   draw their ways when there is a surface. The names are elements. */
static im_fixed ways(View *v, const Element *box, im_fixed places[3], im_surface *s, int title) {
    im_fixed y = box->y;
    for (int i = 0; i < 3; i++) {
        Element part = *box;
        part.name = " ";
        im_fixed indent = view_label(v,&part,NULL,0);
        part.name = moves[i][0];
        part.weight = 700;
        indent += view_label(v,&part,NULL,0);
        part.name = moves[i][1];
        part.weight = 400;
        part.y = places[i] = y;
        y += PX(LINE*view_flow(v,&part,indent,s,title));
    }
    return y-box->y;
}

static im_fixed paragraph(View *v, const char *text, im_fixed x, im_fixed y, im_fixed width) {
    Element *e = view_text(v,text,x,y,LINE,14,400,MS_TextFillColorPrimary);
    e->width = width;
    if (text != rules[1]) return e->height = PX(LINE*view_flow(v,e,0,NULL,0));
    im_fixed places[3];
    e->height = ways(v,e,places,NULL,0);
    for (int i = 0; i < 3; i++) view_text(v,moves[i][0],x,places[i],LINE-1,14,700,MS_TextFillColorPrimary);
    return e->height;
}

/* The words of the open dialog from the height 0 down. Returns how high they are. */
im_fixed reading_layout(View *v, im_fixed x, im_fixed width) {
    v->text_first = v->count;
    im_fixed y = 0;
    if (v->dialog_kind == STATISTICS) y = statistics(v,x,width);
    else if (v->dialog_kind == SETTINGS) y = settings_layout(v,x,width);
    else if (v->dialog_kind == CUSTOM_BOARD) y = custom_layout(v,x,width);
    else if (v->dialog_kind == RULES)
        for (int i = 0; i < 3; i++) y += paragraph(v,rules[i],x,y,width)+PX(PARAGRAPH);
    else y = paragraph(v,v->dialog.options.content,x,0,width);
    v->text_end = v->count;
    return y;
}

static void words(View *v, im_surface *s, int title) {
    if (v->dialog_kind == SETTINGS) {
        settings_draw(v,s,title);
        return;
    }
    if (v->dialog_kind == CUSTOM_BOARD) {
        custom_draw(v,s,title);
        return;
    }
    for (int i = v->text_first; i < v->text_end; i++) {
        const Element *e = &v->items[i];
        im_fixed places[3];
        if (e->name == rules[1]) ways(v,e,places,s,title);
        else view_flow(v,e,0,s,title);
    }
    if (v->dialog_kind != STATISTICS) return;
    Element line = v->items[v->text_first];
    line.y += PX(RULE);
    line.width = v->text_width;
    line.height = IM_ONE;
    im_fill_argb(s,view_snapped(v,&line,s->scale,title),(im_radii){0},v->style.colour[MS_DividerStrokeColorDefault]);
}

/* What does not fit scrolls between the title and the buttons, with a thin
   mark of where it stands and a line above it where it goes on there. */
bool reading_draw(View *v, im_surface *s, int title) {
    const im_dialog_layout *l = &v->dialog.layout;
    if (l->limit <= 0) {
        words(v,s,title);
        return !v->failed;
    }
    im_fixed high = l->content.bottom-l->content.top;
    Element part = {.x=l->content.left,.y=l->content.top+PX(32),.width=v->text_width,.height=high};
    im_layer_ctx clips;
    bool own = !s->layers;
    if (own && !im_layer_init(&clips,s,im_host_allocator(&v->host),0)) return false;
    bool ok = im_layer_push_clip_rounded(s->layers,view_snapped(v,&part,s->scale,title),(im_radii){0});
    if (ok) {
        words(v,s,title);
        im_layer_pop_clip(s->layers);
    }
    if (own) im_layer_destroy(&clips);
    Element mark = part;
    im_fixed all = high+l->limit;
    mark.x += part.width+PX(11);
    mark.width = PX(2);
    mark.height = (im_fixed)((int64_t)high*high/all);
    mark.y += (im_fixed)((int64_t)high*v->dialog.offset/all);
    if (v->dialog.offset) {
        Element line = part;
        line.x -= PX(24);
        line.y -= IM_ONE;
        line.width += PX(48);
        line.height = IM_ONE;
        im_fill_argb(s,view_snapped(v,&line,s->scale,title),(im_radii){0},v->style.colour[MS_CardStrokeColorDefault]);
    }
    im_fixed round = s->scale;
    im_fill_argb(s,view_snapped(v,&mark,s->scale,title),(im_radii){round,round,round,round},v->style.colour[MS_TextFillColorSecondary]);
    return ok && !v->failed;
}
