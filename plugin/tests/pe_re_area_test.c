/* RE2's grenade launcher and Sparkshot (pe_re_area_re2.h) */
#include <assert.h>
#include <stdio.h>
#include "pe_re_area_re2.h"

static double low(void) { return 0; }
static double high(void) { return 0.999; }
/* a wall across the shot, 3000 ahead of the player, to the left of her line only */
static int wall_at_3000(void *ctx, double ahead, double side, double up) {
    (void)ctx, (void)up;
    return ahead >= 3000 && ahead < 3600 && side < -200;
}

int main(void) {
    /* A zombie aimed at, one behind it in the pellets' box, one off to the side in the blast, one far off */
    PeReAreaFoe z[4] = {{0x10, 4000, 0, 0}, {0x10, 4400, 900, 0}, {0x10, 4000, -4800, 0}, {0x10, 12000, 0, 0}};
    for (int k = 0; k < 2; k++) {
        pe_re_area_shot(PE_RE_SHOT_EXPLOSIVE, z, 4, 0, k ? high : low, NULL);
        printf("explosive: %d %d %d %d\n", z[0].hit, z[1].hit, z[2].hit, z[3].hit);
        assert(z[0].hit == PE_RE_AREA_DIRECT && z[1].hit == PE_RE_AREA_DIRECT && z[3].hit == PE_RE_AREA_MISS);
    }
    /* the blast's reach past the direct box: a crow aimed at (narrow), a zombie 2200 to its side */
    PeReAreaFoe b[2] = {{0x21, 4000, 0, 0}, {0x10, 4000, 2200, 0}};
    pe_re_area_shot(PE_RE_SHOT_EXPLOSIVE, b, 2, 0, low, NULL);
    printf("blast: %d %d\n", b[0].hit, b[1].hit);
    assert(b[1].hit == PE_RE_AREA_BLAST);

    /* (pl_w0a_t2_move's one round) flame and acid take one more foe a check, two in all, and flame as hard as a direct hit */
    for (int shot = PE_RE_SHOT_FLAME; shot <= PE_RE_SHOT_ACID; shot++) {
        PeReAreaFoe f[5] = {{0x21, 4000, 0, 0}, {0x10, 5300, 200, 0}, {0x10, 5300, -200, 0},
                            {0x10, 5300, 400, 0}, {0x10, 5300, -400, 0}};
        pe_re_area_shot(shot, f, 5, 0, low, NULL);
        int direct = 0, blast = 0;
        for (int i = 1; i < 5; i++) direct += f[i].hit == PE_RE_AREA_DIRECT, blast += f[i].hit == PE_RE_AREA_BLAST;
        printf("shot %d: %d direct, %d blast\n", shot, direct, blast);
        assert(f[0].hit == PE_RE_AREA_DIRECT);
        assert(shot == PE_RE_SHOT_FLAME ? direct == 2 && !blast : blast == 2 && !direct);
    }

    /* the Sparkshot: only a foe all but touching the one struck, at any distance */
    PeReAreaFoe s[3] = {{0x10, 9000, 0, 0}, {0x10, 9600, 0, 0}, {0x10, 9000, 1500, 0}};
    pe_re_area_shot(PE_RE_SHOT_SPARK, s, 3, 0, low, NULL);
    assert(s[0].hit == PE_RE_AREA_DIRECT && s[1].hit == PE_RE_AREA_DIRECT);
    PeReAreaFoe t[2] = {{0x10, 3000, 0, 0}, {0x10, 3000, 1800, 0}};
    pe_re_area_shot(PE_RE_SHOT_SPARK, t, 2, 0, low, NULL);
    assert(t[1].hit == PE_RE_AREA_MISS);

    /* lickers on a wall or ceiling are narrower (Em22_Atd_set_2, Em24_Atd_set_2: Eff_at_r 484, not 700): two side by side
     * 1300 apart are both struck on the floor, not up there; one up and one down, both */
    PeReAreaFoe down[2] = {{0x22, 9000, 0, 0}, {0x24, 9000, 1300, 0}};
    pe_re_area_shot(PE_RE_SHOT_SPARK, down, 2, 0, low, NULL);
    assert(down[1].hit == PE_RE_AREA_DIRECT);
    PeReAreaFoe up[2] = {{0x22, 9000, 0, 0, .reach = 484}, {0x24, 9000, 1300, 0, .reach = 484}};
    pe_re_area_shot(PE_RE_SHOT_SPARK, up, 2, 0, low, NULL);
    assert(up[0].hit == PE_RE_AREA_DIRECT && up[1].hit == PE_RE_AREA_MISS);
    PeReAreaFoe one_up[2] = {{0x22, 9000, 0, 0, .reach = 484}, {0x24, 9000, 1300, 0}};
    pe_re_area_shot(PE_RE_SHOT_SPARK, one_up, 2, 0, low, NULL);
    assert(one_up[1].hit == PE_RE_AREA_DIRECT);

    /* an aimed foe past the round's life, or behind the muzzle, still ends the flight */
    PeReAreaFoe away[2] = {{0x10, 20000, 0, 0}, {0x10, 20200, 0, 0}};
    pe_re_area_shot(PE_RE_SHOT_ACID, away, 2, 0, low, NULL);
    assert(away[0].hit == PE_RE_AREA_DIRECT && away[1].hit == PE_RE_AREA_DIRECT);
    PeReAreaFoe close[1] = {{0x10, 100, 0, 0}};
    pe_re_area_shot(PE_RE_SHOT_EXPLOSIVE, close, 1, 0, low, NULL);

    assert(pe_re_area_damage(PE_RE_SHOT_EXPLOSIVE, 0x10, PE_RE_AREA_BLAST, 200, PE_RE_AREA_DIRECT) == 50);
    assert(pe_re_area_damage(PE_RE_SHOT_EXPLOSIVE, 0x16, PE_RE_AREA_BLAST, 80, PE_RE_AREA_DIRECT) == 50);
    assert(pe_re_area_damage(PE_RE_SHOT_EXPLOSIVE, 0x20, PE_RE_AREA_BLAST, 300, PE_RE_AREA_DIRECT) == 50);
    assert(pe_re_area_damage(PE_RE_SHOT_EXPLOSIVE, 0x22, PE_RE_AREA_BLAST, 60, PE_RE_AREA_DIRECT) == 60);
    assert(pe_re_area_damage(PE_RE_SHOT_ACID, 0x22, PE_RE_AREA_BLAST, 130, PE_RE_AREA_DIRECT) == 60);
    assert(pe_re_area_damage(PE_RE_SHOT_FLAME, 0x10, PE_RE_AREA_DIRECT, 200, PE_RE_AREA_DIRECT) == 200);
    /* a flame round says where it burst, and its fire does its table's least: 5 of 200 */
    PeReAreaBurst at = {0, 0, 0};
    PeReAreaFoe one[1] = {{0x10, 4000, 0, 0, 0}};
    pe_re_area_shot(PE_RE_SHOT_FLAME, one, 1, 0, low, &at);
    printf("burst: %.0f %.0f %.0f\n", at.ahead, at.side, at.up);
    assert(at.ahead > 2500 && at.ahead < 5500 && at.up > 0);
    assert(pe_re_area_damage(PE_RE_SHOT_FLAME, 0x10, PE_RE_AREA_FAR, 200, PE_RE_AREA_DIRECT) == 5);
    assert(pe_re_area_in_box(0x10, 1000, -1000, 600) && !pe_re_area_in_box(0x10, 1200, 0, 600) &&
           !pe_re_area_in_box(0x10, -700, 0, 600));

    /* (Attack_r_ck0's boxes) the shotgun takes three foes, the nearest first, the Custom Shotgun four; each at its own range */
    for (int shot = PE_RE_SHOT_SHOTGUN; shot <= PE_RE_SHOT_CUSTOM_SHOTGUN; shot++) {
        PeReAreaFoe g[6] = {{0x10, 3000, 0, 500, 0},    {0x10, 9000, 0, 500, 0},     {0x10, 5000, 3000, 500, 0},
                            {0x10, 2000, 1000, 500, 0}, {0x10, 2000, -3500, 500, 0}, {0x10, -1000, 0, 500, 0}};
        pe_re_area_shot(shot, g, 6, 0, low, NULL);
        printf("shell %d: %d %d %d %d %d %d\n", shot, g[0].hit, g[1].hit, g[2].hit, g[3].hit, g[4].hit, g[5].hit);
        assert(g[0].hit == PE_RE_AREA_DIRECT && g[3].hit == PE_RE_AREA_DIRECT && g[2].hit == PE_RE_AREA_BLAST);
        assert(g[1].hit == (shot == PE_RE_SHOT_SHOTGUN ? PE_RE_AREA_MISS : PE_RE_AREA_FAR));
        assert(!g[4].hit && !g[5].hit);
    }
    /* the Custom Magnum goes through three in a line, not one beside it */
    PeReAreaFoe m[5] = {{0x10, 3000, 0, 500, 0}, {0x10, 5000, 300, 500, 0}, {0x10, 4000, 1500, 500, 0},
                        {0x10, 9000, 0, 500, 0}, {0x10, 12000, 0, 500, 0}};
    pe_re_area_shot(PE_RE_SHOT_CUSTOM_MAGNUM, m, 5, 0, low, NULL);
    assert(m[0].hit && m[1].hit && !m[2].hit && m[3].hit && !m[4].hit);
    /* the rocket: all near where it meets the first */
    PeReAreaFoe r[4] = {{0x10, 5000, 0, 500, 0}, {0x10, 5300, 700, 500, 0}, {0x10, 5000, 3500, 500, 0}, {0x10, 9000, 0, 500, 0}};
    pe_re_area_shot(PE_RE_SHOT_ROCKET, r, 4, 0, low, NULL);
    printf("rocket: %d %d %d %d\n", r[0].hit, r[1].hit, r[2].hit, r[3].hit);
    assert(r[0].hit && r[1].hit && !r[2].hit && !r[3].hit);

    assert(pe_re_area_damage(PE_RE_SHOT_SHOTGUN, 0x10, PE_RE_AREA_FAR, 200, PE_RE_AREA_DIRECT) == 40);
    assert(pe_re_area_damage(PE_RE_SHOT_SHOTGUN, 0x10, PE_RE_AREA_DIRECT, 60, PE_RE_AREA_BLAST) == 200);
    assert(pe_re_area_damage(PE_RE_SHOT_ROCKET, 0x10, PE_RE_AREA_DIRECT, 90, PE_RE_AREA_DIRECT) == 90);
    assert(pe_re_area_kills(PE_RE_SHOT_SHOTGUN, 0x10, PE_RE_AREA_DIRECT) && !pe_re_area_kills(PE_RE_SHOT_SHOTGUN, 0x11, PE_RE_AREA_DIRECT));
    assert(!pe_re_area_kills(PE_RE_SHOT_SHOTGUN, 0x15, PE_RE_AREA_DIRECT) && !pe_re_area_kills(PE_RE_SHOT_SHOTGUN, 0x10, PE_RE_AREA_BLAST) &&
           pe_re_area_kills(PE_RE_SHOT_CUSTOM_SHOTGUN, 0x11, PE_RE_AREA_DIRECT) && !pe_re_area_kills(PE_RE_SHOT_SHOTGUN, 0x22, PE_RE_AREA_DIRECT));
    /* the Flamethrower: its flame's box, a zombie safe for 5 frames, and what each does for 100 a unit of fuel */
    assert(pe_re_area_in_flame(0x10, 600, 0) && !pe_re_area_in_flame(0x10, 800, 0) && pe_re_area_in_flame(0x10, -1300, 1200) &&
           !pe_re_area_in_flame(0x10, -1500, 0) && !pe_re_area_in_flame(0x10, 0, 1400));
    assert(pe_re_area_flame_safe(0x10) == 5 && pe_re_area_flame_safe(0x21) == 15 && pe_re_area_flame_safe(0x2A) == 15 &&
           pe_re_area_flame_safe(0x30) == 2);
    assert(pe_re_area_flame_damage(0x10, 100) == 75 && pe_re_area_flame_damage(0x30, 100) == 38 &&
           pe_re_area_flame_damage(0x10, 1) == 1);

    /* Walls and heights (Weapon_at_ck, Set_MinMax, Pos_em_at_ck, Esp_0f). The shotgun's second foe: behind a wall it
     * isn't hit, the next nearest is; one with its feet outside the middle band isn't either. */
    {
        PeReAreaFoe g[3] = {{0x10, 3000, 0, 500, 0}, {0x10, 2000, 1000, 500, 0}, {0x10, 5000, 1500, 500, 0}};
        g[1].walled = 1;
        pe_re_area_shot(PE_RE_SHOT_SHOTGUN, g, 3, 0, low, NULL);
        assert(g[0].hit && !g[1].hit && g[2].hit);
        PeReAreaFoe a[2] = {{0x10, 3000, 0, 500, 0}, {0x10, 2000, 1000, 500, 0}};
        a[0].walled = 1;   /* the aimed foe is the host's own hit, wall or not */
        pe_re_area_shot(PE_RE_SHOT_SHOTGUN, a, 2, 0, low, NULL);
        assert(a[0].hit && a[1].hit);
        double lo, hi;
        assert(pe_re_area_band(PE_RE_SHOT_SHOTGUN, 0x10, &lo, &hi) && lo == -2000 && hi == 3000);
        assert(pe_re_area_band(PE_RE_SHOT_CUSTOM_MAGNUM, 0x29, &lo, &hi) && lo == 1200 && hi == 3100);
        assert(!pe_re_area_band(PE_RE_SHOT_EXPLOSIVE, 0x10, &lo, &hi));
        PeReAreaFoe h[3] = {{0x10, 3000, 0, 500, 0}, {0x10, 2000, 1000, 500, 0}, {0x10, 2000, -1000, 500, 0}};
        h[1].up = 3500, h[2].up = -2500;   /* on a ledge above, and down below */
        pe_re_area_shot(PE_RE_SHOT_CUSTOM_SHOTGUN, h, 3, 0, low, NULL);
        assert(h[0].hit && !h[1].hit && !h[2].hit);
        h[1].up = 2900, h[2].up = -1900;
        pe_re_area_shot(PE_RE_SHOT_CUSTOM_SHOTGUN, h, 3, 0, low, NULL);
        assert(h[1].hit && h[2].hit);
    }
    /* a burst takes only foes at its height: one on a ledge 4000 up is out of the explosive's reach */
    {
        PeReAreaFoe e[2] = {{0x10, 4000, 0, 0}, {0x10, 4400, 900, 0}};
        e[1].centre = 5500, e[1].half = 1500;
        pe_re_area_shot(PE_RE_SHOT_EXPLOSIVE, e, 2, 0, low, NULL);
        assert(e[0].hit && !e[1].hit);
        e[1].centre = 1500;
        pe_re_area_shot(PE_RE_SHOT_EXPLOSIVE, e, 2, 0, low, NULL);
        assert(e[1].hit);
    }
    /* an explosive pellet off to the side bursts at a wall, not on past it */
    {
        PeReAreaFoe w[2] = {{0x10, 20000, 0, 0}, {0x10, 7000, -3000, 0}};
        pe_re_area_shot(PE_RE_SHOT_EXPLOSIVE, w, 2, 0, low, NULL);
        const int open = w[1].hit;
        pe_re_area_shot_walls(PE_RE_SHOT_EXPLOSIVE, w, 2, 0, low, NULL, wall_at_3000, NULL);
        printf("walls: open %d, walled %d\n", open, w[1].hit);
        assert(open && !w[1].hit && w[0].hit);
    }
    /* PL_WEP2.C pl_bow, Bow_3D: Claire's Bowgun fires 3 bolts (-100, 0, +100 yaw spread), hitting spread foes and stopping at walls */
    {
        PeReAreaFoe b[4] = {
            {0x10, 6000, 0, 500, 0},       /* aimed center */
            {0x10, 6000, -850, 500, 0},    /* left bolt (~-830 at 6000) */
            {0x10, 6000, 850, 500, 0},     /* right bolt (~+830 at 6000) */
            {0x10, 6000, 4500, 500, 0},    /* far outside fan */
        };
        pe_re_area_shot(PE_RE_SHOT_BOWGUN, b, 4, 0, low, NULL);
        assert(b[0].hit == PE_RE_AREA_DIRECT && b[1].hit == PE_RE_AREA_DIRECT &&
               b[2].hit == PE_RE_AREA_DIRECT && b[3].hit == PE_RE_AREA_MISS);
        assert(pe_re_area_damage(PE_RE_SHOT_BOWGUN, 0x10, PE_RE_AREA_DIRECT, 25, PE_RE_AREA_DIRECT) == 25);
        pe_re_area_shot_walls(PE_RE_SHOT_BOWGUN, b, 4, 0, low, NULL, wall_at_3000, NULL);
        assert(b[0].hit == PE_RE_AREA_DIRECT && !b[1].hit && b[2].hit == PE_RE_AREA_DIRECT);
        /* PL_WEP2.C Goto_pro / Bow_Lim_dir_ck: side bolt homes in (Timer0 = 10, 0x20/frame) on a foe
         * slightly outside its straight line within 5000, while one far outside the fan still misses. */
        PeReAreaFoe h[3] = {
            {0x10, 6000, 0, 500, 0},       /* aimed center */
            {0x10, 4800, -1350, 500, 0},   /* outside straight -100 yaw line (~-650), caught by homing */
            {0x10, 9000, -5500, 500, 0},   /* beyond side homing range (5000) & cone */
        };
        pe_re_area_shot(PE_RE_SHOT_BOWGUN, h, 3, 0, low, NULL);
        assert(h[0].hit == PE_RE_AREA_DIRECT && h[1].hit == PE_RE_AREA_DIRECT && h[2].hit == PE_RE_AREA_MISS);
    }

    puts("ok");
    return 0;
}
