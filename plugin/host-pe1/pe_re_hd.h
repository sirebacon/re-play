#ifndef PE_RE_HD_H
#define PE_RE_HD_H
/* HD room pictures in the PE1 host (plugin/docs/HD_PACKS.md). When an installed HD pack has the shown room
 * camera's picture, the picture's quads (backdrop and foreground masks) are drawn as 16x16 pieces, each
 * with its HD tile selected on the GPU by the game's pe.hd service; every pixel whose native texel differs
 * from the picture that was installed shows the native pixel. With no pack, a game without the service, or
 * a draw that isn't a plain piece of the picture, the native quad is linked unchanged. Display only. */
#include <stddef.h>
#include <stdint.h>

#include "pe1/render_packets.h"
#include "pe1/render_prim.h"

/* Whether this game can draw HD pictures at all. */
int pe_re_hd_can_draw(void);
/* 1 when one would show now, or 0 and why not. */
int pe_re_hd_why_not(char *why, size_t n);
/* Once, before the packs are used: the game's WebP reader. */
void pe_re_hd_start(void);
/* The room camera's picture was put in texture memory at (vram_x, vram_y), w x h 15-bit texels:
 * find its HD version (room_id is the store's "<game>:room/<name>"). `pix` stays there until the next
 * picture or pe_re_hd_clear. */
void pe_re_hd_picture(const char *room_id, int camera, const uint16_t *pix, int w, int h, int vram_x, int vram_y);
/* The packs or the switch changed: look for the shown picture's HD version again. */
void pe_re_hd_again(void);
/* The picture went away (another picture, a movie, the room hidden). */
void pe_re_hd_clear(void);
/* Vertical scroll offset (VRAM rows shifted down) for the room picture; 0 when not scrolling. */
void pe_re_hd_set_scroll(int rows);
/* Full-screen overlay picture drawn over the game at (vram_x, vram_y), w x h 15-bit texels.
 * Looked up as PE_HD_PICTURE under `game` / `key`; kept separately from the room picture. */
void pe_re_hd_overlay(const char *game, const char *key, const uint16_t *pix, int w, int h, int vram_x, int vram_y);
/* Remove the active overlay picture and resume the room picture. */
void pe_re_hd_overlay_clear(void);
/* Start a frame's drawing in `slot` (0 or 1); `allowed` 0 when this frame draws other texels where the
 * picture is (line moves). 1 when HD pieces will be used this frame. */
int pe_re_hd_begin(int slot, int allowed);
/* Link `quad` (a piece of the installed picture) into `entry`, as HD pieces when it can be. */
void pe_re_hd_link(RenderNativeTag *entry, int slot, RenderTexturedQuad *quad);
/* Whether the picture shown now has an HD version, for the log and tests. */
int pe_re_hd_ready(void);

#endif
