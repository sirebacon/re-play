/* The first page of PE's menu while somebody else is played (ReHost.stand_in_look): her own portrait and name in Aya's
 * place, and none of what is only Aya's: the level, the Bonus Points and the stats. What she holds and wears stays.
 * PE draws the page (Menu_DrawStatusPanel, Menu_DrawBonusPointSlotValue, Menu_DrawStatsList); its packets are changed
 * in the finished draw list, found by Aya's portrait. Game-neutral. Main thread only. */
#ifndef PE_RE_STATUS_PAGE_H
#define PE_RE_STATUS_PAGE_H

#include <stdint.h>

struct RenderNativeTag;

typedef struct PeReFacePic { uint16_t tpage; uint8_t u, v, w, h; } PeReFacePic;   /* in texture memory; w 0: none */

/* The list from `order` on, for one of the two draw buffers. 1 when the page was in it and is hers now. */
int pe_re_status_page_change(struct RenderNativeTag *order, int buffer, const char *name, const PeReFacePic *face);

/* Who is played (ReHost.stand_in_look), NULL for Aya. Sent every frame. */
void pe_re_status_page_look(const char *name, const char *picture, const uint8_t at[5]);
void pe_re_status_page_hooks(void);
void pe_re_status_page_leave(void);

#endif
