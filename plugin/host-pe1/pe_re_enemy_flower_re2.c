/* The plant's flower in a fight (enemy/pe_enemy_flinch_re2.h has RE2's rules): it opens to spit and closes again, opens for
 * good once the plant is down to half its life, and is its clip's while it has her. */
#include <math.h>
#include <string.h>
#include "pe_re_enemy_internal.h"
#include "pe_re_enemy_limbs_re2.h"
#include "pe_enemy_flinch_re2.h"
#include "pe_mod_api.h"

typedef struct { PeRe2Flower flower; int spitting, opening, held, was; } Bloom;
static Bloom s_bloom[PE_ENEMY_FOES];
static Bloom *bloom_of(const Foe *f) { return &s_bloom[f - pe_enemy_foes()]; }
static int rnd256(void) { return (int)(pe_enemy_rnd() * 256) & 0xFF; }

int pe_enemy_flower_has(const Foe *f) { return f->kind == 0x2E || f->kind == 0x39; }
void pe_enemy_flower_begin(Foe *f) { memset(bloom_of(f), 0, sizeof *bloom_of(f)); }

/* Em2e_Mv_poison10 and 20: 1 on the frame it spits. An open flower spits on the frame its clip marks (`marked`) */
int pe_enemy_flower_spits(Foe *f, int marked) {
    Bloom *b = bloom_of(f);
    if (!b->spitting) {
        b->spitting = b->flower.shown ? 2 : 1;
        if (b->spitting == 1) b->flower.by = PE_RE2_FLOWER_SPITS;
    }
    if (b->spitting == 2 ? !marked : b->flower.by > 0) return 0;
    if (b->spitting == 1) b->flower.by = -PE_RE2_FLOWER_SPITS;
    return 1;
}
/* once it has spat: 1 when it is done with it */
int pe_enemy_flower_spat(Foe *f, int clip_done) {
    Bloom *b = bloom_of(f);
    if (b->spitting == 2 ? !clip_done : b->flower.by != 0) return 0;
    b->spitting = 0;
    return 1;
}

/* A frame, before it does anything; 1 while opening its flower is all it does (Em2e_Mv_open) */
int pe_enemy_flower_step(Foe *f, int free) {
    Bloom *b = bloom_of(f);
    const PeEnemyFoeView *v = pe_enemy_cur_view();
    if (!pe_enemy_flower_has(f)) return 0;
    if (b->spitting && f->state != ST_STILL) {             /* cut short */
        if (b->spitting == 1) b->flower.by = -PE_RE2_FLOWER_SPITS;
        b->spitting = 0;
    }
    if (f->holding && !b->held) b->held = 1, b->was = b->flower.shown, b->flower.shown = 0;
    else if (!f->holding && b->held) b->held = 0, b->flower.shown = b->was;
    if (!b->held && pe_re2_flower_step(&b->flower)) b->opening = 0;
    if (b->opening) {
        if (!(rnd256() & 7)) pe_enemy_foe_blood(f, (5 + 0x18) << 16 | 0x1000, rnd256() % 3 + PE_RE2_PETALS, v->aya_bearing);
        return 1;
    }
    if (!free || v->aya_hp <= 0 || !pe_re2_flower_hurt(&b->flower, v->hp, v->hp_max)) return 0;
    b->opening = 1, b->flower.by = PE_RE2_FLOWER_HURT;
    if (!pe_enemy_ivy_is(f)) pe_enemy_idle(f);             /* (that shows its own pose all the while) */
    pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s opens its flower", f->pack->name);
    return 1;
}

static void petals(void *ctx, int part, double on[3][3]);
static void ivy_petals(void *ctx, int part, double on[3][3]) {
    const Bloom *b = ctx;
    pe_enemy_ivy_turns(&pe_enemy_foes()[b - s_bloom], part, on);
    if (b->flower.shown) petals(ctx, part, on);
}
/* RotMatrix: x, then y, then z; the angles its flower doesn't set are its clip's */
static void petals(void *ctx, int part, double on[3][3]) {
    int angle[3];
    const int k = part - PE_RE2_PETALS;
    if (k < 0 || k >= PE_RE2_PETAL_PARTS) return;
    const unsigned set = pe_re2_flower_petal(((const Bloom *)ctx)->flower.rate, k, angle);
    const double y = on[0][2] < -1 ? -1 : on[0][2] > 1 ? 1 : on[0][2];
    double a[3] = {atan2(-on[1][2], on[2][2]), asin(y), 0};
    for (int i = 0; i < 3; i++) if (set >> i & 1) a[i] = angle[i] * PE_ENEMY_PI / 2048;
    const double cx = cos(a[0]), sx = sin(a[0]), cy = cos(a[1]), sy = sin(a[1]), cz = cos(a[2]), sz = sin(a[2]);
    const double r[3][3] = {{cy * cz, -cy * sz, sy}, {sx * sy * cz + cx * sz, cx * cz - sx * sy * sz, -sx * cy},
                            {sx * sz - cx * sy * cz, cx * sy * sz + sx * cz, cx * cy}};
    memcpy(on, r, sizeof r);
}
void pe_enemy_flower_place(Foe *f) {
    Bloom *b = bloom_of(f);
    if (pe_enemy_ivy_is(f)) { pe_enemy_ivy_poses(f), pe_enemy_limbs_turn(f, ivy_petals, b, NULL); return; }
    if (pe_enemy_flower_has(f) && b->flower.shown && f->pack->bones >= PE_RE2_PETALS + PE_RE2_PETAL_PARTS) pe_enemy_limbs_turn(f, petals, b, NULL);
}
