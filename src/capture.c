#include "board_view.h"
#include "play.h"
#include <impossible/text.h>
#include <impossible/file.h>
#include <impossible/thread.h>
#include "png.h"

/* Only this target links the stopped clock and design scenarios. */
typedef struct {
    const char *name;
    State state;
    int seconds, marked;
} Scene;
static const Scene scenes[] = {
    {"ready",READY,0,0}, {"playing",PLAYING,42,4}, {"lost",LOST,42,4},
    {"cleared",CLEARED,42,14}, {"practice-hint",PLAYING,42,4},
    {"medium",PLAYING,64,0}, {"hexagon-tiles",PLAYING,27,0}, {"paused",PLAYING,42,4},
    {"difficulty-menu",PLAYING,42,4}, {"more-menu",PLAYING,42,4}, {"custom-board",PLAYING,42,4},
    {"statistics",PLAYING,42,4}, {"how-to-play",PLAYING,42,4}, {"settings",PLAYING,42,4},
    /* The two questions, which have no frame in the design. */
    {"end-game",PLAYING,42,4}, {"reset-statistics",PLAYING,42,4}, {"custom-offer",READY,0,0}
};

static void number(im_text *s, int n) { im_add_number(s,n,1); }

static void position(im_text *s, im_fixed n) {
    int hundredths = (int)(((int64_t)n*100+IM_ONE/2)/IM_ONE);
    number(s,hundredths/100);
    im_add(s,".");
    im_add_number(s,hundredths%100,2);
}

static void colour(im_text *s, const Style *style, Colour id) {
    if (id == MS_COUNT) return;
    uint32_t c = style->colour[id];
    int a = (int)(c>>24);
    im_add(s,a == 255 ? "rgb(" : "rgba(");
    for (int shift = 16; shift >= 0; shift -= 8) {
        if (shift != 16) im_add(s,", ");
        number(s,(c>>shift)&255);
    }
    if (a != 255) {
        /* CSS serializes to hundredths where these round back to the same byte. */
        int fraction = (a*100+127)/255;
        im_add(s,", 0.");
        if ((fraction*255+50)/100 == a) {
            if (fraction%10) im_add_number(s,fraction,2);
            else number(s,fraction/10);
        } else im_add_number(s,(a*1000+127)/255,3);
    }
    im_add(s,")");
}

static void properties(im_text *s, const Style *style, im_rect r, int radius, Colour ink, Colour fill) {
    im_add(s,"\",\"box\":[");
    position(s,r.left); im_add(s,","); position(s,r.top); im_add(s,",");
    position(s,r.right-r.left); im_add(s,","); position(s,r.bottom-r.top);
    im_add(s,"],\"radius\":"); number(s,radius);
    im_add(s,",\"ink\":\""); colour(s,style,ink);
    im_add(s,"\",\"fill\":\"");
    if (fill == MS_surfaceTop) {
        im_add(s,"linear-gradient(160deg, "); colour(s,style,fill);
        im_add(s,", "); colour(s,style,MS_surfaceMiddle);
        im_add(s," 55%, "); colour(s,style,MS_surfaceBottom); im_add(s,")");
    } else if (fill == MS_t1 || fill == MS_primaryTop) {
        im_add(s,"linear-gradient("); colour(s,style,fill);
        im_add(s,", "); colour(s,style,fill == MS_t1 ? MS_t2 : MS_primaryBottom); im_add(s,")");
    } else colour(s,style,fill);
    im_add(s,"\"");
}

/* The contract includes the fixture geometry underneath the veil.
   Collect it before pausing, independently of the live hidden view. */
static Tile covered[960];

static void board_layout(im_text *s, const View *v, im_rect board) {
    const Board *b = &v->game.board;
    im_add(s,",{\"name\":\"Game board");
    properties(s,&v->style,board,0,MS_TextFillColorPrimary,MS_COUNT);
    im_add(s,b->paused ? ",\"covered\":true}" : "}");
    for (int i = 0; i < b->count; i++) {
        Tile t = b->paused ? covered[i] : board_tile(v,i);
        im_rect r = tile_box(v,i,IM_ONE,0);
        im_add(s,",{\"name\":\"Row "); number(s,i/b->width+1);
        im_add(s,", column "); number(s,i%b->width+1);
        im_add(s,", "); im_add(s,t.name);
        properties(s,&v->style,r,b->shape == HEXAGON ? 0 : TILE_RADIUS,t.ink,t.fill);
        if (t.text) {
            im_add(s,",\"text\":\""); im_add(s,t.text);
            im_add(s,"\",\"type\":["); position(s,tile_type(v,r));
            im_add(s,",700]");
        }
        im_add(s,b->paused ? ",\"covered\":true}" : "}");
        if (t.face == FLAGGED || t.face == MINE || t.face == HIT || t.face == WRONG) {
            im_add(s,",{\"name\":\"symbol");
            properties(s,&v->style,tile_symbol(r),0,t.ink,MS_COUNT);
            im_add(s,b->paused ? ",\"covered\":true}" : "}");
        }
    }
}

static void elements(im_text *s, const View *v) {
    for (int i = 0; i < v->count; i++) {
        const Element *e = &v->items[i];
        im_add(s,",");
        im_add(s,"{\"name\":\""); im_add(s,e->name);
        im_rect r = {e->x,e->y,e->x+e->width,e->y+e->height};
        properties(s,&v->style,r,e->radius,e->ink,e->fill);
        if (e->size) {
            const char *shown = e->control >= CUSTOM_WIDTH && e->control <= CUSTOM_MINES ? custom_field_text(v,e->control) : e->name;
            im_add(s,",\"text\":\""); im_add(s,shown); im_add(s,"\",\"type\":[");
            number(s,e->size); im_add(s,","); number(s,e->weight); im_add(s,"]");
        }
        im_add(s,"}");
        if (e->fill == MS_base) board_layout(s,v,r);
    }
}

/* Scene names and text come only from the fixed in-program vocabulary. */
static void layout(im_text *s, View *v, const Scene *scene) {
    im_add(s,"{\""); im_add(s,scene->name); im_add(s,"\":{\"size\":[");
    number(s,v->width); im_add(s,","); number(s,v->height); im_add(s,"],\"items\":[");
    im_add(s,"{\"name\":\"win");
    properties(s,&v->style,(im_rect){0,0,PX(v->width),PX(v->height)},0,MS_TextFillColorPrimary,MS_surfaceTop);
    im_add(s,"},{\"name\":\"Minesweeper");
    properties(s,&v->style,v->title_box,0,MS_TextFillColorPrimary,MS_COUNT);
    im_add(s,",\"text\":\"Minesweeper\",\"type\":[12,400]}");
    if (v->dialog.owner) {
        /* The page behind a dialog is a layout of its own. */
        im_dialog_window *owner = v->dialog.owner;
        v->dialog.owner = NULL;
        view_layout(v);
        elements(s,v);
        v->dialog.owner = owner;
        view_layout(v);
    }
    elements(s,v);
    im_add(s,"]}}");
}

static bool save(View *v, const Scene *scene, const char *theme, const char *folder, im_canvas *canvas) {
    im_allocator memory = im_host_allocator(&v->host);
    im_png_alloc alloc = {memory.alloc,memory.free,memory.ctx};
    uint32_t w = (uint32_t)canvas->width, h = (uint32_t)canvas->height;
    for (uint32_t i = 0; i < w*h; i++) canvas->pixels[i] |= 255u << 24;
    im_image image = {w,h,w*4,IM_PIXEL_BGRA8,(uint8_t *)canvas->pixels,w*h*4};
    uint8_t *png;
    size_t size;
    if (im_png_encode(&image,NULL,&alloc,&png,&size) != IM_IMAGE_OK) return false;
    im_text frame = {0}, file = {0}, data = {0}, unique = {0};
    layout(&data,v,scene);
    im_add(&frame,folder); im_add(&frame,"/"); im_add(&frame,scene->name);
    im_add(&frame,"-"); im_add(&frame,theme); im_add(&frame,".png");
    im_add(&file,folder); im_add(&file,"/layout.json");
    im_add_number(&unique,im_thread_id(),1); im_add(&unique,".");
    im_add_number(&unique,(uint64_t)im_clock_monotonic_ns(),1);
    bool ok = !frame.failed && !file.failed && !data.failed && !unique.failed &&
              im_write(frame.data,png,size,false,unique.data) == IM_OK;
    if (ok && im_write(file.data,data.data,data.length,false,unique.data) != IM_OK) {
        im_delete(frame.data);
        ok = false;
    }
    im_text_free(&frame); im_text_free(&file); im_text_free(&data); im_text_free(&unique);
    alloc.free(alloc.ctx,png,size);
    return ok;
}

/* Reproduce the preview's fixed deals through the actual reveal and mark rules. */
static bool deal(View *v, const Scene *scene) {
    static const uint8_t easy[] = {1,2,30,41,47,50,52,58,65,66,68,71,80,91};
    static const uint8_t medium[] = {1,2,12,21,25,26,31,40,41,44,49,50,51,52,53,73,74,
                                     80,88,94,95,102,116,125,126,130,135,146,151,165,178,183,189,193};
    Board *b = &v->game.board;
    if (scene->state == READY) return true;
    static const uint8_t hex[] = {26,28,35,41,46,47,56,63,68,74,83,87,89,96};
    bool large = v->game.level == MEDIUM;
    uint8_t mines[195] = {0};
    const struct { const uint8_t *positions; int count; } deals[] = {
        {easy,sizeof easy}, {medium,sizeof medium}, {hex,sizeof hex}
    };
    int index = large ? 1 : b->shape == HEXAGON ? 2 : 0;
    const uint8_t *positions = deals[index].positions;
    int count = deals[index].count;
    if (b->left != count || b->count > (int)sizeof mines) return false;
    for (int i = 0; i < count; i++) {
        if (positions[i] >= b->count) return false;
        mines[positions[i]] = 1;
    }
    if (!board_init(b,b->shape,b->width,b->count/b->width,v->game.cells,960,mines,b->count) ||
        !board_move(b,large ? 97 : 44,OPEN,0,0)) return false;
    if (!large && b->shape == SQUARE) for (int i = 0; i < 4; i++) if (!board_move(b,easy[i],MARK,0,0)) return false;
    if (scene->state == LOST && !board_move(b,47,OPEN,0,0)) return false;
    if (scene->state == CLEARED) {
        for (int i = 0; i < b->count; i++) {
            if (!b->cells[i].mine && !b->cells[i].open && !board_move(b,i,OPEN,0,0)) return false;
        }
    }
    return b->state == scene->state && b->left == board_level(v->game.level).mines-scene->marked;
}

static bool capture(const Scene *scene, const char *theme, int percent, const char *folder) {
    static View v;
    im_window window;
    const char *name = scene->name;
    if (!view_init(&v,&window,im_equal(name,"medium") ? MEDIUM : EASY,
                   im_equal(name,"hexagon-tiles") ? HEXAGON : SQUARE,im_equal(name,"practice-hint"))) return false;
    Board *b = &v.game.board;
    v.retain = false;
    if (!deal(&v,scene)) return false;
    if (im_equal(name,"paused")) {
        for (int i = 0; i < b->count; i++) covered[i] = board_tile(&v,i);
        if (!view_pause(&v,true)) return false;
    }
    if (im_equal(name,"difficulty-menu") && !menu_open(&v,LEVEL)) return false;
    if (im_equal(name,"more-menu") && !menu_open(&v,MORE)) return false;
    if (im_equal(name,"statistics") || im_equal(name,"reset-statistics")) {
        Score *scores = v.game.scores[SQUARE];
        scores[EASY] = (Score){40,30,3,9,38,30*57};
        scores[MEDIUM] = (Score){20,11,0,4,171,11*200};
        scores[HARD] = (Score){4,0,0,0,0,0};
        scores[ALL_LEVELS] = (Score){64,41,3,9,38,30*57+11*200};
        if (!dialog_open(&v,STATISTICS)) return false;
        if (im_equal(name,"reset-statistics")) {
            const im_event keys[] = {{.kind=IM_KEY_DOWN,.key=9}, {.kind=IM_KEY_DOWN,.key=13}};
            for (int i = 0; i < 2; i++) dialog_event(&v,&keys[i]);
            v.keyboard = false;
            if (v.dialog_kind != FORGETTING) return false;
        }
    }
    if (im_equal(name,"how-to-play") && !dialog_open(&v,RULES)) return false;
    if (im_equal(name,"settings") && !dialog_open(&v,SETTINGS)) return false;
    if (im_equal(name,"custom-board")) {
        if (!dialog_open(&v,CUSTOM_BOARD)) return false;
        custom_blur(&v);
    }
    if (im_equal(name,"custom-offer")) {
        Level crowded = {40,24,211};
        if (!game_ready(&v.game,crowded,CUSTOM,SQUARE,false)) return false;
        view_measure(&v);
        v.offer.owner = &v.game;
        v.offer.layout.size = (Level){40,24,180};
        v.offer.layout.first = 480;
        offer_show(&v,211,true);
    }
    if (im_equal(name,"practice-hint")) {
        hint_ask(&v);
        hint_act(&v,WHY);
        if (v.hint.stage != HINT_ACTION) return false;
    }
    if (im_equal(name,"end-game")) {
        Setup next = game_setup(&v);
        next.size = board_level(MEDIUM);
        next.level = MEDIUM;
        game_replace(&v,next,"Start a Medium game?");
    }
    /* The engine counts the first running second as 001. */
    b->elapsed = scene->seconds ? (scene->seconds-1)*1000 : 0;
    if (b->state >= CLEARED) result_show(&v,38,false);
    view_measure(&v);
    im_appearance system;
    im_appearance_defaults(&system);
    system.transparency_enabled = false;
    style_update(&v.style,&system,im_equal(theme,"dark") ? FORCE_DARK : FORCE_LIGHT);
    if (v.dialog.owner && v.dialog_kind == CUSTOM_BOARD) custom_sync_style(&v,system.reduced_animation);
    im_canvas canvas = {.width=(int)(v.width*percent/100),.height=(int)(v.height*percent/100),.scale=(float)percent/100};
    canvas.pixels = im_alloc((size_t)canvas.width*(size_t)canvas.height*sizeof(uint32_t));
    if (!canvas.pixels) return false;
    bool ok = view_draw(&v,&canvas,true,false,0) && save(&v,scene,theme,folder,&canvas);
    custom_close(&v);
    im_free(canvas.pixels);
    return ok;
}

int im_main(void) {
    int n = 0;
    char **args = im_args(&n);
    if (!args) return 1;
    int result = 2;
    int percent = 100;
    if (n == 9) percent = !im_equal(args[5],"--scale") ? 0 : im_equal(args[6],"100") ? 100 : im_equal(args[6],"200") ? 200 : 0;
    if ((n == 7 || n == 9) && percent && im_equal(args[1],"--design-state") && im_equal(args[3],"--theme") &&
        (im_equal(args[4],"dark") || im_equal(args[4],"light")) && im_equal(args[n-2],"--out") && *args[n-1]) {
        for (size_t i = 0; i < sizeof scenes/sizeof scenes[0]; i++)
            if (im_equal(args[2],scenes[i].name)) result = capture(&scenes[i],args[4],percent,args[n-1]) ? 0 : 1;
    }
    im_args_free(args);
    return result;
}
