#ifndef PE_RE_IMPORT_H
#define PE_RE_IMPORT_H
/* Shared import library service ("pe.import"): lets a native plugin use the game's single import
 * registry and store (populated by WASM add-ons) instead of keeping a second copy of the import
 * library and game readers. When running on a host without "pe.import", every call falls back to
 * the compiled-in import library. Game-neutral and host-free. */
#include <stddef.h>
#include <stdint.h>

#include "pe_imp.h"
#include "pe_imp_enemy.h"

#define PE_IMPORT_KIT "pe.import"
#define PE_IMPORT_KIT_VERSION 1

typedef struct PeImportKit {
    uint32_t struct_size;
    int (*add_type)(const PeImpTypeOps *ops);
    int (*catalog_load)(const char *root, const char *asset_id, uint32_t type, void **obj, char *why, size_t n);
    int (*catalog_assets)(const char *root, const char *game, PeImpAsset **out);
    int (*catalog_disc_sources)(const char *root, const char *asset_id, uint32_t type,
                                PeImpDiscSource *out, int max, char *why, size_t n);
    void (*catalog_release)(void);
    int (*catalog_model)(const char *root, const char *asset_id, PeImpModel *m, char *why, size_t n);
    int (*catalog_animation)(const char *root, const char *asset_id, PeImpAnimation *a, char *why, size_t n);
    int (*catalog_sound)(const char *root, const char *asset_id, PeImpSound **sound, char *why, size_t n);
    int (*catalog_song)(const char *root, const char *asset_id, PeImpSong **song, char *why, size_t n);
    int (*catalog_imageset)(const char *root, const char *asset_id, PeImpImageSet **set, char *why, size_t n);
    void (*model_free)(PeImpModel *m);
    void (*animation_free)(PeImpAnimation *a);
    int (*enemy_kind_asset)(const char *game, unsigned kind, char *asset_id, size_t n);
    PeImpEnemyBody (*enemy_body)(const char *asset_id);
    const PeImpEnemyStart *(*enemy_starts)(const char *asset_id);
    PeImpEnemyMoveHints (*enemy_move_hints)(const char *asset_id);
    const PeImpEnemyCues *(*enemy_cues)(const char *asset_id);
    int (*enemy_strength)(const char *asset_id, int *life, int *power);
    int (*enemy_next_form)(const char *asset_id, char *out, size_t size);
} PeImportKit;

/* Bind the host's "pe.import" service (NULL or too-small struct_size falls back to the local copy). */
void pe_re_import_set_kit(const PeImportKit *kit);
/* 1 when bound to the host's shared import library, 0 when using the fallback copy. */
int pe_re_import_shared(void);
const PeImportKit *pe_re_import_kit(void);

int pe_re_imp_add_type(const PeImpTypeOps *ops);
int pe_re_imp_catalog_load(const char *root, const char *asset_id, uint32_t type, void **obj, char *why, size_t n);
int pe_re_imp_catalog_assets(const char *root, const char *game, PeImpAsset **out);
int pe_re_imp_catalog_disc_sources(const char *root, const char *asset_id, uint32_t type,
                                   PeImpDiscSource *out, int max, char *why, size_t n);
void pe_re_imp_catalog_release(void);
int pe_re_imp_catalog_model(const char *root, const char *asset_id, PeImpModel *m, char *why, size_t n);
int pe_re_imp_catalog_animation(const char *root, const char *asset_id, PeImpAnimation *a, char *why, size_t n);
int pe_re_imp_catalog_sound(const char *root, const char *asset_id, PeImpSound **sound, char *why, size_t n);
int pe_re_imp_catalog_song(const char *root, const char *asset_id, PeImpSong **song, char *why, size_t n);
int pe_re_imp_catalog_imageset(const char *root, const char *asset_id, PeImpImageSet **set, char *why, size_t n);
void pe_re_imp_model_free(PeImpModel *m);
void pe_re_imp_animation_free(PeImpAnimation *a);
int pe_re_imp_enemy_kind_asset(const char *game, unsigned kind, char *asset_id, size_t n);
PeImpEnemyBody pe_re_imp_enemy_body(const char *asset_id);
const PeImpEnemyStart *pe_re_imp_enemy_starts(const char *asset_id);
PeImpEnemyMoveHints pe_re_imp_enemy_move_hints(const char *asset_id);
const PeImpEnemyCues *pe_re_imp_enemy_cues(const char *asset_id);
int pe_re_imp_enemy_strength(const char *asset_id, int *life, int *power);
int pe_re_imp_enemy_next_form(const char *asset_id, char *out, size_t size);

#endif
