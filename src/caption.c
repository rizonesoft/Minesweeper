#include "window.h"
#include "controls/title_bar.h"
#include "layer.h"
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

im_caption_hit caption_hit(const im_window *w, int x, int y, unsigned dpi) {
    const View *v = w->user;
    int left = v->insets.left_inset + device(16,dpi);
    return x >= left && x < left+device(16,dpi) && y >= device(8,dpi) && y < device(8,dpi)+device(16,dpi)
        ? IM_CAPTION_ICON : IM_CAPTION_DRAG;
}

static bool failure(const char *message) {
    im_print(message);
    return false;
}

bool caption_host(im_window *w) {
    View *v = w->user;
    if (!v->caption_live) {
        if (!load_icon(v) || !im_window_set_icon_rgba(w,icon,64,64)) return failure("Cannot install Minesweeper icon.\n");
        if (!im_window_set_caption(w,32,caption_hit)) return failure("Cannot extend native caption.\n");
        v->caption_live = true;
        if (!im_window_set_min_size(w,w->min_width,214)) return failure("Cannot set minimum size.\n");
        if (!w->has_initial_placement && im_window_get_state(w) == IM_WINDOW_NORMAL &&
            !im_window_set_client_size(w,v->width,v->height)) return failure("Cannot size caption client.\n");
    }
    return im_window_caption_metrics(w,&v->insets) || failure("Cannot measure native caption.\n");
}

/* Average the covered source pixels in premultiplied colour. The SDK
   composites the Brand image over the same surface as the caption. */
static void draw_brand(im_layer_ctx *layers, int left, int top, int size, bool active) {
    for (int y = 0; y < size; y++) for (int x = 0; x < size; x++) {
        int a = 0, r = 0, g = 0, b = 0;
        for (int j = y*64/size; j*size < (y+1)*64; j++) {
            int h = ((j+1)*size < (y+1)*64 ? (j+1)*size : (y+1)*64) - (j*size > y*64 ? j*size : y*64);
            for (int i = x*64/size; i*size < (x+1)*64; i++) {
                int w = ((i+1)*size < (x+1)*64 ? (i+1)*size : (x+1)*64) - (i*size > x*64 ? i*size : x*64);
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
            im_layer_blend_pixel(layers,left+x,top+y,colour,active ? IM_ONE : IM_ONE/2);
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
    int left = m.left_inset + device(16,m.dpi), size = device(16,m.dpi);
    if (size < 1 || left+size > canvas->width-m.right_inset) return false;
    /* Reserve the app image before the compact SDK title. The optional
       header control would select the expanded 48 DIP template. */
    im_fixed padding = im_value(&v->style.palette,IM_VALUE_TitleBarLeftHeaderPaddingWidth)[0];
    im_title_bar_options options = {
        .alloc=a,.palette=v->style.palette,.width=PX(v->width),
        .left_inset=PX(48)-padding+(im_fixed)((int64_t)m.left_inset*IM_ONE*IM_ONE/scale),
        .right_inset=(im_fixed)((int64_t)m.right_inset*IM_ONE*IM_ONE/scale),
        .title="Minesweeper",.text_scale=100,.inactive=!active,
        .caption={.font=&v->faces.regular,.font_size=PX(12),.line_height=PX(16),.kerning=true}
    };
    im_title_bar bar;
    im_title_bar_init(&bar);
    bool ok = im_title_bar_update(&bar,&options,0) && bar.layout.height == PX(32) &&
              im_title_bar_draw(&bar,&surface);
    v->title_box = bar.layout.parts[IM_TITLE_TEXT];
    im_title_bar_destroy(&bar);
    im_layer_ctx layers;
    if (!ok || !im_layer_init(&layers,&surface,a,0)) return false;
    draw_brand(&layers,left,device(8,m.dpi),size,active);
    im_layer_destroy(&layers);
    return true;
}
