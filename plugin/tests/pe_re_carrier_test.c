/* People something comes out of (pe_re_carrier.h) and RE2's Irons and Ben (pe_re_carrier_re2.c), by the frames of
 * SPL_SP.C's Spl_sp40_00 and Spl_sp44_00. Synthetic: no disc. */
#include <stdio.h>
#include <string.h>
#include "pe_re_game_re2.h"
#include "pe_re_repaint_re2.h"
#include "pe_re_shape_re2.h"
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); return 1; } } while (0)

typedef struct {
    unsigned bloods, by_bit[4], inside_slot;
    int step, last_ofs[3];
    uint32_t last_bit;
    int last_turn;
} Room;
static void blood(void *ctx, unsigned part, const int ofs[3], uint32_t bit, int turn) {
    Room *r = ctx;
    (void)part;
    r->bloods++;
    r->by_bit[bit == 6000 ? 0 : bit == 0x10BB8 ? 1 : bit == 5000 ? 2 : 3]++;
    if (bit == 5000) memcpy(r->last_ofs, ofs, sizeof r->last_ofs), r->last_bit = bit, r->last_turn = turn;   /* behind */
}
static int inside(void *ctx, unsigned slot, int set, int by) {
    Room *r = ctx;
    r->inside_slot = slot;
    r->step = set >= 0 ? set : r->step + by;
    return r->step;
}

enum { CLIP = 80 };   /* frames in the room's move, a stand-in for the disc's */

int main(void) {
    const PeReGamePack *pack = pe_re_game_pack("re2");
    CHECK(pack && pack->carrier && pack->carrier(0x40) == pe_re2_carrier(0x40) && pack->carrier(0x44) && !pack->carrier(0x45));
    CHECK(pe_re2_carrier(0x46) == pe_re2_carrier(0x44) && !pe_re2_carrier(0x41));
    CHECK(pe_re2_shape_kind(0x40) && pe_re2_shape_kind(0x44) && pe_re2_shape_kind(0x46) && !pe_re2_shape_kind(0x45));

    /* Irons: part 0 and 16 on Blk[1] */
    PeReCarrier c;
    PeReShape s;
    Room room = {.step = 2};
    const PeReCarrierHost h = {&room, blood, inside};
    memset(&s, 0, sizeof s);
    pe_re_carrier_reset(&c, pe_re2_carrier(0x40));
    uint16_t type = 0x0004;
    CHECK(!pe_re_carrier_place(&c, &s, &type) && type == 0x0004 && !pe_re_carrier_shown(&c) && !s.on);
    CHECK(!pe_re_carrier_place(&c, &s, &type));                               /* once only */
    pe_re_carrier_begin(&c, &s);
    CHECK(s.on && s.weight[0][1] == 512 && s.weight[16][1] == 512 && pe_re_carrier_shown(&c) && !pe_re_carrier_paint(&c));
    for (unsigned f = 0; f < CLIP; f++) {
        const int16_t before = s.weight[0][1];
        CHECK(pe_re_carrier_step(&c, &s, f, f == CLIP - 1, &h));
        const int16_t by = (int16_t)(s.weight[0][1] - before);
        if (f < 42) CHECK(by == (f % 6 < 2 ? 200 : -80));                    /* Timer2's shake */
        if (f == 41) CHECK(s.weight[0][1] == 512 + 7 * 80);
        if (f >= 42 && f <= 50) CHECK(!by);
        if (f == 39) CHECK(!pe_re_carrier_paint(&c));
        if (f == 40) CHECK(pe_re_carrier_paint(&c) == &pe_re2_irons_opening[0]);
        if (f == 50) CHECK(pe_re_carrier_paint(&c) == &pe_re2_irons_opening[1]);
        if (f == 65) CHECK(!c.full && s.weight[0][1] == 1072 + 15 * 200);
        if (f == 66) CHECK(c.full && s.weight[0][1] == 4096 && s.weight[16][1] == 4096);
        if (f == 69) CHECK(room.step == 2);
        if (f == 70) CHECK(room.step == 5 && room.inside_slot == 3);         /* G.pEnemy[3]->Routine_2 = 5 */
        if (f == 41) CHECK(room.last_bit == 5000 && room.last_ofs[1] == -350 + 10 * 25 && room.last_ofs[2] == -200 + 10 * 15 &&
                           room.last_turn == 0x800);
    }
    CHECK(room.by_bit[0] == 2 && room.by_bit[1] == 11 && room.by_bit[2] == 11 && room.by_bit[3] == 5);
    CHECK(c.phase == PE_RE_CARRIER_COUNTING && c.count == 150);
    /* Irons's case 2 and 3: Timer0 from 150 to 0 */
    unsigned counts = 0;
    room.step = 6;                                                            /* the young is out (Em27_mv03 step 6) */
    for (; c.phase == PE_RE_CARRIER_COUNTING && counts < 400; counts++) {
        const unsigned t = c.count;
        const int16_t before = s.weight[0][1];
        pe_re_carrier_step(&c, &s, 0, 0, &h);
        const int16_t by = (int16_t)(s.weight[0][1] - before);
        CHECK(by == (t >= 120 && t <= 129 ? 100 : t >= 114 && t <= 118 ? -200 : t >= 103 && t <= 112 ? 80 :
                     t >= 97 && t <= 101 ? -160 : 0));
        if (t == 130) CHECK(room.step == 7);
        if (t == 129) CHECK(room.step == 7);
    }
    CHECK(counts == 151 && c.phase == PE_RE_CARRIER_OVER && room.step == 8 && s.weight[0][1] == 4096);
    CHECK(room.by_bit[3] == 5 + 3);                                           /* 0x20FA0 at 120, 128, 136 */
    CHECK(!pe_re_carrier_step(&c, &s, 0, 0, &h) && pe_re_carrier_paint(&c) == &pe_re2_irons_opening[1]);

    /* the two stages repaint what Spl_sp40_00 lists at frames 40 and 50 */
    uint8_t du, dv;
    CHECK(pe_re_repaint_face(&pe_re2_irons_opening[0], 0, 0, 0, &du, &dv) && !pe_re_repaint_face(&pe_re2_irons_opening[0], 8, 0, 0, &du, &dv));
    CHECK(pe_re_repaint_face(&pe_re2_irons_opening[1], 0, 0, 0, &du, &dv) && pe_re2_irons_opening[1].page == 2 &&
          pe_re2_irons_opening[1].palette == 2 && !pe_re2_irons_opening[1].mark);
    CHECK(pe_re_repaint_face(&pe_re2_ben_opening[0], 9, 0, 0, &du, &dv) && pe_re_repaint_face(&pe_re2_ben_opening[0], 0, 1, 0, &du, &dv));

    /* Ben: parts 0 and 15 on Blk[0]; his case 2 counts and case 3 does nothing */
    memset(&s, 0, sizeof s);
    memset(&room, 0, sizeof room);
    room.step = 2;
    pe_re_carrier_reset(&c, pe_re2_carrier(0x44));
    type = 0;
    CHECK(!pe_re_carrier_place(&c, &s, &type));
    pe_re_carrier_begin(&c, &s);
    CHECK(s.weight[0][0] == 512 && s.weight[15][0] == 512 && !s.weight[0][1]);
    for (unsigned f = 0; f < CLIP; f++) pe_re_carrier_step(&c, &s, f, f == CLIP - 1, &h);
    CHECK(c.phase == PE_RE_CARRIER_OVER && room.step == 5 && s.weight[0][0] == 4096 && s.weight[15][0] == 4096);
    CHECK(pe_re_carrier_paint(&c) == &pe_re2_ben_opening[1]);

    /* Spl_in40, Spl_in44: placed with Type 0x200, it is out already */
    memset(&s, 0, sizeof s);
    pe_re_carrier_reset(&c, pe_re2_carrier(0x46));
    type = 0x200;
    CHECK(pe_re_carrier_place(&c, &s, &type) && type == 0x300 && pe_re_carrier_shown(&c) && !pe_re_carrier_paint(&c));
    CHECK(s.on && s.weight[0][0] == 4096 && s.weight[15][0] == 4096 && !pe_re_carrier_step(&c, &s, 0, 0, &h));
    memset(&s, 0, sizeof s);
    pe_re_carrier_reset(&c, pe_re2_carrier(0x40));
    type = 0x200;
    CHECK(pe_re_carrier_place(&c, &s, &type) && type == 0x200 && s.weight[16][1] == 4096);

    /* nobody's rule: nothing */
    pe_re_carrier_reset(&c, NULL);
    CHECK(!pe_re_carrier_place(&c, &s, &type) && !pe_re_carrier_shown(&c) && !pe_re_carrier_step(&c, &s, 0, 0, &h));
    puts("carrier ok");
    return 0;
}
