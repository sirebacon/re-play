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

#endif
