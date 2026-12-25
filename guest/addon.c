/* The add-on's side of the border. The readers in src/ are ordinary C against the importer's headers
 * (sdk/). Here is what they call: registrations are collected into one JSON manifest the game reads
 * once, and each decoded item goes over as flat bytes (sdk/pe_flat.h). The game offers a few functions
 * and nothing else: no files, no network, no clock. */
#include <stdarg.h>
#include <stdio.h>

#include "notices.h"                 /* made by build.sh: k_notices, ADDON_VERSION */
#include "pe_flat.h"
#include "pe_imp_enemy.h"
#include "pe_imp_rig.h"
#include "pe_imp_weapon.h"
#include "pe_imp_logic.h"
#include "pe_imp_world.h"
#include "pe_mod_api.h"

#define IMPORT(name) __attribute__((import_module("pe"), import_name(name)))
#define EXPORT(name) __attribute__((export_name(name)))
IMPORT("emit") int host_emit(uint32_t type, const char *id, const char *name, const void *data, uint32_t size);
IMPORT("emit_alias") int host_emit_alias(const char *id, const char *name);
IMPORT("emit_record") int host_emit_record(const char *id, const char *name, const char *schema, uint32_t version, const void *data, uint32_t size);
IMPORT("indexing") int host_indexing(void);
IMPORT("disc_files") int host_disc_files(void);
IMPORT("disc_name") int host_disc_name(int i, char *out, uint32_t cap);
IMPORT("disc_size") uint32_t host_disc_size(int i);
IMPORT("disc_read") int host_disc_read(int i, void *out, uint32_t size);

/* ---- the manifest ---- */
enum { READERS_MAX = 128, WEAPONS_MAX = 8 };
static const PeImpReader *s_reader[READERS_MAX];
static const PeImpWeaponSource *s_weapons[WEAPONS_MAX];
static int s_readers, s_weapon_sources, s_failed;
static Out s_json;

static void text(const char *s) { put(&s_json, s, strlen(s)); }
static void quoted(const char *s) {
    if (!s) { text("null"); return; }
    text("\"");
    for (; *s; s++) {
        char e[8];
        if (*s == '"' || *s == '\\') e[0] = '\\', e[1] = *s, e[2] = 0;
        else if ((unsigned char)*s < 32) snprintf(e, sizeof e, "\\u%04x", (unsigned)*s);
        else e[0] = *s, e[1] = 0;
        text(e);
    }
    text("\"");
}
/* row("enemy", "sid", "game", s, "yaw", n): s text, i number, r JSON as given */
static int row(const char *kind, const char *types, ...) {
    va_list v;
    va_start(v, types);
    text(s_json.n > 1 ? ",\n{\"is\":" : "\n{\"is\":"), quoted(kind);
    for (; *types; types++) {
        text(","), quoted(va_arg(v, const char *)), text(":");
        if (*types == 's') quoted(va_arg(v, const char *));
        else if (*types == 'r') text(va_arg(v, const char *));
        else {
            char n[16];
            snprintf(n, sizeof n, "%d", va_arg(v, int));
            text(n);
        }
    }
    va_end(v);
    text("}");
    return s_json.bad ? -1 : 0;
}
static const char *ints(const void *p, size_t bytes) {       /* an all-int struct as [..]; eight at a time, for one row's fields */
    static char out[8][8192];
    static int turn;
    char *o = out[turn = (turn + 1) % 8];
    size_t at = 0;
    o[at++] = '[';
    for (size_t i = 0; i < bytes / sizeof(int); i++)
        at += (size_t)snprintf(o + at, sizeof out[0] - at, i ? ",%d" : "%d", ((const int *)p)[i]);
    if (at + 2 > sizeof out[0]) { s_failed = 1; return "[]"; }
    o[at++] = ']', o[at] = 0;
    return o;
}

int pe_imp_add_reader(const PeImpReader *r) {
    if (s_readers == READERS_MAX) return -1;
    s_reader[s_readers] = r;
    return row("reader", "isssiisssiiii", "n", s_readers++, "game", r->game, "platform", r->platform, "format", r->format,
               "version", (int)r->version, "produces", (int)r->produces, "match", r->match, "tags", r->tags,
               "companion", r->companion, "pair", r->read_pair != NULL, "find", r->find_companion != NULL,
               "path_key", r->path_key, "xa", r->xa);
}
int pe_imp_add_weapons(const PeImpWeaponSource *w) {
    if (s_weapon_sources == WEAPONS_MAX) return -1;
    s_weapons[s_weapon_sources] = w;
    return row("weapons", "is", "n", s_weapon_sources++, "game", w->game);
}
int pe_imp_add_game(const char *g, const char *title, const char *group) { return row("game", "sss", "game", g, "title", title, "group", group); }
int pe_imp_add_disc_id(const char *g, const char *pattern) { return row("disc_id", "ss", "game", g, "pattern", pattern); }
int pe_imp_set_naming(const char *g, const char *json) { return row("naming", "ss", "game", g, "names", json); }
int pe_imp_add_auto(const PeImpAuto *a) { return row("auto", "sss", "asset", a->asset_id, "module", a->module, "disc", a->disc); }
int pe_imp_add_rig(const char *g, const char *prefix, const PeImpRig *r) {
    char slim[32], feet[3 * PE_RIG_PARTS + 4] = "[";
    size_t at = 1;
    snprintf(slim, sizeof slim, "%.17g", r->slim_min);
    for (int i = 0; i < PE_RIG_PARTS; i++) at += (size_t)snprintf(feet + at, sizeof feet - at, i ? ",%d" : "%d", r->foot[i] != 0);
    snprintf(feet + at, sizeof feet - at, "]");
    static char parts[8192], swaps[512], ends[512], torso[512];
    snprintf(parts, sizeof parts, "%s", ints(r->part, sizeof r->part)), snprintf(swaps, sizeof swaps, "%s", ints(r->swap, sizeof r->swap));
    snprintf(ends, sizeof ends, "%s", ints(r->end_piece, sizeof r->end_piece));
    snprintf(torso, sizeof torso, "[%s,%s,%s]", ints(r->torso, sizeof r->torso), ints(r->torso_src, sizeof r->torso_src), "null");
    torso[strlen(torso) - 5] = 0;
    strncat(torso, ints(r->torso_dst, sizeof r->torso_dst), sizeof torso - strlen(torso) - 2), strcat(torso, "]");
    const int tail[] = {r->hips_part, r->hip_ring, r->hip_lift, r->ref_foot, r->ref_thigh_l, r->ref_thigh_r, r->chest_part, r->bury_lids,
                        r->faces[0], r->faces[1], r->faces[2]};
    return row("rig", "sssirrrrrrr", "game", g, "prefix", prefix, "name", r->name, "parts", r->parts, "part", parts, "swap", swaps,
               "end_piece", ends, "foot", feet, "torso", torso, "slim_min", slim, "tail", ints(tail, sizeof tail));
}
int pe_imp_add_enemy_cues(const char *asset, const PeImpEnemyCues *c) {
    return row("enemy_cues", "ssss", "asset", asset, "attack", c->sound[PE_IMP_CUE_ATTACK], "hurt", c->sound[PE_IMP_CUE_HURT], "die", c->sound[PE_IMP_CUE_DIE]);
}
int pe_imp_add_enemy(const char *g, const char *id, const PeImpEnemyProfile *p) {
    const int body[] = {p->hp, p->exp, p->defense, p->height, p->yaw, p->speed, p->charge, p->radius, p->stagger};
    if (row("enemy", "ssssssir", "game", g, "id", id, "name", p->name, "moves", p->moves, "sounds", p->sounds, "next_form", p->next_form,
            "sound_count", p->sound_count, "body", ints(body, sizeof body))) return -1;
    if (p->cues) return -1;                                          /* give cues by pe_imp_add_enemy_cues */
    for (int i = 0; i < PE_IMP_ENEMY_ANIMS; i++)
        if (p->anim[i].name) row("enemy_anim", "sssi", "game", g, "id", id, "name", p->anim[i].name, "move", p->anim[i].move);
    for (int i = 0; i < PE_IMP_ENEMY_ATTACKS; i++)
        if (p->attack[i].anim) row("enemy_attack", "sssiii", "game", g, "id", id, "anim", p->attack[i].anim, "power", p->attack[i].power,
                                   "range", p->attack[i].range, "hit", p->attack[i].hit);
    return s_json.bad ? -1 : 0;
}
int pe_imp_set_enemy_frame(const char *g, int yaw, int person) { return row("enemy_frame", "sii", "game", g, "yaw", yaw, "person", person); }
int pe_imp_add_enemy_strength(const char *asset, int life, int power) { return row("enemy_strength", "sii", "asset", asset, "life", life, "power", power); }
int pe_imp_add_enemy_kind(const char *g, unsigned k, const char *id) { return row("enemy_kind", "sis", "game", g, "kind", (int)k, "id", id); }
int pe_imp_set_enemy_next_form(const char *g, unsigned k, unsigned next) { return row("enemy_next", "sii", "game", g, "kind", (int)k, "next", (int)next); }
int pe_imp_set_enemy_body(const char *g, unsigned k, PeImpEnemyBody b) { return row("enemy_body", "sii", "game", g, "kind", (int)k, "body", (int)b); }
int pe_imp_set_enemy_move_hints(const char *g, unsigned k, PeImpEnemyMoveHints h) {
    const int v[] = {h.attack, h.hurt, h.walk, h.die, (int)h.attack_frames, h.leap_height, h.leap_reach};
    const int more[] = {h.more_attacks[0], h.more_attacks[1], h.more_attacks[2], h.hurt_back, h.hurt_alt, (int)h.idle_move_plus_one};
    int windows[3 * PE_IMP_ENEMY_ATTACKS];
    for (int i = 0; i < PE_IMP_ENEMY_ATTACKS; i++)
        windows[3 * i] = h.hit_window[i].move, windows[3 * i + 1] = h.hit_window[i].from, windows[3 * i + 2] = h.hit_window[i].to;
    /* the named clips: [{"name":..,"clip":[move,use,from,to]},..] */
    static char named[1024];
    size_t at = 0;
    named[at++] = '[';
    for (int i = 0; i < PE_IMP_ENEMY_NAMED && h.named[i].name; i++) {
        for (const char *c = h.named[i].name; *c; c++) if (*c == '"' || *c == '\\' || (unsigned char)*c < 32) { s_failed = 1; return -1; }
        at += (size_t)snprintf(named + at, sizeof named - at, "%s{\"name\":\"%s\",\"clip\":[%d,%d,%d,%d]}", i ? "," : "",
                               h.named[i].name, h.named[i].move, h.named[i].use, h.named[i].from, h.named[i].to);
        if (at + 2 > sizeof named) { s_failed = 1; return -1; }
    }
    named[at++] = ']', named[at] = 0;
    if (h.bank)
        return row("enemy_moves", "sirrrrrs", "game", g, "kind", (int)k, "moves", ints(v, sizeof v), "more", ints(more, sizeof more),
                   "named", named, "windows", ints(windows, sizeof windows), "touch", ints(h.touch, sizeof h.touch), "bank", h.bank);
    return row("enemy_moves", "sirrrrr", "game", g, "kind", (int)k, "moves", ints(v, sizeof v), "more", ints(more, sizeof more),
               "named", named, "windows", ints(windows, sizeof windows), "touch", ints(h.touch, sizeof h.touch));
}
int pe_imp_set_enemy_starts(const char *g, unsigned k, const PeImpEnemyStart *s) {
    for (; s->name; s++) row("enemy_start", "sisiiii", "game", g, "kind", (int)k, "name", s->name, "mask", s->mask, "value", s->value, "move", s->move, "wake", s->wake_move);
    return s_json.bad ? -1 : 0;
}
void pe_mod_log(const char *mod, const char *fmt, ...) { (void)mod, (void)fmt; s_failed = 1; }   /* only refusals log */

/* ---- the disc, while a reader looks for its companion or for its owner's file ---- */
int pe_imp_disc_files(const PeImpDisc *d) { (void)d; return host_disc_files(); }
const char *pe_imp_disc_name(const PeImpDisc *d, int i) {            /* two at a time, for a comparison */
    static char s[2][256];
    static int turn;
    (void)d;
    char *o = s[turn ^= 1];
    return host_disc_name(i, o, sizeof s[0]) ? "" : o;
}
uint32_t pe_imp_disc_size(const PeImpDisc *d, int i) { (void)d; return host_disc_size(i); }
int pe_imp_disc_find(const PeImpDisc *d, const char *path) {
    for (int i = 0, n = host_disc_files(); i < n; i++) if (!strcmp(pe_imp_disc_name(d, i), path)) return i;
    return -1;
}
int pe_imp_disc_read(PeImpDisc *d, int i, uint8_t **data, uint32_t *size, char *why, size_t n) {
    (void)d;
    *size = host_disc_size(i);
    *data = malloc(*size ? *size : 1);
    if (*data && !host_disc_read(i, *data, *size)) return 0;
    free(*data), *data = NULL;
    snprintf(why, n, "could not read the disc");
    return -1;
}

/* ---- what a reader decodes ---- */
int pe_imp_emit(PeImpSink *s, uint32_t type, const char *id, const char *name, void *obj) {
    (void)s;
    if (!obj && type == PE_IMP_RECORD) return host_indexing() ? host_emit_record(id, name, "record", 0, "", 0) : -1;
    if (!obj) return host_indexing() ? host_emit(type, id, name, "", 0) : -1;      /* only the IDs are wanted */
    if (type == PE_IMP_RECORD) {                         /* records go as they are: their reader is the game's */
        PeImpRecord *r = obj;
        const int rc = pe_imp_record_check(r) ? -1 : host_emit_record(id, name, r->schema, r->version, r->bytes, r->size);
        free(r);
        return rc;
    }
    Out o = {0};
    if (type == PE_IMP_MODEL) flat_model(&o, obj), pe_imp_model_free(obj);
    else if (type == PE_IMP_ANIMATION) flat_anim(&o, obj), pe_imp_animation_free(obj);
    else if (type == PE_IMP_SOUND) flat_sound(&o, obj);
    else if (type == PE_IMP_SONG) flat_song(&o, obj);
    else if (type == PE_IMP_IMAGESET) flat_pictures(&o, obj);
    else if (type & (PE_IMP_ROOMLOGIC | PE_IMP_DOORSCENE | PE_IMP_ITEMTABLE | PE_IMP_PICTURES)) flat_records(&o, obj);
    else o.bad = 1;                                                  /* movies: the game reads those itself */
    free(obj);
    const int rc = o.bad ? -1 : host_emit(type, id, name, o.b, (uint32_t)o.n);
    free(o.b);
    return rc;
}
int pe_imp_sink_indexing(const PeImpSink *s) { (void)s; return host_indexing(); }
int pe_imp_world_types_register(void) { return 0; }                 /* the game has them */
/* Movies: a reader for STR files is only a row in the manifest ("xa": 2); the game decodes the format. */
int pe_imp_emit_str(PeImpSink *s, const uint8_t *str, uint32_t size, const uint8_t *xa, uint32_t xa_size, const char *path, char *why, size_t n) {
    (void)s, (void)str, (void)size, (void)xa, (void)xa_size, (void)path;
    snprintf(why, n, "the game reads movies itself");
    return -1;
}
int pe_imp_emit_alias(PeImpSink *s, const char *id, const char *name) { (void)s; return host_emit_alias(id, name); }

/* ---- what the game calls ---- */
extern const PeMod pe_mod_pe_src_re1, pe_mod_pe_src_re2, pe_mod_pe_src_re3, pe_mod_pe_src_dc1;
static char s_why[256];
EXPORT("pe_addon_abi") int addon_abi(void) { return 1; }
/* The manifest, NUL-terminated JSON, or NULL. Call once, first. */
EXPORT("pe_addon_manifest") const char *addon_manifest(void) {
    text("[");
    row("addon", "sss", "name", "Resident Evil and Dino Crisis", "version", ADDON_VERSION, "notices", k_notices);
    if (pe_mod_pe_src_re1.init() || pe_mod_pe_src_re2.init() || pe_mod_pe_src_re3.init() || pe_mod_pe_src_dc1.init()) return NULL;
    text("\n]"), put(&s_json, "", 1);
    return s_failed || s_json.bad ? NULL : (const char *)s_json.b;
}
EXPORT("pe_addon_alloc") void *addon_alloc(uint32_t n) { return malloc(n ? n : 1); }
EXPORT("pe_addon_free") void addon_free(void *p) { free(p); }
EXPORT("pe_addon_why") const char *addon_why(void) { return s_why; }
EXPORT("pe_addon_companion") int addon_companion(int reader, const char *path) {
    return reader >= 0 && reader < s_readers && s_reader[reader]->find_companion ? s_reader[reader]->find_companion(NULL, path) : -1;
}
/* c: the companion file, NULL when there is none */
EXPORT("pe_addon_read") int addon_read(int reader, const uint8_t *d, uint32_t n, const uint8_t *c, uint32_t cn, const char *path) {
    if (reader < 0 || reader >= s_readers) return -1;
    const PeImpReader *r = s_reader[reader];
    s_why[0] = 0;
    return r->read_pair ? r->read_pair(d, n, c, cn, path, NULL, s_why, sizeof s_why) : r->read(d, n, path, NULL, s_why, sizeof s_why);
}
/* out: uses, traits, part, hands, owner height, grip x y z, droop */
EXPORT("pe_addon_weapon") int addon_weapon(int source, const char *id, int32_t out[9]) {
    PeImpWeaponInfo w = {.part = -1, .hands = 1};
    if (source < 0 || source >= s_weapon_sources || s_weapons[source]->describe(id, &w)) return -1;
    const int32_t v[9] = {(int32_t)w.uses, (int32_t)w.traits, w.part, w.hands, w.owner_height, w.grip[0], w.grip[1], w.grip[2], w.droop};
    memcpy(out, v, sizeof v);
    return 0;
}
