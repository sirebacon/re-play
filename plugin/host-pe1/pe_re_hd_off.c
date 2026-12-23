/* HD room pictures, off: they load through the game's HD packs (pe_hd_host.h), which are on RE-Play's
 * old branch of the game but not in a release, and not in the kit. Rooms draw their own pictures.
 * host-pe1/off/pe_re_hd.c is the real one, for when the game has HD packs again. */
#include "pe_re_hd.h"

void pe_re_hd_picture(const char *room_id, int camera, const uint16_t *pix, int w, int h, int vram_x, int vram_y) {
    (void)room_id, (void)camera, (void)pix, (void)w, (void)h, (void)vram_x, (void)vram_y;
}
void pe_re_hd_clear(void) {}
int pe_re_hd_begin(int slot, int allowed) { (void)slot, (void)allowed; return 0; }
void pe_re_hd_link(RenderNativeTag *entry, int slot, RenderTexturedQuad *quad) {   /* the room's own quad, as the real one with no pack */
    (void)slot;
    quad->tag.address = entry->address;
    entry->address = (uintptr_t)&quad->tag;
}
int pe_re_hd_ready(void) { return 0; }
