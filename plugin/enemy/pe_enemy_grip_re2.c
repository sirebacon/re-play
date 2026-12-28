/* RE2's grips. The numbers and their order are what the disc's routines do (read in the RE2
 * decompilation; the routines themselves aren't copied); heights are up from her floor, where RE2 counts
 * down. Its random draws are 0 to 255. */
#include <stddef.h>
#include <stdlib.h>
#include "pe_enemy_grip_re2.h"

static int rnd(const PeGripHost *h) { return h && h->rnd ? h->rnd(h->ctx) & 0xFF : 0; }
static void sound(const PeGripHost *h, int se) { if (h && h->sound) h->sound(h->ctx, se); }
static void shake(const PeGripHost *h, int motor, int frames, int from, int to, int delay) {
    if (h && h->shake) h->shake(h->ctx, motor, frames, from, to, delay);
}
static void small(const PeGripHost *h, int frames, int delay) { shake(h, 0, frames, 255, 255, delay); }
static void large(const PeGripHost *h, int frames, int power, int delay) { shake(h, 1, frames, power, power, delay); }
static void blood(const PeGripHost *h, uint32_t effect, int part, int turn) {
    if (h && h->blood) h->blood(h->ctx, effect, part, turn, 0);
}
static int plays(PeGripState *s, int clip, int loop) { s->clip = clip, s->loop = loop; return PE_GRIP_CLIP; }

/* ---- a crow (EM21.C) ----
 * It flies at her head (Em21_mv_peck_f_i), 4 faster each frame up to 300, turning 0x60 and climbing or
 * sinking 60 a frame, and gives up once she is more than 0xC0 off its facing. Within 650 of her and 100 of
 * that height it takes hold (Em21_mv_peck_i): a peck of 5 at once, 5 frames, then up and down again over
 * two draws of frames, and the next peck. A count of 100 falls 1 a frame and 3 more for a struggle key;
 * below 0 she is free, as she is after a peck that would have been her last. The height is 2880 over the
 * floor on Leon's disc and 2700 on Claire's. */
enum { CROW_FLIES, CROW_PECKS, CROW_STAYS, CROW_RISES, CROW_SINKS };
static const char *const k_crow_clips[] = {"grip_fly", "grip_peck", NULL};
static double crow_height(const PeGripIn *in) { return in->player & 1 ? 2700 : 2880; }

static void crow_start(PeGripState *s, const PeGripIn *in, const PeGripHost *h) {
    (void)in, (void)h;
    s->phase = CROW_FLIES, s->turn = 0x60;
}

static int crow_peck(PeGripState *s, const PeGripHost *h) {
    small(h, 6, 0), large(h, 4, 150, 1);
    blood(h, 0x11000, -1, 0);
    if (!(rnd(h) & 3) && h && h->blood) h->blood(h->ctx, 0xC000800, -1, rnd(h) << 4, 512);   /* a feather */
    sound(h, 2);
    s->damage = 5, s->spares = 1;
    s->t3 = 4, s->phase = CROW_STAYS;
    return PE_GRIP_BITES;
}

static int crow_step(PeGripState *s, const PeGripIn *in, const PeGripHost *h) {
    int did = 0;
    if (s->phase == CROW_FLIES) {
        if (in->taken || abs(in->bearing) > 0xC0 + s->turn) return PE_GRIP_OVER;
        if (s->t0-- <= 0) sound(h, 1), s->t0 = 14;
        if (s->speed < 300) s->speed += 4;
        const double off = crow_height(in) - s->up;
        if (off > 60) s->up += 60;
        else if (off < -60) s->up -= 60;
        if (in->dist >= 650) {
            s->ahead = s->speed;
            return 0;
        }
        const double left = crow_height(in) - s->up;
        if (left <= -100 || left >= 100) return 0;
        s->phase = CROW_PECKS;
        s->held = 1, s->up = crow_height(in), s->turn = 0x800, s->t0 = 100;
        return plays(s, 1, 1);
    }
    s->turn = 0;
    if (in->killed || in->survived) goto end;
    if (s->phase == CROW_PECKS) did = plays(s, 1, 1) | crow_peck(s, h);
    s->t0 -= in->press ? 4 : 1;
    if (s->t0 < 0) goto end;
    switch (s->phase) {
    case CROW_STAYS:
        if (s->t3-- <= 0) s->t1 = 150, s->t3 = s->t2 = (rnd(h) & 7) + 2, s->phase = CROW_RISES;
        break;
    case CROW_RISES:
        s->up += s->t1, s->t1 -= 15;
        if (s->t2-- <= 0) s->phase = CROW_SINKS;
        break;
    case CROW_SINKS:
        s->t1 += 15, s->up -= s->t1;
        if (s->t3-- <= 0) s->phase = CROW_PECKS;
        break;
    }
    return did;
end:
    s->held = 0;
    return did | PE_GRIP_LETS_GO | PE_GRIP_OVER;
}
const PeGrip pe_re2_crow_grip = {"crow", k_crow_clips, crow_start, crow_step, 0, 0};

/* ---- the adult G's young (EM27.C Em27_mv04) ----
 * It climbs her from her feet, 150 a frame and round her by 64, until it is within 300 of 300 below her
 * hip; circles there, 60 to 91 frames; waits, and she is held 4 frames after; goes round to one side of her
 * head, 200 up a frame; and bites once for 10, hanging on 45 to 60 frames. From the circling on, each frame
 * with a struggle key takes 16 (64 as she fires) off a count of 390 to 453, and below 0 it is shaken off.
 * Its bites are numbered: 1 or 2 of them (a type 3, 2 or 3), and the one past them is its own death as it
 * drops. If the bite kills her it goes down her throat (cases 11 to 14). */
enum { YOUNG_CLIMBS, YOUNG_CIRCLES, YOUNG_WAITS, YOUNG_TO_HEAD, YOUNG_BITES, YOUNG_HANGS, YOUNG_DROPS, YOUNG_FALLS,
       YOUNG_DEVOURS };
#define YOUNG_HIP 1807                      /* a player's part 0 in her standing move (own move 5) */
#define YOUNG_DEVOUR 171                    /* 61 frames of her 1, 60 of her 2 and her 3 to its end (50) */
static const char *const k_young_clips[] = {"grip_climb", "grip_bite", "grip_drop", "grip_devour", NULL};

static void young_start(PeGripState *s, const PeGripIn *in, const PeGripHost *h) {
    if (!s->born) s->born = 1, s->life = (rnd(h) & 1) + ((in->type & 0xFFF) == 3 ? 2 : 1);
    s->phase = YOUNG_CLIMBS, s->place = PE_GRIP_ON_HER, s->out = 300, s->around = in->round & 0xFFF;
    s->t0 = 0x40 - ((rnd(h) & 1) << 7);
    s->shake = (rnd(h) & 0x3F) + 0x186;
    s->turn = 0x400, s->safe = 1, s->up = 0;
    large(h, 8, 80, 0);
}

static int young_shaken(PeGripState *s, const PeGripIn *in) {
    /* EM27.C Em27_gacha_ch: a shot adds three even without a new key press. */
    s->shake -= 16 * (in->press + 3 * in->shot);
    if (s->shake >= 0) return 0;
    s->phase = YOUNG_DROPS, s->spin = 0x800;
    return 1;
}

static void young_gnaws(const PeGripHost *h) {
    static const unsigned char k_gnaw[4] = {0, 8, 10, 11};
    sound(h, k_gnaw[rnd(h) % 4]);
}

static int young_step(PeGripState *s, const PeGripIn *in, const PeGripHost *h) {
    int did = 0;
    if (s->phase == YOUNG_DEVOURS && !in->killed) s->phase = YOUNG_DROPS, s->size = 4096;   /* she was revived: it is off her */
    if (s->phase < YOUNG_DROPS && in->taken) s->phase = YOUNG_DROPS;
    switch (s->phase) {
    case YOUNG_CLIMBS:
        s->around = (s->around + s->t0) & 0xFFF, s->up += 150;
        if (abs((int)s->up - (YOUNG_HIP - 300)) < 300)
            s->phase = YOUNG_CIRCLES, s->t0 = (rnd(h) & 0x1F) + 60, s->t1 = 4, s->t2 = 7, s->t3 = 8;
        break;
    case YOUNG_CIRCLES:
        if (s->t0-- == 0) s->phase = YOUNG_WAITS, s->frame = 0;
        s->up += 3, s->around = (s->around + s->t1) & 0xFFF, s->t1 += s->t3;
        if (s->t2-- == 0) s->t2 = 15, s->t3 = -s->t3;
        young_shaken(s, in);
        break;
    case YOUNG_WAITS:
        if (!s->frame++) {
            s->t0 = (rnd(h) & 0xF) + 15, s->t3 = 0;
            if (rnd(h) & 1) sound(h, 1);
            large(h, 8, 100, 0);
        }
        if (s->t0-- == 0) s->held = 1, s->t3 = 4;
        if (s->t3 && !--s->t3) s->phase = YOUNG_TO_HEAD;
        young_shaken(s, in);
        break;
    case YOUNG_TO_HEAD: {
        const int rot = (0x340 - s->around) & 0xFFF;
        if (rot < 0x280) s->around = 0x200;
        else s->around = (s->around + (rot <= 0x800 ? 0x140 : -0x140)) & 0xFFF;
        s->up += 200;
        if (abs((int)s->up - PE_RE2_HEAD_UP) < 200) s->phase = YOUNG_BITES;
        young_shaken(s, in);
        break;
    }
    case YOUNG_BITES:
        s->phase = YOUNG_HANGS, s->t0 = (rnd(h) & 0xF) + 45, s->at_head = 1, s->out = 350;
        if (--s->life < 0) s->fatal = 1;
        s->damage = 10;
        did = plays(s, 1, 1) | PE_GRIP_BITES;
        break;
    case YOUNG_HANGS:
        if (in->killed) {
            s->phase = YOUNG_DEVOURS, s->t0 = 120, s->t1 = 250, s->frame = 0, s->up += 100;
            return plays(s, 3, 1);
        }
        if (s->t0-- == 0) s->phase = YOUNG_DROPS, s->spin = 0x800;
        if (!(s->t0 & 3) && s->t0 > 10) blood(h, ((uint32_t)(rnd(h) << 1) + 0x5F4) | 0x10000, 3, 0xA00 - (rnd(h) << 2));
        if (!(s->t0 & 7)) {
            young_gnaws(h);
            const int a = rnd(h), b = rnd(h), c = rnd(h), d = rnd(h);
            small(h, (a & 1) + 1, b & 3), large(h, (c & 3) + 2, 150, d & 3);
        }
        break;
    case YOUNG_DROPS:
        s->phase = YOUNG_FALLS, s->place = PE_GRIP_FREE, s->at_head = 0, s->turn = 0, s->held = 0, s->safe = 0;
        s->speed = s->fatal ? 200 : 120, s->speed_y = s->fatal ? 300 : 100, s->t0 = 0;
        s->spin = 0x900 - (rnd(h) << 1);
        did = plays(s, 2, 1) | PE_GRIP_LETS_GO;
        /* fall through: it falls from this frame on */
    case YOUNG_FALLS:
        s->ahead = s->speed, s->up -= s->speed_y;
        s->speed_y += s->t0++ * 15;
        if (s->up < 0) s->up = 0, did |= s->fatal ? PE_GRIP_DIES : PE_GRIP_OVER;
        break;
    case YOUNG_DEVOURS:
        s->frame++;
        if (s->frame == 1) {
            static const struct { unsigned char motor, frames, power, delay; } k_gulps[] = {
                {0, 2, 255, 0}, {1, 3, 150, 0}, {0, 1, 255, 3}, {1, 2, 150, 5}, {0, 2, 255, 7}, {1, 4, 150, 9},
                {0, 3, 255, 12}, {1, 2, 150, 16}, {0, 2, 255, 18}, {1, 4, 150, 20}, {0, 1, 255, 22}, {1, 3, 150, 26},
                {0, 3, 255, 22}, {1, 3, 150, 31}, {0, 3, 255, 29}, {0, 2, 255, 37}, {0, 3, 255, 41}, {0, 3, 255, 48},
                {0, 2, 255, 55}, {1, 80, 140, 55}, {0, 5, 255, 70}, {1, 15, 250, 75}, {0, 3, 255, 90}, {1, 10, 250, 95}};
            for (size_t i = 0; i < sizeof k_gulps / sizeof *k_gulps; i++)
                shake(h, k_gulps[i].motor, k_gulps[i].frames, k_gulps[i].power, k_gulps[i].power, k_gulps[i].delay);
            shake(h, 1, 20, 200, 100, 37), shake(h, 1, 90, 200, 0, 135);
        }
        s->out = s->t1;
        if (s->size && s->t0 > 5) s->size -= 15;
        else s->size = 0;
        if (s->t0 < 0) {   /* she falls (Em27_pldm00 8 and 9): it bleeds from her head */
            const int at = s->frame - 121;
            if (!at) blood(h, 0x213E8, -1, 0), blood(h, 0x21000, -1, 0x800);
            if (at >= 0 && at < 15 && !(at & 1)) blood(h, (uint32_t)(rnd(h) << 3) + 0x400, -1, 0);
            if (at == 5 || at == 45 || at == 48) blood(h, 0x21000, -1, 0);
            break;
        }
        s->t0--;
        if (s->t0 < 0) break;
        if (!(s->t0 & 3)) {
            blood(h, ((uint32_t)(rnd(h) << 1) + 0xDC4) | 0x10000, 3, 0xA00 - (rnd(h) << 2));
            blood(h, ((uint32_t)(rnd(h) << 1) + 0x5F4) | 0x10000, 3, 0xA00 - (rnd(h) << 2));
            blood(h, ((uint32_t)(rnd(h) << 1) + 0x5F4) | 0x10000, 3, 0xA00 - (rnd(h) << 2));
            if (s->t0 < 30) blood(h, ((uint32_t)(rnd(h) << 1) + 0x9DC) | 0x30000, 3, 0xA00 - (rnd(h) << 2));
        }
        if (!(s->t0 & 7)) young_gnaws(h);
        if (s->t0 == 60) sound(h, 4);
        if (s->t0 < 60) s->t1 -= 2, s->up -= 5;
        if (s->t0 == 5) blood(h, 0x11F40, 3, 0x800), sound(h, 4);
        break;
    }
    return did;
}
const PeGrip pe_re2_embryo_grip = {"G young", k_young_clips, young_start, young_step, 1, YOUNG_DEVOUR};

/* ---- the moth (EM3A.C Em3a_Move_atck) ----
 * Its catch: she is held from the start as it flies up to her over its move 9, to 1000 from her front or 500
 * from her back, turning 0x18. Then it drains her, 3 every 4 frames, until she has pressed a struggle key on
 * 20 frames or it has drunk 20; and flies backwards off her (100 a frame, sinking faster each frame), turning
 * as it goes, until it is 783 over the floor. It can't catch her again for 120 frames. */
enum { MOTH_NEARS, MOTH_DRAINS, MOTH_BACKS_OFF, MOTH_FALLS_BACK };
#define MOTH_STANDS 783                     /* its origin over its feet */
static const char *const k_moth_clips[] = {"grip_near", "grip_drain", "grip_leave", NULL};

static void moth_start(PeGripState *s, const PeGripIn *in, const PeGripHost *h) {
    s->phase = MOTH_NEARS, s->loop = 0, s->held = 1, s->safe = 1, s->turn = 0x18;
    s->speed = (int)((in->dist - (in->behind ? 500 : 1000)) / 26);
    small(h, 10, 0), large(h, 30, 150, 0);
}

static int moth_step(PeGripState *s, const PeGripIn *in, const PeGripHost *h) {
    /* the parts it bleeds her at (dmg_parts_rnd is the player's own; its mouth's, atck_mset_tbl) */
    static const unsigned char k_mouth[4] = {12, 9, 9, 12};
    int did = 0;
    switch (s->phase) {
    case MOTH_NEARS:
        s->ahead = s->speed;
        if (!in->clip_done) break;
        s->phase = MOTH_DRAINS, s->turn = 0, s->t0 = 20, s->t2 = 0, s->t3 = 20;
        return plays(s, 1, 1);
    case MOTH_DRAINS:
        if (in->press) s->t0--;
        if (in->killed || s->t0 <= 0 || s->t3 <= 0) {
            s->phase = MOTH_BACKS_OFF, s->held = 0;
            large(h, 3, 120, 0), large(h, 10, 120, 3);
            return PE_GRIP_LETS_GO;
        }
        if (!(rnd(h) & 7)) blood(h, 0x11800, k_mouth[rnd(h) & 3], 0);
        if (!(rnd(h) & 7)) {
            small(h, (rnd(h) & 3) + 3, rnd(h) & 3), large(h, (rnd(h) & 3) + 2, 250, rnd(h) & 3);
            small(h, (rnd(h) & 3) + 3, (rnd(h) & 3) + 3), large(h, (rnd(h) & 3) + 2, 250, (rnd(h) & 3) + 3);
        }
        s->up += s->t2++ & 2 ? -32 : 32;
        if (!(s->t2 & 3)) s->t3 -= 3, s->damage = 3, did = PE_GRIP_BITES;
        break;
    case MOTH_BACKS_OFF:
        s->phase = MOTH_FALLS_BACK, s->safe = 0, s->speed = -100, s->speed_y = 40, s->drift_turn = 0;
        did = plays(s, 2, 1);
        /* fall through: it moves from this frame on */
    case MOTH_FALLS_BACK:
        if (s->speed_y < 500) s->speed_y += 40;
        s->spin = -128, s->drift_turn += 128;
        s->ahead = s->speed, s->up -= s->speed_y;
        if (s->up > MOTH_STANDS) break;
        s->up = MOTH_STANDS, s->rest = 120;
        sound(h, 7);
        did |= PE_GRIP_OVER;
        break;
    }
    return did;
}
const PeGrip pe_re2_moth_grip = {"moth", k_moth_clips, moth_start, moth_step, 0, 0};
