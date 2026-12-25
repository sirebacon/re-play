/* See pe_hd_host.h. */
#include "pe_hd_host.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_mod_api.h"

#define PE_HD_SIDE_MAX 8192

typedef struct ListCtx {
    void (*each)(void *ctx, const char *name, int is_dir);
    void *ctx;
    const char *dir;
} ListCtx;

static SDL_EnumerationResult list_one(void *user, const char *dirname, const char *fname) {
    ListCtx *l = user;
    char path[PE_HD_PATH_MAX];
    int w = snprintf(path, sizeof path, "%s%s", dirname, fname);
    SDL_PathInfo info;
    if (w > 0 && (size_t)w < sizeof path && SDL_GetPathInfo(path, &info) &&
        (info.type == SDL_PATHTYPE_DIRECTORY || info.type == SDL_PATHTYPE_FILE))
        l->each(l->ctx, fname, info.type == SDL_PATHTYPE_DIRECTORY);
    return SDL_ENUM_CONTINUE;
}

static int fs_list(void *user, const char *dir, void (*each)(void *, const char *, int), void *ctx) {
    (void)user;
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(dir, &info) || info.type != SDL_PATHTYPE_DIRECTORY) return -1;
    ListCtx l = {each, ctx, dir};
    return SDL_EnumerateDirectory(dir, list_one, &l) ? 0 : -1;
}

static char *fs_read(void *user, const char *path, size_t max, size_t *len) {
    (void)user;
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(path, &info) || info.type != SDL_PATHTYPE_FILE || info.size > max) return NULL;
    size_t n = 0;
    char *data = SDL_LoadFile(path, &n);
    if (!data) return NULL;
    if (n > max) {
        SDL_free(data);
        return NULL;
    }
    /* SDL_LoadFile NUL-terminates; hand back malloc'd memory, as PeHdFs says */
    char *copy = malloc(n + 1);
    if (copy) memcpy(copy, data, n), copy[n] = 0;
    SDL_free(data);
    if (copy && len) *len = n;
    return copy;
}

static long long fs_size(void *user, const char *path) {
    (void)user;
    SDL_PathInfo info;
    return SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE ? (long long)info.size : -1;
}

static const PeHdFs s_fs = {NULL, fs_list, fs_read, fs_size};

static int s_off;
static PeHdDecode s_webp;

/* Dynamically discovered game IDs across all installed packs, plus per-game disabled list. */
enum { GAMES_MAX = 64 };
static char s_games[GAMES_MAX][32];
static int s_game_count;
static char s_disabled_games[GAMES_MAX][32];
static int s_disabled_game_count;

/* Files that didn't load, by a hash of their path: not read again, and said once. */
#define BAD_MAX 256
static uint64_t s_bad[BAD_MAX];
static int s_bad_count;

static uint64_t path_hash(const char *path) {
    uint64_t h = 14695981039346656037u;
    for (; *path; path++) h = (h ^ (uint8_t)*path) * 1099511628211u;
    return h;
}

static void normalize_slashes(char *s) {
    for (; *s; s++)
        if (*s == '\\') *s = '/';
}

static void trim_trailing_slash(char *s) {
    size_t n = strlen(s);
    while (n > 1 && s[n - 1] == '/') s[--n] = 0;
}

/* Load saved extra root folders from hd-packs/roots.txt into `store`/`roots`. */
static void load_saved_roots(char store[][PE_HD_PATH_MAX], const char **roots, int *count, int max) {
    char file[PE_HD_PATH_MAX];
    if (pe_mod_path(file, sizeof file, "hd-packs/roots.txt") != 0) return;
    size_t len = 0;
    char *data = SDL_LoadFile(file, &len);
    if (!data) return;
    char *p = data;
    while (*p && *count < max) {
        char *end = p;
        while (*end && *end != '\r' && *end != '\n') end++;
        const size_t n = (size_t)(end - p);
        if (n > 0 && n < PE_HD_PATH_MAX) {
            memcpy(store[*count], p, n);
            store[*count][n] = 0;
            normalize_slashes(store[*count]);
            trim_trailing_slash(store[*count]);
            int dup = 0;
            for (int i = 0; i < *count; i++)
                if (!strcmp(roots[i], store[*count])) { dup = 1; break; }
            if (!dup) roots[(*count)++] = store[*count];
        }
        p = *end ? end + 1 : end;
    }
    SDL_free(data);
}

/* Re-apply per-pack disabled IDs saved in hd-packs/disabled.txt after pe_hd_open(). */
static void apply_saved_disabled(void) {
    char file[PE_HD_PATH_MAX];
    if (pe_mod_path(file, sizeof file, "hd-packs/disabled.txt") != 0) return;
    size_t len = 0;
    char *data = SDL_LoadFile(file, &len);
    if (!data) return;
    char *p = data;
    while (*p) {
        char *end = p;
        while (*end && *end != '\r' && *end != '\n') end++;
        const size_t n = (size_t)(end - p);
        if (n > 0 && n < 64) {
            char id[64];
            memcpy(id, p, n);
            id[n] = 0;
            pe_hd_set_pack_enabled(id, 0);
        }
        p = *end ? end + 1 : end;
    }
    SDL_free(data);
}

static void save_disabled(void) {
    char dir[PE_HD_PATH_MAX], file[PE_HD_PATH_MAX];
    if (pe_mod_path(dir, sizeof dir, "hd-packs") != 0 || pe_mod_path(file, sizeof file, "hd-packs/disabled.txt") != 0)
        return;
    SDL_CreateDirectory(dir);
    char buf[PE_HD_PACKS_MAX * 66];
    size_t used = 0;
    for (int i = 0; i < pe_hd_pack_count(); i++) {
        const PeHdPackInfo *p = pe_hd_pack_at(i);
        if (!p || p->enabled || !p->id[0]) continue;
        const int n = snprintf(buf + used, sizeof buf - used, "%s\n", p->id);
        if (n > 0 && used + (size_t)n < sizeof buf) used += (size_t)n;
    }
    SDL_SaveFile(file, buf, used);
}

static void rebuild_games(void) {
    s_game_count = 0;
    for (int i = 0; i < pe_hd_pack_count(); i++) {
        const PeHdPackInfo *p = pe_hd_pack_at(i);
        for (int g = 0; p && g < p->game_count; g++) {
            if (!p->games[g][0]) continue;
            int dup = 0;
            for (int k = 0; k < s_game_count; k++)
                if (!SDL_strcasecmp(s_games[k], p->games[g])) { dup = 1; break; }
            if (!dup && s_game_count < GAMES_MAX)
                snprintf(s_games[s_game_count++], sizeof s_games[0], "%s", p->games[g]);
        }
    }
    /* Stable alphabetical sort so the Game selector order never jumps between scans. */
    for (int i = 0; i < s_game_count; i++)
        for (int j = i + 1; j < s_game_count; j++)
            if (SDL_strcasecmp(s_games[i], s_games[j]) > 0) {
                char tmp[32];
                memcpy(tmp, s_games[i], sizeof tmp);
                memcpy(s_games[i], s_games[j], sizeof s_games[i]);
                memcpy(s_games[j], tmp, sizeof s_games[j]);
            }
}

static void load_disabled_games(void) {
    s_disabled_game_count = 0;
    char file[PE_HD_PATH_MAX];
    if (pe_mod_path(file, sizeof file, "hd-packs/disabled-games.txt") != 0) return;
    size_t len = 0;
    char *data = SDL_LoadFile(file, &len);
    if (!data) return;
    char *p = data;
    while (*p && s_disabled_game_count < GAMES_MAX) {
        char *end = p;
        while (*end && *end != '\r' && *end != '\n') end++;
        const size_t n = (size_t)(end - p);
        if (n > 0 && n < sizeof s_disabled_games[0]) {
            char id[32];
            memcpy(id, p, n);
            id[n] = 0;
            int dup = 0;
            for (int k = 0; k < s_disabled_game_count; k++)
                if (!SDL_strcasecmp(s_disabled_games[k], id)) { dup = 1; break; }
            if (!dup) memcpy(s_disabled_games[s_disabled_game_count++], id, sizeof id);
        }
        p = *end ? end + 1 : end;
    }
    SDL_free(data);
}

static void save_disabled_games(void) {
    char dir[PE_HD_PATH_MAX], file[PE_HD_PATH_MAX];
    if (pe_mod_path(dir, sizeof dir, "hd-packs") != 0 ||
        pe_mod_path(file, sizeof file, "hd-packs/disabled-games.txt") != 0)
        return;
    SDL_CreateDirectory(dir);
    char buf[GAMES_MAX * 34];
    size_t used = 0;
    for (int i = 0; i < s_disabled_game_count; i++) {
        const int n = snprintf(buf + used, sizeof buf - used, "%s\n", s_disabled_games[i]);
        if (n > 0 && used + (size_t)n < sizeof buf) used += (size_t)n;
    }
    SDL_SaveFile(file, buf, used);
}

int pe_hd_host_open(void) {
    enum { ROOTS = 32 };
    static char store[ROOTS][PE_HD_PATH_MAX];
    const char *roots[ROOTS];
    int count = 0;
    const char *env = SDL_getenv("PE_HD_PACKS");
    if (env && *env) {
        const char *p = env;
        while (*p && count < ROOTS - 1) {
            size_t n = 0;
#ifdef _WIN32
            while (p[n] && p[n] != ';') n++;
#else
            while (p[n] && p[n] != ';' && p[n] != ':') n++;
#endif
            if (n && n < PE_HD_PATH_MAX) {
                memcpy(store[count], p, n);
                store[count][n] = 0;
                normalize_slashes(store[count]);
                trim_trailing_slash(store[count]);
                roots[count] = store[count];
                count++;
            }
            p += n;
            if (*p) p++;
        }
    }
    load_saved_roots(store, roots, &count, ROOTS - 1);
    if (count < ROOTS && pe_mod_path(store[count], sizeof store[count], "hd-packs") == 0) {
        normalize_slashes(store[count]);
        trim_trailing_slash(store[count]);
        int dup = 0;
        for (int i = 0; i < count; i++)
            if (!strcmp(roots[i], store[count])) { dup = 1; break; }
        if (!dup) roots[count++] = store[count];
    }
    int serving = pe_hd_open(&s_fs, roots, count);
    apply_saved_disabled();
    rebuild_games();
    load_disabled_games();
    s_bad_count = 0;
    for (int i = 0; i < pe_hd_pack_count(); i++) {
        const PeHdPackInfo *p = pe_hd_pack_at(i);
        if (p->problem[0])
            pe_mod_log("pe_re_play", "hd packs: %s (%s): left out: %s", p->id, p->root, p->problem);
        else
            pe_mod_log("pe_re_play", "hd packs: %s \"%s\" %s, priority %d, %u files, for %s%s, in %s", p->id, p->name,
                       p->version, p->priority, p->entries, p->games[0], p->game_count > 1 ? " and others" : "", p->base);
    }
    for (int i = 0; i < pe_hd_problem_count(); i++) pe_mod_log("pe_re_play", "hd packs: %s", pe_hd_problem_at(i));
    return serving;
}

static int from_surface(SDL_Surface *s, PeImage *out, char *why, size_t n) {
    if (!s) {
        snprintf(why, n, "%s", SDL_GetError());
        return -1;
    }
    if (s->w <= 0 || s->h <= 0 || s->w > PE_HD_SIDE_MAX || s->h > PE_HD_SIDE_MAX) {
        snprintf(why, n, "picture is %dx%d", s->w, s->h);
        SDL_DestroySurface(s);
        return -1;
    }
    SDL_Surface *rgba = SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(s);
    if (!rgba) {
        snprintf(why, n, "%s", SDL_GetError());
        return -1;
    }
    out->w = rgba->w, out->h = rgba->h;
    out->rgba = malloc((size_t)out->w * (size_t)out->h * 4);
    if (out->rgba)
        for (int y = 0; y < out->h; y++)
            memcpy(out->rgba + (size_t)y * out->w * 4, (uint8_t *)rgba->pixels + (size_t)y * rgba->pitch,
                   (size_t)out->w * 4);
    SDL_DestroySurface(rgba);
    if (!out->rgba) {
        snprintf(why, n, "out of memory");
        return -1;
    }
    return 0;
}

static int ends_with(const char *s, const char *end) {
    size_t a = strlen(s), b = strlen(end);
    return a >= b && !SDL_strcasecmp(s + a - b, end);
}

static int load(const char *path, PeImage *out, char *why, size_t n) {
    memset(out, 0, sizeof *out);
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(path, &info) || info.type != SDL_PATHTYPE_FILE) {
        snprintf(why, n, "it isn't there");
        return -1;
    }
    if (ends_with(path, ".png")) return from_surface(SDL_LoadPNG(path), out, why, n);
    if (ends_with(path, ".bmp")) return from_surface(SDL_LoadBMP(path), out, why, n);
    if (!ends_with(path, ".webp") || !s_webp) {
        snprintf(why, n, "%s", ends_with(path, ".webp") ? "this version of the game reads no WebP pictures for mods"
                                                       : "not a PNG, BMP or WebP picture");
        return -1;
    }
    size_t len = 0;
    uint8_t *data = SDL_LoadFile(path, &len);
    const int bad = !data || s_webp(data, len, out) || !out->rgba || out->w <= 0 || out->h <= 0 || out->w > PE_HD_SIDE_MAX ||
                    out->h > PE_HD_SIDE_MAX;
    SDL_free(data);
    if (!bad) return 0;
    free(out->rgba);
    memset(out, 0, sizeof *out);
    snprintf(why, n, "not a readable WebP picture");
    return -1;
}

int pe_hd_host_file(const char *path, PeImage *out, char *why, size_t n) { return load(path, out, why, n); }
void pe_hd_host_set_webp(PeHdDecode decode) { s_webp = decode; }
void pe_hd_host_set_on(int on) { s_off = !on; }
int pe_hd_host_on(void) { return !s_off; }

int pe_hd_host_picture(const char *game, PeHdKind kind, const char *key, PeImage *out) {
    PeHdHit hit;
    memset(out, 0, sizeof *out);
    if (s_off || !pe_hd_host_game_enabled(game) || !pe_hd_find(game, kind, key, &hit)) return 0;
    const uint64_t name = path_hash(hit.path);
    for (int i = 0; i < s_bad_count; i++) if (s_bad[i] == name) return 0;
    char why[160] = "";
    if (!load(hit.path, out, why, sizeof why)) return 1;
    if (s_bad_count < BAD_MAX) {
        s_bad[s_bad_count++] = name;
        pe_mod_log("pe_re_play", "hd packs: %s %s: %s: %s; the original shows", game, key, hit.path, why);
    }
    return 0;
}

void pe_hd_host_text(char *out, size_t n) {
    const PeHdPackInfo *first = NULL, *left_out = NULL;
    int more = 0;
    for (int i = 0; i < pe_hd_pack_count(); i++) {
        const PeHdPackInfo *p = pe_hd_pack_at(i);
        if (!p->entries) left_out = left_out ? left_out : p;
        else if (first) more++;
        else first = p;
    }
    if (first && more) snprintf(out, n, "%s and %d more", first->name, more);
    else if (first) snprintf(out, n, "%s%s%s: %u pictures", first->name, first->version[0] ? " " : "", first->version, first->entries);
    else if (left_out) snprintf(out, n, "%s: %s", left_out->name[0] ? left_out->name : left_out->id, left_out->problem);
    else snprintf(out, n, "None");
}

int pe_hd_host_add_root(const char *dir) {
    if (!dir || !dir[0]) return pe_hd_host_open();
    char clean[PE_HD_PATH_MAX], folder[PE_HD_PATH_MAX], file[PE_HD_PATH_MAX];
    snprintf(clean, sizeof clean, "%s", dir);
    normalize_slashes(clean);
    trim_trailing_slash(clean);
    if (pe_mod_path(folder, sizeof folder, "hd-packs") == 0 && pe_mod_path(file, sizeof file, "hd-packs/roots.txt") == 0) {
        SDL_CreateDirectory(folder);
        size_t len = 0;
        char *existing = SDL_LoadFile(file, &len);
        int dup = 0;
        if (existing) {
            char *p = existing;
            while (*p) {
                char *end = p;
                while (*end && *end != '\r' && *end != '\n') end++;
                if ((size_t)(end - p) == strlen(clean) && !strncmp(p, clean, (size_t)(end - p))) { dup = 1; break; }
                p = *end ? end + 1 : end;
            }
        }
        if (!dup) {
            const size_t add = strlen(clean) + 1;
            char *next = malloc(len + add + 2);
            if (next) {
                size_t at = 0;
                if (existing && len) {
                    memcpy(next, existing, len);
                    at = len;
                    if (next[at - 1] != '\n') next[at++] = '\n';
                }
                memcpy(next + at, clean, strlen(clean));
                at += strlen(clean);
                next[at++] = '\n';
                SDL_SaveFile(file, next, at);
                free(next);
            }
        }
        SDL_free(existing);
    }
    return pe_hd_host_open();
}

int pe_hd_host_clear_roots(void) {
    char file[PE_HD_PATH_MAX];
    if (pe_mod_path(file, sizeof file, "hd-packs/roots.txt") == 0) SDL_RemovePath(file);
    return pe_hd_host_open();
}

int pe_hd_host_set_pack_enabled(const char *id, int on) {
    if (pe_hd_set_pack_enabled(id, on)) return -1;
    save_disabled();
    return 0;
}

int pe_hd_host_pack_enabled(int index) {
    const PeHdPackInfo *p = pe_hd_pack_at(index);
    return p ? p->enabled : 0;
}

int pe_hd_host_game_count(void) { return s_game_count; }
const char *pe_hd_host_game_id(int game_index) {
    return game_index >= 0 && game_index < s_game_count ? s_games[game_index] : NULL;
}

int pe_hd_host_game_enabled(const char *game) {
    if (!game || !game[0]) return 1;
    for (int i = 0; i < s_disabled_game_count; i++)
        if (!SDL_strcasecmp(s_disabled_games[i], game)) return 0;
    return 1;
}

int pe_hd_host_set_game_enabled(const char *game, int on) {
    if (!game || !game[0]) return -1;
    int at = -1;
    for (int i = 0; i < s_disabled_game_count; i++)
        if (!SDL_strcasecmp(s_disabled_games[i], game)) { at = i; break; }
    if (on) {
        if (at >= 0) {
            for (int i = at + 1; i < s_disabled_game_count; i++)
                memcpy(s_disabled_games[i - 1], s_disabled_games[i], sizeof s_disabled_games[0]);
            s_disabled_game_count--;
            save_disabled_games();
        }
    } else if (at < 0 && s_disabled_game_count < GAMES_MAX) {
        snprintf(s_disabled_games[s_disabled_game_count++], sizeof s_disabled_games[0], "%s", game);
        save_disabled_games();
    }
    return 0;
}

static int pack_matches_game(const PeHdPackInfo *p, const char *game) {
    if (!p) return 0;
    if (!game || !game[0]) return 1;
    for (int g = 0; g < p->game_count; g++)
        if (!SDL_strcasecmp(p->games[g], game)) return 1;
    return 0;
}

int pe_hd_host_game_pack_count(const char *game) {
    int n = 0;
    for (int i = 0; i < pe_hd_pack_count(); i++)
        if (pack_matches_game(pe_hd_pack_at(i), game)) n++;
    return n;
}

int pe_hd_host_game_pack_index(const char *game, int pos) {
    if (pos < 0) return -1;
    int seen = 0;
    for (int i = 0; i < pe_hd_pack_count(); i++) {
        if (!pack_matches_game(pe_hd_pack_at(i), game)) continue;
        if (seen == pos) return i;
        seen++;
    }
    return -1;
}

static void format_games(const PeHdPackInfo *p, char *out, size_t n) {
    size_t at = 0;
    out[0] = 0;
    for (int i = 0; i < p->game_count && at + 2 < n; i++) {
        const int w = snprintf(out + at, n - at, "%s%s", i ? ", " : "", p->games[i]);
        if (w > 0) at += (size_t)w < n - at ? (size_t)w : n - at - 1;
    }
}

void pe_hd_host_pack_label(int index, char *out, size_t n) {
    const PeHdPackInfo *p = pe_hd_pack_at(index);
    if (!p) { snprintf(out, n, "(none)"); return; }
    char games[96];
    format_games(p, games, sizeof games);
    const char *title = p->name[0] ? p->name : p->id;
    if (games[0]) snprintf(out, n, "%s [%s]", title, games);
    else snprintf(out, n, "%s", title);
}

void pe_hd_host_pack_about(int index, char *out, size_t n) {
    const PeHdPackInfo *p = pe_hd_pack_at(index);
    if (!p) { snprintf(out, n, "No HD packs installed. Use Add HD pack folder to pick one."); return; }
    if (p->problem[0]) { snprintf(out, n, "Problem: %s", p->problem); return; }
    char games[96];
    format_games(p, games, sizeof games);
    snprintf(out, n, "%u pictures, priority %d, for %s (%s)", p->entries, p->priority,
             games[0] ? games : "any", p->enabled ? "On" : "Off");
}
