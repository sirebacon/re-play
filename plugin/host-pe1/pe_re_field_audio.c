/* RE2's sound output: the clips and songs RE-Play asks for, decoded from the disc on a worker, and the
 * field's music slots, dialogue and effects ("re_field_audio", src/play/re_field_audio.h).
 *
 * On RE-Play's old branch this was part of the game's pe_assets. The release's "assets" service gives no
 * view of a clip's samples, so the plugin keeps its own cache here, with the same table (PeAssetsApi,
 * as RE_ASSETS_SERVICE): RE-Play's handles come from it, not from the game's. */
#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pe_imp.h"
#include "pe_imp_seq.h"
#include "pe_imp_xa.h"
#include "pe_mod_api.h"
#include "re_field_audio.h"
#include "pe_re_field_audio.h"
#include "pe_re_worker.h"

#define MOD_ID "pe_re_play"
#define SLOTS 8

typedef struct {
    char id[PE_IMP_ID_MAX];
    uint32_t type;
    void *data;
    int loading;               /* the worker has it, or will */
    SDL_AtomicInt result;
    unsigned refs;
    PeAssetHandle handle;
    char why[160];             /* why it failed, for the log */
} Clip;

static Clip s_clips[SLOTS];
static PeReWorker s_worker = {.name = "pe_asset_clip"};
static PeAssetHandle s_next;
static char s_store[PE_IMP_PATH_MAX];

static void reap(void)
{
    for (unsigned i = 0; i < SLOTS; ++i) {
        Clip *clip = &s_clips[i];
        if (clip->loading && SDL_GetAtomicInt(&clip->result)) {
            clip->loading = 0;
            static char said[PE_IMP_ID_MAX];             /* said once while the same one is asked for */
            if (SDL_GetAtomicInt(&clip->result) < 0 && strcmp(said, clip->id)) {
                snprintf(said, sizeof said, "%s", clip->id);
                pe_mod_log(MOD_ID, "%s: %s", clip->id, clip->why[0] ? clip->why : "can't be loaded");
            }
        }
        if (!clip->refs && !clip->loading && clip->handle) {
            free(clip->data);
            memset(clip, 0, sizeof *clip);
        }
    }
}

static Clip *lookup(PeAssetHandle handle)
{
    if (!handle) return NULL;
    for (unsigned i = 0; i < SLOTS; ++i)
        if (s_clips[i].handle == handle && s_clips[i].refs) return &s_clips[i];
    return NULL;
}

static void load_clip(void *arg)
{
    Clip *clip = arg;
    int rc;
    if (clip->type == PE_IMP_SONG) {
        PeImpSong *song;
        rc = pe_imp_catalog_song(s_store, clip->id, &song, clip->why, sizeof clip->why);
        clip->data = song;
    } else {
        PeImpSound *sound;
        rc = pe_imp_catalog_sound(s_store, clip->id, &sound, clip->why, sizeof clip->why);
        clip->data = sound;
    }
    SDL_SetAtomicInt(&clip->result, rc ? -1 : 1);
}

static PeAssetHandle acquire(const char *id, uint32_t type)
{
    if (!id || !*id || strlen(id) >= PE_IMP_ID_MAX) return 0;
    reap();
    Clip *empty = NULL;
    for (unsigned i = 0; i < SLOTS; ++i) {
        Clip *clip = &s_clips[i];
        if (clip->handle && clip->type == type && !strcmp(clip->id, id)) {
            if (clip->refs == UINT32_MAX) return 0;
            ++clip->refs;
            return clip->handle;
        }
        if (!clip->handle && !empty) empty = clip;
    }
    if (!empty) return 0;
    snprintf(empty->id, sizeof empty->id, "%s", id);
    if (!++s_next) ++s_next;
    empty->handle = s_next;
    empty->refs = 1;
    empty->type = type;
    empty->loading = 1;
    if (pe_re_worker_add(&s_worker, load_clip, empty)) {
        memset(empty, 0, sizeof *empty);
        return 0;
    }
    return empty->handle;
}

static PeAssetHandle acquire_sound(const char *id) { return acquire(id, PE_IMP_SOUND); }
static PeAssetHandle acquire_song(const char *id) { return acquire(id, PE_IMP_SONG); }

static int status(PeAssetHandle handle)
{
    reap();
    Clip *clip = lookup(handle);
    return clip ? SDL_GetAtomicInt(&clip->result) : -1;
}

static void release(PeAssetHandle handle)
{
    Clip *clip = lookup(handle);
    if (clip) --clip->refs;
    reap();
}

static int song_view(PeAssetHandle handle, PeSongView *out)
{
    if (!out) return -1;
    memset(out, 0, sizeof *out);
    int ready = status(handle);
    if (ready != 1) return ready;
    const Clip *clip = lookup(handle);
    if (clip->type != PE_IMP_SONG) return -1;
    const PeImpSong *song = clip->data;
    if (song->format == PE_IMP_SONG_PSX_XA) {
        *out = (PeSongView){.format = PE_SONG_PSX_XA, .sequence = {song->payload, NULL},
                            .sequence_size = {song->seq_size[0], 0}, .samples = song->payload + song->seq_size[0],
                            .sample_size = song->sample_size};
        return 1;
    }
    const uint8_t *secondary = song->payload + song->seq_size[0];
    const uint8_t *instruments = secondary + song->seq_size[1];
    *out = (PeSongView){
        .format = PE_SONG_PSX_SEQ_VAB,
        .sequence = {song->payload, song->seq_size[1] ? secondary : NULL},
        .sequence_size = {song->seq_size[0], song->seq_size[1]},
        .instruments = instruments, .samples = instruments + song->instrument_size,
        .instrument_size = song->instrument_size, .sample_size = song->sample_size
    };
    return 1;
}

static const PeAssetsApi k_assets = {
    .struct_size = sizeof k_assets, .acquire_sound = acquire_sound, .status = status, .release = release,
    .acquire_song = acquire_song, .song_view = song_view,
};

/* The option screen's mono (PeFieldAudioApi.set_mono): songs and files are folded to one side's sum over two. */
static SDL_AtomicInt s_mono;

static void set_field_mono(int mono) { SDL_SetAtomicInt(&s_mono, !!mono); }

/* Each stereo pair of `pcm` (`frames` of them) as their middle, when the option screen asks for mono. */
static void fold_mono(int16_t *pcm, unsigned frames)
{
    if (!SDL_GetAtomicInt(&s_mono)) return;
    for (unsigned i = 0; i < frames; i++) pcm[2u * i] = pcm[2u * i + 1u] = (int16_t)(((int)pcm[2u * i] + pcm[2u * i + 1u]) / 2);
}

/* ---- effects: a few voices, each its own stream on the default device (SDL mixes them) ---- */
#define VOICES 12
static struct { SDL_AudioStream *stream; uint32_t rate, started; } s_voice[VOICES];
static uint32_t s_effects;

static int play_voice(const int16_t *pcm, uint32_t frames, uint32_t rate, float volume, float left, float right,
                      float pitch);

static int play_effect(const int16_t *pcm, uint32_t frames, uint32_t rate, float volume)
{
    return play_voice(pcm, frames, rate, volume, -1.0f, -1.0f, 1.0f);
}

/* left < 0: mono centered at `volume`; otherwise both sides at their own gain, with `volume` over both.
 * Always keeps voices as 2-channel stereo so mono/stereo SFX never reopen SDL audio devices mid-frame,
 * and applies a short de-click fade + trailing silence pad so SDL3's resampler flush never produces an
 * end-of-sample static blip (especially noticeable on pitch-shifted footsteps). */
static int play_voice(const int16_t *pcm, uint32_t frames, uint32_t rate, float volume, float left, float right,
                      float pitch)
{
    if (!pcm || !frames || rate < 8000 || rate > 48000 || frames > rate * 10) return -1;
    int v = 0;
    for (int i = 0; i < VOICES; ++i) {               /* a free voice, else the one started first */
        if (!s_voice[i].stream || !SDL_GetAudioStreamQueued(s_voice[i].stream)) { v = i; break; }
        if (s_voice[i].started < s_voice[v].started) v = i;
    }
    if (s_voice[v].stream && s_voice[v].rate != rate) {
        SDL_DestroyAudioStream(s_voice[v].stream);
        s_voice[v].stream = NULL;
    }
    if (!s_voice[v].stream) {
        SDL_AudioSpec spec = {.format = SDL_AUDIO_S16, .channels = 2, .freq = (int)rate};
        if (!(s_voice[v].stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL))) return -1;
        s_voice[v].rate = rate;
    }
    if (volume < 0) volume = 0;
    if (volume > 1) volume = 1;
    if (!(pitch >= 0.0625f)) pitch = 0.0625f;          /* also catches NaN */
    if (pitch > 16.0f) pitch = 16.0f;
    s_voice[v].started = ++s_effects;

    float l = left < 0 ? 1.0f : (left > 1.0f ? 1.0f : left);
    float r = left < 0 ? 1.0f : (right < 0 ? 0.0f : (right > 1.0f ? 1.0f : right));
    if (SDL_GetAtomicInt(&s_mono)) l = r = l > r ? l : r;     /* as the runtime's own mono: the louder side's share */
    const uint32_t pad = 256u;
    const uint32_t total = frames + pad;
    int16_t *stereo = calloc((size_t)total * 2u, sizeof *stereo);
    if (!stereo) return -1;

    /* Trim final PS1 ADPCM end-block click if present and apply gentle de-click ramps. */
    const uint32_t fade_in = frames > 64 ? 16u : frames / 4u;
    const uint32_t fade_out = frames > 640 ? 160u : frames / 4u;
    for (uint32_t i = 0; i < frames; i++) {
        float env = 1.0f;
        if (fade_in && i < fade_in) env = (float)i / (float)fade_in;
        else if (fade_out && i >= frames - fade_out) env = (float)(frames - 1u - i) / (float)fade_out;
        const float s = (float)pcm[i] * env;
        stereo[2u * i] = (int16_t)lrintf(s * l);
        stereo[2u * i + 1u] = (int16_t)lrintf(s * r);
    }

    const int ok = SDL_ClearAudioStream(s_voice[v].stream) &&
        SDL_SetAudioStreamFrequencyRatio(s_voice[v].stream, pitch) &&
        SDL_SetAudioStreamGain(s_voice[v].stream, volume * (float)Psyz_AudioGetOutputVolume() / 100.0f) &&
        SDL_PutAudioStreamData(s_voice[v].stream, stereo, (int)(total * 2u * sizeof *stereo)) &&
        SDL_FlushAudioStream(s_voice[v].stream) && SDL_ResumeAudioStreamDevice(s_voice[v].stream);
    free(stereo);
    return ok ? 1 : -1;
}

static void stop_effects(void)
{
    for (int i = 0; i < VOICES; ++i) {
        if (s_voice[i].stream && SDL_WasInit(SDL_INIT_AUDIO)) SDL_DestroyAudioStream(s_voice[i].stream);
        s_voice[i].stream = NULL;
    }
}

static struct FieldSong {
    SDL_AudioStream *stream;
    PeImpSeqPlayer *player;
    PeImpXaPlayer *xa;
    int16_t *pcm;                              /* or a file's sound, whole: stereo frames, and the next to play */
    uint32_t frames, at;
    SDL_AtomicInt done;
} s_field_song[PE_FIELD_AUDIO_SLOTS];

static unsigned render_file(struct FieldSong *song, int16_t *out, unsigned want)
{
    const uint32_t left = song->frames - song->at;
    if (want > left) want = left;
    memcpy(out, song->pcm + 2 * (size_t)song->at, 4 * (size_t)want);
    song->at += want;
    return want;
}

static void SDLCALL feed_field_song(void *user, SDL_AudioStream *stream, int additional, int total)
{
    (void)total;
    struct FieldSong *song = user;
    int16_t pcm[1024 * 2];
    int frames = additional / 4 + (additional % 4 != 0);
    while (frames > 0) {
        const unsigned want = frames > 1024 ? 1024u : (unsigned)frames;
        const unsigned got = song->pcm ? render_file(song, pcm, want) : song->xa ? pe_imp_xa_render(song->xa, pcm, want) : pe_imp_seq_render(song->player, pcm, want);
        fold_mono(pcm, got);
        if (got) SDL_PutAudioStreamData(stream, pcm, (int)(got * 4));
        if (got < want) {
            SDL_SetAtomicInt(&song->done, 1);
            break;
        }
        frames -= (int)got;
    }
}

static void stop_field_song(unsigned slot)
{
    if (slot >= PE_FIELD_AUDIO_SLOTS) return;
    struct FieldSong *song = &s_field_song[slot];
    if (song->stream && SDL_WasInit(SDL_INIT_AUDIO)) SDL_DestroyAudioStream(song->stream);
    song->stream = NULL;
    pe_imp_seq_close(song->player);
    song->player = NULL;
    pe_imp_xa_close(song->xa);
    song->xa = NULL;
    SDL_free(song->pcm);
    song->pcm = NULL;
    song->frames = song->at = 0;
    SDL_SetAtomicInt(&song->done, 0);
}

/* What the slot now holds, from its start. */
static int start_field_song(unsigned slot, float gain)
{
    struct FieldSong *song = &s_field_song[slot];
    const SDL_AudioSpec spec = {.format = SDL_AUDIO_S16, .channels = 2, .freq = PE_IMP_SEQ_RATE};
    song->stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, feed_field_song, song);
    if (!song->stream || !SDL_SetAudioStreamGain(song->stream, gain * (float)Psyz_AudioGetOutputVolume() / 100.0f) ||
        !SDL_ResumeAudioStreamDevice(song->stream)) {
        static int said;
        if (!said++) pe_mod_log(MOD_ID, "RE2's music can't be played: %s", SDL_GetError());
        stop_field_song(slot);
        return -1;
    }
    return 1;
}

static int play_field_file(unsigned slot, const char *path, float gain)
{
    enum { FILE_MAX = 64 << 20 };
    const SDL_AudioSpec want = {.format = SDL_AUDIO_S16, .channels = 2, .freq = PE_IMP_SEQ_RATE};
    SDL_AudioSpec have;
    SDL_PathInfo info;
    Uint8 *wav = NULL, *pcm = NULL;
    Uint32 size = 0;
    int bytes = 0;
    if (slot >= PE_FIELD_AUDIO_SLOTS || !path) return -1;
    if (!SDL_GetPathInfo(path, &info) || info.type != SDL_PATHTYPE_FILE || info.size > FILE_MAX || !SDL_LoadWAV(path, &have, &wav, &size)) {
        pe_mod_log(MOD_ID, "%s can't be played: not a WAV file that can be read", path);
        return -1;
    }
    const int frame = SDL_AUDIO_FRAMESIZE(have);
    if (have.freq <= 0 || frame <= 0 || size / (Uint32)frame / (Uint32)have.freq >= PE_FIELD_FILE_SECONDS)
        pe_mod_log(MOD_ID, "%s can't be played: over %d seconds long", path, PE_FIELD_FILE_SECONDS);
    else if (!SDL_ConvertAudioSamples(&have, wav, (int)size, &want, &pcm, &bytes) || bytes < 4) {
        pe_mod_log(MOD_ID, "%s can't be played: %s", path, pcm ? "it is empty" : SDL_GetError());
        SDL_free(pcm);
        pcm = NULL;
    }
    SDL_free(wav);
    if (!pcm) return -1;
    stop_field_song(slot);
    s_field_song[slot].pcm = (int16_t *)pcm;
    s_field_song[slot].frames = (uint32_t)bytes / 4;
    return start_field_song(slot, gain);
}

static int play_field_song_at(unsigned slot, PeAssetHandle handle, unsigned sequence, unsigned loops, float gain)
{
    if (slot >= PE_FIELD_AUDIO_SLOTS || sequence >= 2) return -1;
    PeSongView view;
    const int ready = song_view(handle, &view);
    if (ready != 1) return ready;
    if (!view.sequence[sequence] ||
        (slot == PE_FIELD_DIALOGUE ? view.format != PE_SONG_PSX_XA : view.format != PE_SONG_PSX_SEQ_VAB)) return -1;
    stop_field_song(slot);
    struct FieldSong *song = &s_field_song[slot];
    char why[160] = "";
    if (slot == PE_FIELD_DIALOGUE)
        song->xa = pe_imp_xa_open(view.sequence[0], view.sequence_size[0], view.samples, view.sample_size, 1, why, sizeof why);
    else song->player = pe_imp_seq_open(view.sequence[sequence], view.sequence_size[sequence], view.instruments,
                                   view.instrument_size, view.samples, view.sample_size, loops, why, sizeof why);
    if (!song->player && !song->xa) {
        pe_mod_log(MOD_ID, "field song %s sequence %u: %s", lookup(handle)->id, sequence, why);
        return -1;
    }
    return start_field_song(slot, gain);
}

static int play_field_song(unsigned slot, PeAssetHandle handle, unsigned sequence, unsigned loops)
{
    return play_field_song_at(slot, handle, sequence, loops, 1.0f);
}

static void pause_field_songs(int paused)
{
    for (unsigned slot = 0; slot < PE_FIELD_AUDIO_SLOTS; ++slot) {
        SDL_AudioStream *stream = s_field_song[slot].stream;
        if (!stream) continue;
        if (paused) SDL_PauseAudioStreamDevice(stream);
        else SDL_ResumeAudioStreamDevice(stream);
    }
}

static int play_field_clip_voice(PeAssetHandle handle, float left, float right, float pitch)
{
    const int ready = status(handle);
    if (ready != 1) return ready;
    Clip *clip = lookup(handle);
    if (!clip || clip->type != PE_IMP_SOUND) return -1;
    const PeImpSound *effect = clip->data;
    return play_voice(effect->pcm, effect->frames, effect->rate, 1.0f, left < 0 ? 0 : left, right, pitch);
}

static int play_field_clip(PeAssetHandle handle, float gain)
{
    const int ready = status(handle);
    if (ready != 1) return ready;
    Clip *clip = lookup(handle);
    if (!clip || clip->type != PE_IMP_SOUND) return -1;
    const PeImpSound *effect = clip->data;
    return play_effect(effect->pcm, effect->frames, effect->rate, gain);
}

static int field_song_active(unsigned slot)
{
    if (slot >= PE_FIELD_AUDIO_SLOTS || !s_field_song[slot].stream) return 0;
    struct FieldSong *song = &s_field_song[slot];
    if (!SDL_GetAtomicInt(&song->done) || SDL_GetAudioStreamQueued(song->stream) > 0) return 1;
    stop_field_song(slot);
    return 0;
}

static void set_field_song_gain(unsigned slot, float gain)
{
    if (slot < PE_FIELD_AUDIO_SLOTS && s_field_song[slot].stream)
        SDL_SetAudioStreamGain(s_field_song[slot].stream, gain * (float)Psyz_AudioGetOutputVolume() / 100.0f);
}

static const PeFieldAudioApi k_field_audio = {
    .struct_size = sizeof k_field_audio,
    .play_song = play_field_song,
    .stop_song = stop_field_song,
    .pause_songs = pause_field_songs,
    .play_clip = play_field_clip,
    .song_active = field_song_active,
    .set_song_gain = set_field_song_gain,
    .play_song_at = play_field_song_at,
    .play_file = play_field_file,
    .play_clip_voice = play_field_clip_voice,
    .set_mono = set_field_mono,
};

int pe_re_field_audio_install(void)
{
    if (pe_mod_path(s_store, sizeof s_store, "import/store")) return -1;
    return pe_service_publish(RE_ASSETS_SERVICE, 1, &k_assets, MOD_ID) ||
           pe_service_publish(PE_FIELD_AUDIO_SERVICE, PE_FIELD_AUDIO_VERSION, &k_field_audio, MOD_ID) ? -1 : 0;
}

void pe_re_field_audio_shutdown(void)
{
    for (unsigned i = 0; i < PE_FIELD_AUDIO_SLOTS; i++) stop_field_song(i);
    stop_effects();
    pe_re_worker_stop(&s_worker);
    for (unsigned i = 0; i < SLOTS; ++i) {
        free(s_clips[i].data);
    }
    memset(s_clips, 0, sizeof s_clips);
}
