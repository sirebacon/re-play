/* Spoken lines, whole: a room's script says one and waits, the music player (pe_re_music.c) plays it, a story pack
 * changes it, and the frames until the script goes on are counted. And the room's own music (SND.C Snd_bgm_*): what
 * starts, fades, stops and waits for a battle. The player is made up (pe_re_fake_audio.h). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL3/SDL.h>

#include "pe_imp_logic.h"
#include "pe_re_fake_audio.h"
#include "pe_re_game_pack.h"
#include "pe_re_music.h"
#include "pe_re_rules.h"
#include "pe_re_scd.h"
#include "pe_re_story.h"

static int s_failed;
#define CHECK(c) do { if (!(c)) { printf("%s:%d: %s\n", __FILE__, __LINE__, #c); s_failed = 1; } } while (0)
#define PACKS "pe-re-voice-test"
#define WAV PACKS "/mine/line.wav"
#define TOP "format = 1\ngame = re2\n"
enum { FIRST_OVER = 0x32, SECOND_OVER = 0x33, FIXED_OVER = 0x34, FRAMES_MAX = 2000, VOICE = PE_FIELD_DIALOGUE };

/* Room 1-01. Main proc 0: a frame's sleep, as nothing waits for a line said while the room is still being entered
 * (pe_re_scd_run clears voice_managed); line 3, wait for it, common bit 0x32; line 4, wait, 0x33.
 * With `fixed`: line 3, then 20 frames whatever it does, 0x34. */
static PeImpRoomLogic *room(int fixed) {
    static const uint8_t waits[] = {
        [8 + 17 * 4] = 100,
        [100] = 4, 0, 30, 0,
        0x09, 0x0a, 1, 0,
        0x59, 0, 3, 0, 0x0b, 0x0c, 0x22, 4, FIRST_OVER, 1,
        0x59, 0, 4, 0, 0x0b, 0x0c, 0x22, 4, SECOND_OVER, 1,
        0x01, 0,
        0x01, 0};
    static const uint8_t goes_on[] = {
        [8 + 17 * 4] = 100,
        [100] = 4, 0, 22, 0,
        0x09, 0x0a, 1, 0,
        0x59, 0, 3, 0, 0x09, 0x0a, 20, 0, 0x22, 4, FIXED_OVER, 1,
        0x01, 0,
        0x01, 0};
    PeImpLogicBuilder *b = pe_imp_logic_begin(PE_IMP_RE2, 0, 1, 0);
    if (!b || pe_imp_logic_add(b, PE_IMP_LOGIC_RDT0, 1, fixed ? goes_on : waits, fixed ? sizeof goes_on : sizeof waits)) return NULL;
    return pe_imp_logic_finish(b);
}

typedef struct { int first, second, fixed, words, heard; } Played;    /* frames: until each is over, the first line's words up, and it heard */

static PeReSession s_session;
static unsigned s_loads;
static int over(int bit) { return pe_re_flag(&s_session.progress.flags, 4, bit) != 0; }

static void frame(void) {
    fake_audio_frame();
    pe_re_scd_tick(s_session.logic, &s_session.progress.flags, NULL, &s_session.run);
    pe_re_music_update(&s_session);
}
static void enter(PeImpRoomLogic *logic, int b) {
    memset(&s_session, 0, sizeof s_session);
    s_session.game = pe_re_game_named("re2"), s_session.room = 1, s_session.logic = logic;
    s_session.room_loads = ++s_loads;
    pe_re_flag_set(&s_session.progress.flags, PE_RE_FG_STATUS, 1, b);
    pe_re_scd_run(logic, &s_session.progress.flags, NULL, &s_session.run);
    pe_re_music_update(&s_session);
    for (int i = 0; i < 5 && s_session.run.voice_track != 3; i++) frame();
    CHECK(s_session.run.voice_track == 3);         /* the first line has just been said */
}
/* The room from its door, with one pack ("" none), until its scene is over. */
static Played play(const char *pack, int fixed, int b) {
    Played got = {-1, -1, -1, 0, 0};
    pe_re_story_begin();
    pe_re_story_folder(PACKS);
    if (*pack) pe_re_story_add("mine", "pack.txt", pack, strlen(pack), NULL, NULL);
    PeImpRoomLogic *logic = room(fixed);
    CHECK(logic);
    if (!logic) return got;
    enter(logic, b);
    for (int n = 1; n <= FRAMES_MAX && (fixed ? got.fixed : got.second) < 0; n++) {
        if (got.first < 0) got.words += s_session.caption.text[0] != 0, got.heard = fake_audio_slot(VOICE)->heard;
        frame();
        if (got.first < 0 && over(FIRST_OVER)) got.first = n;
        if (got.second < 0 && over(SECOND_OVER)) got.second = n;
        if (got.fixed < 0 && over(FIXED_OVER)) got.fixed = n;
    }
    pe_re_music_stop();
    CHECK(!fake_audio_held() && !fake_audio_mistakes() && !fake_audio_native_muted());   /* nothing leaks, nothing is used twice */
    free(logic);
    return got;
}
static void sounds(FakePlayer player) {            /* line 3 lasts two seconds, line 4 one, the recording three */
    fake_audio_reset(player);
    fake_audio_add("re2:voice/0/1/3", 60, 0);
    fake_audio_add("re2:voice/0/1/4", 30, 0);
    fake_audio_add(WAV, 90, 0);
}
static Played with(const char *settings) {
    char pack[600];
    sounds(FAKE_FULL);
    snprintf(pack, sizeof pack, TOP "[voice leon/1/3]\n%s", settings);
    return play(pack, 0, 0);
}
static int near(int got, int want) {               /* the wait ends a frame or two after the sound: the scripts look once a frame */
    if (got >= want && got <= want + 3) return 1;
    printf("%d frames, not about %d\n", got, want);
    return 0;
}

static void test_waiting(void) {
    sounds(FAKE_FULL);
    const Played own = play("", 0, 0);             /* the game's own: each line is heard to its end */
    CHECK(near(own.first, 60) && near(own.second - own.first, 30) && own.heard >= 59 && !own.words);
    CHECK(fake_audio_started("re2:voice/0/1/3") == 1 && fake_audio_started("re2:voice/0/1/4") == 1);

    Played p = with("play = off\nsubtitle = Hold it!\n");
    CHECK(p.first == own.first && p.second == own.second && !p.heard && near(p.words + 2, own.first));   /* silent, and as long */
    p = with("subtitle = Hold it!\n");
    CHECK(p.first == own.first && p.heard == own.heard);
}

static void test_times(void) {
    Played p = with("play = off\nsubtitle = x\ntime = 5\n");
    CHECK(near(p.first, 150) && near(p.second - p.first, 30) && !p.heard && near(p.words + 2, 150));   /* longer; the next line keeps its own */
    p = with("play = off\nsubtitle = x\ntime = 0.5\n");
    CHECK(near(p.first, 15) && near(p.second - p.first, 30) && !fake_audio_started("re2:voice/0/1/3"));   /* shorter */
    p = with("play = off\ntime = 1\n");
    CHECK(near(p.first, 30) && !p.words);                              /* a pause without words */
    p = with("subtitle = x\ntime = 0.5\n");
    CHECK(near(p.first, 60) && p.heard >= 59);                         /* a voice that sounds is never cut */
    p = with("subtitle = x\ntime = 4\n");
    CHECK(near(p.first, 120) && p.heard >= 59);

    p = with("play = off\nsubtitle = Short.\ntime = read\n");
    CHECK(near(p.first, 60));                                          /* read before the old voice would end */
    char words[200] = "play = off\ntime = read\nsubtitle = ";
    const size_t at = strlen(words);
    memset(words + at, 'x', 100), words[at + 100] = 0;
    p = with(words);
    CHECK(near(p.first, 40 + 2 * 100) && near(p.words + 2, p.first));  /* a long one: until it is read */
}

static void test_recordings(void) {
    CHECK(SDL_CreateDirectory(PACKS "/mine") && SDL_SaveFile(WAV, "RIFF\4\0\0\0WAVE", 12));
    Played p = with("play = line.wav\nsubtitle = x\n");
    CHECK(near(p.first, 90) && p.heard >= 89 && !fake_audio_started("re2:voice/0/1/3") && fake_audio_started(WAV) == 1);
    p = with("play = line.wav\ntime = 1\n");
    CHECK(near(p.first, 90));                                          /* never cut either */
    p = with("play = line.wav\ntime = 4\n");
    CHECK(near(p.first, 120));

    fake_audio_reset(FAKE_FULL);                                       /* one the player can't read: the old voice */
    fake_audio_add("re2:voice/0/1/3", 60, 0), fake_audio_add("re2:voice/0/1/4", 30, 0);
    p = play(TOP "[voice leon/1/3]\nplay = line.wav\n", 0, 0);
    CHECK(near(p.first, 60) && p.heard >= 59);
    sounds(FAKE_NO_FILES);                                             /* or the player has no such call yet */
    p = play(TOP "[voice leon/1/3]\nplay = line.wav\n", 0, 0);
    CHECK(near(p.first, 60) && p.heard >= 59);
}

static void test_trouble(void) {
    fake_audio_reset(FAKE_FULL);                                       /* voices that are still being read, and one that isn't there */
    fake_audio_add("re2:voice/0/1/3", 60, 25);
    Played p = play("", 0, 0);
    CHECK(near(p.first, 85) && near(p.second - p.first, 0));
    p = play(TOP "[voice leon/1/4]\nplay = off\nsubtitle = x\ntime = 2\n", 0, 0);
    CHECK(near(p.second - p.first, 60));                               /* a time of its own needs no voice */

    sounds(FAKE_NO_VOLUME);                                            /* an old player can't say when a line is over: nobody is stuck */
    p = play(TOP "[voice leon/1/3]\nplay = off\nsubtitle = x\ntime = 2\n", 0, 0);
    CHECK(near(p.first, 60) && p.second > 0);
    sounds(FAKE_NO_AUDIO);
    p = play(TOP "[voice leon/1/3]\nplay = off\nsubtitle = x\ntime = 2\n", 0, 0);
    CHECK(p.second > 0 && p.second < 10);                              /* no audio: no lines, and no waiting */
}

static void test_scenarios(void) {
    static const char pack[] = TOP "[voice leon/1/3]\nscenario = a\nplay = off\ntime = 1\n[voice leon/1/3]\nscenario = b\nplay = off\ntime = 3\n";
    sounds(FAKE_FULL);
    const Played a = play(pack, 0, 0);
    const Played b = play(pack, 0, 1);
    CHECK(near(a.first, 30) && near(b.first, 90));
}

/* What the guide warns of: a scene that goes on at a set time does so whatever the line's time is. */
static void test_fixed_scene(void) {
    sounds(FAKE_FULL);
    const Played own = play("", 1, 0);
    CHECK(near(own.fixed, 20));
    CHECK(play(TOP "[voice leon/1/3]\nplay = off\nsubtitle = x\ntime = 10\n", 1, 0).fixed == own.fixed);
}

/* A battle, and a door, in the middle of a line that is held. */
static void test_interrupted(void) {
    static const char pack[] = TOP "[voice leon/1/3]\nplay = off\nsubtitle = x\ntime = 2\n";
    sounds(FAKE_FULL);
    pe_re_story_begin();
    pe_re_story_add("mine", "pack.txt", pack, sizeof pack - 1, NULL, NULL);
    PeImpRoomLogic *logic = room(0);
    CHECK(logic);
    if (!logic) return;
    enter(logic, 0);
    for (int i = 0; i < 30; i++) frame();
    pe_re_music_suspend();
    CHECK(fake_audio_paused());
    for (int i = 0; i < 500; i++) fake_audio_frame();                  /* the room stands still: so does the line */
    CHECK(s_session.caption.text[0] && s_session.caption.hold);
    int n = 0;
    while (n < FRAMES_MAX && !over(FIRST_OVER)) frame(), n++;
    CHECK(near(n, 30) && !fake_audio_paused());

    enter(logic, 0);
    for (int i = 0; i < 10; i++) frame();
    s_session.room_loads = ++s_loads;                                  /* another room: the line doesn't go along */
    pe_re_music_update(&s_session);
    CHECK(!s_session.caption.text[0] && !s_session.caption.hold && !s_session.run.voice_busy);
    pe_re_music_stop();
    CHECK(!fake_audio_held() && !fake_audio_mistakes());
    free(logic);
}

static void music(int frames) { while (frames-- > 0) fake_audio_frame(), pe_re_music_update(&s_session); }
static void command(unsigned channel, unsigned what) { s_session.run.bgm_command[channel] = (uint8_t)what, s_session.run.bgm_revision[channel]++; }
static int plays(unsigned slot, const char *id) { return !strcmp(fake_audio_slot(slot)->id, id); }

static void test_music(void) {
    enum { MAIN = PE_FIELD_MUSIC_MAIN, SUB = PE_FIELD_MUSIC_SUB_FIRST, SUB2 = PE_FIELD_MUSIC_SUB_SECOND, LONG = 100000 };
    fake_audio_reset(FAKE_FULL);
    fake_audio_add("re2:music/main0b", LONG, 5), fake_audio_add("re2:music/sub_01", LONG, 0), fake_audio_add("re2:music/main05", LONG, 0);
    memset(&s_session, 0, sizeof s_session);
    s_session.game = pe_re_game_named("re2"), s_session.room_loads = ++s_loads;
    music(1);                                      /* room 1-00: cue 010b, a main song and a sub one in two sequences */
    CHECK(fake_audio_native_muted() && !fake_audio_slot(MAIN)->id[0] && plays(SUB, "re2:music/sub_01") && plays(SUB2, "re2:music/sub_01"));
    music(6);                                      /* the main one was still being read */
    CHECK(plays(MAIN, "re2:music/main0b") && fake_audio_started("re2:music/main0b") == 1 && fake_audio_slot(MAIN)->gain == 1.0f);

    s_session.run.bgm_volume[0] = 64;              /* the main bank's master volume, plus one; the sub's stays */
    music(1);
    CHECK(fake_audio_slot(MAIN)->gain == 63 / 127.0f && fake_audio_slot(SUB)->gain == 1.0f);
    s_session.run.bgm_volume[0] = 128;             /* back to full, as a script does it */
    music(1);

    pe_re_music_suspend();                         /* a battle: the game's own music, and the song from where it was */
    CHECK(fake_audio_paused() && !fake_audio_native_muted());
    const int left = fake_audio_slot(MAIN)->left;
    for (int i = 0; i < 100; i++) fake_audio_frame();
    CHECK(fake_audio_slot(MAIN)->left == left);
    pe_re_music_update(&s_session);
    CHECK(!fake_audio_paused() && fake_audio_native_muted() && fake_audio_started("re2:music/main0b") == 1);

    command(MAIN, 5);                              /* a fade: quieter each frame, over in 45 */
    float before = 2;
    for (int i = 0; i < 44; i++) {
        music(1);
        const float now = fake_audio_slot(MAIN)->gain;
        CHECK(now <= before && plays(MAIN, "re2:music/main0b"));
        before = now;
    }
    CHECK(before < 0.05f);
    music(1);
    CHECK(!fake_audio_slot(MAIN)->id[0] && plays(SUB, "re2:music/sub_01"));
    command(MAIN, 1);                              /* asked for again: from the start, at full volume */
    music(8);
    CHECK(plays(MAIN, "re2:music/main0b") && fake_audio_started("re2:music/main0b") == 2 && fake_audio_slot(MAIN)->gain == 1.0f);
    command(SUB, 0);                               /* stopped at once, and only that one */
    music(1);
    CHECK(!fake_audio_slot(SUB)->id[0] && plays(SUB2, "re2:music/sub_01") && plays(MAIN, "re2:music/main0b"));

    memset(&s_session.run, 0, sizeof s_session.run);                   /* through a door: its scripts start over */
    s_session.entry_bgm = 0xff05, s_session.entry_bgm_overridden = 1, s_session.room_loads = ++s_loads;   /* a script changed the room's cue */
    music(2);
    CHECK(plays(MAIN, "re2:music/main0b") && fake_audio_slot(MAIN)->gain < 1.0f);   /* the song it doesn't share fades first */
    music(90);
    CHECK(plays(MAIN, "re2:music/main05") && !fake_audio_slot(SUB)->id[0] && !fake_audio_slot(SUB2)->id[0]);
    memset(&s_session.run, 0, sizeof s_session.run);
    s_session.entry_bgm = 0xff45, s_session.room_loads = ++s_loads;   /* bit 0x40: the same song held back is stopped in 10 */
    music(9);
    CHECK(plays(MAIN, "re2:music/main05") && fake_audio_slot(MAIN)->gain > 0.75f);
    music(2);
    CHECK(!fake_audio_slot(MAIN)->id[0]);
    command(MAIN, 1);                              /* until a script starts it */
    music(1);
    CHECK(plays(MAIN, "re2:music/main05") && fake_audio_started("re2:music/main05") == 2);
    pe_re_music_stop();
    CHECK(!fake_audio_slot(MAIN)->id[0] && !fake_audio_native_muted() && !fake_audio_held() && !fake_audio_mistakes());
}

/* A door (SND.C Snd_bgm_ck, Snd_bgm_set): what both rooms have plays on, what only the last had fades as the door opens */
static void enter_cue(uint16_t cue) {
    memset(&s_session.run, 0, sizeof s_session.run);
    s_session.entry_bgm = cue, s_session.entry_bgm_overridden = 1, s_session.room_loads = ++s_loads;
}
static void door(int frames) { while (frames-- > 0) fake_audio_frame(), pe_re_music_door(&s_session); }
static void test_doors(void) {
    enum { MAIN = PE_FIELD_MUSIC_MAIN, SUB = PE_FIELD_MUSIC_SUB_FIRST, SUB2 = PE_FIELD_MUSIC_SUB_SECOND, LONG = 100000 };
    const char *main7 = "re2:music/main07", *main5 = "re2:music/main05", *sub8 = "re2:music/sub_08", *sub9 = "re2:music/sub_09";
    fake_audio_reset(FAKE_FULL);
    fake_audio_add(main7, LONG, 0), fake_audio_add(main5, LONG, 0), fake_audio_add(sub8, LONG, 0), fake_audio_add(sub9, LONG, 0);
    memset(&s_session, 0, sizeof s_session);
    s_session.game = pe_re_game_named("re2");
    enter_cue(0x0807);
    music(1);
    s_session.run.bgm_volume[0] = 64;
    music(1);
    const int left = fake_audio_slot(MAIN)->left;

    enter_cue(0x0807);                                 /* the same songs: neither stops, and the volume a script set stays */
    door(100), music(1);
    CHECK(fake_audio_started(main7) == 1 && fake_audio_started(sub8) == 2 && fake_audio_slot(MAIN)->left == left - 101);
    CHECK(fake_audio_slot(MAIN)->gain == 63 / 127.0f && fake_audio_slot(SUB)->gain == 1.0f);

    enter_cue(0x0907);                                 /* another sub song: that one fades in 45, the new one waits for 90 */
    door(44);
    CHECK(plays(SUB, sub8) && fake_audio_slot(SUB)->gain < 0.05f && fake_audio_slot(MAIN)->gain == 63 / 127.0f);
    door(1);
    CHECK(!fake_audio_slot(SUB)->id[0] && !fake_audio_slot(SUB2)->id[0] && plays(MAIN, main7));
    door(200);                                     /* the room isn't up yet: nothing of it starts */
    CHECK(!fake_audio_slot(SUB)->id[0]);
    music(2);
    CHECK(plays(SUB, sub9) && plays(SUB2, sub9) && fake_audio_slot(SUB)->gain == 1.0f && fake_audio_started(main7) == 1);

    enter_cue(0x0905);                                 /* another main song takes the sub ones with it, the same or not */
    music(91);                                     /* (no door: the fade runs in the room) */
    CHECK(plays(MAIN, main5) && fake_audio_started(sub9) == 4 && fake_audio_slot(MAIN)->gain == 1.0f);

    command(MAIN, 2);                              /* stopped by a script: the next room with it starts it again */
    music(1);
    CHECK(!fake_audio_slot(MAIN)->id[0]);
    enter_cue(0x0905);
    door(5), music(1);
    CHECK(plays(MAIN, main5) && fake_audio_started(main5) == 2 && fake_audio_started(sub9) == 4);

    command(MAIN, 5);                              /* faded by a script: it stays quiet there */
    music(46);
    enter_cue(0x0905);
    door(5), music(3);
    CHECK(!fake_audio_slot(MAIN)->id[0] && plays(SUB, sub9));

    enter_cue(0x4945);                                 /* the first sub song held back fades; its pair plays on */
    door(5), music(46);
    CHECK(!fake_audio_slot(SUB)->id[0] && plays(SUB2, sub9) && fake_audio_slot(SUB2)->gain == 1.0f);

    enter_cue(0xffff);                                 /* a room without any */
    door(100), music(2);
    for (unsigned slot = MAIN; slot <= SUB2; slot++) CHECK(!fake_audio_slot(slot)->id[0]);
    enter_cue(0x0807);                                 /* and out of it: nothing to wait for */
    door(5), music(1);
    CHECK(plays(MAIN, main7) && plays(SUB, sub8));
    pe_re_music_stop();
    enter_cue(0x0807);                                 /* after a stop (a movie, the title) they start afresh */
    music(1);
    CHECK(fake_audio_started(main7) == 3);
    pe_re_music_stop();
    CHECK(!fake_audio_held() && !fake_audio_mistakes());
}

/* The option screen's MONAURAL: the player is told, songs fold there, and an effect placed to one side plays from the middle
 * at its louder side's share. A player too old for set_mono isn't asked. */
static void test_mono(void) {
    fake_audio_reset(FAKE_FULL);
    fake_audio_add("re2:sound/room1000/wave03", 20, 0);
    memset(&s_session, 0, sizeof s_session);
    s_session.game = pe_re_game_named("re2"), s_session.room_loads = ++s_loads;
    pe_re_music_set_mono(1);
    s_session.run.sound_cues[0] = 3, s_session.run.sound_left[0] = 127, s_session.run.sound_right[0] = 32, s_session.run.sound_count = 1;
    music(1);
    float left = 0, right = 0;
    fake_audio_voice_sides(&left, &right);
    CHECK(fake_audio_mono() == 1 && fake_audio_started("re2:sound/room1000/wave03") == 1 && left == right && left > 0.0f);
    pe_re_music_set_mono(0);                       /* back to stereo: the sides as placed */
    s_session.run.sound_cues[0] = 3, s_session.run.sound_left[0] = 127, s_session.run.sound_right[0] = 32, s_session.run.sound_count = 1;
    music(1);
    fake_audio_voice_sides(&left, &right);
    CHECK(fake_audio_mono() == 0 && fake_audio_started("re2:sound/room1000/wave03") == 2 && right > 0.0f && right < left * 0.3f);
    fake_audio_reset(FAKE_NO_FILES);               /* an older player: no set_mono, and nothing asks it */
    pe_re_music_set_mono(1);
    music(1);
    CHECK(fake_audio_mono() == -1);
    pe_re_music_set_mono(0);
    pe_re_music_stop();
}

int main(void) {
    test_waiting();
    test_times();
    test_recordings();
    test_trouble();
    test_scenarios();
    test_fixed_scene();
    test_interrupted();
    test_music();
    test_doors();
    test_mono();
    pe_re_story_begin();
    printf("%s\n", s_failed ? "FAILED" : "spoken lines and music: passed");
    return s_failed;
}
