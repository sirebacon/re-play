/* A hold's two bodies on PE's battles (enemy/pe_enemy_pair.h). EM_SUB.C's Set_base_pos gives the one that takes her and
 * Aya one point as it takes her, and its Null_pos_set puts each, every frame, where its own clip has it from there: it
 * leans in to bite and back again while she stands. Which moves is its habit's (PeHabit.pair). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "pe_imp_enemy.h"
#include "pe_re_clips.h"
#include "pe_re_enemy_internal.h"

static struct {
    int foe, slot;                             /* who has her, plus 1 (0: no pair), and in which slot */
    int behind, facing;
    double base[2], per, her[2];               /* the point they share; where she is */
    int left;                                  /* frames since she got away, -1 while she is held */
    double was[2];                             /* her path's last place, once away */
    PePairPath path[2];                        /* its, and hers */
} s_pair;

static void read_path(PePairPath *p, const Foe *f, const char *set, const unsigned char *move) {
    char asset[PE_IMP_ID_MAX], id[PE_IMP_ID_MAX], why[120];
    pe_pair_clear(p);
    if (pe_imp_enemy_kind_asset("re2", (unsigned)f->kind, asset, sizeof asset) ||
        snprintf(id, sizeof id, "%s/%s", asset, set) >= (int)sizeof id) return;
    const PeImpAnimation *a = pe_re_clips(pe_enemy_import_store(), id, why, sizeof why);
    for (int i = 0; a && i < PE_PAIR_STEPS; i++)
        if (move[i] != PE_PAIR_NONE && move[i] < a->moves && a->move[move[i]].speed)
            pe_pair_add(p, i, a->move[move[i]].speed, (int)a->move[move[i]].frames);
}

static void puts_her(int step, int frame) {
    double at[2];
    if (!pe_pair_at(&s_pair.path[1], step, frame, at)) return;
    pe_pair_lay(at, s_pair.facing, s_pair.per, at);
    s_pair.her[0] = s_pair.base[0] + at[0], s_pair.her[1] = s_pair.base[1] + at[1];
}

int pe_enemy_pair_begin(const Foe *f, const PePairMoves *m, int behind, int frame) {
    double at[2];
    s_pair.foe = 0;
    if (!m || f->per <= 0) return 0;
    read_path(&s_pair.path[0], f, "sub0", m->own);
    read_path(&s_pair.path[1], f, "sub1", m->her[behind != 0]);
    for (int i = PE_PAIR_TAKES; i <= PE_PAIR_HOLDS; i++)      /* she is never put without it, nor it without her */
        if ((m->own[i] != PE_PAIR_NONE && !pe_pair_at(&s_pair.path[0], i, 0, at)) ||
            (m->her[behind != 0][i] != PE_PAIR_NONE && !pe_pair_at(&s_pair.path[1], i, 0, at))) return 0;
    if (!pe_pair_at(&s_pair.path[0], PE_PAIR_TAKES, frame, at)) return 0;
    pe_pair_lay(at, f->facing, f->per, at);
    s_pair.base[0] = f->x - at[0], s_pair.base[1] = f->z - at[1];
    s_pair.foe = (int)(f - pe_enemy_foes()) + 1, s_pair.slot = f->slot, s_pair.behind = behind != 0;
    s_pair.facing = f->facing, s_pair.per = f->per, s_pair.left = -1;
    puts_her(PE_PAIR_TAKES, frame);
    return 1;
}

int pe_enemy_pair_has(const Foe *f) { return s_pair.foe == (int)(f - pe_enemy_foes()) + 1 && s_pair.slot == f->slot; }
int pe_enemy_pair_behind(void) { return s_pair.behind; }

int pe_enemy_pair_goes(const Foe *f, int step, int frame) {
    double at[2];
    if (!pe_enemy_pair_has(f) || !pe_pair_at(&s_pair.path[0], step, frame, at)) return 0;
    pe_pair_lay(at, s_pair.facing, s_pair.per, at);
    pe_enemy_go(s_pair.base[0] + at[0] - f->x, s_pair.base[1] + at[1] - f->z);
    if (s_pair.left < 0) puts_her(step, frame);
    return 1;
}

int pe_enemy_pair_her(const Foe *f, double at[2]) {
    if (!pe_enemy_pair_has(f) || s_pair.left >= 0) return 0;
    at[0] = s_pair.her[0], at[1] = s_pair.her[1];
    return 1;
}

void pe_enemy_pair_parts(const Foe *f) { if (pe_enemy_pair_has(f)) s_pair.left = 0; }

int pe_enemy_pair_her_step(const Foe *f, double by[2]) {
    double at[2];
    if (!pe_enemy_pair_has(f) || s_pair.left < 0) return 0;
    const int n = s_pair.left, first = s_pair.path[1].frames[PE_PAIR_PARTS];
    if (!(n < first ? pe_pair_at(&s_pair.path[1], PE_PAIR_PARTS, n, at) : pe_pair_at(&s_pair.path[1], PE_PAIR_AFTER, n - first, at)))
        return 0;
    pe_pair_lay(at, s_pair.facing, s_pair.per, at);
    by[0] = n ? at[0] - s_pair.was[0] : 0, by[1] = n ? at[1] - s_pair.was[1] : 0;
    s_pair.was[0] = at[0], s_pair.was[1] = at[1], s_pair.left++;
    return 1;
}
