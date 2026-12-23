/* HD room pictures, off: RE-Play finds them itself (pe_hd_host.h), but the game has no way for a mod to
 * draw them yet. Rooms draw their own pictures. host-pe1/off/pe_re_hd.c is the real one, as it was on
 * RE-Play's old branch of the game, for when it does. */
#include "pe_re_hd.h"

int pe_re_hd_can_draw(void) { return 0; }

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
