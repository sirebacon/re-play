#ifndef PE_RE_FAKE_AUDIO_H
#define PE_RE_FAKE_AUDIO_H
/* A made-up audio player for tests: it answers the two services RE-Play's music player asks for ("re_play_assets"
 * and "re_field_audio") and keeps time by frames, with no sound device, disc or window. A test says which sounds
 * there are and how long they run, plays frames, and reads what became of each. It also answers re_host and
 * pe_mod_log, so a test links this and not the headless host. */
#include <stddef.h>

#include "re_field_audio.h"

enum { FAKE_FPS = 30 };

/* What the player can do: an older one lacks the newest calls (struct_size), or has none at all. */
typedef enum { FAKE_FULL, FAKE_NO_FILES, FAKE_NO_VOLUME /* nor play_song_at */, FAKE_NO_AUDIO } FakePlayer;

void fake_audio_reset(FakePlayer player);          /* forgets everything */
/* A song, voice, effect or WAV file (its path) of `frames`; `loads`: the frames it is still being read. One that
 * isn't added can't be played. */
void fake_audio_add(const char *id, int frames, int loads);
void fake_audio_frame(void);                       /* one frame goes by */

typedef struct {
    char id[1200];                                 /* what is in the slot; "" nothing */
    int left;                                      /* frames of it still to come */
    float gain;
    int heard;                                     /* frames of it that sounded: at a gain over 0, not paused */
} FakeSlot;
const FakeSlot *fake_audio_slot(unsigned slot);
int fake_audio_paused(void);
int fake_audio_native_muted(void);
int fake_audio_started(const char *id);            /* how often it was started, in any slot or as an effect */
int fake_audio_held(void);                         /* handles taken and not given back: 0 once all is quiet */
int fake_audio_mistakes(void);
int fake_audio_mono(void);                        /* what the player was last told of mono (set_mono), -1: never */
void fake_audio_voice_sides(float *left, float *right);   /* the last effect played to its own sides */                     /* a handle released twice or used after; also printed */

#endif
