#include "window.h"

/* Flags range from -955 to 211. A surplus needs at least two digits. */
void counter(char out[8], int value) {
    int n = 0;
    if (value < 0) {
        value = -value;
        out[n++] = (char)0xe2;
        out[n++] = (char)0x88;
        out[n++] = (char)0x92;
    }
    if (!n || value >= 100) out[n++] = (char)('0'+value/100);
    out[n++] = (char)('0'+value/10%10);
    out[n++] = (char)('0'+value%10);
    out[n] = 0;
}

void view_counters(View *v, im_fixed width) {
    Board *board = &v->game.board;
    im_fixed left = PX(18), right = width-PX(18);
    if (v->wrap_box.right > v->wrap_box.left) {
        im_fixed band_l = v->wrap_box.left, band_r = v->wrap_box.right;
        if (band_r-band_l < PX(360)) {
            band_l = width/2-PX(180);
            band_r = width/2+PX(180);
        }
        if (band_l+PX(4) > left) left = band_l+PX(4);
        if (band_r-PX(4) < right) right = band_r-PX(4);
    }
    counter(v->flags,board->left);
    view_symbol(v,IM_ICON_FLAG,left,PX(88),20,MS_flag);
    view_text(v,v->flags,left+PX(28),PX(83),30,24,900,MS_TextFillColorPrimary);
    view_button(v,NEW_GAME,"New game (F2)",width/2-PX(22),PX(44),false);
    view_symbol(v,IM_ICON_REFRESH,width/2-PX(10),PX(88),20,MS_cyan);
    if (!v->game.settings.timer) return;
    counter(v->seconds,board_seconds(board,v->now));
    Element *clock = view_symbol(v,IM_ICON_CLOCK,0,PX(88),20,MS_cyan);
    Element *time = view_text(v,v->seconds,0,PX(83),30,24,900,MS_TextFillColorPrimary);
    time->x = right-time->width;
    clock->x = time->x-PX(28);
}
