/* RE2's area weapons (pe_re_area_re2.h). The numbers are read from the RE2 decompilation and, for the
 * muzzles and the flame and acid rounds' and the rocket's flight, from the disc (PL01W09.PLW, PL00W11.PLW;
 * CORE00.ESP's effect 2, types 4 and 5). */
#include "pe_re_area_re2.h"
#include <stddef.h>
#include <math.h>

enum { PELLETS = 5, MOST_LIFE = 143 };

/* RE2's Eff_at_r: how much wider than its hit body's centre a foe is to a weapon's box */
static double width_of(int kind) {
    static const struct { unsigned char kind; short width; } k_width[] = {
        {0x20, 600}, {0x21, 300}, {0x22, 700}, {0x23, 1100}, {0x24, 700}, {0x25, 800}, {0x26, 20},
        {0x27, 300}, {0x28, 800}, {0x29, 800}, {0x2A, 800}, {0x2B, 800}, {0x2D, 800}, {0x2E, 800},
        {0x2F, 1200}, {0x30, 500}, {0x31, 800}, {0x33, 900}, {0x34, 800}, {0x36, 5700}, {0x37, 800},
        {0x3A, 900}, {0x3B, 200},
    };
    for (unsigned i = 0; i < sizeof k_width / sizeof *k_width; i++)
        if (k_width[i].kind == kind) return k_width[i].width;
    return 500;   /* zombies */
}
static double reach_of(const PeReAreaFoe *f) { return f->reach > 0 ? f->reach : width_of(f->kind); }

typedef struct { double back, front, side; } Box;   /* around a point, along the shot and across it */

/* Pos_em_at_ck: each foe not hit yet, in slot order, with its centre in the box widened by its own width
 * (ahead and to both sides). RE2 leaves the box widened once a foe is in it, for the foes after it and
 * the caller's next check. `one`: it stops at the first. */
static int box_hits_at(Box *box, double ahead, double side, double up, PeReAreaFoe *foes, int count, int hit, int one) {
    int hits = 0;
    for (int i = 0; i < count; i++) {
        if (foes[i].hit) continue;
        /* its height: the point within its hit body's centre and half height, 100 more */
        if (!isnan(up) && foes[i].half > 0 && fabs(up - foes[i].centre) > foes[i].half + 100) continue;
        const double w = reach_of(&foes[i]), a = foes[i].ahead - ahead, s = foes[i].side - side;
        if (a < -box->back || a > box->front + w || s < -box->side - w || s > box->side + w) continue;
        foes[i].hit = hit, hits++;
        box->front += w, box->side += w;
        if (one) break;
    }
    return hits;
}
/* ... at any height */
static int box_hits(Box *box, double ahead, double side, PeReAreaFoe *foes, int count, int hit, int one) {
    return box_hits_at(box, ahead, side, NAN, foes, count, hit, one);
}

/* The burst where a round stops, `up` above the floor: RE2 checks its box twice. Esp_2f (explosive) takes
 * all in it at the tables' middle damage, at its height and 900 below; Esp_30 (flame) and Esp_31 (acid) one
 * foe a check, flame at the direct damage at its height both times, acid at its height and 1800 below. */
static void burst(int shot, double ahead, double side, double up, PeReAreaFoe *foes, int count) {
    Box box = shot == PE_RE_SHOT_EXPLOSIVE ? (Box){2000, 2000, 2000} : (Box){1200, 1200, 1200};
    const double below = shot == PE_RE_SHOT_EXPLOSIVE ? 900 : shot == PE_RE_SHOT_ACID ? 1800 : 0;
    for (int check = 0; check < 2; check++)
        box_hits_at(&box, ahead, side, up - (check ? below : 0), foes, count,
                    shot == PE_RE_SHOT_FLAME ? PE_RE_AREA_DIRECT : PE_RE_AREA_BLAST, shot != PE_RE_SHOT_EXPLOSIVE);
}

/* The boxes of a level shot (PL_WEP.C *_W[1], Attack_r_ck0, Attack_r_ck1): near, middle and far, from the
 * player. A foe widens them by its body, the near one's reach by its Eff_at_r. */
typedef struct { double from, to, side; } Reach;
static int in_reach(const Reach reach[3], const PeReAreaFoe *f) {
    for (int k = 2; k >= 0; k--)
        if (f->ahead >= reach[k].from && f->ahead <= reach[k].to + (k ? 0 : reach_of(f)) &&
            f->side >= -reach[k].side - f->body && f->side <= reach[k].side + f->body)
            return PE_RE_AREA_DIRECT + k;
    return PE_RE_AREA_MISS;
}

/* Weapon_at_ck takes the nearest foe not hit just before. A handgun checks once a shot; these check again
 * every other frame (PLW07_S three times, PLW08_S four) or on three frames running (PLW13_S). It passes
 * over a foe behind a wall in the line from the player's neck to its own (Sca_ck_line, SCA_WEP), and one
 * whose feet are outside its damage row's band for the shot (a level one: the middle band). */
static int seen(int shot, const PeReAreaFoe *f) {
    double low, high;
    if (f->walled) return 0;
    return !pe_re_area_band(shot, f->kind, &low, &high) || (f->up >= low && f->up <= high);
}
static void gun(int shot, PeReAreaFoe *foes, int count, int aimed) {
    static const Reach k_shotgun[3] = {{200, 4200, 2500}, {4200, 8200, 3500}, {8200, 38200, 4500}},
                       k_custom[3] = {{200, 4200, 2500}, {4200, 8200, 4000}, {8200, 38200, 5000}},
                       k_magnum[3] = {{200, 4200, 500}, {4200, 8200, 600}, {7200, 37200, 700}};
    const Reach *reach = shot == PE_RE_SHOT_SHOTGUN ? k_shotgun : shot == PE_RE_SHOT_CUSTOM_SHOTGUN ? k_custom : k_magnum;
    foes[aimed].hit = in_reach(reach, &foes[aimed]);
    if (!foes[aimed].hit) foes[aimed].hit = foes[aimed].ahead < 4200 ? PE_RE_AREA_DIRECT : PE_RE_AREA_FAR;
    for (int more = shot == PE_RE_SHOT_CUSTOM_SHOTGUN ? 3 : 2; more; more--) {
        int best = -1, band = 0;
        double near2 = 0;
        for (int i = 0; i < count; i++) {
            const int in = foes[i].hit || !seen(shot, &foes[i]) ? 0 : in_reach(reach, &foes[i]);
            const double d2 = foes[i].ahead * foes[i].ahead + foes[i].side * foes[i].side;
            if (in && (best < 0 || d2 < near2)) best = i, band = in, near2 = d2;
        }
        if (best < 0) return;
        foes[best].hit = band;
    }
}

/* Esp_18: the rocket, 768 a frame from Leon's level firing pose (PL00W11.PLW's clip 10; 0, 1100, 0 from his
 * hand), hits all within 800 of it where it first meets one, checking at its own height and then at the
 * ground's. Its height there isn't measured: the launcher's muzzle (MUZZLE_UP) stands in. */
enum { MUZZLE_AHEAD = 1211, MUZZLE_SIDE = -245, MUZZLE_UP = 1899 };
static void rocket(PeReAreaFoe *foes, int count, int aimed) {
    for (double ahead = 1480; ahead < 40000; ahead += 768) {
        Box box = {800, 800, 800};
        int hits = box_hits_at(&box, ahead, -388, MUZZLE_UP, foes, count, PE_RE_AREA_DIRECT, 0);
        hits += box_hits_at(&box, ahead, -388, 0, foes, count, PE_RE_AREA_DIRECT, 0);
        if (hits) break;
        if (ahead > foes[aimed].ahead) {   /* the game has landed it on the aimed one */
            foes[aimed].hit = PE_RE_AREA_DIRECT;
            box_hits(&box, foes[aimed].ahead, foes[aimed].side, foes, count, PE_RE_AREA_DIRECT, 0);
            break;
        }
    }
}

/* PL_WEP2.C Goto_pro: turn angle `cur` toward `target` by at most `step` (4096ths of a circle). */
static int goto_pro(int target, int cur, int step) {
    int diff = (target - cur) & 0xFFF;
    if (diff > 0x800) diff -= 0x1000;
    if (diff >= -step && diff <= step) return target & 0xFFF;
    return (cur + (diff > 0 ? step : -step)) & 0xFFF;
}

/* PL_WEP2.C Bow_Lim_dir_ck / Bow_goto_parts_no: find the nearest unhit foe within `range` and ±800
 * (4096ths) of the bolt's heading, returning its index or -1. */
static int bow_target(const PeReAreaFoe *foes, int count, double ahead, double side, int dir, double range) {
    const double k_rad = 3.14159265358979323846 / 2048.0;
    int best = -1;
    double best_d = range;
    for (int i = 0; i < count; i++) {
        if (foes[i].hit || foes[i].walled) continue;
        const double da = foes[i].ahead - ahead, ds = foes[i].side - side;
        const double d = hypot(da, ds);
        if (d <= 1.0 || d >= best_d) continue;
        const int ang = (int)lround(atan2(ds, da) / k_rad) & 0xFFF;
        int diff = (ang - dir) & 0xFFF;
        if (diff > 0x800) diff -= 0x1000;
        if (diff < -800 || diff > 800) continue;
        best = i, best_d = d;
    }
    return best;
}

/* PL_WEP2.C pl_bow / pl_bow_init / pl_bow_clr / Bow_Lim_dir_ck / Goto_pro / Bow_goto_parts_no / Bow_3D:
 * Claire's Bowgun fires 3 bolts in a fan (Pos_z -100, 0, +100 with yaw offsets -100, 0, +100 in 4096ths)
 * at 800 units/frame. Each bolt has Timer0 = 10 homing frames turning up to 0x20/frame toward the nearest
 * foe within 10000 (center) or 5000 (side) and ±800 cone, testing atk_wk {-500, 0, 375, 25} until hit/wall. */
static void bowgun(PeReAreaFoe *foes, int count, int aimed, PeReAreaWall wall, void *ctx) {
    static const int k_spread[3] = {-100, 0, 100};
    const double k_rad = 3.14159265358979323846 / 2048.0;
    for (int b = 0; b < 3; b++) {
        int dir = k_spread[b] & 0xFFF;
        int steer = 10;                                   /* Timer0 = 10 homing frames */
        const double range = b == 1 ? 10000.0 : 5000.0;
        double ahead = MUZZLE_AHEAD, side = (double)k_spread[b];
        for (int f = 0; f < 30; f++) {
            const double ang = (dir > 0x800 ? dir - 0x1000 : dir) * k_rad;
            ahead += 800.0 * cos(ang), side += 800.0 * sin(ang);
            if (wall && wall(ctx, ahead, side, MUZZLE_UP)) break;
            if (steer > 0) {
                const int tgt = bow_target(foes, count, ahead, side, dir, range);
                if (tgt >= 0) {
                    const int want = (int)lround(atan2(foes[tgt].side - side, foes[tgt].ahead - ahead) / k_rad) & 0xFFF;
                    dir = goto_pro(want, dir, 0x20);
                    steer--;
                }
            }
            Box box = {500, 375, 25};
            if (box_hits_at(&box, ahead, side, MUZZLE_UP, foes, count, PE_RE_AREA_DIRECT, 1)) break;
        }
    }
    foes[aimed].hit = PE_RE_AREA_DIRECT;
}

void pe_re_area_shot(int shot, PeReAreaFoe *foes, int count, int aimed, double (*random)(void), PeReAreaBurst *at) {
    pe_re_area_shot_walls(shot, foes, count, aimed, random, at, NULL, NULL);
}

void pe_re_area_shot_walls(int shot, PeReAreaFoe *foes, int count, int aimed, double (*random)(void),
                           PeReAreaBurst *at, PeReAreaWall wall, void *ctx) {
    for (int i = 0; i < count; i++) foes[i].hit = PE_RE_AREA_MISS;
    if (aimed < 0 || aimed >= count) return;
    if (shot >= PE_RE_SHOT_SHOTGUN) {
        gun(shot, foes, count, aimed);
        return;
    }
    if (shot == PE_RE_SHOT_ROCKET) {
        rocket(foes, count, aimed);
        return;
    }
    if (shot == PE_RE_SHOT_BOWGUN) {
        bowgun(foes, count, aimed, wall, ctx);
        return;
    }
    if (shot == PE_RE_SHOT_SPARK) {
        /* pl_mv05_w3_t2 finds the one foe it strikes, Esp_0e takes those all but touching its centre */
        Box box = {200, 200, 200};
        box_hits(&box, foes[aimed].ahead, foes[aimed].side, foes, count, PE_RE_AREA_DIRECT, 0);
        foes[aimed].hit = PE_RE_AREA_DIRECT;
        return;
    }
    /* A round's flight a frame: ahead, across, and up with its change (pl_w09_t2_move's five pellets for
     * a level shot; a flame or acid round is one). In RE2's order: the last one fired moves first. */
    static const struct { double ahead, side, up, fall; } k_pellets[PELLETS] = {
        {250, -50, -240, -40}, {250, 50, -240, -40}, {400, -100, -120, -20}, {400, 100, -120, -20}, {600, 0, 0, -10},
    };
    /* The muzzle (MUZZLE_*) in Claire's level firing pose (PL01W09.PLW's clip 10, its first frame, on
     * PL01.PLD's skeleton): the round starts 120, 1200, 0 from her hand (part 11). */
    struct { double ahead, side, up, rise; int life; } p[PELLETS];
    const int first = shot == PE_RE_SHOT_EXPLOSIVE ? 0 : PELLETS - 1;
    for (int i = first; i < PELLETS; i++) {
        p[i].ahead = MUZZLE_AHEAD, p[i].side = MUZZLE_SIDE, p[i].up = MUZZLE_UP, p[i].rise = k_pellets[i].up;
        const int more = random ? (int)(random() * 3) : 0;
        p[i].life = shot == PE_RE_SHOT_EXPLOSIVE ? 10 + (more > 2 ? 2 : more) : 15;   /* Esp_11 */
    }
    for (int left = PELLETS - first, frame = 0; left && frame < 1000; frame++) {
        for (int i = first; i < PELLETS; i++) {
            if (p[i].life < 0) continue;
            const double speed = shot == PE_RE_SHOT_EXPLOSIVE ? k_pellets[i].ahead : 640;
            /* The game has already landed this shot on the aimed foe, however far off it is: the straight
             * round flies on to it. */
            const int reaches = i == PELLETS - 1 && p[i].ahead < foes[aimed].ahead;
            if (p[i].life > 1 || !reaches) p[i].life--;
            /* Esp_0f: two checks, 1000 below it and 1000 above */
            Box box = {1400, 0, 1000};
            int hits = box_hits_at(&box, p[i].ahead, p[i].side, p[i].up - 1000, foes, count, PE_RE_AREA_DIRECT, 0);
            hits += box_hits_at(&box, p[i].ahead, p[i].side, p[i].up + 1000, foes, count, PE_RE_AREA_DIRECT, 0);
            /* Sca_get_ground (2 wide, SCA_ESP): below the floor, or inside a wall it bursts in */
            const int landed = !reaches && (p[i].up < 0 || (wall && wall(ctx, p[i].ahead, p[i].side, p[i].up)));
            if (!hits && p[i].life > 0 && !landed) {
                p[i].ahead += speed, p[i].side += k_pellets[i].side, p[i].up += p[i].rise, p[i].rise += k_pellets[i].fall;
                continue;
            }
            if (!hits && p[i].life > 0)   /* into the floor or a wall: it bursts a step and a third back */
                p[i].ahead -= speed * 4 / 3, p[i].side -= k_pellets[i].side * 4 / 3;
            const double up = p[i].up > 0 ? p[i].up : 0;
            burst(shot, p[i].ahead, p[i].side, up, foes, count);
            if (at) *at = (PeReAreaBurst){p[i].ahead, p[i].side, up};
            p[i].life = -1, left--;
        }
    }
}

/* The *_damage_tbl rows of each table: explosive, flame, acid, shotgun, Custom Shotgun, Custom Magnum */
static const short k_damage[][6][3] = {
    {{200, 50, 10}, {200, 50, 5}, {200, 50, 10}, {200, 60, 40}, {300, 80, 60}, {900, 900, 900}},   /* 0: 0x10.. */
    {{80, 50, 10}, {80, 50, 5}, {200, 50, 10}, {60, 40, 30}, {80, 60, 50}, {900, 900, 900}},   /* 1: 0x15 0x16 0x17 */
    {{300, 50, 10}, {300, 50, 5}, {300, 50, 10}, {59, 40, 30}, {300, 75, 65}, {300, 300, 300}},   /* 2: 0x20 */
    {{60, 60, 15}, {60, 60, 15}, {60, 60, 15}, {60, 20, 15}, {120, 40, 30}, {300, 300, 300}},   /* 3: 0x21 */
    {{60, 60, 20}, {85, 60, 5}, {130, 60, 10}, {50, 45, 40}, {110, 95, 80}, {300, 300, 300}},   /* 4: 0x22 */
    {{30, 30, 30}, {31, 31, 5}, {25, 25, 25}, {27, 25, 24}, {50, 45, 40}, {50, 50, 50}},   /* 5: 0x23 */
    {{45, 45, 10}, {50, 30, 5}, {65, 65, 15}, {30, 27, 25}, {50, 47, 45}, {65, 65, 65}},   /* 6: 0x24 */
    {{60, 60, 20}, {130, 130, 5}, {90, 60, 10}, {55, 45, 40}, {130, 100, 90}, {150, 150, 150}},   /* 7: 0x25 0x26 */
    {{60, 60, 60}, {80, 80, 5}, {121, 121, 10}, {65, 60, 55}, {80, 75, 70}, {120, 120, 120}},   /* 8: 0x27 */
    {{60, 60, 60}, {80, 80, 5}, {121, 121, 10}, {65, 60, 55}, {80, 75, 70}, {120, 120, 120}},   /* 9: 0x28 */
    {{60, 60, 15}, {60, 60, 10}, {60, 60, 10}, {300, 40, 20}, {300, 60, 40}, {300, 300, 300}},   /* 10: 0x29 */
    {{50, 50, 50}, {60, 60, 5}, {81, 81, 10}, {50, 45, 40}, {80, 75, 70}, {100, 100, 100}},   /* 11: 0x2A */
    {{50, 50, 50}, {60, 60, 5}, {101, 101, 10}, {50, 45, 40}, {80, 75, 70}, {100, 100, 100}},   /* 12: 0x2B */
    {{60, 60, 20}, {60, 60, 10}, {60, 60, 10}, {300, 30, 20}, {300, 50, 30}, {300, 300, 300}},   /* 13: 0x2D */
    {{30, 30, 30}, {70, 30, 5}, {40, 40, 10}, {25, 22, 20}, {45, 42, 40}, {60, 60, 60}},   /* 14: 0x2E 0x2F 0x39 */
    {{60, 60, 60}, {70, 70, 5}, {101, 101, 10}, {60, 55, 51}, {90, 85, 80}, {100, 100, 100}},   /* 15: 0x30 0x32 0x35 */
    {{60, 60, 60}, {100, 100, 5}, {80, 80, 10}, {70, 65, 60}, {90, 85, 80}, {105, 105, 105}},   /* 16: 0x31 */
    {{60, 60, 60}, {101, 101, 5}, {80, 80, 10}, {70, 65, 60}, {100, 95, 90}, {120, 120, 120}},   /* 17: 0x33 */
    {{90, 90, 90}, {70, 70, 5}, {60, 60, 10}, {70, 65, 60}, {100, 95, 90}, {120, 120, 120}},   /* 18: 0x34 */
    {{80, 80, 80}, {70, 70, 5}, {70, 70, 10}, {50, 48, 45}, {70, 68, 65}, {100, 100, 100}},   /* 19: 0x36 */
    {{45, 45, 45}, {80, 40, 5}, {50, 50, 10}, {35, 32, 30}, {50, 47, 45}, {80, 80, 80}},   /* 20: 0x3A */
    {{40, 40, 40}, {40, 40, 10}, {40, 40, 10}, {60, 40, 30}, {80, 60, 50}, {100, 100, 100}},   /* 21: 0x3B */
};
/* pEnemy_damage_tbl: each kind's table, from 0x10 */
static const unsigned char k_table[48] = {
    0, 0, 0, 0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0,
    2, 3, 4, 5, 6, 7, 7, 8, 9, 10, 11, 12, 0, 13, 14, 14,
    15, 16, 15, 17, 18, 15, 19, 0, 0, 14, 20, 21, 0, 0, 0, 0,
};
/* Each table's middle band for the three guns' rows (Tyu_ue, Tyu_ge: y down from the player's feet), in
 * k_damage's order. G4 (0x34) has the table it starts with (EM34.C swaps it later). */
static const short k_band[][3][2] = {
    {{-3000, 2000}, {-3000, 2000}, {-3000, 2000}}, {{-3000, 2000}, {-3000, 2000}, {-3000, 2000}},
    {{-3000, 2000}, {-3000, 2000}, {-3000, 2000}}, {{-4000, -500}, {-4000, -500}, {-4000, -500}},
    {{-3500, 500}, {-3500, 500}, {-3500, 500}},    {{-3000, 2000}, {-3000, 2000}, {-3000, 2000}},
    {{-3500, 500}, {-3500, 500}, {-3500, 500}},    {{-4200, 500}, {-4200, 500}, {-4200, 500}},
    {{-3000, 2000}, {-3000, 2000}, {-3000, 2000}}, {{-3000, 2000}, {-3000, 2000}, {-3000, 2000}},
    {{-3200, -700}, {-3400, -600}, {-3100, -1200}}, {{-3000, 2400}, {-3000, 2400}, {-3000, 2400}},
    {{-3000, 2400}, {-3000, 2400}, {-3000, 2400}}, {{-3000, 2000}, {-3000, 2000}, {-3000, 2000}},
    {{-3000, 2000}, {-3000, 2000}, {-3000, 2000}}, {{-3000, 2000}, {-3000, 2000}, {-3000, 2000}},
    {{-6000, 2000}, {-6000, 2000}, {-6000, 2000}}, {{-3000, 2000}, {-3000, 2000}, {-3000, 2000}},
    {{-3000, 2000}, {-3000, 2000}, {-3000, 2000}}, {{-3000, 2000}, {-3000, 2000}, {-3000, 2000}},
    {{-4000, 500}, {-4000, 500}, {-4000, 500}},    {{-3500, 500}, {-3500, 500}, {-3500, 500}},
};

_Static_assert(sizeof k_band / sizeof *k_band == sizeof k_damage / sizeof *k_damage, "a band for each table");

int pe_re_area_band(int shot, int kind, double *low, double *high) {
    if (shot < PE_RE_SHOT_SHOTGUN || shot > PE_RE_SHOT_CUSTOM_MAGNUM || kind < 0x10 || kind > 0x3F) return 0;
    const short *b = k_band[k_table[kind - 0x10]][shot - PE_RE_SHOT_SHOTGUN];
    /* Weapon_at_ck: Tyu_ue <= its feet - the player's <= Tyu_ge, y down; here up */
    *low = -b[1], *high = -b[0];
    return 1;
}

static const short *damage_row(int shot, int kind) {
    static const signed char k_row[] = {
        [PE_RE_SHOT_EXPLOSIVE] = 0, [PE_RE_SHOT_FLAME] = 1, [PE_RE_SHOT_ACID] = 2, [PE_RE_SHOT_SPARK] = -1,
        [PE_RE_SHOT_ROCKET] = -1, [PE_RE_SHOT_BOWGUN] = -1, [PE_RE_SHOT_SHOTGUN] = 3, [PE_RE_SHOT_CUSTOM_SHOTGUN] = 4,
        [PE_RE_SHOT_CUSTOM_MAGNUM] = 5,
    };
    if (shot < 0 || shot >= (int)sizeof k_row || k_row[shot] < 0 || kind < 0x10 || kind > 0x3F) return NULL;
    return k_damage[k_table[kind - 0x10]][k_row[shot]];
}

int pe_re_area_damage(int shot, int kind, int hit, int damage, int as) {
    const short *row = damage_row(shot, kind);   /* the Sparkshot's and the rocket's are as strong at any range */
    if (!row || hit == as || hit < PE_RE_AREA_DIRECT || as < PE_RE_AREA_DIRECT) return damage;
    const int to = row[hit - PE_RE_AREA_DIRECT], from = row[as - PE_RE_AREA_DIRECT];
    return from > 0 ? (damage * to + from - 1) / from : damage;
}

int pe_re_area_kills(int shot, int kind, int hit) {
    /* EM10.C: Em10_life_flg40's most and the 15 more when few are about; Id 0x11 has 250 */
    const short *row = kind <= 0x1F ? damage_row(shot, kind) : NULL;
    return row && hit >= PE_RE_AREA_DIRECT && row[hit - PE_RE_AREA_DIRECT] >= (kind == 0x11 ? 250 : MOST_LIFE);
}

int pe_re_area_in_box(int kind, double ahead, double side, double reach) {
    PeReAreaFoe foe = {.kind = kind, .ahead = ahead, .side = side};
    Box box = {reach, reach, reach};
    return box_hits(&box, 0, 0, &foe, 1, PE_RE_AREA_FAR, 1);
}

int pe_re_area_in_flame(int kind, double ahead, double side) {
    PeReAreaFoe foe = {.kind = kind, .ahead = ahead, .side = side};
    Box box = {1400, 200, 800};   /* Esp_aw_46 */
    return box_hits(&box, 0, 0, &foe, 1, PE_RE_AREA_DIRECT, 1);
}

/* The Damage_cnt of the Flamethrower's row in each kind's table */
int pe_re_area_flame_safe(int kind) {
    static const unsigned char k_safe[] = {5, 5, 5, 15, 7, 10, 7, 5, 1, 1, 15, 15, 15, 7, 3, 2, 2, 4, 2, 2, 5, 5};
    return kind < 0x10 || kind > 0x3F ? 5 : k_safe[k_table[kind - 0x10]];
}

int pe_re_area_flame_damage(int kind, int damage) {
    const int safe = pe_re_area_flame_safe(kind);
    const int apart = (safe + PE_RE_FLAME_EVERY - 1) / PE_RE_FLAME_EVERY * PE_RE_FLAME_EVERY;   /* one flame to the next that can */
    const int each = (damage * apart + PE_RE_FUEL_FRAMES / 2) / PE_RE_FUEL_FRAMES;
    return each > 0 ? each : 1;
}

/* PL00W10.PLW's clips 10 (level), 16 (down) and 13 (up), first frame, on PL00.PLD's skeleton: the flames
 * start 150, 1200, 0 from his hand (part 11) */
const PeReFlameNozzle pe_re_flame_nozzle[3] = {{1080, -422, 1944, 0}, {932, -384, 1404, -2400}, {844, -394, 2631, 2191}};
