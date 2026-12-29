/* A zombie cut in half, on PE's battles (enemy/pe_enemy_halves_re2.h has RE2's rules): its corners are put where RE2
 * has them, whatever clip its body plays, so its legs walk off on their own. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "pe_re_enemy_internal.h"
#include "pe_re_battle_rules.h"
#include "pe_re_enemy_limbs_re2.h"
#include "pe_enemy_halves_re2.h"
#include "pe_enemy_limbs_re2.h"
#include "pe_imp.h"
#include "pe_imp_enemy.h"
#include "pe_re_clips.h"
#include "pe_mod_api.h"

enum { WHOLE, CUTTING, CRAWLS, DIES };
enum { HIPS = 1, LEGS_END = 8 };              /* parts 1 to 7 are its lower half */
typedef struct {
    int begun, over, front, facing;
    PeRe2Cut cut;
    double from[2];                           /* where it stood as it split */
    PeRe2Legs legs;
    int going;
    double angle[LEGS_END][3];                /* the pose the next is blended from */
    double chest[3], turn[3][3];              /* what the hips hang on */
    PeEnemyBone3 hips;
} Halves;
static Halves s_halves[PE_ENEMY_FOES];
static Halves *halves_of(const Foe *f) { return &s_halves[f - pe_enemy_foes()]; }
static int rnd256(void *ctx) { (void)ctx; return (int)(pe_enemy_rnd() * 256) & 0xFF; }

const PeImpMove *pe_enemy_source_move(const Foe *f, int own, int move) {
    char asset[PE_IMP_ID_MAX], id[PE_IMP_ID_MAX], why[120];
    if (pe_imp_enemy_kind_asset("re2", (unsigned)f->kind, asset, sizeof asset) ||
        snprintf(id, sizeof id, "%s/%s", asset, own ? "own" : "sub0") >= (int)sizeof id) return NULL;
    const PeImpAnimation *a = pe_re_clips(pe_enemy_import_store(), id, why, sizeof why);
    return a && move < (int)a->moves && a->move[move].frames && (int)a->bones == f->pack->bones ? &a->move[move] : NULL;
}

/* where `move` begins in its clip `name` of several, -1 when it has none */
static int joined_from(const Foe *f, const char *name, int own, int move) {
    unsigned n = 0;
    const PeReBattleClip *c = pe_re_battle_rules("re2")->battle_clips((unsigned)f->kind, -1, &n);
    while (n && strcmp(c->name, name)) c++, n--;
    int at = 0;
    for (unsigned i = 0; n && i <= c->nthen; i++) {
        const int now = i ? c->then[i - 1] : (int)c->move;
        const PeImpMove *m = pe_enemy_source_move(f, own, now);
        if (!m) return -1;
        if (now == move) return at;
        at += (int)m->frames;
    }
    return -1;
}
int pe_enemy_joined_from(const Foe *f, const char *name, int own, int move) { return joined_from(f, name, own, move); }
int pe_enemy_joined_has(const Foe *f, const char *name, int own, int move) {
    return pe_enemy_find_anim(f->pack, name) >= 0 && joined_from(f, name, own, move) >= 0;
}
void pe_enemy_joined_show(Foe *f, const char *name, int own, int move, int frame) {
    const int anim = pe_enemy_find_anim(f->pack, name);
    if (f->anim != anim) pe_enemy_play(f, anim, 0);
    pe_enemy_ctl()->set_frame(pe_enemy_cur_index(), joined_from(f, name, own, move) + frame);
}
int pe_enemy_falls_has(const Foe *f, int move) { return pe_enemy_joined_has(f, "falls", 0, move); }
void pe_enemy_falls_show(Foe *f, int move, int frame) { pe_enemy_joined_show(f, "falls", 0, move, frame); }
static const int16_t *frame_of(const Foe *f, const PeImpMove *m, int k) {
    return m->data + (size_t)(k < (int)m->frames ? k : (int)m->frames - 1) * (3 + 3 * (size_t)f->pack->bones);
}

/* X * Y * Z, as the pack is posed */
static void rotation(const double a[3], double out[3][3]) {
    const double k = PE_ENEMY_PI / 2048, cx = cos(a[0] * k), sx = sin(a[0] * k), cy = cos(a[1] * k), sy = sin(a[1] * k),
                 cz = cos(a[2] * k), sz = sin(a[2] * k);
    const double r[3][3] = {{cy * cz, -cy * sz, sy}, {sx * sy * cz + cx * sz, cx * cz - sx * sy * sz, -sx * cy},
                            {sx * sz - cx * sy * cz, cx * sy * sz + sx * cz, cx * cy}};
    memcpy(out, r, sizeof r);
}
static void times(const double a[3][3], const double b[3][3], double out[3][3]) {
    double r[3][3];
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) r[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j];
    memcpy(out, r, sizeof r);
}
static void turn(const double m[3][3], const double v[3], double out[3]) {
    const double r[3] = {m[0][0] * v[0] + m[0][1] * v[1] + m[0][2] * v[2], m[1][0] * v[0] + m[1][1] * v[1] + m[1][2] * v[2],
                         m[2][0] * v[0] + m[2][1] * v[1] + m[2][2] * v[2]};
    memcpy(out, r, sizeof r);
}
#define CONST3(m) ((const double (*)[3])(m))
static double floor_y(const Foe *f) { return f->actor ? f->actor->pos_y / 65536.0 : 0; }

int pe_enemy_halves_can(const Foe *f) {
    return f->halves == WHOLE && pe_enemy_falls_has(f, PE_RE2_CUT_FRONT) && pe_enemy_falls_has(f, PE_RE2_CUT_BACK) &&
           pe_enemy_find_anim(f->pack, "crawl_hold") >= 0 && f->pack->bones >= LEGS_END + 1 && f->pack->bones <= 32 &&
           pe_enemy_source_move(f, 0, PE_RE2_LEGS_TWITCH) && pe_enemy_source_move(f, 0, PE_RE2_LEGS_TOPPLE);
}
void pe_enemy_halves_cut(Foe *f, int front) {
    Halves *h = halves_of(f);
    memset(h, 0, sizeof *h);
    h->front = front, f->halves = CUTTING;
    f->dmg.limbs |= PE_LIMB_LEGS;
    pe_mod_log(PE_ENEMY_MOD_ID, "battle: a close shot cuts %s in half", f->pack->name);
}
/* Damage_cnt 0x80: nothing hurts it while it comes apart, nor as it dies */
int pe_enemy_halves_safe(const Foe *f) { return f->halves == CUTTING || f->halves == DIES; }
/* The parts a cut one has left behind (its legs), 0 for one whole: what it lacks when it comes back on the floor */
uint32_t pe_enemy_halves_lost(const Foe *f) { return f->halves == WHOLE ? 0 : pe_re2_zombie_cut(1, 0); }
/* The crawling half's last hit: it plays its death itself, so that its legs can stay where they lie. 1 to leave it a life */
int pe_enemy_halves_lives(Foe *f, int damage, int hp) {
    if (f->halves != CRAWLS || damage < hp) return f->halves == DIES;
    f->halves = DIES, halves_of(f)->begun = 0;
    return 1;
}

static void cut_bleeds(Foe *f, uint32_t effect) { pe_enemy_foe_blood(f, effect, 0, rnd256(NULL) << 4); }

/* 1 while this is all it does */
int pe_enemy_halves_step(Foe *f) {
    Halves *h = halves_of(f);
    const PeEnemyControlApi *ctl = pe_enemy_ctl();
    const int me = pe_enemy_cur_index();
    if (f->halves == DIES) {
        if (!h->begun) {
            if (f->holding) pe_enemy_let_go(f);
            h->begun = 1, f->state = ST_STAGGER, f->anim = -1;
            pe_enemy_play(f, pe_enemy_find_anim(f->pack, "crawl_die"), 0);
        } else if (pe_enemy_cur_view()->clip_done) ctl->set_death_pose(me, 60), ctl->defeat(me);
        return 1;
    }
    if (f->halves != CUTTING) return 0;
    const int move = h->front ? PE_RE2_CUT_FRONT : PE_RE2_CUT_BACK;
    const PeImpMove *m = pe_enemy_source_move(f, 0, move);
    if (h->over || !m) {                      /* case 2: what is left is one on the floor */
        f->halves = CRAWLS;
        f->habit = pe_enemy_habit_on_floor(f->kind);
        f->dmg.hidden_parts |= pe_re2_zombie_cut(1, 0);
        f->crawl_turn = 0;
        pe_enemy_idle(f);
        return 0;
    }
    if (!h->begun) {
        if (f->holding) pe_enemy_let_go(f);
        h->begun = 1, h->facing = f->facing, f->state = ST_STAGGER, f->attack = 0, f->blow = NULL, f->move = -1, f->anim = -1;
        pe_re2_cut_begin(&h->cut);
        cut_bleeds(f, 0x1770), cut_bleeds(f, (uint32_t)(rnd256(NULL) + 0x7D0) << 1 | 0x8000000);
        for (int i = (rnd256(NULL) & 3) + 2; i; i--) cut_bleeds(f, (uint32_t)(rnd256(NULL) + 0xC00) | 0x9020000);
        pe_enemy_foe_sound(f, rnd256(NULL) & 1 ? 12 : 13), pe_enemy_foe_sound(f, 9);
    }
    const int k = h->cut.count;
    pe_enemy_falls_show(f, move, k);
    const double yaw = ((f->facing + f->pack->yaw) & 0xFFF) * PE_ENEMY_PI / 2048;
    double dx = 0, dz = 0;
    if (!k) dx = h->front ? 100 : -250;
    if (m->speed) {
        dx += m->speed[3 * k] - (k ? m->speed[3 * k - 3] : 0), dz += m->speed[3 * k + 2] - (k ? m->speed[3 * k - 1] : 0);
    }
    pe_enemy_go((cos(yaw) * dx + sin(yaw) * dz) / f->per, (-sin(yaw) * dx + cos(yaw) * dz) / f->per);
    const int news = pe_re2_cut_step(&h->cut, (int)m->frames, frame_of(f, m, k)[1]);
    if (news & PE_RE2_CUT_BLEEDS) cut_bleeds(f, (uint32_t)(rnd256(NULL) << 3) + 0x1770);
    if (news & PE_RE2_CUT_SPLITS) {
        h->from[0] = f->x + f->go_x, h->from[1] = f->z + f->go_z;
        pe_enemy_foe_blood(f, 0x31000, HIPS, rnd256(NULL) << 4), pe_enemy_foe_sound(f, 9);
    }
    if (news & PE_RE2_CUT_LANDS) pe_enemy_foe_sound(f, 4);
    if (news & PE_RE2_CUT_OVER) h->over = 1;
    return 1;
}

/* Coming apart: its top turned on its hips and sunk, its legs under it or left behind */
static void place_cut(Foe *f, Halves *h) {
    PeEnemyBone3 b[32];
    double tilt[3][3], c[3][3], hip[3], by[3];
    const PeImpMove *m = pe_enemy_source_move(f, 0, h->front ? PE_RE2_CUT_FRONT : PE_RE2_CUT_BACK);
    for (int i = 0; i < f->pack->bones; i++)
        if (pe_enemy_limbs_bone(f, i, &b[i])) return;
    const double t[3] = {h->cut.tilt[0], h->cut.tilt[1], h->cut.tilt[2]};
    rotation(t, tilt), times(CONST3(b[0].m), CONST3(tilt), c);
    const double off[3] = {f->pack->bone[HIPS].x, f->pack->bone[HIPS].y, f->pack->bone[HIPS].z};
    turn(CONST3(c), off, hip);
    const double on[3] = {h->cut.split ? h->from[0] : b[0].at[0], b[0].at[1], h->cut.split ? h->from[1] : b[0].at[2]};
    for (int r = 0; r < 3; r++) by[r] = on[r] + hip[r] - b[HIPS].at[r];
    for (int i = 0; i < f->pack->bones; i++) {
        PeEnemyBone3 to = b[i];
        if (i >= HIPS && i < LEGS_END) {
            for (int r = 0; r < 3; r++) to.at[r] += by[r];
        } else {
            double rel[3] = {0}, back[3][3], mine[3][3];
            for (int r = 0; r < 3; r++)
                for (int k = 0; k < 3; k++) back[r][k] = b[0].m[k][r];
            for (int r = 0; r < 3; r++) rel[r] = b[i].at[r] - b[0].at[r];
            turn(CONST3(back), rel, rel), turn(CONST3(c), rel, rel);
            for (int r = 0; r < 3; r++) to.at[r] = b[0].at[r] + rel[r];
            to.at[1] += h->cut.drop / f->per;
            times(CONST3(back), CONST3(b[i].m), mine), times(CONST3(c), CONST3(mine), to.m);
        }
        if (i == HIPS) h->hips = to;
        if (!(f->dmg.hidden_parts >> i & 1)) pe_enemy_limbs_put(f, i, &b[i], &to);
    }
    if (m)
        for (int i = 0; i < LEGS_END; i++)
            for (int k = 0; k < 3; k++) h->angle[i][k] = frame_of(f, m, h->cut.count ? h->cut.count - 1 : 0)[3 + 3 * i + k];
}

/* Its legs by themselves */
static void place_legs(Foe *f, Halves *h) {
    if (!h->going) {
        h->going = 1, pe_re2_legs_begin(&h->legs, rnd256, NULL);
        h->chest[0] = h->hips.at[0], h->chest[2] = h->hips.at[2];
    }
    const PeImpMove *walk = pe_enemy_source_move(f, 1, h->legs.walk), *topple = pe_enemy_source_move(f, 0, PE_RE2_LEGS_TOPPLE),
                    *twitch = pe_enemy_source_move(f, 0, PE_RE2_LEGS_TWITCH);
    if (!walk || !topple || !twitch) return;
    PeRe2LegsPose p;
    pe_re2_legs_step(&h->legs, (int)walk->frames, (int)topple->frames, (int)twitch->frames, &p, rnd256, NULL);
    if (p.move >= 0) {
        const int16_t *d = frame_of(f, p.own ? walk : p.move == PE_RE2_LEGS_TOPPLE ? topple : twitch, p.frame);
        for (int i = 0; i < LEGS_END; i++)
            for (int k = 0; k < 3; k++) {
                const double was = fmod(h->angle[i][k] - d[3 + 3 * i + k] + 3 * 4096 + 2048, 4096) - 2048;
                h->angle[i][k] = fmod(d[3 + 3 * i + k] + was * p.blend / 4096 + 4096, 4096);
            }
        const double a = h->facing * PE_ENEMY_PI / 2048;
        h->chest[0] += sin(a) * p.step / f->per, h->chest[2] += cos(a) * p.step / f->per;
        if (p.stands) {
            const double yaw[3] = {0, (h->facing + f->pack->yaw) & 0xFFF, 0};
            double y[3][3], own[3][3];
            rotation(yaw, y), rotation(h->angle[0], own), times(CONST3(y), CONST3(own), h->turn);
            h->chest[1] = d[1] / f->per;
        }
    }
    PeEnemyBone3 to[LEGS_END], now;
    memcpy(to[0].m, h->turn, sizeof to[0].m);
    for (int r = 0; r < 3; r++) to[0].at[r] = h->chest[r];
    to[0].at[1] += floor_y(f);
    for (int i = HIPS; i < LEGS_END; i++) {
        const PeEnemyBone *bone = &f->pack->bone[i];
        if (bone->parent < 0 || bone->parent >= i) return;
        if (i > HIPS || p.stands) {
            const double off[3] = {bone->x, bone->y, bone->z};
            double own[3][3];
            turn(CONST3(to[bone->parent].m), off, to[i].at);
            for (int r = 0; r < 3; r++) to[i].at[r] += to[bone->parent].at[r];
            rotation(h->angle[i], own), times(CONST3(to[bone->parent].m), CONST3(own), to[i].m);
            if (i == HIPS) h->hips = to[i];
        } else to[i] = h->hips;
        if (!pe_enemy_limbs_bone(f, i, &now)) pe_enemy_limbs_put(f, i, &now, &to[i]);
    }
}

/* A frame, once it stands where it is drawn */
void pe_enemy_halves_place(Foe *f) {
    Halves *h = halves_of(f);
    if (f->halves == CUTTING && h->begun) place_cut(f, h);
    else if (f->halves == CRAWLS || f->halves == DIES) place_legs(f, h);
}
