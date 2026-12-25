/* re2-pc-texture-names <originals>/model_texture <out.tsv> <file...>
 *
 * The exact names of model textures, from the PC version of Resident Evil 2: some of its textures differ a little
 * from the discs', and packs are named by the PC's. Files: Pl0/emd0/EM0nn.TIM and Pl1/emd1/EM1nn.TIM (enemies and
 * people), Pl?/pld/PLnn.PLD (players), PLnnWnn.PLW beside them (a player holding a weapon) and Common/Door/DOORnn.DO2;
 * Pl?/Rdu/ROOMnnnn.RDT (rooms' objects); others are passed over. Where two files are for one asset the first given
 * names it. Names are in rebirth_name.h. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rebirth_name.h"

static uint32_t u32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static unsigned u16(const uint8_t *p) { return p[0] | (unsigned)p[1] << 8; }

/* The importer's names for players it doesn't call pl<nn> (src/pe_src_re2/pe_src_re2_pld.c). */
static const struct { const char *file, *id; } k_players[] = {
    {"00", "leon"}, {"01", "claire"}, {"08", "leon_tank_top"}, {"09", "claire_flame_jacket"},
    {"0a", "leon_leather_jacket"}, {"0c", "hunk"}, {"0d", "tofu"}, {"0e", "ada"}, {"0f", "sherry"}};

enum { PERSON = 1, PLAYER, WEAPON, DOOR, ROOM };
typedef struct { const uint8_t *pal, *image; unsigned rows, w, h; } Tim;

/* What a file is, or 0, and the assets its texture is for (up to 4). The discs keep the first scenario's enemies in archives 0
 * and 2, the second's in 1 and 3; the plain id is the first scenario's, or the second's where only that has it. */
static int assets_of(const char *path, char id[4][48], int *ids) {
    char base[16] = "";
    const char *p = path + strlen(path);
    while (p > path && p[-1] != '/' && p[-1] != '\\') p--;
    if (strlen(p) >= sizeof base) return 0;
    for (size_t i = 0; p[i]; i++) base[i] = (char)tolower((unsigned char)p[i]);
    if (strlen(base) == 9 && !strncmp(base, "em", 2) && (base[2] == '0' || base[2] == '1') && !strcmp(base + 5, ".tim")) {
        const int second = base[2] == '1';
        snprintf(id[0], 48, "enemy/em%.2s", base + 3);
        snprintf(id[1], 48, "enemy/em%.2s-cdemd%d", base + 3, second);
        snprintf(id[2], 48, "enemy/em%.2s-cdemd%d", base + 3, second + 2);
        *ids = 3;
        return PERSON;
    }
    *ids = 1;
    if (strlen(base) == 8 && !strncmp(base, "pl", 2) && !strcmp(base + 4, ".pld")) {
        snprintf(id[0], 48, "player/pl%.2s", base + 2);
        for (size_t i = 0; i < sizeof k_players / sizeof *k_players; i++)
            if (!strncmp(base + 2, k_players[i].file, 2)) snprintf(id[0], 48, "player/%s", k_players[i].id);
        return PLAYER;
    }
    if (strlen(base) == 11 && !strncmp(base, "pl", 2) && base[4] == 'w' && !strcmp(base + 7, ".plw")) {
        snprintf(id[0], 48, "weapon/%.7s", base);
        return WEAPON;
    }
    if (strlen(base) == 10 && !strncmp(base, "door", 4) && !strcmp(base + 6, ".do2")) {
        snprintf(id[0], 48, "doormodel/%.2s", base + 4);
        return DOOR;
    }
    if (strlen(base) == 12 && !strncmp(base, "room", 4) && isxdigit((unsigned char)base[4]) && !strcmp(base + 8, ".rdt")) {
        snprintf(id[0], 48, "object/%.3s", base + 4);       /* then "-<n>" */
        return ROOM;
    }
    return 0;
}

/* The 8-bit TIM at `at`. 0, or -1. */
static int tim_at(const uint8_t *d, size_t size, size_t at, Tim *t) {
    if (at > size || size - at < 20 || u32(d + at) != 0x10 || u32(d + at + 4) != 9) return -1;
    const size_t clut = u32(d + at + 8);
    t->rows = u16(d + at + 18);
    if (u16(d + at + 16) != 256 || !t->rows || clut != 12 + t->rows * (size_t)512 || size - at < 8 + clut + 12) return -1;
    t->pal = d + at + 20;
    t->image = d + at + 8 + clut + 12;
    t->w = 2 * u16(t->image - 4), t->h = u16(t->image - 2);
    return t->w && t->w <= 1024 && t->h && t->h <= REBIRTH_STRIP_H &&
           (size_t)(d + size - t->image) >= (size_t)t->w * t->h ? 0 : -1;
}

/* A file's one TIM. 0, or -1. */
static int find_tim(const uint8_t *d, size_t size, int what, Tim *t) {
    size_t at = 0;
    if (size < 32) return -1;
    if (what == PLAYER || what == WEAPON) {     /* the last of the four sections its directory lists */
        if (u32(d) > size - 16) return -1;
        at = u32(d + u32(d) + 12);
    } else if (what == DOOR) {                  /* after the sounds, at a 2 KB boundary: where its mesh is, and this */
        if (memcmp(d + 16, "pBAV", 4) || u32(d + 28) > size) return -1;
        const size_t scene = (16 + (size_t)u32(d + 28) + 8 + 2047) & ~(size_t)2047;
        if (scene + 8 > size) return -1;
        at = scene + u32(d + scene + 4);
    }
    return tim_at(d, size, at, t);
}

/* A room's object n: 1, 0 for an empty slot or one the importer doesn't read either, -1 past the last. */
static int object_tim(const uint8_t *d, size_t size, unsigned n, Tim *t) {
    if (size < 96 || n >= d[2]) return -1;
    const size_t at = (size_t)u32(d + 8 + 4 * 10) + 8 * (size_t)n;     /* section 10: where each one's TIM and mesh are */
    if (at + 8 > size) return -1;
    return u32(d + at) && u32(d + at + 4) && !tim_at(d, size, u32(d + at), t);
}

static uint8_t *read_file(const char *path, size_t *length) {
    FILE *f = fopen(path, "rb");
    long size = -1;
    if (f && !fseek(f, 0, SEEK_END)) size = ftell(f);
    uint8_t *d = size > 0 && size < 1L << 24 ? malloc((size_t)size) : NULL;
    const int got = d && !fseek(f, 0, SEEK_SET) && fread(d, 1, (size_t)size, f) == (size_t)size;
    if (f) fclose(f);
    *length = got ? (size_t)size : 0;
    if (got) return d;
    free(d);
    return NULL;
}

/* A file whole, malloc'd, and its TIM. NULL: unreadable, or no TIM. */
static uint8_t *read_tim(const char *path, int what, Tim *t) {
    size_t size;
    uint8_t *d = read_file(path, &size);
    if (d && !find_tim(d, size, what, t)) return d;
    free(d);
    return NULL;
}

static void row_of(const Tim *t, unsigned strip, uint16_t row[256]) {
    for (int i = 0; i < 256; i++) row[i] = (uint16_t)u16(t->pal + 512 * (strip < t->rows ? strip : t->rows - 1) + 2 * i);
}

/* A weapon's picture, in its own colours, goes over the player's second strip. */
enum { HELD_W = 56, HELD_H = 32, HELD_X = 72, HELD_Y = 224 };
static void hold(uint8_t *strip, const Tim *weapon) {
    uint16_t row[256];
    row_of(weapon, 0, row);
    for (unsigned y = 0; y < HELD_H; y++)
        for (unsigned x = 0; x < HELD_W; x++)
            rebirth_pixel_loaded(strip + 4 * ((size_t)(HELD_Y + y) * REBIRTH_STRIP_W + HELD_X + x), row[weapon->image[y * HELD_W + x]]);
}

/* The originals say which strips there are: an archive may lack an enemy, and a weapon can be kept without its
 * player, with the one strip it uses, his second: as "<id>/held", or in older imports as the ID itself. */
static int is_there(const char *originals, const char *id, unsigned strip) {
    char path[1200];
    if ((unsigned)snprintf(path, sizeof path, "%s/%s/strip-%u.ppm", originals, id, strip) >= sizeof path) return 0;
    FILE *f = fopen(path, "rb");
    if (f) fclose(f);
    return f != NULL;
}

static struct { char (*key)[64]; size_t n, room; } s_given;

/* A line for a strip, if there is such a strip and no file before gave it a name. 0, or -1: out of memory. */
static int give(FILE *out, const char *originals, const char *id, unsigned strip, uint32_t name) {
    char key[64];
    if (!is_there(originals, id, strip)) return 0;
    snprintf(key, sizeof key, "%s/strip-%u", id, strip);
    for (size_t i = 0; i < s_given.n; i++) if (!strcmp(s_given.key[i], key)) return 0;
    if (s_given.n == s_given.room) {
        const size_t room = s_given.room ? 2 * s_given.room : 1024;
        void *more = realloc(s_given.key, room * sizeof *s_given.key);
        if (!more) return -1;
        s_given.key = more, s_given.room = room;
    }
    memcpy(s_given.key[s_given.n++], key, sizeof key);
    fprintf(out, "model_texture\t%s\t%08X\n", key, name);
    return 0;
}

static int name_strips(FILE *out, const char *originals, char id[4][48], int ids, const Tim *t, const Tim *held, int loaded) {
    static uint8_t strip[REBIRTH_STRIP_BYTES];
    const int alone = held && !is_there(originals, id[0], 1);
    for (unsigned s = 0; s * REBIRTH_STRIP_W < t->w; s++) {
        uint16_t row[256];
        if (alone && s != 1) continue;
        row_of(t, s, row);
        rebirth_strip(strip, t->image, t->w, t->h, s, row, loaded);
        if (held && s == 1) hold(strip, held);
        const uint32_t name = rebirth_crc(0, strip, sizeof strip);
        for (int i = 0; i < ids; i++) {
            char by_itself[56];                 /* today's imports keep both: the player holding it, and it alone */
            if (give(out, originals, id[i], alone ? 0 : s, name)) return -1;
            snprintf(by_itself, sizeof by_itself, "%s/held", id[i]);
            if (held && s == 1 && give(out, originals, by_itself, 0, name)) return -1;
        }
    }
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 4) return fprintf(stderr, "usage: re2-pc-texture-names <originals>/model_texture <out.tsv> <file...>\n"), 2;
    FILE *out = fopen(argv[2], "w");
    if (!out) return fprintf(stderr, "can't write %s\n", argv[2]), 1;
    fprintf(out, "# kind\tkey\tthe pack's file name\n");
    int done = 0, bad = 0;
    for (int a = 3; a < argc; a++) {
        char id[4][48];
        int ids = 0;
        const int what = assets_of(argv[a], id, &ids);
        if (!what) continue;
        Tim t, held = {0};
        if (what == ROOM) {
            size_t size;
            uint8_t *d = read_file(argv[a], &size);
            int is, lost = 0;
            const int read = d != NULL;
            for (unsigned n = 0; d && !lost && (is = object_tim(d, size, n, &t)) >= 0; n++) {
                char object[4][48];
                snprintf(object[0], 48, "%.40s-%u", id[0], n);
                if (is) lost = name_strips(out, argv[1], object, 1, &t, NULL, 1);
            }
            free(d);
            if (lost) return fprintf(stderr, "out of memory\n"), 1;
            if (read) done++;
            else fprintf(stderr, "%s: can't be read\n", argv[a]), bad++;
            continue;
        }
        uint8_t *d = read_tim(argv[a], what, &t), *body = NULL;
        if (d && what == WEAPON) {              /* "PL00W02.PLW" is held by "PL00.PLD" */
            char *path = malloc(strlen(argv[a]) + 1);
            held = t;
            if (path && held.w == HELD_W && held.h == HELD_H) {
                const size_t n = strlen(argv[a]);
                memcpy(path, argv[a], n - 7);
                memcpy(path + n - 7, argv[a] + n - 4, 5);
                path[n - 4] = argv[a][n - 1] == 'w' ? 'd' : 'D';
                body = read_tim(path, PLAYER, &t);
            }
            free(path);
        }
        if (!d || (what == WEAPON && !body)) {
            fprintf(stderr, "%s: no texture found in it\n", argv[a]);
            bad++;
        } else {
            if (name_strips(out, argv[1], id, ids, &t, what == WEAPON ? &held : NULL, what == DOOR))
                return fprintf(stderr, "out of memory\n"), 1;
            done++;
        }
        free(d), free(body);
    }
    if (fclose(out)) return fprintf(stderr, "can't write %s\n", argv[2]), 1;
    free(s_given.key);
    printf("%d files read, %d not readable, %d strips named\n", done, bad, (int)s_given.n);
    return done ? 0 : 1;
}
