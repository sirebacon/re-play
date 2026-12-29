/* The imported game's own item pictures in PE's item lists (the bag, the battle's items, the equipment), in the place
 * of PE's icon for the row. PE draws the icon and then says which row it is (PE_HOOK_EQUIP_ROW); its sprite, the last
 * thing in the menu's draw list, is made a textured quad on the picture there. Game-neutral. Main thread only. */
#ifndef PE_RE_ROW_ICON_H
#define PE_RE_ROW_ICON_H

#include <stdint.h>

struct RenderNativeTag;

enum { PE_RE_ROW_PIC_W = 17, PE_RE_ROW_PIC_H = 13 };   /* 4:3 as RE2's pictures, in PE's 18 x 14 place for one */

/* A picture held in texture memory: its page word, first texel and size. */
typedef struct PeReRowPic { uint16_t tpage; uint8_t u, v, w, h; } PeReRowPic;

/* `entry`: the menu's ordering table entry, PE's icon drawn last. 1 with the icon now showing `pic`; 0, and nothing
 * touched, when what was drawn last is no such sprite. */
int pe_re_row_icon_swap(struct RenderNativeTag *entry, const PeReRowPic *pic);

/* The row just drawn is `item` of `game`: its picture in the icon's place. 0 leaves PE's icon: the game has none for it,
 * it isn't imported, or there is no texture memory for it. */
int pe_re_row_icon_draw(const char *game, uint16_t item);
/* Lets go of every picture (the game stops). */
void pe_re_row_icon_forget(void);

#endif
