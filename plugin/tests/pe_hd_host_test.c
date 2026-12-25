/* The host's side of HD packs (host-pe1/pe_hd_host.c): real folders and pictures, missing and damaged ones, the
 * switch. PE_TEST_HD_PACKS=<folder of packs>: every file those packs name must be there. */
#include <SDL3/SDL.h>
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_hd_host.h"

#define HOME "pe-hd-host-test"
static int s_said;
int pe_mod_path(char *out, size_t n, const char *file) { return snprintf(out, n, HOME "/%s", file) >= (int)n; }
void pe_mod_log(const char *mod_id, const char *fmt, ...) {
    (void)mod_id;
    s_said++;
    va_list ap;
    va_start(ap, fmt);
    vprintf(fmt, ap), putchar('\n');
    va_end(ap);
}

static void put(const char *folder, const char *name, const void *data, size_t size) {
    char path[256];
    snprintf(path, sizeof path, HOME "/hd-packs/%s", folder);
    assert(SDL_CreateDirectory(path));
    snprintf(path, sizeof path, HOME "/hd-packs/%s/%s", folder, name);
    assert(SDL_SaveFile(path, data, size));
}
static int got(const char *key) {
    PeImage im;
    const int is = pe_hd_host_picture("re2", PE_HD_BACKGROUND, key, &im);
    assert(is == (im.rgba != NULL));
    free(im.rgba);
    return is;
}
static int fake_webp(const uint8_t *data, size_t size, PeImage *out) {
    if (size != 4 || memcmp(data, "good", 4)) return -1;
    out->w = out->h = 1;
    return (out->rgba = calloc(1, 4)) ? 0 : -1;
}

static void a_players_own(void) {
    const char *dir = SDL_getenv("PE_TEST_HD_PACKS");
    if (!dir) return;
    assert(pe_hd_host_open() > 0);
    for (int i = 0; i < pe_hd_pack_count(); i++) {
        const PeHdPackInfo *p = pe_hd_pack_at(i);
        char path[PE_HD_PATH_MAX + 64], line[1400];
        if (!p->entries || strcmp(p->layout, "map")) continue;
        snprintf(path, sizeof path, "%s/%s", p->root, p->map);
        FILE *f = fopen(path, "r");
        assert(f);
        unsigned there = 0;
        while (fgets(line, sizeof line, f)) {
            char *key = strchr(line, '\t'), *file = key ? strchr(key + 1, '\t') : NULL;
            PeHdHit hit;
            SDL_PathInfo info;
            if (line[0] == '#' || !file) continue;
            *key++ = 0, *file++ = 0;
            file[strcspn(file, "\t\r\n")] = 0;
            assert(pe_hd_find(p->games[0], (PeHdKind)pe_hd_kind_from_name(line), key, &hit));
            assert(strstr(hit.path, file) && SDL_GetPathInfo(hit.path, &info) && info.type == SDL_PATHTYPE_FILE);
            there++;
        }
        fclose(f);
        assert(there == p->entries);
        printf("%s: all %u files are there, in %s\n", p->name, there, p->base);
    }
}

int main(void) {
    SDL_setenv_unsafe("PE_HD_PACKS", SDL_getenv("PE_TEST_HD_PACKS") ? SDL_getenv("PE_TEST_HD_PACKS") : "", 1);
    a_players_own();
    SDL_setenv_unsafe("PE_HD_PACKS", "", 1);

    static const char pack[] = "{\"format\":1,\"id\":\"mine\",\"name\":\"Mine\",\"version\":\"1.0\",\"games\":[\"re2\"],\"layout\":\"map\"}";
    static const char map[] = "background\ta\tpics/a.png\nbackground\tb\tpics/b.png\nbackground\tc\tpics/c.webp\n"
                              "background\td\tpics/d.bmp\nbackground\te\tpics/e.webp\n";
    char text[200];
    SDL_CreateDirectory(HOME);
    pe_hd_host_open();
    assert(!got("a"));
    put("mine", "hd-pack.json", pack, sizeof pack - 1);
    put("mine", "map.tsv", map, sizeof map - 1);
    put("download/pics", "b.png", "not a picture", 13);
    put("download/pics", "c.webp", "good", 4);
    put("download/pics", "e.webp", "bad!", 4);
    SDL_Surface *s = SDL_CreateSurface(8, 4, SDL_PIXELFORMAT_RGBA32);
    assert(s && SDL_FillSurfaceRect(s, NULL, SDL_MapSurfaceRGBA(s, 10, 20, 30, 255)));
    assert(SDL_SavePNG(s, HOME "/hd-packs/download/pics/a.png"));
    SDL_DestroySurface(s);

    assert(pe_hd_host_open() == 1);
    pe_hd_host_text(text, sizeof text);
    assert(!strcmp(text, "Mine 1.0: 5 pictures"));
    PeImage im;
    assert(pe_hd_host_picture("re2", PE_HD_BACKGROUND, "a", &im) == 1 && im.w == 8 && im.h == 4);
    assert(im.rgba[0] == 10 && im.rgba[1] == 20 && im.rgba[2] == 30 && im.rgba[3] == 255);
    free(im.rgba);
    assert(!pe_hd_host_picture("re3", PE_HD_BACKGROUND, "a", &im) && !pe_hd_host_picture("re2", PE_HD_TEXTURE, "a", &im));

    /* damaged, missing, and of a sort the game can't read: the original, said once each */
    s_said = 0;
    for (int i = 0; i < 3; i++) assert(!got("b") && !got("d") && !got("c"));
    assert(s_said == 3);
    pe_hd_host_set_webp(fake_webp);
    assert(!got("c"));                                          /* not tried again... */
    pe_hd_host_open();
    assert(got("c") && !got("e") && !got("b"));                 /* ...until the packs are looked for again */

    pe_hd_host_set_on(0);
    assert(!pe_hd_host_on() && !got("a"));
    pe_hd_host_set_on(1);
    assert(got("a"));

    /* per-pack enable/disable persists across pe_hd_host_open(), plus label/about formatting */
    char label[128], about[160];
    pe_hd_host_pack_label(0, label, sizeof label);
    pe_hd_host_pack_about(0, about, sizeof about);
    assert(strstr(label, "Mine") && strstr(label, "[re2]"));
    assert(strstr(about, "5 pictures") && strstr(about, "re2") && strstr(about, "(On)"));
    assert(pe_hd_host_pack_enabled(0) == 1);
    assert(pe_hd_host_set_pack_enabled("mine", 0) == 0);
    assert(pe_hd_host_pack_enabled(0) == 0 && !got("a"));
    pe_hd_host_open();
    assert(pe_hd_host_pack_enabled(0) == 0 && !got("a"));      /* still disabled after reload */
    assert(pe_hd_host_set_pack_enabled("mine", 1) == 0);
    assert(pe_hd_host_pack_enabled(0) == 1 && got("a"));

    /* saved extra root folder (roots.txt) */
    assert(pe_hd_host_add_root(HOME "/hd-packs") == 1);
    assert(pe_hd_host_clear_roots() == 1);

    /* multi-game discovery, per-game filtering, and persistent per-game toggle (re1 + re2) */
    static const char pack_re1[] = "{\"format\":1,\"id\":\"re1hd\",\"name\":\"RE1 HD\",\"version\":\"1.0\",\"games\":[\"re1\"],\"layout\":\"folders\"}";
    put("re1hd", "hd-pack.json", pack_re1, sizeof pack_re1 - 1);
    put("re1hd/background", "r1.png", "", 0);
    SDL_Surface *s2 = SDL_CreateSurface(4, 4, SDL_PIXELFORMAT_RGBA32);
    assert(s2 && SDL_SavePNG(s2, HOME "/hd-packs/re1hd/background/r1.png"));
    SDL_DestroySurface(s2);
    assert(pe_hd_host_open() == 2);
    assert(pe_hd_host_game_count() == 2);
    assert(!strcmp(pe_hd_host_game_id(0), "re1") && !strcmp(pe_hd_host_game_id(1), "re2"));
    assert(pe_hd_host_game_pack_count("re1") == 1 && pe_hd_host_game_pack_count("re2") == 1);
    assert(pe_hd_host_game_pack_count(NULL) == 2);
    /* disabling re2 leaves re1 HD active and persists across reload */
    assert(pe_hd_host_set_game_enabled("re2", 0) == 0);
    assert(!pe_hd_host_game_enabled("re2") && pe_hd_host_game_enabled("re1"));
    assert(!got("a"));
    assert(pe_hd_host_picture("re1", PE_HD_BACKGROUND, "r1", &im) == 1);
    free(im.rgba);
    pe_hd_host_open();
    assert(!pe_hd_host_game_enabled("re2") && !got("a"));
    assert(pe_hd_host_set_game_enabled("re2", 1) == 0 && got("a"));

    for (const char *const *f = (const char *const[]){"disabled-games.txt", "disabled.txt", "roots.txt",
             "re1hd/background/r1.png", "re1hd/background", "re1hd/hd-pack.json", "re1hd",
             "download/pics/a.png", "download/pics/b.png", "download/pics/c.webp",
             "download/pics/e.webp", "download/pics", "download", "mine/hd-pack.json", "mine/map.tsv", "mine", "", NULL}; *f; f++) {
        char path[256];
        snprintf(path, sizeof path, HOME "/hd-packs/%s", *f);
        path[strlen(path) - !**f] = 0;
        assert(SDL_RemovePath(path));
    }
    SDL_RemovePath(HOME);
    pe_hd_close();
    puts("pe_hd_host: ok");
    return 0;
}
