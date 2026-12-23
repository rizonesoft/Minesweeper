#pragma once
#include <stdint.h>

typedef enum { OPEN_SOUND, FLAG_SOUND, WIN_SOUND, LOSS_SOUND, SOUND_COUNT, NO_SOUND = SOUND_COUNT } Sound;

enum { SOUND_RATE = 24000 };

/* The recording holds all sounds behind each other, with silence between. */
typedef struct { int32_t first, count; } SoundPlace;
extern const SoundPlace sound_places[SOUND_COUNT];
extern const int16_t sound_samples[];
extern const int sound_sample_count;

/* Play a sound in place of the one that plays or waits, or with NO_SOUND end
   both. It returns at once: a thread of its own waits for the device. Without
   a device the sound is dropped, and the next one tries again. */
void sounds_play(Sound sound);
/* End all of it before the program ends. It waits a second at most, also for a
   device that never answers. */
void sounds_end(void);
