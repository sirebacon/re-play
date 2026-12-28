/* The arms of G's last form: see pe_enemy_arm_re2.h. The numbers are EM37.C's and EM36.C's; the blending of
 * one move into the next is JOINT.C's (J_seq), and the bending of the skin EM_SUB.C's (MulJh, Jh_sort). */
#include "pe_enemy_arm_re2.h"

#include <math.h>
#include <string.h>

#define PI 3.14159265358979323846

/* its joints along x from the one before (the model's own) */
static const int k_out[PE_G_ARM_JOINTS] = {0, 3750, 3003, 1508};

static unsigned roll(const PeGArmHost *h) { return h->rnd ? h->rnd(h->ctx) & 0xFF : 0; }
static void sound(const PeGArmHost *h, int n) { if (h->sound) h->sound(h->ctx, n); }
static void shake(const PeGArmHost *h, int motor, int frames, int from, int to, int delay) {
    if (h->shake) h->shake(h->ctx, motor, frames, from, to, delay);
}

/* ---- its moves ---- */

static void move_to(PeGArm *a, int move, int count, int blend) { a->move = move, a->count = count, a->blend = blend; }

/* a turn on its way from `old` to `now` by the short way round, `w` of 4096 still the old one's */
static int between(int old, int now, int w) {
    old &= 0xFFF, now &= 0xFFF;
    if (now - old > 0x800) now -= 0x1000;
    else if (now - old < -0x800) now += 0x1000;
    return ((old * w >> 12 << 12) + now * (0x1000 - w)) >> 12;
}

/* Joint_move: shows the frame it is on and goes on to the next; 1 as it wraps round. `late` of 4096 is the
 * share of the pose before for each frame of blending left. */
static int play(PeGArm *a, const PeImpAnimation *moves, int late) {
    const PeImpMove *mv = moves && (uint32_t)a->move < moves->moves ? &moves->move[a->move] : NULL;
    if (!mv || !mv->frames || !mv->data || moves->bones < PE_G_ARM_JOINTS) return 1;
    const unsigned at = (unsigned)a->count < mv->frames ? (unsigned)a->count : mv->frames - 1;
    const int16_t *d = mv->data + (size_t)at * (3 + 3 * (size_t)moves->bones);
    const int w = late * a->blend;
    for (int k = 0; k < 3; k++)
        a->root[k] = (int16_t)(a->blend ? ((d[k] * (0x1000 - w) >> 12 << 12) + a->root[k] * w) >> 12 : d[k]);
    for (int j = 0; j < PE_G_ARM_JOINTS; j++)
        for (int k = 0; k < 3; k++) {
            const int now = d[3 + 3 * j + k];
            a->joint[j][k] = (int16_t)(a->blend ? between(a->joint[j][k], now, w) : now);
        }
    if (a->blend) a->blend--;
    if (++a->count < (int)mv->frames) return 0;
    a->count = 0;
    return 1;
}

/* ---- where it is ---- */

static void turned(const int16_t turn[3], double m[3][3]) {   /* RotMatrix: about x, by y, by z */
    const double x = turn[0] * PI / 2048, y = turn[1] * PI / 2048, z = turn[2] * PI / 2048;
    const double cx = cos(x), sx = sin(x), cy = cos(y), sy = sin(y), cz = cos(z), sz = sin(z);
    const double r[3][3] = {{cy * cz, -cy * sz, sy},
                            {cx * sz + sx * sy * cz, cx * cz - sx * sy * sz, -sx * cy},
                            {sx * sz - cx * sy * cz, sx * cz + cx * sy * sz, cx * cy}};
    memcpy(m, r, sizeof r);
}
static void times(const double a[3][3], const double b[3][3], double out[3][3]) {
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++) out[r][c] = a[r][0] * b[0][c] + a[r][1] * b[1][c] + a[r][2] * b[2][c];
}

/* `first`, `length`: how far along their parents joint 1 and the ones after it are, of 4096 (Em37_trans's own
 * chain leaves them whole) */
static void chain(const PeGArm *a, int first, int length, PeGArmJoint j[PE_G_ARM_JOINTS]) {
    double body[3][3], own[3][3];
    turned(a->turn, body);
    for (int i = 0; i < PE_G_ARM_JOINTS; i++) {
        const double at[3] = {i ? k_out[i] * (double)(i == 1 ? first : length) / 4096 : a->root[0], i ? 0 : a->root[1], i ? 0 : a->root[2]};
        const double (*up)[3] = i ? j[i - 1].m : body;
        turned(a->joint[i], own);
        for (int r = 0; r < 3; r++)
            j[i].t[r] = (i ? j[i - 1].t[r] : 0) + up[r][0] * at[0] + up[r][1] * at[1] + up[r][2] * at[2];
        times(up, own, j[i].m);
    }
}
void pe_g_arm_joints(const PeGArm *a, PeGArmJoint out[PE_G_ARM_JOINTS]) {
    chain(a, a->held ? PE_G_ARM_WHOLE : a->size[0], a->held ? a->hold_size : a->size[0], out);
}

/* Its skin is one mesh of thirteen rings and a tip, each hung on two joints (G5s_jh0_tbl to G5s_jh2_tbl) */
static const PeReBendRing k_ring[] = {
    {0, 0, 4096},    {1123, 0, 3296}, {2091, 0, 2496}, {3000, 0, 1600}, {3750, 0, 800},
    {4500, 0, 0},    {5250, 1, 3072}, {6000, 1, 2048}, {6750, 1, 1024}, {7500, 1, 0},
    {8250, 2, 3072}, {9000, 2, 2048}, {9253, 2, 1024}, {9366, 2, 0},
};
const PeReBend pe_g_arm_bend = {0x37, k_ring, sizeof k_ring / sizeof *k_ring};

void pe_g_arm_skin(const PeGArm *a, const PeGArmJoint j[PE_G_ARM_JOINTS], const double rest[3], double out[3]) {
    const PeReBendRing *ring = pe_re_bend_at(&pe_g_arm_bend, rest[0]);
    const int first = ring->part;
    const double share = ring->share / 4096.0;
    int along = 0;
    double p[3], q[3];
    for (int i = 0; i <= first; i++) along += k_out[i];
    for (int r = 0; r < 3; r++) {
        const double x0 = rest[0] - along, x1 = x0 - k_out[first + 1];
        const double p0 = j[first].t[r] + j[first].m[r][0] * x0 + j[first].m[r][1] * rest[1] + j[first].m[r][2] * rest[2];
        const double p1 = j[first + 1].t[r] + j[first + 1].m[r][0] * x1 + j[first + 1].m[r][1] * rest[1] +
                          j[first + 1].m[r][2] * rest[2];
        p[r] = share * p0 + (1 - share) * p1 - j[0].t[r];
    }
    if (a->held) {                             /* ... or along the room's (Be_flg 0x2000) */
        for (int r = 0; r < 3; r++) out[r] = j[0].t[r] + p[r] * a->size[r] / 4096.0;
        return;
    }
    /* Jh_sort sizes the whole mesh once more, along joint 0's own axes and about it */
    for (int c = 0; c < 3; c++)
        q[c] = (j[0].m[0][c] * p[0] + j[0].m[1][c] * p[1] + j[0].m[2][c] * p[2]) * a->size[c] / 4096.0;
    for (int r = 0; r < 3; r++) out[r] = j[0].t[r] + j[0].m[r][0] * q[0] + j[0].m[r][1] * q[1] + j[0].m[r][2] * q[2];
}

void pe_g_arm_seat(const PeGArm *a, const int seat[3], int out[3]) {
    memcpy(out, seat, 3 * sizeof *out);
    if (a->seat != PE_G_ARM_SEATED_LOW) return;
    out[1] = out[1] / 2 - 1300 - (a->no == 1 || a->no == 2 ? 200 : 0);
    out[2] /= 2;
}

/* ---- what it does ---- */

void pe_g_arm_begin(PeGArm *a, int no) {
    memset(a, 0, sizeof *a);
    a->no = no & 3;
    a->size[1] = a->size[2] = PE_G_ARM_WHOLE;
    memset(a->rgb, 0x80, sizeof a->rgb);
}
void pe_g_arm_do(PeGArm *a, int act, int step) {
    if (act >= 0) a->act = act;
    a->step = step;
}
static void turn_to(PeGArm *a, int x, int y, int z) { a->turn[0] = (int16_t)x, a->turn[1] = (int16_t)y, a->turn[2] = (int16_t)z; }

/* Goto00: it turns towards her by up to `step` */
static void face_her(PeGArm *a, const PeGArmView *v, int step) {
    const int to = (int)lround(atan2(-(v->aya_z - a->pos[2]), v->aya_x - a->pos[0]) * 2048 / PI);
    const int off = ((to - a->turn[1]) & 0xFFF) >= 0x801 ? ((to - a->turn[1]) & 0xFFF) - 0x1000 : (to - a->turn[1]) & 0xFFF;
    a->turn[1] = (int16_t)((a->turn[1] + (off > step ? step : off < -step ? -step : off)) & 0xFFF);
}

/* its root shakes: up to 15 either way in each axis, a frame one way and the next the other */
static void tremble(PeGArm *a, const PeGArmHost *h) {
    for (int k = 0; k < 3; k++) a->pos[k] += (int)(roll(h) & 0xF) * (1 - (a->t0 & 1) * 2);
}

/* its blood: kinds 0 and 1, or 0x10 and 0x11, `size` and up to 2040 more; thrown about its joint unless `still` */
static void bleeds(const PeGArm *a, const PeGArmHost *h, unsigned kind, unsigned size, int joint, int still) {
    if (!h->blood) return;
    int16_t ofs[3] = {0, 0, 0};
    for (int k = 0; k < 3 && !still; k++) ofs[k] = (int16_t)(0x80 - (int)roll(h));
    const uint32_t bit = (((uint32_t)roll(h) & 1) + kind) << 16;
    h->blood(h->ctx, bit | (((uint32_t)roll(h) << 3) + size), a->turn[1], joint, ofs);
}

static void done(PeGArm *a) { a->act = PE_G_ARM_IN, a->step = 0; }

static int sweeps(PeGArm *a, const PeImpAnimation *mv, const PeGArmView *v, const PeGArmHost *h) {
    static const short roll_at[PE_G_ARMS] = {896, 1088, 2976, 3200};
    static const unsigned char dips[2][4] = {{30, 55, 60, 70}, {38, 50, 52, 60}};
    const unsigned char *dip = dips[a->t3 & 1];
    int hit = 0;
    switch (a->step) {
    case 0:
        move_to(a, 0, 0, 0);
        a->step = 1, a->busy = 1;
        turn_to(a, roll_at[a->no], 0, -0x240);
        sound(h, 0); /* fall through */
    case 1:
        play(a, mv, 0x40);
        a->size[0] += 0x40;
        if (a->size[0] > 0xC00) a->step = 2, a->t3 = (int)(roll(h) & 1), move_to(a, 7 + a->t3, 0, 0x1F);
        if (a->size[0] > 2024) a->turn[2] = (int16_t)(a->turn[2] + 32 > 32 ? 32 : a->turn[2] + 32);
        break;
    case 2:
        play(a, mv, 0x80);
        a->size[0] += 0x40;
        if (a->size[0] > 0x1000) a->size[0] = 0x1000, a->step = 3;
        if (dip[0] < a->count && a->count < dip[1]) a->turn[2] += 8;
        break;
    case 3:
        if (play(a, mv, 0x80)) a->step = 4, move_to(a, 0, 0, 0x1F);
        if (dip[0] < a->count && a->count < dip[1]) a->turn[2] += 8;
        if (dip[2] < a->count && a->count < dip[3]) {
            a->turn[2] += 4;
            if (v->touched && !v->aya_hurt && v->parent_alive && v->aya_alive) hit = 15;
        }
        break;
    case 4:
        play(a, mv, 0x80);
        a->size[0] -= 0x40;
        if (a->size[0] < 0) a->size[0] = 0, a->busy = 0, done(a);
        break;
    }
    return hit;
}

static int stabs(PeGArm *a, const PeImpAnimation *mv, const PeGArmView *v, const PeGArmHost *h) {
    static const short how[PE_G_ARMS][2] = {{0x17, -0x80}, {0x15, -0x100}, {0x15, -0x100}, {0x17, -0x80}};
    int hit = 0;
    switch (a->step) {
    case 0:
        move_to(a, 0, 0, 0);
        a->step = 1, a->busy = 1, a->gentle = 1;
        a->turn[2] = how[a->no][1];
        face_her(a, v, 0x10);
        a->turn[0] = 0;
        sound(h, 0); /* fall through */
    case 1:
        face_her(a, v, 0x10);
        play(a, mv, 0x40);
        a->size[0] += 0x40;
        if (a->size[0] > 0xDF4) a->step = 2, a->t1 = 0, move_to(a, how[a->no][0], 0, 0x1F);
        a->turn[2] -= 8;
        break;
    case 2:
        a->size[0] += 0x40;
        if (a->size[0] > 0x1000) a->step = 3, a->size[0] = 0x1000;
        a->t3 = 0; /* fall through */
    case 3:
        if (a->count > 20) {
            const int z = a->turn[2] + a->t1;
            a->t1 += 8;
            a->turn[2] = (int16_t)(z > 0 ? 0 : z);
        }
        if (a->count > 25 && a->count < 33 && v->touched && v->aya_alive) {
            if (!v->aya_hurt) hit = 15, a->t3 = 1, a->again = 0;
            else if (!a->t3) hit = 10, a->t3 = 1, a->again = 1;          /* another blow has her already */
        }
        a->step += play(a, mv, 0x80);
        break;
    case 4: move_to(a, 0, 0, 0x3F), a->step = 5; /* fall through */
    case 5:
        play(a, mv, 0x40);
        a->size[0] -= 0x80;
        if (a->size[0] < 0) a->size[0] = 0, a->busy = a->gentle = 0, done(a);
        break;
    }
    return hit;
}

static void bursts(PeGArm *a, const PeImpAnimation *mv, const PeGArmHost *h) {
    static const unsigned char own[PE_G_ARMS] = {14, 14, 16, 15};
    switch (a->step) {
    case 0:
        move_to(a, own[a->no], 0, 0);
        if (a->no == 1) a->seat = PE_G_ARM_SEATED_LOW;
        turn_to(a, 0, 0, 0);
        a->size[0] = 0;
        break;
    case 1: a->step = 2, a->seat = PE_G_ARM_STAYS, sound(h, 0); /* fall through */
    case 2:
        a->step += play(a, mv, 0x100);
        a->size[0] = a->size[0] + 0x100 > 0x1000 ? 0x1000 : a->size[0] + 0x100;
        break;
    case 3:
        move_to(a, 0, 0, 7);
        a->t0 = 0, a->step = 4, a->quake = 7;
        sound(h, 2); /* fall through */
    case 4:                                    /* it has hit: jolts back, and settles */
        if (a->t0 < 5) a->pos[0] -= a->t0 * 10;
        if (a->t0 >= 6 && a->t0 < 35) a->pos[0] += 10;
        if (a->t0 == 36) a->step = 5;
        a->t0++;
        break;
    case 5: a->t0 = 0; break;                  /* ... until G starts to pull itself in */
    case 6:
        if (a->t0 < 20) a->pos[0] -= a->t0;
        if (a->t0 >= 16 && a->t0 < 180) tremble(a, h);
        if (a->t0 > 160) a->pos[0] += 5;
        if (a->t0 == 180) a->step = 7;
        a->t0++;
        break;
    case 8:
        play(a, mv, 0x200);
        a->size[0] -= 0x40;
        a->turn[1] = (int16_t)(a->turn[1] + (a->no >= 2 ? 0x10 : -0x10));
        if (a->size[0] < 0x800) a->size[0] = 0, a->step = 9, sound(h, 0);
        break;
    }
}

/* how the grip bends it: joint 0 one way, the rest the other */
static void bend(PeGArm *a, int by, int tip) {
    a->joint[0][2] += (int16_t)by, a->joint[1][2] -= (int16_t)by, a->joint[2][2] -= (int16_t)by, a->joint[3][2] -= (int16_t)tip;
}

/* mv09's and mv0b's steps 1 to 5: it lashes out, bending back, until its tip meets the tunnel, and holds there
 * from step 6 on */
static void lashes(PeGArm *a, const PeImpAnimation *mv, const PeGArmHost *h) {
    switch (a->step) {
    case 1:
        play(a, mv, 0x40);
        a->size[0] += a->t0, a->t0 += 8;
        if (a->size[0] > 0xC00) a->step = 2, move_to(a, 2, 0, 0x1F);
        a->turn[2] -= (int16_t)a->t1, a->t1 -= 4;
        break;
    case 2:
        play(a, mv, 0x80);
        a->size[0] += a->t0, a->t0 += 0x10;
        if (a->size[0] > 0x1000) a->size[0] = 0x1000, a->step = 3, sound(h, 15);
        /* fall through */
    case 3: {
        PeGArmJoint j[PE_G_ARM_JOINTS];
        a->turn[2] -= (int16_t)a->t1;
        if (a->step == 3) a->t1 -= 4;
        chain(a, PE_G_ARM_WHOLE, PE_G_ARM_WHOLE, j);   /* 1500 past its last joint: the tunnel's floor, roof and sides */
        const double y = a->pos[1] + j[3].t[1] + j[3].m[1][0] * 1500, z = a->pos[2] + j[3].t[2] + j[3].m[2][0] * 1500;
        if (!a->t2 && (y > 0 || y < -5000 || z < -27000 || z > -19800)) a->step = 4;
        break;
    }
    case 4:
        a->t1 = 0x40, a->t0 = 60, a->step = 5, a->t2 = 1, a->quake = 7;
        if (a->act == PE_G_ARM_GRIPS) a->seat = PE_G_ARM_STAYS;
        sound(h, 2); /* fall through */
    case 5: {
        if (a->t0-- == 0) {
            a->step = 6, move_to(a, 0, 0, 0x3F), a->t0 = 8;
            if (a->act == PE_G_ARM_HAULS) a->hold_x = a->pos[0] + 0x2000, a->hold_size = a->size[0];
        }
        bend(a, a->t1, a->t1 >> 1);
        a->t1 -= a->t2 * 2;
        if (!a->t1) a->t0 = 0;
        const int all = (a->turn[2] + a->joint[0][2] + a->joint[1][2] + a->joint[2][2] + a->joint[3][2]) & 0xFFF;
        if (all > 0x800) bend(a, -a->t1, -(a->t1 >> 1)), a->t1 = a->t2 = 0;
        break;
    }
    }
}

static void grips(PeGArm *a, const PeImpAnimation *mv, const PeGArmHost *h) {
    static const short aim[PE_G_ARMS][3] = {{2304, 0, 128}, {2816, 0, 128}, {64, 0, -64}, {1920, 0, 128}};
    switch (a->step) {
    case 0:
        move_to(a, 0, 0, 0);
        turn_to(a, aim[a->no][0], aim[a->no][1], aim[a->no][2]);
        a->t1 = 0x40, a->t2 = a->t0 = 0, a->seat = PE_G_ARM_SEATED_LOW, a->step = 1, a->size[0] = 0;
        sound(h, 0); /* fall through */
    case 1: case 2: case 3: case 4: case 5: lashes(a, mv, h); break;
    case 6: a->t0 = 0; break;                  /* ... until G pulls */
    case 7:
        if (a->t0 < 10) bend(a, -a->t0 * 2, -a->t0);
        if (a->t0 >= 8 && a->t0 < 175) tremble(a, h);
        if (a->t0 > 165) bend(a, 4, 2);
        if (a->t0 == 180) a->step = 8;
        a->t0++;
        break;
    case 9:
        play(a, mv, 0x40);
        a->size[0] -= a->t0, a->t0 += 4, a->turn[2] += 8;
        if (a->size[0] < 0) a->size[0] = 0, a->step = 10, sound(h, 0);
        break;
    }
}

/* as long as its root is from where it holds on */
static void hauled(PeGArm *a) { a->size[0] = (((a->hold_x - a->pos[0]) * 256) / 0x2000 * a->hold_size) >> 8; }

static int hauls(PeGArm *a, const PeImpAnimation *mv, const PeGArmView *v, const PeGArmHost *h) {
    static const short aim[4][PE_G_ARMS][2] = {
        {{1920, 128}, {64, -64}, {64, -64}, {1536, 128}},    {{2048, 128}, {2560, 128}, {896, 128}, {2048, 128}},
        {{2944, 128}, {3072, 128}, {896, 128}, {1280, 128}}, {{2304, 128}, {2816, 128}, {64, -64}, {1920, 128}},
    };
    switch (a->step) {
    case 0: {
        const short *to = aim[roll(h) & 3][a->no];
        move_to(a, 0, 0, 0);
        turn_to(a, to[0], 0, to[1]);
        a->t1 = 0x40, a->t2 = a->t0 = 0, a->seat = PE_G_ARM_SEATED, a->step = 1, a->size[0] = 0, a->busy = 0;
        sound(h, 0); /* fall through */
    }
    case 1: case 2: case 3: case 4: case 5: {
        const int reaches = a->step == 2 || a->step == 3;
        lashes(a, mv, h);
        return reaches && v->touched && !v->aya_hurt && v->aya_alive ? 15 : 0;
    }
    case 6:
        a->held = 1, hauled(a), a->t0 = 0;     /* ... until G pulls */
        break;
    case 7:
        if (a->t0 < 10) bend(a, -a->t0 * 2, -a->t0);
        if (a->t0 >= 6 && a->t0 < 80) tremble(a, h);
        if (a->t0 > 80) bend(a, 4, 2);
        if (a->t0 == 90) a->step = 8;
        a->t0++; /* fall through */
    case 8: a->t2 = 0, move_to(a, 0, 0, 0x3F), hauled(a); break;
    case 9:                                    /* it lets go */
        a->turn[2]--, a->size[0] += 0x80;
        if (a->size[0] > a->hold_size) a->size[0] = a->hold_size, a->held = 0, a->step = 10, sound(h, 0);
        play(a, mv, 0x40);
        break;
    case 10:
        play(a, mv, 0x40);
        a->size[0] -= a->t0++, a->turn[2]--;
        if (a->size[0] < 0) a->size[0] = 0, done(a);
        break;
    }
    return 0;
}

static void waves(PeGArm *a, const PeImpAnimation *mv, const PeGArmHost *h) {
    static const short aim[PE_G_ARMS] = {768, 1536, 2560, 3584};
    switch (a->step) {
    case 0:
        move_to(a, 0, 0, 0);
        a->step = 1, a->seat = PE_G_ARM_SEATED;
        turn_to(a, aim[a->no], 0, 32);
        sound(h, 0); /* fall through */
    case 1:
        play(a, mv, 0x40);
        a->size[0] += 0x40;
        if (a->size[0] > 0x800) a->step = 2, move_to(a, 9 + a->no % 3, 0, 0x1F);
        break;
    case 2:
        play(a, mv, 0x80);
        a->size[0] += 0x40;
        if (a->size[0] > 0x1000) a->size[0] = 0x1000, a->step = 3, a->t0 = (int)(roll(h) & 0xF) + 30;
        break;
    case 3:
        play(a, mv, 0x40);
        if (a->t0-- == 0) {
            const int from = (int)(roll(h) % 90);
            move_to(a, 9 + (int)(roll(h) % 3), from, 0x3F);
            a->t0 = (int)(roll(h) & 0xF) + 60;
        }
        break;
    case 4: a->step = 5, move_to(a, 7 + (int)(roll(h) & 1), 0, 0x1F); /* fall through */
    case 5:
        if (play(a, mv, 0x80)) a->step = 3, move_to(a, 9 + (int)(roll(h) % 3), 0, 0x3F), a->t0 = (int)(roll(h) & 0xF) + 30;
        break;
    }
}

static void dies(PeGArm *a, const PeImpAnimation *mv, const PeGArmHost *h) {
    switch (a->step) {
    case 0:
        move_to(a, 0, 0, 0);
        a->step = 1, a->busy = a->no_body = 1;
        turn_to(a, 0, 0, 0); /* fall through */
    case 1:
        play(a, mv, 0x40);
        a->size[0] += 0x100;
        if (a->size[0] > 0x800) a->step = 2, move_to(a, 0x11 + (int)(roll(h) & 3), 0, 0x1F);
        if (!(a->count & 1)) bleeds(a, h, 0x10, 0x2770, 0, 0);
        break;
    case 2:
        a->step += play(a, mv, 0x80);
        a->size[0] += 0x100;
        if (a->size[0] > 0x1000) {
            a->step = 3, a->seat = PE_G_ARM_STAYS;
            move_to(a, 0x11 + (int)(roll(h) & 1), 0, 0x1F);
            a->t0 = (int)(roll(h) & 0x1F) + 100, a->t1 = 0, a->t2 = 3;
        }
        if (!(a->count & 3)) bleeds(a, h, 0x10, 0x1FA0, 0, 0);
        break;
    case 3:
        if (play(a, mv, 0x80)) move_to(a, 0x11 + (int)(roll(h) & 1), 0, 0x1F);
        if (a->t0-- == 0) a->step = 4, a->t2 = 3, move_to(a, 0x13 + (int)(roll(h) & 1), 0, 0x3F);
        if (!(a->count & 7)) bleeds(a, h, 0, 0x1FA0, 0, 0);
        break;
    case 4:                                    /* it drops, and bounces three times */
        play(a, mv, 0x40);
        a->pos[1] += a->t0;
        a->t0 += 2;
        if (a->t0 > 60) a->t0 += 30;
        else {
            if (!(a->count & 1)) bleeds(a, h, 0, 0x1FA0, 0, 1);
            if (!(a->count & 7)) bleeds(a, h, 0x10, 0x1FA0, 0, 0);
        }
        if (a->pos[1] > -50) {
            a->pos[1] -= a->t0;
            a->t0 = -a->t0 >> 4;
            if (!a->t2--) a->step = 5, a->t0 = 150;
            for (int j = 0; j < 3; j++) bleeds(a, h, 0, 0x1FA0, j, 1);
            sound(h, 1);
            shake(h, 0, 3, 255, 255, 0), shake(h, 1, 10, 250, 250, 0);
        }
        break;
    case 5:
        if (play(a, mv, 0x40)) move_to(a, 0x13 + (int)(roll(h) & 1), 0, 0x3F);
        if (a->t0-- == 0) {
            const unsigned two = roll(h) + roll(h);
            move_to(a, 9 + (int)(two % 3), 0, 0x7F), a->step = 6;
        }
        if (!(a->t0 & 3)) a->rgb[0]--, a->rgb[1]--, a->rgb[2]--;
        if (!(a->count & 1)) bleeds(a, h, 0, 0x1FA0, 0, 0);
        break;
    case 6:                                    /* it shrivels, dark blue */
        play(a, mv, 0x20);
        a->size[0] -= 6, a->size[1] -= 0x20, a->size[2] += 0x10;
        if (a->rgb[0] != 0x20) a->rgb[0]--;
        if (a->rgb[1]) a->rgb[1]--;
        if (a->rgb[2] != 0x30) a->rgb[2]--;
        if (a->blend == 0x40) a->step = 7;
        break;
    }
}

/* EM37.C Em37_mv02: extends through move 9 into move 1, then retracts on move 0. */
static void thrusts(PeGArm *a, const PeImpAnimation *mv) {
    switch (a->step) {
    case 0:
        move_to(a, 0, 0, 0), a->step = 1, a->turn[0] = 0, a->turn[2] = -0x40;
        a->t0 = 0, a->t1 = 0x28, a->t3 = 0;
        /* fall through */
    case 1:
        play(a, mv, 0x40);
        a->size[0] += a->t0, a->t0 += 2;
        if (a->size[0] > 0x800 && !a->t3) move_to(a, 9, 0, 0x3F), a->t3 = 1;
        if (a->size[0] > 0xDDC) a->step = 2, move_to(a, 1, 0, 0x3F);
        a->turn[2] = (int16_t)(a->turn[2] - a->t1), a->t1--;
        break;
    case 2:
        if (a->size[0] < PE_G_ARM_WHOLE) a->size[0] += a->t0;
        if (a->size[0] > PE_G_ARM_WHOLE) a->size[0] = PE_G_ARM_WHOLE;
        if (play(a, mv, 0x40)) a->step = 3, move_to(a, 0, 0, 0x3F);
        break;
    case 3:
        play(a, mv, 0x40);
        a->size[0] -= 0x80;
        if (a->size[0] <= 0) a->size[0] = 0, done(a);
        break;
    }
}

/* EM37.C Em37_mv0c: extends, plays move 22 (0x16) curling upward, then retracts on move 0. */
static void curls(PeGArm *a, const PeImpAnimation *mv) {
    static const int16_t k_roll[4] = {-0x400, -0x400, 0x400, 0x400};
    switch (a->step) {
    case 0:
        move_to(a, 0, 0, 0), a->step = 1, a->busy = 1;
        a->turn[0] = (int16_t)(k_roll[a->no & 3] - 0x400), a->turn[1] = 0, a->turn[2] = 0x40;
        /* fall through */
    case 1:
        play(a, mv, 0x40);
        a->size[0] += 0x40;
        if (a->size[0] > PE_G_ARM_WHOLE) a->size[0] = PE_G_ARM_WHOLE, a->step = 2, move_to(a, 0x16, 0, 0x1F);
        break;
    case 2:
        a->turn[2] = (int16_t)(a->turn[2] + 8);
        if (play(a, mv, 0x80)) a->step = 3, move_to(a, 0, 0, 0x3F);
        break;
    case 3:
        play(a, mv, 0x40);
        a->turn[2] = (int16_t)(a->turn[2] - 4);
        a->size[0] -= 0x80;
        if (a->size[0] <= 0) a->size[0] = 0, done(a);
        break;
    }
}

/* EM36.C Em36_Init, Em36_core_set_dest, Em36_set_em37_all;
 * EM37.C Em37_Move, Em37_move, Em37_mv00, Em37_mv01, Em37_mv02, Em37_mv03, Em37_mv04, Em37_mv05, Em37_mv06,
 * Em37_mv07, Em37_mv08, Em37_mv09, Em37_mv0a, Em37_mv0b, Em37_mv0c, Em37_mv0d, Em37_mv0e, Goto00_x. */
int pe_g_arm_step(PeGArm *a, const PeImpAnimation *moves, const PeGArmView *v, const PeGArmHost *h) {
    int hit = 0;
    switch (a->act) {
    case PE_G_ARM_SWEEPS: hit = sweeps(a, moves, v, h); break;
    case PE_G_ARM_RETRACTS:
        if (!a->step) a->step = 1, move_to(a, 0, 0, 0x1F);
        play(a, moves, 0x80);
        a->size[0] -= 0x40;
        if (a->size[0] < 0) a->size[0] = 0, done(a);
        break;
    case PE_G_ARM_BURSTS: bursts(a, moves, h); break;
    case PE_G_ARM_GRIPS: grips(a, moves, h); break;
    case PE_G_ARM_WAVES: waves(a, moves, h); break;
    case PE_G_ARM_HAULS: hit = hauls(a, moves, v, h); break;
    case PE_G_ARM_STABS: hit = stabs(a, moves, v, h); break;
    case PE_G_ARM_DIES: dies(a, moves, h); break;
    case PE_G_ARM_THRUSTS: thrusts(a, moves); break;
    case PE_G_ARM_CURLS: curls(a, moves); break;
    }
    if (a->quake) a->quake--, shake(h, 1, 3, 130, 130, 0), shake(h, 1, 25, 130, 0, 3);   /* Em37_hari_quake */
    return hit;
}

/* ---- G ---- */

void pe_g_arms_enter(PeGArm *arm[PE_G_ARMS], int stage, int frame) {
    /* which arm (PE_G_ARMS: all), from which step of what; -1: what it is doing already */
    static const struct { short stage, frame, arm, act, step; } k_do[] = {
        {0, 0, PE_G_ARMS, PE_G_ARM_BURSTS, 0}, {0, 10, 0, -1, 1},   {0, 30, 2, -1, 1}, {0, 40, 3, -1, 1},
        {1, 0, PE_G_ARMS, -1, 6},              {2, 30, PE_G_ARMS, -1, 8},
        {3, 20, 0, PE_G_ARM_GRIPS, 0},         {3, 40, 1, PE_G_ARM_GRIPS, 0},
        {3, 45, 2, PE_G_ARM_GRIPS, 0},         {3, 56, 3, PE_G_ARM_GRIPS, 0},
        {3, 109, PE_G_ARMS, -1, 7},            {5, 0, PE_G_ARMS, -1, 9},
        {6, 20, 0, PE_G_ARM_WAVES, 0},         {6, 35, 2, PE_G_ARM_WAVES, 0},
        {6, 40, 1, PE_G_ARM_WAVES, 0},         {6, 50, 3, PE_G_ARM_WAVES, 0},
        {7, 0, 0, PE_G_ARM_WAVES, 4},          {7, 0, 2, PE_G_ARM_WAVES, 4},
        {8, 0, PE_G_ARMS, PE_G_ARM_RETRACTS, 0},
    };
    for (unsigned i = 0; i < sizeof k_do / sizeof *k_do; i++) {
        if (k_do[i].stage != stage || k_do[i].frame != frame) continue;
        for (int n = 0; n < PE_G_ARMS; n++) {
            if (!arm[n] || (k_do[i].arm != n && k_do[i].arm != PE_G_ARMS)) continue;
            if (stage == 0 && frame) arm[n]->size[0] = 0;
            pe_g_arm_do(arm[n], k_do[i].act, k_do[i].step);
        }
    }
}

int pe_g_arms_order(const PeGArmHost *h) {
    const unsigned r = roll(h);
    return (int)(r >> (roll(h) & 3) & 3);
}
void pe_g_arms_lunge(PeGArm *arm[PE_G_ARMS], int order, int rears, int frame) {
    static const unsigned char k_order[4][PE_G_ARMS] = {{0, 2, 1, 3}, {1, 2, 3, 0}, {3, 0, 2, 1}, {3, 1, 2, 0}};
    /* `nth`: which in the order; all four set out at once, and then each again in turn, from the start */
    static const struct { unsigned char rears, frame, nth, step; } k_do[] = {
        {0, 0, 0, 0}, {0, 0, 1, 0}, {0, 0, 2, 0}, {0, 0, 3, 0}, {0, 7, 1, 0}, {0, 10, 2, 0}, {0, 15, 3, 0},
        {0, 55, 0, 7}, {0, 55, 2, 7}, {0, 61, 1, 7}, {0, 61, 3, 7}, {1, 15, 1, 9}, {1, 15, 3, 9}, {1, 25, 0, 9}, {1, 25, 2, 9},
    };
    for (unsigned i = 0; i < sizeof k_do / sizeof *k_do; i++) {
        PeGArm *a = arm[k_order[order & 3][k_do[i].nth]];
        if (a && k_do[i].rears == !!rears && k_do[i].frame == frame) pe_g_arm_do(a, PE_G_ARM_HAULS, k_do[i].step);
    }
}

int pe_g_arms_row(int dist, const PeGArmHost *h) {
    const unsigned r = roll(h);
    return dist < 7000 ? 0 : (int)(r >> (roll(h) & 3) & 7);
}

static int one_that_is_in(PeGArm *arm[PE_G_ARMS], const PeGArmHost *h) {
    int in[PE_G_ARMS], n = 0;
    for (int i = 0; i < PE_G_ARMS; i++)
        if (arm[i] && !arm[i]->busy) in[n++] = i;
    return n ? in[roll(h) % (unsigned)n] : -1;
}

int pe_g_arms_send(PeGArm *arm[PE_G_ARMS], int row, int dist, const PeGArmHost *h) {
    enum { W = PE_G_ARM_SWEEPS, T = PE_G_ARM_STABS };
    static const unsigned char how[8][2] = {{W, W}, {T, T}, {W, W}, {T, W}, {T, W}, {T, T}, {T, T}, {W, T}};
    const int n = one_that_is_in(arm, h);
    if (n < 0) return -1;
    const unsigned r = roll(h);
    pe_g_arm_do(arm[n], how[dist < 7000 ? 0 : row & 7][r >> (roll(h) & 3) & 1], 0);
    return n;
}

int pe_g_arms_die(PeGArm *arm[PE_G_ARMS], int parent_count, const PeGArmHost *h) {
    const int n = parent_count & 3 ? -1 : one_that_is_in(arm, h);
    if (n < 0) return -1;
    pe_g_arm_do(arm[n], PE_G_ARM_DIES, 0);
    shake(h, 0, 3, 255, 255, 0), shake(h, 1, 15, 250, 250, 0);
    return n;
}
