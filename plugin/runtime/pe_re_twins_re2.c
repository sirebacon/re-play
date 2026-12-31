/* RE2's people whose parts turn into twins (pe_re_twins.h). */
#include "pe_re_game_re2.h"

/* Marvin (Id 0x4A), bitten, turns in 2-02: SPL.C Spl_mv4a runs Spl_chenge00 each frame, which while Type has 0x200
 * fades the seven parts of SPL_TBL.H's Em4a_zobiparts_tbl into their zombie twins together, a step of 1 a frame
 * (Poly_rgb's 0x10101) from 0 to 0x40, where they change places, and on down to 0: 127 frames. The twin layer is
 * see-through, added to what is behind it (Spl_in4a: Late_set 1, Attribute 2), and is the part's own colour once it
 * is whole; Spl_chenge01 keeps each twin where its part is. Spl_in4a: placed with Type 0x100 or 0x200, he is a
 * zombie from the start, and the bits are cleared. */
static const PeReTwinRule k_marvin = {
    .pairs = 7,
    .part = {0x08, 0x0C, 0x0D, 0x0E, 0x09, 0x0A, 0x0B},
    .twin = {0x11, 0x12, 0x0F, 0x13, 0x14, 0x15, 0x16},
    .full = 0x80, .half = 0x40, .step = 1,
    .blend = 0x20,                                         /* abr 1: B + F */
    .turns = 0x200, .placed_turned = 0x300,
};

const PeReTwinRule *pe_re2_twins(unsigned kind) {
    return kind == 0x4A ? &k_marvin : NULL;
}
