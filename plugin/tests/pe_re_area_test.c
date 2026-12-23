/* RE2's grenade launcher and Sparkshot (pe_re_area_re2.h) */
#include <assert.h>
#include <stdio.h>
#include "pe_re_area_re2.h"

static double low(void) { return 0; }
static double high(void) { return 0.999; }

int main(void) {
    /* A zombie aimed at, one behind it in the pellets' box, one off to the side in the blast, one far off */
    PeReAreaFoe z[4] = {{0x10, 4000, 0, 0}, {0x10, 4400, 900, 0}, {0x10, 4000, -4800, 0}, {0x10, 12000, 0, 0}};
    for (int k = 0; k < 2; k++) {
        pe_re_area_shot(PE_RE_SHOT_EXPLOSIVE, z, 4, 0, k ? high : low);
        printf("explosive: %d %d %d %d\n", z[0].hit, z[1].hit, z[2].hit, z[3].hit);
        assert(z[0].hit == PE_RE_AREA_DIRECT && z[1].hit == PE_RE_AREA_DIRECT && z[3].hit == PE_RE_AREA_MISS);
    }
    /* the blast's reach past the direct box: a crow aimed at (narrow), a zombie 2200 to its side */
    PeReAreaFoe b[2] = {{0x21, 4000, 0, 0}, {0x10, 4000, 2200, 0}};
    pe_re_area_shot(PE_RE_SHOT_EXPLOSIVE, b, 2, 0, low);
    printf("blast: %d %d\n", b[0].hit, b[1].hit);
    assert(b[1].hit == PE_RE_AREA_BLAST);

    /* flame and acid take one more foe a check, two in all, and flame as hard as a direct hit */
    for (int shot = PE_RE_SHOT_FLAME; shot <= PE_RE_SHOT_ACID; shot++) {
        PeReAreaFoe f[5] = {{0x21, 4000, 0, 0}, {0x10, 5300, 200, 0}, {0x10, 5300, -200, 0},
                            {0x10, 5300, 400, 0}, {0x10, 5300, -400, 0}};
        pe_re_area_shot(shot, f, 5, 0, low);
        int direct = 0, blast = 0;
        for (int i = 1; i < 5; i++) direct += f[i].hit == PE_RE_AREA_DIRECT, blast += f[i].hit == PE_RE_AREA_BLAST;
        printf("shot %d: %d direct, %d blast\n", shot, direct, blast);
        assert(f[0].hit == PE_RE_AREA_DIRECT);
        assert(shot == PE_RE_SHOT_FLAME ? direct == 2 && !blast : blast == 2 && !direct);
    }

    /* the Sparkshot: only a foe all but touching the one struck, at any distance */
    PeReAreaFoe s[3] = {{0x10, 9000, 0, 0}, {0x10, 9600, 0, 0}, {0x10, 9000, 1500, 0}};
    pe_re_area_shot(PE_RE_SHOT_SPARK, s, 3, 0, low);
    assert(s[0].hit == PE_RE_AREA_DIRECT && s[1].hit == PE_RE_AREA_DIRECT);
    PeReAreaFoe t[2] = {{0x10, 3000, 0, 0}, {0x10, 3000, 1800, 0}};
    pe_re_area_shot(PE_RE_SHOT_SPARK, t, 2, 0, low);
    assert(t[1].hit == PE_RE_AREA_MISS);

    /* an aimed foe past the round's life, or behind the muzzle, still ends the flight */
    PeReAreaFoe away[2] = {{0x10, 20000, 0, 0}, {0x10, 20200, 0, 0}};
    pe_re_area_shot(PE_RE_SHOT_ACID, away, 2, 0, low);
    assert(away[0].hit == PE_RE_AREA_DIRECT && away[1].hit == PE_RE_AREA_DIRECT);
    PeReAreaFoe close[1] = {{0x10, 100, 0, 0}};
    pe_re_area_shot(PE_RE_SHOT_EXPLOSIVE, close, 1, 0, low);

    assert(pe_re_area_damage(PE_RE_SHOT_EXPLOSIVE, 0x10, PE_RE_AREA_BLAST, 200) == 50);
    assert(pe_re_area_damage(PE_RE_SHOT_EXPLOSIVE, 0x16, PE_RE_AREA_BLAST, 80) == 50);
    assert(pe_re_area_damage(PE_RE_SHOT_EXPLOSIVE, 0x20, PE_RE_AREA_BLAST, 300) == 50);
    assert(pe_re_area_damage(PE_RE_SHOT_EXPLOSIVE, 0x22, PE_RE_AREA_BLAST, 60) == 60);
    assert(pe_re_area_damage(PE_RE_SHOT_ACID, 0x22, PE_RE_AREA_BLAST, 130) == 60);
    assert(pe_re_area_damage(PE_RE_SHOT_FLAME, 0x10, PE_RE_AREA_DIRECT, 200) == 200);
    puts("ok");
    return 0;
}
