#include "board_view.h"
#include "play.h"
#include "layer.h"
#include "path.h"

enum { CAPACITY = 960 };

static im_fixed device(im_fixed x, im_fixed scale) {
    return (im_fixed)(((int64_t)x*scale+IM_ONE/2)>>16);
}

im_rect tile_box(const View *v, int i, im_fixed scale, int title) {
    const Board *b = &v->game.board;
    if (i < 0 || i >= b->count || !b->width) return (im_rect){0};
    if (b->shape == HEXAGON) {
        HexBox h;
        if (!hex_box(b->width,b->count,SIDE,i,&h)) return (im_rect){0};
        im_fixed x = (PX(v->width)-v->board_width)/2+PX(HEX_PAD);
        im_fixed y = PX(BOARD_TOP-title+HEX_PAD);
        return (im_rect){device(x,scale)+(int64_t)h.x*scale/4000,
                         device(y,scale)+(int64_t)h.y*scale/4000,
                         device(x,scale)+(int64_t)(h.x+h.w)*scale/4000,
                         device(y,scale)+(int64_t)(h.y+h.h)*scale/4000};
    }
    im_fixed x = (PX(v->width)-v->board_width)/2+PX(PAD+STEP*(i%b->width));
    im_fixed y = PX(BOARD_TOP-title+PAD+STEP*(i/b->width));
    return (im_rect){device(x,scale),device(y,scale),device(x+PX(SIDE),scale),device(y+PX(SIDE),scale)};
}

int tile_hit(const View *v, int x, int y) {
    const Board *b = &v->game.board;
    if (b->paused || x < 0 || y < 0 || x >= 32767 || y >= 32767 || v->scale < IM_ONE || v->scale > PX(6) || !b->width) return -1;
    im_rect first = tile_box(v,0,v->scale,32);
    im_fixed cx = PX(x)+IM_ONE/2, cy = PX(y)+IM_ONE/2;
    if (cx < first.left || cy < first.top) return -1;
    if (b->shape == HEXAGON) {
        return hex_hit_scaled(b->width,b->count,SIDE,(int64_t)(cx-first.left)*4000,
                              (int64_t)(cy-first.top)*4000,v->scale);
    }
    int col = (int)(((int64_t)cx-first.left)/(STEP*v->scale)), row = (cy-first.top)/(STEP*v->scale);
    int i = row*b->width+col;
    if (col >= b->width || i >= b->count) return -1;
    im_rect tile = tile_box(v,i,v->scale,32);
    return cx < tile.right && cy < tile.bottom ? i : -1;
}

Tile board_tile(const View *v, int i) {
    static const Colour colours[] = {MS_TextFillColorPrimary,MS_one,MS_two,MS_three,MS_four,
                                     MS_flag,MS_cyan,MS_TextFillColorPrimary,MS_TextFillColorSecondary};
    static const char *const digits[] = {"Empty","1","2","3","4","5","6","7","8"};
    const Board *b = &v->game.board;
    if (b->paused) return (Tile){0};
    Tile t = {.face=board_face(b,i),.ink=colours[0],.fill=MS_t1,.name="Covered"};
    switch (t.face) {
    case DIGIT:
        t.number = b->cells[i].number;
        t.name = digits[t.number];
        if (t.number) t.text = t.name;
        t.ink = colours[t.number];
        t.fill = MS_open;
        break;
    case FLAGGED: t.name = "Flag"; t.ink = MS_boardFlag; break;
    case UNCERTAIN: t.name = "Question"; t.text = "?"; break;
    case HIT: t.name = "Mine"; t.ink = MS_hitText; t.fill = MS_hit; break;
    case MINE: t.name = "Mine"; t.fill = MS_open; break;
    case WRONG: t.name = "Wrong flag"; t.ink = MS_three; break;
    case COVERED: break;
    }
    t.hint = v->tile_hint[i];
    t.focused = v->keyboard && v->focus == GRID && i == v->tile_focus;
    t.hover = t.fill == MS_t1 && i == v->tile_hover && !b->paused && b->state <= PLAYING;
    t.pressed = t.fill == MS_t1 && !b->paused && b->state <= PLAYING && play_pressed(v,i);
    if (t.pressed) {
        t.fill = MS_open;
        t.hint = TILE_NONE;
    }
    if (t.hint == TILE_TARGET && b->shape == HEXAGON && v->style.palette.theme == IM_CONTRAST) t.ink = MS_hitText;
    return t;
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
    im_radii radii = rounded(TILE_RADIUS*scale);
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
            gradient.end_y = PX(SIDE)/(SIDE-depth);
            if (scale > IM_ONE) im_gradient_fill_rect_linear(s,top,radii,&gradient);
            else if (!tile_top(s,im_host_allocator(&v->host),top,&gradient)) return false;
            im_stroke_edges_argb(s,r,radii,0,scale,0,0,c[MS_tileEdge]);
        }
    } else im_fill_argb(s,r,radii,c[t.fill]);
    if (!hex && t.hint) {
        /* It takes the place of the edge and the shade, inside the focus. */
        int inset = t.focused ? 2 : 0, width = t.hint == TILE_TARGET ? 3 : 2;
        /* A stroke's radius is that of its middle, the page's that of its edge. */
        im_stroke_argb(s,im_inset(r,inset*scale),rounded((TILE_RADIUS-inset)*scale-width*scale/2),width*scale,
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
    int width, height, title, columns, rows;
    bool active, backdrop, transparency;
    Shape shape;
    im_fixed scale;
    uint32_t colours[MS_COUNT];
    Tile tiles[CAPACITY];
    uint32_t pixels[];
};

void square_release(View *v) {
    im_free(v->cache);
    v->cache = NULL;
}

static bool matches(const View *v, const im_surface *s, int title, bool active) {
    const struct BoardCache *cache = v->cache;
    const Board *b = &v->game.board;
    if (!cache || cache->width != s->width || cache->height != s->height || cache->scale != s->scale ||
        cache->shape != b->shape || cache->title != title || cache->columns != b->width || cache->rows != b->count/b->width ||
        cache->active != active || cache->backdrop != !!s->layers ||
        cache->transparency != v->style.transparency) return false;
    for (int i = 0; i < MS_COUNT; i++) if (cache->colours[i] != v->style.colour[i]) return false;
    return true;
}

static bool same(Tile a, Tile b) {
    return a.hint == b.hint && a.face == b.face && a.number == b.number && a.hover == b.hover &&
           a.pressed == b.pressed && a.focused == b.focused;
}

/* Staggered tiles share scanlines. Paint every path touching a changed
   band on fresh background, then restore the other lines from the prior
   frame. Include the outer half of the two-DIP keyboard stroke. */
static bool draw_hexagons(View *v, im_surface *s, int title, bool reuse, uint32_t *out) {
    int count = v->game.board.count;
    struct BoardCache *cache = v->retain ? v->cache : NULL;
    int first = s->height, last = 0, start = s->height, end = 0;
    for (int i = 0; i < count; i++) {
        im_rect r = tile_box(v,i,s->scale,title);
        int top = (r.top-s->scale)/IM_ONE;
        int bottom = (r.bottom+s->scale+IM_ONE-1)/IM_ONE;
        if (top < 0) top = 0;
        if (bottom > s->height) bottom = s->height;
        if (top >= bottom) continue;
        if (top < first) first = top;
        if (bottom > last) last = bottom;
        Tile t = board_tile(v,i);
        if (reuse && same(cache->tiles[i],t)) continue;
        if (cache) cache->tiles[i] = t;
        if (top < start) start = top;
        if (bottom > end) end = bottom;
    }
    for (int i = 0; start < end && i < count; i++) {
        im_rect r = tile_box(v,i,s->scale,title);
        if (r.bottom+s->scale <= PX(start) || r.top-s->scale >= PX(end) ||
            r.right+s->scale <= 0 || r.left-s->scale >= PX(s->width)) continue;
        if (!paint_tile(v,s,board_tile(v,i),r)) { square_release(v); return false; }
        v->tile_draws++;
    }
    if (cache) for (int y = first; y < last; y++) {
        uint32_t *saved = cache->pixels+y*s->width;
        uint32_t *live = out+y*s->stride;
        if (y >= start && y < end) memcpy(saved,live,s->width*sizeof *live);
        else memcpy(live,saved,s->width*sizeof *live);
    }
    return true;
}

bool board_draw(View *v, im_surface *s, int title, bool active) {
    const Board *b = &v->game.board;
    if (b->count < 1 || b->count > CAPACITY || b->width < 1 || b->count%b->width) return false;
    v->tile_draws = 0;
    bool reuse = v->retain && matches(v,s,title,active);
    if (v->retain && !reuse) {
        square_release(v);
        /* Pack only visible tile rows. A fractional origin can span one
           extra pixel on each axis. Distinct squares never overlap. */
        size_t span = (SIDE*s->scale+IM_ONE-1)/IM_ONE+1;
        size_t area = span*span*b->count;
        size_t surface = (size_t)s->width*s->height;
        if (b->shape == HEXAGON || area > surface) area = surface;
        v->cache = im_alloc(sizeof *v->cache+area*sizeof(uint32_t));
        if (v->cache) {
            struct BoardCache *c = v->cache;
            c->shape = b->shape;
            c->width = s->width; c->height = s->height; c->scale = s->scale;
            c->title = title; c->columns = b->width; c->rows = b->count/b->width;
            c->active = active; c->backdrop = !!s->layers; c->transparency = v->style.transparency;
            for (int i = 0; i < MS_COUNT; i++) c->colours[i] = v->style.colour[i];
        }
    }
    size_t offset = 0;
    uint32_t *out = s->layers ? s->layers->frames[0].pixels : s->pixels;
    if (b->shape == HEXAGON) return draw_hexagons(v,s,title,reuse,out);
    for (int i = 0; i < b->count; i++) {
        im_rect r = tile_box(v,i,s->scale,title);
        int left = r.left/IM_ONE, top = r.top/IM_ONE;
        if (top < 0) top = 0;
        int right = (r.right+IM_ONE-1)/IM_ONE, bottom = (r.bottom+IM_ONE-1)/IM_ONE;
        if (left < 0) left = 0;
        if (right > s->width) right = s->width;
        if (bottom > s->height) bottom = s->height;
        if (top >= bottom || left >= right) continue;
        Tile tile = board_tile(v,i);
        bool unchanged = reuse && same(v->cache->tiles[i],tile);
        if (!unchanged) {
            if (!paint_tile(v,s,tile,r)) { square_release(v); return false; }
            v->tile_draws++;
        }
        if (!v->retain || !v->cache) continue;
        v->cache->tiles[i] = tile;
        for (int y = top; y < bottom; y++) {
            uint32_t *saved = v->cache->pixels+offset;
            offset += right-left;
            uint32_t *live = out+y*s->stride+left;
            size_t bytes = (size_t)(right-left)*sizeof *live;
            if (unchanged) memcpy(live,saved,bytes);
            else memcpy(saved,live,bytes);
        }
    }
    return true;
}
