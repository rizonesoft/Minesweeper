#include "harness.h"
#include <impossible/appearance.h>

enum { CHOICES = 3, SWITCHES = 4, THEME_AT = 13 };
static const char *const themes[CHOICES] = {"Use system setting","Light","Dark"};
static const Control switches[SWITCHES] = {QUESTIONS,TIMER,SOUNDS,ANIMATIONS};

/* The look that Windows has. */
static im_appearance windows_look;
bool test_appearance(const im_window *w, im_appearance *out) {
    (void)w;
    *out = windows_look;
    return true;
}
static im_appearance look(int kind) {
    if (kind == 2) return contrast();
    im_appearance a;
    im_appearance_defaults(&a);
    a.palette.theme = kind ? IM_LIGHT : IM_DARK;
    return a;
}

static uint8_t *value(Control id) {
    Settings *s = &g->settings;
    return id == QUESTIONS ? &s->questions : id == TIMER ? &s->timer : id == SOUNDS ? &s->sounds : &s->animations;
}
static uint8_t *filed(Control id) { return &disk[THEME_AT+id-THEME]; }
static int settled(void) {
    CHECK(filed(THEME)[0] == g->settings.theme);
    for (int i = 0; i < SWITCHES; i++) CHECK(*filed(switches[i]) == *value(switches[i]));
    return 0;
}

static bool is_open(void) { return v->dialog.owner && v->dialog_kind == SETTINGS && named("Settings"); }
static int reach(int device) {
    CHECK(!pick(device,MORE,3) && is_open() && v->focus == ALTERNATE);
    return 0;
}
static void combined(int k, uint32_t mods, bool down) {
    window.event(&window,&(im_event){.kind=down ? IM_KEY_DOWN : IM_KEY_UP,.key=k,.mods=mods});
}
static void tabbed(Control id) {
    for (int i = 0; i < 6 && v->focus != id; i++) press(TAB);
}

/* The ways to open the list of themes. */
enum { BY_ENTER = KEYS, BY_SPACE, BY_ALT, WAYS };
static int list(int way) {
    if (way < KEYS) push(way,THEME);
    else {
        tabbed(THEME);
        if (way == BY_ALT) {
            key(ALT,true);
            combined(DOWN,IM_MOD_ALT,true);
            combined(DOWN,IM_MOD_ALT,false);
            key(ALT,false);
        } else press(way == BY_ENTER ? ENTER : SPACE);
    }
    CASE(v->menu.open && v->menu_button == THEME && v->menu.count == CHOICES && is_open() && v->focus == THEME,way,v->menu.open,v->focus,0);
    return 0;
}
static int select(int way, int choice) {
    CHECK(!list(way));
    if (way < KEYS) {
        im_fixed x, y;
        row(choice,&x,&y);
        tap(way,x,y);
    } else {
        press(HOME);
        for (int i = 0; i < choice; i++) press(DOWN);
        press(choice&1 ? SPACE : ENTER);
    }
    CASE(!v->menu.open && is_open() && v->focus == THEME && g->settings.theme == choice && named(themes[choice]),way,choice,v->focus,g->settings.theme);
    return 0;
}

static Style expected;
static uint32_t behind_title[WIDE];
/* Paint as the window does, with its title bar, and find the colours of the
   theme that wins, on the bar as well. */
static int painted(int system, int choice) {
    windows_look = look(system);
    style_update(&expected,&windows_look,(ThemeChoice)choice);
    im_canvas c = {.full_redraw=true,.pixels=pixels,.scale=1,.width=v->width,.height=v->height};
    v->caption_live = true;
    v->caption_height = 32;
    v->insets = (im_caption_metrics){.right_inset=138,.dpi=96};
    window.active = true;
    view_paint(&window,&c);
    v->caption_live = false;
    v->caption_height = 0;
    CHECK(!v->failed);
    CASE(!memcmp(v->style.colour,expected.colour,sizeof expected.colour) && v->style.palette.theme == expected.palette.theme,system,choice,0,0);
    surface_rows(behind_title,v->width,1,&expected,true,false,2,v->height);
    for (int x = 130; x < v->width-140; x++)
        CASE(within(pixels[2*v->width+x] & 0xffffff,behind_title[x] & 0xffffff,3),system,choice,x,1);
    const Element *panel = named("dlg");
    if (panel) {
        int x = (panel->x+PX(6))/IM_ONE, y = (control(ALTERNATE)->y+PX(16))/IM_ONE;
        CASE(within(pixels[y*v->width+x] & 0xffffff,expected.colour[MS_SolidBackgroundFillColorBase] & 0xffffff,2),system,choice,x,y);
    }
    static const im_window_theme_mode modes[] = {IM_WINDOW_THEME_AUTO,IM_WINDOW_THEME_LIGHT,IM_WINDOW_THEME_DARK};
    CHECK(window.theme_mode == modes[choice]);
    return 0;
}

static int coloured(void) {
    for (int system = 0; system < 3; system++) for (int choice = 0; choice < CHOICES; choice++) {
        CHECK(!easy(AT_PLAYING) && !reach(MOUSE) && !select(MOUSE,(choice+1)%3) && !select(MOUSE,choice));
        CHECK(!painted(system,choice));
        press(ESCAPE);
        CHECK(!v->dialog.owner);
        for (int other = 0; other < 3; other++) CHECK(!painted((system+other)%3,choice));
        CHECK(!start_with(choice) && !painted(system,choice));
    }
    /* Contrast wins while it lasts, and the choice comes back after it. */
    for (int choice = 1; choice < CHOICES; choice++) for (int between = 0; between < 2; between++) {
        CHECK(!easy(AT_PLAYING) && !reach(MOUSE) && !select(MOUSE,3-choice) && !select(MOUSE,choice) && !painted(choice&1 ? 0 : 1,choice));
        int now = choice;
        window.event(&window,&(im_event){.kind=IM_THEME_CHANGED});
        CHECK(is_open() && !painted(2,now));
        if (between) {
            now = 3-choice;
            CHECK(!select(KEYS,now) && !painted(2,now));
        }
        CHECK(!list(MOUSE) && checked(now) && !checked(3-now) && !checked(0) && *filed(THEME) == now && !painted(2,now));
        press(ESCAPE);
        window.event(&window,&(im_event){.kind=IM_THEME_CHANGED});
        CHECK(is_open() && !painted(now&1 ? 0 : 1,now) && *filed(THEME) == now && named(themes[now]));
    }
    return 0;
}

static const Element *clock_symbol(void) {
    for (int i = 0; i < v->count; i++) if (v->items[i].icon == IM_ICON_CLOCK) return &v->items[i];
    return NULL;
}
static bool timed_page(void) { return clock_symbol() && named(v->seconds) && *v->seconds; }

static int clock_shown(void) {
    for (int s = 0; s < SITUATIONS; s++) for (int device = 0; device < 4; device++) {
        CHECK(!easy(s) && timed_page() && !follow());
        Element at = *clock_symbol(), digits = *named(v->seconds);
        int count = v->count;
        for (int on = 0; on < 2; on++) {
            CHECK(!reach(device));
            if (device == KEYS) { tabbed(TIMER); press(SPACE); }
            else push(device,TIMER);
            press(ESCAPE);
            if (device == KEYS) press(ESCAPE);
            twin.settings.timer = (uint8_t)on;
            CASE(!v->dialog.owner && g->settings.timer == on && !same(),s,device,on,0);
            if (!on) {
                CASE(!clock_symbol() && v->count == count-2,s,device,v->count,count);
                ms += 3000;
                window.tick(&window);
                CHECK(!same() && !draw());
                if (s == AT_PLAYING) CHECK(board_seconds(&g->board,ms) >= 4);
                CHECK(!start() && !clock_symbol() && !draw());
                /* A pause shows none either. The program starts in one. */
                if (s == AT_PLAYING) CHECK(g->board.paused && view_pause(v,false) && !clock_symbol() && !follow());
                else CHECK(!follow());
            } else {
                CHECK(timed_page());
                CASE(clock_symbol()->x+clock_symbol()->width+PX(8) == named(v->seconds)->x && clock_symbol()->y == at.y &&
                     named(v->seconds)->x+named(v->seconds)->width == digits.x+digits.width,s,device,0,1);
            }
        }
    }
    /* The window wakes each second for a clock that is seen, and for none else. */
    for (int on = 0; on < 2; on++) {
        CHECK(!easy(AT_PLAYING));
        g->settings.timer = (uint8_t)on;
        im_canvas c = {.full_redraw=true,.pixels=pixels,.scale=1,.width=v->width,.height=v->height-32};
        next_frame = 0;
        view_paint(&window,&c);
        CASE(!v->failed && (on ? next_frame > 0 && next_frame <= 1000 : !next_frame),on,(int)next_frame,0,0);
    }
    /* A win without a clock on the page still says and keeps its time. */
    CHECK(!easy(AT_PLAYING));
    memset(g->scores,0,sizeof g->scores);
    g->settings.timer = 0;
    ms += 4000;
    for (int i = g->board.left; g->board.state == PLAYING; i++) {
        if (g->cells[i].open) continue;
        im_rect r = tile_box(v,i,IM_ONE,0);
        tap(MOUSE,(r.left+r.right)/2,(r.top+r.bottom)/2);
    }
    CHECK(g->board.state == CLEARED && im_equal(v->headline,"Cleared in 00:05.") && !clock_symbol());
    CHECK(!pick(MOUSE,MORE,1) && named("00:05"));
    return 0;
}

static int inked(const Element *e, uint32_t colour, im_fixed step) {
    int n = 0;
    for (im_fixed y = e->y; y < e->y+e->height; y += step) for (im_fixed x = e->x; x < e->x+e->width; x += step)
        n += within(pixel(x,y),colour,12);
    return n;
}

/* Track, knob and ring as they are on the screen. */
static int drawn(void) {
    static const float scales[] = {1,1.5f,3};
    for (int z = 0; z < 3; z++) for (int theme = 0; theme < 3; theme++) for (int on = 0; on < 2; on++) for (int state = 0; state < 4; state++) {
        enum { REST, HOVER, PRESS, RING };
        scale = 1;
        CHECK(!easy(AT_PLAYING));
        g->settings.sounds = (uint8_t)on;
        CHECK(!reach(MOUSE));
        im_appearance system = look(theme);
        style_update(&v->style,&system,FOLLOW_SYSTEM);
        scale = scales[z];
        CHECK(!draw());
        im_fixed x, y;
        middle(control(SOUNDS),&x,&y);
        if (state == HOVER) hover(x,y);
        if (state == PRESS) send(MOUSE,true,x,y);
        if (state == RING) tabbed(SOUNDS);
        CHECK(!draw());
        const uint32_t *c = v->style.colour;
        const Element *e = control(SOUNDS), *panel = named("dlg"), *card = e-3, *knob = e+1;
        CHECK(im_equal(card->name,"card") && im_equal(knob->name,"knob"));
        uint32_t upper = over(over(c[MS_SolidBackgroundFillColorBase] & 0xffffff,c[MS_dialogtop]),c[MS_CardBackgroundFillColorDefault]);
        uint32_t track = over(upper,c[on ? MS_cyan : MS_ControlAltFillColorSecondary]);
        uint32_t dot = over(track,c[on ? MS_toggleKnob : MS_TextFillColorSecondary]);
        (void)panel;
        CASE(close_to(pixel(card->x+PX(6),card->y+PX(28)),upper),z,theme,on,state);
        im_fixed cy = e->y+PX(10), left = e->x+PX(10), right = e->x+PX(30), half = IM_ONE/2;
        CASE(close_to(pixel(on ? right : left,cy),dot) && close_to(pixel(on ? left : right,cy),track),z,theme,on,state);
        /* How far the knob reaches: 6 from its middle, 7 under the pointer, 17 wide when pressed. */
        im_fixed centre = on ? right : left, inward = on ? -IM_ONE : IM_ONE;
        int reach_in = state == HOVER ? 7 : state == PRESS ? 10 : 6, reach_up = state == HOVER || state == PRESS ? 7 : 6;
        CASE(close_to(pixel(centre+(im_fixed)(((int64_t)inward*(2*reach_in-3))/2),cy),dot) &&
             close_to(pixel(centre+(im_fixed)(((int64_t)inward*(2*reach_in+3))/2),cy),track),z,theme,on,state);
        CASE(close_to(pixel(centre,cy-PX(reach_up)+PX(1)+half),dot) && close_to(pixel(centre,cy-PX(reach_up)-PX(1)),track),z,theme,on,state);
        if (!on) CASE(!close_to(pixel(e->x+PX(20),e->y+half/2),track),z,theme,on,state);
        uint32_t ring = over(upper,c[MS_TextFillColorPrimary]);
        CASE(close_to(pixel(e->x+PX(20),e->y-PX(2)),state == RING ? ring : upper) &&
             within(pixel(e->x-PX(2),cy),state == RING ? ring : upper,16) && close_to(pixel(e->x+PX(20),e->y-half),upper),z,theme,on,state);
        /* The words, the button of the list and its mark. */
        const Element *button = control(THEME);
        CASE(inked(button-2,over(upper,c[MS_TextFillColorPrimary]),IM_ONE/2) > 20 && inked(button-1,over(upper,c[MS_TextFillColorSecondary]),IM_ONE/2) > 20,z,theme,on,state);
        uint32_t face = pixel(button->x+PX(6),button->y+PX(16));
        CASE(inked(button+1,over(face,c[MS_TextFillColorPrimary]),IM_ONE/2) > 20,z,theme,on,state);
        int marked = 0;
        const Element *mark = button+2;
        for (im_fixed py = mark->y; py < mark->y+mark->height; py += half) for (im_fixed px = mark->x; px < mark->x+mark->width; px += half)
            marked += !within(pixel(px,py),face,60);
        CASE(marked > 5,z,theme,on,marked);
        if (state == PRESS) window.event(&window,&(im_event){.kind=IM_WINDOW_FOCUS_LOST});
    }
    /* The words of a button stand in its middle, as the frames of the design have them. */
    scale = 1;
    CHECK(!easy(AT_PLAYING) && !reach(MOUSE) && !draw());
    const Element *close = control(ALTERNATE);
    int top = 99, bottom = 0;
    uint32_t ground = pixel(close->x+PX(9),close->y+PX(16));
    for (int y = 3; y < 29; y++) for (int x = 20; x < close->width/IM_ONE-20; x++)
        if (!within(pixel(close->x+PX(x),close->y+PX(y)),ground,90)) {
            if (y < top) top = y;
            bottom = y;
        }
    CASE(top == 11 && bottom == 20,top,bottom,0,0);
    /* One outline, with a second line below. */
    style_update(&v->style,&(im_appearance){0},FORCE_LIGHT);
    CHECK(!draw());
    close = control(ALTERNATE);
    im_fixed x = close->x+PX(40);
    uint32_t base = v->style.colour[MS_SolidBackgroundFillColorBase] & 0xffffff;
    CHECK(within(pixel(x,close->y),over(over(base,v->style.colour[MS_ControlFillColorDefault]),v->style.colour[MS_ControlStrokeColorDefault]),9));
    CHECK((pixel(x,close->y+PX(31)) & 255)+30 < (pixel(x,close->y) & 255));
    return 0;
}

static bool at_px(int device, bool down, int x, int y) {
    im_event e = contact(device,down,0,PX(32));
    e.x = x;
    e.y = y;
    return window.event(&window,&e);
}

static int rung, hushed;
static Sound last_rung;
static void ring(Sound sound) { rung++; hushed += sound == NO_SOUND; last_rung = sound; }

/* The next square without a mine, opened. The mines come first. */
static bool opens_one(void) {
    for (int i = g->board.left; i < g->board.count; i++) if (!g->cells[i].open) {
        im_rect r = tile_box(v,i,IM_ONE,0);
        tap(MOUSE,(r.left+r.right)/2,(r.top+r.bottom)/2);
        return g->cells[i].open && g->board.state == PLAYING;
    }
    return false;
}

/* Off, on and off again by the switch itself, with a move after each. */
static int switched(void) {
    for (int device = 0; device <= KEYS; device++) {
        CHECK(!easy(AT_PLAYING) && !g->settings.sounds);
        v->sound = ring;
        rung = hushed = 0;
        CASE(opens_one() && !rung,device,rung,0,0);
        for (int on = 1; on >= 0; on--) {
            CHECK(!reach(MOUSE));
            if (device < KEYS) push(device,SOUNDS);
            else {
                tabbed(SOUNDS);
                press(SPACE);
            }
            CASE(g->settings.sounds == on && rung == !on && hushed == !on,device,on,rung,hushed);
            press(27);
            CHECK(!is_open() && !g->board.paused);
            rung = hushed = 0;
            CASE(opens_one() && rung == on && !hushed && (!on || last_rung == OPEN_SOUND),device,on,rung,(int)last_rung);
            rung = 0;
        }
    }
    return 0;
}

static int turned(void) {
    enum { SPACED = KEYS, ENTERED, DEVICES };
    for (int i = 0; i < SWITCHES; i++) for (int device = 0; device < DEVICES; device++) for (int s = 0; s < SITUATIONS; s++) {
        Control id = switches[i];
        CHECK(!easy(s) && !reach(MOUSE) && !follow());
        v->sound = ring;
        for (int turn = 0; turn < 2; turn++) {
            uint8_t before = *value(id), *copy = &((uint8_t *)&twin.settings)[id-THEME];
            CHECK(*copy == before);
            if (device < KEYS) push(device,id);
            else {
                tabbed(id);
                press(device == SPACED ? SPACE : ENTER);
            }
            CHECK(rung == (id == SOUNDS && before) && hushed == rung); /* turning sounds off ends the one that plays */
            rung = hushed = 0;
            *copy = !before;
            CASE(*value(id) == !before && v->focus == id && is_open() && v->keyboard == (device >= KEYS),i,device,s,turn);
            CASE(writes == turn+1 && !settled() && !same(),i,device,s,turn);
            CHECK((control(id)->fill == MS_cyan) == !before);
        }
    }
    for (int i = 0; i < SWITCHES; i++) for (int device = 0; device < DEVICES; device++) {
        enum { HELD, CANCELLED, UNFOCUSED, ELSEWHERE, ESCAPED, MOVED_ON, OTHER, CASES };
        for (int kind = 0; kind < CASES; kind++) {
            Control id = switches[i];
            bool keys = device >= KEYS;
            int k = device == SPACED ? SPACE : ENTER;
            if ((kind == CANCELLED || kind == ELSEWHERE) && keys) continue;
            if (kind == OTHER && device != TOUCH) continue;
            CHECK(!easy(AT_PLAYING) && !reach(MOUSE));
            uint8_t before = *value(id);
            im_fixed x, y, tx, ty;
            middle(control(id),&x,&y);
            middle(control(switches[(i+1)%SWITCHES]),&tx,&ty);
            if (keys) { tabbed(id); key(k,true); }
            else send(device,true,x,y);
            CASE(v->pressed == id && *value(id) == before,i,device,kind,v->pressed);
            if (kind == HELD) for (int n = 0; n < 9; n++) {
                if (keys) window.event(&window,&(im_event){.kind=IM_KEY_DOWN,.key=k,.key_repeat=true});
                else { ms += 400; window.tick(&window); }
                CHECK(*value(id) == before && !writes);
            }
            if (kind == CANCELLED) {
                im_event e = contact(device,true,x,y);
                e.kind = device ? IM_TOUCH_CANCEL : IM_POINTER_CANCEL;
                window.event(&window,&e);
            }
            if (kind == UNFOCUSED) window.event(&window,&(im_event){.kind=IM_WINDOW_FOCUS_LOST});
            if (kind == ESCAPED) press(ESCAPE);
            if (kind == MOVED_ON) press(TAB);
            if (kind == OTHER) {
                im_event e = contact(TOUCH,true,tx,ty);
                e.pointer_id += 5;
                window.event(&window,&e);
                e.kind = IM_TOUCH_UP;
                window.event(&window,&e);
                CHECK(!writes && v->pressed == id);
            }
            if (kind == ELSEWHERE) {
                im_event e = contact(device,true,tx,ty);
                e.kind = device ? IM_TOUCH_MOVE : IM_POINTER_MOVE;
                e.mouse_button = 0;
                window.event(&window,&e);
                CASE(!v->pressed,i,device,kind,v->pressed);
                send(device,false,tx,ty);
            } else if (keys) key(k,false);
            else send(device,false,x,y);
            bool turns = kind == HELD || kind == OTHER;
            CASE(*value(id) == (turns ? !before : before) && writes == turns && is_open() && !v->pressed,i,device,kind,writes);
            for (int n = 0; n < SWITCHES; n++) if (n != i) CHECK(*value(switches[n]) == (n != 2));
        }
    }
    /* A second key while the first is down does nothing, nor does a key while a finger is. */
    for (int i = 0; i < 2; i++) {
        CHECK(!easy(AT_PLAYING) && !reach(MOUSE));
        tabbed(TIMER);
        im_fixed x, y;
        middle(control(TIMER),&x,&y);
        if (i) send(TOUCH,true,x,y);
        else key(SPACE,true);
        press(ENTER);
        CHECK(!writes && g->settings.timer && v->pressed == TIMER);
        if (i) send(TOUCH,false,x,y);
        else key(SPACE,false);
        CHECK(writes == 1 && !g->settings.timer && !v->pressed);
    }
    /* A finger has 44 by 44, a mouse the switch alone. */
    for (int i = 0; i < SWITCHES; i++) for (int device = 0; device < KEYS; device++) {
        scale = 1;
        CHECK(!easy(AT_PLAYING) && !reach(MOUSE));
        scale = 2;
        CHECK(!draw());
        Control id = switches[i];
        const Element *e = control(id);
        int w = device == TOUCH ? 44 : 40, h = device == TOUCH ? 44 : 20;
        int left = (int)(((int64_t)2*e->x+e->width-PX(w))/IM_ONE), top = (int)(((int64_t)2*(e->y-PX(32))+e->height-PX(h))/IM_ONE);
        int mx = left+w, my = top+h, right = left+2*w, bottom = top+2*h, done = 0;
        const struct { int x, y, inside; } spots[] = {{left,my,1},{left-1,my,0},{right-1,my,1},{right,my,0},{mx,top,1},{mx,top-1,0},
                                                     {mx,bottom-1,1},{mx,bottom,0}};
        for (int n = 0; n < 8; n++) {
            uint8_t before = *value(id);
            at_px(device,true,spots[n].x,spots[n].y);
            at_px(device,false,spots[n].x,spots[n].y);
            done += spots[n].inside;
            CASE((*value(id) != before) == spots[n].inside && writes == done,i,device,n,writes);
        }
    }
    scale = 1;
    /* The second click of a double click is a click of its own here. */
    for (int i = 0; i < SWITCHES; i++) for (int device = 0; device < KEYS; device++) {
        CHECK(!easy(AT_PLAYING) && !reach(MOUSE));
        Control id = switches[i];
        uint8_t before = *value(id);
        im_fixed x, y;
        middle(control(id),&x,&y);
        CHECK(!timed(device,5000,x,y,false) && *value(id) == !before && writes == 1 && !settled());
        CHECK(!timed(device,5200,x,y,true) && *value(id) == before && writes == 2 && !settled());
    }
    return 0;
}

static int focused(int i) { return v->menu.open && v->menu.keyboard && v->menu.focus == (size_t)i; }

static int listed(void) {
    for (int way = 0; way < WAYS; way++) for (int from = 0; from < CHOICES; from++) for (int to = 0; to < CHOICES; to++) {
        CHECK(!easy(AT_PLAYING) && !reach(MOUSE));
        if (from != g->settings.theme) CHECK(!select(MOUSE,from));
        CHECK(!list(way));
        for (int i = 0; i < CHOICES; i++) CASE(checked(i) == (i == from),way,from,i,0);
        press(ESCAPE);
        CHECK(!v->menu.open && is_open() && v->focus == THEME && g->settings.theme == from);
        writes = 0;
        CHECK(!follow() && !select(way,to));
        twin.settings.theme = (uint8_t)to;
        CASE(writes == (from != to) && !settled() && !same(),way,from,to,writes);
    }
    /* A press beside it closes it and does nothing else, nor does a second one. */
    for (int device = 0; device < KEYS; device++) for (int i = 0; i < 6; i++) {
        CHECK(!easy(AT_PLAYING) && !reach(MOUSE) && !list(device));
        Control beside = i < SWITCHES ? switches[i] : i == 4 ? ALTERNATE : THEME;
        im_fixed x, y;
        middle(control(beside),&x,&y);
        if (y > v->menu_box.top && y < v->menu_box.bottom) x = control(beside)->x+PX(38);
        if (x < v->menu_box.right && x >= v->menu_box.left && y > v->menu_box.top && y < v->menu_box.bottom) continue;
        CHECK(!timed(device,5000,x,y,false));
        CASE(!v->menu.open && is_open() && v->focus == THEME && !writes,device,i,v->focus,writes);
        if (!device) CHECK(!timed(device,5200,x,y,true) && !v->menu.open && is_open() && v->focus == THEME && !writes);
    }
    /* Its keys. */
    CHECK(!easy(AT_PLAYING) && !reach(MOUSE) && !list(BY_ENTER));
    press(HOME); CHECK(focused(0));
    press(UP); CHECK(focused(2));
    press(DOWN); CHECK(focused(0));
    press(END); CHECK(focused(2));
    letter('l'); CHECK(focused(1));
    letter('D'); CHECK(focused(2));
    letter('u'); CHECK(focused(0));
    press(DOWN);
    static const int idle[] = {TAB,LEFT,RIGHT,'F','H','P',F2};
    for (unsigned i = 0; i < sizeof idle/sizeof *idle; i++) {
        press(idle[i]);
        CASE(focused(1) && v->menu_button == THEME && is_open() && !v->flag_mode && !g->board.paused,(int)i,(int)v->menu.focus,0,0);
    }
    key(ENTER,true);
    for (int i = 0; i < 9; i++) window.event(&window,&(im_event){.kind=IM_KEY_DOWN,.key=ENTER,.key_repeat=true});
    CHECK(v->menu.open && g->settings.theme == 1);
    key(ENTER,false);
    CHECK(!v->menu.open && is_open());
    /* The key that opened it, held on, chooses nothing. */
    tabbed(THEME);
    key(ENTER,true);
    for (int i = 0; i < 9; i++) window.event(&window,&(im_event){.kind=IM_KEY_DOWN,.key=ENTER,.key_repeat=true});
    key(ENTER,false);
    CHECK(v->menu.open && is_open());
    /* Its place, and that it is seen above the dialog. */
    static const float scales[] = {1,1.5f,3};
    for (int z = 0; z < 3; z++) for (int low = 0; low < 2; low++) for (int theme = 0; theme < 3; theme++) {
        scale = 1;
        CHECK(!easy(AT_PLAYING));
        int w = low ? 360 : v->width, h = low ? 182 : v->height-32;
        im_appearance system = look(theme);
        style_update(&v->style,&system,FOLLOW_SYSTEM);
        scale = scales[z];
        CHECK(!reach(MOUSE) && !draw_size(w,h) && !select(MOUSE,theme) && !list(low ? BY_SPACE : MOUSE) && !draw_size(w,h));
        const Element *fly = named("fly"), *button = control(THEME);
        CHECK(fly->width == PX(184) && fly->height == PX(112) && fly->x+fly->width == button->x+button->width);
        CASE(fly->x >= PX(4) && fly->y >= PX(36) && fly->y+fly->height <= PX(h+28),z,low,theme,fly->y/IM_ONE);
        if (!low) CHECK(fly->y == button->y+button->height+PX(4));
        const uint32_t *c = v->style.colour;
        for (int i = 0; i < CHOICES; i++) {
            const Element *label = fly;
            while (!im_equal(label->name,themes[i])) label++;
            bool lit = theme == 2 && low && !i; /* contrast fills the row with the focus */
            uint32_t ground = lit ? c[MS_hit] & 0xffffff : c[MS_opaqueFlyout] & 0xffffff;
            CASE(close_to(pixel(fly->x+fly->width-PX(12),label->y+PX(10)),ground),z,low,theme,i);
            CASE(inked(label,over(ground,c[lit ? MS_hitText : MS_TextFillColorPrimary]),IM_ONE/2) > 20,z,low,theme,i);
            CHECK(checked(i) == (i == theme));
            Element mark = *label;
            mark.x = fly->x+PX(11);
            mark.width = PX(16);
            int plain = inked(&mark,ground,IM_ONE/2), all = (int)(4*mark.width/IM_ONE*(mark.height/IM_ONE));
            CASE(i == theme ? plain < all-40 : plain == all,z,low,plain,all);
        }
    }
    scale = 1;
    return 0;
}

/* The game behind the dialog is the same with and without the list, and only it is painted. */
static int behind(void) {
    static uint32_t before[WIDE*TALL];
    for (int low = 0; low < 2; low++) {
        CHECK(!easy(AT_PLAYING));
        int w = low ? 360 : v->width, h = low ? 182 : v->height-32;
        CHECK(!reach(KEYS) && !draw_size(w,h));
        memcpy(before,pixels,sizeof before);
        int shown = v->count;
        CHECK(v->menu_first == shown && !list(BY_ALT) && !draw_size(w,h) && v->menu_first == shown && v->count > shown);
        const Element *panel = named("dlg");
        im_rect fly = v->menu_box;
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            bool dialog = PX(x) >= panel->x && PX(x) < panel->x+panel->width && PX(y+32) >= panel->y && PX(y+32) < panel->y+panel->height;
            bool list = PX(x) >= fly.left-PX(24) && PX(x) < fly.right+PX(24) && PX(y+32) >= fly.top-PX(24) && PX(y+32) < fly.bottom+PX(32);
            if (!dialog && !list) CASE(pixels[y*w+x] == before[y*w+x],low,x,y,0);
        }
        /* The page behind it as it is laid out for its paint. */
        im_dialog_window *owner = v->dialog.owner;
        v->dialog.owner = NULL;
        view_layout(v);
        CHECK(v->menu_first == v->count);
        v->dialog.owner = owner;
        view_layout(v);
    }
    return 0;
}

static int opened(void) {
    CHECK(!behind());
    static const int keys[] = {F2,'P','F','H','Z','1',LEFT,RIGHT,UP,DOWN,HOME,END,33,34};
    static const Control order[] = {ALTERNATE,THEME,QUESTIONS,TIMER,SOUNDS,ANIMATIONS};
    for (int s = 0; s < SITUATIONS; s++) for (int device = 0; device < 4; device++) for (int way = 0; way < 4; way++) {
        CHECK(!easy(s));
        v->tile_focus = 34;
        if (way == 1) { v->focus = FLAGS; }
        Control back = device == KEYS ? MORE : v->focus;
        CHECK(!follow() && !reach(device) && v->keyboard == (device == KEYS));
        const char *headline = v->headline;
        char said[sizeof v->headline];
        memcpy(said,headline,sizeof said);
        for (unsigned i = 0; i < sizeof keys/sizeof *keys; i++) {
            press(keys[i]);
            combined(keys[i],IM_MOD_CTRL,true);
            combined(keys[i],IM_MOD_CTRL,false);
            CASE(is_open() && v->focus == ALTERNATE,s,device,way,keys[i]);
        }
        /* Squares, the first row and the smoke beside the dialog. */
        const Element *panel = named("dlg");
        const im_fixed spots[][2] = {{PX(20),PX(200)},{PX(30),PX(52)},{PX(v->width/2),PX(42)},{PX(v->width-8),PX(300)},{panel->x+PX(10),panel->y+PX(20)}};
        for (int d = 0; d < KEYS; d++) for (int i = 0; i < 5; i++) {
            tap(d,spots[i][0],spots[i][1]);
            hover(spots[i][0],spots[i][1]);
            CHECK(!v->hover && v->tile_hover < 0);
        }
        CHECK(is_open() && v->focus == ALTERNATE && !v->flag_mode && !v->hint_open && v->tile_focus == 34 && !memcmp(said,v->headline,sizeof said));
        /* Round by Tab, forwards and back. */
        for (int i = 1; i <= 12; i++) { press(TAB); CASE(v->focus == order[i%6] && v->keyboard,s,device,i,v->focus); }
        for (int i = 11; i >= 0; i--) {
            combined(TAB,IM_MOD_SHIFT,true);
            CASE(v->focus == order[i%6],s,device,i,v->focus);
        }
        ms += 3000;
        window.tick(&window);
        CHECK(!draw() && !same() && !writes);
        if (way == 0 && device < KEYS) push(device,ALTERNATE);
        else press(way == 1 ? ESCAPE : way == 2 ? ENTER : SPACE);
        CASE(!v->dialog.owner && v->focus == back && v->tile_focus == 34,s,device,way,v->focus);
        CHECK(!same() && !writes && !v->held && !v->hold_due && !v->action_key);
    }
    /* While a finger or button is down no key opens the menu, so its release cannot end up here. */
    for (int device = 0; device < KEYS; device++) for (int i = 0; i < 2; i++) {
        CHECK(!easy(AT_PLAYING) && !g->cells[1].open);
        im_fixed x, y;
        im_rect r = tile_box(v,1,IM_ONE,0);
        if (i) middle(control(FLAGS),&x,&y);
        else {
            x = (r.left+r.right)/2;
            y = (r.top+r.bottom)/2;
        }
        send(device,true,x,y);
        press(ALT);
        press(RIGHT);
        press(ENTER);
        CASE(!v->dialog.owner && !v->menu.open,device,i,v->focus,0);
    }
    /* A key that was down before the dialog is let go in it and does nothing. */
    static const int held[] = {SPACE,ENTER,'F','1',F2};
    for (unsigned i = 0; i < sizeof held/sizeof *held; i++) {
        CHECK(!easy(AT_PLAYING));
        v->focus = GRID;
        v->tile_focus = 1;
        key(held[i],true);
        if (v->dialog.owner) press(ESCAPE); /* F2 asks at once */
        bool flags = v->flag_mode;
        CHECK(!reach(MOUSE) && !follow());
        writes = 0;
        key(held[i],false);
        ms += 1000;
        window.tick(&window);
        CASE(is_open() && v->focus == ALTERNATE && v->flag_mode == flags && !same() && !writes,(int)i,v->focus,v->flag_mode,writes);
        press(ESCAPE);
        CHECK(!v->dialog.owner && v->flag_mode == flags && !same());
    }
    /* The list does not open over a contact, whose release would be lost in it. */
    for (int device = 0; device < KEYS; device++) for (int blank = 0; blank < 2; blank++) {
        CHECK(!easy(AT_PLAYING) && !reach(device));
        im_fixed x, y;
        middle(control(THEME),&x,&y);
        push(device,THEME);
        press(ESCAPE);
        CHECK(is_open() && !v->menu.open && v->focus == THEME);
        if (blank) x = named("card")->x+PX(4);
        send(device,true,x,y);
        combined(DOWN,IM_MOD_ALT,true);
        combined(DOWN,IM_MOD_ALT,false);
        if (blank) press(ENTER);
        CASE(!v->menu.open && is_open(),device,blank,v->pressed,0);
        send(device,false,x,y);
        CASE(v->menu.open == !blank && !v->pressed,device,blank,v->pressed,0);
        if (v->menu.open) press(ESCAPE);
        for (int i = 0; i < 2; i++) {
            press(i ? SPACE : ENTER);
            CASE(v->menu.open && !v->pressed,device,blank,i,0);
            press(ESCAPE);
        }
    }
    key(SPACE,true); /* a key too */
    combined(DOWN,IM_MOD_ALT,true);
    CHECK(!v->menu.open);
    key(SPACE,false);
    CHECK(v->menu.open);
    enum { UNFOCUS, INACTIVE, SCALE, CHANGED, MINIMISE, LOCK, SAVE_NOTICE, KINDS };
    for (int kind = 0; kind < KINDS; kind++) for (int shown = 0; shown < 2; shown++) for (int way = 0; way < WAYS; way++) {
        CHECK(!easy(AT_PLAYING) && !reach(MOUSE));
        push(MOUSE,QUESTIONS);
        if (shown) CHECK(!list(way));
        im_event e[KINDS] = {
            [UNFOCUS]={.kind=IM_WINDOW_FOCUS_LOST},[INACTIVE]={.kind=IM_WINDOW_ACTIVE_CHANGED},
            [SCALE]={.kind=IM_DPI_CHANGED,.scale=1.5f},[CHANGED]={.kind=IM_THEME_CHANGED},
            [MINIMISE]={.kind=IM_WINDOW_MINIMIZED_CHANGED,.minimized=true},
            [LOCK]={.kind=IM_SESSION_LOCK_CHANGED,.session_locked=true},[SAVE_NOTICE]={.kind=IM_WINDOW_MOVED}};
        if (kind == SAVE_NOTICE) write_status = FILE_WRITE_ERROR;
        window.event(&window,&e[kind]);
        CASE(!!v->dialog.owner == (kind < MINIMISE) && v->menu.open == (shown && kind == CHANGED),kind,shown,way,v->menu.open);
        if (kind < MINIMISE) CHECK(is_open() && v->focus == (shown ? THEME : QUESTIONS));
        CHECK(!g->settings.questions && g->settings.timer && !v->failed);
        if (kind == SAVE_NOTICE) CHECK(v->notice && v->focus == ACCEPT);
        if (kind == MINIMISE || kind == LOCK) {
            window.event(&window,&(im_event){.kind=e[kind].kind});
            CHECK(v->focus == RESUME && g->board.paused);
        }
        v->scale = IM_ONE;
        CHECK(!draw());
    }
    return 0;
}

static void mark(int i) {
    im_rect r = tile_box(v,i,IM_ONE,0);
    im_event e = contact(MOUSE,true,(r.left+r.right)/2,(r.top+r.bottom)/2);
    e.mouse_button = IM_MOUSE_BUTTON_SECONDARY;
    e.mouse_buttons = IM_MOUSE_BUTTON_MASK_SECONDARY;
    window.event(&window,&e);
    e.kind = IM_POINTER_UP;
    e.mouse_buttons = 0;
    window.event(&window,&e);
}
static int questions(int device) {
    CHECK(!reach(device));
    if (device == KEYS) { tabbed(QUESTIONS); press(SPACE); press(ESCAPE); press(ESCAPE); }
    else { push(device,QUESTIONS); push(device,ALTERNATE); }
    CHECK(!v->dialog.owner && !v->menu.open);
    return 0;
}

static int marked(void) {
    enum { NONE, FLAGGED_MARK, QUESTION };
    for (int device = 0; device < 4; device++) for (int practice = 0; practice < 2; practice++) for (int restart = 0; restart < 2; restart++) {
        CHECK(!deal(board_level(EASY),EASY,SQUARE,practice,AT_PLAYING));
        int left = g->board.left, a = 1, b = 2, before = g->entries;
        static Cell cells[960];
        memcpy(cells,g->cells,sizeof cells);
        CHECK(!g->cells[a].open && !g->cells[b].open);
        static const int with[] = {FLAGGED_MARK,QUESTION,NONE}, without[] = {FLAGGED_MARK,NONE,FLAGGED_MARK,NONE};
        for (int i = 0; i < 3; i++) { mark(a); CASE(g->cells[a].mark == with[i],device,practice,i,g->cells[a].mark); }
        mark(b); mark(b);
        CHECK(g->cells[b].mark == QUESTION && !questions(device) && g->cells[b].mark == QUESTION && g->board.left == left);
        for (int i = 0; i < 4; i++) { mark(a); CASE(g->cells[a].mark == without[i],device,practice,i,g->cells[a].mark); }
        if (restart) {
            CHECK(!start() && g->cells[b].mark == QUESTION && !g->settings.questions);
            CHECK(view_pause(v,false));
        }
        mark(b);
        CHECK(g->cells[b].mark == FLAGGED_MARK && g->board.left == left-1);
        if (!practice) continue;
        static const int back[] = {FLAGGED_MARK,NONE,FLAGGED_MARK,NONE};
        combined('Z',IM_MOD_CTRL,true); combined('Z',IM_MOD_CTRL,false);
        CHECK(g->cells[b].mark == QUESTION);
        for (int i = 2; i >= -1; i--) {
            combined('Z',IM_MOD_CTRL,true); combined('Z',IM_MOD_CTRL,false);
            CASE(g->cells[a].mark == (i < 0 ? NONE : back[i]) && g->cells[b].mark == QUESTION,device,restart,i,g->cells[a].mark);
        }
        for (int i = 1; i >= 0; i--) {
            combined('Z',IM_MOD_CTRL,true); combined('Z',IM_MOD_CTRL,false);
            CASE(g->cells[b].mark == (i ? FLAGGED_MARK : NONE),device,restart,i,g->cells[b].mark);
        }
        for (int i = 1; i >= -1; i--) {
            combined('Z',IM_MOD_CTRL,true); combined('Z',IM_MOD_CTRL,false);
            CASE(g->cells[a].mark == (i < 0 ? NONE : with[i]) && g->cells[b].mark == NONE && g->board.left == left-(i == 0),device,restart,i,g->cells[a].mark);
        }
        /* Every mark is taken back. What is left is what was there before the first. */
        CASE(g->entries == before && !memcmp(cells,g->cells,(size_t)g->board.count*sizeof *cells),device,restart,g->entries,before);
        /* That is the opening. After it nothing is left. */
        CHECK(before == 1 && view_enabled(v,BACK));
        for (int i = 0; i < 2; i++) {
            combined('Z',IM_MOD_CTRL,true); combined('Z',IM_MOD_CTRL,false);
            CASE(!g->entries && !view_enabled(v,BACK) && g->board.state == READY,device,restart,i,g->entries);
        }
    }
    return 0;
}

/* What the reopened dialog and the page show is what the file holds. */
static int shows(const uint8_t *bytes) {
    CHECK(!!clock_symbol() == bytes[TIMER-THEME] && !reach(MOUSE));
    CHECK(named(themes[bytes[0]]) == control(THEME)+1 && im_equal((control(THEME)+1)->name,themes[bytes[0]]));
    for (int i = 0; i < SWITCHES; i++) CASE((control(switches[i])->fill == MS_cyan) == bytes[i+1],i,bytes[i+1],0,0);
    return 0;
}

static int kept(void) {
    for (int bits = 0; bits < 16; bits++) for (int theme = 0; theme < CHOICES; theme++) {
        CHECK(!easy(AT_PLAYING) && !reach(MOUSE));
        int saves = 0;
        for (int i = 0; i < SWITCHES; i++) if (*value(switches[i]) != (bits>>i & 1)) {
            push(MOUSE,switches[i]);
            CHECK(writes == ++saves && !settled());
        }
        saves += g->settings.theme != theme;
        CHECK(!select(MOUSE,theme) && writes == saves && !settled());
        CHECK(!select(KEYS,theme) && writes == saves);
        uint8_t bytes[5];
        memcpy(bytes,filed(THEME),sizeof bytes);
        CHECK(!start_with(theme) && writes == saves && !painted(theme&1,theme) && !shows(bytes));
        CHECK(!memcmp(bytes,filed(THEME),sizeof bytes));
    }
    for (int i = -1; i < SWITCHES; i++) for (int earlier = 0; earlier < 2; earlier++) {
        CHECK(!easy(AT_PLAYING));
        uint8_t bytes[5], after_it[5];
        memcpy(bytes,filed(THEME),sizeof bytes);
        write_status = FILE_WRITE_ERROR;
        if (earlier) {
            window.event(&window,&(im_event){.kind=IM_WINDOW_MOVED});
            CHECK(v->notice);
            push(MOUSE,CONTINUE_GAME);
            CHECK(!v->notice);
            press(SPACE); /* resume */
            CHECK(!g->board.paused && !v->notice);
        }
        CHECK(!reach(MOUSE));
        if (i < 0) {
            CHECK(!list(MOUSE));
            im_fixed x, y;
            row(2,&x,&y);
            tap(MOUSE,x,y);
        } else push(MOUSE,switches[i]);
        CASE(v->notice && !v->dialog.owner && !v->menu.open && v->focus == ACCEPT && im_equal(v->notice,"Game not saved"),i,earlier,0,0);
        CHECK(!memcmp(bytes,filed(THEME),sizeof bytes));
        memcpy(after_it,&g->settings,sizeof after_it);
        CHECK(after_it[i+1] == (i < 0 ? 2 : !bytes[i+1]));
        write_status = FILE_SAVED;
        press(ENTER);
        CHECK(!v->notice && !memcmp(after_it,filed(THEME),sizeof after_it) && !start_with(after_it[0]) && !memcmp(after_it,&g->settings,sizeof after_it));
    }
    return 0;
}

static void roll(int way, int down, Control from) {
    const im_rect *r = &v->dialog.layout.content;
    im_fixed x = r->left+PX(20), y = (r->top+r->bottom)/2+PX(32);
    if (from) middle(control(from),&x,&y);
    if (way == 2) press(down ? 34 : 33);
    else if (way == 3) press(down ? DOWN : UP);
    else if (way == 1) {
        send(TOUCH,true,x,y);
        im_event e = contact(TOUCH,true,x,y+PX(down ? -10 : 10));
        e.kind = IM_TOUCH_MOVE;
        window.event(&window,&e);
        send(TOUCH,false,x,y+PX(down ? -10 : 10));
    } else {
        im_event e = contact(MOUSE,false,x,y);
        e.kind = IM_POINTER_WHEEL;
        e.mouse_button = 0;
        e.dy = down ? -120 : 120;
        window.event(&window,&e);
    }
}

static uint32_t tall_frame[WIDE*TALL];
static int nearest(im_fixed y) { return (int)(((int64_t)y*v->scale/IM_ONE+IM_ONE/2)/IM_ONE); }

/* How many lines the words of a text need in this width, counted on their own. */
static int lines_of(const Element *text, im_fixed width) {
    char line[128];
    Element part = *text;
    part.name = line;
    int lines = 1, used = 0;
    for (const char *p = text->name; *p;) {
        int n = 0, gap = used > 0;
        while (p[n] && p[n] != ' ') n++;
        if (gap) line[used] = ' ';
        memcpy(line+used+gap,p,(size_t)n);
        line[used+gap+n] = 0;
        if (used && view_label(v,&part,NULL,0) > width) {
            lines++;
            used = 0;
            continue;
        }
        used += gap+n;
        p += n;
        while (*p == ' ') p++;
    }
    return lines;
}

/* The words inside their card and beside its control. */
static int wrapped(void) {
    const Element *last = NULL;
    for (int i = v->text_first; i < v->text_end; i++) {
        const Element *card = &v->items[i], *title = card+1, *caption = card+2, *e = card+3;
        if (!im_equal(card->name,"card")) continue;
        im_fixed room = e->x-PX(12)-caption->x;
        int first = lines_of(title,room), second = lines_of(caption,room);
        im_fixed high = PX(20*first+16*second+16);
        CASE(card->height == (high > PX(56) ? high : PX(56)) && title->height == PX(20*first-1) && caption->height == PX(16*second),i,first,second,card->height/IM_ONE);
        CHECK(title->y >= card->y+PX(8) && caption->y == title->y+PX(20*first) && caption->y+caption->height <= card->y+card->height-PX(8));
        CASE(caption->width == room && title->width <= room && e->x+e->width == card->x+card->width-PX(14),i,title->width/IM_ONE,room/IM_ONE,0);
        CHECK(e->y >= card->y+PX(8) && e->y+e->height <= card->y+card->height-PX(8));
        if (last) CHECK(card->y == last->y+last->height+PX(4));
        last = card;
    }
    return 0;
}

/* No ink of the words in the 12 before the control. */
static int kept_clear(uint32_t card) {
    for (int i = v->text_first; i < v->text_end; i++) {
        const Element *e = &v->items[i];
        if (e->control < THEME) continue;
        for (im_fixed y = (e-3)->y+PX(2); y < (e-3)->y+(e-3)->height-PX(2); y += IM_ONE/2)
            for (im_fixed x = e->x-PX(11); x < e->x-PX(2); x += IM_ONE/2)
                CASE(close_to(pixel(x,y),card),i,(e->x-x)/IM_ONE,(y-(e-3)->y)/IM_ONE,0);
    }
    return 0;
}

static int low(void) {
    static const float scales[] = {1,1.5f,3};
    static const Control order[] = {THEME,QUESTIONS,TIMER,SOUNDS,ANIMATIONS};
    for (int z = 0; z < 3; z++) for (int width = 360; width >= 336; width -= 24) for (int way = 0; way < 4; way++) for (int theme = 0; theme < CHOICES; theme++) {
        if (way && (theme || (z == 2 && way > 1))) continue; /* the wheel goes through all, the others through what differs */
        scale = 1;
        CHECK(!easy(AT_PLAYING));
        g->settings.theme = (uint8_t)theme;
        CHECK(!reach(MOUSE));
        scale = scales[z];
        v->width = width;
        CHECK(!draw_size(width,560) && !v->dialog.layout.limit && !wrapped());
        /* The last words of each caption are painted. */
        const uint32_t *c = v->style.colour;
        uint32_t card = over(over(c[MS_SolidBackgroundFillColorBase] & 0xffffff,c[MS_dialogtop]),c[MS_CardBackgroundFillColorDefault]);
        CHECK(!kept_clear(card));
        for (int i = 0; i < 5; i++) {
            Element part = *(control(order[i])-1);
            int lines = part.height/PX(16);
            part.height = PX(16);
            for (int n = 0; n < lines; n++, part.y += PX(16)) CASE(inked(&part,over(card,c[MS_TextFillColorSecondary]),IM_ONE/2) > 6,z,width,i,n);
        }
        memcpy(tall_frame,pixels,sizeof tall_frame);
        int tall_top = nearest(v->dialog.layout.content.top), wide = row_length;
        CHECK(!draw_size(width,182));
        const im_dialog_layout *l = &v->dialog.layout;
        CHECK(l->limit > 0 && !v->dialog.offset);
        uint32_t whole[5] = {0};
        for (int down = 1; down >= 0; down--) {
            for (int step = 0; step < 90; step++) {
                im_fixed at = v->dialog.offset;
                for (int i = 0; i < 5; i++) {
                    const Element *e = control(order[i]), *parts[] = {e-3,e-2,e-1,e};
                    for (int n = 0; n < 4; n++) {
                        im_fixed top = parts[n]->y-PX(32), tall = n == 2 ? PX(16) : parts[n]->height;
                        for (int line = 0; line < (n == 2 ? parts[n]->height/tall : 1); line++, top += tall)
                            if (top >= l->content.top && top+tall <= l->content.bottom) whole[i] |= 1u<<(n == 2 ? 3+line : n == 3 ? 2 : n);
                    }
                }
                CHECK(named("Settings")->y >= PX(32) && control(ALTERNATE)->y+PX(32+8) <= PX(32+182));
                if (!(v->scale%IM_ONE)) {
                    int top = nearest(l->content.top), left = nearest(l->content.left), bytes = (nearest(l->content.right)-left)*(int)sizeof *pixels;
                    for (int y = top+1; y < nearest(l->content.bottom)-1; y++)
                        CASE(!memcmp(pixels+y*wide+left,tall_frame+(tall_top+y-top+nearest(v->dialog.offset))*wide+left,(size_t)bytes),z,way,y,v->dialog.offset/IM_ONE);
                }
                roll(way,down,NO_CONTROL);
                v->keyboard = false;
                CHECK(!draw_size(width,182) && is_open() && !writes);
                if (v->dialog.offset == at) break;
            }
            CASE(v->dialog.offset == (down ? l->limit : 0),z,way,down,v->dialog.offset/IM_ONE);
        }
        /* The control, the title and each line are whole at some step, and by finger each card that fits. */
        for (int i = 0; i < 5; i++) {
            const Element *e = control(order[i]);
            bool fits = (e-3)->height+PX(10) <= l->content.bottom-l->content.top; /* the finger goes by 10 */
            uint32_t need = (8u<<(e-1)->height/PX(16))-2+(fits && way == 1);
            CASE((whole[i] & need) == need,z,width,10*way+i,(int)whole[i]);
        }
        /* The control with the focus is whole in view after each Tab. */
        for (int i = 0; i < 24; i++) {
            combined(TAB,i < 12 ? 0 : IM_MOD_SHIFT,true);
            const Element *e = control(v->focus);
            if (v->focus != ALTERNATE && (e-3)->height <= l->content.bottom-l->content.top) CHECK((e-3)->y-PX(32) >= l->content.top && (e-3)->y+(e-3)->height-PX(32) <= l->content.bottom);
            if (v->focus != ALTERNATE)
                CASE(e->y-PX(32+5) >= l->content.top && e->y+e->height-PX(32-5) <= l->content.bottom,z,way,i,v->focus);
            CHECK(v->dialog.offset >= 0 && v->dialog.offset <= l->limit);
        }
        /* A finger that starts on a control and turns the page turns nothing else. */
        while (v->focus != TIMER) press(TAB);
        im_fixed at = v->dialog.offset;
        roll(1,0,TIMER);
        CASE(v->dialog.offset < at && !writes && g->settings.timer && !v->menu.open,z,width,at/IM_ONE,v->dialog.offset/IM_ONE);
        /* Nor when it comes back to where it began. */
        im_fixed x, y;
        middle(control(TIMER),&x,&y);
        im_event drag = contact(TOUCH,true,x,y-PX(12));
        drag.kind = IM_TOUCH_MOVE;
        send(TOUCH,true,x,y);
        CHECK(v->pressed == TIMER);
        window.event(&window,&drag);
        CHECK(!v->pressed);
        send(TOUCH,false,x,y);
        CHECK(!writes && g->settings.timer && !v->pressed);
        /* A finger turns the page or the switch, never both, however short its way. */
        for (int way_ = -14; way_ <= 14; way_++) {
            while (v->focus != TIMER) press(TAB);
            v->dialog.offset += control(TIMER)->y+PX(10-32)-(l->content.top+l->content.bottom)/2;
            view_layout(v);
            at = v->dialog.offset;
            bool was = g->settings.timer;
            middle(control(TIMER),&x,&y);
            send(TOUCH,true,x,y);
            for (int part = 1; part <= 2; part++) {
                drag = contact(TOUCH,true,x,y+PX(way_)*part/2);
                drag.kind = IM_TOUCH_MOVE;
                window.event(&window,&drag);
            }
            send(TOUCH,false,x,y+PX(way_));
            bool turned_it = g->settings.timer != was, moved = v->dialog.offset != at;
            CASE(turned_it != moved && moved == (way_ < -8 || way_ > 8),z,width,way_,(v->dialog.offset-at)/IM_ONE);
            if (turned_it) push(TOUCH,TIMER);
            CHECK(g->settings.timer == was);
        }
        writes = 0;
        /* The pointer that rests is over what the page brings below it. */
        for (int by = 0; by < 4; by++) if (by != 1) for (int down = 0; down < 2; down++) {
            v->dialog.offset = down ? 0 : l->limit;
            view_layout(v);
            const Element *e = control(THEME);
            x = e->x+e->width-PX(20);
            y = (l->content.top+l->content.bottom)/2+PX(32);
            hover(x,y);
            int seen = 0;
            for (int i = 0; i < 30; i++) {
                if (by) roll(by,down,NO_CONTROL);
                else {
                    im_event wheel = contact(MOUSE,false,x,y);
                    wheel.kind = IM_POINTER_WHEEL;
                    wheel.mouse_button = 0;
                    wheel.dy = down ? -30 : 30;
                    window.event(&window,&wheel);
                }
                Control below = NO_CONTROL;
                for (int j = 0; j < 5; j++) {
                    e = control(order[j]);
                    if (x >= e->x && x < e->x+e->width && y >= e->y && y < e->y+e->height) below = e->control;
                }
                CASE(v->hover == below,z,10*by+down,below,v->hover);
                CHECK(!below || control(below)->state == IM_HOVER);
                seen |= 1<<(below ? below-THEME+1 : 0);
            }
            if (!by) CHECK(seen & 1 && seen & ~1);
            window.event(&window,&(im_event){.kind=IM_POINTER_LEAVE});
            roll(3,!down,NO_CONTROL);
            CHECK(!v->hover);
        }
        writes = 0;
        for (int i = 0; i < 40; i++) roll(3,1,NO_CONTROL);
        im_fixed limit = l->limit;
        CHECK(v->dialog.offset == limit && !draw_size(width,240) && v->dialog.offset == l->limit && l->limit < limit);
        CHECK(!draw_size(width,560) && !l->limit && !v->dialog.offset && !draw_size(width,182) && !v->dialog.offset);
        for (int i = 0; i < 40; i++) roll(3,1,NO_CONTROL);
        scale = scales[(z+1)%3];
        CHECK(!draw_size(width,182) && v->dialog.offset == l->limit && l->limit == limit);
    }
    scale = 1;
    return 0;
}

int im_main(void) {
    static const struct { const wchar_t *name; int (*run)(void); } parts[] = {
        {L"coloured",coloured}, {L"clock",clock_shown}, {L"drawn",drawn}, {L"turned",turned}, {L"switched",switched}, {L"listed",listed},
        {L"opened",opened}, {L"marked",marked}, {L"kept",kept}, {L"low",low},
    };
    windows_look = look(0);
    bool one = false;
    for (unsigned i = 0; i < sizeof parts/sizeof *parts; i++) one |= im_has_argument(parts[i].name);
    for (unsigned i = 0; i < sizeof parts/sizeof *parts; i++)
        if (!one || im_has_argument(parts[i].name)) CHECK(!parts[i].run());
    square_release(v);
    return 0;
}
