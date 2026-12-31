/* Aya's left hand with fingers, for a scene that shows it close. Her model's hand is a mitt whose faces all sample one
 * texel of skin; here they sample a small picture of a hand made from that colour. Her model's own data is the game's:
 * only the faces' texture words change, and they are put back. A skin with a painted hand of its own is left alone. */
#ifndef PE_RE_AYA_HAND_H
#define PE_RE_AYA_HAND_H
#include <stdint.h>
#include "pe1/render_object.h"

enum { PE_RE_HAND_TEXELS = 128 };               /* across and down */
/* The picture, 15-bit, over the hand's own frame (across it, and down its fingers); 0: clear, round the fingertips */
void pe_re_aya_hand_picture(uint16_t skin, uint16_t out[PE_RE_HAND_TEXELS * PE_RE_HAND_TEXELS]);

/* Before `object` is drawn into this frame's list: her hand `part` with fingers */
void pe_re_aya_hand_on(RenderObjectEntity *object, int part);
void pe_re_aya_hand_off(const RenderObjectEntity *object);   /* as it was; `object`: hers now, or NULL */
#endif
