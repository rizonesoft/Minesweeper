#include "board_view.h"
#include "play.h"

bool view_pause(View *v, bool pause) {
    if (!board_pause(&v->game.board,pause,v->now)) return false;
    play_cancel(v);
    v->hover = v->held = NO_CONTROL;
    v->tile_hover = v->tile_held = -1;
    v->focus = pause ? RESUME : GRID;
    if (pause) square_release(v);
    view_layout(v);
    return true;
}

void pause_layout(View *v, const Element *board) {
    Element *veil = view_button(v,NO_CONTROL,"veil",board->x,board->width,false);
    veil->y = board->y;
    veil->height = board->height;
    veil->radius = board->radius;
    veil->fill = MS_SolidBackgroundFillColorBase;
    im_fixed mid = board->y+board->height/2;
    Element *note = view_text(v,"The board is hidden while you are away.",0,mid-PX(26),20,14,400,MS_TextFillColorSecondary);
    note->x = (PX(v->width)-note->width)/2;
    Element *resume = view_action(v,RESUME,"Resume",PX(v->width),mid+PX(8));
    resume->x = (PX(v->width)-resume->width)/2;
}
