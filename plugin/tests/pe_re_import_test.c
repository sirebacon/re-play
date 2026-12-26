/* Unit tests for the shared import library dispatch (pe_re_import.h). */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "pe_imp_logic.h"
#include "pe_re_import.h"

static int s_add_type_calls, s_load_calls, s_assets_calls, s_sources_calls, s_release_calls;
static int s_model_calls, s_anim_calls, s_sound_calls, s_song_calls, s_imageset_calls;
static int s_kind_calls, s_body_calls, s_starts_calls, s_hints_calls, s_cues_calls, s_str_calls, s_next_calls;
static int s_model_free_calls, s_anim_free_calls;

static int fake_add_type(const PeImpTypeOps *ops) { (void)ops; s_add_type_calls++; return 0; }
static int fake_load(const char *r, const char *id, uint32_t t, void **o, char *w, size_t n) {
    (void)r, (void)id, (void)t, (void)w, (void)n;
    *o = NULL;
    s_load_calls++;
    return 0;
}
static int fake_assets(const char *r, const char *g, PeImpAsset **o) { (void)r, (void)g; *o = NULL; s_assets_calls++; return 0; }
static int fake_sources(const char *r, const char *id, uint32_t t, PeImpDiscSource *o, int m, char *w, size_t n) {
    (void)r, (void)id, (void)t, (void)o, (void)m, (void)w, (void)n;
    s_sources_calls++;
    return 0;
}
static void fake_release(void) { s_release_calls++; }
static int fake_model(const char *r, const char *id, PeImpModel *m, char *w, size_t n) {
    (void)r, (void)id, (void)m, (void)w, (void)n;
    s_model_calls++;
    return 0;
}
static int fake_anim(const char *r, const char *id, PeImpAnimation *a, char *w, size_t n) {
    (void)r, (void)id, (void)a, (void)w, (void)n;
    s_anim_calls++;
    return 0;
}
static int fake_sound(const char *r, const char *id, PeImpSound **s, char *w, size_t n) {
    (void)r, (void)id, (void)w, (void)n;
    *s = NULL;
    s_sound_calls++;
    return 0;
}
static int fake_song(const char *r, const char *id, PeImpSong **s, char *w, size_t n) {
    (void)r, (void)id, (void)w, (void)n;
    *s = NULL;
    s_song_calls++;
    return 0;
}
static int fake_imageset(const char *r, const char *id, PeImpImageSet **s, char *w, size_t n) {
    (void)r, (void)id, (void)w, (void)n;
    *s = NULL;
    s_imageset_calls++;
    return 0;
}
static void fake_model_free(PeImpModel *m) { (void)m; s_model_free_calls++; }
static void fake_anim_free(PeImpAnimation *a) { (void)a; s_anim_free_calls++; }
static int fake_kind(const char *g, unsigned k, char *o, size_t n) {
    (void)g, (void)k;
    snprintf(o, n, "game:enemy/em10");
    s_kind_calls++;
    return 0;
}
static PeImpEnemyBody fake_body(const char *id) { (void)id; s_body_calls++; return PE_IMP_ENEMY_FLYER; }
static const PeImpEnemyStart *fake_starts(const char *id) { (void)id; s_starts_calls++; return NULL; }
static PeImpEnemyMoveHints fake_hints(const char *id) {
    (void)id;
    s_hints_calls++;
    PeImpEnemyMoveHints h = {0};
    return h;
}
static const PeImpEnemyCues *fake_cues(const char *id) { (void)id; s_cues_calls++; return NULL; }
static int fake_strength(const char *id, int *l, int *p) { (void)id; *l = 100, *p = 20; s_str_calls++; return 0; }
static int fake_next(const char *id, char *o, size_t n) { (void)id, (void)o, (void)n; s_next_calls++; return -1; }

static int never_read(const uint8_t *data, uint32_t size, const char *path, PeImpSink *sink, char *why, size_t n) {
    (void)data, (void)size, (void)path, (void)sink, (void)why, (void)n;
    return -1;
}

int main(void) {
    /* Unbound or undersized struct_size stays on fallback. */
    assert(!pe_re_import_shared() && !pe_re_import_kit());
    PeImportKit small = {.struct_size = sizeof(uint32_t)};
    pe_re_import_set_kit(&small);
    assert(!pe_re_import_shared());

    const PeImportKit kit = {
        .struct_size = sizeof kit,
        .add_type = fake_add_type,
        .catalog_load = fake_load,
        .catalog_assets = fake_assets,
        .catalog_disc_sources = fake_sources,
        .catalog_release = fake_release,
        .catalog_model = fake_model,
        .catalog_animation = fake_anim,
        .catalog_sound = fake_sound,
        .catalog_song = fake_song,
        .catalog_imageset = fake_imageset,
        .model_free = fake_model_free,
        .animation_free = fake_anim_free,
        .enemy_kind_asset = fake_kind,
        .enemy_body = fake_body,
        .enemy_starts = fake_starts,
        .enemy_move_hints = fake_hints,
        .enemy_cues = fake_cues,
        .enemy_strength = fake_strength,
        .enemy_next_form = fake_next,
    };
    pe_re_import_set_kit(&kit);
    assert(pe_re_import_shared() && pe_re_import_kit() == &kit);

    /* World types (pe_imp_catalog_roomlogic) automatically route through pe.import. */
    PeImpRoomLogic *rl = NULL;
    assert(pe_imp_catalog_roomlogic("store", "game:room/00", &rl, NULL, 0) == 0);
    assert(s_add_type_calls > 0 && s_load_calls == 1);

    /* A game the plugin has readers for is read by them: the shared library's may be an add-on's, interpreted. */
    static const PeImpReader reader = {.api = {PE_IMP_API_VERSION, sizeof reader}, .game = "own", .platform = "ps1", .format = "x", .tags = "",
                                       .match = "*.X", .produces = 1, .read = never_read};
    assert(pe_imp_add_game("own", "Own", "Own") == 0 && pe_imp_add_reader(&reader) == 0);
    void *obj = NULL;
    char no[160] = "";
    assert(pe_re_imp_catalog_load("no-such-store", "own:room/00", 0, &obj, no, sizeof no) != 0 && s_load_calls == 1);
    assert(pe_re_imp_catalog_load("store", "ow:room/00", 0, &obj, no, sizeof no) == 0 && s_load_calls == 2);
    assert(pe_re_imp_catalog_load("store", "owner:room/00", 0, &obj, no, sizeof no) == 0 && s_load_calls == 3);
    assert(pe_re_imp_catalog_load("store", "own", 0, &obj, no, sizeof no) == 0 && s_load_calls == 4);

    PeImpAsset *assets = NULL;
    PeImpDiscSource src[2];
    PeImpModel m = {0};
    PeImpAnimation a = {0};
    PeImpSound *snd = NULL;
    PeImpSong *sng = NULL;
    PeImpImageSet *img = NULL;
    char buf[64];
    int life = 0, power = 0;

    assert(pe_re_imp_catalog_assets("store", "game", &assets) == 0 && s_assets_calls == 1);
    assert(pe_re_imp_catalog_disc_sources("store", "id", 1, src, 2, NULL, 0) == 0 && s_sources_calls == 1);
    pe_re_imp_catalog_release();
    assert(s_release_calls == 1);
    assert(pe_re_imp_catalog_model("store", "id", &m, NULL, 0) == 0 && s_model_calls == 1);
    assert(pe_re_imp_catalog_animation("store", "id", &a, NULL, 0) == 0 && s_anim_calls == 1);
    assert(pe_re_imp_catalog_sound("store", "id", &snd, NULL, 0) == 0 && s_sound_calls == 1);
    assert(pe_re_imp_catalog_song("store", "id", &sng, NULL, 0) == 0 && s_song_calls == 1);
    assert(pe_re_imp_catalog_imageset("store", "id", &img, NULL, 0) == 0 && s_imageset_calls == 1);
    pe_re_imp_model_free(&m);
    pe_re_imp_animation_free(&a);
    assert(s_model_free_calls == 1 && s_anim_free_calls == 1);
    assert(pe_re_imp_enemy_kind_asset("game", 0x10, buf, sizeof buf) == 0 && !strcmp(buf, "game:enemy/em10") && s_kind_calls == 1);
    assert(pe_re_imp_enemy_body("game:enemy/em10") == PE_IMP_ENEMY_FLYER && s_body_calls == 1);
    assert(pe_re_imp_enemy_starts("game:enemy/em10") == NULL && s_starts_calls == 1);
    (void)pe_re_imp_enemy_move_hints("game:enemy/em10");
    assert(s_hints_calls == 1);
    assert(pe_re_imp_enemy_cues("game:enemy/em10") == NULL && s_cues_calls == 1);
    assert(pe_re_imp_enemy_strength("game:enemy/em10", &life, &power) == 0 && life == 100 && power == 20 && s_str_calls == 1);
    assert(pe_re_imp_enemy_next_form("game:enemy/em10", buf, sizeof buf) == -1 && s_next_calls == 1);

    pe_re_import_set_kit(NULL);
    assert(!pe_re_import_shared());
    puts("pe_re_import_test: OK");
    return 0;
}
