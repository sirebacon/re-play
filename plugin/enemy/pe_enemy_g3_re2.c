/* RE2's G in its third form (pe_enemy_g3_re2.h: EM33.C Em133, Em33_Init, Em33_Move, Em33_Mv_combo, Em33_Mv_critical,
 * Em33_Mv_ikaku, Em33_Mv_taiki, Em33_Mv_tojo, Em33_Mv_walk, Em33_sce00, Em33_sce10, Em33_sce20, Em33_sce30,
 * Em33_sce40, Em33_Yure_ck, Arm_spark_ck, Ck_core_tate, Ck_core_yoko, Set_sabun). Each rule's routine in EM33.C is named beside it. Its landing
 * takes no life: the routine tests an arm as it lands, but only while it hasn't struck, which it sets as it
 * comes down, and the clip marks no frame as hitting. */
#include "pe_enemy_g3_re2.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* one chance bit of 16 (n: how many of them it takes) */
static int of16(double (*rnd)(void), int n) { return (int)(rnd() * 16) < n; }
static int faces(const PeG3Sees *s, int turn) { return s->bearing >= -turn && s->bearing < turn; }

const PeG3Touch pe_g3_touch[PE_G3_TOUCHES] = {{13, 1700}, {19, 1500}, {6, 800}, {9, 1200}, {6, 1200}};

void pe_g3_begin(PeG3 *g) { memset(g, 0, sizeof *g); }

void pe_g3_frame(PeG3 *g) {
    if (g->pause[0]) g->pause[0]--;
    if (g->pause[1]) g->pause[1]--;
    if (g->no_jump) g->no_jump--;
}

int pe_g3_kills(const PeG3Sees *s) { return s->life < 20 && !s->same_way; }

/* Mv_atck_ck */
int pe_g3_choose(PeG3 *g, const PeG3Sees *s, double (*rnd)(void)) {
    const int ahead = faces(s, 0x300);
    if (pe_g3_kills(s)) return !g->pause[0] && ahead && s->dist < 3500 ? PE_G3_AIMS : PE_G3_WALKS;
    if (g->roused) return !g->pause[0] && ahead && s->dist < 3000 ? PE_G3_COMBO : PE_G3_WALKS;
    if (g->pause[0] && g->pause[1]) {
        g->pause[rnd() < 0.5] = 0;
        return PE_G3_WALKS;
    }
    const int left = s->bearing < -1;
    return !g->pause[left] && ahead && s->dist < (left ? 3000 : 4000) ? (left ? PE_G3_ARM_LEFT : PE_G3_ARM) : PE_G3_WALKS;
}

/* Mv_turn_ck */
int pe_g3_turns(PeG3 *g, const PeG3Sees *s, double (*rnd)(void)) {
    return s->dist < 4500 && !faces(s, 0x400) && (of16(rnd, 6) || g->turn_on);
}

/* Em33_Mv_turn */
int pe_g3_turn_begins(PeG3 *g, const PeG3Sees *s) {
    int step = faces(s, 0x40) ? 0 : s->bearing < 0 ? -0x40 : 0x40;
    const int way = step > 0 ? 1 : -1;
    if (g->turned == way && ++g->turns >= 3) step = -step, g->turns = 0;
    g->turned = way, g->turn_on = 0;
    return step;
}

int pe_g3_turn(int dist) { return dist > 5000 ? 0x20 : 0x18; }

/* Em33_Mv_atck, Em33_Mv_atck00, Em33_Mv_atck10 */
int pe_g3_arm_open(int move, int count) {
    return move == PE_G3_ARM ? count >= 25 && count <= 31 : count >= 14 && count <= 17;
}
void pe_g3_arm_begins(PeG3 *g, double (*rnd)(void)) {
    g->both = of16(rnd, 4), g->second = g->turn_on = g->hit = g->turns = 0;
}
int pe_g3_arm_next(PeG3 *g, int move, int count, const PeG3Sees *s, double (*rnd)(void)) {
    if (!g->both || g->second || count < (move == PE_G3_ARM ? 31 : 18)) return 0;
    g->second = 1;
    if (!faces(s, 0x440) && !of16(rnd, 4)) {
        g->turn_on = 1;
        return 0;
    }
    g->hit = 0;
    return move == PE_G3_ARM ? PE_G3_ARM_LEFT : PE_G3_ARM;
}
void pe_g3_arm_ends(PeG3 *g, int move, double (*rnd)(void)) {
    const int landed = g->hit ? 15 : 0;
    if (!g->turn_on) g->pause[move == PE_G3_ARM_LEFT] = landed + 10 + (int)(rnd() * 8);
    g->no_jump = landed * 4 + 60;
}

/* Em33_Mv_combo00, Em33_Mv_combo10, Combo_atck_ck: the frames its clip marks, each with its blow */
int pe_g3_combo_open(const PeG3 *g, int count) {
    static const struct { int from, to, blow; } k[] = {{14, 15, 4}, {26, 28, 3}, {34, 36, 2}, {45, 49, 1}};
    for (int i = 0; i < 4; i++)
        if (count >= k[i].from && count <= k[i].to) return k[i].blow == g->hit ? 0 : k[i].blow;
    return 0;
}
int pe_g3_combo_damage(int blow) { return blow > 2 ? 10 : 20; }
int pe_g3_combo_carries(int count) {   /* Em33_pldmg_combo1, catch_parts_tbl */
    return count == 14 || count == 15 ? 9 : count >= 27 && count <= 29 ? 6 : -1;
}

/* Arm_spark_ck, as Em33_Mv_atck10 and Em33_Mv_combo10 ask it: the frames their clips mark for it (0x1000000), and the
 * part past the one that strikes (touch_tbl). A combo's is that of its blow that landed last, its first until one has. */
int pe_g3_scrape_arm(int move) { return move == PE_G3_ARM ? 14 : 20; }
int pe_g3_scrapes(const PeG3 *g, int move, int count) {
    static const signed char k_combo[] = {7, 20, 7, 10, 7};
    if (move == PE_G3_ARM) return count >= 22 && count <= 32 ? pe_g3_scrape_arm(move) : -1;
    if (move == PE_G3_ARM_LEFT) return count >= 11 && count <= 19 ? pe_g3_scrape_arm(move) : -1;
    if (move != PE_G3_COMBO || (count != 33 && count != 34 && count != 44 && count != 46)) return -1;
    return k_combo[g->hit >= 0 && g->hit < (int)sizeof k_combo ? g->hit : 0];
}
int pe_g3_scrapes_at(int x, int z) { return x > -3700 && x < 15400 && z > -22000 && z < -11000; }

/* jump_ck_main / jump_dest_tbl: a bit for each area she can be in without it jumping, by the area it is in */
int pe_g3_out_of_reach(int from, int to, int low) {
    static const unsigned short k[2][PE_G3_AREAS] = {
        {0x013, 0x007, 0x4CE, 0x488, 0x333, 0x330, 0x4CE, 0x4CE, 0x330, 0x330, 0x4CE},
        {0x013, 0x007, 0x046, 0x488, 0x031, 0x130, 0x4C4, 0x4C8, 0x320, 0x300, 0x4C8}};
    if (from < 0 || from >= PE_G3_AREAS || to < 0 || to >= PE_G3_AREAS) return 0;
    return !(k[!!low][from] >> to & 1);
}
/* Mv_jump_ck */
int pe_g3_jumps(const PeG3 *g, int from, int to, int low, double (*rnd)(void)) {
    return !g->no_jump && pe_g3_out_of_reach(from, to, low) && of16(rnd, 3);
}
/* down_dest_tbl */
int pe_g3_lands_in(int her_area) {
    static const unsigned char k[PE_G3_AREAS] = {0, 2, 2, 10, 5, 5, 6, 10, 8, 8, 10};
    return her_area >= 0 && her_area < PE_G3_AREAS ? k[her_area] : -1;
}

void pe_g3_jump_begins(PeG3Jump *j, double x, double z) {
    memset(j, 0, sizeof *j);
    j->phase = PE_G3_CROUCHES, j->x = x, j->z = z;
    j->ahead = floor(floor(hypot(PE_G3_ROOF_X - x, PE_G3_ROOF_Z - z)) / 17), j->up = -1354;
    j->to_x = PE_G3_ROOF_X, j->to_z = PE_G3_ROOF_Z;
}

/* along the line to where it comes down */
static void flies(PeG3Jump *j) {
    const double dx = j->to_x - j->x, dz = j->to_z - j->z, left = hypot(dx, dz), go = j->ahead < left ? j->ahead : left;
    if (left > 0) j->x += dx / left * go, j->z += dz / left * go;
    j->y += j->up;
    j->up += 80;
}

/* Em33_Mv_jump00, Em33_Mv_jump10, Em33_Mv_jump20 */
int pe_g3_jump_step(PeG3Jump *j, int count, int strides, double her_x, double her_z, double to_x, double to_z) {
    const int was = j->phase;
    j->turns_to_her = 0;
    switch (j->phase) {
    case PE_G3_CROUCHES:
        if (count >= PE_G3_TAKES_OFF) j->phase = PE_G3_RISES;
        break;
    case PE_G3_RISES:
        flies(j);
        if (j->up >= 0 && j->y >= PE_G3_ROOF_Y) {
            j->phase = PE_G3_ON_ROOF, j->x = PE_G3_ROOF_X, j->y = PE_G3_ROOF_Y, j->z = PE_G3_ROOF_Z;
            j->roof = (int)hypot(PE_G3_ROOF_X - her_x, PE_G3_ROOF_Z - her_z) >> 4;
        }
        break;
    case PE_G3_ON_ROOF:
        j->roof -= strides < 0 ? -strides : strides;
        if (j->roof >= 0) break;
        j->phase = PE_G3_CROUCHES_ABOVE, j->to_x = to_x, j->to_z = to_z, j->up = -852;
        j->ahead = floor(floor(hypot(to_x - j->x, to_z - j->z)) / 22);
        break;
    case PE_G3_CROUCHES_ABOVE:
        if (count >= PE_G3_TAKES_OFF) j->phase = PE_G3_FALLS;
        break;
    case PE_G3_FALLS:
        flies(j);
        if (j->up >= 852 && j->ahead) j->ahead = 0, j->turns_to_her = 1;
        if (j->y + 200 >= 0) j->phase = PE_G3_LANDED, j->x = j->to_x, j->y = 0, j->z = j->to_z;
        break;
    default: break;
    }
    return j->phase != was;
}
int pe_g3_jump_aloft(const PeG3Jump *j) { return j->phase >= PE_G3_RISES && j->phase <= PE_G3_FALLS; }

void pe_g3_jump_ends(PeG3 *g, double (*rnd)(void)) { g->turns = 0, g->no_jump = 60 + (of16(rnd, 10) ? 60 : 0); }

/* EM33.C Em33_Die and Die_move_rot. The room guide selects the way out and the height of the ledge. */
void pe_g3_death_begin(PeG3Death *d, int area, int facing) {
    static const int escape[] = {2048, 2560, 3072, 0, 1536, 1024, 3072, 3072, 1024, 1024, 3072, 0};
    const int direction = area >= 0 && area < 12 ? escape[area] : facing & 0xFFF;
    *d = (PeG3Death){.move = 4, .direction = direction, .wall_height = direction & 0x3FF ? 1500 : 1600};
}

static int death_turn(int facing, int target, int step) {
    int delta = target - (facing & 0xFFF);
    if (abs(delta) < step) return 0;
    if (abs(delta) >= 0x800) delta = -delta;
    return delta > 0 ? step : -step;
}

/* The PS1 EDD marks (bit 16) are at frames 31, 21 and 12 on moves 17, 18 and 19.
 * Both US discs agree. The importer retains the poses but discards those bits. */
PeG3DeathFrame pe_g3_death_step(PeG3Death *d, int facing, int at_wall) {
    PeG3DeathFrame out = {.sound = -1};
    int next = d->move;
    switch (d->move) {
    case 4:
        out.travel = 1;
        if (++d->frame == 40) next = 2;
        break;
    case 2:
        out.turn = death_turn(facing, d->direction, 16);
        if ((at_wall || d->runs >= 2) && abs(d->direction - ((facing + out.turn) & 0xFFF)) < 0x400) {
            next = 17;
            out.sound = 12;
        } else {
            out.travel = 1;
            if (d->frame == 0 || d->frame == 34) out.sound = 8;
            if (++d->frame == 82) {
                d->frame = 0;
                ++d->runs;
            }
        }
        break;
    case 17:
        out.turn = death_turn(facing, d->direction, 24);
        out.travel = 1;
        if (++d->frame == 31) next = 18;
        break;
    case 18:
        if (++d->frame == 21 && ++d->passes == 2) next = 19;
        if (d->frame == 30) d->frame = 0;
        break;
    case 19:
        if (!d->airborne) {
            if (++d->frame == 12) {
                d->airborne = 1;
                d->vertical = 1000;
            }
        } else {
            if (d->frame < 17) ++d->frame;
            out.forward = 220;
            d->lift += d->vertical;
            d->vertical -= 160;
            if (d->vertical < 0 && d->lift < d->wall_height) {
                d->lift = d->wall_height;
                next = 15;
                out.sound = d->wall_height == 1500 ? 9 : 8;
            }
        }
        break;
    case 15:
        if (++d->frame == 6) {
            next = 20;
            d->vertical = 900;
            d->rising = 1;
            out.sound = 6;
        }
        break;
    case 20:
        if (d->rising) {
            out.forward = 220;
            d->lift += d->vertical;
            d->vertical -= 160;
            if (d->vertical <= 0) {
                d->rising = 0;
                out.sound = 14;
            }
        }
        if (d->frame < 19) ++d->frame;
        else if (!d->rising) {
            d->lift += 180;
            out.finished = d->lift > 13000;
        }
        break;
    }
    if (next != d->move) {
        d->move = next;
        d->frame = 0;
        out.restart = 1;
    }
    return out;
}
