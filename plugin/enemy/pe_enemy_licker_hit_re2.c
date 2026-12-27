#include "pe_enemy_licker_hit_re2.h"
#include <stdlib.h>

/* EM22.C Em22_Damage, Em22_damage_ck and EM24.C Em24_Damage, Em24_damage_ck */
int pe_re2_licker_hit(PeRe2LickerHit *hit, int evolved, int weapon, int facing, int player, unsigned roll, unsigned hold) {
    const int heavy = (weapon >= 5 && weapon <= 9) || weapon == 11;
    const int flame = weapon == 10 || weapon == 17;
    if (!heavy && !flame && weapon != 4 && weapon != 12 && weapon != 14 && weapon != 15) return 0;
    const int same = ((player - facing + 0x400) & 0xFFF) < 0x800;
    const int light = !heavy || (!evolved && (roll & 15) < 5);
    *hit = (PeRe2LickerHit){.move = light ? 8 : same ? 10 : 9, .evolved = evolved,
        .facing = player, .turn = same ? player : player + 0x800, .hold = (int)(hold & 0x11)};
    return 1;
}

/* Em22_damage_after_ck, Em24_damage_after_ck. Goto00_ck tests the target's turning step. */
int pe_re2_licker_recover(int distance, int bearing, unsigned roll) {
    const int step = distance < 2500 ? 0x140 : 0x1E0;
    const int aligned = ((bearing + step) & 0xFFF) < 2 * step;
    if (distance < 2500) {
        if (aligned) return 1;
        return roll & 1 ? 6 : -1;
    }
    return aligned ? 30 : 6;
}

/* Em22_mv0f, Em24_mv0f. The second roll is only used when the first branch calls for it. */
int pe_re2_licker_dispatch(int evolved, int distance, int bearing, int life, int wait, int recovering, unsigned roll, unsigned next) {
    const int angle = abs(bearing);
    if (distance < 2500) {
        if (wait) return 6;
        const int mask = evolved && angle < 0x100 ? 1 : 3;
        if (!(roll & mask)) return 9;
        return angle < 0x200 ? 6 : 2;
    }
    if (distance < 4500) {
        if (angle >= 0x200) return 2;
        if (wait) return angle < 0x100 || !(roll & 1) ? 19 : 6;
        if (angle >= 0x100 || evolved) return 8;
        if ((roll & 7) < (life >= 100 ? 3 : 2)) return 10;
        return life >= 100 && (next & 2) ? 19 : 8;
    }
    if (distance < 6500) {
        if (angle < 0x100) {
            if (recovering) return 19;
            if (!evolved) return (roll & 7) < (life >= 100 ? 5 : 2) ? 10 : 19;
            if (!(roll & 2)) return 19;
            return (next & 7) < 6 ? 10 : 8;
        }
        if (angle >= 0x200) return evolved ? 6 : 20;
        if (!(roll & 3)) return 2;
        return evolved && (next & 1) && life <= 100 ? 10 : 19;
    }
    if (distance >= 10000 || angle >= 0x600) return 12;
    return (roll & 7) < (evolved || life >= 100 ? 5 : 2) ? 10 : 20;
}

/* Em22_dm_s, Em24_dm_s, Em22_dm_flame, Em24_dm_flame, Em22_dm_lf, Em24_dm_lf, Em22_dm_lb, Em24_dm_lb */
int pe_re2_licker_hit_speed(const PeRe2LickerHit *hit) {
    if (hit->move == 8 && hit->frame < 17) return 100 - 6 * (hit->frame + 1);
    if (hit->move == 9) return 50;
    if (hit->move == 10) return hit->frame < 3 ? 100 : 50;
    return 0;
}

/* Em22_mv04, Em24_mv04, Em22_mv14, Em24_mv14, Em22_mv0c, Em24_mv0c, Em22_mv02, Em24_mv02 */
void pe_re2_licker_hit_step(PeRe2LickerHit *hit, int frames, int distance, int bearing, unsigned roll) {
    const int move = hit->move;
    if (move == 30 || (move == 22 && hit->evolved)) {
        if (++hit->time >= 180 || distance < 2200) hit->move = -1;
        else hit->frame = (hit->frame + 1) % frames;
        return;
    }
    if (move == 0 && distance < 2500) {
        hit->move = -1;
        return;
    }
    if (move == 1 && (distance > 4000 || distance < 2000)) {
        hit->move = distance > 4000 ? (hit->evolved ? 22 : 30) : -1;
        hit->frame = 0;
        return;
    }
    if (move == 9 && hit->frame == frames - 1 && hit->hold > 0) {
        hit->hold--;
        return;
    }
    if (++hit->frame < frames && (move != 4 || hit->frame < 5)) return;
    hit->frame = 0;
    if (move == 9) hit->move = hit->evolved ? 16 : 22;
    else if (move == 10) hit->move = 5;
    else if (move == 6) hit->move = 0;
    else if (move == 0) hit->move = distance > 8000 ? -1 : 0;
    else if (move == 2) hit->move = 4;
    else if (move == 8 || move == 5 || move == 16 || move == 22) {
        hit->move = pe_re2_licker_recover(distance, bearing, roll);
        if (hit->move == 30 && hit->evolved) hit->move = 22;

    } else hit->move = -1;
}

/* EM22_SUB.C and EM24.C Blood_move: the two lickers share the same attachment points. */
int pe_re2_licker_blood(int weapon, int back, unsigned roll, PeLickerBlood *out) {
    static const struct {
        unsigned part;
        int16_t local[3];
    } points[] = {
        {7, {-300, 0, 0}}, {4, {0, -200, 0}}, {6, {0, 200, 200}}, {8, {0, -300, 0}},
        {10, {-300, 0, 0}}, {11, {300, 100, 0}}, {6, {0, 200, 200}}, {13, {0, -300, 0}},
        {5, {300, -100, 0}}, {6, {-200, -600, 0}}, {12, {300, 400, 0}}, {13, {0, 0, -100}},
        {0, {0, 0, -400}}, {0, {-400, 0, -300}}, {2, {-300, 0, 200}}, {2, {-300, 0, -200}},
        {2, {-500, -300, 200}}, {2, {-200, -600, -400}}, {14, {-200, 600, -200}}, {18, {0, 600, 200}},
        {16, {0, 0, 0}}, {20, {0, 0, 0}}, {18, {-400, 200, 0}}, {18, {-100, 400, -200}}
    };
    static const struct {
        unsigned count, start, mask, effect;
    } weapons[] = {
        [2] = {1, 12, 11, 0x62000}, [3] = {1, 12, 11, 0x62000}, [4] = {1, 12, 11, 0x62000},
        [5] = {1, 12, 11, 0x62000}, [6] = {1, 12, 11, 0x62000}, [7] = {5, 0, 23, 0x62000},
        [8] = {8, 0, 23, 0x62000}, [9] = {4, 12, 11, 0x5041400}, [10] = {6, 0, 23, 0x5041800},
        [11] = {4, 0, 23, 0x4092800}, [13] = {1, 12, 11, 0x62000}, [15] = {1, 0, 23, 0x62000},
        [16] = {6, 0, 23, 0x5041800}, [17] = {1, 8, 11, 0x5062000},
        [18] = {1, 8, 11, 0x62000}, [19] = {1, 8, 11, 0x62000}
    };
    if (weapon < 0 || weapon >= 20 || !weapons[weapon].count) return 0;
    const unsigned index = (back ? 0 : weapons[weapon].start) + (roll & weapons[weapon].mask);
    out->part = points[index].part;
    out->local = points[index].local;
    out->effect = weapons[weapon].effect;
    return (int)weapons[weapon].count;
}
