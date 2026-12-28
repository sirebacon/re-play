/* Two of RE2's enemies that change in front of the player before they fight: adult G in 3-03 and 3-09, and G's third
 * form in 5-09's second scenario. RE-Play's own code, written to the behaviour of EM28.C (Em28_mv08) and EM33.C
 * (Em33_Mv_tojo00 to 30), a reference only. pe_re_scd.c's stand-ins call them, a frame at a time; their bodies change
 * in pe_re_shape_re2.c. PeReEnemyRoutine.step is RE2's own step. */
#include <math.h>
#include <stdlib.h>

#include "pe_imp_room.h"
#include "pe_re_game_re2.h"

enum { ROUTINE_OVER = 0xFF };

/* Joint_move: a frame of its move, `late` how fast it eases out of the pose before (Late_flg; Hokan_flg counts the
 * frames of it left). 1 as the move ends. */
static int plays(PeReScdRun *run, const PeReScdHost *host, int slot, unsigned move, unsigned frames, unsigned late) {
    PeReEnemyRoutine *r = &run->em_routine[slot];
    PeReSceneMotion *m = &run->scene[slot];
    const int over = pe_re_scd_routine_frame(run, host, slot, move, frames);
    if (!(m->direct && !m->routine)) m->ease = (uint16_t)(late * r->hokan), m->eased = run->ticks;
    if (r->hokan) r->hokan--;
    return over;
}

/* ---- adult G ---- */

enum { G_CURLED = 12, G_CURLED_FRAMES = 6, G_RISES = 13, G_RISES_FRAMES = 250, G_COUGHS = 5, G_WALKS = 1, G_BANK = 59, G_SOUNDS = 16, G_HEAVES = 5 };

/* its steps: Em28_mv08's own 0 to 5, then what it goes on with while the scene still has the player */
enum { G_GROWN = 5, G_YOUNG, G_COMES };

static void heave_waits(PeReScdRun *run, PeReEnemyRoutine *r) { r->timer = (uint8_t)((pe_re_esp_rnd(&run->esp) & 7) + 7); }

static void adult_g_step(PeReScdRun *run, const PeReScdHost *host, int slot, const PeReShapeHost *h) {
    const int16_t *w = run->works[2 + slot];
    PeReEnemyRoutine *r = &run->em_routine[slot];
    PeReShapeMotion *m = &run->em_shaping[slot];
    switch (r->step) {
    case 0: {                                              /* on its move's last frame, until the room lets it go */
        const int known = host && host->clip_frames ? host->clip_frames(host->ctx, (unsigned)slot, PE_RE_CLIP_OWN, G_CURLED) : 0;
        r->hokan = 0, r->move_cnt = (uint8_t)((known > 0 && known < 256 ? known : G_CURLED_FRAMES) - 1);
        plays(run, host, slot, G_CURLED, G_CURLED_FRAMES, 0);
        r->hokan = 7, m->t0 = 0, m->m0 = G_HEAVES, heave_waits(run, r);
        if (w[PE_RE_MEMBER_SCE_FREE0] & 1) r->step = 1;
        return;
    }
    case 1:
        if (r->timer--) return;
        r->step = 2;
        pe_re_scd_enemy_sound(run, G_BANK, G_SOUNDS + 8), pe_re2_shape_adult_g_glances(m, h);
        return;
    case 2:                                                /* it heaves, six times over */
        if (!plays(run, host, slot, G_CURLED, G_CURLED_FRAMES, 0x200)) return;
        r->step = 1, heave_waits(run, r);
        if (m->m0--) return;
        r->step = 3, r->timer = 120, m->t2 = 0;
        pe_re_scd_enemy_sound(run, G_BANK, G_SOUNDS + 9), pe_re2_shape_adult_g_looks_ahead(m);
        return;
    case 3:                                                /* and grows */
        m->t0++, r->hokan = 0x30;
        plays(run, host, slot, G_CURLED, G_CURLED_FRAMES, 0x40);
        if (r->timer--) return;
        r->step = 4, r->move_cnt = 0, r->hokan = 0x3F;
        return;
    case 4:
        m->t0++;
        r->step = (uint8_t)(r->step + plays(run, host, slot, G_RISES, G_RISES_FRAMES, 0x40));
        if (m->t0 & 0x10) pe_re2_shape_adult_g_glances(m, h);
        return;
    default:
        pe_re2_shape_adult_g_grown(&run->em_shape[slot], m);
        run->em_ready[slot] = 1;
        r->step = G_YOUNG, r->timer = 120, r->move_cnt = 0, r->hokan = 0x3F;
    }
}

/* Grown, it has room before it and so coughs up young (Em28_mv06: 121 frames), then walks to the player (Em28_mv01),
 * faster while it is out of the camera's area. The fight brings the young itself. */
static void adult_g_comes(const PeImpRoomLogic *l, PeReScdRun *run, const PeReScdHost *host, int slot, int16_t spd[3]) {
    enum { FRAMES = 120 };
    const int16_t *w = run->works[2 + slot], *pl = run->works[0];
    PeReEnemyRoutine *r = &run->em_routine[slot];
    PeReShapeMotion *m = &run->em_shaping[slot];
    spd[0] = spd[1] = spd[2] = 0;
    if (r->step == G_YOUNG) {
        if (plays(run, host, slot, G_COUGHS, FRAMES, 0x40)) r->hokan = 0x3F;
        if (r->timer--) return;
        r->step = G_COMES, r->move_cnt = 0, r->hokan = 0x3F, m->m1 = 0;
        return;
    }
    if (m->m1 >= 16)                                       /* (m1: Spd_x, the frame's before) */
        pe_re_scd_routine_turns(run, slot, pl[PE_RE_MEMBER_POS_X], pl[PE_RE_MEMBER_POS_Z], 8);
    if (m->m1 >= 11) pe_re_scd_routine_turns(run, slot, pl[PE_RE_MEMBER_POS_X], pl[PE_RE_MEMBER_POS_Z], 8);
    pe_re_scd_routine_travel(run, host, slot, G_WALKS, spd);
    plays(run, host, slot, G_WALKS, FRAMES, 0x40);
    if (!pe_re_in_camera_area(l, run, run->camera, w[PE_RE_MEMBER_POS_X], w[PE_RE_MEMBER_POS_Z])) spd[0] += 50;
    m->m1 = spd[0];
}

static void adult_g_enters(const PeImpRoomLogic *l, const PeReFlags *flags, PeReScdRun *run, const PeReScdHost *host,
                           int slot, const PeReShapeHost *h) {
    PeReEnemyRoutine *r = &run->em_routine[slot];
    PeReShape *s = &run->em_shape[slot];
    PeReShapeMotion *m = &run->em_shaping[slot];
    if (r->routine == ROUTINE_OVER) return;
    if (r->step > G_GROWN) {                               /* the field has it once the scene gives the player back */
        int16_t spd[3];
        if (!pe_re_flag(flags, PE_RE_FG_STOP, PE_RE_STOP_PAD_LOCK)) return;
        adult_g_comes(l, run, host, slot, spd), pe_re_scd_routine_goes(run, slot, spd);
        return;
    }
    if (!s->on) pe_re2_shape_adult_g_before(s, m);
    r->routine = 1;
    adult_g_step(run, host, slot, h);
    if (r->step > G_GROWN) return;
    pe_re2_shape_adult_g_grows(s, m, h);
    pe_re2_shape_adult_g_grew(s, m, h);
}

/* The same in the field, held to the room's walls, until it is near enough for its fight: the one that has grown, and
 * the one that is awake on a later visit (Type 1) */
int pe_re2_field_adult_g(PeReSession *s, const PeReScdHost *host, const PeRe2RoomCollision *room, PeReEnemyPlacement *e) {
    enum { RADIUS = 1300 };                                /* Atd[0].W, what Sca_ck_em holds it to the walls by */
    PeReEnemyRoutine *r = &s->run.em_routine[e->slot];
    int16_t *w = s->run.works[2 + e->slot], spd[3];
    if (e->kind != 0x28 || e->behaviour & 0x4000) return 0;
    if (w[PE_RE_MEMBER_TYPE] & 0xFFF ? r->step < G_YOUNG : 0) r->step = G_COMES, r->move_cnt = 0, r->hokan = 0x3F;
    if (r->step < G_YOUNG) return 0;
    adult_g_comes(s->logic, &s->run, host, e->slot, spd);
    e->dir = w[PE_RE_MEMBER_CDIR_Y];
    double x = e->x, z = e->z;
    const double a = e->dir * (acos(-1.0) / 2048);
    pe_imp_re2_slide_enemy(room, (unsigned)e->floor, &x, &z, cos(a) * spd[0] + sin(a) * spd[2], cos(a) * spd[2] - sin(a) * spd[0], RADIUS);
    w[PE_RE_MEMBER_POS_X] = e->x = (int16_t)lround(x), w[PE_RE_MEMBER_POS_Z] = e->z = (int16_t)lround(z);
    return 1;
}

/* ---- G's third form ---- */

enum { G3_HANGS = 10, G3_HANGS_FRAMES = 70, G3_UNFOLDS = 5, G3_UNFOLDS_FRAMES = 174, G3_STANDS = 6, G3_STANDS_FRAMES = 40, G3_BANK = 23 };
enum { TYPE_AWAKE = 1, TYPE_SCENE = 0x6002 };
/* its steps: Routine_2's 0 and 1, then 2's own (Routine_3) from UNFOLDS on, then 3's two frames */
enum { HANGS, MOVES, UNFOLDS = 0x10, STRAINS, STILL, STRAINS_ON, CLAW, ARM, EYE, OPENS, ARMS, SWELLS, SETTLES, TIPS, RESTS, LAST, OVER };
/* What its unfolding move marks for this (the high half of its frames' words): its claw opens from the first, its arm
 * from the second, its eye from the third, and it swells from the fourth */
enum { MARK_CLAW = 23, MARK_ARM = 49, MARK_EYE = 84, MARK_SWELLS = 105 };

static void g3_step(PeReScdRun *run, const PeReScdHost *host, int slot) {
    int16_t *w = run->works[2 + slot], spd[3];
    const int order = w[PE_RE_MEMBER_SCE_FREE0];
    PeReEnemyRoutine *r = &run->em_routine[slot];
    PeReShape *s = &run->em_shape[slot];
    PeReShapeMotion *m = &run->em_shaping[slot];
    const int shown = r->move_cnt;
    switch (r->step) {
    case HANGS:
        if (!r->routine) {
            w[PE_RE_MEMBER_SCE_FREE1] = 0, r->hokan = 0xF;
            pe_re_scd_routine_travel(run, host, slot, G3_HANGS, spd);
            plays(run, host, slot, G3_HANGS, G3_HANGS_FRAMES, 0x100);
        }
        if (order == 1) r->step = MOVES;
        return;
    case MOVES:
        pe_re_scd_routine_travel(run, host, slot, G3_HANGS, spd);
        plays(run, host, slot, G3_HANGS, G3_HANGS_FRAMES, 0x100);
        pe_re_scd_routine_goes(run, slot, spd);
        if (order == 2) r->step = UNFOLDS;
        if (shown == 35 || shown == 56) pe_re_scd_enemy_sound(run, G3_BANK, 0);   /* (its marks: Em_seq_sound) */
        return;
    case UNFOLDS: if (order == 3) r->step = STRAINS; return;
    case STRAINS:
        r->step = STILL, r->move_cnt = 0, r->hokan = 0xF, r->timer = 31;
        pe_re2_shape_g3_twitch(m, 1), m->t2 = 0; /* fall through */
    case STILL:
        pe_re2_shape_g3_unfolds(s, m, PE_RE2_G3_STRAINS);
        plays(run, host, slot, G3_UNFOLDS, G3_UNFOLDS_FRAMES, 0x100), r->move_cnt = 0;
        if (!--r->timer) r->step = STRAINS_ON;
        return;
    case STRAINS_ON:
        pe_re2_shape_g3_unfolds(s, m, PE_RE2_G3_STRAINS);
        plays(run, host, slot, G3_UNFOLDS, G3_UNFOLDS_FRAMES, 0x200);
        if (shown == MARK_CLAW) r->step = CLAW, m->m0 = 0xFFF;
        return;
    case CLAW:
        plays(run, host, slot, G3_UNFOLDS, G3_UNFOLDS_FRAMES, 0x100);
        pe_re2_shape_g3_unfolds(s, m, PE_RE2_G3_CLAW_OPENS);
        if (shown == MARK_ARM) r->step = ARM, m->m0 = 0xFFF;
        return;
    case ARM:
        plays(run, host, slot, G3_UNFOLDS, G3_UNFOLDS_FRAMES, 0x100);
        pe_re2_shape_g3_unfolds(s, m, PE_RE2_G3_ARM_OPENS);
        if (shown == MARK_EYE) r->step = EYE;
        return;
    case EYE: if (pe_re2_shape_g3_unfolds(s, m, PE_RE2_G3_EYE_OPENS)) r->step = OPENS; return;   /* its move waits */
    case OPENS:
        if (pe_re2_shape_g3_unfolds(s, m, PE_RE2_G3_OPENS)) r->step = ARMS;
        plays(run, host, slot, G3_UNFOLDS, G3_UNFOLDS_FRAMES, 0x100);
        return;
    case ARMS:
        pe_re2_shape_g3_unfolds(s, m, PE_RE2_G3_ARMS_OPEN);
        plays(run, host, slot, G3_UNFOLDS, G3_UNFOLDS_FRAMES, 0x100);
        if (shown == MARK_SWELLS) r->step = SWELLS;
        return;
    case SWELLS:
        if (pe_re2_shape_g3_unfolds(s, m, PE_RE2_G3_SWELLS)) r->step = SETTLES;
        plays(run, host, slot, G3_UNFOLDS, G3_UNFOLDS_FRAMES, 0x100);
        return;
    case SETTLES:
        pe_re2_shape_g3_unfolds(s, m, PE_RE2_G3_SETTLES);
        if (!plays(run, host, slot, G3_UNFOLDS, G3_UNFOLDS_FRAMES, 0x100)) return;
        r->step = TIPS, r->move_cnt = 0, r->hokan = 0xF;
        pe_re_scd_enemy_sound(run, G3_BANK, 11);
        return;
    case TIPS:
        pe_re2_shape_g3_unfolds(s, m, PE_RE2_G3_TIPS_GROW);
        if (plays(run, host, slot, G3_STANDS, G3_STANDS_FRAMES, 0x100)) r->step = RESTS, r->timer = 30;
        return;
    case RESTS: if (!--r->timer) w[PE_RE_MEMBER_SCE_FREE1] = 1, r->step = LAST; return;
    case LAST: r->step = OVER; return;
    default:
        w[PE_RE_MEMBER_TYPE] &= 0xFF;
        pe_re2_shape_g3_unfolded(s, m);
        run->em_ready[slot] = 1;
        pe_re_scd_routine_end(run, slot);
    }
}

static void g3_enters(PeReScdRun *run, const PeReScdHost *host, int slot, const PeReShapeHost *h) {
    const int16_t *w = run->works[2 + slot], *pl = run->works[0];
    const int type = (uint16_t)w[PE_RE_MEMBER_TYPE];
    PeReEnemyRoutine *r = &run->em_routine[slot];
    PeReShape *s = &run->em_shape[slot];
    if (r->routine == ROUTINE_OVER || type == TYPE_AWAKE || type == TYPE_SCENE) return;
    if (!s->on) pe_re2_shape_g3_curled(s, &run->em_shaping[slot]);
    g3_step(run, host, slot);
    if (!r->routine) r->routine = 1;
    /* Goto00_ck: which way it would turn to the player, 0 once it faces her */
    const int to = (int)lround(atan2(w[PE_RE_MEMBER_POS_Z] - pl[PE_RE_MEMBER_POS_Z], pl[PE_RE_MEMBER_POS_X] - w[PE_RE_MEMBER_POS_X]) *
                               (2048.0 / acos(-1.0)));
    const int off = (to - w[PE_RE_MEMBER_CDIR_Y]) & 0xFFF, side = off < 1 ? 0 : off > 0x7FF ? -1 : 1;
    /* its heart is still until it has unfolded (Heart_stop) */
    pe_re2_shape_g3_step(s, &run->em_shaping[slot], h, r->routine == ROUTINE_OVER || r->step >= TIPS, side);
}

int pe_re2_enemy_change(const PeImpRoomLogic *l, const PeReFlags *flags, PeReScdRun *run, const PeReScdHost *host, int slot,
                        const PeReShapeHost *h) {
    const int16_t *w = run->works[2 + slot];
    if (w[PE_RE_MEMBER_ID] == 0x27 && (w[PE_RE_MEMBER_TYPE] & 0xFFF) == 1) {
        pe_re2_young_scene(run, host, slot);
        return 1;
    }
    if (w[PE_RE_MEMBER_ID] == 0x28) {
        if (!(w[PE_RE_MEMBER_TYPE] & 0xFFF)) adult_g_enters(l, flags, run, host, slot, h);   /* (1: awake, on a later visit) */
        return 1;
    }
    if (w[PE_RE_MEMBER_ID] != 0x33) return 0;
    g3_enters(run, host, slot, h);
    return 1;
}
