#ifndef PE_HD_HOST_H
#define PE_HD_HOST_H
/* The desktop host's side of HD packs (pe_hd_pack.h): where they are found and reading their pictures.
 * Uses SDL; game-neutral.
 *
 * Packs are found in, best first by each pack's priority:
 *   PE_HD_PACKS   folders, separated by ';' (and ':' outside Windows); each a pack or a folder of packs
 *   hd-packs/     beside the preferences (pe_mod_path)
 *
 * Whatever is wrong with a pack or a file of it, the caller is told there is no HD picture and keeps the
 * original. Main thread only. */
#include <stddef.h>
#include <stdint.h>

#include "pe_hd_pack.h"
#include "pe_image.h"

/* Open the packs (again) and log what was found: the number serving something. */
int pe_hd_host_open(void);
/* Every HD picture on or off; on at first. Off, nothing is found. */
void pe_hd_host_set_on(int on);
int pe_hd_host_on(void);
/* A game's asset in HD, as RGBA32: 1 and *out (free out->rgba), or 0: keep the original. A file that is
 * missing or can't be read is logged once and not tried again until the packs are opened again. */
int pe_hd_host_picture(const char *game, PeHdKind kind, const char *key, PeImage *out);
/* Any picture file the packs could hold, as RGBA32: 0 and out->rgba malloc'd, or -1 with why. */
int pe_hd_host_file(const char *path, PeImage *out, char *why, size_t n);
/* Reads a sort of picture SDL doesn't (WebP), from the game when it can: 0 and out->rgba malloc'd, or -1.
 * NULL: none. */
typedef int (*PeHdDecode)(const uint8_t *data, size_t size, PeImage *out);
void pe_hd_host_set_webp(PeHdDecode decode);
/* One line on what was found, for a menu. */
void pe_hd_host_text(char *out, size_t n);
/* Add a user-picked HD pack folder (saved in hd-packs/roots.txt) and rescan: returns serving count. */
int pe_hd_host_add_root(const char *dir);
/* Clear all saved extra HD pack folders (hd-packs/roots.txt) and rescan: returns serving count. */
int pe_hd_host_clear_roots(void);
/* Per-pack enable/disable (persisted in hd-packs/disabled.txt): 0, or -1 if unknown id. */
int pe_hd_host_set_pack_enabled(const char *id, int on);
/* 1 if pack `index` is enabled, 0 if disabled or out of range. */
int pe_hd_host_pack_enabled(int index);
/* Dynamic game list discovered from all installed packs (zero hardcoded game names). */
int pe_hd_host_game_count(void);
const char *pe_hd_host_game_id(int game_index);
/* Per-game master toggle (persisted in hd-packs/disabled-games.txt): 1 enabled (default), 0 disabled. */
int pe_hd_host_set_game_enabled(const char *game, int on);
int pe_hd_host_game_enabled(const char *game);
/* Packs filtered to `game` (NULL = all packs): count and mapping from filtered slot -> global pack index. */
int pe_hd_host_game_pack_count(const char *game);
int pe_hd_host_game_pack_index(const char *game, int pos);
/* Label for pack `index` in a per-pack menu selector: "<name> [<games>]". */
void pe_hd_host_pack_label(int index, char *out, size_t n);
/* Details line for pack `index`: games, file count, priority, or problem. */
void pe_hd_host_pack_about(int index, char *out, size_t n);

#endif
