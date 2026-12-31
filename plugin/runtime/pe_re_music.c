#include "pe_re_music.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "pe_mod_api.h"
#include "re_field_audio.h"
#include "pe_re_field_audio.h"
#include "re_host.h"
#include "pe_re_game_pack.h"
#include "pe_re_story.h"

/* the prefix of the game's assets ("re2" of "re2:music/main0b") */
static const char *game_of(const PeReSession *s) { return s && s->game ? s->game->game : ""; }


enum { MUSIC_SLOTS = PE_FIELD_DIALOGUE, VOICE_SLOT = PE_FIELD_DIALOGUE, PENDING_EFFECTS = 16 };
static PeAssetHandle s_voice;
static int s_voice_mute;                          /* a story pack silences the line now up */
static char s_recording[1500];                    /* or has this file for it, still to start; "" none */
/* The option screen's volumes, 0-100 (CONFIG.C Volume_Bgm and Volume_Se; MAIN.C starts both at 100). */
static int s_vol_bgm = 100, s_vol_se = 100;
/* The option screen's MONAURAL (CONFIG.C's Cnf_mono, the SPU set to mono): 1 plays every sound from the middle. */
static int s_mono, s_mono_told = -1;

void pe_re_music_set_volumes(int bgm, int se)
{
    s_vol_bgm = bgm < 0 ? 0 : bgm > 100 ? 100 : bgm;
    s_vol_se = se < 0 ? 0 : se > 100 ? 100 : se;
}

void pe_re_music_set_mono(int mono) { s_mono = !!mono; }

/* A sound's two sides as the option screen has them: in mono both get the louder side's share, so a sound placed
 * to one side is as loud as it was there, from the middle (RE-Play's own choice: the SPU's mono sum isn't known). */
static void sides(float *left, float *right)
{
    if (s_mono) *left = *right = *left > *right ? *left : *right;
}

void pe_re_music_volumes(int *bgm, int *se)
{
    if (bgm) *bgm = s_vol_bgm;
    if (se) *se = s_vol_se;
}

float pe_re_music_se_gain(float gain) { return gain * (float)s_vol_se / 100.0f; }

static PeAssetHandle s_effects[PENDING_EFFECTS];
/* a script cue's voice: each side's share of the effect gain (Snd_se_call's volume over 127), and its pitch
 * in semitones */
static float s_effect_left[PENDING_EFFECTS], s_effect_right[PENDING_EFFECTS];
static int8_t s_effect_semis[PENDING_EFFECTS];
static char s_effect_id[PENDING_EFFECTS][56];

typedef struct {
    char id[32];
    PeAssetHandle handle;
    uint32_t revision;
    unsigned loops;
    int wanted, attempted;
    unsigned fade;                       /* frames left in a fade out (Sce_bgm_control 5), 0 none */
} MusicSlot;

/* A script's fade out (Sce_bgm_control command 5) lowers the song over this many frames, then stops it,
 * as the game's sequencer fade does */
enum { BGM_FADE_FRAMES = 90 };

static MusicSlot s_slots[MUSIC_SLOTS];
static unsigned s_room_loads, s_scenario;

/* What became of a sound, by name and once a room: a step or a looping cue would fill the log, and a
 * missing sound that isn't named can't be traced to what asked for it. */
static void note_sound(const char *id, const char *what)
{
    static uint32_t seen[64];
    static unsigned next, loads;
    if (loads != s_room_loads) {
        loads = s_room_loads;
        memset(seen, 0, sizeof seen);
        next = 0;
    }
    uint32_t h = 2166136261u;
    for (const char *c = id; *c; ++c) h = (h ^ (uint8_t)*c) * 16777619u;
    for (const char *c = what; *c; ++c) h = (h ^ (uint8_t)*c) * 16777619u;
    if (!h) h = 1;
    for (unsigned i = 0; i < sizeof seen / sizeof *seen; ++i)
        if (seen[i] == h) return;
    seen[next++ % (sizeof seen / sizeof *seen)] = h;
    pe_mod_log("pe_re_play", "sound %s: %s", id, what);
}
static int s_selected, s_muted, s_suspended, s_results;

static const PeFieldAudioApi *audio_api(void)
{
    const PeFieldAudioApi *audio = pe_service_get(PE_FIELD_AUDIO_SERVICE, PE_FIELD_AUDIO_VERSION);
    if (!audio || audio->struct_size < offsetof(PeFieldAudioApi, pause_songs) + sizeof audio->pause_songs ||
        !audio->play_song || !audio->stop_song || !audio->pause_songs) return NULL;
    if (s_mono != s_mono_told && audio->struct_size >= offsetof(PeFieldAudioApi, set_mono) + sizeof audio->set_mono &&
        audio->set_mono) {                         /* songs come mixed in stereo: the host folds them */
        audio->set_mono(s_mono);
        s_mono_told = s_mono;
    }
    return audio;
}

static void mute_native(int muted)
{
    if (s_muted == muted) return;
    const ReHost *host = re_host();
    if (host->struct_size >= offsetof(ReHost, set_native_music_muted) + sizeof host->set_native_music_muted &&
        host->set_native_music_muted) host->set_native_music_muted(muted);
    s_muted = muted;
}

static void clear_slot(unsigned slot, const PeFieldAudioApi *audio, const PeAssetsApi *assets)
{
    MusicSlot *song = &s_slots[slot];
    if (song->attempted && audio) audio->stop_song(slot);
    if (song->handle && assets) assets->release(song->handle);
    song->handle = 0;
    song->attempted = 0;
}

static void clear_scene_audio(const PeFieldAudioApi *audio, const PeAssetsApi *assets)
{
    if (audio) audio->stop_song(VOICE_SLOT);
    if (assets) {
        if (s_voice) assets->release(s_voice);
        for (unsigned i = 0; i < PENDING_EFFECTS; ++i)
            if (s_effects[i]) assets->release(s_effects[i]);
    }
    s_voice = 0;
    s_recording[0] = 0;
    memset(s_effects, 0, sizeof s_effects);
}

/* The sounds the scripts and effects have asked for since the last time, and those still being read */
static void play_effects(PeReSession *session, const PeFieldAudioApi *audio, const PeAssetsApi *assets)
{
    PeReScdRun *run = &session->run;
    if (audio->struct_size >= offsetof(PeFieldAudioApi, play_clip) + sizeof audio->play_clip &&
        audio->play_clip && assets->acquire_sound) {
        unsigned free_slot = 0;
        for (unsigned cue = 0; cue < run->sound_count; ++cue) {
            while (free_slot < PENDING_EFFECTS && s_effects[free_slot]) ++free_slot;
            if (free_slot == PENDING_EFFECTS) break;
            char id[56];
            const unsigned bank = run->sound_bank[cue];
            if (bank & (PE_RE_SOUND_CORE | PE_RE_SOUND_ARMS))   /* the player's core or weapon bank */
                snprintf(id, sizeof id, "%s:sound/%s%02x/wave%02u", game_of(session), bank & PE_RE_SOUND_CORE ? "core" : "arms",
                         bank & 0x3Fu, run->sound_cues[cue]);
            else
                snprintf(id, sizeof id, "%s:sound/room%x%02x%u/wave%02u", game_of(session),
                         session->stage + 1, session->room, session->player, run->sound_cues[cue]);
            s_effect_left[free_slot] = (float)run->sound_left[cue] / 127.0f;
            s_effect_right[free_slot] = (float)run->sound_right[cue] / 127.0f;
            s_effect_semis[free_slot] = run->sound_semis[cue];
            s_effects[free_slot] = assets->acquire_sound(id);
            if (!s_effects[free_slot]) {
                note_sound(id, "couldn't be asked for");
                continue;
            }
            snprintf(s_effect_id[free_slot++], sizeof s_effect_id[0], "%s", id);
        }
        /* an enemy routine's own sounds (the wall arms'), from its bank's table */
        for (unsigned cue = 0; cue < run->em_se_count; ++cue) {
            char ids[8][48];
            PeReSeTone tones[8];
            const unsigned waves = pe_re_session_enemy_sound(session, run->em_se[cue].bank, run->em_se[cue].se, ids, tones);
            if (!waves) note_sound("enemy sound", "not imported, or its bank has none");
            for (unsigned k = 0; k < waves; ++k) {
                while (free_slot < PENDING_EFFECTS && s_effects[free_slot]) ++free_slot;
                if (free_slot == PENDING_EFFECTS) break;
                s_effect_left[free_slot] = s_effect_right[free_slot] = (float)tones[k].vol / 127.0f;
                s_effect_semis[free_slot] = tones[k].semis;
                s_effects[free_slot] = assets->acquire_sound(ids[k]);
                if (!s_effects[free_slot]) {
                    note_sound(ids[k], "couldn't be asked for");
                    continue;
                }
                snprintf(s_effect_id[free_slot++], sizeof s_effect_id[0], "%s", ids[k]);
            }
        }
        for (unsigned i = 0; i < PENDING_EFFECTS; ++i) {
            if (!s_effects[i]) continue;
            const float gain = pe_re_music_se_gain(pe_re_scd_effect_gain(run));
            float left = s_effect_left[i], right = s_effect_right[i];
            sides(&left, &right);
            const int voice = audio->struct_size >= offsetof(PeFieldAudioApi, play_clip_voice) +
                              sizeof audio->play_clip_voice && audio->play_clip_voice;
            const int status = voice && (left != right || s_effect_semis[i])
                ? audio->play_clip_voice(s_effects[i], gain * left, gain * right, powf(2.0f, s_effect_semis[i] / 12.0f))
                : audio->play_clip(s_effects[i], gain * (left > right ? left : right));
            if (!status) continue;
            note_sound(s_effect_id[i], status > 0 ? "playing" : "unavailable (not imported, or it can't be read)");
            assets->release(s_effects[i]);
            s_effects[i] = 0;
        }
    }
    run->sound_count = 0;
    run->em_se_count = 0;
}

static void script_audio(PeReSession *session, const PeFieldAudioApi *audio, const PeAssetsApi *assets)
{
    PeReScdRun *run = &session->run;
    run->voice_managed = 1;
    if (run->voice_pending) {
        run->voice_pending = 0;
        if (s_voice) assets->release(s_voice);
        audio->stop_song(VOICE_SLOT);
        char id[40];
        snprintf(id, sizeof id, "%s:voice/%u/%u/%u", game_of(session), session->player,
                 run->voice_mode ? 0 : session->stage + 1, run->voice_track);
        PeReStoryVoice told = {0, "", NULL, 0};
        const int changed = !pe_re_story_voice(id, pe_re_story_scenario(session), &told);
        /* a silenced line with a time of its own waits for that alone, so it can be shorter than the voice too */
        s_voice = told.mute && told.hold > 0 ? 0 : assets->acquire_song(id);
        s_voice_mute = told.mute;
        snprintf(s_recording, sizeof s_recording, "%s", told.recording ? told.recording : "");
        pe_re_caption_start(&session->caption, told.subtitle, told.hold);
        pe_mod_log("pe_re_play", "script voice cue %s%s", id, changed ? ", changed by a story pack" : "");
    }
    if (s_recording[0]) {                         /* one that can't be played leaves the line as it was */
        const int there = audio->struct_size >= offsetof(PeFieldAudioApi, play_file) + sizeof audio->play_file && audio->play_file;
        if (there && audio->play_file(VOICE_SLOT, s_recording, 1.0f) > 0) {
            pe_mod_log("pe_re_play", "script voice playing from %s", s_recording);
            if (s_voice) assets->release(s_voice);
            s_voice = 0;
        }
        s_recording[0] = 0;
    }
    if (s_voice) {
        /* a silenced line still plays, unheard: the scripts wait for it to end */
        const int silent = s_voice_mute && audio->struct_size >= offsetof(PeFieldAudioApi, play_song_at) +
                           sizeof audio->play_song_at && audio->play_song_at;
        const int status = silent ? audio->play_song_at(VOICE_SLOT, s_voice, 0, 1, 0.0f)
                                  : audio->play_song(VOICE_SLOT, s_voice, 0, 1);
        if (status) {
            pe_mod_log("pe_re_play", "script voice %s", status > 0 ? "playing" : "unavailable");
            assets->release(s_voice);
            s_voice = 0;
        }
    }
    if (audio->struct_size >= offsetof(PeFieldAudioApi, set_song_gain) + sizeof audio->set_song_gain &&
        audio->song_active && audio->set_song_gain) {
        run->voice_busy = s_voice || audio->song_active(VOICE_SLOT);
        if (run->voice_busy && (run->voice_volume_set || s_voice_mute))
            audio->set_song_gain(VOICE_SLOT, s_voice_mute ? 0.0f : run->voice_volume / 127.0f);
    } else run->voice_busy = s_voice != 0;
    run->voice_busy = (uint8_t)pe_re_caption_tick(&session->caption, run->voice_busy);   /* a pack can hold the scene longer */
    play_effects(session, audio, assets);
}

void pe_re_music_suspend(void)
{
    if (!s_muted) return;
    const PeFieldAudioApi *audio = audio_api();
    if (audio) audio->pause_songs(1);
    s_suspended = 1;
    mute_native(0);
}

void pe_re_music_stop(void)
{
    const PeFieldAudioApi *audio = audio_api();
    const PeAssetsApi *assets = pe_service_get(RE_ASSETS_SERVICE, 1);
    for (unsigned slot = 0; slot < MUSIC_SLOTS; ++slot) clear_slot(slot, audio, assets);
    clear_scene_audio(audio, assets);
    mute_native(0);
    s_selected = 0;
    s_suspended = 0;
    s_results = 0;
}

static void select_room(const PeReSession *session, unsigned scenario)
{
    const int index = pe_re_session_music_room(session, session->stage, session->room);
    const PeReMusicRules *music = pe_re_session_pack(session)->music;   /* pe_re_music_update checked */
    uint16_t cue = 0xffff;
    if (session->entry_bgm_overridden) {
        cue = session->entry_bgm;
        pe_mod_log("pe_re_play", "room music override %u-%02x: %04x",
                   (unsigned)session->stage + 1, (unsigned)session->room, (unsigned)cue);
    } else if (index >= 0 && music->room_cue) {
        cue = music->room_cue(scenario, (unsigned)index);
    }
    s_room_loads = session->room_loads;
    s_scenario = scenario;
    s_selected = 1;
    memset(s_slots, 0, sizeof s_slots);
    for (unsigned slot = 0; slot < MUSIC_SLOTS; ++slot) {
        const unsigned bank = slot ? cue >> 8 : cue & 0xff;
        if (bank == 0xff) continue;
        unsigned track = bank & 0x3f;
        if (slot ? track >= 0x38 : (track == 0x32 || track >= 0x3b)) track = 0;
        snprintf(s_slots[slot].id, sizeof s_slots[slot].id,
                 slot ? "%s:music/sub_%02x" : "%s:music/main%02x", game_of(session), track);
        const unsigned suppress = slot == 0 ? 0xc0 : slot == 1 ? 0x40 : 0x80;
        s_slots[slot].wanted = !(bank & suppress);
    }
}

static const PeAssetsApi *song_assets(void)
{
    const PeAssetsApi *assets = pe_service_get(RE_ASSETS_SERVICE, 1);
    return assets && assets->struct_size >= offsetof(PeAssetsApi, acquire_song) + sizeof assets->acquire_song &&
        assets->acquire_song && assets->release ? assets : NULL;
}

/* Sce_bgm_control's master volumes as song gain (127 is the VAB's full volume), each frame because a
 * song that starts plays at full gain; back to full once a room sets none */
static float applied[MUSIC_SLOTS] = {1.0f, 1.0f, 1.0f};      /* the gains the host has */
static void bgm_volume(const PeReScdRun *run, const PeFieldAudioApi *audio)
{
    if (audio->struct_size < offsetof(PeFieldAudioApi, set_song_gain) + sizeof audio->set_song_gain ||
        !audio->set_song_gain) return;
    for (unsigned slot = 0; slot < MUSIC_SLOTS; ++slot) {
        /* channel 0 takes the main VAB's master volume, 1 and 2 the sub VAB's; the option screen's
         * BGM volume scales it, as CONFIG.C's SsSeqSetVol does, and a fade out lowers it to nothing */
        const unsigned v = slot == PE_FIELD_MUSIC_MAIN ? 0 : 1;
        float gain = (run->bgm_volume[v] ? (run->bgm_volume[v] - 1) / 127.0f : 1.0f) * s_vol_bgm / 100.0f;
        if (s_slots[slot].fade) gain *= (float)s_slots[slot].fade / BGM_FADE_FRAMES;
        if (gain >= 1.0f && applied[slot] >= 1.0f) continue;
        if (gain == applied[slot]) continue;
        applied[slot] = gain;
        audio->set_song_gain(slot, gain);
    }
}

static void poll_slot(unsigned slot, const PeFieldAudioApi *audio, const PeAssetsApi *assets, const char *context)
{
    MusicSlot *song = &s_slots[slot];
    if (song->wanted && *song->id && !song->attempted) {
        song->handle = assets->acquire_song(song->id);
        song->attempted = 1;
    }
    if (!song->handle) return;
    const unsigned sequence = slot == PE_FIELD_MUSIC_SUB_SECOND;
    const int status = audio->play_song(slot, song->handle, sequence, song->loops);
    if (!status) return;
    applied[slot] = -1.0f;                                   /* it starts at full: any volume is to be set again */
    pe_mod_log("pe_re_play", "%s music: %s sequence %u%s", context, song->id, sequence,
               status > 0 ? "" : ": can't be played");
    assets->release(song->handle);
    song->handle = 0;
}

void pe_re_music_results(const PeReSession *session, const char *song, int pair)
{
    char id[sizeof s_slots[0].id] = "";
    if (song) snprintf(id, sizeof id, "%s:%s", game_of(session), song);
    const unsigned first = pair ? PE_FIELD_MUSIC_SUB_FIRST : PE_FIELD_MUSIC_MAIN;
    const unsigned last = pair ? PE_FIELD_MUSIC_SUB_SECOND : PE_FIELD_MUSIC_MAIN;
    if (!s_results || strcmp(s_slots[first].id, id)) {
        pe_re_music_stop();
        s_results = 1;
        memset(s_slots, 0, sizeof s_slots);
        for (unsigned slot = first; song && slot <= last; ++slot) {
            snprintf(s_slots[slot].id, sizeof s_slots[slot].id, "%s", id);
            s_slots[slot].wanted = 1;
        }
    }
    mute_native(1);
    const PeFieldAudioApi *audio = audio_api();
    const PeAssetsApi *assets = song_assets();
    if (audio && assets)
        for (unsigned slot = first; slot <= last; ++slot) poll_slot(slot, audio, assets, "results");
}

/* A volume set before the song's stream is open is lost: poll_slot clears `applied` when it opens. */
void pe_re_music_results_volume(int level)
{
    const PeFieldAudioApi *audio = audio_api();
    if (!audio || audio->struct_size < offsetof(PeFieldAudioApi, set_song_gain) + sizeof audio->set_song_gain ||
        !audio->set_song_gain) return;
    const float part = (level < 0 ? 0 : level > 255 ? 255 : level) / 255.0f;
    for (unsigned slot = 0; slot < MUSIC_SLOTS; ++slot) {
        if (!s_results) {                                    /* the room's song, from the volume it had */
            if (s_slots[slot].wanted) audio->set_song_gain(slot, part * (applied[slot] < 0 ? 1.0f : applied[slot]));
            continue;
        }
        const float gain = part * s_vol_bgm / 100.0f;
        if (!s_slots[slot].wanted || gain == applied[slot]) continue;
        applied[slot] = gain;
        audio->set_song_gain(slot, gain);
    }
}

/* The title menus' own sounds (pe_re_music_sfx) whose clip wasn't loaded yet when they were asked for. */
static void play_title_effects(const PeFieldAudioApi *audio, const PeAssetsApi *assets)
{
    if (audio->struct_size < offsetof(PeFieldAudioApi, play_clip) + sizeof audio->play_clip || !audio->play_clip) return;
    const int voice = audio->struct_size >= offsetof(PeFieldAudioApi, play_clip_voice) +
                      sizeof audio->play_clip_voice && audio->play_clip_voice;
    for (unsigned i = 0; i < PENDING_EFFECTS; ++i) {
        if (!s_effects[i]) continue;
        float left = s_effect_left[i], right = s_effect_right[i];
        sides(&left, &right);
        const float gain = pe_re_music_se_gain(1.0f);
        const int status = voice && (left != right || s_effect_semis[i])
            ? audio->play_clip_voice(s_effects[i], gain * left, gain * right, powf(2.0f, s_effect_semis[i] / 12.0f))
            : audio->play_clip(s_effects[i], gain * (left > right ? left : right));
        if (status) {
            note_sound(s_effect_id[i], status > 0 ? "playing" : "unavailable (not imported, or it can't be read)");
            assets->release(s_effects[i]);
            s_effects[i] = 0;
        }
    }
}

/* A title the game shows without a song: the host's own stays quiet, and the menu's sounds play. */
void pe_re_music_title_silent(void)
{
    MusicSlot *song = &s_slots[PE_FIELD_MUSIC_MAIN];
    if (!s_results || song->id[0]) {
        pe_re_music_stop();
        memset(song, 0, sizeof *song);                       /* stop keeps the ID: this runs every frame */
        s_results = 1;
    }
    mute_native(1);
    const PeFieldAudioApi *audio = audio_api();
    const PeAssetsApi *assets = song_assets();
    if (audio && assets) play_title_effects(audio, assets);
}

void pe_re_music_title(const char *song_id)
{
    if (!song_id || !*song_id) {
        pe_re_music_stop();
        return;
    }
    MusicSlot *song = &s_slots[PE_FIELD_MUSIC_MAIN];
    if (!s_results || strcmp(song->id, song_id) != 0) {
        pe_re_music_stop();
        s_results = 1;
        memset(song, 0, sizeof *song);
        snprintf(song->id, sizeof song->id, "%s", song_id);
        song->wanted = 1;
        song->loops = 1;
    }
    mute_native(1);
    const PeFieldAudioApi *audio = audio_api();
    const PeAssetsApi *assets = song_assets();
    if (audio && assets) {
        poll_slot(PE_FIELD_MUSIC_MAIN, audio, assets, "title");
        play_title_effects(audio, assets);
    }
}

void pe_re_music_title_gain(float gain)
{
    if (gain < 0.0f) gain = 0.0f;
    if (gain > 1.0f) gain = 1.0f;
    const PeFieldAudioApi *audio = audio_api();
    if (audio && audio->struct_size >= offsetof(PeFieldAudioApi, set_song_gain) + sizeof audio->set_song_gain &&
        audio->set_song_gain) {
        audio->set_song_gain(PE_FIELD_MUSIC_MAIN, gain * s_vol_bgm / 100.0f);
    }
}

void pe_re_music_sfx_tone(const char *sound_id, float gain, int semis)
{
    if (!sound_id || !*sound_id) return;
    if (gain < 0.0f) gain = 0.0f;
    if (gain > 1.0f) gain = 1.0f;
    if (semis < -48) semis = -48;
    if (semis > 48) semis = 48;
    const PeFieldAudioApi *audio = audio_api();
    const PeAssetsApi *assets = song_assets();
    if (!audio || !assets ||
        audio->struct_size < offsetof(PeFieldAudioApi, play_clip) + sizeof audio->play_clip ||
        !audio->play_clip || !assets->acquire_sound) {
        return;
    }
    PeAssetHandle h = assets->acquire_sound(sound_id);
    if (!h) return;
    const float g = pe_re_music_se_gain(gain);
    const int voice = audio->struct_size >= offsetof(PeFieldAudioApi, play_clip_voice) +
                      sizeof audio->play_clip_voice && audio->play_clip_voice;
    const int status = voice && semis
        ? audio->play_clip_voice(h, g, g, powf(2.0f, (float)semis / 12.0f))
        : audio->play_clip(h, g);
    if (status) {
        note_sound(sound_id, status > 0 ? "playing" : "unavailable (not imported, or it can't be read)");
        assets->release(h);
        return;
    }
    for (unsigned i = 0; i < PENDING_EFFECTS; ++i) {
        if (!s_effects[i]) {
            s_effects[i] = h;
            snprintf(s_effect_id[i], sizeof s_effect_id[i], "%s", sound_id);
            s_effect_left[i] = s_effect_right[i] = gain;
            s_effect_semis[i] = (int8_t)semis;
            return;
        }
    }
    assets->release(h);
}

void pe_re_music_sfx(const char *sound_id)
{
    pe_re_music_sfx_tone(sound_id, 0.85f, 0);
}

/* While a battle holds the room its music waits, but its effects' sounds play */
void pe_re_music_battle_effects(PeReSession *session)
{
    const PeFieldAudioApi *audio = audio_api();
    const PeAssetsApi *assets = song_assets();
    if (session && audio && assets) play_effects(session, audio, assets);
}

void pe_re_music_update(PeReSession *session)
{
    const PeReGamePack *pack = pe_re_session_pack(session);
    if (!pack || !pack->music) {
        pe_re_music_stop();
        return;
    }
    if (s_results) pe_re_music_stop();
    const unsigned scenario = pack->music->scenario ? pack->music->scenario(session) : 0;
    const PeFieldAudioApi *audio = audio_api();
    const PeAssetsApi *assets = song_assets();
    if (!s_selected || s_room_loads != session->room_loads || s_scenario != scenario) {
        for (unsigned slot = 0; slot < MUSIC_SLOTS; ++slot) clear_slot(slot, audio, assets);
        clear_scene_audio(audio, assets);
        session->caption = (PeReCaption){0};
        s_suspended = 0;
        select_room(session, scenario);
    }
    mute_native(1);
    if (s_suspended) {
        if (audio) audio->pause_songs(0);
        s_suspended = 0;
        pe_mod_log("pe_re_play", "field music: resumed after combat");
    }
    if (!audio || !assets) {
        session->run.voice_busy = 0;
        session->run.voice_pending = 0;
        session->caption = (PeReCaption){0};
        session->run.sound_count = 0;
        session->run.em_se_count = 0;
        return;
    }

    script_audio(session, audio, assets);
    bgm_volume(&session->run, audio);
    for (unsigned slot = 0; slot < MUSIC_SLOTS; ++slot) {
        MusicSlot *song = &s_slots[slot];
        if (song->revision != session->run.bgm_revision[slot]) {
            const unsigned command = session->run.bgm_command[slot];
            song->revision = session->run.bgm_revision[slot];
            if (command == 5) {                    /* fade out: the song plays on, quieter each frame */
                if (song->attempted && !song->fade) song->fade = BGM_FADE_FRAMES;
            } else {
                song->fade = 0;
                clear_slot(slot, audio, assets);
                song->wanted = command == 1 || command == 3;
                if (command == 1) song->loops = 1;
            }
        }
        if (song->fade && --song->fade == 0) {     /* faded out: stopped */
            clear_slot(slot, audio, assets);
            song->wanted = 0;
        }
        poll_slot(slot, audio, assets, "field");
    }
}
