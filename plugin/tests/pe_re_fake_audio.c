/* The made-up audio player (pe_re_fake_audio.h). */
#include "pe_re_fake_audio.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "pe_mod_api.h"
#include "pe_re_field_audio.h"
#include "re_host.h"

enum { SOUNDS = 32, HANDLES = 1024 };
typedef struct { char id[1200]; int frames, loads, started; } Sound;
static struct {
    FakePlayer player;
    Sound sound[SOUNDS];
    int sounds;
    struct { int sound, loads, open; } handle[HANDLES];    /* handle n is [n - 1]; sound -1: there is none */
    int handles, held, mistakes, paused, muted;
    int mono;                                              /* set_mono's last word, -1: never said */
    float voice_left, voice_right;                         /* the last voice's two sides */
    FakeSlot slot[PE_FIELD_AUDIO_SLOTS];
} s;

void fake_audio_reset(FakePlayer player) { memset(&s, 0, sizeof s), s.player = player, s.mono = -1; }

void fake_audio_add(const char *id, int frames, int loads) {
    if (s.sounds == SOUNDS) { s.mistakes++, printf("fake audio: too many sounds\n"); return; }
    Sound *x = &s.sound[s.sounds++];
    snprintf(x->id, sizeof x->id, "%s", id);
    x->frames = frames, x->loads = loads;
}

static int find(const char *id) {
    for (int i = 0; i < s.sounds; i++) if (!strcmp(s.sound[i].id, id)) return i;
    return -1;
}

void fake_audio_frame(void) {
    for (int i = 0; i < s.handles; i++) if (s.handle[i].loads) s.handle[i].loads--;
    for (int i = 0; i < PE_FIELD_AUDIO_SLOTS && !s.paused; i++) {
        FakeSlot *x = &s.slot[i];
        if (!x->left) continue;
        if (x->gain > 0) x->heard++;
        x->left--;
    }
}

const FakeSlot *fake_audio_slot(unsigned slot) { return &s.slot[slot]; }
int fake_audio_paused(void) { return s.paused; }
int fake_audio_native_muted(void) { return s.muted; }
int fake_audio_started(const char *id) { const int i = find(id); return i < 0 ? 0 : s.sound[i].started; }
int fake_audio_held(void) { return s.held; }
int fake_audio_mistakes(void) { return s.mistakes; }

/* ---- the assets ---- */
static PeAssetHandle acquire(const char *id) {
    if (s.handles == HANDLES) { s.mistakes++, printf("fake audio: too many handles\n"); return 0; }
    const int i = find(id);
    s.handle[s.handles].sound = i, s.handle[s.handles].loads = i < 0 ? 0 : s.sound[i].loads, s.handle[s.handles].open = 1;
    s.held++;
    return (PeAssetHandle)++s.handles;
}
static int is_open(PeAssetHandle h, const char *what) {
    if (h && h <= (PeAssetHandle)s.handles && s.handle[h - 1].open) return 1;
    s.mistakes++, printf("fake audio: %s with handle %u, which isn't open\n", what, (unsigned)h);
    return 0;
}
static int status(PeAssetHandle h) {
    if (!is_open(h, "status")) return -1;
    return s.handle[h - 1].sound < 0 ? -1 : !s.handle[h - 1].loads;
}
static void release(PeAssetHandle h) { if (is_open(h, "release")) s.handle[h - 1].open = 0, s.held--; }

/* ---- the player ---- */
static int start(unsigned slot, int sound, float gain) {
    FakeSlot *x = &s.slot[slot];
    snprintf(x->id, sizeof x->id, "%s", s.sound[sound].id);
    x->left = s.sound[sound].frames, x->gain = gain, x->heard = 0;
    s.sound[sound].started++;
    return 1;
}
static int play_song_at(unsigned slot, PeAssetHandle h, unsigned sequence, unsigned loops, float gain) {
    (void)loops;
    const int ready = slot < PE_FIELD_AUDIO_SLOTS && sequence < 2 ? status(h) : -1;
    return ready == 1 ? start(slot, s.handle[h - 1].sound, gain) : ready;
}
static int play_song(unsigned slot, PeAssetHandle h, unsigned sequence, unsigned loops) { return play_song_at(slot, h, sequence, loops, 1.0f); }
static int play_file(unsigned slot, const char *path, float gain) {
    const int i = path ? find(path) : -1;
    return slot < PE_FIELD_AUDIO_SLOTS && i >= 0 ? start(slot, i, gain) : -1;
}
static void stop_song(unsigned slot) { if (slot < PE_FIELD_AUDIO_SLOTS) memset(&s.slot[slot], 0, sizeof s.slot[slot]); }
static void pause_songs(int paused) { s.paused = paused; }
static int song_active(unsigned slot) { return slot < PE_FIELD_AUDIO_SLOTS && s.slot[slot].left > 0; }
static void set_song_gain(unsigned slot, float gain) { if (slot < PE_FIELD_AUDIO_SLOTS) s.slot[slot].gain = gain; }
static int play_clip(PeAssetHandle h, float gain) {
    const int ready = status(h);
    s.voice_left = s.voice_right = gain;
    if (ready == 1) s.sound[s.handle[h - 1].sound].started++;
    return ready;
}
static int play_clip_voice(PeAssetHandle h, float left, float right, float pitch) {
    (void)pitch;
    const int ready = play_clip(h, left);
    s.voice_left = left, s.voice_right = right;
    return ready;
}
static void set_mono(int mono) { s.mono = mono; }
int fake_audio_mono(void) { return s.mono; }
void fake_audio_voice_sides(float *left, float *right) { *left = s.voice_left, *right = s.voice_right; }

/* ---- the mod framework and the host, as far as the music player asks ---- */
const void *pe_service_get(const char *name, int version) {
    static const PeAssetsApi assets = {.struct_size = sizeof assets, .acquire_sound = acquire, .status = status, .release = release, .acquire_song = acquire};
    static PeFieldAudioApi audio;
    if (version != 1 || s.player == FAKE_NO_AUDIO) return NULL;
    if (!strcmp(name, RE_ASSETS_SERVICE)) return &assets;
    if (strcmp(name, PE_FIELD_AUDIO_SERVICE)) return NULL;
    audio = (PeFieldAudioApi){.play_song = play_song, .stop_song = stop_song, .pause_songs = pause_songs, .play_clip = play_clip,
        .song_active = song_active, .set_song_gain = set_song_gain, .play_clip_voice = play_clip_voice, .play_song_at = play_song_at, .play_file = play_file,
        .set_mono = set_mono};
    audio.struct_size = (uint32_t)(s.player == FAKE_NO_VOLUME ? offsetof(PeFieldAudioApi, set_song_gain) :
                                   s.player == FAKE_NO_FILES ? offsetof(PeFieldAudioApi, play_file) : sizeof audio);
    return &audio;
}
void pe_mod_log(const char *mod_id, const char *fmt, ...) { (void)mod_id, (void)fmt; }
static void mute_native(int muted) { s.muted = muted; }
const ReHost *re_host(void) {
    static const ReHost host = {.struct_size = sizeof host, .set_native_music_muted = mute_native};
    return &host;
}
