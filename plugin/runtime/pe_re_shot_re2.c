/* A shot of RE2's guns in a room (pe_re_shot_re2.h) */
#include <math.h>
#include <string.h>
#include "pe_re_shot_re2.h"

enum { COMBO = 4, SHOTGUN = 7, CUSTOM_SHOTGUN, SPARKSHOT = 14, SUBMACHINE, GAS = 18, RAISE = 9, LEVEL = 10 };

/* pl_mv05_w_tbl: the clip a gun fires up with. Its own code has the Sparkshot and the gatling fire level only. */
static int fire_move(int weapon) {
    if (weapon == SPARKSHOT || weapon == GAS) return LEVEL;
    return weapon == SUBMACHINE || weapon == PE_RE2_GUN_FLAMES ? 13 : 12;
}
static int spends(int weapon, int n) {                     /* Tama_decrease_i, as each gun's code calls it */
    enum { FUEL = 8 };                                     /* a round of the Flamethrower's lasts as long as it does in a fight */
    if (weapon == COMBO) return n == 1 || n == 4 || n == 7;
    if (weapon == SUBMACHINE || weapon == GAS) return n % 3 == 1;
    if (weapon == PE_RE2_GUN_FLAMES) return n % FUEL == 1;
    return n == 1;
}
static int length(const PeRe2ShotView *v, int move) {
    const int n = v->frames ? v->frames(move, v->ctx) : 0;
    return n > 0 ? n : 10;
}

int pe_re2_shot_begin(PeRe2Shot *k, int weapon) {
    if (k->step || weapon < PE_RE2_GUN_HANDGUN || weapon > PE_RE2_GUN_LAST) return 0;
    *k = (PeRe2Shot){.step = PE_RE2_SHOT_RAISES, .weapon = (uint8_t)weapon};
    return 1;
}

PeRe2ShotStep pe_re2_shot_step(PeRe2Shot *k, const PeRe2ShotView *v) {
    PeRe2ShotStep did = {.move = -1};
    const int raised = length(v, RAISE);
    if (k->step == PE_RE2_SHOT_RAISES) {
        const int off = (((v->want - v->dir) & 0xFFF) ^ 0x800) - 0x800;
        did.turn = off > PE_RE2_SHOT_TURNS ? PE_RE2_SHOT_TURNS : off < -PE_RE2_SHOT_TURNS ? -PE_RE2_SHOT_TURNS : off;
        if (k->frame + 1 < raised) k->frame++;
        else if (did.turn == off) k->step = PE_RE2_SHOT_FIRES, k->frame = 0;
        did.move = RAISE, did.frame = k->step == PE_RE2_SHOT_FIRES ? raised - 1 : k->frame;
        return did;
    }
    if (k->step == PE_RE2_SHOT_FIRES) {
        const int n = k->frame + 1, all = length(v, fire_move(k->weapon));
        const int round = n <= all && spends(k->weapon, n);
        did.spent = round && v->spend && v->spend(v->ctx);
        if (n <= all && (!round || did.spent)) {
            did.move = fire_move(k->weapon), did.frame = k->frame++, did.fires = n;
            return did;
        }
        did.clicks = round && n == 1;
        k->step = PE_RE2_SHOT_LOWERS, k->frame = 0;
    }
    if (k->step == PE_RE2_SHOT_LOWERS) {                   /* the raise, backwards */
        if (k->frame < raised) did.move = RAISE, did.frame = raised - 1 - k->frame++;
        else *k = (PeRe2Shot){0};
    }
    return did;
}

/* ---- what it draws ---- */

typedef struct { uint8_t weapon, frame, every; PeReGunEffect e; } Mark;
#define AT(x, y, z) .ofs = {x, y, z}
#define FACES(by) .faces = 1, .turn = by
#define CASE_9(w, f, x, y, z, by, shell) \
    {w, f, 0, {.bit = 0x3080900, AT(x, y, z)}}, {w, f, 0, {.bit = 0x3080900, AT(x, y, z)}}, {w, f, 0, {.bit = shell, AT(x, y, z), FACES(by)}}
#define FLASH_4(f) {4, f, 0, {.bit = 0x30A0D00, AT(120, 600, -138)}}, {4, f, 0, {.bit = 0x1000D00, AT(120, 600, -138)}}
#define FLIES(sx, sy, sz, add) \
    {9, 1, 0, {.bit = 0x20C0A00, AT(120, 1200, 0), FACES(0), .flies = 1, .speed = {sx, sy, sz}, .add_x = add}}
static const Mark k_mark[] = {
    {2, 1, 0, {.bit = 0x30A0E00, AT(138, 615, 8)}}, {2, 1, 0, {.bit = 0x1000E00, AT(138, 615, 8)}},
    CASE_9(2, 3, 350, 40, -15, 0x514, 0x2000700),
    {3, 1, 0, {.bit = 0x30A0E00, AT(138, 615, 8)}}, {3, 1, 0, {.bit = 0x1000E00, AT(138, 615, 8)}},
    CASE_9(3, 3, 160, 200, 60, 0x514, 0x2000700),
    FLASH_4(1), FLASH_4(4), FLASH_4(7),
    CASE_9(4, 3, 160, 200, 60, 0x514, 0x2000700), CASE_9(4, 6, 160, 200, 60, 0x514, 0x2000700),
    CASE_9(4, 10, 160, 200, 60, 0x514, 0x2000700),
    {5, 1, 0, {.bit = 0x30A1400, AT(110, 670, -10)}}, {5, 1, 0, {.bit = 0x1001D00, AT(110, 670, -10)}},
    CASE_9(5, 4, 330, 50, 0, 0x694, 0x2000900),
    {6, 1, 0, {.bit = 0x30A1800, AT(130, 900, -10)}}, {6, 1, 0, {.bit = 0x1002000, AT(130, 900, -10)}},
    {6, 1, 0, {.bit = 0x1023000, AT(130, 1100, -10)}}, CASE_9(6, 4, 330, 50, 0, 0x694, 0x2000900),
    {7, 1, 0, {.bit = 0x1001D00, AT(150, 1300, 0)}}, {7, 1, 0, {.bit = 0x1041000, AT(150, 1300, 0)}},
    {7, 1, 0, {.bit = 0x30C1800, AT(150, 1300, 0)}}, {7, 1, 0, {.bit = 0x30E1000, AT(150, 1800, 0)}},
    {7, 1, 0, {.bit = 0x1025000, AT(150, 1800, 0)}}, {7, 1, 0, {.bit = 0x30E1D00, AT(150, 2300, 0)}},
    {7, 26, 0, {.bit = 0x3080D00, AT(184, 558, -80)}}, {7, 26, 0, {.bit = 0x2020900, AT(184, 558, -80), FACES(0x514)}},
    {7, 27, 0, {.bit = 0x3080D00, AT(184, 538, -80)}},
    {8, 1, 0, {.bit = 0x1002900, AT(780, 1330, 0)}}, {8, 1, 0, {.bit = 0x1041600, AT(780, 1330, 0)}},
    {8, 1, 0, {.bit = 0x1054000, AT(780, 1330, 0)}}, {8, 1, 0, {.bit = 0x30C1600, AT(780, 1330, 0)}},
    {8, 1, 0, {.bit = 0x30E0E00, AT(959, 1630, 0)}}, {8, 1, 0, {.bit = 0x1041800, AT(959, 1630, 0)}},
    {8, 1, 0, {.bit = 0x30E1600, AT(1253, 2130, 0)}}, {8, 1, 0, {.bit = 0x1035900, AT(1253, 2130, 0)}},
    {8, 1, 0, {.bit = 0x1041A00, AT(1253, 2130, 0)}}, {8, 1, 0, {.bit = 0x30E2000, AT(1606, 2730, 0)}},
    {8, 5, 0, {.bit = 0x3080D00, AT(184, 558, -80)}}, {8, 5, 0, {.bit = 0x2020900, AT(184, 558, -80), FACES(0x514)}},
    {8, 6, 0, {.bit = 0x3080D00, AT(184, 538, -80)}},
    /* its five pellets, thrown higher when she aims up */
    {9, 1, 0, {.bit = 0x1002000, AT(120, 1200, 0)}}, FLIES(250, 600, 0, -10), FLIES(200, 400, 100, -20),
    FLIES(200, 400, -100, -20), FLIES(150, 250, 50, -40), FLIES(150, 250, -50, -40),
    {10, 1, 0, {.bit = 0x1002000, AT(120, 1200, 0)}}, {10, 1, 0, {.bit = 0x20C1000, AT(120, 1200, 0), FACES(0)}},
    {10, 1, 0, {.bit = 0x3081200, AT(120, 1200, 0)}},
    {11, 1, 0, {.bit = 0x1002000, AT(120, 1200, 0)}}, {11, 1, 0, {.bit = 0x20C1000, AT(120, 1200, 0), FACES(0)}},
    {11, 1, 0, {.bit = 0x3081200, AT(120, 1200, 0)}},
    {13, 2, 0, {.bit = 0x1001000, AT(130, 730, 0)}}, {13, 2, 0, {.bit = 0x1041000, AT(130, 280, 0)}},
    {13, 2, 0, {.bit = 0x1061000, AT(130, 280, 0), FACES(0x800)}}, {13, 2, 0, {.bit = 0x30A0C00, AT(130, 280, 0)}},
    {13, 2, 0, {.bit = 0x30C1000, AT(130, 830, 0)}}, {13, 2, 0, {.bit = 0x1073000, AT(130, 910, 0), .spins = 1, .rot = {0, 0, 0x400}}},
    {14, 1, 0, {.bit = 0x1281800, AT(130, 1300, 0)}}, {14, 1, 0, {.bit = 0x6031000, AT(130, 1720, 0), FACES(0)}},
    {15, 1, 3, {.bit = 0x1011000, AT(70, 1000, -60)}}, {15, 1, 3, {.bit = 0x30C1000, AT(70, 1000, -60)}},
    {15, 1, 6, {.bit = 0x2010900, AT(170, 280, 80), FACES(0x4B0)}},
    {16, 1, 3, {.bit = 0x31D1200, AT(150, 1200, 0), FACES(0)}},
    {17, 1, 0, {.bit = 0x1002000, AT(0, 1100, 0)}}, {17, 1, 0, {.bit = 0x20D1000, AT(0, 1100, 0), FACES(0)}},
    {17, 1, 0, {.bit = 0x30A1A00, AT(0, 1100, 0)}}, {17, 1, 0, {.bit = 0x30A1500, AT(300, -900, 0)}},
    {18, 1, 3, {.bit = 0x1001000, AT(-200, 1230, 0)}}, {18, 1, 3, {.bit = 0x30C0A00, AT(-200, 1230, 0)}},
    {18, 1, 3, {.bit = 0x1075000, AT(-150, 1490, 0), .spins = 1, .rot = {0, -200, 0x400}}},
    {18, 1, 6, {.bit = 0x30C1200, AT(-200, 400, 0)}}, {18, 1, 6, {.bit = 0x2010A00, AT(-200, 130, 20), FACES(0xA00)}},
    {19, 1, 0, {.bit = 0x30A0E00, AT(138, 615, 8)}}, {19, 1, 0, {.bit = 0x1000E00, AT(138, 615, 8)}},
    CASE_9(19, 3, 350, 40, -15, 0x514, 0x2000700),
};

int pe_re2_shot_marks(int weapon, int frame, PeReGunEffect out[PE_RE2_SHOT_MARKS]) {
    int n = 0;
    for (unsigned i = 0; i < sizeof k_mark / sizeof *k_mark && n < PE_RE2_SHOT_MARKS; i++) {
        const Mark *m = &k_mark[i];
        if (m->weapon == weapon && (m->every ? frame % m->every == m->frame : frame == m->frame)) out[n++] = m->e;
    }
    return n;
}

/* libgte's RotMatrix, X * Y * Z, after `m` */
static void turns(double m[3][3], double x, double y, double z) {
    const double q = 3.14159265358979323846 / 2048, cx = cos(x * q), sx = sin(x * q), cy = cos(y * q), sy = sin(y * q), cz = cos(z * q), sz = sin(z * q);
    const double r[3][3] = {{cy * cz, -cy * sz, sy}, {sx * sy * cz + cx * sz, cx * cz - sx * sy * sz, -sx * cy},
                            {sx * sz - cx * sy * cz, cx * sy * sz + sx * cz, cx * cy}};
    double was[3][3];
    memcpy(was, m, sizeof was);
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) m[i][j] = was[i][0] * r[0][j] + was[i][1] * r[1][j] + was[i][2] * r[2][j];
}
void pe_re2_shot_hand(const PeImpMove *move, int frame, int dir, int16_t m[3][3]) {
    enum { ROOT = 3, BONES = 15 };
    static const uint8_t arm[] = {0, 9, 10, 11};           /* her body, and down the arm that has it */
    double r[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    turns(r, 0, dir, 0);
    if (move && move->frames) {
        const int16_t *a = move->data + (size_t)(frame < (int)move->frames ? frame : (int)move->frames - 1) * (ROOT + 3 * BONES) + ROOT;
        for (unsigned i = 0; i < sizeof arm; i++) turns(r, a[arm[i] * 3], a[arm[i] * 3 + 1], a[arm[i] * 3 + 2]);
    } else turns(r, 0, 0, -1024);
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) m[i][j] = (int16_t)lround(4096 * r[i][j]);
}

/* ---- what it strikes ---- */

int pe_re2_shot_rises(int weapon, int rel) {
    if (weapon < PE_RE2_GUN_HANDGUN || weapon > PE_RE2_GUN_LAST || weapon == SPARKSHOT || weapon == GAS ||
        (weapon >= PE_RE2_GUN_GRENADE && weapon <= PE_RE2_GUN_ACID_ROUND) || weapon == PE_RE2_GUN_FLAMES ||
        weapon == PE_RE2_GUN_ROCKET) return 0;
    if (weapon == SHOTGUN || weapon == CUSTOM_SHOTGUN || weapon == SUBMACHINE) return rel >= -3000 && rel <= 500;
    return rel >= -4000 && rel <= -2000;
}

int pe_re2_shot_meets(const int32_t pos[3], int dir, int behind, int ahead, int side, int wider, int x, int y, int z) {
    enum { MIDDLE = -500, HALF = 600, WIDE = 1200 };       /* its Atd and its Eff_at_r */
    const int under = y + MIDDLE + HALF - pos[1];
    if (under < 0 || under >= 2 * HALF) return 0;
    const double a = dir * (3.14159265358979323846 / 2048), dx = x - pos[0], dz = z - pos[2];
    const double on = dx * cos(a) - dz * sin(a), off = dx * sin(a) + dz * cos(a), more = WIDE * (wider + 1);
    return on > -behind && on < ahead + more && fabs(off) < side + more;
}
