/* The message after an update (host-pe1/pe_re_scan_notice.h), on a made-up settings folder. */
#include <stdio.h>
#include <string.h>
#include <SDL3/SDL.h>

#include "pe_re_scan_notice.h"

#define HOME "pe-re-scan-test/"
static int s_failed, s_toasts;
#define CHECK(x) ((x) ? (void)0 : (void)(s_failed++, printf("%s:%d: %s\n", __FILE__, __LINE__, #x)))

int pe_mod_path(char *out, size_t n, const char *file) { return snprintf(out, n, HOME "%s", file) >= (int)n; }
void pe_toast(const char *text) { s_toasts += strstr(text, "Scan again") != NULL; }
void pe_mod_log(const char *mod_id, const char *fmt, ...) { (void)mod_id, (void)fmt; }

static void put(const char *file, const char *text) { CHECK(SDL_SaveFile(file, text, strlen(text))); }
/* The importer's record, at a time of its own: two in one tick of the file clock would look like one */
static void scanned(const char *game) {
    char text[160];
    SDL_Time before = 0;
    SDL_PathInfo info;
    if (SDL_GetPathInfo(HOME "import/store/images.json", &info)) before = info.modify_time;
    snprintf(text, sizeof text, "{\"readers\": \"r\",\n \"images\": {\n  \"/a.cue\": {\"size\": 1, \"mtime\": 2, \"game\": \"%s\"}}}\n", game);
    for (int i = 0; i < 400; i++) {
        put(HOME "import/store/images.json", text);
        if (SDL_GetPathInfo(HOME "import/store/images.json", &info) && info.modify_time != before) return;
        SDL_Delay(10);
    }
    CHECK(!"the file's time never changed");
}
/* A start of the game, then a while in the field: how often it asked */
static int start(void) {
    s_toasts = 0;
    pe_re_scan_notice_start();
    for (int i = 0; i < 500; i++) pe_re_scan_notice_frame(0);
    CHECK(!s_toasts);                                       /* a scene or a menu: not over it */
    for (int i = 0; i < 500; i++) pe_re_scan_notice_frame(1);
    return s_toasts;
}

int main(void) {
    char line[120];
    SDL_CreateDirectory(HOME "mods"), SDL_CreateDirectory(HOME "import/store/re2");
    SDL_RemovePath(HOME "import/re_play_scan.txt"), SDL_RemovePath(HOME "import/store/re2/catalog.json");
    SDL_RemovePath(HOME "import/store/images.json"), SDL_RemovePath(HOME "mods/resident-evil.pemod");

    CHECK(start() == 0);                                    /* nothing installed, nothing read */
    put(HOME "mods/resident-evil.pemod", "one");
    CHECK(start() == 0);                                    /* a new player: no disc yet */
    pe_re_scan_notice_text(line, sizeof line);
    CHECK(strstr(line, "None read"));
    put(HOME "import/store/re2/catalog.json", "{}"), scanned("re2");
    pe_re_scan_notice_published();
    CHECK(start() == 0);                                    /* the first scan was this version's */

    put(HOME "mods/resident-evil.pemod", "two");
    CHECK(start() == 1 && pe_re_scan_notice_needed());      /* an update: once a start */
    CHECK(start() == 1);
    pe_re_scan_notice_text(line, sizeof line);
    CHECK(strstr(line, "Scan again"));
    pe_re_scan_notice_published();                          /* enemies built: no disc was looked at */
    CHECK(pe_re_scan_notice_needed() && start() == 1);
    scanned("");                                            /* the disc's drive was away */
    pe_re_scan_notice_published();
    CHECK(pe_re_scan_notice_needed() && start() == 1);
    scanned("re2");
    pe_re_scan_notice_published();
    CHECK(!pe_re_scan_notice_needed() && start() == 0);

    CHECK(SDL_RemovePath(HOME "import/re_play_scan.txt"));
    CHECK(start() == 1);                                    /* from a version that kept no record */
    if (!s_failed) printf("scan notice: ok\n");
    return s_failed != 0;
}
