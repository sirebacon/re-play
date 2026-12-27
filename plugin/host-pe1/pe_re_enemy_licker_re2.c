#include "pe_re_enemy_internal.h"
#include "pe_re_enemy_limbs_re2.h"
#include "pe_enemy_licker2_death_re2.h"
#include "pe_mod_api.h"

static PeRe2LickerDeath deaths[PE_ENEMY_FOES];

/* Em22_Die, Em24_Die: wall and ceiling falls already run through the climber. */
int pe_enemy_licker_lives(Foe *f, int damage, int hp) {
    if ((f->kind != 0x22 && f->kind != 0x24) || damage < hp || pe_enemy_climb_aloft(f)) return 0;
    PeRe2LickerDeath *d = &deaths[f - pe_enemy_foes()];
    const int player = g_PlayerEntity ? g_PlayerEntity->rot_y : f->facing + 0x800;
    if (f->kind == 0x22) pe_re2_licker_death_begin(d, f->facing, player, -500);
    else pe_re2_licker2_death_begin(d, f->facing, player, -500);
    if (!pe_enemy_joined_has(f, "off", 1, d->move) || !pe_enemy_joined_has(f, "off", 1, 11)) return 0;
    return f->dying = 1;
}

int pe_enemy_licker_death(Foe *f) {
    PeRe2LickerDeath *d = &deaths[f - pe_enemy_foes()];
    if (f->dying == 1) {
        f->dying = 2;
        pe_enemy_foe_sound(f, 8);
        pe_enemy_foe_blood(f, f->habit->blood, f->habit->bleed, 0);
    }
    const PeImpMove *m = pe_enemy_source_move(f, 1, d->move);
    if (m) pe_enemy_off_shows(f, d->move, d->frame);
    if (!m || pe_re2_licker_death_step(d, (int)m->frames)) {
        const int me = pe_enemy_cur_index();
        pe_enemy_ctl()->set_death_pose(me, 1);
        pe_enemy_ctl()->defeat(me);
    }
    return 1;
}
