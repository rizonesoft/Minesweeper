#include "sounds.h"
#include <impossible/sound.h>
#include <impossible/thread.h>

enum { KEEP = 10000, PATIENCE = 1000 }; /* ms: how long an unused device is kept, and how long the end waits */

/* Static, because a thread that never comes back from its device outlives sounds_end. */
static struct {
    im_mutex lock;
    im_cond wake, over;
    im_thread *thread;
    Sound want;
    bool cut, stop, ended;
} s = {.lock = IM_MUTEX_INIT, .wake = IM_COND_INIT, .over = IM_COND_INIT, .want = NO_SOUND};

/* It runs on the player's thread and reads constants alone. */
static uint32_t fill(IM_CONTEXT void *context, int64_t first, int16_t *samples, uint32_t frames) {
    (void)context;
    for (int i = 0; i < SOUND_COUNT; i++) {
        int64_t left = sound_places[i].first+sound_places[i].count-first;
        if (first < sound_places[i].first || left <= 0) continue;
        uint32_t count = left < frames ? (uint32_t)left : frames;
        memcpy(samples,sound_samples+first,count*sizeof *samples);
        return count;
    }
    return 0;
}

/* One that cannot be closed is kept and closed later, so there are never two.
   It has been told to end by then and plays nothing more, whatever it says of itself. */
static bool close_player(im_sound_out **player, bool *ending) {
    *ending = *player && im_sound_out_close(player) != IM_SOUND_OUT_OK;
    return !*ending;
}

static bool ready_player(im_sound_out **player, bool *ending) {
    im_sound_out_info info;
    if (*player && !*ending && im_sound_out_look(*player,&info) == IM_SOUND_OUT_OK && info.state != IM_SOUND_OUT_LOST) return true;
    return close_player(player,ending) && im_sound_out_open(player,SOUND_RATE,1,fill,NULL) == IM_SOUND_OUT_OK;
}

static void work(IM_CONTEXT void *context) {
    (void)context;
    im_sound_out *player = NULL;
    bool ending = false;
    im_mutex_lock(&s.lock);
    while (!s.stop) {
        if (s.cut) {
            s.cut = false;
            im_mutex_unlock(&s.lock);
            if (player) im_sound_out_stop(player);
            im_mutex_lock(&s.lock);
        } else if (s.want != NO_SOUND) {
            /* Taken before the device opens, which takes a while and can fail: what is
               wanted by then, another sound or none, has a turn of its own. */
            Sound sound = s.want;
            s.want = NO_SOUND;
            im_mutex_unlock(&s.lock);
            bool ready = ready_player(&player,&ending);
            im_mutex_lock(&s.lock);
            if (!ready || s.stop || s.cut || s.want != NO_SOUND) continue;
            im_mutex_unlock(&s.lock);
            /* A player that did not go to the sound would play the one before again. */
            if (im_sound_out_seek(player,sound_places[sound].first) == IM_SOUND_OUT_OK) im_sound_out_play(player);
            im_mutex_lock(&s.lock);
        } else if (im_cond_wait_ms(&s.wake,&s.lock,player ? KEEP : IM_WAIT_FOREVER) == IM_ERR_TIMEOUT &&
                   !s.stop && !s.cut && s.want == NO_SOUND) {
            im_mutex_unlock(&s.lock);
            close_player(&player,&ending);
            im_mutex_lock(&s.lock);
        }
    }
    im_mutex_unlock(&s.lock);
    if (player) im_sound_out_close(&player);
    im_mutex_lock(&s.lock);
    s.ended = true;
    im_cond_signal(&s.over);
    im_mutex_unlock(&s.lock);
}

void sounds_play(Sound sound) {
    im_mutex_lock(&s.lock);
    if (sound == NO_SOUND) {
        s.want = NO_SOUND;
        s.cut = true;
    } else if (!s.stop && (s.thread || im_thread_start(&s.thread,work,NULL) == IM_STATUS_OK)) s.want = sound;
    im_cond_signal(&s.wake);
    im_mutex_unlock(&s.lock);
}

void sounds_end(void) {
    im_mutex_lock(&s.lock);
    s.stop = true;
    im_cond_signal(&s.wake);
    int64_t until = im_clock_monotonic_ns()+PATIENCE*(int64_t)1000000;
    while (s.thread && !s.ended) {
        int64_t left = (until-im_clock_monotonic_ns())/1000000;
        if (left <= 0) break;
        im_cond_wait_ms(&s.over,&s.lock,(uint32_t)left);
    }
    bool ended = s.ended;
    im_mutex_unlock(&s.lock);
    if (ended) im_thread_join(&s.thread);
}
