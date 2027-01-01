/* RE2's zombies losing an arm (read for behaviour, no RE2 code copied). */
#include "pe_enemy_limbs_re2.h"
#include "pe_re_blast_re2.h"

#include <math.h>
#include <string.h>

int pe_re2_arm_damage(int pistol, int column) {
    static const uint8_t k_near[2][3] = {{2, 1, 0}, {4, 2, 0}};
    return column < 0 || column > 2 ? 0 : k_near[pistol != 0][column];
}

int pe_re2_shot_column(double distance) { return distance <= 4200 ? 0 : distance <= 8200 ? 1 : 2; }

int pe_re2_arm_shot(int *arm_life, int lost, int damage, int bearing) {
    if ((*arm_life -= damage) < 0) *arm_life = -1;
    if (lost || *arm_life >= 0) return 0;
    /* Weapon_at_ck: the shot's way off its facing, an eighth past square on to either side */
    const int way = (bearing + 0x800) & 0xFFF;
    if (((way - 0x200) & 0xFFF) < 0x400) return PE_RE2_ZOMBIE_ARM_R;
    return ((way + 0x600) & 0xFFF) < 0x400 ? PE_RE2_ZOMBIE_ARM_L : 0;
}

int pe_re2_arm_torn(int lost, int (*rnd)(void *ctx), void *ctx) {
    if (lost) return 0;
    const int by = rnd(ctx) & 3;
    if (rnd(ctx) >> by & 0xF) return 0;
    return rnd(ctx) & 2 ? PE_RE2_ZOMBIE_ARM_R : PE_RE2_ZOMBIE_ARM_L;
}

uint32_t pe_re2_zombie_cut(int shotgun, int column) { return shotgun && !column ? 0xFEu : 0; }

/* RotMatrix with no turn about x */
static void turned(double m[3][3], int y, int z) {
    const double a = y * 3.14159265358979323846 / 2048, b = z * 3.14159265358979323846 / 2048;
    const double r[3][3] = {{cos(a) * cos(b), -cos(a) * sin(b), sin(a)}, {sin(b), cos(b), 0},
                            {-sin(a) * cos(b), sin(a) * sin(b), cos(a)}};
    memcpy(m, r, sizeof r);
}

static void falls(PeRe2Loose *l, int heading, int speed, int rise, int gravity, int turn_y, int turn_z) {
    const double a = heading * 3.14159265358979323846 / 2048;
    l->state = PE_RE2_LOOSE_FALLS;
    l->v[0] = (int)lround(cos(a) * speed), l->v[1] = rise, l->v[2] = (int)lround(-sin(a) * speed);
    l->gravity = gravity, l->lands = 2, l->turning = 16;
    turned(l->to, turn_y, turn_z);
}

static void begin(PeRe2Loose *l, int part, int last, const double m[3][3], const int32_t at[3]) {
    memset(l, 0, sizeof *l);
    l->part = part, l->last = last;
    memcpy(l->m, m, sizeof l->m);
    memcpy(l->at, at, sizeof l->at);
}

void pe_re2_loose_shot(PeRe2Loose *l, int arm, int facing, const double m[3][3], const int32_t at[3]) {
    begin(l, arm + 1, arm + 2, m, at);
    falls(l, facing + 0x800, 10, -200, 50, facing, 0x400);
}

void pe_re2_loose_torn(PeRe2Loose *l, int arm, const double m[3][3], const int32_t at[3]) {
    begin(l, arm, arm + 2, m, at);
    l->state = PE_RE2_LOOSE_HELD, l->hold = 60;
}

void pe_re2_loose_drop(PeRe2Loose *l, int her_facing) { falls(l, 0, 0, -20, 30, her_facing, -0x400); }

void pe_re2_loose_melted(PeRe2Loose *l, int part, int facing, const double m[3][3], const int32_t at[3]) {
    begin(l, part, part, m, at);
    falls(l, 0, 0, 0, 30, facing, 0x400);
    l->lands = 1;
}

void pe_re2_loose_spider(PeRe2Loose *l, int part, int facing, const double m[3][3], const int32_t at[3]) {
    begin(l, part, part, m, at);
    falls(l, facing + 0x800, 100, 0, 30, facing, 0x400);
}

void pe_re2_loose_burst(PeRe2Loose *l, int part, int facing, const double m[3][3], const int32_t at[3]) {
    begin(l, part, part, m, at);
    l->state = PE_RE2_LOOSE_BURSTS, l->hold = 29;
    l->v[1] = -120, l->gravity = 10, l->heading = facing + 0x800, l->speed = 600, l->slows = 100;
    l->rgb = 0x2F2F2F;
}

void pe_re2_loose_plant(PeRe2Loose *l, int part, int facing, const double m[3][3], const int32_t at[3]) {
    begin(l, part, part, m, at);
    l->state = PE_RE2_LOOSE_BURSTS, l->hold = 29;
    l->v[1] = -150, l->gravity = 10, l->heading = facing, l->speed = 300, l->slows = 100;
    l->rgb = 0x104010;   /* EM2E.C Break_parts, and EM2F.C Em2f_dmg_cut the same */
}

void pe_re2_loose_tentacle(PeRe2Loose *l, int part, int facing, const double m[3][3], const int32_t at[3]) {
    pe_re2_loose_plant(l, part, facing, m, at);
    l->v[1] = -200, l->gravity = 5, l->speed = 100, l->slows = 30;
}

void pe_re2_loose_head(PeRe2Loose *l, int part, int heading, uint32_t rgb, const double m[3][3], const int32_t at[3]) {
    begin(l, part, part, m, at);
    l->state = PE_RE2_LOOSE_BURSTS, l->hold = 29;
    l->v[1] = -100, l->gravity = 10, l->heading = heading, l->speed = 400, l->slows = 50;
    l->rgb = rgb;
}

void pe_re2_loose_blown(PeRe2Loose *l, int arm, int facing, const double m[3][3], const int32_t at[3]) {
    begin(l, arm, arm + 2, m, at);
    falls(l, facing + 0x800, 100, 0, 30, facing, 0x400);
}

void pe_re2_loose_crow(PeRe2Loose *l, int part, int bursts, int heading, const double m[3][3], const int32_t at[3], int (*rnd)(void *ctx),
                       void *ctx) {
    begin(l, part, part, m, at);
    if (bursts) {
        l->state = PE_RE2_LOOSE_BURSTS, l->hold = 29;
        l->gravity = 10, l->heading = heading, l->speed = 800, l->slows = 100;
        l->rgb = 0x101040;
        return;
    }
    const int way = heading + (rnd(ctx) << 2), speed = (rnd(ctx) & 0x7F) + 100;
    falls(l, way, speed, 0, 20, rnd(ctx) << 4, 0);
}

void pe_re2_loose_kicked(PeRe2Loose *l, int part, int facing, const double m[3][3], const int32_t at[3]) {
    const double a = (facing + 0x800) * 3.14159265358979323846 / 2048;
    begin(l, part, part, m, at);
    l->state = PE_RE2_LOOSE_ROLLS, l->lands = 3, l->gravity = 50;
    l->v[0] = (int)lround(300 * cos(a)), l->v[1] = -300, l->v[2] = (int)lround(-300 * sin(a));
}
static int halved(int v) { return v >= 0 ? v / 2 : -((1 - v) / 2); }          /* arithmetic shifts */
static int quarter(int v);
/* Em10_Kubigoro: it turns on its own axes, off walls as fast as it came, and lies on the floor 200 up */
static int rolls(PeRe2Loose *l, int32_t floor, int (*walled)(void *ctx, const int32_t at[3]), void *ctx) {
    const int32_t was[3] = {l->at[0], l->at[1], l->at[2]};
    const double x = 0x40 * 3.14159265358979323846 / 2048, z = 0x80 * 3.14159265358979323846 / 2048;
    const double by[3][3] = {{cos(z), -sin(z), 0}, {cos(x) * sin(z), cos(x) * cos(z), -sin(x)}, {sin(x) * sin(z), sin(x) * cos(z), cos(x)}};
    double to[3][3];
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++) to[r][c] = l->m[r][0] * by[0][c] + l->m[r][1] * by[1][c] + l->m[r][2] * by[2][c];
    memcpy(l->m, to, sizeof to);
    int met = 1;
    for (int k = 0; k < 3; k++) l->at[k] += l->v[k];
    if (walled && walled(ctx, l->at)) {
        memcpy(l->at, was, sizeof was);
        l->v[0] = -l->v[0], l->v[2] = -l->v[2], met = 3;
        if (!--l->lands || walled(ctx, l->at)) { l->state = PE_RE2_LOOSE_NONE; return 0; }
    }
    l->v[1] += l->gravity;
    if (floor - 200 >= l->at[1]) return met;
    l->at[1] = floor - 200;
    l->v[0] = halved(l->v[0]), l->v[2] = halved(l->v[2]), l->v[1] = -quarter(l->v[1]);
    if (!--l->lands) { l->state = PE_RE2_LOOSE_NONE; return 0; }
    return 2;
}

/* JOINT.C Parts_bomb: through floor and wall, slower every frame, for 29 frames */
static int bursts(PeRe2Loose *l) {
    if (l->hold-- <= 0) { l->state = PE_RE2_LOOSE_NONE; return 0; }
    l->frame++;
    const double a = l->heading * 3.14159265358979323846 / 2048;
    l->speed = l->speed > l->slows ? l->speed - l->slows : 0;
    l->v[1] += l->gravity;
    l->at[0] += (int32_t)lround(cos(a) * l->speed), l->at[1] += l->v[1], l->at[2] += (int32_t)lround(-sin(a) * l->speed);
    return 1;
}

/* Cnt0 counts from 0 where it is set; the part is drawn once more before each step (ours draws after it) */
int32_t pe_re2_loose_push(const PeRe2Loose *l) {
    return l->state == PE_RE2_LOOSE_BURSTS && l->frame > 0 ? pe_re2_burst_push(0, l->frame) : 0;
}

static int quarter(int v) { return v >= 0 ? v / 4 : -((3 - v) / 4); }   /* an arithmetic shift */

int pe_re2_loose_fall(PeRe2Loose *l, int32_t floor, int (*walled)(void *ctx, const int32_t at[3]), void *ctx) {
    if (l->state == PE_RE2_LOOSE_BURSTS) return bursts(l);
    if (l->state == PE_RE2_LOOSE_ROLLS) return rolls(l, floor, walled, ctx);
    if (l->state != PE_RE2_LOOSE_FALLS) return 0;
    int landed = 0;
    l->v[1] += l->gravity;
    for (int k = 0; k < 3; k++) l->at[k] += l->v[k];
    if (l->at[1] > floor) {
        l->at[1] = floor, landed = 1;
        l->v[0] = quarter(l->v[0]), l->v[1] = quarter(-l->v[1]), l->v[2] = quarter(l->v[2]);
        if (!--l->lands) { l->state = PE_RE2_LOOSE_NONE; return 0; }
    }
    if (walled && walled(ctx, l->at)) l->v[0] = -quarter(l->v[0]), l->v[2] = -quarter(l->v[2]);
    if (l->turning) {   /* HMatrix, by more each frame until it is all the way */
        const double by = (0x1000 - --l->turning * 0x100) / 4096.0;
        for (int r = 0; r < 3; r++)
            for (int c = 0; c < 3; c++) l->m[r][c] += (l->to[r][c] - l->m[r][c]) * by;
    }
    return 1 + landed;
}
