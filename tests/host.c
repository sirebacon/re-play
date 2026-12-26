/* Runs resident-evil.pemod the way the game will (WAMR, only the "pe" functions offered) and compares
 * it with the same sources built as ordinary code: the manifest, each reader on made-up files and on
 * damaged ones. No game data.   host <addon.wasm> <made.ems> <made.exe> */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "wasm_export.h"

/* the add-on's own functions, built as ordinary code */
const char *addon_manifest(void);
const char *addon_why(void);
int addon_companion(int reader, const char *path);
int addon_read(int reader, const uint8_t *d, uint32_t n, const uint8_t *c, uint32_t cn, const char *path);
int addon_weapon(int source, const char *id, int32_t out[9]);

typedef struct { uint8_t *b; size_t n; } Trace;            /* everything handed over, in order */
static Trace s_native, s_wasm, *s_to;
static int s_items;
static const uint8_t *s_exe, *s_ems;
static uint32_t s_exe_size, s_ems_size;
static int s_player_sets, s_wrong_sets;                    /* sets for the player found, sets that came out wrong */
static void note(const void *p, size_t n) {
    s_to->b = realloc(s_to->b, s_to->n + n + 1);
    if (!s_to->b) exit(1);
    if (n) memcpy(s_to->b + s_to->n, p, n);
    s_to->n += n;
}
/* The made-up archive's 17-bone enemies have a second sub set of the player's 15 bones and 8 moves: it must come
 * out as it is, and not among the enemy's own moves, whose numbers would shift. An animation is packed as its
 * bones, its rate and its move count first (pe_flat.h). */
static void look_at_sets(const char *id, const void *data, uint32_t size) {
    uint32_t head[3];
    const char *set = strrchr(id, '/');
    if (!set || size < sizeof head || strncmp(id, "enemy/em", 8)) return;
    const int k = (int)strtol(id + 8, NULL, 16) - 0x10;
    if (k % 3 != 1) return;
    memcpy(head, data, sizeof head);
    if (!strcmp(set, "/sub1")) s_player_sets++, s_wrong_sets += head[0] != 15 || head[2] != 8;
    if (!strcmp(set, "/own") || !strcmp(set, "/sub0")) s_wrong_sets += head[0] != 17 || head[2] != 8;
    if (!strcmp(set, "/moves")) s_wrong_sets += head[0] != 17 || head[2] != 16;
}
static char s_sounds[512];                                 /* the ids of the sounds found, one after the other */
int host_emit(uint32_t type, const char *id, const char *name, const void *data, uint32_t size) {
    look_at_sets(id, data, size);
    if (!strncmp(id, "sound/", 6)) snprintf(s_sounds + strlen(s_sounds), sizeof s_sounds - strlen(s_sounds), "%s ", id);
    note(&type, 4), note(id, strlen(id) + 1), note(name, strlen(name) + 1), note(&size, 4), note(data, size), s_items++;
    return 0;
}
int host_emit_alias(const char *id, const char *name) { note("alias", 6), note(id, strlen(id) + 1), note(name, strlen(name) + 1); return 0; }
static const char *const k_disc[] = {"PL0/PLD/CDEMD0.EMS", "SYSTEM.CNF", "SLUS_004.21"};
static int s_indexing;
int host_indexing(void) { return s_indexing; }
int host_disc_files(void) { return 3; }
int host_disc_name(int i, char *out, uint32_t cap) {
    if (i < 0 || i > 2 || strlen(k_disc[i]) >= cap) return -1;
    strcpy(out, k_disc[i]);
    return 0;
}
uint32_t host_disc_size(int i) { return i == 0 ? s_ems_size : i == 2 ? s_exe_size : 0; }
int host_disc_read(int i, void *out, uint32_t size) {
    const uint8_t *from = i == 0 ? s_ems : i == 2 ? s_exe : NULL;
    if (!from || size != host_disc_size(i)) return -1;
    memcpy(out, from, size);
    return 0;
}

static int32_t w_emit(wasm_exec_env_t e, uint32_t t, const char *id, const char *name, const void *d, uint32_t n) { (void)e; return host_emit(t, id, name, d, n); }
static int32_t w_alias(wasm_exec_env_t e, const char *id, const char *name) { (void)e; return host_emit_alias(id, name); }
static int32_t w_indexing(wasm_exec_env_t e) { (void)e; return s_indexing; }
static int32_t w_files(wasm_exec_env_t e) { (void)e; return host_disc_files(); }
static int32_t w_name(wasm_exec_env_t e, int32_t i, char *o, uint32_t cap) { (void)e; return host_disc_name(i, o, cap); }
static int32_t w_size(wasm_exec_env_t e, int32_t i) { (void)e; return (int32_t)host_disc_size(i); }
static int32_t w_read(wasm_exec_env_t e, int32_t i, void *o, uint32_t n) { (void)e; return host_disc_read(i, o, n); }
static NativeSymbol k_offered[] = {
    {"emit", w_emit, "(i$$*~)i", NULL}, {"emit_alias", w_alias, "($$)i", NULL}, {"indexing", w_indexing, "()i", NULL}, {"disc_files", w_files, "()i", NULL},
    {"disc_name", w_name, "(i*~)i", NULL}, {"disc_size", w_size, "(i)i", NULL}, {"disc_read", w_read, "(i*~)i", NULL}};

static wasm_module_inst_t s_inst;
static wasm_exec_env_t s_env;
static int s_fail;
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); s_fail = 1; } } while (0)

static uint32_t call(const char *fn, uint32_t argc, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5) {
    uint32_t a[6] = {a0, a1, a2, a3, a4, a5};
    wasm_function_inst_t f = wasm_runtime_lookup_function(s_inst, fn);
    if (!f || !wasm_runtime_call_wasm(s_env, f, argc, a)) {
        printf("%s: %s\n", fn, f ? wasm_runtime_get_exception(s_inst) : "missing");
        exit(1);
    }
    return a[0];
}
static uint32_t give(const void *p, uint32_t n) {
    if (!p) return 0;
    const uint32_t at = call("pe_addon_alloc", 1, n, 0, 0, 0, 0, 0);
    if (!at || !wasm_runtime_validate_app_addr(s_inst, at, n)) { puts("add-on out of memory"); exit(1); }
    memcpy(wasm_runtime_addr_app_to_native(s_inst, at), p, n);
    return at;
}
static void take_back(uint32_t at) { if (at) call("pe_addon_free", 1, at, 0, 0, 0, 0, 0); }
static const char *text(uint32_t at) { return at && wasm_runtime_validate_app_str_addr(s_inst, at) ? wasm_runtime_addr_app_to_native(s_inst, at) : ""; }

/* one file through both; 1 if the same came out */
static int both(int reader, const uint8_t *d, uint32_t n, const uint8_t *c, uint32_t cn, const char *path) {
    s_native.n = s_wasm.n = 0;
    s_to = &s_native;
    const int a = addon_read(reader, d, n, c, cn, path);
    s_to = &s_wasm;
    const uint32_t gd = give(d, n), gc = give(c, cn), gp = give(path, (uint32_t)strlen(path) + 1);
    const int b = (int)call("pe_addon_read", 6, (uint32_t)reader, gd, n, gc, cn, gp);
    take_back(gd), take_back(gc), take_back(gp);
    return a == b && s_native.n == s_wasm.n && !memcmp(s_native.b, s_wasm.b, s_native.n) &&
           !strcmp(addon_why(), text(call("pe_addon_why", 0, 0, 0, 0, 0, 0, 0)));
}
static uint8_t *load(const char *p, uint32_t *n) {
    FILE *f = fopen(p, "rb");
    if (!f) { perror(p); exit(1); }
    fseek(f, 0, SEEK_END), *n = (uint32_t)ftell(f), rewind(f);
    uint8_t *b = malloc(*n + 1u);
    if (!b || fread(b, 1, *n, f) != *n) exit(1);
    fclose(f);
    return b;
}

static void put(uint8_t *p, uint32_t v, int n) { while (n--) *p++ = (uint8_t)v, v >>= 8; }
/* A made-up RE2 room with three waves in its sound bank, and two sounds that use the third and the first. RE-Play asks
 * for a wave by the room, the character and its number in the bank ("room2081/wave03"), so that is what they are called,
 * once each: a name by the sound's own number would put another recording under it. */
static uint32_t room_with_sounds(uint8_t *b) {
    const uint32_t edt = 0x100, vh = 0x200, tone = vh + 0x820, table = tone + 512, vb = table + 512, waves = 3;
    put(b + 8, edt, 4), put(b + 12, vh, 4), put(b + 16, vb, 4);
    memset(b + edt, 0xFF, vh - edt);
    put(b + edt, 0, 4), put(b + edt + 4, 0x100000, 4);     /* sound 0: tone 0; sound 1: tone 1 */
    memcpy(b + vh, "pBAV", 4), put(b + vh + 18, 1, 2), put(b + vh + 22, waves, 2);
    put(b + tone + 22, 3, 2), put(b + tone + 32 + 22, 1, 2);
    for (uint32_t k = 1; k <= waves; k++) put(b + table + 2 * k, 32 / 8, 2), b[vb + (k - 1) * 32 + 17] = 1;   /* two blocks, the last marked */
    return vb + waves * 32;
}

int main(int argc, char **argv) {
    if (argc != 4) { puts("host <addon.wasm> <made.ems> <made.exe>"); return 2; }
    uint32_t wn;
    char err[160] = "";
    uint8_t *wasm = load(argv[1], &wn);
    s_ems = load(argv[2], &s_ems_size), s_exe = load(argv[3], &s_exe_size);
    if (!wasm_runtime_init() || !wasm_runtime_register_natives("pe", k_offered, sizeof k_offered / sizeof *k_offered)) return 1;
    wasm_module_t mod = wasm_runtime_load(wasm, wn, err, sizeof err);
    if (!mod) { printf("load: %s\n", err); return 1; }
    for (int i = 0; i < wasm_runtime_get_import_count(mod); i++) {
        wasm_import_t im;
        wasm_runtime_get_import_type(mod, i, &im);
        if (strcmp(im.module_name, "pe")) { printf("asks for %s.%s, which the game does not offer\n", im.module_name, im.name); return 1; }
    }
    s_inst = wasm_runtime_instantiate(mod, 256 << 10, 0, err, sizeof err);
    s_env = s_inst ? wasm_runtime_create_exec_env(s_inst, 256 << 10) : NULL;
    if (!s_env) { printf("start: %s\n", err); return 1; }
    if (wasm_runtime_lookup_function(s_inst, "_initialize")) call("_initialize", 0, 0, 0, 0, 0, 0, 0);

    CHECK(call("pe_addon_abi", 0, 0, 0, 0, 0, 0, 0) == 1);
    const char *a = addon_manifest(), *b = text(call("pe_addon_manifest", 0, 0, 0, 0, 0, 0, 0));
    CHECK(a && !strcmp(a, b));
    if (!a) return 1;
    FILE *f = fopen("manifest.json", "wb");
    if (f) fputs(a, f), fclose(f);
    int readers = 0, ems = -1, rooms = -1;
    for (const char *p = a; (p = strstr(p, "{\"is\":\"reader\"")); p++) {
        const char *end = strchr(p, '\n'), *hit = strstr(p, "\"format\":\"ems\"");
        if (hit && end && hit < end) ems = readers;
        const char *re2 = strstr(p, "\"game\":\"re2\""), *room = strstr(p, "\"format\":\"rdt-logic\"");
        if (re2 && room && end && re2 < end && room < end) rooms = readers;
        readers++;
    }
    CHECK(readers > 10 && ems >= 0 && rooms >= 0);

    int32_t w1[9], w2[9];
    const uint32_t gid = give("weapon/pl00w02/held", 20), gout = give(w1, sizeof w1);
    int weapons = 0;
    for (int s = 0; s < 3; s++) {
        const int x = addon_weapon(s, "weapon/pl00w02/held", w1), y = (int)call("pe_addon_weapon", 3, (uint32_t)s, gid, gout, 0, 0, 0);
        memcpy(w2, wasm_runtime_addr_app_to_native(s_inst, gout), sizeof w2);
        CHECK(x == y && (x || !memcmp(w1, w2, sizeof w1)));
        weapons += !x;
    }
    CHECK(weapons > 0);

    const char *path = k_disc[0];
    const uint32_t gp = give(path, (uint32_t)strlen(path) + 1);
    CHECK(addon_companion(ems, path) == 2 && call("pe_addon_companion", 2, (uint32_t)ems, gp, 0, 0, 0, 0) == 2);
    s_items = 0;
    CHECK(both(ems, s_ems, s_ems_size, s_exe, s_exe_size, path));
    CHECK(s_items == 2 * 57 * 5);                          /* 57 enemies: model, moves and the three move sets, twice */
    CHECK(s_player_sets == 2 * 19 && !s_wrong_sets);       /* a third of them hand the player moves of her own bones */
    printf("%d readers; made-up archive: %d items, the same both ways\n", readers, s_items / 2);

    static uint8_t room[0x2000];
    const uint32_t room_size = room_with_sounds(room);
    s_sounds[0] = 0;
    CHECK(both(rooms, room, room_size, NULL, 0, "PL1/RDT/ROOM2081.RDT"));
    const char *want = "sound/room2081/wave01 sound/room2081/wave02 sound/room2081/wave03 ";
    if (strncmp(s_sounds, want, strlen(want)) || strcmp(s_sounds + strlen(want), want)) printf("room sounds: %s(%s)\n", s_sounds, addon_why()), s_fail = 1;

    /* damaged files into every reader: the same answer, and nothing breaks */
    uint32_t seed = 1;
    const uint32_t cut = 300000 < s_ems_size ? 300000 : s_ems_size;
    uint8_t *bad = malloc(cut);
    int same = 0, tried = 0;
    for (int r = 0; r < readers; r++)
        for (int k = 0; k < 12; k++) {
            s_indexing = k % 4 == 3;
            memcpy(bad, s_ems, cut);
            for (int j = 0; j < 30 * k; j++) {
                seed = seed * 1103515245u + 12345u;
                const uint32_t at = (seed >> 4) % (k & 1 ? cut : 4096);
                seed = seed * 1103515245u + 12345u;
                bad[at] = (uint8_t)(seed >> 16);
            }
            tried++, same += both(r, bad, k == 11 ? 64 : cut, s_exe, s_exe_size, path);
        }
    CHECK(same == tried);
    printf("damaged files: %d of %d the same both ways\n%s\n", same, tried, s_fail ? "FAILED" : "ok");
    return s_fail;
}
