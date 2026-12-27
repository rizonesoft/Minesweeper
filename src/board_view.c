#include "board_view.h"
#include "motion.h"
#include "play.h"
#include "zoom.h"
#include "layer.h"
#include "path.h"


static im_fixed device(im_fixed x, im_fixed scale) {
    return (im_fixed)(((int64_t)x*scale+IM_ONE/2)>>16);
}

static im_fixed mul_z(im_fixed x, im_fixed z) {
    if (z == IM_ONE) return x;
    int64_t p = (int64_t)x*z;
    return (im_fixed)(p >= 0 ? (p+IM_ONE/2)/IM_ONE : (p-IM_ONE/2)/IM_ONE);
}

static im_fixed hex_scaled(int64_t hval, im_fixed z, im_fixed scale) {
    if (z == IM_ONE) return (im_fixed)(hval*scale/4000);
    int64_t zoomed = (hval*z+IM_ONE/2)/IM_ONE;
    return (im_fixed)(zoomed*scale/4000);
}

im_rect tile_box(const View *v, int i, im_fixed scale, int title) {
    const Board *b = &v->game.board;
    if (i < 0 || i >= b->count || !b->width) return (im_rect){0};
    int base = zoom_base_side(v);
    im_fixed z = zoom_scale(v), ox = 0, oy = 0;
    zoom_content_origin(v,&ox,&oy);
    im_fixed left = PX(v->left), top = PX(v->top);
    if (b->shape == HEXAGON) {
        HexBox h;
        if (!hex_box(b->width,b->count,base,i,&h)) return (im_rect){0};
        im_fixed x = ox+mul_z(PX(HEX_PAD),z);
        im_fixed y = oy-PX(title)+mul_z(PX(HEX_PAD),z);
        im_fixed dx = device(x,scale), dy = device(y,scale);
        return (im_rect){dx+hex_scaled(h.x,z,scale)-left,
                         dy+hex_scaled(h.y,z,scale)-top,
                         dx+hex_scaled((int64_t)h.x+h.w,z,scale)-left,
                         dy+hex_scaled((int64_t)h.y+h.h,z,scale)-top};
    }
    int step = base+GAP;
    im_fixed x = ox+mul_z(PX(PAD+step*(i%b->width)),z);
    im_fixed y = oy-PX(title)+mul_z(PX(PAD+step*(i/b->width)),z);
    im_fixed side = mul_z(PX(base),z);
    return (im_rect){device(x,scale)-left,device(y,scale)-top,device(x+side,scale)-left,device(y+side,scale)-top};
}

static bool hit_in_wrap(const View *v, im_fixed cx, im_fixed cy) {
    im_rect vp = zoom_tile_viewport(v);
    if (!v->pane_ready || vp.right <= vp.left || vp.bottom <= vp.top) return true;
    im_rect wr = {device(vp.left,v->scale)-PX(v->left),
                  device(vp.top-PX(32),v->scale)-PX(v->top),
                  device(vp.right,v->scale)-PX(v->left),
                  device(vp.bottom-PX(32),v->scale)-PX(v->top)};
    return cx >= wr.left && cx < wr.right && cy >= wr.top && cy < wr.bottom;
}

int tile_hit(const View *v, int x, int y) {
    const Board *b = &v->game.board;
    if (b->paused || x < 0 || y < 0 || x >= 32767 || y >= 32767 || v->scale < IM_ONE || v->scale > PX(6) || !b->width) return -1;
    im_fixed cx = PX(x)+IM_ONE/2, cy = PX(y)+IM_ONE/2;
    if (!hit_in_wrap(v,cx,cy)) return -1;
    int base = zoom_base_side(v);
    im_fixed z = zoom_scale(v);
    im_rect first = tile_box(v,0,v->scale,32);
    if (cx < first.left || cy < first.top) return -1;
    if (b->shape == HEXAGON) {
        int64_t dx = (int64_t)cx-first.left, dy = (int64_t)cy-first.top;
        if (z != IM_ONE) {
            dx = (dx*IM_ONE+z/2)/z;
            dy = (dy*IM_ONE+z/2)/z;
        }
        return hex_hit_scaled(b->width,b->count,base,dx*4000,dy*4000,v->scale);
    }
    int step = base+GAP;
    int64_t step_px = (int64_t)step*v->scale;
    if (z != IM_ONE) step_px = (step_px*z+IM_ONE/2)/IM_ONE;
    if (step_px < 1) return -1;
    int rows = b->count/b->width;
    int col = (int)(((int64_t)cx-first.left)/step_px);
    int row = (int)(((int64_t)cy-first.top)/step_px);
    for (int dr = -1; dr <= 1; dr++) for (int dc = -1; dc <= 1; dc++) {
        int r = row+dr, c = col+dc;
        if (r < 0 || r >= rows || c < 0 || c >= b->width) continue;
        int i = r*b->width+c;
        im_rect tile = tile_box(v,i,v->scale,32);
        if (cx >= tile.left && cx < tile.right && cy >= tile.top && cy < tile.bottom) return i;
    }
    return -1;
}

Tile tile_look(Face face, int number) {
    static const Colour colours[] = {MS_TextFillColorPrimary,MS_one,MS_two,MS_three,MS_four,
                                     MS_flag,MS_cyan,MS_TextFillColorPrimary,MS_TextFillColorSecondary};
    static const char *const digits[] = {"Empty","1","2","3","4","5","6","7","8"};
    Tile t = {.face=face,.ink=colours[0],.fill=MS_t1,.name="Covered",.share=MOVED};
    switch (face) {
    case DIGIT:
        t.number = number;
        t.name = digits[number];
        if (number) t.text = t.name;
        t.ink = colours[number];
        t.fill = MS_open;
        break;
    case FLAGGED: t.name = "Flag"; t.ink = MS_boardFlag; break;
    case UNCERTAIN: t.name = "Question"; t.text = "?"; break;
    case HIT: t.name = "Mine"; t.ink = MS_hitText; t.fill = MS_hit; break;
    case MINE: t.name = "Mine"; t.fill = MS_open; break;
    case WRONG: t.name = "Wrong flag"; t.ink = MS_three; break;
    case COVERED: break;
    }
    return t;
}

Tile tile_state(const View *v, Tile t) {
    t.hover = t.hover && t.fill == MS_t1;
    t.pressed = t.pressed && t.fill == MS_t1;
    if (t.pressed) {
        t.fill = MS_open;
        t.hint = TILE_NONE;
    }
    if (t.hint == TILE_TARGET && v->game.board.shape == HEXAGON && v->style.palette.theme == IM_CONTRAST) t.ink = MS_hitText;
    return t;
}

Tile board_tile(const View *v, int i) {
    const Board *b = &v->game.board;
    if (b->paused) return (Tile){0};
    Tile t = tile_look(board_face(b,i),b->cells[i].number);
    t.hint = v->tile_hint[i];
    t.focused = v->keyboard && v->focus == GRID && i == v->tile_focus;
    t.hover = i == v->tile_hover && b->state <= PLAYING;
    t.pressed = b->state <= PLAYING && play_pressed(v,i);
    return tile_state(v,t);
}

static im_radii rounded(im_fixed radius) {
    return (im_radii){radius,radius,radius,radius};
}

/* The board's mine from the approved preview, in its 20 unit view box. */
static bool mine(im_surface *s, im_allocator memory, im_rect r, uint32_t ink) {
    const int ends[][4] = {{100,12,100,188},{12,100,188,100},{38,38,162,162},{162,38,38,162}};
    im_path_seg lines[8] = {0};
    im_fixed size = r.right-r.left;
    for (int i = 0; i < 8; i++) {
        lines[i].cmd = i%2 ? IM_PATH_LINE : IM_PATH_MOVE;
        lines[i].x1 = r.left+size*ends[i/2][i%2*2]/200;
        lines[i].y1 = r.top+size*ends[i/2][i%2*2+1]/200;
    }
    im_path_data path = {lines,8,IM_FILL_NON_ZERO};
    im_stroke_style stroke = {.thickness=size*17/200,.start_cap=IM_CAP_ROUND,.end_cap=IM_CAP_ROUND};
    if (!im_path_stroke_argb(s,memory,&path,&stroke,ink)) return false;
    im_fill_argb(s,im_inset(r,size*44/200),rounded(size*56/200),ink);
    return true;
}

static uint32_t brighter(uint32_t c) {
    uint32_t result = c & (255u<<24);
    for (int shift = 0; shift < 24; shift += 8) {
        uint32_t n = (((c>>shift)&255)*112+50)/100;
        result |= (n > 255 ? 255 : n)<<shift;
    }
    return result;
}

/* At one pixel per DIP the lower bevel uses a quarter-pixel contour
   to follow the preview's inset shadow. Higher scales use smooth arcs. */
static bool tile_top(im_surface *s, im_allocator memory, im_rect r, const im_linear_gradient *gradient) {
    im_fixed a = TILE_RADIUS*s->scale;
    im_fixed b = 7*a/20, c = 9*a/10;
    im_fixed x = r.left+a, y = r.bottom-a, z = r.right-a;
    im_path_seg points[] = {
        {.cmd=IM_PATH_MOVE,.x1=r.left,.y1=r.top+a},
        {.cmd=IM_PATH_ARC,.x1=a,.y1=a,.x2=x,.y2=r.top,.sweep=true},
        {.cmd=IM_PATH_LINE,.x1=z,.y1=r.top},
        {.cmd=IM_PATH_ARC,.x1=a,.y1=a,.x2=r.right,.y2=r.top+a,.sweep=true},
        {.cmd=IM_PATH_LINE,.x1=r.right,.y1=y},
        {.cmd=IM_PATH_LINE,.x1=z+4*a/5,.y1=y+3*a/5},
        {.cmd=IM_PATH_LINE,.x1=z+11*a/20,.y1=y+4*a/5},
        {.cmd=IM_PATH_LINE,.x1=z+b,.y1=y+c},
        {.cmd=IM_PATH_LINE,.x1=z,.y1=y+a},
        {.cmd=IM_PATH_LINE,.x1=x,.y1=y+a},
        {.cmd=IM_PATH_LINE,.x1=x-b,.y1=y+c},
        {.cmd=IM_PATH_LINE,.x1=x-11*a/20,.y1=y+4*a/5},
        {.cmd=IM_PATH_LINE,.x1=x-4*a/5,.y1=y+3*a/5},
        {.cmd=IM_PATH_LINE,.x1=r.left,.y1=y},
        {.cmd=IM_PATH_CLOSE}
    };
    im_path_data path = {points,sizeof points/sizeof *points,IM_FILL_NON_ZERO};
    return im_gradient_fill_path_linear(s,memory,&path,gradient);
}

/* Staggered rows overlap in their bounding boxes. Draw their paths
   directly, without copying any rectangular square-cache patches. */
static bool hex_background(View *v, im_surface *s, Tile t, im_rect r) {
    im_fixed q = (r.bottom-r.top)/4, mid = (r.left+r.right)/2;
    im_path_seg corners[] = {
        {.cmd=IM_PATH_MOVE,.x1=mid,.y1=r.top},
        {.cmd=IM_PATH_LINE,.x1=r.right,.y1=r.top+q},
        {.cmd=IM_PATH_LINE,.x1=r.right,.y1=r.bottom-q},
        {.cmd=IM_PATH_LINE,.x1=mid,.y1=r.bottom},
        {.cmd=IM_PATH_LINE,.x1=r.left,.y1=r.bottom-q},
        {.cmd=IM_PATH_LINE,.x1=r.left,.y1=r.top+q},
        {.cmd=IM_PATH_CLOSE}
    };
    im_path_data path = {corners,7,IM_FILL_NON_ZERO};
    im_allocator memory = im_host_allocator(&v->host);
    const uint32_t *c = v->style.colour;
    bool contrast = s->palette.theme == IM_CONTRAST;
    if (t.hint) {
        uint32_t fill = c[t.hint == TILE_TARGET && !contrast ? MS_flag : MS_cyan];
        if (t.hint == TILE_CLUE) fill = (fill & (UINT32_MAX>>8)) | (89u<<24);
        if (!im_path_fill_argb(s,memory,&path,fill)) return false;
    } else if (t.fill == MS_t1 && !contrast) {
        /* The preview clips the rectangular inset shadows to the polygon. */
        im_gradient_stop face[] = {{0,c[MS_t1]},{IM_ONE,c[MS_t2]}};
        im_fixed top = (int64_t)s->scale*IM_ONE/(r.bottom-r.top);
        im_fixed bottom = IM_ONE-top*(s->palette.theme == IM_LIGHT ? 2 : 3);
        im_gradient_stop highlight[] = {{0,c[MS_t1]},{IM_ONE,c[MS_tileEdge] | (255u<<24)}};
        uint32_t edge = im_gradient_sample_stops(highlight,2,IM_SPREAD_PAD,
                                                 (int64_t)(c[MS_tileEdge]>>24)*(1<<30)/255);
        im_gradient_stop stops[] = {
            {0,edge},{top,edge},
            {top,im_gradient_sample_stops(face,2,IM_SPREAD_PAD,(int64_t)top<<14)},
            {bottom,im_gradient_sample_stops(face,2,IM_SPREAD_PAD,(int64_t)bottom<<14)},
            {bottom,c[MS_shade]},{IM_ONE,c[MS_shade]}
        };
        im_linear_gradient gradient = {.end_y=IM_ONE,.stops=stops,.stop_count=6};
        if (t.hover) {
            face[0].argb = brighter(face[0].argb);
            face[1].argb = brighter(face[1].argb);
            gradient.stops = face;
            gradient.stop_count = 2;
        }
        if (!im_gradient_fill_path_linear(s,memory,&path,&gradient)) return false;
    } else if (!im_path_fill_argb(s,memory,&path,c[t.fill])) return false;
    if (t.focused || (t.hover && !t.pressed) || (contrast && t.fill == MS_t1)) {
        uint32_t edge = c[t.focused ? MS_TextFillColorPrimary : t.hover ? MS_cyan : MS_tileEdge];
        im_stroke_style stroke = {.thickness=(t.focused ? 2 : 1)*s->scale,.line_join=IM_JOIN_ROUND};
        if (!im_path_stroke_argb(s,memory,&path,&stroke,edge)) return false;
    }
    return true;
}

static bool paint_tile(View *v, im_surface *s, Tile t, im_rect r) {
    im_fixed scale = s->scale;
    im_fixed z = zoom_scale(v);
    im_fixed rad = mul_z(TILE_RADIUS*scale,z);
    im_radii radii = rounded(rad);
    const uint32_t *c = v->style.colour;
    bool hex = v->game.board.shape == HEXAGON;
    if (hex) {
        if (!hex_background(v,s,t,r)) return false;
    } else if (t.fill == MS_t1 && s->palette.theme == IM_CONTRAST) {
        im_fill_argb(s,r,radii,c[MS_t1]);
        if (!t.hint) im_stroke_argb(s,r,radii,scale,c[t.hover ? MS_cyan : MS_tileEdge]);
    } else if (t.fill == MS_t1) {
        bool brighten = t.hover;
        im_gradient_stop stops[] = {{0,brighten ? brighter(c[MS_t1]) : c[MS_t1]},
                                    {IM_ONE,brighten ? brighter(c[MS_t2]) : c[MS_t2]}};
        im_linear_gradient gradient = {.end_y=IM_ONE,.stops=stops,.stop_count=2};
        if (t.hint) im_gradient_fill_rect_linear(s,r,radii,&gradient);
        else if (t.hover) {
            im_gradient_fill_rect_linear(s,r,radii,&gradient);
            im_stroke_argb(s,r,radii,scale,c[MS_cyan]);
        } else {
            /* An inset shadow follows the same corner arc shifted up.
               Keep the gradient anchored to the original tile height. */
            int depth = s->palette.theme == IM_LIGHT ? 2 : 3;
            im_fill_argb(s,r,radii,c[MS_shade]);
            im_rect top = r;
            top.bottom -= depth*scale;
            im_fixed th = r.bottom-r.top, top_h = top.bottom-top.top;
            gradient.end_y = top_h > 0 ? (im_fixed)((int64_t)th*IM_ONE/top_h) : IM_ONE;
            if (scale > IM_ONE || z != IM_ONE || zoom_base_side(v) != SIDE) im_gradient_fill_rect_linear(s,top,radii,&gradient);
            else if (!tile_top(s,im_host_allocator(&v->host),top,&gradient)) return false;
            im_stroke_edges_argb(s,r,radii,0,scale,0,0,c[MS_tileEdge]);
        }
    } else im_fill_argb(s,r,radii,c[t.fill]);
    if (!hex && t.hint) {
        /* It takes the place of the edge and the shade, inside the focus. */
        int inset = t.focused ? 2 : 0, width = t.hint == TILE_TARGET ? 3 : 2;
        /* A stroke's radius is that of its middle, the page's that of its edge. */
        im_stroke_argb(s,im_inset(r,inset*scale),rounded(rad-inset*scale-width*scale/2),width*scale,
                       c[t.hint == TILE_TARGET ? MS_flag : MS_cyan]);
    }
    if (!hex && t.focused) im_stroke_argb(s,r,radii,2*scale,c[MS_TextFillColorPrimary]);
    im_allocator memory = im_host_allocator(&v->host);
    uint32_t ink = c[t.ink];
    im_rect icon = tile_symbol(r);
    if (t.face == HIT || t.face == MINE) return mine(s,memory,icon,ink);
    if (t.face == FLAGGED || t.face == WRONG) {
        im_surface target = *s;
        target.scale = IM_ONE;
        bool flag = t.face == FLAGGED;
        return im_icon_draw_grid(&target,memory,flag ? IM_ICON_FLAG : IM_ICON_CLEAR,
                                 flag ? IM_ICON_FILLED : IM_ICON_REGULAR,IM_ICON_GRID_20,icon,ink,ink,false);
    }
    if (!t.text) return true;
    const im_font *font = &v->faces.bold;
    uint16_t id = im_font_glyph_index(font,(unsigned)*t.text);
    im_glyph_metrics glyph;
    if (!id || !im_font_glyph_metrics(font,id,&glyph)) return false;
    im_fixed size = tile_type(v,r);
    im_font_metrics line = im_font_get_metrics(font);
    im_fixed x = (r.left+r.right-im_font_scale_units(font,glyph.advance_width,size))/2;
    im_fixed y = (r.top+r.bottom+im_font_scale_units(font,line.ascent+line.descent,size))/2;
    /* Square digits sit one DIP above the font line centre in the design. */
    if (v->game.board.shape == SQUARE && t.number) y -= s->scale;
    return im_font_draw_glyph(s,memory,font,id,x,y,size,ink);
}

/* The SDK supplies a fresh target for each paint. Retain the visible tile
   pixels separately so the shell can repaint without rasterising the board. */
struct BoardCache {
    int width, height, title, columns, rows, tile_size;
    size_t capacity;
    bool active, backdrop, transparency;
    Shape shape;
    im_fixed scale, zoom, ox, oy;
    uint32_t colours[MS_COUNT];
    Tile tiles[CAPACITY];
    uint32_t pixels[];
};

/* Both pictures of a square that is on its way, painted once on the bare
   ground, and which pixels are the square's own. */
struct Fade {
    Tile now;
    int left, top, width, height; /* in the page */
    uint8_t *own;
    uint32_t pixels[]; /* the one before, then the new one */
};

static void fade_free(View *v, int index) {
    im_free(v->motion.fading[index]);
    v->motion.fading[index] = NULL;
}

void square_release(View *v) {
    im_free(v->cache);
    v->cache = NULL;
    for (int i = 0; i < CAPACITY; i++) fade_free(v,i);
}

/* Pixels of the page, wherever those that are drawn begin. */
typedef struct { int left, top, right, bottom; } Span;

static Span page_span(const View *v, im_rect r, im_fixed edge) {
    int64_t x = PX((int64_t)v->left), y = PX((int64_t)v->top);
    Span a = {(int)((r.left+x-edge)/IM_ONE),(int)((r.top+y-edge)/IM_ONE),
              (int)((r.right+x+edge+IM_ONE-1)/IM_ONE),(int)((r.bottom+y+edge+IM_ONE-1)/IM_ONE)};
    if (a.left < 0) a.left = 0;
    if (a.top < 0) a.top = 0;
    if (a.right > v->page_width) a.right = v->page_width;
    if (a.bottom > v->page_height) a.bottom = v->page_height;
    return a;
}

static bool empty(Span a) { return a.left >= a.right || a.top >= a.bottom; }

/* What of it is drawn now. */
static Span drawn_span(const View *v, const im_surface *s, Span a) {
    if (a.left < v->left) a.left = v->left;
    if (a.top < v->top) a.top = v->top;
    if (a.right > v->left+s->width) a.right = v->left+s->width;
    if (a.bottom > v->top+s->height) a.bottom = v->top+s->height;
    return a;
}

static bool drawn_whole(const View *v, const im_surface *s, Span a) {
    Span b = drawn_span(v,s,a);
    return a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom;
}

/* Only for a pixel that is drawn: another has no address. */
static uint32_t *live_at(const View *v, const im_surface *s, uint32_t *out, int x, int y) {
    return out+(ptrdiff_t)(y-v->top)*s->stride+x-v->left;
}

static Span clip_to_wrap(const View *v, const im_surface *s, int title, Span a) {
    im_rect vp = zoom_tile_viewport(v);
    if (!zoom_scrollable(v) || vp.right <= vp.left || vp.bottom <= vp.top) return a;
    im_fixed l = device(vp.left,s->scale), t = device(vp.top-PX(title),s->scale);
    im_fixed r = device(vp.right,s->scale), b = device(vp.bottom-PX(title),s->scale);
    int wl = (int)(l/IM_ONE), wt = (int)(t/IM_ONE);
    int wr = (int)((r+IM_ONE-1)/IM_ONE), wb = (int)((b+IM_ONE-1)/IM_ONE);
    if (a.left < wl) a.left = wl;
    if (a.top < wt) a.top = wt;
    if (a.right > wr) a.right = wr;
    if (a.bottom > wb) a.bottom = wb;
    return a;
}

static bool matches(const View *v, const im_surface *s, int title, bool active) {
    const struct BoardCache *cache = v->cache;
    const Board *b = &v->game.board;
    im_fixed ox = 0, oy = 0;
    zoom_content_origin(v,&ox,&oy);
    if (!cache || cache->width != v->page_width || cache->height != v->page_height || cache->scale != s->scale ||
        cache->shape != b->shape || cache->title != title || cache->columns != b->width || cache->rows != b->count/b->width ||
        cache->tile_size != zoom_base_side(v) || cache->zoom != zoom_scale(v) || cache->ox != ox || cache->oy != oy ||
        cache->active != active || cache->backdrop != (s->layers && s->layers->frame_count > 0) ||
        cache->transparency != v->style.transparency) return false;
    for (int i = 0; i < MS_COUNT; i++) if (cache->colours[i] != v->style.colour[i]) return false;
    return true;
}

static bool look_same(Tile a, Tile b) {
    return a.hint == b.hint && a.face == b.face && a.number == b.number && a.hover == b.hover &&
           a.pressed == b.pressed && a.focused == b.focused && a.from == b.from;
}
static bool same(Tile a, Tile b) { return look_same(a,b) && a.share == b.share; }

/* What a square shows now. Until its turn that is all of the one before. */
static Tile shown(const View *v, int index) {
    int share = motion_share(v,index);
    if (!share) return motion_before(v,index);
    Tile t = board_tile(v,index);
    t.share = share;
    if (share < MOVED) t.from = 2*v->motion.was[index]+motion_before(v,index).hover+1;
    return t;
}

static void copy(uint32_t *to, int to_stride, const uint32_t *from, int from_stride, int width, int height) {
    for (int y = 0; y < height; y++) memcpy(to+y*to_stride,from+y*from_stride,(size_t)width*sizeof *to);
}

/* The outline of a hexagon stands out by half its width, a DIP for the focus
   ring and half a DIP in a contrast theme or under the pointer, into a gap of
   two. What is left between two can be less than a pixel across, and they
   share some. These are painted one over the other in each frame. */
static void find_crossing(const View *v, im_fixed scale, bool *crosses) {
    const Board *b = &v->game.board;
    bool all = b->shape == HEXAGON && v->style.palette.theme == IM_CONTRAST && scale < 137*(IM_ONE/100);
    for (int i = 0; i < b->count; i++) crosses[i] = all;
    if (b->shape != HEXAGON || !v->keyboard || v->focus != GRID || scale >= 274*(IM_ONE/100)) return;
    int around[8];
    for (int n = neighbours(b->shape,b->width,b->count,v->tile_focus,around); n--;) crosses[around[n]] = true;
    crosses[v->tile_focus] = true;
}

typedef enum { FADES, NO_ROOM, NOT_PAINTED } Fading;

static Fading fade_room(View *v, const im_surface *s, int index, Tile now, im_rect r) {
    /* An edge can lie half outside of the box. */
    Span a = page_span(v,r,s->scale);
    if (empty(a)) return FADES;
    if (!drawn_whole(v,s,a)) return NOT_PAINTED;
    int width = a.right-a.left, height = a.bottom-a.top, size = width*height;
    struct Fade *f = im_alloc(sizeof *f+(size_t)size*(3*sizeof(uint32_t)+1));
    if (!f) return NO_ROOM;
    f->now = now;
    f->left = a.left;
    f->top = a.top;
    f->width = width;
    f->height = height;
    f->own = (uint8_t *)(f->pixels+3*size);
    v->motion.fading[index] = f;
    return FADES;
}

/* Both pictures on what lies there now, which stays as it is. */
static bool fade_paint(View *v, im_surface *s, int index, im_rect r, uint32_t *out) {
    struct Fade *f = v->motion.fading[index];
    int width = f->width, height = f->height, size = width*height;
    if (!drawn_whole(v,s,(Span){f->left,f->top,f->left+width,f->top+height})) return false;
    uint32_t *before = f->pixels, *after = before+size, *ground = after+size, *live = live_at(v,s,out,f->left,f->top);
    copy(ground,width,live,s->stride,width,height);
    bool ok = paint_tile(v,s,motion_before(v,index),r);
    copy(before,width,live,s->stride,width,height);
    copy(live,s->stride,ground,width,width,height);
    ok = ok && paint_tile(v,s,f->now,r);
    copy(after,width,live,s->stride,width,height);
    copy(live,s->stride,ground,width,width,height);
    for (int i = 0; i < size; i++) f->own[i] = before[i] != ground[i] || after[i] != ground[i];
    return ok;
}

/* `to` begins at the pixel `left`, `top` of the page. */
static void fade_draw(const View *v, const im_surface *s, const struct Fade *f, int share, uint32_t *to, int stride, int left, int top) {
    int size = f->width*f->height;
    uint32_t part = (uint32_t)share, rest = MOVED-part;
    Span a = drawn_span(v,s,(Span){f->left,f->top,f->left+f->width,f->top+f->height});
    for (int y = a.top; y < a.bottom; y++) for (int x = a.left; x < a.right; x++) {
        int i = (y-f->top)*f->width+x-f->left;
        if (!f->own[i]) continue;
        uint32_t c = f->pixels[i], d = f->pixels[size+i];
        /* Two channels at a time, each with eight bits to spare. */
        const uint32_t two = UINT32_MAX/257, half = 1u<<23 | 1u<<7;
        uint32_t low = ((c & two)*rest+(d & two)*part+half)>>8 & two;
        uint32_t high = (c>>8 & two)*rest+(d>>8 & two)*part+half;
        to[(ptrdiff_t)(y-top)*stride+x-left] = low | (high & ~two);
    }
}

/* A pair stays good to the last frame, which shows nothing of the one before. */
static bool pair_fits(const View *v, int index, Tile now) {
    const struct Fade *f = v->motion.fading[index];
    if (now.share == MOVED && f) now.from = f->now.from;
    return f && look_same(f->now,now);
}

/* The turn has come, and what lies there is the square as it was before. */
static bool begins(const View *v, int index) {
    return motion_moves(v,index) && motion_share(v,index) && same(v->cache->tiles[index],motion_before(v,index));
}

/* The pixels that the hexagon has now are all among those of its pair. */
static bool goes_on(const View *v, int index, Tile now) {
    Tile last = v->cache->tiles[index];
    if (!v->motion.fading[index]) return false;
    if (now.share == MOVED) now.from = last.from;
    return (last.from && look_same(last,now)) || begins(v,index);
}

/* Paint the pairs that this frame needs, while nothing lies on the ground.
   Those that cross others only get their room. */
static Fading fades_make(View *v, im_surface *s, int title, bool reuse, uint32_t *out, const bool *crosses) {
    for (int i = 0; i < v->game.board.count; i++) {
        im_rect r = tile_box(v,i,s->scale,title);
        if (empty(drawn_span(v,s,page_span(v,r,s->scale)))) continue;
        Tile t = shown(v,i);
        if (reuse && !crosses[i] && pair_fits(v,i,t)) continue;
        fade_free(v,i);
        if (!t.share) continue; /* its turn has not come */
        bool leaps = v->game.board.shape == HEXAGON && reuse && !crosses[i] && begins(v,i);
        if (t.share == MOVED && !leaps) continue;
        Fading result = fade_room(v,s,i,t,r);
        if (result != FADES) return result;
        if (!crosses[i] && v->motion.fading[i] && !fade_paint(v,s,i,r,out)) return NOT_PAINTED;
    }
    return FADES;
}

/* Staggered tiles share scanlines. Paint every path touching a changed
   band on fresh background, then restore the other lines from the prior
   frame. Include the outer half of the two-DIP keyboard stroke. A fade
   changes only the pixels of its own hexagon, so it needs no band unless
   it crosses others. */
static bool draw_hexagons(View *v, im_surface *s, int title, bool reuse, uint32_t *out, const bool *crosses) {
    int count = v->game.board.count, width = v->page_width;
    struct BoardCache *cache = v->retain ? v->cache : NULL;
    bool whole = s->width == v->page_width && s->height == v->page_height;
    int first = v->page_height, last = 0, start = v->page_height, end = 0;
    for (int i = 0; i < count; i++) {
        Span a = clip_to_wrap(v,s,title,page_span(v,tile_box(v,i,s->scale,title),s->scale));
        if (a.top >= a.bottom) continue;
        if (a.top < first) first = a.top;
        if (a.bottom > last) last = a.bottom;
        if (empty(drawn_span(v,s,a)) && !whole) continue;
        Tile t = shown(v,i);
        if (reuse && same(cache->tiles[i],t)) continue;
        if (!drawn_whole(v,s,a)) return false;
        bool on = reuse && !crosses[i] && goes_on(v,i,t);
        if (cache) cache->tiles[i] = t;
        if (on) continue;
        if (a.top < start) start = a.top;
        if (a.bottom > end) end = a.bottom;
    }
    if (first < v->top) first = v->top;
    if (last > v->top+s->height) last = v->top+s->height;
    for (int i = 0; start < end && i < count; i++) {
        im_rect r = tile_box(v,i,s->scale,title);
        struct Fade *f = v->motion.fading[i];
        if (r.bottom+s->scale <= PX(start-v->top) || r.top-s->scale >= PX(end-v->top) ||
            r.right+s->scale <= 0 || r.left-s->scale >= PX(s->width) || (f && !crosses[i])) continue;
        if (f) {
            if (!fade_paint(v,s,i,r,out)) return false;
            fade_draw(v,s,f,f->now.share,out,s->stride,v->left,v->top);
        } else if (!paint_tile(v,s,shown(v,i),r)) return false;
        v->tile_draws++;
    }
    if (cache) for (int y = first; y < last; y++) {
        uint32_t *saved = cache->pixels+(size_t)y*width+v->left;
        uint32_t *live = live_at(v,s,out,v->left,y);
        if (y >= start && y < end) memcpy(saved,live,s->width*sizeof *live);
        else memcpy(live,saved,s->width*sizeof *live);
    }
    for (int i = 0; i < count; i++) {
        struct Fade *f = v->motion.fading[i];
        if (!f || empty(drawn_span(v,s,(Span){f->left,f->top,f->left+f->width,f->top+f->height}))) continue;
        int share = shown(v,i).share;
        if (!crosses[i]) {
            fade_draw(v,s,f,share,out,s->stride,v->left,v->top);
            if (cache) fade_draw(v,s,f,share,cache->pixels,width,0,0);
            v->tile_draws++;
        }
        if (share == MOVED || crosses[i]) fade_free(v,i);
    }
    return true;
}

bool board_changed(const View *v, bool *changed) {
    const struct BoardCache *c = v->cache;
    const Board *b = &v->game.board;
    if (!c || c->shape != b->shape || c->columns != b->width || c->rows != b->count/b->width) return false;
    bool crosses[CAPACITY];
    find_crossing(v,v->scale,crosses);
    for (int i = 0; i < b->count; i++) {
        Tile t = shown(v,i);
        /* One that crosses others is painted with them in each frame. */
        changed[i] = !same(c->tiles[i],t) || (crosses[i] && t.share && t.share < MOVED);
    }
    return true;
}

static Fading draw_board(View *v, im_surface *s, int title, bool active) {
    const Board *b = &v->game.board;
    if (b->count < 1 || b->count > CAPACITY || b->width < 1 || b->count%b->width) return NOT_PAINTED;
    bool reuse = v->retain && matches(v,s,title,active);
    /* A part is drawn into what is kept, never instead of it. */
    if (!reuse && (s->width != v->page_width || s->height != v->page_height)) return NOT_PAINTED;
    if (v->retain && !reuse) {
        square_release(v);
        /* Pack only visible tile rows. A fractional origin or zoom can span
           extra pixels on each axis. Distinct squares never overlap. */
        int base = zoom_base_side(v);
        im_fixed z = zoom_scale(v), ox = 0, oy = 0;
        zoom_content_origin(v,&ox,&oy);
        size_t zside = ((size_t)base*z+IM_ONE-1)/IM_ONE;
        size_t span = (zside*s->scale+IM_ONE-1)/IM_ONE+2;
        size_t area = span*span*(size_t)b->count;
        size_t surface = (size_t)v->page_width*(size_t)v->page_height;
        if (b->shape == HEXAGON || area > surface) area = surface;
        v->cache = im_alloc(sizeof *v->cache+area*sizeof(uint32_t));
        if (v->cache) {
            struct BoardCache *c = v->cache;
            c->shape = b->shape;
            c->width = v->page_width; c->height = v->page_height; c->scale = s->scale;
            c->tile_size = base; c->zoom = z; c->ox = ox; c->oy = oy; c->capacity = area;
            c->title = title; c->columns = b->width; c->rows = b->count/b->width;
            c->active = active; c->backdrop = (s->layers && s->layers->frame_count > 0); c->transparency = v->style.transparency;
            for (int i = 0; i < MS_COUNT; i++) c->colours[i] = v->style.colour[i];
        }
    }
    size_t offset = 0;
    uint32_t *out = view_pixels(s);
    bool crosses[CAPACITY];
    find_crossing(v,s->scale,crosses);
    Fading fades = fades_make(v,s,title,reuse,out,crosses);
    if (fades != FADES) return fades;
    if (b->shape == HEXAGON) return draw_hexagons(v,s,title,reuse,out,crosses) ? FADES : NOT_PAINTED;
    for (int i = 0; i < b->count; i++) {
        im_rect r = tile_box(v,i,s->scale,title);
        Span a = clip_to_wrap(v,s,title,page_span(v,r,0)), part = drawn_span(v,s,a);
        if (empty(a)) continue;
        int width = a.right-a.left;
        size_t need = (size_t)width*(size_t)(a.bottom-a.top);
        size_t from = offset;
        offset += need;
        if (empty(part)) continue;
        Tile tile = shown(v,i);
        bool keep = v->retain && v->cache && from+need <= v->cache->capacity;
        bool unchanged = reuse && keep && same(v->cache->tiles[i],tile);
        if (!unchanged) {
            if (!drawn_whole(v,s,a)) return NOT_PAINTED;
            struct Fade *f = v->motion.fading[i];
            if (f) fade_draw(v,s,f,tile.share,out,s->stride,v->left,v->top);
            else if (!paint_tile(v,s,tile,r)) return NOT_PAINTED;
            if (tile.share == MOVED) fade_free(v,i);
            v->tile_draws++;
        }
        if (!keep) continue;
        v->cache->tiles[i] = tile;
        for (int y = part.top; y < part.bottom; y++) {
            uint32_t *saved = v->cache->pixels+from+(size_t)(y-a.top)*width+part.left-a.left;
            uint32_t *live = live_at(v,s,out,part.left,y);
            size_t bytes = (size_t)(part.right-part.left)*sizeof *live;
            if (unchanged) memcpy(live,saved,bytes);
            else memcpy(saved,live,bytes);
        }
    }
    return FADES;
}

bool board_draw(View *v, im_surface *s, int title, bool active) {
    Fading result = draw_board(v,s,title,active);
    if (result == NO_ROOM && (s->width != v->page_width || s->height != v->page_height)) {
        motion_end(v); /* the whole board as it is follows */
    } else if (result == NO_ROOM) {
        /* The ground is still bare, and the board as it is needs no more. */
        square_release(v);
        motion_end(v);
        result = draw_board(v,s,title,active);
    }
    if (result != FADES) square_release(v);
    return result == FADES;
}
