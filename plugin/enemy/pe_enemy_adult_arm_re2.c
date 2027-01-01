/* RE2's adult G losing its arm (read for behaviour, no RE2 code copied). */
#include "pe_enemy_adult_arm_re2.h"

enum { WHOLE = 0x1000, BACK = -0x400, SHOULDER = -1, LIES_AT = 200 };
static int halved(int v) { return v >= 0 ? v / 2 : -((1 - v) / 2); }          /* an arithmetic shift */

void pe_re2_arm_drops(PeRe2Arm *a) {
    *a = (PeRe2Arm){.stage = PE_RE2_ARM_FALLS, .speed = 100, .bounces = 4, .rgb = {0x80, 0x80, 0x80}};
    for (int i = 0; i < PE_RE2_ADULT_ARM_PARTS; i++) for (int k = 0; k < 3; k++) a->size[i][k] = WHOLE;
}
void pe_re2_arm_due(PeRe2Arm *a) { a->due = a->stage != PE_RE2_ARM_ON; }

typedef struct { int (*rnd)(void *ctx); PeRe2ArmBleeds bleeds; void *ctx; } Host;
static int roll(const Host *h) { return h->rnd(h->ctx) & 0xFF; }
static void blood(const Host *h, uint32_t effect, int turn, int segment, int about) {
    int16_t ofs[3];
    for (int k = 0; k < 3; k++) ofs[k] = (int16_t)(about - (roll(h) & (2 * about - 1)));
    h->bleeds(h->ctx, effect, turn, segment, ofs);
}

static void falls(PeRe2Arm *a, int floor, const Host *h) {
    if (!a->frame) blood(h, 0x91F40, BACK, SHOULDER, 0x40);
    if (++a->frame < 90 && !(a->frame & 3)) {
        blood(h, 0x80000u | (uint32_t)(roll(h) * 8 + 0x1000), BACK, SHOULDER, 0x40);
        blood(h, 0x80000u | (uint32_t)(roll(h) * 8 + 0x1000), 0, 0, 0x40);
    }
    a->speed += 30, a->down += a->speed;
    if (a->down <= floor - LIES_AT) return;
    a->down = floor - LIES_AT, a->speed = halved(-a->speed);
    blood(h, 0x80000u | (uint32_t)(roll(h) * 8 + 0x1000), 0, 0, 0x40);
    if (!--a->bounces) a->stage = PE_RE2_ARM_MELTS, a->frame = 0;
}
static void melts(PeRe2Arm *a, const Host *h) {
    a->frame++, a->down += 2;
    for (int i = 0; i < PE_RE2_ADULT_ARM_PARTS; i++) a->size[i][0] += 20, a->size[i][1] -= 40, a->size[i][2] += 20;
    a->rgb[0]--, a->rgb[2]--;
    if (!(a->frame & 1)) blood(h, 0x80000u | (uint32_t)(roll(h) * 4 + 0x448), 0, (roll(h) & 1) + 1, 0x80);
    if (a->size[0][1] < 40) a->stage = PE_RE2_ARM_FADES, a->frame = 0;
}
static void fades(PeRe2Arm *a) {
    if (!a->frame++) a->rgb[1] -= 0x20;
    if (a->rgb[0]) a->rgb[0]--, a->rgb[2]--;
    if (a->rgb[1]) a->rgb[1]--;
    else a->stage = PE_RE2_ARM_GONE;
}
static void begins_to_grow(PeRe2Arm *a) {
    *a = (PeRe2Arm){.stage = PE_RE2_ARM_GROWS, .grows = PE_RE2_ADULT_ARM_PARTS - 1, .odd = 1, .rgb = {0x50, 0x80, 0x50}};
    for (int i = 0; i < PE_RE2_ADULT_ARM_PARTS; i++) a->size[i][0] = a->size[i][2] = WHOLE;
}
static void grows(PeRe2Arm *a, const Host *h) {
    if (!(++a->frame & 3)) {
        blood(h, 0x80000u | (uint32_t)(roll(h) * 8 + 0xC18), BACK, 0, 0x80);
        blood(h, 0x110000u | (uint32_t)(roll(h) * 8 + 0x830), BACK, 0, 0x80);
    }
    if (a->frame > 60 && a->rgb[0] != 0x80) a->rgb[0] += 8, a->rgb[2] += 8;
    int *y = &a->size[a->grows][1];
    *y += a->odd ? 360 : 120, a->odd = !a->odd;
    if (*y <= WHOLE) return;
    *y = WHOLE;
    if (--a->grows < 0) *a = (PeRe2Arm){0};
}

void pe_re2_arm_step(PeRe2Arm *a, int floor, int (*rnd)(void *ctx), PeRe2ArmBleeds bleeds, void *ctx) {
    const Host h = {rnd, bleeds, ctx};
    switch (a->stage) {
    case PE_RE2_ARM_FALLS: falls(a, floor, &h); break;
    case PE_RE2_ARM_MELTS: melts(a, &h); break;
    case PE_RE2_ARM_FADES: fades(a); break;
    case PE_RE2_ARM_GONE: if (a->due) begins_to_grow(a); break;
    case PE_RE2_ARM_GROWS: grows(a, &h); break;
    default: break;
    }
}
