#include "board_view.h"
#include "motion.h"
#include "play.h"
#include "zoom.h"

bool pause_event(View *v, const im_event *event) {
    if (event->kind == IM_WINDOW_MINIMIZED_CHANGED) v->minimized = event->minimized;
    else v->locked = event->session_locked;
    /* Returning never resumes play. Lock and minimize can overlap, and
       either can arrive after focus has already left the window. */
    if (v->minimized || v->locked) {
        overlay_close(v);
        v->tap = 0;
        play_cancel(v);
        motion_end(v);
        v->held = v->hover = NO_CONTROL;
        v->tile_held = v->tile_hover = -1;
        memset(v->key_down,0,sizeof v->key_down);
        view_pause(v,true);
    }
    return true;
}

bool view_pause(View *v, bool pause) {
    if (!board_pause(&v->game.board,pause,v->now)) return false;
    overlay_close(v); /* first, since it gives the focus back */
    play_cancel(v);
    zoom_cancel(v);
    motion_end(v);
    v->hover = v->held = NO_CONTROL;
    v->tile_hover = v->tile_held = -1;
    v->focus = pause ? RESUME : GRID;
    if (pause) square_release(v);
    view_layout(v);
    if (!pause) zoom_reveal_tile(v,v->tile_focus,false);
    return true;
}

void pause_layout(View *v, const Element *board) {
    Element *veil = view_button(v,NO_CONTROL,"veil",board->x,board->width,false);
    veil->y = board->y;
    veil->height = board->height;
    veil->radius = board->radius;
    veil->fill = MS_SolidBackgroundFillColorBase;
    im_fixed visible = board->height;
    if (v->client_height && PX(v->client_height+32)-board->y < visible)
        visible = PX(v->client_height+32)-board->y;
    im_fixed mid = board->y+visible/2;
    if (visible < PX(88)) mid -= PX(5);
    Element *note = view_text(v,"The board is hidden while you are away.",0,mid-PX(26),20,14,400,MS_TextFillColorSecondary);
    note->x = (PX(v->width)-note->width)/2;
    Element *resume = view_action(v,RESUME,"Resume",PX(v->width),mid+PX(8));
    resume->x = (PX(v->width)-resume->width)/2;
}
