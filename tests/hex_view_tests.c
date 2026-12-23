#include "board_view.h"
#include <impossible/file.h>
#include "png.h"
#include "path.h"

#define CHECK(test) do { if (!(test)) { im_print(#test "\n"); return 1; } } while (0)

static View v;
static im_window window;
static uint32_t pixels[1400*1600], fresh[1400*1600];

/* Compare client pixel centres with the six ideal CSS edges. All distances
   are in thousandths of a DIP multiplied by the number of quarter scales. */
static int polygon(int x, int y, int q, int width, int height) {
    int board = 38*width+35;
    int margin = board+28 < 360 ? 360-board : 28;
    int u = (2*x+1)*2000-(margin*500+8000)*q;
    int w = (2*y+1)*2000-110000*q;
    if (u < 0 || w < 0) return -1;
    for (int row = 0; row < height; row++) {
        int dy = w-33176*q*row;
        if (dy < 0 || dy > 41580*q) continue;
        int dx = u-19000*q*(row%2);
        if (dx < 0 || dx >= 38000*q*width) continue;
        int col = dx/(38000*q);
        dx -= col*38000*q;
        if (dx > 36000*q) continue;
        int vx[] = {18000,36000,36000,18000,0,0}, vy[] = {0,10395,31185,41580,31185,10395};
        int k;
        for (k = 0; k < 6; k++) {
            int j = (k+1)%6;
            if ((int64_t)(vx[j]-vx[k])*(dy-vy[k]*q) < (int64_t)(vy[j]-vy[k])*(dx-vx[k]*q)) break;
        }
        if (k == 6) return row*width+col;
    }
    return -1;
}

static int geometry(void) {
    uint32_t seed = 13;
    for (int shape = 0; shape < 4; shape++) {
        Level l = shape == 0 ? board_level(EASY) : shape == 1 ? board_level(MEDIUM) :
                  shape == 2 ? board_custom(8,8,5) : board_custom(40,24,5);
        CHECK(game_ready(&v.game,l,CUSTOM,HEXAGON,false));
        view_measure(&v);
        view_layout(&v);
        for (int q = 4; q <= 12; q++) {
            v.scale = q*IM_ONE/4;
            for (int i = 0; i < 28000; i++) {
                seed = seed*1664525u+1013904223u;
                int x = (int)((seed>>8)%(v.width*q/4+8))-4;
                seed = seed*1664525u+1013904223u;
                int y = (int)((seed>>8)%(v.height*q/4+8))-4;
                view_event(&window,&(im_event){.kind=IM_POINTER_MOVE,.x=x,.y=y});
                CHECK(v.tile_hover == polygon(x,y,q,l.width,l.height));
            }
        }
    }
    v.scale = IM_ONE;
    return 0;
}

static int changed_draws;

static int frame(int q) {
    im_canvas canvas = {.full_redraw=true,.width=(443*q+2)/4,.height=(501*q+2)/4,.scale=q*.25f,.pixels=pixels};
    v.retain = true;
    CHECK(view_draw(&v,&canvas,true,false,32));
    CHECK(v.cache && v.tile_draws <= 100);
    changed_draws = v.tile_draws;
    canvas.pixels = fresh;
    v.retain = false;
    CHECK(view_draw(&v,&canvas,true,false,32));
    CHECK(!memcmp(pixels,fresh,(size_t)canvas.width*canvas.height*sizeof *pixels));
    v.retain = true;
    /* The SDK may replace the destination without changing the scale or
       size. Reuse only the board cache, never the prior destination. */
    memset(fresh,0,(size_t)canvas.width*canvas.height*sizeof *fresh);
    CHECK(canvas.pixels != pixels);
    CHECK(view_draw(&v,&canvas,true,false,32) && v.tile_draws == 0);
    CHECK(!memcmp(pixels,fresh,(size_t)canvas.width*canvas.height*sizeof *pixels));
    return 0;
}

static int feedback(void) {
    CHECK(game_ready(&v.game,board_level(EASY),EASY,HEXAGON,false));
    view_measure(&v);
    CHECK(view_event(&window,&(im_event){.kind=IM_DPI_CHANGED}));
    for (int kind = 0; kind < 3; kind++) {
        im_event event = {.pointer_kind=kind,.pointer_id=kind,.x=40,.y=131};
        CHECK(!frame(4));
        uint32_t normal = pixels[131*443+40];
        event.kind = kind ? IM_TOUCH_MOVE : IM_POINTER_MOVE;
        view_event(&window,&event);
        CHECK(board_tile(&v,0).hover == (kind != IM_POINTER_KIND_TOUCH));
        CHECK(!frame(4));
        if (kind != IM_POINTER_KIND_TOUCH) CHECK(changed_draws > 0 && changed_draws < 100 && pixels[131*443+40] != normal);
        if (kind != IM_POINTER_KIND_TOUCH) {
            CHECK(!view_event(&window,&(im_event){.kind=IM_TOUCH_CANCEL,.pointer_id=88,
                                                  .pointer_kind=IM_POINTER_KIND_TOUCH}));
            CHECK(board_tile(&v,0).hover);
        }
        event.kind = kind ? IM_TOUCH_DOWN : IM_POINTER_DOWN;
        CHECK(view_event(&window,&event) && board_tile(&v,0).pressed);
        CHECK(!frame(4) && pixels[131*443+40] != normal);
        uint32_t pressed = pixels[131*443+40];
        event.kind = kind ? IM_TOUCH_MOVE : IM_POINTER_MOVE;
        event.x = 59;
        CHECK(view_event(&window,&event) && v.tile_hover < 0 && !board_tile(&v,0).pressed);
        CHECK(!frame(4) && pixels[131*443+40] == normal);
        event.x = 40;
        /* Re-entry can restore hover, never the cancelled action. */
        CHECK(view_event(&window,&event) && !board_tile(&v,0).pressed && v.cancelled);
        event.kind = IM_POINTER_LEAVE;
        CHECK(!view_event(&window,&event) && v.tile_held == 0);
        event.kind = kind ? IM_TOUCH_CANCEL : IM_POINTER_CANCEL;
        CHECK(view_event(&window,&event) && !v.held && v.tile_hover < 0);
        CHECK(!frame(4) && pixels[131*443+40] == normal);
        if (kind != IM_POINTER_KIND_TOUCH) {
            event.kind = kind ? IM_TOUCH_MOVE : IM_POINTER_MOVE;
            CHECK(view_event(&window,&event));
            event.kind = IM_POINTER_LEAVE;
            CHECK(view_event(&window,&event) && !frame(4) && pixels[131*443+40] == normal);
            event.kind = kind ? IM_TOUCH_MOVE : IM_POINTER_MOVE;
            CHECK(view_event(&window,&event) && board_tile(&v,0).hover);
        }
        CHECK(view_event(&window,&(im_event){.kind=IM_DPI_CHANGED}) && v.tile_hover < 0);
        for (int transition = 0; transition < 2; transition++) {
            event.kind = kind ? IM_TOUCH_DOWN : IM_POINTER_DOWN;
            v.tile_hint[0] = TILE_TARGET;
            CHECK(view_event(&window,&event) && v.tile_held == 0);
            CHECK(!frame(4) && pixels[131*443+40] == pressed);
            CHECK(view_event(&window,&(im_event){.kind=transition ? IM_DPI_CHANGED : IM_WINDOW_FOCUS_LOST}));
            CHECK(!v.held && !v.pressed && v.tile_hover < 0 && v.tile_held < 0);
            CHECK(!frame(4) && (pixels[131*443+40]&0xffffff) == (v.style.colour[MS_flag]&0xffffff));
            v.tile_hint[0] = TILE_NONE;
        }
        CHECK(view_event(&window,&(im_event){.kind=IM_KEY_DOWN,.key=9,.mods=IM_MOD_SHIFT}));
        CHECK(view_event(&window,&(im_event){.kind=IM_KEY_DOWN,.key=9}));
        CHECK(!frame(5) && board_tile(&v,0).focused);
        CHECK(view_event(&window,&(im_event){.kind=IM_WINDOW_FOCUS_LOST}));
        CHECK(!frame(4) && !board_tile(&v,0).focused);
    }
    v.game.cells[10].mark = FLAG;
    v.tile_hint[0] = TILE_TARGET;
    CHECK(!frame(4));
    v.game.cells[0].open = 1;
    v.tile_hint[0] = TILE_CLUE;
    CHECK(!frame(4));
    v.tile_hint[0] = TILE_NONE;
    CHECK(!frame(4));
    im_host host = v.host;
    v.host.alloc = NULL;
    CHECK(!view_draw(&v,&(im_canvas){.full_redraw=true,.width=443,.height=501,.scale=1,.pixels=pixels},true,false,32));
    v.host = host;
    CHECK(!frame(4));
    return 0;
}

/* Test-only contact sheet. Render isolated instances with the same paths,
   symbol grids and font as the live board. */
enum { W = 52, H = 58, COLS = 6, ROWS = 6, STRIDE = W*COLS };
static uint32_t sheet[STRIDE*H*ROWS];

static int examples(int light) {
    Board *b = &v.game.board;
    v.retain = false;
    b->count = b->width = 1;
    v.width = W;
    v.board_width = PX(W);
    im_surface s = {.pixels=pixels,.width=W,.height=H,.stride=W,.scale=IM_ONE,.palette=v.style.palette};
    uint32_t bg = v.style.colour[MS_surfaceTop] & 0xffffff;
    const Colour roles[] = {MS_one,MS_two,MS_three,MS_four,MS_flag,MS_cyan};
    for (int n = 0; n < 18; n++) {
        b->state = n >= 12 && n <= 14 ? LOST : READY;
        b->hit = n == 13 ? 0 : -1;
        b->cells[0] = (Cell){.open=n == 1 || (n >= 6 && n < 12) || n == 16,
            .number=n >= 6 && n < 12 ? n-5 : n == 16 ? 1 : 0,
            .mark=n == 4 || n == 14 ? FLAG : n == 5 ? QUESTION : NONE,.mine=n == 12 || n == 13};
        v.tile_hover = n == 2 || n == 3 ? 0 : -1;
        v.tile_held = n == 3 ? 0 : -1;
        v.pressed = n == 3 ? GRID : NO_CONTROL;
        v.focus = GRID;
        v.tile_focus = 0;
        v.keyboard = n == 15;
        v.tile_hint[0] = n == 16 ? TILE_CLUE : n == 17 ? TILE_TARGET : TILE_NONE;
        for (int i = 0; i < W*H; i++) pixels[i] = bg;
        v.page_width = s.width; v.page_height = s.height;
        CHECK(board_draw(&v,&s,BOARD_TOP,true));
        Tile t = board_tile(&v,0);
        CHECK(t.focused == (n == 15) && t.pressed == (n == 3));
        if (n == 4) CHECK(t.face == FLAGGED && t.ink == MS_boardFlag);
        if (n == 5) CHECK(t.face == UNCERTAIN && t.text[0] == '?');
        if (n == 12) CHECK(t.face == MINE && t.fill == MS_open);
        if (n == 13) CHECK(t.face == HIT && t.fill == MS_hit && t.ink == MS_hitText);
        if (n == 14) CHECK(t.face == WRONG && t.ink == MS_three);
        if (n == 12 || n == 13) {
            uint32_t fill = n == 12 ? fresh[W*H+29*W+14] : v.style.colour[MS_hit];
            CHECK((pixels[29*W+14]&0xffffff) == (fill&0xffffff));
            /* The central disc and the four spokes must contrast with the fill,
               including when primary text is translucent. */
            for (int j = -7; j <= 7; j++) {
                CHECK((pixels[29*W+26+j]&0xffffff) != (fill&0xffffff));
                CHECK((pixels[(29+j)*W+26]&0xffffff) != (fill&0xffffff));
            }
            CHECK(n != 13 || (pixels[29*W+26]&0xffffff) == (v.style.colour[MS_hitText]&0xffffff));
        }
        if (n == 15) {
            CHECK(pixels[29*W+7] != bg && pixels[29*W+8] != fresh[29*W+8]);
            CHECK(pixels[29*W+43] != fresh[29*W+43] && pixels[29*W+44] != bg);
        }
        if (n == 16) {
            uint32_t patch = bg;
            im_surface sample = {.width=1,.height=1,.stride=1,.scale=IM_ONE,.pixels=&patch};
            im_path_seg box[] = {{.cmd=IM_PATH_MOVE},{.cmd=IM_PATH_LINE,.x1=IM_ONE},
                {.cmd=IM_PATH_LINE,.x1=IM_ONE,.y1=IM_ONE},{.cmd=IM_PATH_LINE,.y1=IM_ONE},{.cmd=IM_PATH_CLOSE}};
            CHECK(im_path_fill_argb(&sample,im_host_allocator(&v.host),&(im_path_data){box,5,IM_FILL_NON_ZERO},
                                    (v.style.colour[MS_cyan]&0xffffff)|(89u<<24)));
            CHECK(patch != bg);
            CHECK((pixels[29*W+14]&0xffffff) == (patch&0xffffff));
        }
        if (n == 17) CHECK((pixels[29*W+26]&0xffffff) == (v.style.colour[MS_flag]&0xffffff));
        if (n == 1 || n == 0) memcpy(fresh+n*W*H,pixels,sizeof *fresh*W*H);
        if ((n >= 6 && n < 12) || n == 5 || n == 4 || n == 14) {
            uint32_t *base = fresh+(n >= 6 && n < 12 ? W*H : 0);
            im_surface reference = s;
            reference.pixels = fresh+2*W*H;
            memcpy(reference.pixels,base,sizeof *base*W*H);
            im_allocator memory = im_host_allocator(&v.host);
            if (n == 4 || n == 14) {
                uint32_t ink = v.style.colour[n == 4 ? MS_boardFlag : MS_three];
                im_fixed cy = PX(8)+(int64_t)PX(36)*1155/2000;
                CHECK(im_icon_draw_grid(&reference,memory,n == 4 ? IM_ICON_FLAG : IM_ICON_CLEAR,
                    n == 4 ? IM_ICON_FILLED : IM_ICON_REGULAR,IM_ICON_GRID_20,
                    (im_rect){PX(17),cy-PX(9),PX(35),cy+PX(9)},ink,ink,false));
            } else {
                const im_font *font = &v.faces.bold;
                uint16_t id = im_font_glyph_index(font,n == 5 ? '?' : '1'+n-6);
                im_glyph_metrics g;
                CHECK(id && im_font_glyph_metrics(font,id,&g));
                im_font_metrics m = im_font_get_metrics(font);
                im_fixed size = PX(36)*48/100;
                im_fixed x = (PX(W)-im_font_scale_units(font,g.advance_width,size))/2;
                im_fixed y = (PX(16)+(int64_t)PX(36)*1155/1000+im_font_scale_units(font,m.ascent+m.descent,size))/2;
                CHECK(im_font_draw_glyph(&reference,memory,font,id,x,y,size,
                                          v.style.colour[n == 5 ? MS_TextFillColorPrimary : roles[n-6]]));
            }
            CHECK(!memcmp(reference.pixels,pixels,W*H*sizeof *pixels));
        }
        int start = (light*3+n/COLS)*H*STRIDE+n%COLS*W;
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++)
            sheet[start+y*STRIDE+x] = pixels[y*W+x] | 0xff000000u;
    }
    for (int q = 4; q <= 6; q++) {
        s.scale = IM_ONE*q/4;
        s.width = s.stride = W*q/4;
        s.height = H*q/4;
        v.tile_hint[0] = TILE_TARGET;
        for (int i = 0; i < s.width*s.height; i++) pixels[i] = bg;
        v.page_width = s.width; v.page_height = s.height;
        CHECK(board_draw(&v,&s,BOARD_TOP,true));
        int partial = 0;
        for (int x = 9*q/4; x < 26*q/4; x++) for (int y = 8*q/4; y < 19*q/4; y++) {
            uint32_t c = pixels[y*s.stride+x]&0xffffff;
            if (c != bg && c != (v.style.colour[MS_flag]&0xffffff)) partial++;
        }
        CHECK(partial >= 12);
    }
    v.tile_hint[0] = TILE_NONE;
    return 0;
}

static int write_sheet(void) {
    im_allocator memory = im_host_allocator(&v.host);
    im_png_alloc alloc = {memory.alloc,memory.free,memory.ctx};
    im_image image = {STRIDE,H*ROWS,STRIDE*4,IM_PIXEL_BGRA8,(uint8_t *)sheet,sizeof sheet};
    uint8_t *bytes;
    size_t size;
    CHECK(im_png_encode(&image,NULL,&alloc,&bytes,&size) == IM_IMAGE_OK);
    im_result result = im_write("hexagon-states.png",bytes,size,false,"sheet");
    alloc.free(alloc.ctx,bytes,size);
    CHECK(result == IM_OK);
    return 0;
}

static int contrast(void) {
    im_appearance system = {0};
    system.palette.theme = IM_CONTRAST;
    system.palette.slot[IM_SLOT_COLOR_HIGHLIGHT] = 0xff112233;
    system.palette.slot[IM_SLOT_COLOR_HIGHLIGHT_TEXT] = 0xffeeddbb;
    system.palette.slot[IM_SLOT_COLOR_WINDOW_TEXT] = 0xffffffff;
    style_update(&v.style,&system,FOLLOW_SYSTEM);
    v.tile_hint[0] = TILE_TARGET;
    v.game.cells[0] = (Cell){.mark=QUESTION};
    im_surface s = {.pixels=pixels,.width=W,.height=H,.stride=W,.scale=IM_ONE,.palette=v.style.palette};
    v.page_width = s.width; v.page_height = s.height;
    CHECK(board_draw(&v,&s,BOARD_TOP,true));
    CHECK((pixels[29*W+14]&0xffffff) == 0x112233);
    CHECK(board_tile(&v,0).ink == MS_hitText);
    return 0;
}

int im_main(void) {
    CHECK(view_init(&v,&window,EASY,HEXAGON,false));
    CHECK(!geometry());
    for (int light = 0; light < 2; light++) {
        style_update(&v.style,&(im_appearance){0},light ? FORCE_LIGHT : FORCE_DARK);
        CHECK(!feedback());
        CHECK(!examples(light));
    }
    CHECK(!contrast());
    square_release(&v);
    if (im_has_argument(L"sheet")) CHECK(!write_sheet());
    return 0;
}
