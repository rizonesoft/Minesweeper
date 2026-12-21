#include "window.h"
#include "controls/title_bar.h"
#include "layer.h"
#include "resources.h"
#include "png.h"

static const uint8_t brand[] = {
#embed "../identity/icon-64.png"
};

/* One immutable Brand image shared by the window and its native icons. */
static uint32_t icon[64*64];
static bool decoded;

static bool load_icon(View *v) {
    if (decoded) return true;
    im_allocator a = im_host_allocator(&v->host);
    im_png_alloc png = {a.alloc,a.free,a.ctx};
    im_image image;
    if (im_png_decode(brand,sizeof brand,IM_PIXEL_BGRA8,NULL,&png,&image) != IM_IMAGE_OK) return false;
    decoded = image.width == 64 && image.height == 64 && image.byte_size == sizeof icon;
    if (decoded) memcpy(icon,image.pixels,sizeof icon);
    a.free(a.ctx,image.pixels,image.byte_size);
    return decoded;
}

static int device(int dip, unsigned dpi) {
    return (int)(((int64_t)dip*dpi+48)/96);
}

int caption_height(const View *v) {
    int compact = im_value(&v->style.palette,IM_VALUE_TitleBarCompactHeight)[0];
    int line = im_resources_type_ramp_scaled(IM_TYPE_CAPTION,v->caption_scale).line_height;
    return ((line > compact ? line : compact)+IM_ONE-1)/IM_ONE;
}

static im_rect brand_box(const View *v, unsigned dpi) {
    int top = (caption_height(v)-16)/2;
    int inset = v->insets.left_inset;
    return (im_rect){inset+device(16,dpi),device(top,dpi),inset+device(32,dpi),device(top+16,dpi)};
}

im_caption_hit caption_hit(const im_window *w, int x, int y, unsigned dpi) {
    im_rect r = brand_box(w->user,dpi);
    return x >= r.left && x < r.right && y >= r.top && y < r.bottom ? IM_CAPTION_ICON : IM_CAPTION_DRAG;
}

static bool failure(const char *message) {
    im_print(message);
    return false;
}

bool caption_host(im_window *w) {
    View *v = w->user;
    int height = caption_height(v);
    if (!v->caption_live || v->caption_height != height) {
        bool first = !v->caption_live;
        if (first && (!load_icon(v) || !im_window_set_icon_rgba(w,icon,64,64)))
            return failure("Cannot install Minesweeper icon.\n");
        if (!im_window_set_caption(w,height,caption_hit)) return failure("Cannot extend native caption.\n");
        v->caption_live = true;
        v->caption_height = height;
        if (!im_window_set_min_size(w,w->min_width,182+height)) return failure("Cannot set minimum size.\n");
        if (first && !w->has_initial_placement && im_window_get_state(w) == IM_WINDOW_NORMAL &&
            !im_window_set_client_size(w,v->width,v->height-32+height)) return failure("Cannot size caption client.\n");
    }
    return im_window_caption_metrics(w,&v->insets) || failure("Cannot measure native caption.\n");
}

/* Average the covered source pixels in premultiplied colour. The SDK
   composites the Brand image over the same surface as the caption. */
static int overlap(int src, int dst, int size) {
    int low = src*size > dst*64 ? src*size : dst*64;
    int high = (src+1)*size < (dst+1)*64 ? (src+1)*size : (dst+1)*64;
    return high-low;
}

static void draw_brand(im_layer_ctx *layers, im_rect box, bool active) {
    int width = box.right-box.left, height = box.bottom-box.top;
    for (int y = 0; y < height; y++) for (int x = 0; x < width; x++) {
        int a = 0, r = 0, g = 0, b = 0;
        for (int j = y*64/height; j*height < (y+1)*64; j++) {
            int h = overlap(j,y,height);
            for (int i = x*64/width; i*width < (x+1)*64; i++) {
                int w = overlap(i,x,width);
                uint32_t p = icon[j*64+i];
                int weight = (int)(p>>24)*w*h;
                a += weight;
                r += weight*((p>>16)&255);
                g += weight*((p>>8)&255);
                b += weight*(p&255);
            }
        }
        if (a) {
            uint32_t colour = ((uint32_t)((a+2048)/4096)<<24) | ((r/a)<<16) | ((g/a)<<8) | (b/a);
            im_layer_blend_pixel(layers,box.left+x,box.top+y,colour,active ? IM_ONE : IM_ONE/2);
        }
    }
}

bool caption_draw(View *v, im_canvas *canvas, bool active, bool backdrop, int height) {
    im_fixed scale = v->scale;
    im_surface surface = {.width=canvas->width,.height=height,.stride=canvas->width,.pixels=canvas->pixels,
        .scale=scale,.palette=v->style.palette,.premul_alpha=backdrop};
    im_allocator a = im_host_allocator(&v->host);
    im_caption_metrics m = v->insets;
    if (!m.dpi || m.left_inset < 0 || m.right_inset < 0 || m.left_inset > canvas->width ||
        m.right_inset > canvas->width-m.left_inset || !load_icon(v)) return false;
    im_rect box = brand_box(v,m.dpi);
    if (box.right <= box.left || box.right > canvas->width-m.right_inset || box.bottom > height) return false;
    const im_type_ramp_style *type = im_type_ramp(IM_TYPE_CAPTION);
    /* Reserve the app image before the compact SDK title. The optional
       header control would select the expanded 48 DIP template. */
    im_fixed padding = im_value(&v->style.palette,IM_VALUE_TitleBarLeftHeaderPaddingWidth)[0];
    im_title_bar_options options = {
        .alloc=a,.palette=v->style.palette,.width=PX(v->width),
        .left_inset=PX(48)-padding+(im_fixed)((int64_t)m.left_inset*IM_ONE*IM_ONE/scale),
        .right_inset=(im_fixed)((int64_t)m.right_inset*IM_ONE*IM_ONE/scale),
        .title="Minesweeper",.text_scale=v->caption_scale ? v->caption_scale : 100,.inactive=!active,
        .caption={.font=&v->faces.regular,.font_size=type->font_size,.line_height=type->line_height,.kerning=true}
    };
    im_title_bar bar;
    im_title_bar_init(&bar);
    bool ok = im_title_bar_update(&bar,&options,0) && bar.layout.height <= PX(caption_height(v)) &&
              im_title_bar_draw(&bar,&surface);
    v->title_box = bar.layout.parts[IM_TITLE_TEXT];
    im_title_bar_destroy(&bar);
    im_layer_ctx layers;
    if (!ok || !im_layer_init(&layers,&surface,a,0)) return false;
    draw_brand(&layers,box,active);
    im_layer_destroy(&layers);
    return true;
}
