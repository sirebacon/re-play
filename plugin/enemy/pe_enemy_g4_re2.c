/* EM34.C Em34_pos_set, Em34_mv03_br (its ledges), Em34_mv10, Em34_mv0b (its fifth way), Em34_mv06: G's fourth form
 * on the ledges of its room (pe_enemy_g4_re2.h). RE-Play's own code; the numbers are the routines'. */
#include "pe_enemy_g4_re2.h"

#include <math.h>
#include <string.h>

/* two halves of the room: x -18000 and -9000 are the ledges, each with four spots along z */
static const short k_up[2 * PE_G4_UPS][2] = {
    {-18000, -11000}, {-18000, -14500}, {-18000, -18000}, {-18000, -21300},
    {-9000, -11000},  {-9000, -14500},  {-9000, -18000},  {-9000, -21300},
};
/* and eight on the floor round each half */
static const short k_down[2 * PE_G4_DOWNS][2] = {
    {-21800, -7400},  {-21800, -16200}, {-21800, -25100}, {-18000, -25200},
    {-13200, -25200}, {-13200, -16100}, {-13200, -7300},  {-17900, -7300},
    {-13800, -7300},  {-13900, -16200}, {-13900, -25400}, {-9200, -25400},
    {-5100, -25400},  {-5100, -16700},  {-5100, -7200},   {-9100, -7200},
};
enum { FIRST_HALF_BELOW = -15000, SECOND_HALF_ABOVE = -11800 };

void pe_g4_up_spot(int n, int out[2]) { out[0] = k_up[n & 7][0], out[1] = k_up[n & 7][1]; }
void pe_g4_down_spot(int n, int out[2]) { out[0] = k_down[n & 15][0], out[1] = k_down[n & 15][1]; }

static int way_to(const int from[2], int x, int z) {
    return (int)lround(atan2(-(double)(z - from[1]), (double)(x - from[0])) * 2048 / acos(-1.0)) & 0xFFF;
}
/* RE2's Goto00_ck: 0 once the bearing is within `cone` of the facing */
static int off(int dir, int to, int cone) { return ((to - dir + cone) & 0xFFF) >= cone * 2; }

void pe_g4_spots(PeG4Spots *s, const int pos[2], int dir, const int her[2], int on_ledge, int pick) {
    int half = pick & 1;
    if (pos[0] < FIRST_HALF_BELOW) half = 0;
    if (pos[0] > SECOND_HALF_ABOVE) half = 1;
    memset(s, 0, sizeof *s);
    const int ledge = on_ledge ? !half : half;   /* up on one, it looks to the other */
    for (int i = 0; i < PE_G4_UPS; i++) {
        const int n = ledge * PE_G4_UPS + i;
        if (!off(dir, way_to(pos, k_up[n][0], k_up[n][1]), PE_G4_UP_CONE)) s->up[s->ups++] = n;
    }
    double best = -1;
    for (int i = 0; i < PE_G4_DOWNS; i++) {
        const int n = half * PE_G4_DOWNS + i;
        const double d = hypot(her[0] - k_down[n][0], her[1] - k_down[n][1]);
        if (best < 0 || d < best) best = d, s->down = n;
    }
}

int pe_g4_jump_spot(const PeG4Spots *s, int rnd) { return s->ups ? s->up[(unsigned)rnd % (unsigned)s->ups] : -1; }

int pe_g4_drop_spot(const PeG4Spots *s, int rnd) {
    const int n = (s->down + ((unsigned)rnd % 3u + 3)) & 7;
    return s->down >= PE_G4_DOWNS ? n + PE_G4_DOWNS : n;
}

/* Later choices win over earlier ones, as RE2 sets its next routine over and over in the one frame */
int pe_g4_ledge_choose(PeG4Ledge *l, const PeG4LedgeView *v, int (*rnd)(void)) {
    const int ups = v->spots.ups;
    int go = PE_G4_STAYS;
    if (!l->on_ledge) {
        if (v->stays_down) return go;
        if (v->off2) l->etc_timer++;
        if (ups >= 3 && v->off2 && !l->rest) go = PE_G4_UP, l->jump_num = (rnd() & 1) + 1;
        if (ups && v->off0 && l->rest < 45 && l->etc_timer > 100) go = PE_G4_UP, l->jump_num = (rnd() & 1) + 1;
        if (!v->off1 && v->dist > 3000 && !l->rest && v->sees) go = PE_G4_POUNCE;
        if (l->up_cnt >= 5 && ups) go = PE_G4_UP, l->jump_num = (rnd() & 3) + 1;
        if (l->etc_timer > 200) {
            go = v->sees ? PE_G4_POUNCE : PE_G4_STAYS;
            if ((rnd() & 3) && ups) go = PE_G4_UP, l->jump_num = (rnd() & 1) + 1;
        }
        if (v->dist > 8000 && !l->rest && !v->sees) go = PE_G4_STAYS;
        return go;
    }
    l->etc_timer++;
    if (ups >= 3) {
        go = PE_G4_ACROSS, l->etc_timer = 0;
        if (l->jump_num) l->jump_num--;
    }
    if (!l->jump_num && !v->off1) {
        go = PE_G4_POUNCE, l->etc_timer = 0;
        if (v->dist > 8000 || !(rnd() & 3)) go = PE_G4_DOWN;
    }
    if (l->etc_timer > 150) {
        go = v->dist > 8000 ? PE_G4_DOWN : PE_G4_POUNCE;
        if (ups) {
            go = PE_G4_ACROSS, l->etc_timer = 0;
            if (l->jump_num) l->jump_num--;
        }
    }
    return go;
}

void pe_g4_ledge_landed(PeG4Ledge *l, int ground) {
    l->on_ledge = ground >= PE_G4_LEDGE;
    l->rest = 90;
}

/* ---- the jumps ---- */

enum {
    UP_TAKEOFF = 19, UP_RISE = -1100, UP_FRAMES = 18,          /* Em34_mv10, routine 16 */
    ACROSS_RISE = -800, ACROSS_FRAMES = 16,                    /* routine 17 */
    UP_FALL = 120,                                             /* its fall, less Jyu a frame, Jyu growing by 2 */
    DOWN_TAKEOFF = 18, DOWN_RISE = -600, DOWN_FALL = 140,      /* Em34_mv0b */
    DOWN_FRAMES = 5,                                           /* its speed: the way to the spot over 5 */
};

void pe_g4_jump_begin(PeG4Jump *j, int way, const int to[2], int rise) {
    memset(j, 0, sizeof *j);
    j->way = way, j->phase = PE_G4_WINDS_UP, j->to[0] = to[0], j->to[1] = to[1], j->rise = rise;
}

static int sign_of(int v) { return v < 0; }

PeG4JumpStep pe_g4_jump_step(PeG4Jump *j, const int pos[2], int wound_up, int landing_done, int ground) {
    PeG4JumpStep s = {.clip = -1};
    const int down = j->way == PE_G4_DOWN;
    const int fall = down ? DOWN_FALL : UP_FALL;
    const int up = j->frame >= (down ? DOWN_TAKEOFF : UP_TAKEOFF);   /* off the ground */
    switch (j->phase) {
    case PE_G4_WINDS_UP:
        if (!up) {
            if (++j->frame < (down ? DOWN_TAKEOFF : UP_TAKEOFF)) break;
            s.off = 1;
            if (down) {
                const double dx = j->to[0] - pos[0], dz = j->to[1] - pos[1], far = hypot(dx, dz);
                const int spd = (int)(far / DOWN_FRAMES);
                j->spd[0] = far > 0 ? (int)(spd * dx / far) : 0, j->spd[1] = far > 0 ? (int)(spd * dz / far) : 0;
                j->slow[0] = -(j->spd[0] / 5), j->slow[1] = -(j->spd[1] / 5);
                j->spd_y = DOWN_RISE;
            } else {
                j->spd_y = j->way == PE_G4_ACROSS ? ACROSS_RISE : UP_RISE;
                j->left = j->way == PE_G4_ACROSS ? ACROSS_FRAMES : UP_FRAMES;
            }
            break;
        }
        if (wound_up) {
            j->phase = PE_G4_RISES;
            if (!down) s.clip = PE_G4_RISES;
        }
        /* fall through: up, it rises from the frame after it leaves */
    case PE_G4_RISES:
    case PE_G4_FALLS:
        j->rise -= j->spd_y;
        j->spd_y += fall - j->jyu;
        j->jyu += 2;
        if (!down && j->phase == PE_G4_RISES && j->spd_y > 0) j->phase = PE_G4_FALLS, s.clip = PE_G4_FALLS;
        if (j->phase != PE_G4_WINDS_UP || down) {
            if (j->rise < ground) {
                j->rise = ground, j->spd_y = 0, j->phase = PE_G4_LANDS, s.clip = PE_G4_LANDS, s.landed = 1;
            }
        }
        if (down) s.go[0] = j->spd[0], s.go[1] = j->spd[1];
        break;
    case PE_G4_LANDS:
        if (down) {
            for (int a = 0; a < 2; a++) {
                j->spd[a] += j->slow[a];
                if (sign_of(j->spd[a]) == sign_of(j->slow[a])) j->spd[a] = 0;
            }
            s.go[0] = j->spd[0], s.go[1] = j->spd[1];
        }
        if (landing_done) j->phase = PE_G4_LANDED;
        break;
    default:
        break;
    }
    if (j->left) {   /* up or across: it closes on the spot over its frames in the air */
        const double dx = j->to[0] - pos[0], dz = j->to[1] - pos[1], far = hypot(dx, dz);
        const int step = (int)(far / j->left);
        if (far > 0) s.go[0] = (int)lround(step * dx / far), s.go[1] = (int)lround(step * dz / far);
        j->left--;
    }
    if (s.landed) j->left = 0;   /* (its step goes on through the frame it lands in, then stops) */
    return s;
}
