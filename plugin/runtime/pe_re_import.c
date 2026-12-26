/* See pe_re_import.h. */
#include "pe_re_import.h"

#include <string.h>

static const PeImportKit *s_kit;

void pe_re_import_set_kit(const PeImportKit *kit) {
    s_kit = kit && kit->struct_size >= sizeof *kit ? kit : NULL;
}

int pe_re_import_shared(void) { return s_kit != NULL; }
const PeImportKit *pe_re_import_kit(void) { return s_kit; }

/* The types belong to both libraries: the game's refuses those its own readers brought already. */
int pe_re_imp_add_type(const PeImpTypeOps *ops) {
    if (s_kit && s_kit->add_type) s_kit->add_type(ops);
    return pe_imp_add_type(ops);
}

/* Whether the plugin has readers of its own for the game an asset is of. They are compiled; the game's
 * library may have the same ones from an add-on, which it interprets a hundred times slower, one file at a time. */
static int reads_itself(const char *asset_id) {
    const char *colon = strchr(asset_id, ':');
    const size_t len = colon ? (size_t)(colon - asset_id) : 0;
    for (int i = 0; len && i < pe_imp_readers(); i++) {
        const char *game = pe_imp_reader(i)->game;
        if (strlen(game) == len && !strncmp(game, asset_id, len)) return 1;
    }
    return 0;
}

int pe_re_imp_catalog_load(const char *root, const char *asset_id, uint32_t type, void **obj, char *why, size_t n) {
    return s_kit && s_kit->catalog_load && !reads_itself(asset_id) ? s_kit->catalog_load(root, asset_id, type, obj, why, n)
                                                                   : pe_imp_catalog_load(root, asset_id, type, obj, why, n);
}

int pe_re_imp_catalog_assets(const char *root, const char *game, PeImpAsset **out) {
    return s_kit && s_kit->catalog_assets ? s_kit->catalog_assets(root, game, out)
                                          : pe_imp_catalog_assets(root, game, out);
}

int pe_re_imp_catalog_disc_sources(const char *root, const char *asset_id, uint32_t type,
                                   PeImpDiscSource *out, int max, char *why, size_t n) {
    return s_kit && s_kit->catalog_disc_sources ? s_kit->catalog_disc_sources(root, asset_id, type, out, max, why, n)
                                                : pe_imp_catalog_disc_sources(root, asset_id, type, out, max, why, n);
}

void pe_re_imp_catalog_release(void) {
    if (s_kit && s_kit->catalog_release) s_kit->catalog_release();
    else pe_imp_catalog_release();
}

int pe_re_imp_catalog_model(const char *root, const char *asset_id, PeImpModel *m, char *why, size_t n) {
    return s_kit && s_kit->catalog_model ? s_kit->catalog_model(root, asset_id, m, why, n)
                                         : pe_imp_catalog_model(root, asset_id, m, why, n);
}

int pe_re_imp_catalog_animation(const char *root, const char *asset_id, PeImpAnimation *a, char *why, size_t n) {
    return s_kit && s_kit->catalog_animation ? s_kit->catalog_animation(root, asset_id, a, why, n)
                                             : pe_imp_catalog_animation(root, asset_id, a, why, n);
}

int pe_re_imp_catalog_sound(const char *root, const char *asset_id, PeImpSound **sound, char *why, size_t n) {
    return s_kit && s_kit->catalog_sound ? s_kit->catalog_sound(root, asset_id, sound, why, n)
                                         : pe_imp_catalog_sound(root, asset_id, sound, why, n);
}

int pe_re_imp_catalog_song(const char *root, const char *asset_id, PeImpSong **song, char *why, size_t n) {
    return s_kit && s_kit->catalog_song ? s_kit->catalog_song(root, asset_id, song, why, n)
                                        : pe_imp_catalog_song(root, asset_id, song, why, n);
}

int pe_re_imp_catalog_imageset(const char *root, const char *asset_id, PeImpImageSet **set, char *why, size_t n) {
    return s_kit && s_kit->catalog_imageset ? s_kit->catalog_imageset(root, asset_id, set, why, n)
                                            : pe_imp_catalog_imageset(root, asset_id, set, why, n);
}

void pe_re_imp_model_free(PeImpModel *m) {
    if (s_kit && s_kit->model_free) s_kit->model_free(m);
    else pe_imp_model_free(m);
}

void pe_re_imp_animation_free(PeImpAnimation *a) {
    if (s_kit && s_kit->animation_free) s_kit->animation_free(a);
    else pe_imp_animation_free(a);
}

int pe_re_imp_enemy_kind_asset(const char *game, unsigned kind, char *asset_id, size_t n) {
    return s_kit && s_kit->enemy_kind_asset ? s_kit->enemy_kind_asset(game, kind, asset_id, n)
                                            : pe_imp_enemy_kind_asset(game, kind, asset_id, n);
}

PeImpEnemyBody pe_re_imp_enemy_body(const char *asset_id) {
    return s_kit && s_kit->enemy_body ? s_kit->enemy_body(asset_id) : pe_imp_enemy_body(asset_id);
}

const PeImpEnemyStart *pe_re_imp_enemy_starts(const char *asset_id) {
    return s_kit && s_kit->enemy_starts ? s_kit->enemy_starts(asset_id) : pe_imp_enemy_starts(asset_id);
}

PeImpEnemyMoveHints pe_re_imp_enemy_move_hints(const char *asset_id) {
    return s_kit && s_kit->enemy_move_hints ? s_kit->enemy_move_hints(asset_id) : pe_imp_enemy_move_hints(asset_id);
}

const PeImpEnemyCues *pe_re_imp_enemy_cues(const char *asset_id) {
    return s_kit && s_kit->enemy_cues ? s_kit->enemy_cues(asset_id) : pe_imp_enemy_cues(asset_id);
}

int pe_re_imp_enemy_strength(const char *asset_id, int *life, int *power) {
    return s_kit && s_kit->enemy_strength ? s_kit->enemy_strength(asset_id, life, power)
                                          : pe_imp_enemy_strength(asset_id, life, power);
}

int pe_re_imp_enemy_next_form(const char *asset_id, char *out, size_t size) {
    return s_kit && s_kit->enemy_next_form ? s_kit->enemy_next_form(asset_id, out, size)
                                           : pe_imp_enemy_next_form(asset_id, out, size);
}
