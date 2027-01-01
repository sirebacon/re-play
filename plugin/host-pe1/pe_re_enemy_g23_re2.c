/* G's second form (EM31) and third (EM33) in a battle: pe_enemy_g2_re2.h's and pe_enemy_g3_re2.h's rules on the
 * controller of pe_re_enemy_rules.c. That one starts, times and ends their attacks and their flinches, and asks
 * here for the rest: how they walk, turn, back off and jump, what they do next, and when a move of theirs lands. */
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pe_mod_api.h"
#include "re_play_api.h"
#include "pe_re_stage.h"
#include "pe_re_scd.h"
#include "pe_re_clips.h"
#include "pe_imp.h"
#include "pe_imp_enemy.h"
#include "pe_enemy_g2_re2.h"
#include "pe_enemy_g3_re2.h"
#include "pe_re_enemy_internal.h"

#define MOD_ID PE_ENEMY_MOD_ID
#define PE_PI PE_ENEMY_PI
#define FOES PE_ENEMY_FOES
#define s_ctl pe_enemy_ctl()
#define s_cur pe_enemy_cur_index()
#define s_v pe_enemy_cur_view()
#define rnd pe_enemy_rnd
#define pack_anim pe_enemy_find_anim

enum { G2 = 0x31, G3 = 0x33 };
enum { WIDTH = 900, WIDEST = 1100 };        /* G2's body, before its roar and after */
enum { RUN_FRAMES = 20, RUN_FALL = 10, RUN_FIRST = 4, WALKS = 74 };   /* RE2's player: her run, her walk's pace */

/* What each has beside its Foe, by its number in the battle */
typedef struct {
    int easy;
    PeG2 g2;
    PeG3 g3;
    PeG3Jump jump;
    PeG3Death death;
    double mended;                  /* the part of a point of its life still owed */
    int skip;                       /* G2: the frame its next move starts from */
    int fixed;                      /* G2: this move goes on whatever hits it */
    int feint, go_on, half, width;  /* G2: its swing is a feint; a move goes on into the next; its hurried swing
                                     * has been thrown again; its body's width */
    int left, step, rests;          /* frames of backing off or turning left, and its turn each; G3: its pause after
                                     * a combo or a catch */
    int seen;                       /* where she was the frame before is known */
    double ax, az;
    int running;                    /* frames she has run for */
    int foot, nearing;              /* her foot fell this frame; she comes toward it */
    PeBody body;
    int death_frame;                /* G2: of its death */
} Own;
static Own s_own[FOES];

static Own *own_of(const Foe *f) { return &s_own[f - pe_enemy_foes()]; }
static int ours(const Foe *f) { return f->kind == G2 || f->kind == G3; }
static int turn_diff(int from, int to) { return ((to - from + 0x800) & 0xFFF) - 0x800; }
static const PeRePlayApi *re_api(void) { return pe_service_get(RE_PLAY_SERVICE, RE_PLAY_SERVICE_VERSION); }

/* Snd_se_enem and Pad_vib_set1 */
static void cry(const Foe *f, int n) {
    const PeRePlayApi *api = re_api();
    if (api && api->struct_size >= offsetof(PeRePlayApi, battle_sound) + sizeof api->battle_sound && api->battle_sound)
        api->battle_sound((unsigned)f->kind, (unsigned)n);
}
static void shake(int frames, int power) {
    const PeRePlayApi *api = re_api();
    if (api && api->struct_size >= offsetof(PeRePlayApi, battle_shake) + sizeof api->battle_shake && api->battle_shake)
        api->battle_shake(1, frames, power, power, 0);
}

static EnemyCombatant *core_of(const Foe *f) { return f->actor ? (EnemyCombatant *)f->actor->state : NULL; }
static int full_life(const Foe *f) {
    const int easy = own_of(f)->easy;
    return f->kind == G2 ? (easy ? 600 : 700) : easy ? 750 : 900;
}
/* Its life as RE2 counts it */
static int life_of(const Foe *f) {
    const EnemyCombatant *core = core_of(f);
    const int cap = s_v->hp_max;
    return core && cap > 0 && core->hpAlive > 0 ? (int)ceil((double)core->hpAlive * full_life(f) / cap) : 0;
}
static int same_way(const Foe *f) { return pe_enemy_her_along(f->facing); }   /* (Cdir_ck) */
static int reeling(void) { return pe_enemy_player_state() != PE_RE_PLAYER_FREE; }

/* ---- its moves on the ground ---- */

/* How far its move `move` goes on frame n, along its facing and to its side, turned by it (Spd_get, Add_speedXZ) */
static int steps(const Foe *f, unsigned move, int n, double d[2]) {
    char why[120], asset[PE_IMP_ID_MAX], moves[PE_IMP_ID_MAX];
    d[0] = d[1] = 0;
    if (pe_imp_enemy_kind_asset("re2", (unsigned)f->kind, asset, sizeof asset) ||
        snprintf(moves, sizeof moves, "%s/own", asset) >= (int)sizeof moves) return 0;
    const PeImpAnimation *a = pe_re_clips(pe_enemy_import_store(), moves, why, sizeof why);
    if (!a || move >= a->moves || !a->move[move].speed || n < 0 || n >= (int)a->move[move].frames) return 0;
    for (int c = 0; c < 2; c++) d[c] = a->move[move].speed[3 * n + 2 * c] - (n ? a->move[move].speed[3 * (n - 1) + 2 * c] : 0);
    return 1;
}
static void along(const Foe *f, const double d[2], double out[2]) {
    const double yaw = f->facing * 2 * PE_PI / 4096.0;
    out[0] = (sin(yaw) * d[0] - cos(yaw) * d[1]) / f->per, out[1] = (cos(yaw) * d[0] + sin(yaw) * d[1]) / f->per;
}
static double travels(const Foe *f, unsigned move, int n, double out[2]) {
    double d[2];
    steps(f, move, n, d), along(f, d, out);
    return d[0];
}
void pe_enemy_goes_part(const Foe *f, unsigned move, int n, double ahead, double aside, double more, double out[2]) {
    double d[2];
    steps(f, move, n, d);
    d[0] = d[0] * ahead + more, d[1] *= aside;
    along(f, d, out);
}
static void goes(const Foe *f, unsigned move, int n, int way) {
    double d[2];
    travels(f, move, n, d);
    pe_enemy_go(way * d[0], way * d[1]);
}
void pe_enemy_goes_by(const Foe *f, unsigned move, int n) { goes(f, move, n, 1); }
/* A clip the battle added has no travel of its own */
static void attack_goes(const Foe *f, int move, int count) {
    if (f->anim >= 0 && !f->pack->anim[f->anim].travel) goes(f, (unsigned)move & 0xFF, count, 1);
}

/* The way to Aya off its facing, round the room's corners (Root_ck) */
static int way_off(const Foe *f) {
    const PeImpRoomLogic *room = pe_re_stage_battle_room();
    double x, z, ax, az;
    int wx, wz;
    if (!room || pe_re_stage_battle_point(1, s_v->x, s_v->z, &x, &z) || pe_re_stage_battle_point(1, s_v->aya_x, s_v->aya_z, &ax, &az) ||
        !pe_re_scd_way(room, (int)x, (int)z, (int)ax, (int)az, &wx, &wz) || (wx == (int)x && wz == (int)z))
        return s_v->aya_bearing;
    return turn_diff(f->facing, (int)lrint(atan2(wx - x, wz - z) * 4096.0 / (2 * PE_PI)) & 0xFFF);
}

static int stride_clip(const Foe *f, int low) {
    const int clip = pack_anim(f->pack, low ? "low_stride" : "stride");
    return clip >= 0 ? clip : f->pack->role[PE_ANIM_WALK];
}
static int low_of(const Foe *f) { return f->kind == G2 ? own_of(f)->g2.stage == PE_G2_LAST : own_of(f)->g3.roused; }
static unsigned stride_of(const Foe *f) {
    return f->kind == G2 ? (low_of(f) ? PE_G2_LOW_STRIDE : PE_G2_STRIDE) : low_of(f) ? PE_G3_LOW_STRIDE : PE_G3_STRIDE;
}

static void walks(Foe *f, int turn) {
    const int clip = stride_clip(f, low_of(f)), off = way_off(f);
    if (f->state != ST_WALK || f->anim != clip) pe_enemy_restart(f, clip, 1), f->state = ST_WALK;
    pe_enemy_turn_by(f, f->facing + off, turn);
    goes(f, stride_of(f), (int)f->frame, 1);
}

/* A blow of its own lands: 1 if it did */
static int lands(Foe *f, int damage) { return pe_enemy_land(f, damage, 0, 1); }

/* ---- the second form ---- */

static PeG2Sees g2_sees(const Foe *f) {
    return (PeG2Sees){(int)(s_v->aya_dist * f->per), s_v->aya_bearing, pe_enemy_life200(), reeling(), own_of(f)->foot};
}

static void starts_at(Foe *f, int frame) {
    pe_enemy_set_frame(frame);
    f->frame = frame, f->travel_at = frame;
}

/* What `move` starts with, set as it starts */
static void g2_readies(Foe *f, int move, int feint) {
    Own *o = own_of(f);
    o->feint = feint, o->half = 0, o->fixed = move == PE_G2_GRAB || move == PE_G2_ROAR;
    o->skip = move == PE_G2_SWING && !feint && pe_enemy_life200() >= 61 ? 15 : move == PE_G2_REARS ? 1 : 0;
    if (move == PE_G2_ROAR) o->g2.stage = PE_G2_ROARS, f->flinch_count = 0, cry(f, 12);
}
/* Starts it: 0 when its pack lacks it */
static int g2_starts(Foe *f, int move) {
    if (!pe_enemy_start_move(f, move)) return 0;
    g2_readies(f, move, 0);
    return 1;
}

static int g2_roars_now(Foe *f) {
    Own *o = own_of(f);
    if (!pe_g2_roars(&o->g2, life_of(f))) return 0;
    pe_mod_log(MOD_ID, "battle: %s roars (life %d, time %d)", f->pack->name, life_of(f), o->g2.time_left);
    if (pack_anim(f->pack, "roar") >= 0) return 1;
    pe_g2_roared(&o->g2, life_of(f));   /* no clip for it */
    return 0;
}

static int g2_step(Foe *f, int may) {
    Own *o = own_of(f);
    const PeG2Sees s = g2_sees(f);
    int move;
    if (g2_roars_now(f) && g2_starts(f, PE_G2_ROAR)) return 2;
    if (f->state == ST_BACK_OFF) {
        move = pe_g2_backing(&o->g2, &s, --o->left, rnd);
        if (move >= 0 && may && g2_starts(f, move)) return 2;
        if (move == PE_G2_BACKS) {
            const int n = f->pack->anim[f->anim].frames, k = n - 1 - f->back_count++ % n;
            pe_enemy_set_frame(k);
            pe_enemy_turn_by(f, pe_enemy_want_facing(), 0x20);
            goes(f, stride_of(f), k, -1);
            return 1;
        }
        f->state = ST_IDLE;
    }
    move = pe_g2_choose(&o->g2, &s, may, rnd);
    if (move >= 0 && g2_starts(f, move)) return 2;
    if (move == PE_G2_BACKS) {
        f->state = ST_BACK_OFF, f->back_count = 0, o->left = 40;
        pe_enemy_restart(f, stride_clip(f, low_of(f)), 1);
        return 1;
    }
    walks(f, pe_g2_turn(&o->g2, way_off(f)));
    return 1;
}

/* its hand within reach, at either point along it (Em31_hand, L_pos_ckXZM) */
static int g2_hand(const Foe *f, const PeG2Claw *c) {
    for (int i = 0; i < 2; i++) {
        const double local[3] = {0, (i ? c->y1 : c->y0) / f->per, 0};
        double p[3];
        if (!s_ctl->bone_point(s_cur, PE_G2_HAND, local, p) &&
            hypot(p[0] - s_v->aya_x, p[2] - s_v->aya_z) * f->per < c->near) return 1;
    }
    return 0;
}

int pe_enemy_g2_during(Foe *f, int move, int count, int dist, int bearing, int life) {
    Own *o = own_of(f);
    if (o->skip) starts_at(f, count = o->skip), o->skip = 0;
    attack_goes(f, move, count);
    if (move == PE_G2_ROAR) {
        if (o->width < WIDEST) o->width += 5;
        f->flinch_count = 0;
        return PE_GO_ON;
    }
    if (move == PE_G2_THREAT) {
        const PeG2Sees s = g2_sees(f);
        int feint;
        if (count < 15) pe_enemy_turn_by(f, pe_enemy_want_facing(), 0x20);
        if (g2_roars_now(f)) {
            o->go_on = 1;
            g2_readies(f, PE_G2_ROAR, 0);
            return PE_G2_ROAR;
        }
        const int next = pe_g2_threat(&o->g2, &s, count, s_v->clip_done, o->nearing, &feint, rnd);
        if (next == PE_G2_THREAT) return PE_GO_ON;
        if (next < 0) return PE_STOP;
        o->go_on = 1;
        g2_readies(f, next, feint);
        return next;
    }
    if (o->feint) {
        return count < 18 ? PE_GO_ON : PE_STOP;
    }
    if (move == PE_G2_SWING) {
        if (count >= 6 && count < 19) {
            pe_enemy_turn_by(f, pe_enemy_want_facing(), 8);
            if (dist >= 3801 || abs(bearing) > 0x590) {
                o->go_on = 1;
                pe_g2_attacked(&o->g2, move, 1);
                return PE_STOP;
            }
        }
        if (count >= 40 && dist < 3000 && !o->half) {
            o->go_on = 1;
            return PE_G2_SWING_AGAIN;
        }
        if (count >= 40) o->half = 1;
    }
    if (move == PE_G2_REARS && count >= 10) {
        o->go_on = 1;
        return PE_G2_LUNGE;
    }
    const PeG2Claw *c = pe_g2_claw(move);
    if (!c) return PE_GO_ON;
    if (c->turn_all) pe_enemy_turn_by(f, pe_enemy_want_facing(), c->turn_all);
    if (!pe_g2_claw_open(c, count)) return PE_GO_ON;
    o->fixed = 1;
    pe_enemy_turn_by(f, pe_enemy_want_facing(), c->turn);
    if (move == PE_G2_SWING_AGAIN && abs(turn_diff(f->facing, pe_enemy_want_facing())) > 0x400) pe_enemy_face(f, (f->facing + 0x80) & 0xFFF);
    /* the second half of a swing can strike her while the first still has her reeling */
    const int free = !reeling() || (move == PE_G2_SWING_AGAIN && !o->half);
    if (life > 0 && free && g2_hand(f, c) && lands(f, c->damage)) o->half = 1;
    return PE_GO_ON;
}

void pe_enemy_g2_ended(Foe *f, int move) {
    Own *o = own_of(f);
    if (o->go_on) { o->go_on = 0; if (move == PE_G2_SWING) o->half = 0; return; }
    if (o->feint) { o->feint = 0, o->g2.pause = 15; return; }
    if (move == PE_G2_GRAB) o->g2.pause = f->blow_done ? 10 + (int)(rnd() * 8) : 15;   /* Em31_mv04 */
    else if (move == PE_G2_ROAR) {
        const EnemyCombatant *was = core_of(f);
        const int life = life_of(f), now = pe_g2_roared(&o->g2, life);
        if (was && now < life) core_of(f)->hpAlive = (int)lround((double)now * s_v->hp_max / full_life(f));
        pe_mod_log(MOD_ID, "battle: %s's last stage: life %d, was %d", f->pack->name, now, life);
    } else pe_g2_attacked(&o->g2, move, 0);
}

/* Em31_die00 */
int pe_enemy_g2_keeps(const Foe *f, int *full) {
    if (f->kind != G2) return 0;
    *full = full_life(f);
    return pe_g2_keeps(&own_of(f)->g2);
}

int pe_enemy_g2_death_ready(const Foe *f) { return f->kind == G2 && f->per > 0 && pack_anim(f->pack, "dying") >= 0; }

/* Em31_die00: move 10, with blood from its core and then its shoulder, and its cry */
int pe_enemy_g2_death(Foe *f) {
    Own *o = own_of(f);
    if (f->dying == 1) {
        f->dying = 2, f->holding = f->gripping = 0, o->death_frame = 0;
        pe_enemy_restart(f, pack_anim(f->pack, "dying"), 0);
    }
    const int clip = pack_anim(f->pack, "dying"), frames = clip >= 0 ? f->pack->anim[clip].frames : 0;
    if (o->death_frame >= frames) {
        s_ctl->set_death_pose(s_cur, 1);
        s_ctl->defeat(s_cur);
        return 1;
    }
    pe_enemy_set_frame(o->death_frame);
    const unsigned news = pe_g2_death_frame(o->death_frame++);
    const int way = (int)(rnd() * 4096);
    if (news & PE_G2_DEATH_CORE_BLEEDS) pe_enemy_foe_blood(f, rnd() < 0.5 ? 0xC00 : 0x10C00, PE_G2_CORE, way);
    if (news & PE_G2_DEATH_CRIES) cry(f, PE_G2_DEATH_CRY);
    if (news & PE_G2_DEATH_GUSHES) {
        pe_enemy_foe_blood(f, rnd() < 0.5 ? 0xC00 : 0x10C00, PE_G2_CORE, way);
        pe_enemy_foe_blood(f, rnd() < 0.5 ? 0x17B8 : 0x117B8, PE_G2_SHOULDER, (int)(rnd() * 4096));
    }
    return 1;
}

/* ---- the third form ---- */

static PeG3Sees g3_sees(const Foe *f) {
    return (PeG3Sees){(int)(s_v->aya_dist * f->per), s_v->aya_bearing, pe_enemy_life200(), same_way(f)};
}

/* (Arm_touch_ck) */
static int g3_touches(const Foe *f, int touch) {
    static const double none[3] = {0, 0, 0};
    const PeG3Touch *t = &pe_g3_touch[touch];
    double p[3];
    if (reeling() || pe_enemy_life200() <= 0 || s_ctl->bone_point(s_cur, t->part, none, p)) return 0;
    const double floor = f->actor ? f->actor->pos_y / 65536.0 : 0;
    return hypot(p[0] - s_v->aya_x, p[2] - s_v->aya_z) * f->per < t->near && fabs(p[1] - floor) * f->per < 3300;
}

/* EM33.C Em33_Die. A room battle builds these clips alongside the attack clips. */
static int death_clip(const Foe *f, int move) {
    switch (move) {
    case 4: return pack_anim(f->pack, "death_start");
    case 2: return pack_anim(f->pack, "death_run");
    case 17: return pack_anim(f->pack, "death_wall");
    case 18: return pack_anim(f->pack, "death_climb");
    case 19: return pack_anim(f->pack, "death_jump");
    case 15: return pack_anim(f->pack, "death_land");
    case 20: return pack_anim(f->pack, "death_exit");
    }
    return -1;
}

int pe_enemy_g3_death_ready(const Foe *f) {
    static const int moves[] = {4, 2, 17, 18, 19, 15, 20};
    if (f->kind != G3 || f->per <= 0) return 0;
    for (unsigned i = 0; i < sizeof moves / sizeof *moves; ++i)
        if (death_clip(f, moves[i]) < 0) return 0;
    return 1;
}

static void begin_g3_death(Foe *f, PeG3Death *d) {
    const PeImpRoomLogic *room = pe_re_stage_battle_room();
    double x, z;
    int area = -1;
    if (room && !pe_re_stage_battle_point(1, f->x, f->z, &x, &z))
        area = pe_re_scd_area(room, (int)x, (int)z, NULL);
    pe_g3_death_begin(d, area, f->facing);
    f->dying = 2;
    f->holding = f->gripping = 0;
    pe_enemy_restart(f, death_clip(f, d->move), 0);
    s_ctl->set_lift(s_cur, 0);
    cry(f, 10);
}

static int g3_sprays(void) { return (0x17E4 >> (int)(rnd() * 16)) & 1; }

static int g3_wall_ahead(const Foe *f) {
    double x, z;
    if (pe_re_stage_battle_point(1, f->x, f->z, &x, &z)) return 0;
    const double angle = f->facing * 2 * PE_PI / 4096.0;
    return pe_re_stage_blocked(x + 900 * sin(angle), z + 900 * cos(angle));
}

int pe_enemy_g3_death(Foe *f) {
    PeG3Death *d = &own_of(f)->death;
    if (f->dying == 1) {
        begin_g3_death(f, d);
        return 1;
    }
    const int move = d->move, frame = d->frame;
    const PeG3DeathFrame step = pe_g3_death_step(d, f->facing, move == 2 && g3_wall_ahead(f));
    if (step.turn) pe_enemy_face(f, (f->facing + step.turn) & 0xFFF);
    if (step.travel) goes(f, move, frame, 1);
    if (step.forward) pe_enemy_step_along(f, step.forward / f->per);
    if (step.restart) pe_enemy_restart(f, death_clip(f, d->move), 0);
    /* Hold the marked poses, including the last frame of the takeoff during the jump. */
    pe_enemy_set_frame(d->frame);
    s_ctl->set_lift(s_cur, (int)lround(d->lift / f->per));
    if (step.sound >= 0) cry(f, step.sound);
    /* Em33_Die: a rare spray on the ground, then blood from the two parts during the escape. */
    if (!d->airborne) {
        static const int parts[] = {24, 1, 3};
        if ((int)(rnd() * 16) == 15)
            pe_enemy_foe_blood(f, 0x11800, parts[pe_enemy_weapon_on(f) % 3], s_v->aya_bearing);
    } else if (d->lift <= 9999 && g3_sprays()) {
        pe_enemy_foe_blood(f, 0x52000, 1, s_v->aya_bearing);
        if (g3_sprays()) pe_enemy_foe_blood(f, 0x52000, 2, s_v->aya_bearing);
    }
    if (step.finished) {
        s_ctl->set_death_pose(s_cur, 1);
        s_ctl->defeat(s_cur);
    }
    return 1;
}

/* The areas it and she stand in, when the room is the one its jump is about */
static int g3_areas(const Foe *f, int *its, int *hers) {
    const PeImpRoomLogic *room = pe_re_stage_battle_room();
    double x, z;
    int n;
    if (!room || pack_anim(f->pack, "leap") < 0 || pack_anim(f->pack, "lands") < 0 ||
        pe_re_stage_battle_point(1, s_v->x, s_v->z, &x, &z)) return 0;
    *its = pe_re_scd_area(room, (int)x, (int)z, &n);
    if (n != PE_G3_AREAS || pe_re_stage_battle_point(1, s_v->aya_x, s_v->aya_z, &x, &z)) return 0;
    *hers = pe_re_scd_area(room, (int)x, (int)z, NULL);
    return 1;
}

static void g3_leaps(Foe *f) {
    Own *o = own_of(f);
    double x, z;
    pe_re_stage_battle_point(1, s_v->x, s_v->z, &x, &z);
    pe_g3_jump_begins(&o->jump, x, z);
    f->state = ST_LEAP;
    pe_enemy_restart(f, pack_anim(f->pack, "leap"), 0);
    s_ctl->spend_turn(s_cur);
    pe_mod_log(MOD_ID, "battle: %s jumps for the roof", f->pack->name);
}

int pe_enemy_g23_leap(Foe *f) {
    if (f->kind != G3) return 0;
    Own *o = own_of(f);
    PeG3Jump *j = &o->jump;
    const PeImpRoomLogic *room = pe_re_stage_battle_room();
    FieldActor *a = (FieldActor *)(uintptr_t)f->actor;
    double hx = 0, hz = 0, way[2];
    int box[4] = {0, 0, 0, 0};
    if (!room || !a || pe_re_stage_battle_point(1, s_v->aya_x, s_v->aya_z, &hx, &hz)) { pe_enemy_idle(f); return 1; }
    pe_re_scd_area_box(room, pe_g3_lands_in(pe_re_scd_area(room, (int)hx, (int)hz, NULL)), box);
    if (!box[0] && !box[2]) pe_re_scd_area_box(room, 0, box);   /* she is in no area: RE2 reads one off its table's end */
    const int count = (int)(f->frame * 30.0 / f->pack->fps);
    if (j->phase == PE_G3_CROUCHES) {
        const int to = (int)lrint(atan2(PE_G3_ROOF_X - j->x, PE_G3_ROOF_Z - j->z) * 4096.0 / (2 * PE_PI)) & 0xFFF;
        pe_enemy_turn_by(f, to, 0x80);
    }
    if (j->phase == PE_G3_LANDED) {
        if (s_v->clip_done) pe_g3_jump_ends(&o->g3, rnd), j->phase = PE_G3_OVER, pe_enemy_idle(f);
        return 1;
    }
    const int strides = (int)travels(f, PE_G3_STRIDE, count, way);
    const int changed = pe_g3_jump_step(j, count, j->phase == PE_G3_ON_ROOF ? strides : 0, hx, hz, (box[0] + box[2]) >> 1, (box[1] + box[3]) >> 1);
    if (changed) {
        switch (j->phase) {
        case PE_G3_RISES: case PE_G3_FALLS: cry(f, 6); break;
        case PE_G3_ON_ROOF: cry(f, 7); pe_enemy_restart(f, stride_clip(f, 0), 1); break;
        case PE_G3_CROUCHES_ABOVE:
            pe_enemy_restart(f, pack_anim(f->pack, "leap"), 0);
            pe_enemy_face(f, (int)lrint(atan2(j->to_x - j->x, j->to_z - j->z) * 4096.0 / (2 * PE_PI)) & 0xFFF);
            break;
        case PE_G3_LANDED:
            pe_enemy_restart(f, pack_anim(f->pack, "lands"), 0);
            pe_mod_log(MOD_ID, "battle: %s lands at %.0f, %.0f, Aya at %.0f, %.0f", f->pack->name, j->x, j->z, hx, hz);
            break;
        }
        if (j->phase == PE_G3_RISES || j->phase == PE_G3_ON_ROOF) shake(8, 0x64);
        if (j->phase == PE_G3_LANDED) shake(8, 0x8C);
    }
    if (j->turns_to_her) pe_enemy_face(f, (int)lrint(atan2(hx - j->x, hz - j->z) * 4096.0 / (2 * PE_PI)) & 0xFFF);
    if (pe_g3_jump_aloft(j)) a->flags |= 0x4000;   /* the game's own "not a target" */
    else a->flags &= ~0x4000;
    double x, z;
    /* over the room's walls: it goes there itself, not by a walk's step */
    if (j->phase != PE_G3_CROUCHES && !pe_re_stage_battle_point(0, j->x, j->z, &x, &z))
        a->pos_x = (s32)lround(x * 65536), a->pos_z = (s32)lround(z * 65536);
    s_ctl->set_lift(s_cur, (int)lround(-j->y / f->per));
    return 1;
}

/* Starts one of its moves */
static int g3_starts(Foe *f, int move) {
    Own *o = own_of(f);
    if (!pe_enemy_start_move(f, move)) return 0;
    if (move == PE_G3_ARM || move == PE_G3_ARM_LEFT) pe_g3_arm_begins(&o->g3, rnd);
    if (move == PE_G3_COMBO) {
        const int b = s_v->aya_bearing;
        o->g3.hit = o->g3.turns = 0;
        o->step = b > 0x20 ? 0x20 : b < -0x20 ? -0x20 : b;
    }
    return 1;
}

/* Its checks as it walks and after a turn: 2 when an attack or a jump starts, 1 a turn, 0 nothing */
static int g3_checks(Foe *f, int may, int turns) {
    Own *o = own_of(f);
    const PeG3Sees s = g3_sees(f);
    int its, hers;
    if (may) {
        const int waited = o->g3.pause[0] && o->g3.pause[1] && !o->g3.roused;
        const int move = pe_g3_choose(&o->g3, &s, rnd);
        if (waited) cry(f, 10);
        if (move >= 0 && g3_starts(f, move)) return 2;
    }
    if (turns && pe_g3_turns(&o->g3, &s, rnd)) {
        o->step = pe_g3_turn_begins(&o->g3, &s), o->left = 32;
        f->state = ST_BACK_OFF;
        pe_enemy_restart(f, stride_clip(f, low_of(f)), 1);
        return 1;
    }
    if (may && g3_areas(f, &its, &hers) && pe_g3_jumps(&o->g3, its, hers, life_of(f) < full_life(f) / 2, rnd)) {
        g3_leaps(f);
        return 2;
    }
    return 0;
}

static int g3_step(Foe *f, int may) {
    Own *o = own_of(f);
    if (f->state == ST_BACK_OFF) {                 /* turning on the spot, its walk at twice its pace */
        const int n = f->pack->anim[f->anim].frames;
        pe_enemy_face(f, (f->facing + o->step) & 0xFFF);
        pe_enemy_set_frame((f->back_count += 2) % n);
        const int off = turn_diff(f->facing, (s_v->facing + s_v->aya_bearing) & 0xFFF);
        if (--o->left > 0 && o->step && (off < -0x40 || off >= 0x40)) return 1;
        f->state = ST_IDLE;
        const int did = g3_checks(f, may, 0);
        return did ? did : 1;
    }
    f->back_count = 0;
    if (f->state != ST_WALK) o->g3.turn_on = 0;
    walks(f, pe_g3_turn((int)(s_v->aya_dist * f->per)));
    const int did = g3_checks(f, may, 1);
    return did ? did : 1;
}

static int g3_during(Foe *f, int move, int count, int dist, int bearing, int life) {
    Own *o = own_of(f);
    PeG3 *g = &o->g3;
    (void)dist, (void)bearing;
    attack_goes(f, move, count);
    switch (move) {
    case PE_G3_ARM: case PE_G3_ARM_LEFT: {
        const PeG3Sees s = g3_sees(f);
        if (!s_v->clip_done) {
            const int other = pe_g3_arm_next(g, move, count, &s, rnd);
            if (other) {
                pe_enemy_turn_by(f, pe_enemy_want_facing(), 0x40);
                o->go_on = 1;
                return other;
            }
        }
        if (pe_g3_arm_open(move, count) && !g->hit && g3_touches(f, move == PE_G3_ARM ? PE_G3_TOUCH_ARM : PE_G3_TOUCH_ARM_LEFT) &&
            lands(f, 20)) g->hit = 1, cry(f, 3);
        return PE_GO_ON;
    }
    case PE_G3_COMBO: {
        if (!g->hit) pe_enemy_face(f, (f->facing + o->step) & 0xFFF);
        const int blow = life > 0 ? pe_g3_combo_open(g, count) : 0;
        if (blow && (g->hit || blow == 4) && g3_touches(f, blow - 1)) {
            if (blow == 1) f->move = PE_G3_KNOCKS_BACK;   /* her reaction to it is its own */
            const int hit = lands(f, pe_g3_combo_damage(blow));
            f->move = PE_G3_COMBO;
            if (hit) g->hit = blow, cry(f, blow < 3 ? 3 : 13);
        }
        if (!g->hit && count >= PE_G3_COMBO_MISS) {
            o->go_on = 1, o->rests = 30;
            return PE_G3_MISSED;
        }
        const int part = g->hit ? pe_g3_combo_carries(count) : -1;
        double p[2];
        if (part >= 0 && !pe_enemy_part_xz(f, part, 0, p)) pe_enemy_carry_aya(p[0], p[1]);
        if (s_v->clip_done && g->hit) {
            o->go_on = 1;
            cry(f, 11);
            return PE_G3_GLOATS;
        }
        return PE_GO_ON;
    }
    case PE_G3_GLOATS:
        if (!s_v->clip_done) return PE_GO_ON;
        o->go_on = 1, o->rests = 60;
        return PE_G3_RESTS;
    case PE_G3_RESTS: return count >= 30 ? PE_STOP : PE_GO_ON;
    case PE_G3_AIMS:
        if (count < PE_G3_AIMS_AT) return PE_GO_ON;
        o->step = bearing >= -0x40 && bearing < 0x40 ? 0 : bearing < 0 ? -0x10 : 0x10;
        o->go_on = 1;
        return PE_G3_CATCH;
    case PE_G3_CATCH:
        if (life <= 0) return PE_GO_ON;        /* it has her: the clip plays on */
        if (count > 0) pe_enemy_face(f, (f->facing + o->step) & 0xFFF);
        if (count >= PE_G3_CATCH_FROM && count <= PE_G3_CATCH_TO && g3_touches(f, PE_G3_TOUCH_CATCH)) {
            const PeG3Sees s = g3_sees(f);
            if (pe_g3_kills(&s)) {
                if (lands(f, PE_BLOW_KILLS)) cry(f, 4);
            } else if (lands(f, PE_G3_CATCH_DAMAGE)) cry(f, 13);
            return PE_GO_ON;
        }
        if (count <= PE_G3_CATCH_TO) return PE_GO_ON;
        o->go_on = 1, o->rests = 60;
        return PE_G3_MISSED;
    default: return PE_GO_ON;
    }
}

/* Its arm goes through the machine: sparks off it and the parts either side, every frame of it (Arm_spark_ck).
 * Going on to the other arm (`next`), it is that one's */
static void g3_scrapes(Foe *f, int move, int count, int next) {
    static const double none[3] = {0, 0, 0};
    const PeRe2RoomCollision *walls = pe_re_stage_collision();
    const PeReEnemyPlacement *e = f->slot >= 0 ? pe_enemy_placement(f->slot) : NULL;
    int part = pe_g3_scrapes(&own_of(f)->g3, move, count);
    double p[3], at[3];
    if (part >= 0 && move != PE_G3_COMBO && (next == PE_G3_ARM || next == PE_G3_ARM_LEFT)) part = pe_g3_scrape_arm(next);
    if (part < 0 || !walls || s_ctl->bone_point(s_cur, part, none, p) || pe_re_stage_battle_place(p, at) ||
        !pe_g3_scrapes_at((int)at[0], (int)at[2]) || !pe_imp_re2_blocked_enemy(walls, e ? e->floor : 0, at[0], at[2], PE_G3_SCRAPES_WITHIN)) return;
    cry(f, PE_G3_SCRAPE_SOUND);
    for (int i = -1; i <= 1; i++) pe_enemy_foe_blood(f, PE_G3_SCRAPE, part + i, s_v->aya_bearing);
    pe_mod_log(MOD_ID, "battle: %s's arm scrapes the wall (move %d, frame %d)", f->pack->name, move, count);
}

int pe_enemy_g3_during(Foe *f, int move, int count, int dist, int bearing, int life) {
    const int next = g3_during(f, move, count, dist, bearing, life);
    g3_scrapes(f, move, count, next);        /* after its blow has landed, as RE2 has them */
    return next;
}

void pe_enemy_g3_ended(Foe *f, int move) {
    Own *o = own_of(f);
    if (o->go_on) { o->go_on = 0; return; }
    if (move == PE_G3_ARM || move == PE_G3_ARM_LEFT) pe_g3_arm_ends(&o->g3, move, rnd);
    if (move == PE_G3_MISSED || move == PE_G3_RESTS) o->g3.roused = 0, o->g3.pause[0] = o->rests;
    if (move == PE_G3_MISSED) cry(f, 10);
}

/* ---- both ---- */

void pe_enemy_g23_begin(Foe *f, int easy) {
    if (!ours(f)) return;
    Own *o = own_of(f);
    memset(o, 0, sizeof *o);
    o->easy = easy, o->width = WIDTH;
    pe_g2_begin(&o->g2);
    pe_g3_begin(&o->g3);
}

/* How she goes: RE2 hears a run as it starts and as each foot falls (its run is 20 frames, a foot on 4 and 14). In a
 * battle she has one pace, 129 of RE2's units a frame: a run, past RE2's walk. */
static void hears(const Foe *f, Own *o) {
    const double dx = (s_v->aya_x - o->ax) * f->per, dz = (s_v->aya_z - o->az) * f->per, a = f->facing * 2 * PE_PI / 4096.0;
    const int free = o->seen && !reeling(), run = free && hypot(dx, dz) > WALKS;
    o->foot = run && (!o->running || o->running % RUN_FALL == RUN_FIRST);
    o->running = run ? (o->running + 1 > RUN_FRAMES ? o->running + 1 - RUN_FRAMES : o->running + 1) : 0;
    o->nearing = free && dx * sin(a) + dz * cos(a) < 0;
    o->ax = s_v->aya_x, o->az = s_v->aya_z, o->seen = 1;
}

void pe_enemy_g23_frame(Foe *f) {
    if (!ours(f)) return;
    Own *o = own_of(f);
    hears(f, o);
    if (f->kind == G3) { pe_g3_frame(&o->g3); return; }
    EnemyCombatant *core = core_of(f);
    if (!core || !pe_g2_mends(&o->g2, life_of(f), o->easy)) return;
    o->mended += (double)s_v->hp_max / full_life(f);
    const int whole = (int)o->mended;
    o->mended -= whole;
    if (core->hpAlive > 0 && core->hpAlive + whole <= s_v->hp_max) core->hpAlive += whole;
}

int pe_enemy_g23_step(Foe *f, int may, int *started) {
    if (!ours(f)) return 0;
    const int did = f->kind == G2 ? g2_step(f, may) : g3_step(f, may);
    *started = did == 2;
    return 1;
}

int pe_enemy_g23_aloft(const Foe *f) { return f->kind == G3 && f->state == ST_LEAP && pe_g3_jump_aloft(&own_of(f)->jump); }
int pe_enemy_g23_unhurt(const Foe *f) {
    return pe_enemy_g23_aloft(f) || (f->kind == G2 && f->state == ST_ATTACK && f->move == PE_G2_ROAR);
}

/* Em31_Damage and Em31_dm00; Em33_dmg_nml00. G2 can't flinch from the first frame a claw is open to the end of the
 * move, nor in its grab, but the hits count then. G3's stagger is its own clip while its life is high; low, its one
 * roar is; neither while Aya is all but dead. */
int pe_enemy_g23_flinch(const Foe *f, int low) {
    if (!ours(f)) return PE_G23_USUAL;
    if (f->state == ST_STAGGER || f->state == ST_LEAP) return PE_G23_NOT_COUNTED;
    if (f->kind == G2) {
        if (f->state == ST_ATTACK && own_of(f)->fixed) return PE_G23_COUNTED;
        const int back = pack_anim(f->pack, "hurt_back");
        return back >= 0 && same_way(f) ? back : f->pack->role[PE_ANIM_HURT];
    }
    if (pe_enemy_life200() < 20) return PE_G23_NOT_COUNTED;
    return !low ? f->pack->role[PE_ANIM_HURT] : own_of(f)->g3.roused ? -1 : pack_anim(f->pack, "hurt_alt");
}
int pe_enemy_g23_breaks_off(const Foe *f) { return ours(f); }

void pe_enemy_g23_flinched(Foe *f, int clip) {
    if (!ours(f)) return;
    if (f->kind == G2) own_of(f)->g2.threats++, cry(f, 9);
    else {
        PeG3 *g = &own_of(f)->g3;
        const int roars = clip == pack_anim(f->pack, "hurt_alt");
        g->turn_on = 0;
        if (roars) g->roused = 1;
        cry(f, roars ? 11 : 10);
        pe_mod_log(MOD_ID, "battle: %s %s", f->pack->name, roars ? "roars" : "staggers");
    }
}

/* G2's flinch is over on frame 15 (Em31's dm); G3, staggered (Em33_Mv_yoro), jumps from it on 16 if she is out of its way */
int pe_enemy_g23_stagger(Foe *f) {
    const int count = (int)(f->frame * 30.0 / f->pack->fps), last = (int)(f->prev_frame * 30.0 / f->pack->fps);
    int its, hers;
    if (f->kind == G2 && count >= 15) { pe_enemy_idle(f); return 0; }
    if (f->kind != G3 || f->anim != f->pack->role[PE_ANIM_HURT] || count < PE_G3_STAGGER_JUMP || last >= PE_G3_STAGGER_JUMP ||
        s_v->aya_hp <= 0 || !g3_areas(f, &its, &hers) || !pe_g3_out_of_reach(its, hers, 1)) return 0;
    g3_leaps(f);
    return 1;
}

const PeBody *pe_enemy_g23_body(const Foe *f, const PeBody *b) {
    if (f->kind != G2 || !b || own_of(f)->width <= WIDTH) return b;
    Own *o = own_of(f);
    o->body = *b, o->body.box[0].w = (short)o->width;
    return &o->body;
}
