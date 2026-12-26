#include <impossible/base.h>
#include <impossible/sound.h>
#include <impossible/text.h>
#include <impossible/thread.h>
#include "sounds.h"

/* A player that a test can hold up, break and take away, with an optional
   shorter idle timeout for the keep-alive tests. */
static struct {
    _Atomic int opens, closes, alive, most, plays, stops, starts;
    _Atomic int hold, held, refuse_open, refuse_close, refuse_start, refuse_play, refuse_seek, hold_close, closing, kept_open, state, open_ms, keep_ms;
    _Atomic int64_t position;
    _Atomic int heard[256];
} p;

static im_sound_out_fill filled;

static im_sound_out_result test_open(im_sound_out **player, uint32_t rate, uint32_t channels, im_sound_out_fill fill, IM_CONTEXT void *context) {
    (void)context;
    p.opens++;
    *player = NULL;
    p.held = 1;
    int64_t since = im_clock_monotonic_ns();
    while (p.hold || im_clock_monotonic_ns()-since < p.open_ms*1000000) im_thread_sleep_ms(1);
    p.held = 0;
    if (p.refuse_open || rate != SOUND_RATE || channels != 1) return IM_SOUND_OUT_NO_DEVICE;
    filled = fill;
    p.alive++;
    if (p.alive > p.most) p.most = (int)p.alive;
    p.state = IM_SOUND_OUT_IDLE;
    *player = (im_sound_out *)&p;
    return IM_SOUND_OUT_OK;
}

static im_sound_out_result test_seek(im_sound_out *player, int64_t frame) {
    if (!player || p.refuse_seek) return IM_SOUND_OUT_INVALID;
    p.position = frame;
    return IM_SOUND_OUT_OK;
}

static im_sound_out_result test_play(im_sound_out *player) {
    if (!player) return IM_SOUND_OUT_INVALID;
    if (p.refuse_play) {
        p.state = IM_SOUND_OUT_LOST;
        return IM_SOUND_OUT_NO_DEVICE;
    }
    for (int i = 0; i < SOUND_COUNT; i++) if (p.position == sound_places[i].first) p.heard[p.plays] = i;
    p.state = IM_SOUND_OUT_PLAYING;
    p.plays++;
    return IM_SOUND_OUT_OK;
}

static im_sound_out_result test_stop(im_sound_out *player) {
    if (!player) return IM_SOUND_OUT_INVALID;
    p.state = IM_SOUND_OUT_IDLE;
    p.stops++;
    return IM_SOUND_OUT_OK;
}

static im_sound_out_result test_look(im_sound_out *player, im_sound_out_info *info) {
    if (!player) return IM_SOUND_OUT_INVALID;
    *info = (im_sound_out_info){.state=(im_sound_out_state)p.state};
    return IM_SOUND_OUT_OK;
}

static im_sound_out_result test_close(im_sound_out **player) {
    if (!*player) return IM_SOUND_OUT_INVALID;
    if (p.refuse_close) { /* its state is what it was, as in the SDK */
        p.kept_open++;
        return IM_SOUND_OUT_FAILED;
    }
    p.closing = 1;
    while (p.hold_close) im_thread_sleep_ms(1);
    p.closing = 0;
    p.closes++;
    p.alive--;
    *player = NULL;
    return IM_SOUND_OUT_OK;
}

static im_status test_wait(im_cond *cond, im_mutex *mutex, uint32_t milliseconds) {
    int keep = p.keep_ms;
    return im_cond_wait_ms(cond,mutex,milliseconds == 10000 && keep ? (uint32_t)keep : milliseconds);
}

static im_status test_start(im_thread **thread, void (*routine)(IM_CONTEXT void *context), IM_CONTEXT void *context) {
    p.starts++;
    return p.refuse_start ? IM_ERR_NO_RESOURCES : im_thread_start(thread,routine,context);
}

#define im_sound_out_open test_open
#define im_sound_out_play test_play
#define im_sound_out_seek test_seek
#define im_sound_out_stop test_stop
#define im_sound_out_look test_look
#define im_sound_out_close test_close
#define im_cond_wait_ms test_wait
#define im_thread_start test_start
#include "../src/sounds.c"

#define CHECK(test) do { if (!(test)) { im_print(#test "\n"); return 1; } } while (0)
#define WAIT(test) do { int n = 0; while (!(test) && n++ < 2000) im_thread_sleep_ms(1); CHECK(test); } while (0)

static Sound wanted(void) {
    im_mutex_lock(&s.lock);
    Sound want = s.want;
    im_mutex_unlock(&s.lock);
    return want;
}

static int64_t now(void) { return im_clock_monotonic_ns()/1000000; }

static void begin(void) {
    memset(&p,0,sizeof p);
    s.want = NO_SOUND;
    s.cut = s.stop = s.ended = false;
}

/* It ends, with the player closed and the thread gone. */
static int end(void) {
    int64_t at = now();
    sounds_end();
    CHECK(now()-at < 500 && !p.alive && p.opens-p.closes <= p.opens && !s.thread);
    CHECK(p.most <= 1);
    return 0;
}

static int nothing(void) {
    begin();
    im_thread_sleep_ms(80);
    CHECK(!p.starts && !p.opens);
    return end();
}

/* What the device is given from the frame that the player went to, asked for in the SDK's own steps. */
static int carried(Sound sound, int64_t until) {
    static int16_t out[480];
    SoundPlace place = sound_places[sound];
    int64_t at = 0;
    while (at < until) {
        uint32_t due = place.count-at < 480 ? (uint32_t)(place.count-at) : 480, count = filled(NULL,p.position+at,out,480);
        CHECK(count == due);
        CHECK(!memcmp(out,sound_samples+place.first+at,count*sizeof *out));
        at += count;
    }
    CHECK(at < place.count || !filled(NULL,p.position+at,out,480));
    return 0;
}

static int each(void) {
    begin();
    for (int i = 0; i < 2*SOUND_COUNT; i++) {
        Sound sound = (Sound)(i%SOUND_COUNT);
        sounds_play(sound);
        WAIT(p.plays == i+1);
        CHECK(p.heard[i] == i%SOUND_COUNT);
        CHECK(!carried(sound,i < SOUND_COUNT ? sound_places[sound].count : 480)); /* whole, then each cut by the next */
        if (i == 0) im_thread_sleep_ms(80); /* a brief scheduling pause must not expire the ten-second keep-alive */
    }
    CHECK(p.starts == 1 && p.opens == 1 && !p.stops); /* the next cuts the one before by its seek */
    return end();
}

static int latest(void) {
    begin();
    p.hold = 1;
    sounds_play(OPEN_SOUND);
    WAIT(p.held);
    sounds_play(FLAG_SOUND);
    sounds_play(LOSS_SOUND);
    p.hold = 0;
    WAIT(p.plays);
    im_thread_sleep_ms(20);
    CHECK(p.plays == 1 && p.heard[0] == LOSS_SOUND);
    return end();
}

static int kept(void) {
    begin();
    p.keep_ms = 50;
    sounds_play(OPEN_SOUND);
    WAIT(p.plays == 1);
    WAIT(p.closes == 1);
    im_thread_sleep_ms(120);
    CHECK(p.opens == 1 && p.closes == 1);
    sounds_play(FLAG_SOUND);
    WAIT(p.plays == 2);
    CHECK(p.opens == 2 && p.heard[1] == FLAG_SOUND);
    return end();
}

static int refused(void) {
    begin();
    p.refuse_start = 1;
    sounds_play(OPEN_SOUND);
    CHECK(p.starts == 1 && !s.thread && wanted() == NO_SOUND);
    p.refuse_start = 0;
    p.refuse_open = 1;
    sounds_play(OPEN_SOUND);
    WAIT(p.opens == 1);
    im_thread_sleep_ms(20);
    CHECK(p.opens == 1 && !p.plays); /* it is dropped, not tried again and again */
    p.refuse_open = 0;
    sounds_play(WIN_SOUND);
    WAIT(p.plays == 1);
    CHECK(p.heard[0] == WIN_SOUND);
    p.refuse_seek = 1;
    sounds_play(FLAG_SOUND);
    WAIT(wanted() == NO_SOUND);
    im_thread_sleep_ms(20);
    CHECK(p.plays == 1); /* never the sound before instead */
    p.refuse_seek = 0;
    p.state = IM_SOUND_OUT_LOST;
    sounds_play(FLAG_SOUND);
    WAIT(p.plays == 2);
    CHECK(p.opens == 3 && p.closes == 1 && p.heard[1] == FLAG_SOUND);
    p.refuse_play = 1;
    sounds_play(OPEN_SOUND);
    WAIT(p.state == IM_SOUND_OUT_LOST);
    p.refuse_play = 0;
    p.refuse_close = 1;
    sounds_play(OPEN_SOUND);
    im_thread_sleep_ms(20);
    CHECK(p.plays == 2 && p.opens == 3); /* never a second player beside one that does not close */
    p.refuse_close = 0;
    sounds_play(LOSS_SOUND);
    WAIT(p.plays == 3);
    CHECK(p.heard[2] == LOSS_SOUND);
    return end();
}

/* What is asked for while the device opens is tried though that opening fails. */
static int newer(void) {
    begin();
    p.hold = p.refuse_open = 1;
    sounds_play(OPEN_SOUND);
    WAIT(p.held);
    sounds_play(FLAG_SOUND);
    p.hold = 0;
    WAIT(p.opens == 2);
    im_thread_sleep_ms(20);
    CHECK(p.opens == 2 && !p.plays); /* each once */
    CHECK(!end());
    begin();
    p.hold = p.refuse_open = 1;
    sounds_play(OPEN_SOUND);
    WAIT(p.held);
    sounds_play(NO_SOUND);
    p.hold = 0;
    im_thread_sleep_ms(20);
    CHECK(p.opens == 1 && !p.plays);
    return end();
}

/* A player that was told to end and did not is never played again, though it looks well. */
static int unclosed(void) {
    begin();
    p.keep_ms = 50;
    p.refuse_close = 1;
    sounds_play(OPEN_SOUND);
    WAIT(p.plays == 1);
    WAIT(p.kept_open); /* ten seconds without a sound */
    CHECK(p.state != IM_SOUND_OUT_LOST);
    int before = p.kept_open;
    sounds_play(FLAG_SOUND);
    WAIT(p.kept_open > before && wanted() == NO_SOUND);
    im_thread_sleep_ms(20);
    CHECK(p.plays == 1 && p.opens == 1);
    p.refuse_close = 0;
    sounds_play(WIN_SOUND);
    WAIT(p.plays == 2);
    CHECK(p.opens == 2 && p.closes == 1 && p.heard[1] == WIN_SOUND);
    return end();
}

static void let_go(IM_CONTEXT void *context) {
    (void)context;
    im_thread_sleep_ms(100);
    p.hold = 0;
}

static int off(void) {
    begin();
    p.hold = 1;
    sounds_play(OPEN_SOUND);
    WAIT(p.held);
    sounds_play(NO_SOUND);
    p.hold = 0;
    WAIT(p.stops == 1);
    CHECK(!p.plays);
    sounds_play(FLAG_SOUND); /* on again: this one, and not the old one */
    WAIT(p.plays == 1);
    CHECK(p.heard[0] == FLAG_SOUND);
    sounds_play(NO_SOUND);
    WAIT(p.stops == 2 && p.state == IM_SOUND_OUT_IDLE);
    CHECK(!end());
    begin();
    p.hold = 1;
    sounds_play(OPEN_SOUND);
    WAIT(p.held);
    sounds_play(NO_SOUND);
    sounds_play(WIN_SOUND); /* on again while the device still opens */
    p.hold = 0;
    WAIT(p.plays == 1);
    CHECK(p.heard[0] == WIN_SOUND);
    im_thread_sleep_ms(20);
    CHECK(p.state == IM_SOUND_OUT_PLAYING); /* turning off cuts what was before it, not what came after */
    CHECK(!end());
    begin();
    p.hold = 1;
    sounds_play(OPEN_SOUND);
    WAIT(p.held);
    im_thread *closer;
    CHECK(im_thread_start(&closer,let_go,NULL) == IM_STATUS_OK);
    CHECK(!end() && !p.plays); /* the program closed while the device opened */
    im_thread_join(&closer);
    begin();
    sounds_play(NO_SOUND);
    CHECK(!p.starts);
    return end();
}

static int samples(void) {
    begin();
    sounds_play(OPEN_SOUND);
    WAIT(p.plays);
    static int16_t out[480];
    for (int i = 0; i < SOUND_COUNT; i++) {
        SoundPlace place = sound_places[i];
        for (int32_t at = 0; at < place.count; at += 480) {
            uint32_t count = filled(NULL,place.first+at,out,480), due = place.count-at < 480 ? (uint32_t)(place.count-at) : 480;
            CHECK(count == due && !memcmp(out,sound_samples+place.first+at,count*sizeof *out));
        }
        CHECK(!filled(NULL,place.first+place.count,out,480)); /* the silence behind it ends it */
    }
    CHECK(!filled(NULL,sound_sample_count,out,480) && !filled(NULL,INT64_MAX/2,out,480));
    return end();
}

/* The first call starts the thread. The hundred after it are made while the device opens, every one of them. */
static int during(void) {
    int64_t worst = 0, at = im_clock_monotonic_ns();
    int quick = 0;
    sounds_play(OPEN_SOUND);
    CHECK(im_clock_monotonic_ns()-at < 100000000); /* it does not wait for the device */
    WAIT(p.held);
    for (int i = 1; i <= 100; i++) {
        at = im_clock_monotonic_ns();
        sounds_play((Sound)(i%SOUND_COUNT));
        at = im_clock_monotonic_ns()-at;
        CHECK(p.held && p.opens == 1 && !p.plays);
        quick += at < 1000000;
        if (at > worst) worst = at;
    }
    CHECK(worst < 20000000 && quick >= 90);
    return 0;
}

/* A device that takes two seconds to open: the window waits for none of it, and then the last sound is heard alone. */
static int opening(void) {
    begin();
    p.open_ms = 2000;
    int64_t at = now();
    if (during()) return 1;
    while (p.held && now()-at < 4000) im_thread_sleep_ms(5);
    CHECK(now()-at >= 2000);
    WAIT(p.plays);
    CHECK(p.plays == 1 && p.heard[0] == 100%SOUND_COUNT && p.opens == 1);
    return end();
}

static int slow(void) {
    begin();
    p.hold = 1;
    p.refuse_start = 1;
    sounds_play(OPEN_SOUND);
    CHECK(!s.thread);
    p.refuse_start = 0;
    if (during()) return 1;
    /* A device that never answers holds the end up for a second and no longer. The program then ends with its thread in there. */
    int64_t at = now();
    sounds_end();
    at = now()-at;
    CHECK(at >= 900 && at < 1500 && p.held && s.thread);
    sounds_play(OPEN_SOUND);
    return 0;
}

/* A device that does not let itself be closed, in a process of its own: its thread stays in there. */
static int stuck(void) {
    begin();
    p.keep_ms = 50;
    p.hold_close = 1;
    sounds_play(OPEN_SOUND);
    WAIT(p.closing);
    int64_t at = now();
    sounds_end();
    at = now()-at;
    CHECK(at >= 900 && at < 1500 && p.closing && s.thread);
    return 0;
}

int im_main(void) {
    if (im_has_argument(L"stuck")) return stuck();
    static int (*const parts[])(void) = {nothing,each,latest,kept,refused,newer,unclosed,off,samples,opening,slow};
    for (unsigned i = 0; i < sizeof parts/sizeof *parts; i++) if (parts[i]()) {
        im_print("part ");
        im_print((char[]){(char)('a'+i),'\n',0});
        return 1;
    }
    return 0;
}
