#include "board_view.h"
#include <impossible/text.h>

#define CHECK(test) do { if (!(test)) { im_print(#test "\n"); return 1; } } while (0)

static View v;
static im_window window;
static uint32_t image[1600*1200], fresh[1600*1200];
static uint32_t seed = 12875;

static unsigned random_word(void) {
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
}

/* Scan the independently specified intervals in eighths of a pixel.
   This includes fractional centring on a minimum-width custom window. */
static int axis(int pixel, int twice_start, int count, int quarters) {
    int centre = pixel*8+4;
    for (int i = 0; i < count; i++) {
        int edge = (twice_start+78*i)*quarters;
        if (centre >= edge && centre < edge+72*quarters) return i;
    }
    return -1;
}

static int geometry(void) {
    for (int size = 0; size < 4; size++) {
        Level level = size == 0 ? board_level(EASY) : size == 1 ? board_level(MEDIUM) :
                      size == 2 ? board_custom(8,8,5) : board_custom(40,24,5);
        CHECK(game_ready(&v.game,level,CUSTOM,SQUARE,false));
        view_measure(&v);
        view_layout(&v);
        for (int q = 4; q <= 12; q++) {
            v.scale = q*IM_ONE/4;
            int start = v.width-39*level.width+3;
            for (int k = 0; k < 28000; k++) {
                int x = (int)(random_word()%(v.width*q/4+8))-4;
                int y = (int)(random_word()%(v.height*q/4+8))-4;
                int col = axis(x,start,level.width,q), row = axis(y,216,level.height,q);
                int expected = col < 0 || row < 0 ? -1 : row*level.width+col;
                view_event(&window,&(im_event){.kind=IM_POINTER_MOVE,.x=x,.y=y});
                CHECK(v.tile_hover == expected);
                if (expected >= 0) {
                    im_rect r = tile_box(&v,expected,v.scale,32);
                    CHECK(r.left == (start+78*col)*q*(IM_ONE/8) && r.top == (108+39*row)*q*(IM_ONE/4));
                    CHECK(r.right-r.left == PX(9*q) && r.bottom-r.top == PX(9*q));
                }
            }
        }
    }
    v.scale = IM_ONE;
    CHECK(tile_hit(&v,-1,108) == -1 && tile_hit(&v,20,107) == -1);
    CHECK(tile_hit(&v,20,108) == 0 && tile_hit(&v,56,108) == -1 && tile_hit(&v,59,108) == 1);
    v.tile_hover = -1;
    v.hover = NO_CONTROL;
    return 0;
}

static int compare(im_canvas canvas, bool active, bool backdrop) {
    canvas.pixels = image;
    CHECK(view_draw(&v,&canvas,active,backdrop,32));
    int draws = v.tile_draws;
    canvas.pixels = fresh;
    v.retain = false;
    CHECK(view_draw(&v,&canvas,active,backdrop,32));
    v.retain = true;
    v.tile_draws = draws;
    for (int i = 0; i < canvas.width*canvas.height; i++) CHECK(image[i] == fresh[i]);
    return 0;
}

static int faces(void) {
    CHECK(game_ready(&v.game,board_level(EASY),EASY,SQUARE,false));
    view_measure(&v);
    im_canvas canvas = {.full_redraw=true,.width=427,.height=541,.scale=1};
    Board *b = &v.game.board;
    im_appearance system = {0};
    for (int light = 0; light <= 1; light++) {
        style_update(&v.style,&system,light ? FORCE_LIGHT : FORCE_DARK);
        for (int q = 4; q <= 6; q++) {
            canvas.width = (427*q+2)/4; canvas.height = (541*q+2)/4; canvas.scale = q*.25f;
            for (int i = 0; i < 8; i++) b->cells[i] = (Cell){.open=1,.number=i+1};
            CHECK(!compare(canvas,true,false));
            const Colour roles[] = {MS_one,MS_two,MS_three,MS_four,MS_flag,MS_cyan,
                                    MS_TextFillColorPrimary,MS_TextFillColorSecondary};
            im_fixed size = PX(99)*q/20;
            im_font_metrics m = im_font_get_metrics(&v.faces.bold);
            im_surface s = {.pixels=fresh,.width=canvas.width,.height=canvas.height,
                            .stride=canvas.width,.scale=v.scale,.palette=v.style.palette};
            for (int i = 0; i < 8; i++) b->cells[i].number = 0;
            v.retain = false;
            CHECK(view_draw(&v,&(im_canvas){.full_redraw=true,.pixels=fresh,.width=s.width,.height=s.height,.scale=canvas.scale},true,false,32));
            v.retain = true;
            for (int i = 0; i < 8; i++) {
                im_rect r = tile_box(&v,i,s.scale,32);
                uint16_t glyph = im_font_glyph_index(&v.faces.bold,'1'+i);
                im_glyph_metrics g;
                CHECK(glyph && im_font_glyph_metrics(&v.faces.bold,glyph,&g));
                im_fixed x = (r.left+r.right-im_font_scale_units(&v.faces.bold,g.advance_width,size))/2;
                im_fixed y = (r.top+r.bottom+im_font_scale_units(&v.faces.bold,m.ascent+m.descent,size))/2-s.scale;
                CHECK(im_font_draw_glyph(&s,im_host_allocator(&v.host),&v.faces.bold,glyph,x,y,size,v.style.colour[roles[i]]));
            }
            for (int i = 0; i < s.width*s.height; i++) CHECK(image[i] == fresh[i]);
        }
    }
    return 0;
}

static int focus_pixels(void) {
    CHECK(game_ready(&v.game,board_level(EASY),EASY,SQUARE,false));
    view_measure(&v);
    style_update(&v.style,&(im_appearance){0},FORCE_DARK);
    v.focus = GRID;
    v.tile_focus = 43;
    for (int q = 4; q <= 12; q++) {
        im_canvas canvas = {.full_redraw=true,.width=(427*q+2)/4,.height=300*q/4,.scale=q*.25f,.pixels=fresh};
        v.keyboard = false;
        CHECK(view_draw(&v,&canvas,true,false,32));
        v.keyboard = true;
        canvas.pixels = image;
        CHECK(view_draw(&v,&canvas,true,false,32) && v.tile_draws == 1);
        im_surface target = {.pixels=fresh,.width=canvas.width,.height=canvas.height,.stride=canvas.width,
                             .scale=v.scale,.palette=v.style.palette};
        im_fixed unit = q*IM_ONE/4;
        im_rect expected = {137*unit,264*unit,173*unit,300*unit};
        im_radii corners = {5*unit,5*unit,5*unit,5*unit};
        im_stroke_argb(&target,expected,corners,2*unit,v.style.colour[MS_TextFillColorPrimary]);
        for (int i = 0; i < canvas.width*canvas.height; i++) CHECK(image[i] == fresh[i]);
    }
    CHECK(view_event(&window,&(im_event){.kind=IM_WINDOW_FOCUS_LOST}));
    CHECK(!v.keyboard);
    v.focus = NO_CONTROL;
    return 0;
}

static int dpi(void) {
    v.scale = IM_ONE;
    view_layout(&v);
    CHECK(view_event(&window,&(im_event){.kind=IM_POINTER_DOWN,.x=90,.y=120}));
    CHECK(v.tile_held == 1 && v.tile_hover == 1);
    CHECK(view_event(&window,&(im_event){.kind=IM_DPI_CHANGED,.dpi=144,.scale=1.5f}));
    CHECK(v.tile_held == -1 && v.tile_hover == -1 && !v.held && !v.pressed);
    return 0;
}

static int contrast(void) {
    im_appearance system = {0};
    system.palette.theme = IM_CONTRAST;
    for (int i = 0; i < IM_SLOT_COUNT; i++) system.palette.slot[i] = 0xff123400u+i;
    style_update(&v.style,&system,FOLLOW_SYSTEM);
    v.game.cells[1].open = 1;
    im_canvas canvas = {.full_redraw=true,.width=427,.height=541,.scale=1,.pixels=image};
    CHECK(view_draw(&v,&canvas,true,false,32));
    uint32_t outline = system.palette.slot[IM_SLOT_COLOR_BUTTON_TEXT]&0xffffff;
    uint32_t open = system.palette.slot[IM_SLOT_COLOR_WINDOW]&0xffffff;
    for (int i = 6; i < 30; i++) {
        int sides[] = {(108+i)*427+20,(108+i)*427+55,108*427+20+i,143*427+20+i};
        for (int j = 0; j < 4; j++) {
            CHECK((image[sides[j]]&0xffffff) == outline);
            CHECK((image[sides[j]+39]&0xffffff) == open);
        }
    }
    return 0;
}

/* A paint of the whole window, as it follows an event. */
static void paint_whole(im_window *window, im_canvas *canvas) {
    ((View *)window->user)->whole = true;
    view_paint(window,canvas);
}

static int transitions(void) {
    CHECK(game_ready(&v.game,board_level(EASY),EASY,SQUARE,false));
    view_measure(&v);
    im_canvas canvas = {.full_redraw=true,.width=427,.height=541,.scale=1,.pixels=image};
    Board *b = &v.game.board;
    window.active = true;
    paint_whole(&window,&canvas);
    CHECK(!window.failed && v.tile_draws == 100);
    paint_whole(&window,&canvas);
    CHECK(v.tile_draws == 0);
    canvas.pixels = fresh;
    paint_whole(&window,&canvas);
    CHECK(!window.failed && !v.tile_draws);
    for (int i = 0; i < canvas.width*canvas.height; i++) CHECK(fresh[i] == image[i]);
    canvas.pixels = image;
    window.backdrop_active = true;
    paint_whole(&window,&canvas);
    CHECK(!window.failed && v.tile_draws == 100);
    window.backdrop_active = false;
    paint_whole(&window,&canvas);
    CHECK(!window.failed && v.tile_draws == 100);
    uint32_t resting = image[108*427+38];
    v.focus = GRID;
    v.tile_focus = 0;
    v.keyboard = true;
    paint_whole(&window,&canvas);
    CHECK(!window.failed && v.tile_draws == 1 && image[108*427+38] != resting);
    CHECK(view_event(&window,&(im_event){.kind=IM_WINDOW_FOCUS_LOST}));
    paint_whole(&window,&canvas);
    CHECK(!window.failed && v.tile_draws == 1 && image[108*427+38] == resting);
    /* The SDK latches failure on the affected window. Use a separate
       host record for that paint and retry with the same view and cache. */
    im_window failed = window;
    im_host saved_host = v.host;
    v.host.alloc = NULL;
    canvas.pixels = fresh; /* where there is no picture yet, so that all of it is due */
    paint_whole(&failed,&canvas);
    canvas.pixels = image;
    CHECK(failed.failed && v.failed && !v.cache);
    v.host = saved_host;
    paint_whole(&window,&canvas);
    CHECK(!window.failed && !v.failed && v.tile_draws == 100 && image[108*427+38] == resting);
    paint_whole(&window,&canvas);
    CHECK(!window.failed && !v.tile_draws);
    window.active = false;
    paint_whole(&window,&canvas);
    CHECK(v.tile_draws == 100);
    window.active = true;
    style_update(&v.style,&(im_appearance){0},FORCE_DARK);
    CHECK(!compare(canvas,true,false));
    unsigned centre = 126*427+38, edge = 108*427+38;
    uint32_t normal = image[centre], border = image[edge];
    CHECK(view_event(&window,&(im_event){.kind=IM_POINTER_MOVE,.x=38,.y=126}));
    CHECK(!compare(canvas,true,false) && v.tile_draws == 1 && image[centre] != normal && image[edge] != border);
    im_event leave = {.kind=IM_POINTER_LEAVE};
    CHECK(view_event(&window,&leave));
    CHECK(!v.hover && v.tile_hover == -1 && !view_event(&window,&leave));
    CHECK(!compare(canvas,true,false) && v.tile_draws == 1 && image[centre] == normal && image[edge] == border);
    im_event pen = {.kind=IM_TOUCH_MOVE,.pointer_kind=IM_POINTER_KIND_PEN,.pointer_id=17,.x=38,.y=126};
    CHECK(view_event(&window,&pen));
    CHECK(!compare(canvas,true,false) && v.tile_draws == 1 && image[centre] != normal);
    /* A marked square stays covered on pen release, so the same hover
       and leave pixels can be compared after play is wired. */
    CHECK(game_move(&v.game,0,MARK,0));
    CHECK(!compare(canvas,true,false) && image[edge] != border);
    uint32_t hovered = image[edge];
    pen.kind = IM_TOUCH_DOWN;
    CHECK(view_event(&window,&pen));
    CHECK(!compare(canvas,true,false) && v.tile_draws == 1 && image[edge] != hovered);
    pen.kind = IM_TOUCH_UP;
    CHECK(view_event(&window,&pen));
    CHECK(!compare(canvas,true,false) && v.tile_draws == 1 && image[edge] == hovered);
    CHECK(!view_event(&window,&leave) && v.tile_hover == 0);
    CHECK(v.game.cells[0].mark == FLAG && v.game.board.state == READY);
    CHECK(game_ready(&v.game,board_level(EASY),EASY,SQUARE,false));
    pen.kind = IM_POINTER_LEAVE;
    CHECK(view_event(&window,&pen));
    CHECK(!compare(canvas,true,false) && v.tile_draws == 1 && image[centre] == normal);
    CHECK(view_event(&window,&(im_event){.kind=IM_POINTER_MOVE,.x=38,.y=126}));
    CHECK(!compare(canvas,true,false) && v.tile_draws == 1 && image[edge] != border);
    CHECK(view_event(&window,&(im_event){.kind=IM_POINTER_DOWN,.x=38,.y=126}));
    CHECK(!compare(canvas,true,false) && v.tile_draws == 1 && image[centre] != normal);
    CHECK(!view_event(&window,&leave) && v.tile_held == 0 && v.pressed == GRID);
    CHECK(!compare(canvas,true,false) && !v.tile_draws && image[centre] != normal);
    CHECK(view_event(&window,&(im_event){.kind=IM_POINTER_MOVE,.x=8,.y=126}));
    CHECK(!compare(canvas,true,false) && image[centre] == normal);
    CHECK(view_event(&window,&(im_event){.kind=IM_POINTER_CANCEL}));
    CHECK(view_event(&window,&(im_event){.kind=IM_KEY_DOWN,.mods=IM_MOD_SHIFT,.key=9}));
    CHECK(view_event(&window,&(im_event){.kind=IM_KEY_DOWN,.key=9}));
    CHECK(!compare(canvas,true,false) && v.focus == GRID && image[edge] != border);
    CHECK(view_event(&window,&(im_event){.kind=IM_WINDOW_ACTIVE_CHANGED,.active=false}));
    CHECK(!compare(canvas,true,false) && v.tile_draws == 1 && image[edge] == border);
    CHECK(board_move(b,0,MARK,1,0) && board_move(b,0,MARK,1,0));
    CHECK(!compare(canvas,true,false) && v.tile_draws == 1);
    b->cells[0].mark = NONE;
    canvas.pixels = fresh;
    v.retain = false;
    CHECK(view_draw(&v,&canvas,true,false,32));
    v.retain = true;
    im_surface blank = {.pixels=fresh,.width=427,.height=541,.stride=427,.scale=IM_ONE,.palette=v.style.palette};
    const im_font *bold = &v.faces.bold;
    uint16_t question = im_font_glyph_index(bold,'?');
    im_glyph_metrics glyph;
    CHECK(question && im_font_glyph_metrics(bold,question,&glyph));
    im_font_metrics metrics = im_font_get_metrics(bold);
    im_fixed size = PX(99)/5;
    im_fixed x = PX(38)-im_font_scale_units(bold,glyph.advance_width,size)/2;
    im_fixed y = PX(126)+im_font_scale_units(bold,metrics.ascent+metrics.descent,size)/2;
    CHECK(im_font_draw_glyph(&blank,im_host_allocator(&v.host),bold,question,x,y,size,
                             v.style.colour[MS_TextFillColorPrimary]));
    for (int row = 108; row < 144; row++) for (int col = 20; col < 56; col++)
        CHECK(image[row*427+col] == fresh[row*427+col]);
    b->state = LOST;
    b->cells[0].mark = FLAG;
    CHECK(!compare(canvas,true,false) && board_tile(&v,0).face == WRONG);
    b->cells[0].mark = NONE;
    canvas.pixels = fresh;
    v.retain = false;
    CHECK(view_draw(&v,&canvas,true,false,32));
    v.retain = true;
    im_surface target = {.pixels=fresh,.width=427,.height=541,.stride=427,.scale=IM_ONE,.palette=v.style.palette};
    uint32_t ink = v.style.colour[MS_three];
    CHECK(im_icon_draw_grid(&target,im_host_allocator(&v.host),IM_ICON_CLEAR,IM_ICON_REGULAR,IM_ICON_GRID_20,
                            (im_rect){PX(29),PX(117),PX(47),PX(135)},ink,ink,false));
    for (int y = 108; y < 144; y++) for (int x = 20; x < 56; x++)
        CHECK(image[y*427+x] == fresh[y*427+x]);
    /* Failure before the board or during a tile draw must discard cached pixels. */
    im_host host = v.host;
    v.host.alloc = NULL;
    b->cells[1].mine = 1;
    CHECK(!board_draw(&v,&target,32,true) && !v.cache);
    v.host = host;
    CHECK(!compare(canvas,true,false) && v.tile_draws == 100);
    v.host.alloc = NULL;
    CHECK(!view_draw(&v,&canvas,true,false,32) && !v.cache);
    v.host = host;
    CHECK(!compare(canvas,true,false) && v.tile_draws == 100);
    v.style.transparency = true;
    CHECK(!compare(canvas,true,true) && v.tile_draws == 100);
    v.style.transparency = false;
    CHECK(!compare(canvas,true,true) && v.tile_draws == 100);
    CHECK(!compare(canvas,true,true) && v.tile_draws == 0);
    CHECK(game_ready(&v.game,board_custom(40,24,5),CUSTOM,SQUARE,false));
    view_measure(&v);
    for (int i = 0; i < 960; i++) CHECK(board_move(b,i,MARK,0,0));
    CHECK(!compare((im_canvas){.full_redraw=true,.width=v.width,.height=v.height-32,.scale=1},true,false));
    CHECK(v.tile_draws == 960 && !v.failed);
    return 0;
}

static int games(void) {
    for (int game = 0; game < 1000; game++) {
        uint8_t mines[64] = {0};
        for (int i = 0; i < 10;) {
            unsigned j = random_word()%64;
            if (!mines[j]) { mines[j] = 1; i++; }
        }
        Board *b = &v.game.board;
        CHECK(board_init(b,SQUARE,8,8,v.game.cells,960,mines,64));
        view_measure(&v);
        im_canvas canvas = {.full_redraw=true,.width=v.width,.height=v.height-32,.scale=1};
        int first = random_word()%64;
        while (mines[first]) first = (first+1)%64;
        CHECK(board_move(b,first,OPEN,1,0));
        CHECK(!compare(canvas,true,false));
        int flagged = random_word()%64;
        while (!mines[flagged]) flagged = (flagged+1)%64;
        CHECK(board_move(b,flagged,MARK,1,1));
        CHECK(!compare(canvas,true,false) && v.tile_draws == 1);
        CHECK(board_move(b,flagged,MARK,1,2));
        CHECK(!compare(canvas,true,false) && v.tile_draws == 1);
        int next = random_word()%64;
        while (b->state == PLAYING) {
            while (mines[next] || b->cells[next].open) next = (next+1)%64;
            CHECK(board_move(b,next,OPEN,1,3));
            if (game%2 && b->state == PLAYING) {
                CHECK(!compare(canvas,true,false));
                CHECK(board_move(b,flagged,OPEN,1,4));
            }
        }
        CHECK(b->state == LOST || b->state == CLEARED);
        CHECK(!compare(canvas,true,false));
        CHECK(v.tile_draws < 64);
    }
    return 0;
}

int im_main(void) {
    CHECK(view_init(&v,&window,EASY,SQUARE,false));
    CHECK(!geometry());
    CHECK(!focus_pixels());
    CHECK(!contrast());
    CHECK(!dpi());
    CHECK(!faces());
    CHECK(!transitions());
    CHECK(!games());
    square_release(&v);
    return 0;
}
