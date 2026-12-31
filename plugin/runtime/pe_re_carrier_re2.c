/* RE2's people a young G comes out of (pe_re_carrier.h), by the numbers of SPL_SP.C's Spl_sp40_00 (Irons, Id 0x40) and Spl_sp44_00 (Ben, Ids 0x44 and 0x46, 3-01), which SPL.C's Spl_Sp_Move runs for Routine_0 8 and
 * Routine_1 0; EM27.C's Em27_mv03 gives that order as the young is let out (pe_re_young_scene_re2.c). RE-Play's own
 * tables of them.
 *
 * Case 0: the room's move 0, the young's carrier's parts 0 and its chest (Irons's 16, Ben's 15: the root's twin, shown
 * now) at weight 512 of a key shape (Irons's Blk[1], Ben's Blk[0]), and blood at part 0 twice (Esp_call 6000, ahead and
 * behind). Case 1, by the move's frame: below 42, every 4th frame blood ahead (0x10BB8) and behind (5000) further down
 * and in each time, and a shake that adds 200 for 2 frames and takes 80 for 4 (Timer2 from 5); at 40 and 50 the body
 * repainted (pe_re_repaint_re2.c); past 50 the weight goes up 200 a frame to 4096; from 36 to 54 every 4th frame blood
 * 0x21770; at 70 the young (G.pEnemy[3]) is set to step 5. Case 2, Irons's only: Timer0 from 150 down; at 130 and at
 * the end the young's step goes up one, and between 97 and 129 the weight swells and shrinks, with blood 0x20FA0 at 120,
 * 128 and 136. Ben's case 2 starts the same count and his case 3 does nothing with it.
 * Spl_in40, Spl_in44: placed with Type 0x200, the young is out already: weights at 4096 and the chest shown, and Ben's
 * Type takes 0x100 (wounded, Spl_chenge05); Irons's 0x200 is his own repaint (Spl_chenge08). Not here: their Be_flg
 * 0x8000 on parts 9 to 11 (Irons), which only marks parts a mirror's view checks (MD_SUB.C Mirror_parts_view_ck). */
#include "pe_re_game_re2.h"
#include "pe_re_repaint_re2.h"

#define BLOOD(f, t, ev, bit_, turn_, x, y, z, py, pz) \
    {.from = (f), .to = (t), .every = (ev), .what = PE_RE_CARRIER_BLOOD, .bit = (bit_), .turn = (turn_), \
     .at = {(x), (y), (z)}, .per = {0, (py), (pz)}}
#define BEAT(f, t, ev, last, what_, by_) {.from = (f), .to = (t), .every = (ev), .lasting = (last), .what = (what_), .by = (by_)}
#define OPENING \
    BLOOD(0, 0, 0, 6000, 0, 200, -400, -200, 0, 0), \
    BLOOD(0, 0, 0, 6000, 0x800, 150, -350, -200, 0, 0), \
    BLOOD(0, 41, 4, 0x10BB8, 0, 200, -400, -200, 30, 15), \
    BLOOD(0, 41, 4, 5000, 0x800, 100, -350, -200, 25, 15), \
    BEAT(0, 41, 6, 2, PE_RE_CARRIER_WEIGHT, 200), \
    BEAT(2, 41, 6, 4, PE_RE_CARRIER_WEIGHT, -80), \
    BEAT(40, 40, 0, 0, PE_RE_CARRIER_PAINT, 1), \
    BEAT(50, 50, 0, 0, PE_RE_CARRIER_PAINT, 2), \
    BEAT(51, PE_RE_CARRIER_NO_FRAME, 0, 0, PE_RE_CARRIER_FILL, 200), \
    BLOOD(36, 54, 4, 0x21770, 0, 0, 0, 0, 0, 0), \
    BEAT(70, 70, 0, 0, PE_RE_CARRIER_SIGNAL, 5)
enum { CLIP_BEATS = 11 };

static const PeReCarrierBeat k_irons_beats[] = {
    OPENING,
    BEAT(130, 130, 0, 0, PE_RE_CARRIER_NUDGE, 1),
    BEAT(120, 129, 0, 0, PE_RE_CARRIER_WEIGHT, 100),
    BEAT(114, 118, 0, 0, PE_RE_CARRIER_WEIGHT, -200),
    BEAT(103, 112, 0, 0, PE_RE_CARRIER_WEIGHT, 80),
    BEAT(97, 101, 0, 0, PE_RE_CARRIER_WEIGHT, -160),
    BLOOD(120, 136, 8, 0x20FA0, 0, 0, 0, 0, 0, 0),
    BEAT(0, 0, 0, 0, PE_RE_CARRIER_NUDGE, 1)
};
static const PeReCarrierBeat k_ben_beats[] = {OPENING};

static const PeReCarrierRule k_irons = {
    .part = {0, 16}, .block = 1, .clip = 0, .inside = 3, .shows = 16, .first_weight = 512,
    .countdown = 150, .opened = 0x200,
    .beats = CLIP_BEATS, .after = (uint8_t)(sizeof k_irons_beats / sizeof *k_irons_beats - CLIP_BEATS), .beat = k_irons_beats,
    .paint = {&pe_re2_irons_opening[0], &pe_re2_irons_opening[1]}
};
static const PeReCarrierRule k_ben = {
    .part = {0, 15}, .block = 0, .clip = 0, .inside = 3, .shows = 15, .first_weight = 512,
    .opened = 0x200, .opened_adds = 0x100,
    .beats = CLIP_BEATS, .beat = k_ben_beats,
    .paint = {&pe_re2_ben_opening[0], &pe_re2_ben_opening[1]}
};

const PeReCarrierRule *pe_re2_carrier(unsigned kind) {
    return kind == 0x40 ? &k_irons : kind == 0x44 || kind == 0x46 ? &k_ben : NULL;
}
