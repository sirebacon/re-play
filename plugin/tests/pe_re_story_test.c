/* Story packs (pe_re_story.h): what a pack file may say, what it is told when it is wrong, two packs
 * changing one thing, finding people in an import, and the session telling a message in a pack's words.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL3/SDL.h>

#include "pe_imp_logic.h"
#include "pe_re_game_pack.h"
#include "pe_re_rules.h"
#include "pe_re_story.h"
#include "pe_re_story_files.h"
#include "pe_re_story_list.h"

const void *re_host(void) { return NULL; }

static int s_failed;
#define CHECK(x) ((x) ? (void)0 : (void)(s_failed++, printf("%s:%d: %s\n", __FILE__, __LINE__, #x)))

static char s_said[4096];
static int s_problems, s_line;
static void say(void *user, const char *file, int line, const char *what) {
    (void)user;
    s_problems++, s_line = line;
    const size_t at = strlen(s_said);
    snprintf(s_said + at, sizeof s_said - at, "%s:%d %s\n", file, line, what);
}
static int add(const char *pack, const char *text) { return pe_re_story_add(pack, pack, text, strlen(text), say, NULL); }
static void fresh(void) { pe_re_story_begin(), s_problems = s_line = 0, s_said[0] = 0; }

#define STORE "pe-re-story-test"
#define SHA "eeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeee"

/* The host the pack folder code asks: its own folder, and what it says to the player */
static char s_toast[400];
int pe_mod_path(char *out, size_t n, const char *file) { return snprintf(out, n, STORE "/home/%s", file) >= (int)n; }
void pe_toast(const char *text) { snprintf(s_toast, sizeof s_toast, "%s", text); }
void pe_mod_log(const char *mod_id, const char *fmt, ...) { (void)mod_id, (void)fmt; }

static const char *made_up_store(void) {
    static const struct { const char *game, *json; } k[] = {
        {"re2", "{\"re2:enemy/em48\": {\"name\": \"Kendo\", \"type\": \"Model\", \"tags\": \"\", \"sources\": []},"
                "\"re2:enemy/em48/moves\": {\"name\": \"Kendo\", \"type\": \"Animation\", \"tags\": \"\", \"sources\": []},"
                "\"re2:enemy/em41\": {\"name\": \"Ada (NPC)\", \"type\": \"Model\", \"tags\": \"\", \"sources\": []},"
                "\"re2:logic/101-0\": {\"type\": \"RoomLogic\", \"sources\": [{\"sha256\": \"" SHA "\", \"item\": \"0\"}]},"
                "\"re2:voice/0/1/3\": {\"name\": \"Line\", \"type\": \"Song\", \"tags\": \"\", \"sources\": []},"
                "\"re2:player/ada\": {\"name\": \"Ada\", \"type\": \"Model\", \"tags\": \"\", \"sources\": []}}"},
        {"re1", "{\"re1:player/barry\": {\"name\": \"Barry\", \"type\": \"Model\", \"tags\": \"\", \"sources\": []}}"}};
    for (size_t i = 0; i < 2; i++) {
        char path[128];
        snprintf(path, sizeof path, STORE "/%s", k[i].game);
        SDL_CreateDirectory(path);
        snprintf(path, sizeof path, STORE "/%s/catalog.json", k[i].game);
        if (!SDL_SaveFile(path, k[i].json, strlen(k[i].json))) return NULL;
    }
    /* room 1-01 as Leon: a message, an empty one, a question */
    static const char text[] = "The case is broken.\0\0Take it?@01";
    PeImpLogicBuilder *b = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 1);
    pe_imp_logic_add(b, PE_IMP_LOGIC_TEXT, 3, text, sizeof text);
    PeImpRoomLogic *room = pe_imp_logic_finish(b);
    SDL_CreateDirectory(STORE "/re2/" SHA "/0");
    const int bad = !room || pe_imp_logic_save(room, STORE "/re2/" SHA "/0", NULL, 0);
    free(room);
    if (bad) return NULL;
    return STORE;
}

#define TOP "format = 1\ngame = re2\n"

static void test_reading(const char *store) {
    PeReStoryVoice v;
    PeReSession s = {.game = pe_re_game_named("re2"), .stage = 0, .room = 1};
    char out[200];
    fresh();
    CHECK(add("a", "\xEF\xBB\xBF; a comment\r\nformat = 1\r\ngame = re2\r\nname = Barry's shop\r\n\r\n"
                   "[person Kendo]  ; the shop's owner\r\nlook = re1:barry\r\n"
                   "[text 1-01/13]\r\nsay = It's = Barry's; really.\r\n"
                   "[voice both/1/3]\r\nplay = off\r\nsubtitle = Barry: Stay back!\r\n"
                   "[voice claire/1/3]\r\nsubtitle = Only hers") == 4);
    pe_re_story_end(store, say, NULL);
    CHECK(!s_problems && pe_re_story_rules() == 4);
    CHECK(pe_re_story_look("re2:enemy/em48") && !strcmp(pe_re_story_look("re2:enemy/em48"), "re1:player/barry"));
    CHECK(!pe_re_story_look("re2:enemy/em41"));
    CHECK(!pe_re_story_text(&s, 13, out, sizeof out) && !strcmp(out, "It's = Barry's; really."));
    CHECK(pe_re_story_text(&s, 12, out, sizeof out));
    CHECK(!pe_re_story_voice("re2:voice/0/1/3", 0, &v) && v.mute && !strcmp(v.subtitle, "Barry: Stay back!"));
    CHECK(!pe_re_story_voice("re2:voice/1/1/3", 0, &v) && !v.mute && !strcmp(v.subtitle, "Only hers"));   /* the closer one */
    CHECK(pe_re_story_voice("re2:voice/0/1/4", 0, &v) && pe_re_story_voice("re1:voice/0/1/3", 0, &v) && pe_re_story_voice("", 0, &v));
    s.room = 2;
    CHECK(pe_re_story_text(&s, 13, out, sizeof out));
    s.room = 1;

    /* off: the game as it was, and a new version either way */
    const unsigned on = pe_re_story_version();
    *pe_re_story_switch() = 0;
    CHECK(pe_re_story_version() != on && !pe_re_story_look("re2:enemy/em48"));
    CHECK(pe_re_story_text(&s, 13, out, sizeof out) && pe_re_story_voice("re2:voice/0/1/3", 0, &v));
    *pe_re_story_switch() = 1;
    CHECK(pe_re_story_version() == on);
    if (s_problems) printf("%s", s_said);
}

/* The same line told anew for each player and scenario: the closest one speaks, and one that isn't meant never does. */
static void test_scenarios(const char *store) {
    PeReSession s = {.game = pe_re_game_named("re2"), .stage = 0, .room = 1};
    PeReStoryVoice v;
    char out[200];
    fresh();
    CHECK(add("a", TOP "[voice leon/1/3]\nscenario = a\nsubtitle = Leon A\n[voice leon/1/3]\nscenario = B\nsubtitle = Leon B\n"
                   "[voice both/1/3]\nsubtitle = Anyone\n[voice both/1/4]\nscenario = b\nsubtitle = B only\n"
                   "[text 1-01/0]\nplayer = claire\nscenario = b\nsay = Claire B\n[text 1-01/0]\nplayer = claire\nsay = Claire\n"
                   "[text 1-01/0]\nscenario = b\nsay = B\n[text 1-01/2]\nplayer = leon\nscenario = a\nsay = Leon A\n") == 8);
    pe_re_story_end(store, say, NULL);
    CHECK(!s_problems && pe_re_story_rules() == 8);                    /* none of them is taken for another */
    CHECK(!pe_re_story_voice("re2:voice/0/1/3", 0, &v) && !strcmp(v.subtitle, "Leon A"));
    CHECK(!pe_re_story_voice("re2:voice/0/1/3", 1, &v) && !strcmp(v.subtitle, "Leon B"));
    CHECK(!pe_re_story_voice("re2:voice/0/1/3", -1, &v) && !strcmp(v.subtitle, "Anyone"));   /* the 4th Survivor is neither */
    CHECK(!pe_re_story_voice("re2:voice/1/1/3", 1, &v) && !strcmp(v.subtitle, "Anyone"));
    CHECK(pe_re_story_voice("re2:voice/0/1/4", 0, &v) && !pe_re_story_voice("re2:voice/1/1/4", 1, &v));
    static const char *const want[2][2] = {{NULL, "B"}, {"Claire", "Claire B"}};
    for (unsigned player = 0; player < 2; player++)
        for (int b = 0; b < 2; b++) {
            s.player = player;
            pe_re_flag_set(&s.progress.flags, PE_RE_FG_STATUS, 1, b);
            CHECK(pe_re_story_scenario(&s) == b);
            const int said = !pe_re_story_text(&s, 0, out, sizeof out);
            CHECK(want[player][b] ? said && !strcmp(out, want[player][b]) : !said);
            CHECK(!pe_re_story_text(&s, 2, out, sizeof out) == (!player && !b));
        }
    s.player = 0;
    pe_re_flag_set(&s.progress.flags, PE_RE_FG_STATUS, 1, 0);
    pe_re_flag_set(&s.progress.flags, PE_RE_FG_STATUS, 6, 1);          /* STAT_SPECIAL_RUN */
    CHECK(pe_re_story_scenario(&s) == -1 && pe_re_story_text(&s, 2, out, sizeof out));
    CHECK(pe_re_story_scenario(NULL) == -1);
    /* a later pack still wins over the same change, and only that */
    fresh();
    add("first", TOP "[text 1-01/0]\nscenario = a\nsay = one\n[text 1-01/0]\nscenario = b\nsay = kept\n");
    add("second", TOP "[text 1-01/0]\nscenario = a\nsay = two\n");
    pe_re_story_end(store, say, NULL);
    CHECK(s_problems == 1 && pe_re_story_rules() == 2 && strstr(s_said, "first:3 pack second changes this too"));
}

static void wrong(const char *text, int rules, int problems, int line, const char *about, const char *store) {
    fresh();
    add("bad", text);
    pe_re_story_end(store, say, NULL);
    if (pe_re_story_rules() != rules || s_problems != problems || (line && s_line != line) || !strstr(s_said, about)) {
        printf("for:\n%s\n%d rules, problems:\n%s\n", text, pe_re_story_rules(), s_said);
        CHECK(!"the mistake is told as expected");
    }
}

static void test_mistakes(const char *store) {
    char big[400];
    wrong("[text 1-01/1]\nsay = x\n", 0, 1, 1, "starts with", store);
    wrong(TOP "host = PE 1\n[text 1-01/2]\nsay = y\n", 1, 1, 3, "host = PE 1 isn't a game's id", store);
    wrong("format = 2\ngame = re2\n[text 1-01/1]\nsay = x\n", 0, 2, 3, "format = 2", store);
    wrong("format = 1\ngame = re9\n[text 1-01/1]\nsay = x\n", 0, 2, 3, "re9", store);
    wrong(TOP "[text one]\nsay = x\n[text 1-01/2]\nsay = y\n", 1, 1, 3, "[text one]", store);   /* the next is still read */
    wrong(TOP "[text 0-01/2]\nsay = y\n", 0, 1, 3, "named like", store);
    wrong(TOP "[voice barry/1/2]\nplay = off\n", 0, 1, 3, "barry doesn't play", store);
    wrong(TOP "[voice leon/1/2]\nplay = song.wav\n", 0, 2, 3, "no such file", store);
    wrong(TOP "[text 1-01/2]\n", 0, 1, 3, "changes nothing", store);
    wrong(TOP "[text 1-01/2]\nsaid = y\n[text 1-01/3]\nsay = z", 1, 2, 3, "said isn't a setting", store);
    wrong(TOP "[ghost x]\nsay = y\n", 0, 1, 3, "can change yet", store);
    wrong(TOP "[text 1-01/2\nsay = y\n", 0, 1, 3, "no ]", store);
    wrong(TOP "[text 1-01/2]\nsay\n", 0, 2, 3, "name = value", store);
    wrong(TOP "[person kendo]\nlook = barry\n", 0, 2, 3, "named like re1:barry", store);
    wrong(TOP "[person nobody]\nlook = re1:barry\n", 0, 1, 3, "no person called nobody", store);
    wrong(TOP "[person kendo]\nlook = re1:jill\n", 0, 1, 3, "no person called jill", store);
    wrong(TOP "[person kendo]\nlook = re3:nemesis\n", 0, 1, 3, "re3 isn't imported", store);
    wrong(TOP "[person kendo]\nlook = re1:barry\n", 0, 1, 3, "isn't imported", NULL);
    /* told when in a way that can't be read: left out, not shown to everyone */
    wrong(TOP "[text 1-01/2]\nscenario = c\nsay = x\n", 0, 1, 4, "use a, b or both", store);
    wrong(TOP "[voice leon/1/3]\nsubtitle = x\nscenario = ab\n", 0, 1, 5, "use a, b or both", store);
    wrong(TOP "[text 1-01/2]\nplayer = barry\nsay = x\n[text 1-01/1]\nsay = y\n", 1, 1, 4, "barry doesn't play", store);
    wrong(TOP "[voice leon/1/3]\nplayer = claire\nsubtitle = x\n", 1, 1, 4, "player isn't a setting", store);
    wrong(TOP "[text 1-01/2]\nscenario = a\n", 0, 1, 3, "changes nothing", store);
    wrong(TOP "[person kendo]\nscenario = a\nlook = re1:barry\n", 1, 1, 4, "scenario isn't a setting", store);
    memset(big, 'x', sizeof big);
    snprintf(big, sizeof big, TOP "[text 1-01/2]\nsay = %.250s", "");
    memset(big + strlen(big), 'x', 230);
    big[strlen(TOP "[text 1-01/2]\nsay = ") + 230] = 0;
    wrong(big, 0, 2, 3, "the most is 199", store);
    wrong("", 0, 0, 0, "", store);
    /* notes: read, then refused as this import has none (that problem is the last) */
    wrong(TOP "[note chris_diary]\ntitle = A\npage = b\nline =\nline = c\n", 0, 1, 3, "notes aren't imported", store);
    wrong(TOP "[note]\npage = b\n", 0, 1, 3, "[note] needs a name", store);
    wrong(TOP "[note a]\nline = b\n", 0, 2, 3, "comes first", store);
    wrong(TOP "[note a]\ntitle = 123456789012345678901234567890123456789012345678\n", 0, 2, 3, "the most is 47", store);
    wrong(TOP "[note a]\npage = 1\nline = 2\nline = 3\nline = 4\nline = 5\nline = 6\nline = 7\nline = 8\nline = 9\nline = 10\n"
          "line = 11\nline = 12\nline = 13\n", 0, 2, 3, "more than 12 lines", store);
    static char pages[4000];
    snprintf(pages, sizeof pages, TOP "[note a]\npage = %0601d\nline = lost with it\npage = %0600d\n", 1, 1);
    wrong(pages, 0, 2, 3, "page 1 is 601 bytes long; the most is 600", store);
    snprintf(pages, sizeof pages, TOP "[note a]\n");
    for (int i = 0; i < 65; i++) strcat(pages, "page =\n");
    wrong(pages, 0, 2, 3, "at most 64 pages", store);
}

/* Recordings: only a WAV file in the pack's own folder, and "off" and a file each undo the other. */
static void test_recordings(const char *store) {
    static const char wav[] = "RIFF\0\0\0\0WAVEfmt ";
    PeReStoryVoice v;
    SDL_CreateDirectory(STORE "/packs/bad");
    CHECK(SDL_SaveFile(STORE "/packs/bad/line.WAV", wav, sizeof wav) && SDL_SaveFile(STORE "/packs/bad/fake.wav", "OggS", 4));
    CHECK(SDL_SaveFile(STORE "/packs/beside.wav", wav, sizeof wav));
    wrong(TOP "[voice leon/1/2]\nplay = line.WAV\n", 0, 2, 3, "no such file", store);     /* no folder told yet */
    pe_re_story_folder(STORE "/packs");
    wrong(TOP "[voice leon/1/2]\nplay = line.WAV\n", 1, 0, 0, "", store);
    CHECK(!pe_re_story_voice("re2:voice/0/1/2", 0, &v) && !v.mute && v.recording && !strcmp(v.recording, STORE "/packs/bad/line.WAV"));
    wrong(TOP "[voice leon/1/2]\nplay = line.WAV\nplay = off\n", 1, 0, 0, "", store);
    CHECK(!pe_re_story_voice("re2:voice/0/1/2", 0, &v) && v.mute && !v.recording);
    wrong(TOP "[voice leon/1/2]\nplay = off\nplay = line.WAV\n", 1, 0, 0, "", store);
    CHECK(!pe_re_story_voice("re2:voice/0/1/2", 0, &v) && !v.mute && v.recording);
    wrong(TOP "[voice leon/1/2]\nplay = fake.wav\nsubtitle = Kept\n", 1, 1, 4, "isn't a WAV file inside", store);
    CHECK(!pe_re_story_voice("re2:voice/0/1/2", 0, &v) && !v.mute && !v.recording && !strcmp(v.subtitle, "Kept"));
    wrong(TOP "[voice leon/1/2]\nplay = ../beside.wav\n", 0, 2, 3, "own folder", store);
    wrong(TOP "[voice leon/1/2]\nplay = ..\\beside.wav\n", 0, 2, 3, "own folder", store);
    wrong(TOP "[voice leon/1/2]\nplay = line.mp3\n", 0, 2, 3, "a .wav file", store);
    wrong(TOP "[voice leon/1/2]\nplay = .wav\n", 0, 2, 3, "a .wav file", store);
    pe_re_story_folder(NULL);
}

/* The picture at the end: a PNG in the pack's folder, for a player and a scenario. */
static void test_endings(const char *store) {
    static const uint8_t png[24] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n', 0, 0, 0, 13, 'I', 'H', 'D', 'R', 0, 0, 7, 128, 0, 0, 4, 56};
    uint8_t big[24];
    PeReSession s = {.game = pe_re_game_named("re2")};
    memcpy(big, png, sizeof big), big[18] = 0x10, big[19] = 1;
    SDL_CreateDirectory(STORE "/packs/bad");
    CHECK(SDL_SaveFile(STORE "/packs/bad/a.png", png, sizeof png) && SDL_SaveFile(STORE "/packs/bad/b.PNG", png, sizeof png));
    CHECK(SDL_SaveFile(STORE "/packs/bad/big.png", big, sizeof big) && SDL_SaveFile(STORE "/packs/bad/fake.png", "GIF89a", 6));
    pe_re_story_folder(STORE "/packs");
    wrong(TOP "[ending leon]\nscenario = a\npicture = a.png\n[ending both]\npicture = b.PNG\n", 2, 0, 0, "", store);
    CHECK(pe_re_story_check(store, NULL, say, NULL) == 0);
    CHECK(pe_re_story_ending(&s) && !strcmp(pe_re_story_ending(&s), STORE "/packs/bad/a.png"));
    pe_re_flag_set(&s.progress.flags, PE_RE_FG_STATUS, 1, 1);
    CHECK(pe_re_story_ending(&s) && !strcmp(pe_re_story_ending(&s), STORE "/packs/bad/b.PNG"));
    s.player = 1;
    CHECK(pe_re_story_ending(&s) && !strcmp(pe_re_story_ending(&s), STORE "/packs/bad/b.PNG"));
    *pe_re_story_switch() = 0;
    CHECK(!pe_re_story_ending(&s));
    *pe_re_story_switch() = 1;
    CHECK(!pe_re_story_ending(NULL));
    wrong(TOP "[ending claire]\nscenario = a\npicture = a.png\n", 1, 0, 0, "", store);
    CHECK(!pe_re_story_ending(&s));                                    /* Claire B keeps the game's own */
    wrong(TOP "[ending barry]\npicture = a.png\n", 0, 1, 3, "barry doesn't play", store);
    wrong(TOP "[ending leon]\npicture = a.jpg\n", 0, 2, 3, "use a .png file", store);
    wrong(TOP "[ending leon]\npicture = ../a.png\n", 0, 2, 3, "own folder", store);
    wrong(TOP "[ending leon]\npicture = none.png\n", 0, 2, 3, "no such file", store);
    wrong(TOP "[ending leon]\npicture = fake.png\n", 0, 2, 3, "isn't a PNG file inside, so the original shows", store);
    wrong(TOP "[ending leon]\npicture = big.png\n", 0, 2, 3, "4097 x 1080; the most is 4096", store);
    wrong(TOP "[ending leon]\nplay = off\n", 0, 2, 3, "play isn't a setting", store);
    pe_re_story_folder(NULL);
}

static void test_two_packs(const char *store) {
    PeReSession s = {.game = pe_re_game_named("re2"), .stage = 0, .room = 1};
    char out[200];
    fresh();
    add("first", TOP "[text 1-01/1]\nsay = first\n[text 1-01/2]\nsay = kept\n[person kendo]\nlook = re1:barry\n");
    add("second", TOP "[text 1-01/1]\nsay = second\n[person em48]\nlook = re2:ada_npc\n");
    pe_re_story_end(store, say, NULL);
    CHECK(s_problems == 2 && strstr(s_said, "first:3 pack second changes this too, at second line 3"));
    CHECK(!pe_re_story_text(&s, 1, out, sizeof out) && !strcmp(out, "second"));
    CHECK(!pe_re_story_text(&s, 2, out, sizeof out) && !strcmp(out, "kept"));
    CHECK(!strcmp(pe_re_story_look("re2:enemy/em48"), "re2:enemy/em41"));
    CHECK(pe_re_story_rules() == 3);
}

/* What only shows in play: each change is tried against the import. */
static int checked(const char *text, const char *about) {
    fresh();
    add("p", text);
    pe_re_story_end(STORE, say, NULL);
    CHECK(!s_problems);
    const int n = pe_re_story_check(STORE, NULL, say, NULL);
    CHECK(n == s_problems);
    if (about && !strstr(s_said, about)) printf("  wanted \"%s\" in: %s", about, s_said), s_failed = 1;
    return n;
}
static void test_check(void) {
    CHECK(checked(TOP "[text 1-01/0]\nsay = Fine\n[text 1-01/2]\nsay = Fine?\n[voice leon/1/3]\nplay = off\n[voice both/1/3]\nplay = off\n", NULL) == 0);
    CHECK(checked(TOP "[text 1-01/1]\nsay = x\n", "p:3 message 1 of room 1-01 is empty") == 1);
    CHECK(checked(TOP "[text 1-01/3]\nsay = x\n", "has no message 3: they are 0 to 2") == 1);
    CHECK(checked(TOP "[text 3-15/0]\nsay = x\n", "has no room 3-15") == 1);
    CHECK(checked(TOP "[text 1-01/0]\nsay = Caf\xc3\xa9\n", "plain letters") == 1);
    CHECK(checked(TOP "[voice claire/1/3]\nplay = off\n", "no voice line 1/3 for this player") == 1);
    CHECK(checked(TOP "[text 1-01/0]\nplayer = claire\nsay = x\n", "has no room 1-01") == 1);   /* only Leon's is there */
    CHECK(checked(TOP "[voice both/9/3]\nplay = off\n", "no voice line 9/3") == 1);
    CHECK(checked(TOP "[person kendo]\nlook = re1:barry\n", "kendo can't look like re1:player/barry") == 1);   /* listed, but not there */
}

/* what an earlier run left in the packs' folder */
static void clear_home(void) {
    static const char *const k[] = {"apple/pack.txt", "pear/pack.txt", "berry/inner/pack.txt", "berry/inner", "apple", "pear", "berry", "loose.txt",
                                    "check.txt", "turned_off.txt", ""};
    for (size_t i = 0; i < sizeof k / sizeof *k; i++) {
        char path[128];
        snprintf(path, sizeof path, STORE "/home/re_story/%s", k[i]);
        SDL_RemovePath(path);
    }
}
static int wrote(const char *path, const char *text) { return SDL_SaveFile(path, text, strlen(text)); }
static char *read_back(const char *path) { return SDL_LoadFile(path, NULL); }

/* The folder of packs: what the menu shows of it, one turned off and on again, a check, the lists of names. */
static void test_files(void) {
    PeReSession s = {.game = pe_re_game_named("re2"), .stage = 0, .room = 1};
    char out[400];
    SDL_CreateDirectory(STORE "/home/import");
    pe_re_story_files_load();
    pe_re_story_files_text(out, sizeof out);
    CHECK(!strncmp(out, "None", 4) && !pe_re_story_files_count() && !pe_re_story_files_used());
    pe_re_story_files_about(out, sizeof out), pe_re_story_files_use(1), pe_re_story_files_check();
    CHECK(strstr(s_toast, "nothing"));
    SDL_CreateDirectory(STORE "/home/re_story/apple"), SDL_CreateDirectory(STORE "/home/re_story/berry/inner");
    SDL_CreateDirectory(STORE "/home/re_story/pear");
    CHECK(wrote(STORE "/home/re_story/apple/pack.txt", TOP "name = Apple pie\nauthor = Someone\n[text 1-01/0]\nsay = apple\nname = no\n[text 1-01/2]\nsay = kept\n"));
    CHECK(wrote(STORE "/home/re_story/pear/pack.txt", TOP "[text 1-01/0]\nsay = pear\n"));
    CHECK(wrote(STORE "/home/re_story/berry/inner/pack.txt", TOP) && wrote(STORE "/home/re_story/loose.txt", TOP));
    pe_re_story_files_load();
    CHECK(pe_re_story_files_count() == 3 && !strcmp(pe_re_story_files_name(0), "Apple pie") && !strcmp(pe_re_story_files_name(2), "pear"));
    CHECK(!strcmp(pe_re_story_files_name(3), ""));
    pe_re_story_files_text(out, sizeof out);
    CHECK(!strcmp(out, "3 packs, 2 changes, 4 mistakes"));             /* loose, no file, name inside a change, pear wins */
    *pe_re_story_files_chosen() = 1;
    pe_re_story_files_mistake(out, sizeof out);
    CHECK(strstr(out, "no .txt file"));
    *pe_re_story_files_chosen() = 0;
    pe_re_story_files_about(out, sizeof out);
    CHECK(!strcmp(out, "1 change, 2 mistakes, by Someone"));
    pe_re_story_files_mistake(out, sizeof out);
    CHECK(!strncmp(out, "pack.txt line 7: name isn't a setting", 37));
    CHECK(!pe_re_story_text(&s, 0, out, sizeof out) && !strcmp(out, "pear"));
    *pe_re_story_files_chosen() = 2;                                   /* pear off: apple's own comes through */
    CHECK(pe_re_story_files_used());
    pe_re_story_files_use(0);
    CHECK(!pe_re_story_files_used() && !pe_re_story_text(&s, 0, out, sizeof out) && !strcmp(out, "apple"));
    pe_re_story_files_load();                                          /* and it stays off */
    pe_re_story_files_about(out, sizeof out);
    CHECK(!pe_re_story_files_used() && !strcmp(out, "Off"));
    pe_re_story_files_use(1);
    CHECK(pe_re_story_files_used() && !pe_re_story_text(&s, 0, out, sizeof out) && !strcmp(out, "pear"));
    pe_re_story_files_check();
    char *text = read_back(STORE "/home/re_story/check.txt");
    CHECK(text && strstr(text, "Apple pie (apple): 1 change, ") && strstr(text, "loose.txt: a pack's files go in a folder") && strstr(s_toast, "check.txt"));
    SDL_free(text);
    pe_re_story_files_load();                                          /* its own files aren't taken for packs */
    pe_re_story_files_text(out, sizeof out);
    CHECK(!strcmp(out, "3 packs, 2 changes, 4 mistakes"));
    /* a store beside it: the lists of names, whose lines a pack can use as they are */
    pe_re_story_files_names();
    CHECK(strstr(s_toast, "No list written"));
}

/* The packs that come with the plugin: the host game's own, read first so the player's own win; turned off like the others */
static void test_builtin(void) {
    static const char apple[] = TOP "name = Brought along\n[text 1-01/0]\nsay = built in\n[text 1-01/2]\nsay = only here\n";
    static const char more[] = TOP "[text 1-01/0]\nsay = second file\n";
    static const char other[] = TOP "host = pe2\nname = Another hero\n[text 1-01/0]\nsay = not here\n";
    static const PeReStoryBuiltin packs[] = {{"pe1", "brought", "a.txt", (const unsigned char *)apple, sizeof apple - 1},
                                             {"pe1", "brought", "b.txt", (const unsigned char *)more, sizeof more - 1},
                                             {"pe2", "brought", "a.txt", (const unsigned char *)other, sizeof other - 1},
                                             {"pe2", "theirs", "a.txt", (const unsigned char *)other, sizeof other - 1}};
    PeReSession s = {.game = pe_re_game_named("re2"), .stage = 0, .room = 1};
    char out[400];
    clear_home();
    SDL_CreateDirectory(STORE "/home/import");
    pe_re_story_files_builtin(packs, 4);
    pe_re_story_files_load();                                          /* no host game: none of them */
    CHECK(pe_re_story_files_count() == 0);
    pe_re_story_files_host("pe1");
    pe_re_story_files_load();
    CHECK(pe_re_story_files_count() == 1 && !strcmp(pe_re_story_files_name(0), "Brought along"));
    CHECK(!pe_re_story_text(&s, 0, out, sizeof out) && !strcmp(out, "second file"));   /* its files in their order */
    CHECK(!pe_re_story_text(&s, 2, out, sizeof out) && !strcmp(out, "only here"));
    SDL_CreateDirectory(STORE "/home/re_story/pear");
    SDL_CreateDirectory(STORE "/home/re_story/(built in) brought");
    CHECK(wrote(STORE "/home/re_story/pear/pack.txt", TOP "[text 1-01/0]\nsay = pear\n"));
    CHECK(wrote(STORE "/home/re_story/(built in) brought/pack.txt", TOP "[text 1-01/2]\nsay = taken\n"));
    SDL_CreateDirectory(STORE "/home/re_story/kyle");                 /* a pack of the player's for another host game */
    CHECK(wrote(STORE "/home/re_story/kyle/pack.txt", TOP "host = pe2\nname = Kyle's\n[text 1-01/2]\nsay = Kyle\n"));
    pe_re_story_files_load();
    CHECK(pe_re_story_files_count() == 3 && !strcmp(pe_re_story_files_name(1), "Kyle's") && !strcmp(pe_re_story_files_name(2), "pear"));
    *pe_re_story_files_chosen() = 1;
    pe_re_story_files_about(out, sizeof out);
    CHECK(!strcmp(out, "Made for pe2, not this game, so left out"));
    CHECK(!pe_re_story_text(&s, 0, out, sizeof out) && !strcmp(out, "pear"));          /* the player's own wins */
    CHECK(!pe_re_story_text(&s, 2, out, sizeof out) && !strcmp(out, "only here"));     /* not the made-up one */
    pe_re_story_files_text(out, sizeof out);
    CHECK(!strcmp(out, "3 packs, 2 changes, 3 mistakes"));   /* its two files, pear over it, the made-up folder */
    *pe_re_story_files_chosen() = 0;
    pe_re_story_files_use(0);                                          /* off, and it stays off */
    pe_re_story_files_load();
    char *text = read_back(STORE "/home/re_story/turned_off.txt");
    CHECK(text && strstr(text, "(built in) brought\n") && pe_re_story_text(&s, 2, out, sizeof out));
    SDL_free(text);
    *pe_re_story_files_chosen() = 0;
    CHECK(!pe_re_story_files_used());
    pe_re_story_files_use(1);
    CHECK(pe_re_story_files_used() && !pe_re_story_text(&s, 2, out, sizeof out) && !strcmp(out, "only here"));
    pe_re_story_files_host("pe2");                                     /* another host game: its own, and Kyle's */
    pe_re_story_files_load();
    CHECK(pe_re_story_files_count() == 4 && !strcmp(pe_re_story_files_name(0), "Another hero") && !strcmp(pe_re_story_files_name(1), "Another hero"));
    CHECK(!pe_re_story_text(&s, 2, out, sizeof out) && !strcmp(out, "Kyle"));
    pe_re_story_files_host(NULL);
    pe_re_story_files_builtin(NULL, 0);
    SDL_RemovePath(STORE "/home/re_story/kyle/pack.txt"), SDL_RemovePath(STORE "/home/re_story/kyle");
    SDL_RemovePath(STORE "/home/re_story/(built in) brought/pack.txt"), SDL_RemovePath(STORE "/home/re_story/(built in) brought");
    clear_home();
    pe_re_story_files_load();
}

static void keep(void *user, const char *text) { strncat(user, text, 8000 - strlen(user) - 1); }
static void test_list(const char *store) {
    static char text[8000];
    CHECK(pe_re_story_list(store, "re9", NULL, 0, keep, text) && pe_re_story_list(store, "re3", NULL, 0, keep, text) && !text[0]);
    CHECK(!pe_re_story_list(store, "re2", NULL, 0, keep, text));
    CHECK(strstr(text, "==== room 1-01 ") && strstr(text, "[text 1-01/0]  ; The case is broken.\n") && strstr(text, "[text 1-01/2]  ; (question) Take it?"));
    CHECK(!strstr(text, "[text 1-01/1]") && strstr(text, "look = re2:ada_npc  ; Ada (NPC)\n") && strstr(text, "look = re2:ada  ; Ada\n"));
    text[0] = 0;
    CHECK(!pe_re_story_list(store, "re1", NULL, 0, keep, text) && strstr(text, "look = re1:barry  ; Barry\n"));
}

/* Damaged files: whatever is in one, reading ends and stays inside it (run with the sanitizers in CI). */
static void test_damaged(const char *store) {
    static const char good[] = TOP "[person kendo]\nlook = re1:barry\n[text 1-01/1]\nsay = x\n[voice both/1/3]\nplay = off\n"
                               "[note a]\ntitle = t\npage = p\nline = l\npage = q\n";
    unsigned seed = 7;
    for (int round = 0; round < 3000; round++) {
        char *text = malloc(sizeof good);          /* no NUL after it: it is given by its size */
        const size_t n = (seed = seed * 1103515245u + 12345u) % sizeof good;
        if (!text) return;
        memcpy(text, good, sizeof good);
        for (int k = 0; k < 6 && n; k++) {
            seed = seed * 1103515245u + 12345u;
            text[(seed >> 8) % n] = "[]=/:;\n\0-9\xff "[(seed >> 3) % 12];
        }
        char *exact = malloc(n ? n : 1);
        if (exact) memcpy(exact, text, n), pe_re_story_begin(), pe_re_story_add("d", "d", exact, n, NULL, NULL);
        pe_re_story_end(store, NULL, NULL);
        free(exact), free(text);
    }
}

/* The example in the docs reads without a word of complaint. */
static void test_example(const char *store) {
    size_t size = 0;
    char *text = SDL_LoadFile(PE_RE_STORY_EXAMPLE, &size);
    PeReStoryVoice v;
    CHECK(text);
    if (!text) return;
    fresh();
    CHECK(pe_re_story_add("barry", "pack.txt", text, size, say, NULL) == 10 && !s_problems);
    pe_re_story_end(store, say, NULL);             /* the made-up import has no notes; mod-re-ui-draw tries it on a disc's */
    CHECK(s_problems == 1 && strstr(s_said, "notes aren't imported") && pe_re_story_rules() == 9 && pe_re_story_look("re2:enemy/em48"));
    CHECK(!pe_re_story_voice("re2:voice/1/1/6", 0, &v) && v.mute && v.subtitle[0] && pe_re_story_voice("re2:voice/1/1/2", 0, &v));
    if (s_problems != 1) printf("%s", s_said);
    SDL_free(text);
}

/* Every file of the Aya draft reads without a mistake, its notes too (the made-up import has none to change). */
static SDL_EnumerationResult draft_file(void *user, const char *dir, const char *name) {
    char path[512];
    size_t size = 0, n = strlen(name);
    if (n < 4 || strcmp(name + n - 4, ".txt")) return SDL_ENUM_CONTINUE;
    snprintf(path, sizeof path, "%s%s", dir, name);
    char *text = SDL_LoadFile(path, &size);
    CHECK(text);
    if (text) {
        int before = s_problems;
        CHECK(pe_re_story_add("aya", name, text, size, say, NULL) >= 0 && s_problems == before);
        if (s_problems != before) printf("%s: %s", name, s_said);
        ++*(int *)user;
    }
    SDL_free(text);
    return SDL_ENUM_CONTINUE;
}

static void test_draft(void) {
    int files = 0;
    fresh();
    CHECK(SDL_EnumerateDirectory(PE_RE_STORY_DRAFT, draft_file, &files) && files >= 8);
    CHECK(pe_re_story_pack_rules("aya") > 600);
    pe_re_story_begin();
}

/* Every example in the guide reads without a mistake (the made-up import has no notes). */
static void test_guide(void) {
    char *text = SDL_LoadFile(PE_RE_STORY_GUIDE, NULL);
    int examples = 0;
    CHECK(text);
    static const uint8_t png[24] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n', 0, 0, 0, 13, 'I', 'H', 'D', 'R', 0, 0, 7, 128, 0, 0, 4, 56};
    SDL_CreateDirectory(STORE "/packs/guide");                         /* the picture its example names */
    CHECK(SDL_SaveFile(STORE "/packs/guide/aya_leon_a.png", png, sizeof png));
    pe_re_story_folder(STORE "/packs");
    for (char *at = text; at && (at = strstr(at, "```ini\n")); examples++) {
        char *end = strstr(at += 7, "```");
        CHECK(end);
        if (!end) break;
        fresh();
        CHECK(pe_re_story_add("guide", "guide", at, (size_t)(end - at), say, NULL) == (examples == 5 ? 3 : 1) && !s_problems);
        at = end + 3;
    }
    CHECK(examples == 8);
    pe_re_story_folder(NULL);
    SDL_free(text);
}

static int put(PeReSession *s, int message) {
    s->run.message = message;
    s->said[0] = 0;
    return pe_re_session_tick(s) == PE_RE_SAID;
}

static void test_session(const char *store) {
    static PeReSession s;
    static const char text[] = "The case is broken.\0\0Take it?@01";
    PeImpLogicBuilder *b = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 1);
    pe_imp_logic_add(b, PE_IMP_LOGIC_TEXT, 3, text, sizeof text);
    s.game = pe_re_game_named("re2"), s.room = 1;
    s.logic = pe_imp_logic_finish(b);
    fresh();
    add("a", TOP "[text 1-01/0]\nsay = It is fine.\n[text 1-01/1]\nsay = Not shown\n[text 1-01/2]\nsay = Do you want it?\n");
    pe_re_story_end(store, say, NULL);
    CHECK(put(&s, 0) && !strcmp(s.said, "The case is broken."));      /* nobody asked: the game's own */
    s.retell = pe_re_story_text;
    CHECK(put(&s, 0) && !strcmp(s.said, "It is fine."));
    CHECK(!put(&s, 1) && !s.said[0]);                                  /* blank on the disc: no box to hold up a scene */
    CHECK(put(&s, 2) && !strcmp(s.said, "Do you want it?") && s.question.asks);   /* its answers stay */
    free(s.logic);
}

/* How many frames the scene waits for a line whose voice sounds for `sound` of them. */
static int waits(PeReCaption *c, const char *text, int hold, int sound) {
    int n = 0;
    pe_re_caption_start(c, text, hold);
    while (n < 9999 && pe_re_caption_tick(c, n < sound)) n++;
    return n;
}

static void test_times(const char *store) {
    static const struct { const char *value; int hold; } good[] = {{"read", PE_RE_STORY_READ}, {"4.5", 135}, {"4", 120}, {".5", 15},
                                                                   {"0.01", 1}, {"1.999", 60}, {"120", 3600}, {"120.00", 3600}};
    static const char *const bad[] = {"0", "0.0", "-1", "4,5", "4.5s", "1.2.3", ".", "", "120.01", "121", "99999999999999999999", "Read it"};
    PeReStoryVoice v;
    char text[200];
    for (size_t i = 0; i < sizeof good / sizeof *good; i++) {
        fresh();
        snprintf(text, sizeof text, TOP "[voice leon/1/3]\nplay = off\nsubtitle = x\ntime = %s\n", good[i].value);
        CHECK(add("a", text) == 1 && !s_problems);
        CHECK(!pe_re_story_voice("re2:voice/0/1/3", 0, &v) && v.hold == good[i].hold && v.mute);
    }
    for (size_t i = 0; i < sizeof bad / sizeof *bad; i++) {            /* the line stays, with the voice's own time */
        snprintf(text, sizeof text, TOP "[voice leon/1/3]\nsubtitle = x\ntime = %s\n", bad[i]);
        wrong(text, 1, 1, 5, "seconds like 4.5", store);
        CHECK(!pe_re_story_voice("re2:voice/0/1/3", 0, &v) && !v.hold);
    }
    fresh();                                                           /* a pause alone is a change; none leaves the time alone */
    CHECK(add("a", TOP "[voice leon/1/3]\ntime = 2\n[voice leon/1/4]\nsubtitle = x\n") == 2 && !s_problems);
    CHECK(!pe_re_story_voice("re2:voice/0/1/3", 0, &v) && v.hold == 60 && !v.mute && !v.subtitle[0]);
    CHECK(!pe_re_story_voice("re2:voice/0/1/4", 0, &v) && !v.hold);
    wrong(TOP "[text 1-01/13]\nsay = x\ntime = 2\n", 1, 1, 5, "time isn't a setting", store);
}

static void test_caption(void) {
    PeReCaption c = {0};
    pe_re_caption_start(&c, "Wait!", 0);
    for (int i = 0; i < 300; i++) pe_re_caption_tick(&c, 1);
    CHECK(!strcmp(c.text, "Wait!"));                                   /* as long as the voice */
    pe_re_caption_tick(&c, 0);
    CHECK(!c.text[0]);
    pe_re_caption_start(&c, "Wait!", 0);
    for (int i = 0; i < 20; i++) CHECK(!pe_re_caption_tick(&c, 0));    /* the scene goes on */
    CHECK(c.text[0]);                                                  /* a short voice: time to read */
    CHECK(waits(&c, "Wait!", PE_RE_STORY_READ, 0) == 49 && !c.text[0]);   /* until it is read: 40 + 2 a letter, the last of them free */
    CHECK(waits(&c, "Wait!", PE_RE_STORY_READ, 200) == 200);           /* a longer voice is never cut */
    CHECK(waits(&c, "Wait!", 15, 0) == 14 && !c.text[0]);              /* a time of its own, shorter than reading it takes */
    CHECK(waits(&c, "Wait!", 135, 0) == 134 && !c.text[0]);
    CHECK(waits(&c, "Wait!", 15, 60) == 60);
    CHECK(waits(&c, "", 30, 0) == 29 && waits(&c, "", PE_RE_STORY_READ, 0) == 0);   /* a pause without words */
    pe_re_caption_start(&c, "", 0);
    CHECK(!c.text[0] && !c.left);                                      /* the next line has none */
}

static void test_fit(void) {
    int16_t parent[3] = {-1, 0, 1}, other_parent[3] = {-1, 0, 0};
    int32_t pos[3][3] = {{0, -1910, 0}, {0, -1100, 0}, {0, -100, 0}}, lying[3][3] = {{0, -90, 0}, {600, -90, 0}, {900, -90, 0}};
    int32_t rel[3][3] = {{0, -1910, 0}, {0, 810, 0}, {0, 1000, 0}}, short_rel[3][3] = {{0, -90, 0}, {50, 405, 0}, {0, 400, 60}};
    PeImpFace sole = {.v = {{0, 90, 0}}}, small_sole = {.v = {{0, 45, 0}}};
    PeImpPart feet[3] = {[2] = {.tri = &sole, .tris = 1}}, small_feet[3] = {[2] = {.tri = &small_sole, .tris = 1}};
    PeImpModel person = {.bones = 3, .parent = parent, .pos = pos, .rel = rel, .parts = 3, .part = feet};
    PeImpModel look = {.bones = 3, .parent = parent, .pos = lying, .rel = short_rel, .parts = 3, .part = small_feet};
    char why[100];
    int32_t own = 0, worn = 0;
    pe_re_story_legs(&person, &look, &own, &worn);                     /* kept lying down: still half as long */
    CHECK(own == 1900 && worn == 850);
    CHECK(!pe_re_story_fits(&person, &look, why, sizeof why));
    look.parent = other_parent;
    CHECK(pe_re_story_fits(&person, &look, why, sizeof why) && strstr(why, "joined"));
    look.parent = parent, look.bones = 2;
    CHECK(pe_re_story_fits(&person, &look, why, sizeof why) && strstr(why, "2 bones"));
    int16_t data[2 * 12] = {5, -1800, 7, 100}, *second = data + 12;
    second[1] = -200, second[4] = 33;
    PeImpMove move = {.frames = 2, .data = data};
    PeImpAnimation moves = {.bones = 3, .moves = 1, .move = &move};
    pe_re_story_fit_moves(&moves, own, worn);
    CHECK(data[0] == 5 && data[1] == -805 && data[2] == 7 && data[3] == 100 && second[1] == -89 && second[4] == 33);
    pe_re_story_fit_moves(&moves, 0, 0);
    CHECK(data[1] == -805);
}

int main(void) {
    clear_home();
    const char *store = made_up_store();
    if (!store) return printf("can't write the made-up import\n"), 1;
    test_reading(store);
    test_scenarios(store);
    test_mistakes(store);
    test_times(store);
    test_recordings(store);
    test_endings(store);
    test_two_packs(store);
    test_check();
    test_files();
    test_builtin();
    test_list(store);
    wrong("\xFF\xFE" "f", 0, 1, 1, "UTF-16", store);
    test_damaged(store);
    test_example(store);
    test_guide();
    test_draft();
    test_session(store);
    test_caption();
    test_fit();
    pe_re_story_begin();
    printf("%s\n", s_failed ? "FAILED" : "story packs: passed");
    return s_failed != 0;
}
