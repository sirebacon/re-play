/* Parts that turn into their twins (pe_re_twins.h), and RE2's Marvin (pe_re_twins_re2.c). */
#include <assert.h>
#include <stdio.h>

#include "pe_re_game_re2.h"
#include "pe_re_twins.h"

/* A rule of its own, no game's: two pairs, meeting at 4 of 8, a step of 2 */
static void test_shared(void) {
    static const PeReTwinRule rule = {.pairs = 2, .part = {1, 2}, .twin = {5, 6}, .full = 8, .half = 4, .step = 2,
                                      .blend = 0x20, .turns = 0x10, .placed_turned = 0x30};
    PeReTwins t;
    PeReTwinLook look;
    uint16_t type = 0;
    pe_re_twins_reset(&t, &rule);
    assert(!pe_re_twins_step(&t, &type) && t.placed && t.phase == PE_RE_TWIN_OWN);   /* no bit: as it is */
    pe_re_twins_look(&t, &look);
    assert(look.n == 2 && look.twins == (1u << 5 | 1u << 6) && look.blend == 0x20);
    assert(look.at[0].part == 1 && look.at[0].solid == 1 && look.at[0].solid_level == 8 && !look.at[0].ghost);
    assert(!pe_re_twin_at(&look, 3) && pe_re_twin_at(&look, 2) == &look.at[1]);
    type = 0x10 | 0x1;
    assert(pe_re_twins_step(&t, &type) && t.level == 2);                   /* the twin comes up over its part */
    pe_re_twins_look(&t, &look);
    assert(look.at[1].solid == 2 && look.at[1].solid_level == 6 && look.at[1].ghost == 7 && look.at[1].ghost_level == 2);
    type &= (uint16_t)~0x10;                                               /* the bit off: it holds */
    assert(!pe_re_twins_step(&t, &type) && t.level == 2);
    type |= 0x10;
    assert(pe_re_twins_step(&t, &type) && t.phase == PE_RE_TWIN_GOING && t.level == 2);   /* met at 4, places changed */
    pe_re_twins_look(&t, &look);
    assert(look.at[0].solid == 5 && look.at[0].solid_level == 6 && look.at[0].ghost == 2 && look.at[0].ghost_level == 2);
    assert(pe_re_twins_step(&t, &type) && t.phase == PE_RE_TWIN_TURNED && type == 0x1);   /* the bit cleared as it ends */
    pe_re_twins_look(&t, &look);
    assert(look.at[1].solid == 6 && look.at[1].solid_level == 8 && !look.at[1].ghost);
    type = 0x10;
    assert(!pe_re_twins_step(&t, &type) && type == 0x10);                  /* turned once only */
    pe_re_twins_reset(&t, &rule), type = 0x20 | 0x10 | 0x1;                /* placed turned */
    assert(!pe_re_twins_step(&t, &type) && t.phase == PE_RE_TWIN_TURNED && type == 0x1);
    pe_re_twins_reset(&t, NULL), type = 0x10;                              /* no rule: nothing */
    assert(!pe_re_twins_step(&t, &type) && type == 0x10);
    pe_re_twins_look(&t, &look);
    assert(!look.n && !look.twins);
}

/* SPL.C Spl_chenge00 for Marvin (0x4A): Type 0x200 fades his seven parts together, 1 a frame, meeting at 0x40,
 * turned on the 127th frame with the bit cleared; Spl_in4a: placed with 0x100 or 0x200 he is turned already */
static void test_marvin(void) {
    const PeReTwinRule *r = pe_re2_twins(0x4A);
    assert(r && !pe_re2_twins(0x40) && !pe_re2_twins(0x10));
    static const uint8_t part[7] = {0x08, 0x0C, 0x0D, 0x0E, 0x09, 0x0A, 0x0B}, twin[7] = {0x11, 0x12, 0x0F, 0x13, 0x14, 0x15, 0x16};
    assert(r->pairs == 7 && r->full == 0x80 && r->half == 0x40 && r->turns == 0x200 && r->placed_turned == 0x300);
    for (int i = 0; i < 7; i++) assert(r->part[i] == part[i] && r->twin[i] == twin[i]);
    PeReTwins t;
    PeReTwinLook look;
    pe_re_twins_reset(&t, r);
    uint16_t type = 0;
    pe_re_twins_step(&t, &type);                                           /* placed as himself */
    type = 0x200;
    int frames = 0;
    while (type & 0x200) {
        pe_re_twins_step(&t, &type), frames++;
        pe_re_twins_look(&t, &look);
        for (int i = 0; i < 7; i++) {
            const PeReTwinPart *p = &look.at[i];
            if (frames < 64) assert(p->solid == part[i] && p->solid_level == 0x80 - frames && p->ghost == twin[i] + 1 &&
                                    p->ghost_level == frames);
            else if (frames < 127) assert(p->solid == twin[i] && p->solid_level == frames + 1 && p->ghost == part[i] + 1 &&
                                          p->ghost_level == 127 - frames);
        }
        assert(frames <= 127);
    }
    assert(frames == 127 && t.phase == PE_RE_TWIN_TURNED);
    for (int i = 0; i < 7; i++) assert(look.at[i].solid == twin[i] && look.at[i].solid_level == 0x80 && !look.at[i].ghost);
    pe_re_twins_reset(&t, r), type = 0x100;                                /* placed bitten and turned */
    pe_re_twins_step(&t, &type);
    assert(t.phase == PE_RE_TWIN_TURNED && type == 0);
}

int main(void) {
    test_shared();
    test_marvin();
    puts("re-twins: ok");
    return 0;
}
