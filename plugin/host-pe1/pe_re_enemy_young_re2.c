#include <math.h>
#include "pe_re_enemy_internal.h"
#include "pe_enemy_young_birth_re2.h"
#include "pe_enemy_young_walk_re2.h"
#include "pe_enemy_young_death_re2.h"
#include "pe_enemy_battle_api.h"
#include "pe_re_stage.h"
#include "pe_mod_api.h"
#include "re_play_api.h"

typedef struct {
    PeRe2YoungBirth birth;
    PeYoungWalk walk;
    PeYoungDeath death;
    int parent, facing;
} Young;

static Young young[PE_ENEMY_FOES];

static int roll(void) { return (int)(pe_enemy_rnd() * 256) & 255; }

/* EM28.C Em28_mv06: the parent calls the young during its own move 5. */
void pe_enemy_young_call(Foe *parent, int age, const PeEnemyBattleApi *battle, const char *pack) {
    Foe *foes = pe_enemy_foes();
    PeEnemyBattleFoe roster[PE_ENEMY_FOES];
    const int total = battle->foes(roster, PE_ENEMY_FOES);
    int count = 0, facing;
    for (int i = 0; i < total; ++i)
        if (roster[i].alive == 1) ++count;
    if (!pe_re2_young_call(age, count, parent->facing, roll, &facing)) return;
    const int index = battle->join(pack, -1, parent->x, parent->z);
    if (index < 0 || index >= PE_ENEMY_FOES || !foes[index].used || foes[index].kind != 0x27) return;
    Foe *child = &foes[index];
    Young *y = &young[index];
    y->parent = pe_enemy_cur_index();
    y->facing = facing;
    pe_re2_young_birth_begin(&y->birth);
    child->newborn = 1;
    child->dmg.hidden_parts = y->birth.hidden;
    child->grip.size = y->birth.size;
}

static void crush(Foe *f) {
    const PeRePlayApi *api = pe_service_get(RE_PLAY_SERVICE, RE_PLAY_SERVICE_VERSION);
    pe_enemy_foe_blood(f, 0x81FA0, 0, roll() << 4);
    pe_enemy_foe_blood(f, 0x817D0, 0, roll() << 4);
    pe_enemy_foe_blood(f, 0x817D0, 0, roll() << 4);
    if (api && api->struct_size >= offsetof(PeRePlayApi, battle_shake) + sizeof api->battle_shake && api->battle_shake) {
        api->battle_shake(0, 1, 255, 255, 0);
        api->battle_shake(1, 5, 80, 80, 0);
    }
    pe_enemy_young_fatal(f, 0);
}

/* EM27.C Em27_mv04 and the crush checks enter Em27_Die without a weapon hit. */
static void begin_death(Foe *f, int speed, int weapon) {
    PeYoungDeath *d = &young[pe_enemy_cur_index()].death;
    pe_re2_young_death_begin(d, speed, weapon, roll());
    f->dying = 2;
    pe_enemy_restart(f, pe_enemy_find_anim(f->pack, "young_down"), 1);
    pe_enemy_set_frame(roll() & 7);
    pe_enemy_foe_sound(f, 3);
    pe_enemy_foe_blood(f, 0x817D0, 0, 0);
}

void pe_enemy_young_fatal(Foe *f, int speed) {
    begin_death(f, speed, 1);
}

/* EM27.C Em27_mv06: follow part 4 in its own axes, fall, then grow on the floor. */
int pe_enemy_young_step(Foe *f) {
    if (f->kind != 0x27 || !f->newborn) return 0;
    Young *y = &young[pe_enemy_cur_index()];
    PeRe2YoungBirth *b = &y->birth;
    const PeEnemyFoeView *view = pe_enemy_cur_view();
    const PeEnemyControlApi *ctl = pe_enemy_ctl();
    const Foe *parent = &pe_enemy_foes()[y->parent];
    if (b->phase == PE_YOUNG_ATTACHED && (!parent->used || parent->kind != 0x28)) b->phase = PE_YOUNG_FALLING;
    const int attached = b->phase == PE_YOUNG_ATTACHED;
    const int crushable = view->aya_dist * f->per < 400 && pe_re_stage_player_running();
    const PeYoungMotion motion = pe_re2_young_birth_step(b, b->height, crushable, roll);
    if (attached) {
        const double local[3] = {motion.offset[0] / f->per, motion.offset[1] / f->per, motion.offset[2] / f->per};
        double at[3];
        if (!ctl->bone_point(y->parent, 4, local, at)) {
            pe_enemy_go(at[0] - f->x, at[2] - f->z);
            if (f->actor) b->height = (int)lround((f->actor->pos_y / 65536.0 - at[1]) * f->per);
        }
        pe_enemy_face(f, y->facing);
    } else {
        pe_enemy_go(motion.dx / f->per, motion.dz / f->per);
        if (motion.turn) pe_enemy_face(f, (f->facing + motion.turn) & 0xFFF);
    }
    f->dmg.hidden_parts = b->hidden;
    f->grip.size = b->size;
    f->newborn = 2;
    ctl->set_lift(pe_enemy_cur_index(), (int)lround(b->height / f->per));
    if (motion.sound >= 0) pe_enemy_foe_sound(f, motion.sound);
    if (b->phase == PE_YOUNG_CRUSHED) {
        f->newborn = 0;
        crush(f);
        return 1;
    }
    if (b->phase == PE_YOUNG_READY) {
        f->newborn = 0;
        pe_enemy_idle(f);
        return 1;
    }
    const char *name = b->move == 12 ? "young_attached" : b->move == 11 ? "young_birth" : "young_down";
    pe_enemy_play(f, pe_enemy_find_anim(f->pack, name), 1);
    return 1;
}

/* Em27_mv01, Em27_mv02, Em27_mv05 and Em27_mv07. The grip controller takes over at contact. */
int pe_enemy_young_walk(Foe *f, int way, int may) {
    Young *y = &young[pe_enemy_cur_index()];
    const PeEnemyFoeView *view = pe_enemy_cur_view();
    if (f->state != ST_ABOUT) {
        pe_re2_young_walk_begin(&y->walk);
        f->state = ST_ABOUT;
    }
    const int distance = (int)(view->aya_dist * f->per);
    if (distance < 400 && pe_re_stage_player_running() && y->walk.routine != 2) {
        crush(f);
        return 0;
    }
    const int facing = f->facing;
    const PeYoungStep step = pe_re2_young_walk_step(&y->walk, distance, view->aya_bearing, way, facing,
                                                    may && !f->grip.rest, view->clip_done, roll);
    const char *name = step.move == 0 ? "young_walk" : step.move == 1 ? "young_pause" :
                       step.move == 2 ? "young_jump" : step.move == 3 ? "grip_drop" : "young_rush";
    const int clip = pe_enemy_find_anim(f->pack, name);
    if (clip >= 0) pe_enemy_play(f, clip, step.move < 2);
    if (step.turn) pe_enemy_face(f, (facing + step.turn) & 0xFFF);
    if (step.move == 13) pe_enemy_step_travel(f);
    else if (step.speed) {
        const int heading = step.move == 0 ? step.direction : f->facing;
        const double angle = heading * PE_ENEMY_PI / 2048;
        pe_enemy_go(sin(angle) * step.speed / f->per, cos(angle) * step.speed / f->per);
    }
    if (step.move == 2 || step.move == 3) pe_enemy_ctl()->set_lift(pe_enemy_cur_index(), (int)lround(y->walk.height / f->per));
    return step.grip && pe_enemy_start_grip(f);
}

int pe_enemy_young_death(Foe *f) {
    Young *y = &young[pe_enemy_cur_index()];
    PeYoungDeath *d = &y->death;
    if (f->dying == 1) {
        const int weapon = pe_enemy_weapon_on(f);
        begin_death(f, f->state == ST_ABOUT ? y->walk.speed : 80, weapon);
        f->gripping = 0;
        if (d->effect) pe_enemy_foe_blood(f, d->effect, 0, 0);
    }
    int travel, splash;
    const int done = pe_re2_young_death_step(d, !d->shrinking ? roll() : 0, &travel, &splash);
    if (travel) pe_enemy_step_along(f, travel / f->per);
    if (f->lift > 0) pe_enemy_ctl()->set_lift(pe_enemy_cur_index(), (int)fmax(0, f->lift - 100 / f->per));
    if (d->dead_frames == 1) pe_enemy_restart(f, pe_enemy_find_anim(f->pack, "young_down"), 1);
    if (d->move != 9) pe_enemy_play(f, pe_enemy_find_anim(f->pack, d->move == 10 ? "young_flat" : "young_birth"), 1);
    if (splash) {
        const int16_t offset[] = {(int16_t)(64 + (roll() >> 1)), 200, (int16_t)(64 - (roll() >> 1))};
        pe_enemy_g5_burst(f, 0x805F4, roll() << 4, 0, offset);
    }
    if (done) {
        pe_enemy_ctl()->set_death_pose(pe_enemy_cur_index(), 1);
        pe_enemy_ctl()->defeat(pe_enemy_cur_index());
    }
    return 1;
}

void pe_enemy_young_tint(const Foe *f) {
    const PeYoungDeath *d = &young[f - pe_enemy_foes()].death;
    pe_enemy_body_tint(d->rgb);
}

int pe_enemy_young_scale(const Foe *f, int axis) {
    const PeYoungDeath *d = &young[f - pe_enemy_foes()].death;
    return axis == 1 ? (d->height > 0 ? d->height : 0) : d->width;
}
