/* The room's walls between Aya and a foe, for her guns: RE2 looks along a line from the player's neck to over the
 * foe's first body at the height of its neck, both to pick what to shoot at and for each shot (PL_WEP.C), and passes
 * over a foe with a wall of the SCA_WEP class in it (SCA.C Sca_ck_line, with heights: over a counter is clear). */
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include "pe_mod_api.h"
#include "re_play_api.h"
#include "pe_re_stage.h"
#include "pe_re_enemy_internal.h"

/* The part each kind's own code names its neck (Neck_no in its EMxx.C); -1: none known */
static int neck_part(int kind) {
    if (kind >= 0x10 && kind <= 0x1F) return 8;                    /* EM10.C */
    switch (kind) {
    case 0x20: return 2;
    case 0x21: case 0x22: case 0x24: case 0x25: return 8;
    case 0x23: case 0x2B: return 5;
    case 0x26: case 0x27: case 0x29: case 0x2F: case 0x3A: case 0x3B: return 0;
    case 0x28: return 4;
    case 0x2A: case 0x2E: return 9;
    case 0x30: case 0x31: case 0x33: case 0x37: return 3;
    case 0x34: return 26;
    case 0x36: return 1;
    default: return -1;
    }
}

/* Its neck's height in room units above its floor, in its think (bone_point answers only there) */
void pe_enemy_neck_step(Foe *f) {
    static const double none[3] = {0, 0, 0};
    const PeEnemyControlApi *ctl = pe_enemy_ctl();
    const int part = neck_part(f->kind);
    double at[3];
    if (part >= 0 && f->actor && !ctl->bone_point(pe_enemy_cur_index(), part, none, at))
        f->neck_up = (f->actor->pos_y / 65536.0 - at[1]) * f->per;
    else
        f->neck_up = -f->box[0][1] * f->per;                       /* its first body's centre */
}

/* 1 when a wall stops Aya's shot at it. Where no room is held, or it isn't known, nothing does. */
int pe_enemy_walled(const Foe *f) {
    const PeRePlayApi *api = pe_service_get(RE_PLAY_SERVICE, RE_PLAY_SERVICE_VERSION);
    const FieldActor *aya = g_PlayerEntity;
    double at[2];
    if (!aya || !f->used || !f->actor || !api ||
        api->struct_size < offsetof(PeRePlayApi, battle_shot_blocked) + sizeof api->battle_shot_blocked || !api->battle_shot_blocked)
        return 0;
    pe_enemy_hit_centre(f, at);
    return api->battle_shot_blocked(aya->pos_x / 65536.0, aya->pos_z / 65536.0, pe_re_stage_aya_neck_up(), at[0], at[1],
                                    f->neck_up) == 1;
}

/* What throws it, or carries it as it falls, ends at a wall (SCA.C Sca_ck_em, at the end of its frame) */
enum { ZOMBIE_RADIUS = 500 };        /* Em10_Init: Atd[0].W */
void pe_enemy_go_by_walls(const Foe *f, double dx, double dz) {
    double step[2] = {dx, dz};
    pe_re_stage_battle_slide(f->x, f->z, ZOMBIE_RADIUS, step);
    pe_enemy_go(step[0], step[1]);
}
