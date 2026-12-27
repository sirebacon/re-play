/* RE2's tentacles that come through a hole in the wall (6-0A's five, and those that hang in 6-0E). They are the room's, not
 * a fight's: they lash at the player where she walks, and burn when the room's script sets fire to them. RE-Play's own
 * code, written to the behaviour of EM2F.C's Em2f_move_hole and Em2f_Die_fire (a reference only); the rule is
 * enemy/pe_enemy_ivy_re2.c's. */
#include <math.h>
#include <string.h>

#include "pe_enemy_ivy_re2.h"
#include "pe_re_battle_rules.h"
#include "pe_re_game_re2.h"

enum { TENTACLE = 0x2F, HOLES = 0x20, OUT_OF_THE_WALL = 0x400, SMOKE_BIG = 0x5061000, SMOKE_SMALL = 0x5060800 };

typedef struct {
    const PeReScdRun *of;
    uint32_t generation;
    PeRe2Hole hole;
    uint8_t struck, over;                                  /* for the session's next frame */
} Hole;
static Hole s_at[16];                                      /* by room slot; not saved, and begun again in each room */

static int rnd(void *ctx) { return (int)(pe_re_esp_rnd(&((PeReScdRun *)ctx)->esp) & 0xFF); }

typedef struct { const PeReScdHost *host; int slot; } Clips;
static int frames(int move, void *ctx) {
    const Clips *k = ctx;
    const int n = k->host && k->host->clip_frames ? k->host->clip_frames(k->host->ctx, (unsigned)k->slot, PE_RE_CLIP_OWN, (unsigned)move) : 0;
    return n > 0 ? n : 30;
}

int pe_re2_in_a_hole(unsigned kind, unsigned type) { return kind == TENTACLE && (type & 0xFF) >= HOLES; }

static Hole *hole_at(PeReScdRun *run, int slot) {
    Hole *k = &s_at[slot];
    if (k->of != run || k->generation != run->em_generation[slot]) *k = (Hole){.of = run, .generation = run->em_generation[slot]};
    return k;
}

/* hit_ck_main: her within 700 of its second or third part, on its floor */
static int reaches(const PeReScdRun *run, const PeReScdHost *host, int slot) {
    const int16_t *w = run->works[2 + slot], *her = run->works[0];
    for (unsigned part = 1; host && host->part_matrix && w[PE_RE_MEMBER_NFLOOR] == her[PE_RE_MEMBER_NFLOOR] && part < PE_RE2_TENTACLE_PARTS; part++) {
        int16_t m[3][3];
        int32_t t[3];
        if (host->part_matrix(host->ctx, 2u + (unsigned)slot, part, m, t) > 0 &&
            hypot(t[0] - her[PE_RE_MEMBER_POS_X], t[2] - her[PE_RE_MEMBER_POS_Z]) < PE_RE2_TENTACLE_REACH) return 1;
    }
    return 0;
}

/* A frame of the room's, a scene's too (PeReGamePack.scene_enemy): 1 when it was one of these */
int pe_re2_hole_frame(PeReScdRun *run, const PeReScdHost *host, int slot) {
    int16_t *w = run->works[2 + slot];
    if (slot < 0 || slot >= 16 || !pe_re2_in_a_hole((unsigned)w[PE_RE_MEMBER_ID], (uint16_t)w[PE_RE_MEMBER_TYPE])) return 0;
    if (run->em_dead[slot]) return 1;
    Hole *k = hole_at(run, slot);
    int lit = w[PE_RE_MEMBER_SCE_FREE0] == 1;
    for (int i = 0; i < 16; i++) lit |= s_at[i].of == run && s_at[i].generation == run->em_generation[i] && s_at[i].hole.burns;
    Clips clips = {host, slot};
    const PeRe2HoleView v = {.type = (uint16_t)w[PE_RE_MEMBER_TYPE], .lit = lit, .frames = frames, .ctx = &clips,
                             .dist = hypot(run->works[0][PE_RE_MEMBER_POS_X] - w[PE_RE_MEMBER_POS_X],
                                           run->works[0][PE_RE_MEMBER_POS_Z] - w[PE_RE_MEMBER_POS_Z])};
    int first_lit = 1;
    for (int i = 0; i < 16; i++) if (s_at[i].of == run && s_at[i].hole.burns) first_lit = 0;
    const PeRe2HoleStep did = pe_re2_hole_step(&k->hole, &v, rnd, run);
    unsigned first = 0;
    const PeReBattleRules *rules = pe_re_battle_rules("re2");
    const int bank = rules && rules->battle_sounds ? rules->battle_sounds(TENTACLE, &first) : -1;
    if (did.sounds && bank >= 0) pe_re_scd_enemy_sound(run, bank, first + 5);
    if (did.burns && first_lit && bank >= 0) pe_re_scd_enemy_sound(run, bank, first + 8);
    if (did.lands && reaches(run, host, slot)) {
        k->hole.hit = k->struck = 1;
        if (bank >= 0) pe_re_scd_enemy_sound(run, bank, first);
    }
    for (int part = 0; did.smokes && part < PE_RE2_TENTACLE_PARTS; part++)
        pe_re_scd_enemy_blood(run, slot, part, did.smokes == 1 ? SMOKE_BIG : SMOKE_SMALL, k->hole.dir);
    if (did.over) k->over = 1, run->em_hidden = (uint16_t)(run->em_hidden | 1u << slot);
    PeReShape *shape = &run->em_shape[slot];
    if (k->hole.burns) {
        shape->on = 1, shape->whole = (int16_t)(k->hole.size ? k->hole.size : 1);
        for (int part = 0; part < PE_RE2_TENTACLE_PARTS; part++)
            shape->tinted |= 1u << part, memset(shape->rgb[part], k->hole.rgb, sizeof shape->rgb[part]);
    }
    run->em_lies[slot][0] = OUT_OF_THE_WALL;
    w[PE_RE_MEMBER_CDIR_Y] = (int16_t)k->hole.dir;
    run->em_routine[slot].move = (uint8_t)k->hole.move, run->em_routine[slot].move_cnt = (uint8_t)k->hole.frame;
    pe_re_scd_routine_frame(run, host, slot, (unsigned)k->hole.move, 30);
    return 1;
}

/* The session's frame: those that struck her, and those that are burnt */
void pe_re2_holes_after(PeReSession *s) {
    PeReEnemyPlacement list[PE_RE_ENEMIES_MAX];
    int n = -1;
    for (int slot = 0; slot < 16; slot++) {
        Hole *k = &s_at[slot];
        if (k->of != &s->run || k->generation != s->run.em_generation[slot]) continue;
        if (k->struck) {
            const int16_t *w = s->run.works[2 + slot];
            k->struck = 0;
            pe_re_session_struck(s, PE_RE2_HOLE_DAMAGE, w[PE_RE_MEMBER_POS_X], w[PE_RE_MEMBER_POS_Z]);
        }
        if (!k->over) continue;
        k->over = 0;
        if (n < 0) n = pe_re_session_enemies(s, list, PE_RE_ENEMIES_MAX);
        for (int i = 0; i < n; i++) if (list[i].slot == slot) pe_re_session_beaten(s, (uint8_t)slot, list[i].killed_flag);
        s->run.em_dead[slot] = 1;
    }
}
