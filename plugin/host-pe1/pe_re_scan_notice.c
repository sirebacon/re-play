/* Asks for a new scan after an update (see the header). */
#include "pe_re_scan_notice.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <SDL3/SDL.h>

#include "pe_mod_api.h"
#include "pe_re_session.h"

#define READERS "mods/resident-evil.pemod"
#define SCANNED "import/re_play_scan.txt"
#define IMAGES  "import/store/images.json"      /* the importer writes it at the end of every scan, and only then */
enum { SETTLE = 120 };                          /* free field frames first: the start's own messages are over */

static char s_readers[24];                      /* the reader file now; empty: none there */
static SDL_Time s_images;                       /* when the last scan known here ended; 0: none */
static int s_needed, s_wait;

static int beside(char *out, size_t size, const char *file) { return !pe_mod_path(out, size, file); }

static void readers_now(char *out, size_t size) {
    char path[1200];
    size_t n = 0;
    out[0] = 0;
    uint8_t *data = beside(path, sizeof path, READERS) ? SDL_LoadFile(path, &n) : NULL;
    if (!data) return;
    uint64_t h = 0xcbf29ce484222325ull;                                  /* FNV-1a 64 */
    for (size_t i = 0; i < n; i++) h = (h ^ data[i]) * 0x100000001b3ull;
    SDL_free(data);
    snprintf(out, size, "%016llx", (unsigned long long)h);
}

static SDL_Time images_time(void) {
    char path[1200];
    SDL_PathInfo info;
    return beside(path, sizeof path, IMAGES) && SDL_GetPathInfo(path, &info) ? info.modify_time : 0;
}

/* A disc of a game played here is in the store: without one there is nothing to read again. */
static int has_game(void) {
    for (int i = 0; i < PE_RE_GAMES; i++) {
        const PeReGame *g = pe_re_game(i);
        char file[64], path[1200];
        if (!g || !g->playable) continue;
        snprintf(file, sizeof file, "import/store/%s/catalog.json", g->game);
        if (beside(path, sizeof path, file) && SDL_GetPathInfo(path, NULL)) return 1;
    }
    return 0;
}

/* The last scan found a disc of such a game: the importer lists each image with its game. One whose drive
 * was away isn't listed, and its game's files are still the older version's. */
static int scan_found_game(void) {
    char path[1200];
    char *text = beside(path, sizeof path, IMAGES) ? SDL_LoadFile(path, NULL) : NULL;
    int found = 0;
    for (int i = 0; text && i < PE_RE_GAMES && !found; i++) {
        const PeReGame *g = pe_re_game(i);
        char entry[40];
        if (!g || !g->playable) continue;
        snprintf(entry, sizeof entry, "\"game\": \"%s\"", g->game);
        found = strstr(text, entry) != NULL;
    }
    SDL_free(text);
    return found;
}

void pe_re_scan_notice_start(void) {
    char path[1200];
    char *last = beside(path, sizeof path, SCANNED) ? SDL_LoadFile(path, NULL) : NULL;
    readers_now(s_readers, sizeof s_readers);
    s_images = images_time();
    s_wait = SETTLE;
    /* no record: the scan was made by a version that kept none, so an older one */
    s_needed = s_readers[0] && has_game() && !(last && !strncmp(last, s_readers, strlen(s_readers)));
    SDL_free(last);
    if (s_needed) pe_mod_log("pe_re_play", "discs: last read by another version of the readers; a new scan is needed");
}

void pe_re_scan_notice_published(void) {
    const SDL_Time now = images_time();
    if (now == s_images) return;                /* enemies built, no disc looked at */
    s_images = now;
    if (!s_readers[0] || !scan_found_game()) return;
    char path[1200], line[32];
    snprintf(line, sizeof line, "%s\n", s_readers);
    if (!beside(path, sizeof path, SCANNED) || !SDL_SaveFile(path, line, strlen(line)))
        pe_mod_log("pe_re_play", "discs: couldn't write " SCANNED "; the next start asks for a scan again");
    s_needed = 0;
}

int pe_re_scan_notice_needed(void) { return s_needed; }

void pe_re_scan_notice_frame(int free) {
    if (!s_needed || !s_wait || !free || --s_wait) return;
    pe_toast("RE-Play was updated. Press F1, open Import and choose Scan again.");
}

void pe_re_scan_notice_text(char *out, unsigned size) {
    snprintf(out, size, "%s", s_needed ? "RE-Play was updated: open Import and choose Scan again."
                              : has_game() ? "Read by this version." : "None read yet: open Import.");
}
