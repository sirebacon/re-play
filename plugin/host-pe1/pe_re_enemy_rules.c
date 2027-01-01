/* RE2's enemies fight as they did in RE2: RE-Play's controller on the game's enemy_control service
 * (pe_enemy_control.h). As an imported enemy whose pack comes from RE2 joins a battle, this takes it,
 * and each battle frame decides for it from its kind's habit: when it walks up, which of its attacks
 * it starts and when, how a blow lands (RE2's own tests on its body parts, RE2's damage as a share of
 * the player's 200 life), its holds, its flinches and its leaps. The game still plays its clips' frames
 * and sounds, keeps Aya's aim on it and runs its death.
 *
 * The numbers are read from the RE2 decompilation (the routines themselves aren't copied); the habits
 * came from RE-Play's branch of the game (mods/pe_enemy_import/hosts/pe1/pe_enemy_battle.c), and the
 * blow and jump rules (enemy/) are game-neutral. Distances there are RE2 units: `per` RE2 units to a
 * field unit. A hit bleeds RE2's own blood (RE-Play's effect pool), or flecks where that can't run; foes walk
 * around each other, and RE-Play's room enemies keep its gap between attacks. Each battle frame it also
 * works out how Aya stands (held, let go, struck, killed while held,
 * killed) and tells RE-Play, which shows her in RE2's own clips for it (battle_player_state), and runs
 * RE2's poison on her. */
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pe_enemy_control.h"
#include "pe_enemy_blows_re2.h"
#include "pe_enemy_damage.h"
#include "pe_enemy_damage_re2.h"
#include "pe_enemy_limbs_re2.h"
#include "pe_enemy_death_re2.h"
#include "pe_enemy_flinch_re2.h"
#include "pe_enemy_jump_re2.h"
#include "pe_enemy_grip_re2.h"
#include "pe_enemy_cling_re2.h"
#include "pe_mod_api.h"
#include "pe_game.h"
#include "re_play_api.h"
#include "pe_hooks.h"
#include "pe_re_death_pe1.h"
#include "pe_re_enemy_rules.h"
#include "pe_re_area_re2.h"
#include "pe_re_shot.h"
#include "pe_re_slip_pe1.h"
#include "pe_re_stage.h"
#include "pe_re_aya_head.h"
#include "pe_enemy_ivy_re2.h"
#include "pe_re_shape_re2.h"
#include "pe_re_shapes.h"
#include "pe_re_tint.h"
#include "pe_enemy_scene_re2.h"
#include "pe_enemy_arm_re2.h"
#include "pe_enemy_stage.h"
#include "pe_re_clips.h"
#include "pe_re_battle_rules.h"
#include "pe_crowd.h"
#include "pe_enemy_crow_re2.h"
#include "pe_re_director.h"
#include "pe_enemy_battle_api.h"
#include "pe_imp.h"
#include "pe_imp_enemy.h"

#include "pe_enemy_alligator_re2.h"
#include "pe_re_enemy_internal.h"
#include "pe_enemy_hits_re2.h"
#include "pe_enemy_grab_re2.h"

#define MOD_ID PE_ENEMY_MOD_ID
#define PE_PI PE_ENEMY_PI
#define TURN_STEP PE_ENEMY_TURN_STEP
#define WAY_IS_HER 300   /* a way that ends this near Aya is straight at her (a way is up to 7 frames old) */
#define FOES PE_ENEMY_FOES
#define PE_RE2_PLAYER_WIDTH PE_ENEMY_PLAYER_WIDTH
#define pe_habit_of pe_enemy_habit_of
#define body_for pe_enemy_body_for
#define g_adult_back_off pe_enemy_g_adult_back_off
#define g_adult_walk pe_enemy_g_adult_walk
#define k_aya_body (*pe_enemy_aya_body())
#define to_room pe_enemy_g5_to_room
#define from_room pe_enemy_g5_from_room
#define arm_out pe_enemy_g5_arm_out
#define in_room pe_enemy_g5_in_room
#define G5_START_X PE_G5_START_X
#define G5_START_Z PE_G5_START_Z
#define arm_skin_off pe_enemy_g5_arm_skin_off
#define arm_skin_on pe_enemy_g5_arm_skin_on
#define pose_arm pe_enemy_g5_arm_pose
#define tint_begin pe_enemy_g5_arm_tint_begin
#define tint_end pe_enemy_g5_arm_tint_end
#define mouth_from_aya pe_enemy_g5_mouth_from_aya
#define step_lane pe_enemy_g5_step_lane
#define lane_bite pe_enemy_g5_lane_bite
#define step_arm pe_enemy_g5_step_arm
#define g5_cry pe_enemy_g5_cry
#define g5_burst pe_enemy_g5_burst
#define g5_can pe_enemy_g5_can
#define g5_begin pe_enemy_g5_begin
#define g5_step pe_enemy_g5_step
#define g5_takes pe_enemy_g5_takes
#define g5_swallow pe_enemy_g5_swallow
#define g5_lives pe_enemy_g5_lives
#define LANE_NONE PE_G5_LANE_NONE
#define LANE_ARRIVES PE_G5_LANE_ARRIVES
#define LANE_RESTS PE_G5_LANE_RESTS
#define LANE_LUNGES PE_G5_LANE_LUNGES
#define LANE_REARS PE_G5_LANE_REARS
#define LANE_BACKS_OFF PE_G5_LANE_BACKS_OFF
#define LANE_END PE_G5_LANE_END
#define LANE_FACING PE_G5_LANE_FACING
#define G5_FIGHT PE_G5_FIGHT
#define G5_ENTERS PE_G5_ENTERS
#define G5_TAKES PE_G5_TAKES
#define G5_DIES PE_G5_DIES
#define G5_GONE PE_G5_GONE

/* Blood from a hit where RE2's own effect can't run: small red flecks thrown from the wound that fall
 * and fade (RE-Play's own), drawn with the foe */
enum { BLOOD_MAX = 48, BLOOD_LIFE = 18 };
typedef struct { RenderNativeTag tag; u32 color, xy0, xy1, xy2; } Flat3;
typedef struct { double x, y, z, vx, vy, vz; int life; } Fleck;
static Fleck s_fleck[FOES][BLOOD_MAX];          /* offsets from the foe's feet */
static Flat3 s_fleck_prim[FOES][2][BLOOD_MAX];
static PeAttackPace s_pace;                     /* RE-Play's gap between its room enemies' attacks */

static const PeEnemyControlApi *s_ctl;
static Foe s_foe[FOES];
/* Each foe's skin that bends at its joints (pe_re_mount.h: RE2's adult G), bent only while it is drawn */
static PeRePackBent *s_bent[FOES];
static void unbend(const Foe *f) {
    const ptrdiff_t i = f - s_foe;
    if (i >= 0 && i < FOES && s_bent[i]) pe_re_pack_unbend(s_bent[i], (PeEnemyPack *)(uintptr_t)f->pack);
}
/* A part a body turns past its clip's own angles (PeReShape.nod), put into its pack's frame only while it is drawn */
static struct { int16_t *frame, kept[3 + 3 * PE_ENEMY_MAX_BONES]; size_t n; } s_nodded;
static void nod(const Foe *f, int anim, int frame) {
    const PeEnemyPack *p = f->pack;
    int16_t turned[3 + 3 * PE_ENEMY_MAX_BONES];
    if (!f->shape.on || anim < 0 || anim >= p->anims || p->bones > PE_ENEMY_MAX_BONES || p->anim[anim].frames <= 0) return;
    const int last = p->anim[anim].frames - 1;
    const size_t n = 3 + 3 * (size_t)p->bones;
    int16_t *at = p->anim[anim].data + (size_t)(frame < 0 ? 0 : frame > last ? last : frame) * n;
    if (pe_re_shape_nodded(&f->shape, at, (unsigned)p->bones, turned) == at) return;
    memcpy(s_nodded.kept, at, n * sizeof *at), memcpy(at, turned, n * sizeof *at);
    s_nodded.frame = at, s_nodded.n = n;
}
static void unbend_all(void) {
    for (int i = 0; i < FOES; i++) unbend(&s_foe[i]);
    if (s_nodded.frame) memcpy(s_nodded.frame, s_nodded.kept, s_nodded.n * sizeof *s_nodded.frame);
    s_nodded.frame = NULL;
}
/* The clip and frame each foe is drawn in: what the importer shows it, or what its think has put it in since */
static struct { int anim; double frame; int falls; } s_drawn[FOES];   /* falls: beaten, it plays a clip of its own */
static const PeEnemyControlApi *s_importer;
static int drawn_play(int foe, int anim, int loop) {
    const int r = s_importer->play(foe, anim, loop);
    if (!r && foe >= 0 && foe < FOES) s_drawn[foe].anim = anim, s_drawn[foe].frame = 0;
    return r;
}
static int drawn_death(int foe, int anim) {
    const int r = s_importer->set_death(foe, anim);
    if (!r && foe >= 0 && foe < FOES) s_drawn[foe].falls = 1;
    return r;
}
static int drawn_death_pose(int foe, int frames) {
    const int r = s_importer->set_death_pose(foe, frames);
    if (!r && foe >= 0 && foe < FOES) s_drawn[foe].falls = 0;
    return r;
}
static int drawn_frame(int foe, double frame) {
    const int r = s_importer->set_frame(foe, frame);
    if (!r && foe >= 0 && foe < FOES) s_drawn[foe].frame = frame;
    return r;
}
static int s_cur;                    /* the foe thinking now */
static const PeEnemyFoeView *s_v;    /* and what the game shows of it */
static const PeEnemyFoeView *s_at_aya;   /* the same while it goes for the partner, who is in s_v then; else NULL */
static unsigned s_seed = 0x2545F491u;
static unsigned s_fired_at = ~0u;    /* the battle frame Aya's gun last went off */

/* How Aya stands, worked out each battle frame (step_reaction) and told to RE-Play */
static struct {
    int active;                      /* a battle with a foe of ours is on */
    int state, foe, behind, frames, shown;
    int waits;                       /* its count of frames stands still this frame */
    int blow;                        /* the move of the blow that struck or killed her, -1 unknown */
    unsigned hits, presses;          /* blows landed this battle; frames this state with a struggle key */
    int strike, strike_blow;         /* a blow she lives through landed this frame: its foe, -1 none */
    int killer, killer_blow;         /* the blow that took the last of her life: its foe, -1 none */
    int last, last_blow;             /* the foe that landed last, and its move */
    int pin_x, pin_z;                /* where she stands while she is knocked about (16.16): where she stood
                                      * as it struck, moved by the game's slide */
    int slide_x, slide_z;            /* the slide's last step (16.16), 0 0: none */
    int toward;                      /* the way to the foe's body as it struck (by_foe 2) */
    int wall;                        /* a wall stopped that step short */
    int poisoned, poison_frames;     /* RE2's poison on her */
    unsigned fired_at;               /* 1 + the battle frame her gun last went off, 0 never */
    int slipped;                     /* she got out of its hands by herself: no clip of being let go */
    int freed;                       /* one that let go before it had hold of her, -1 none */
    unsigned loud_until;             /* battle frame until which gunfire alerts sound-hunters */
} s_re;

/* RE2's finishing moves, once Aya is down: the crows (EM21) land on her and feed, the Alligator (EM23),
 * Mr. X's move 2 (EM2A) and the Super Tyrant's move 4 (EM2B) play their "finish" on her. They run while
 * the game asks the defeat to wait (PE_HOOK_PLAYER_DEFEAT), at most 300 frames. */
static struct {
    int foe;                         /* the one that took the last of her life, if it finishes her; -1 none */
    int crow;                        /* it is a crow: the flock near her comes down with it */
    int decided;                     /* who it is was worked out (at the first think with her down) */
    int asked;                       /* the frames the game has asked the defeat to wait so far */
    int over;                        /* done: the defeat goes on */
} s_fin = {.foe = -1};
static void finish_reset(void) { pe_re_aya_head_back(), memset(&s_fin, 0, sizeof s_fin), s_fin.foe = -1; }

/* It moves by this much this frame */
static void go(double dx, double dz) { s_foe[s_cur].go_x += dx, s_foe[s_cur].go_z += dz; }

static double rnd(void) {            /* 0..1, a private sequence: the game's own isn't touched */
    s_seed = s_seed * 1664525u + 1013904223u;
    return (s_seed >> 8) / 16777216.0;
}

static const PeRePlayApi *re_api(void) { return pe_service_get(RE_PLAY_SERVICE, RE_PLAY_SERVICE_VERSION); }

static int turn_diff(int from, int to) { return ((to - from + 0x800) & 0xFFF) - 0x800; }

static int pack_anim(const PeEnemyPack *pack, const char *name) {
    for (int i = 0; name && i < pack->anims; i++)
        if (!strcmp(pack->anim[i].name, name)) return i;
    return -1;
}

static int life200(void) { return s_v->aya_hp_max ? (int)(s_v->aya_hp * 200L / s_v->aya_hp_max) : 200; }
static int hp_of200(int life) { return (int)lround((double)life * s_v->aya_hp_max / 200.0); }
static int want_facing(void) { return (s_v->facing + s_v->aya_bearing) & 0xFFF; }

static void play(Foe *f, int anim, int loop) {
    if (anim < 0 || f->anim == anim) return;
    if (!s_ctl->play(s_cur, anim, loop)) f->anim = anim, f->frame = 0, f->travel_at = -1;
}
static void restart(Foe *f, int anim, int loop) {   /* from frame 0 even if it plays already */
    if (anim >= 0 && !s_ctl->play(s_cur, anim, loop)) f->anim = anim, f->frame = 0, f->travel_at = -1;
}
static int idle_clip(const Foe *f) {
    const int lying = f->habit->crawls ? pack_anim(f->pack, "crawl_idle") : -1;
    return lying >= 0 ? lying : f->pack->role[PE_ANIM_IDLE];
}
static void idle(Foe *f) { f->state = ST_IDLE, f->attack = 0, f->move = -1, f->blow = NULL; play(f, idle_clip(f), 1); }

static void turn_by(Foe *f, int want, int step) {
    const int d = turn_diff(f->facing, want);
    f->facing = (f->facing + (d > step ? step : d < -step ? -step : d)) & 0xFFF;
    s_ctl->face(s_cur, f->facing);
}

/* RE2's enemies that ask Root_ck for their way; the others head straight for her */
static int routes(const Foe *f) {
    static const unsigned char k_kinds[] = {0x20, 0x21, 0x22, 0x24, 0x27, 0x28, 0x2A, 0x2B, 0x2D, 0x2E, 0x30, 0x31, 0x33, 0x34, 0x3A};
    const int type = pe_enemy_placed_type(f->slot);
    if (type >= 0 && type & 0x1000) return 0;
    return (f->kind >= 0x10 && f->kind < 0x20) || memchr(k_kinds, f->kind, sizeof k_kinds) != NULL;
}
void pe_enemy_route(Foe *f, double gx, double gz, int area, double out[2]) {
    const PeRePlayApi *api = re_api();
    out[0] = gx, out[1] = gz;
    if (!routes(f) || !api || api->struct_size < offsetof(PeRePlayApi, battle_route) + sizeof api->battle_route || !api->battle_route) return;
    if (!f->way_count) f->way_count = 7;
    f->way_count--;
    double x, z;
    const int way = api->battle_route(!f->way_count, f->x, f->z, gx, gz, area, &x, &z);
    if (way < 0) return;
    if (way) f->way_x = x, f->way_z = z, f->way_set = 1;
    if (f->way_set) out[0] = f->way_x, out[1] = f->way_z;
}

static void step_along(Foe *f, double step) {
    const double ang = f->facing * 2 * PE_PI / 4096.0;
    go(sin(ang) * step, cos(ang) * step);
}

/* The clip's own travel since the last frame taken (pack v3), turned by its facing */
static void step_travel(Foe *f) {
    const PeEnemyAnim *an = f->anim >= 0 ? &f->pack->anim[f->anim] : NULL;
    const int k = (int)f->frame;
    if (!an || !an->travel || k <= f->travel_at || k >= an->frames) return;
    double dx = an->travel[3 * k], dz = an->travel[3 * k + 2];
    if (f->travel_at >= 0) dx -= an->travel[3 * f->travel_at], dz -= an->travel[3 * f->travel_at + 2];
    f->travel_at = k;
    const double yaw = ((f->facing + f->pack->yaw) & 0xFFF) * 2 * PE_PI / 4096.0, cy = cos(yaw), sy = sin(yaw);
    go(cy * dx + sy * dz, -sy * dx + cy * dz);
}

/* Where body part `part` (the pack's bone) stands now in the field (x, z), or the point `out_re2`
 * out along its own x axis */
static int part_xz(Foe *f, int part, int out_re2, double out[2]) {
    const double local[3] = {out_re2 && f->per > 0 ? out_re2 / f->per : 0, 0, 0};
    double p[3];
    if (s_ctl->bone_point(s_cur, part, local, p)) return -1;
    out[0] = p[0], out[1] = p[2];
    return 0;
}
static int dir_xz(double fx, double fz, double tx, double tz) {
    return (int)lrint(atan2(tx - fx, tz - fz) * 4096.0 / (2 * PE_PI)) & 0xFFF;
}

/* A blow the game did not take, as while Aya can't be hurt just after she is revived, is over: it takes
 * one before the enemies think, and refuses this enemy's next while the last still waits. */
static void drop_missed_blow(const Foe *f) {
    EnemyCombatant *core = f->actor ? (EnemyCombatant *)f->actor->state : NULL;
    if (!core || !(core->coreFlags & 0x80000000u)) return;
    core->coreFlags &= 0x7FFFFFFFu;
}

int pe_enemy_at_partner(void) { return s_at_aya != NULL; }
void pe_enemy_turns_to(int partner) {
    const PeEnemyFoeView *her = pe_enemy_partner_view(s_cur);
    if (partner && her && !s_at_aya) s_at_aya = s_v, s_v = her;
    else if (!partner && s_at_aya) s_v = s_at_aya, s_at_aya = NULL;
}

/* A blow lands: RE2's damage (a share of her 200), none (-1), or the game's own rule (0, from power) */
static int land(Foe *f, int damage200, int floor200, int power) {
    if (s_at_aya) return pe_enemy_partner_struck(f, damage200);
    const int loss = damage200 > 0 ? hp_of200(damage200) : damage200 < 0 ? 0 : -1;
    const int r = s_ctl->strike(s_cur, power > 0 ? power : 1, loss, floor200 > 0 ? hp_of200(floor200) : 0);
    if (r != 1) return 0;
    pe_mod_log(MOD_ID, "battle: %s lands move %d (%d of 200)", f->pack->name, f->move, damage200);
    s_re.hits++;
    s_re.last = s_cur, s_re.last_blow = f->move;
    if (damage200 > 0) pe_enemy_hits_landed(f, damage200);
    if (!f->holding && damage200 >= 0) s_re.strike = s_cur, s_re.strike_blow = f->move;   /* one taking no life doesn't move her */
    if (loss >= 0 && loss >= s_v->aya_hp && s_v->aya_hp > 0) s_re.killer = s_cur, s_re.killer_blow = pe_enemy_ivy_bites(f) ? PE_RE2_IVY_KILLS : f->move;
    return 1;
}

/* What a landed blow takes: the attack's own numbers, else the habit's */
static void hit_with(Foe *f, int power) {
    const PeBlow *b = f->blow;
    if (b && b->poison && !s_re.poisoned && !s_at_aya) s_re.poisoned = 1, pe_mod_log(MOD_ID, "battle: Aya is poisoned");
    int damage = b ? (b->damage ? b->damage : -1) : f->habit->damage;
    if (b && b->damage > 0) damage = pe_blow_damage(b, life200());
    land(f, damage, 0, power);
}

void pe_enemy_poison(Foe *f, int damage, int poison) {
    f->own_blow = (PeBlow){f->move, damage, poison, 0, 0};
    f->blow = &f->own_blow;
    hit_with(f, 1);
}

/* ---- blood ---- */

/* RE2's blood for a hit, in RE-Play's effect pool at its chest: 1, or 0 when that can't run */
static int blood(Foe *f) {
    const PeRePlayApi *api = re_api();
    if (!f->habit->blood || !api || api->struct_size < offsetof(PeRePlayApi, battle_effect) + sizeof api->battle_effect ||
        !api->battle_effect)
        return 0;
    /* thrown away from Aya, the way the shot went (RE2's turn: 0 faces +x, 4096 a turn) */
    const double away = atan2(s_v->z - s_v->aya_z, s_v->x - s_v->aya_x);
    const int dir = (int)lround(-away * 2048 / PE_PI) & 4095;
    const double up = (f->height * 0.7 + f->lift) * f->per;
    return api->battle_effect(s_v->x, s_v->z, up, f->habit->blood, dir) == 0;
}

static void bleed(Foe *f, int count) {
    Fleck *fl = s_fleck[s_cur];
    const double mid = -f->height * 0.6, r = f->pack->radius * 0.4;
    const double away = atan2(s_v->x - s_v->aya_x, s_v->z - s_v->aya_z);
    for (int i = 0, made = 0; i < BLOOD_MAX && made < count; i++) {
        if (fl[i].life > 0) continue;
        const double a = away + (rnd() - 0.5) * 2.0, speed = 6.0 + rnd() * 10.0;
        fl[i] = (Fleck){(rnd() - 0.5) * r, mid - f->lift + (rnd() - 0.5) * r, (rnd() - 0.5) * r,
                        sin(a) * speed, -6.0 - rnd() * 8.0, cos(a) * speed, BLOOD_LIFE};
        made++;
    }
}

static void step_flecks(int foe) {
    Fleck *fl = s_fleck[foe];
    for (int i = 0; i < BLOOD_MAX; i++) {
        if (fl[i].life <= 0) continue;
        fl[i].x += fl[i].vx, fl[i].y += fl[i].vy, fl[i].z += fl[i].vz;
        fl[i].vy += 1.6;                             /* falls (y grows downward) */
        fl[i].vx *= 0.9, fl[i].vz *= 0.9;
        if (fl[i].y > 0) fl[i].y = 0, fl[i].vy = 0, fl[i].vx = fl[i].vz = 0;   /* settles on the floor */
        fl[i].life--;
    }
}

/* The flecks into the game's ordering table, with the foe: `view` places world points, (x, y, z) its feet */
static void draw_flecks(int foe, const GteMatrix *view, double x, double y, double z) {
    Fleck *fl = s_fleck[foe];
    Flat3 *prims = s_fleck_prim[foe][g_ActiveDrawSlot & 1];
    GteMatrix at;
    for (int r = 0; r < 3; ++r) {
        const double t[3] = {x, y, z};
        double tr = view->t[r];
        for (int c = 0; c < 3; ++c) at.m[r][c] = view->m[r][c], tr += view->m[r][c] * t[c] / 4096.0;
        at.t[r] = (s32)lrint(tr);
    }
    SetRotMatrix(&at);
    SetTransMatrix(&at);
    for (int i = 0, n = 0; i < BLOOD_MAX; i++) {
        if (fl[i].life <= 0) continue;
        const int size = 10, p = (int)fl[i].x, q = (int)fl[i].y, w = (int)fl[i].z;
        const GteShortVector v[3] = {{(s16)(p - size), (s16)q, (s16)w, 0}, {(s16)(p + size), (s16)q, (s16)w, 0},
                                     {(s16)p, (s16)(q - size * 2), (s16)w, 0}};
        int sxy[3], zz = 0, pp, flag, k;
        for (k = 0; k < 3; k++) {
            const int d = (int)RotTransPers(&v[k], &sxy[k], &pp, &flag);
            if (d <= 0) break;
            zz += d;
        }
        if (k < 3) continue;
        const int otz = zz / 3 - 2;                  /* just in front of the body it comes from */
        if (otz <= 0 || otz >= 0x1000) continue;
        const int fade = 0x30 + 0x50 * fl[i].life / BLOOD_LIFE;
        Flat3 *prim = &prims[n++];
        RenderNativeTag *entry = &D_800B0E38.ordering[g_ActiveDrawSlot][otz];
        prim->tag.length = 4;
        prim->color = (u32)(fade * 0xC0 >> 7) | (u32)(fade * 0x10 >> 7) << 8 | 0x20u << 24;   /* flat, red */
        prim->xy0 = (u32)sxy[0], prim->xy1 = (u32)sxy[1], prim->xy2 = (u32)sxy[2];
        prim->tag.address = entry->address;
        entry->address = (uintptr_t)&prim->tag;
    }
}

static int on_actors_drawn(void *ctx, void *user) { (void)ctx, (void)user; tint_end(); return 0; }

/* RE2 draws an enemy only inside the shown camera's area (JOINT.C Joint_trans2). The importer still draws one
 * outside it, for the places of its numbers and pointer; what it drew is then taken out of the drawing lists. */
static struct { const FieldActor *actor; int slot; uintptr_t head[0x1000]; } s_unseen;
static int foe_unseen(const FieldActor *a) {
    double x, z;
    if (pe_re_death_on()) {
        const FieldActor *aya = g_PlayerEntity;
        for (int i = 0; aya && i < FOES; i++)
            if (s_foe[i].used && s_foe[i].actor == a)
                return i != s_re.foe && pe_re_death_hides(s_foe[i].slot, hypot(a->pos_x - aya->pos_x, a->pos_z - aya->pos_z) / 65536.0 * s_foe[i].per);
        return 0;
    }
    return !pe_re_stage_battle_point(1, a->pos_x / 65536.0, a->pos_z / 65536.0, &x, &z) && pe_re_stage_battle_hides(x, z);
}
static int on_actor_rendered(void *ctx, void *user) {
    (void)user;
    const PeHookActorDraw *d = ctx;
    if (d && s_unseen.actor && s_unseen.actor == d->actor && s_unseen.slot == g_ActiveDrawSlot)
        for (int z = 0; z < 0x1000; z++) D_800B0E38.ordering[s_unseen.slot][z].address = s_unseen.head[z];
    s_unseen.actor = NULL;
    pe_enemy_limbs_drawn();
    unbend_all();
    pe_re_stage_death_bodies(D_800B0E38.ordering[g_ActiveDrawSlot], g_ActiveDrawSlot);
    return 0;
}

/* An imported enemy's actor is drawn: its flecks with it. Ours is the one standing nearest the actor. */
/* PE draws the body with this view in place of the room's: at its grip's size about its seat (one that shrinks as
 * it goes down her throat, then nothing) */
static void draw_sized(PeHookActorDraw *d, const Foe *f, const FieldActor *a) {
    static struct { GteMatrix m; u32 distance; } s_view;
    const GteMatrix *v = d->view;
    const double at[3] = {a->pos_x / 65536.0, a->pos_y / 65536.0 - f->lift, a->pos_z / 65536.0};
    s_view.distance = ((const u32 *)d->view)[8];
    for (int r = 0; r < 3; r++) {
        double t = v->t[r];
        for (int c = 0; c < 3; c++) {
            const int size = f->kind == 0x27 && f->dying == 2 ? pe_enemy_young_scale(f, c) : f->grip.size;
            s_view.m.m[r][c] = (s16)lrint(v->m[r][c] * size / 4096.0);
            t += (v->m[r][c] - s_view.m.m[r][c]) * at[c] / 4096.0;
        }
        s_view.m.t[r] = (s32)lrint(t);
    }
    d->view = &s_view;
}

/* What is drawn as `f`'s actor, or NULL. One that fights still, or that is held in the pose it was beaten in
 * (set_death_pose), is posed as s_drawn has it. */
static int foe_posed(const Foe *f) { return f->used || (f->lies && !s_drawn[f - s_foe].falls); }
static const Foe *foe_drawn(const FieldActor *a) {
    for (int i = 0; i < 2 * FOES; i++) {   /* one still fighting first: a beaten one's actor may serve again */
        const Foe *f = &s_foe[i % FOES];
        if (f->actor == a && f->pack && (i < FOES ? f->used : !f->used && f->lies)) return f;
    }
    return NULL;
}
typedef struct { const Foe *f; const FieldActor *a; } DrawnFoe;
static int part_outside(void *ctx, unsigned part) {
    static const double joint[3] = {0, 0, 0};
    const DrawnFoe *b = ctx;
    const int i = (int)(b->f - s_foe);
    double m[3], x, z;
    if (pe_enemy_bone_point(b->f->pack, s_drawn[i].anim, (int)s_drawn[i].frame, (int)part, joint, m)) return 0;
    const double yaw = ((b->f->facing + b->f->pack->yaw) & 0xFFF) * 2 * PE_ENEMY_PI / 4096.0;   /* (as the importer places it) */
    return !pe_re_stage_battle_point(1, b->a->pos_x / 65536.0 + cos(yaw) * m[0] + sin(yaw) * m[2],
                                     b->a->pos_z / 65536.0 - sin(yaw) * m[0] + cos(yaw) * m[2], &x, &z) && pe_re_stage_battle_hides(x, z);
}
/* A body at the edge of the camera's area, some of whose parts go by themselves: those not drawn, and in `*unseen`
 * whether none of it is */
static uint32_t parts_unseen(const Foe *f, const FieldActor *a, int *unseen) {
    if (!f || !foe_posed(f) || pe_re_death_on() || s_drawn[f - s_foe].anim < 0) return 0;
    const int dead = f->hp <= 0 || pe_enemy_dying(f);
    const uint32_t lone = pe_re_lone_parts("re2", (unsigned)f->kind, f->halves ? PE_RE_LONE_HALVED : dead ? PE_RE_LONE_DEAD : PE_RE_LONE_ALIVE);
    const unsigned bones = (unsigned)f->pack->bones;
    const uint32_t all = bones < 32 ? (1u << bones) - 1 : ~0u;
    if (!lone) return 0;
    DrawnFoe at = {f, a};
    const uint32_t parts = pe_re_lone_unseen(lone, bones, *unseen, part_outside, &at);
    *unseen = (parts & all) == all;
    return parts;
}

static int on_actor_render(void *ctx, void *user) {
    (void)user;
    PeHookActorDraw *d = ctx;
    const FieldActor *a = d ? d->actor : NULL;
    tint_end(), unbend_all();
    s_unseen.actor = NULL;
    if (!a || a->type_id != 0xEE) return 0;   /* PE's imported enemies' actor type */
    const Foe *drawn = foe_drawn(a);
    const int posed = drawn && foe_posed(drawn);
    if (posed) nod(drawn, s_drawn[drawn - s_foe].anim, (int)s_drawn[drawn - s_foe].frame);
    int unseen = foe_unseen(a);
    const uint32_t parts = parts_unseen(drawn, a, &unseen);
    if (unseen) {
        s_unseen.actor = a, s_unseen.slot = g_ActiveDrawSlot;
        for (int z = 0; z < 0x1000; z++) s_unseen.head[z] = D_800B0E38.ordering[s_unseen.slot][z].address;
        return 0;
    }
    if (posed && s_bent[drawn - s_foe] && !(drawn->shape.on && drawn->shape.stiff))   /* a skin that bends at its joints, as it stands now (before what tears it) */
        pe_re_pack_bend(s_bent[drawn - s_foe], (PeEnemyPack *)(uintptr_t)drawn->pack, s_drawn[drawn - s_foe].anim, (int)s_drawn[drawn - s_foe].frame);
    if (drawn) pe_enemy_limbs_draw(drawn, parts), pe_enemy_ivy_drawn(drawn);
    const double x = a->pos_x / 65536.0, z = a->pos_z / 65536.0;
    int best = -1;
    double near = 0;
    for (int i = 0; i < FOES; i++) {
        if (!s_foe[i].used && !s_foe[i].gone) continue;
        const double dist = hypot(s_foe[i].x - x, s_foe[i].z - z);
        if (dist <= s_foe[i].radius * 2 && (best < 0 || dist < near)) best = i, near = dist;
    }
    if (best >= 0) draw_flecks(best, (const GteMatrix *)d->view, x, a->pos_y / 65536.0, z);
    for (int i = 0; i < 2 * FOES; i++) {   /* greyed by fire or a spark, and still once beaten */
        const Foe *f = &s_foe[i % FOES];
        uint8_t rgb[3];
        if (f->actor != a || !f->pack || !(i < FOES ? f->used : !f->used && f->lies)) continue;
        if (pe_enemy_hits_grey(f, rgb)) pe_enemy_body_tint(rgb);
        break;
    }
    for (int i = 0; i < FOES; i++)
        if (s_foe[i].used && s_foe[i].habit == pe_enemy_habit_of(0x37) && s_foe[i].actor == a && s_foe[i].pack) {
            pose_arm(&s_foe[i], a);
            tint_begin(&s_foe[i]);
            break;
        } else if (s_foe[i].used && s_foe[i].kind == 0x27 && s_foe[i].dying == 2 && s_foe[i].actor == a) {
            draw_sized(d, &s_foe[i], a);
            pe_enemy_young_tint(&s_foe[i]);
            break;
        } else if (s_foe[i].used && (s_foe[i].gripping || (s_foe[i].kind == 0x27 && s_foe[i].newborn)) && s_foe[i].grip.size != 4096 && s_foe[i].actor == a) {
            draw_sized(d, &s_foe[i], a);
            break;
        }
    return 0;   /* PE draws the body */
}

/* ---- attacks ---- */

static const PeBlow *blow_of(const Foe *f, int c) {
    if (!f->habit->blows) return NULL;
    const int move = f->pack->attack[c].move;
    if (move < 0) return c == 0 ? &f->habit->blows[0] : NULL;
    for (const PeBlow *b = f->habit->blows; b->move >= 0; b++)
        if (b->move == move) return b;
    return NULL;
}

/* How far attack clip `c` reaches (field units): its blow's own reach, else the habit's, else what
 * the importer measured */
static double attack_reach(const Foe *f, int c) {
    const PeBlow *b = blow_of(f, c);
    if (b && b->reach) return b->reach / f->per;
    if (f->habit->reach) return f->habit->reach / f->per;
    return f->pack->attack[c].range ? f->pack->attack[c].range : f->pack->radius * 4;
}

/* ... and from how far it may start: a clip that travels starts that much further out */
static double attack_start_reach(const Foe *f, int c) {
    const PeBlow *b = blow_of(f, c);
    const double reach = attack_reach(f, c);
    if (f->habit->reach || (b && b->reach)) return reach;
    const PeEnemyAttack *atk = &f->pack->attack[c];
    const PeEnemyAnim *an = atk->anim >= 0 ? &f->pack->anim[atk->anim] : NULL;
    double advance = 0;
    if (an && an->travel && an->frames > 0) {
        const int k = atk->hit >= 0 && atk->hit < an->frames ? atk->hit : an->frames - 1;
        advance = hypot(an->travel[3 * k], an->travel[3 * k + 2]);
    }
    return fmax(f->pack->radius, reach + advance);
}

static int blow_window_now(const Foe *f, const PeBlow *b, int count) {
    if (f->anim < 0) return 0;
    const int hit = f->attack >= 1 && f->attack <= f->pack->attacks ? f->pack->attack[f->attack - 1].hit : -1;
    return pe_blow_window(b, &f->pack->anim[f->anim], (int)f->frame, count, hit);
}

/* Whether blow `b` lands now, by its own test (PeBlow.test), on RE2 frame `count` of its clip */
static int blow_test(Foe *f, const PeBlow *b, int count) {
    const double dist = s_v->aya_dist, ax = s_v->aya_x, az = s_v->aya_z, bx = s_v->x, bz = s_v->z;
    const int parts[2] = {b->part, b->part2};
    int hit = 0;
    if (b->test == PE_TEST_OWN) return 0;
    if (b->test == PE_TEST_TOUCH)
        return !f->blow_done && life200() > 0 && blow_window_now(f, b, count) && dist * f->per < b->near &&
               abs(s_v->aya_bearing) <= b->cone;
    if (b->test == PE_TEST_BODY) return !f->blow_done && life200() > 0 && blow_window_now(f, b, count) && f->touched;
    for (int i = 0; i < 2 && (i == 0 || b->part2); i++) {
        double (*at)[2] = f->part_at[i], here[2];
        if (part_xz(f, parts[i], 0, here)) return 0;
        memmove(at[1], at[0], 3 * sizeof at[0]);
        memcpy(at[0], here, sizeof here);
        if (b->behind > f->part_frames) continue;   /* not that long in it yet */
        const double *now = at[b->behind], *old = f->part_frames > b->behind ? at[b->behind + 1] : now;
        if (hit || f->blow_done || life200() <= 0 || !blow_window_now(f, b, count)) continue;
        if (b->test == PE_TEST_NEAR) {
            hit = hypot(now[0] - ax, now[1] - az) * f->per <= (i && b->near2 ? b->near2 : b->near);
            double out[3];
            if (!hit && b->out_y && !s_ctl->bone_point(s_cur, parts[i], (double[3]){0, b->out_y / f->per, 0}, out))
                hit = hypot(out[0] - ax, out[2] - az) * f->per <= b->near2;
            continue;
        }
        const double reach = (hypot(now[0] - bx, now[1] - bz) + hypot(old[0] - bx, old[1] - bz)) * f->per + 500 +
                             (double)b->width * PE_RE2_PLAYER_WIDTH;
        if (dist * f->per >= reach / 2) continue;
        int d0 = dir_xz(bx, bz, old[0], old[1]), d1 = dir_xz(bx, bz, now[0], now[1]);
        if (d1 < d0) { const int t = d0; d0 = d1; d1 = t; }
        d1 = (d1 - d0) & 0xFFF;
        if (d1 >= 0x800) d0 = d1 + d0 - 0x1000, d1 = 0x1000 - d1;
        d0 -= b->near;
        d1 += b->near * 2;
        const int d2 = (dir_xz(bx, bz, ax, az) - d0) & 0xFFF;
        hit = d2 > 0 && d2 < d1;
    }
    f->part_frames++;
    return hit;
}

/* Whether blow `b` may start by its own gates: Aya within its face (else the habit's `cone`), reeling
 * or not as its `when` asks (reeling: the battle shows her struck), and its `every` count run out or
 * her life below its `low` */
static int blow_may_start(const Foe *f, const PeBlow *b, int diff, int cone, int life) {
    if (!b) return abs(diff) < cone;
    if (b->face ? abs(diff) > b->face : abs(diff) >= cone) return 0;
    const int reeling = s_re.state == PE_RE_PLAYER_STRUCK;
    if (b->when == PE_WHEN_REELING && !reeling) return 0;
    if (b->when == PE_WHEN_STEADY && (reeling || s_re.state == PE_RE_PLAYER_HELD)) return 0;
    if (b->every && f->every_left > 0 && !(b->low && life < b->low)) return 0;
    return 1;
}

static void blow_started(Foe *f, const PeBlow *b) {
    if (b && b->every) f->every_left = b->every + (int)(rnd() * (b->every_spread + 1));
    else if (f->every_left > 0) f->every_left--;
}

static void begin_attack(Foe *f, int attack, int anim, const PeBlow *b, int move) {
    blow_started(f, b);
    f->state = ST_ATTACK, f->attack = attack, f->blow = b, f->move = move;
    f->from = (int)(s_v->aya_dist * f->per);
    f->blow_done = 0, f->part_frames = 0;
    f->attacks_started++;
    restart(f, anim, 0);
    s_ctl->spend_turn(s_cur);
}

/* Starts RE2 move `move`: its attack clip, else the named clip its blow gives. 1 if it could. */
static int start_move(Foe *f, int move) {
    const PeBlow *b = f->habit->blows;
    int c;
    while (b && b->move >= 0 && b->move != move) b++;
    if (!b || b->move < 0) return 0;
    for (c = 0; c < f->pack->attacks && f->pack->attack[c].move != move; ++c) {}
    if (c < f->pack->attacks) begin_attack(f, c + 1, f->pack->attack[c].anim, b, move);
    else if (b->clip && pack_anim(f->pack, b->clip) >= 0) begin_attack(f, ATTACK_NAMED, pack_anim(f->pack, b->clip), b, move);
    else return 0;
    pe_mod_log(MOD_ID, "battle: %s uses its move %d", f->pack->name, move);
    return 1;
}

/* Helpers exported to habit/boss submodules (pe_re_enemy_internal.h) */
double pe_enemy_rnd(void) { return rnd(); }
int pe_enemy_life200(void) { return life200(); }
int pe_enemy_want_facing(void) { return want_facing(); }
int pe_enemy_player_state(void) { return s_re.state; }
const Foe *pe_enemy_her_foe(void) { return s_re.foe >= 0 && s_re.foe < FOES ? &s_foe[s_re.foe] : NULL; }
int pe_enemy_her_frames(void) { return s_re.frames; }
void pe_enemy_takes_her(Foe *f) {
    double her[2];
    if (!g_PlayerEntity) return;
    her[0] = g_PlayerEntity->pos_x / 65536.0, her[1] = g_PlayerEntity->pos_z / 65536.0;
    if (pe_enemy_boss_begin(f, 0, 0, 1, her) >= 0)
        s_re.state = PE_RE_PLAYER_DIED, s_re.foe = (int)(f - s_foe), s_re.blow = 0, s_re.frames = 0;
}
void pe_enemy_her_waits(void) { s_re.waits = 1; }
int pe_enemy_player_fired(void) { return s_re.fired_at && (unsigned)g_BattleFrameCounter - (s_re.fired_at - 1) <= 1; }
const PeEnemyFoeView *pe_enemy_cur_view(void) { return s_v; }
void pe_enemy_face(Foe *f, int facing) { f->facing = facing; s_ctl->face(s_cur, f->facing); }
void pe_enemy_set_frame(double frame) { s_ctl->set_frame(s_cur, frame); }
void pe_enemy_turn_by(Foe *f, int want, int step) { turn_by(f, want, step); }
void pe_enemy_restart(Foe *f, int anim, int loop) { restart(f, anim, loop); }
void pe_enemy_step_along(Foe *f, double step) { step_along(f, step); }
void pe_enemy_step_travel(Foe *f) { step_travel(f); }
int pe_enemy_start_move(Foe *f, int move) { return start_move(f, move); }
static const char *import_store(void) {
    static char store[1100];
    if (!store[0] && pe_mod_path(store, sizeof store, "import/store")) store[0] = 0;
    return store;
}
static void step_shape(Foe *f);
const PeEnemyControlApi *pe_enemy_ctl(void) { return s_ctl; }
int pe_enemy_cur_index(void) { return s_cur; }
Foe *pe_enemy_foes(void) { return s_foe; }
void pe_enemy_go(double dx, double dz) { go(dx, dz); }
void pe_enemy_play(Foe *f, int anim, int loop) { play(f, anim, loop); }
int pe_enemy_find_anim(const PeEnemyPack *pack, const char *name) { return pack_anim(pack, name); }
int pe_enemy_land(Foe *f, int damage200, int floor200, int power) { return land(f, damage200, floor200, power); }
void pe_enemy_step_shape(Foe *f) { step_shape(f); }
static void wear_shape(const Foe *f, const PeReShape *shape);
void pe_enemy_wear_shape(const Foe *f, const PeReShape *shape) { wear_shape(f, shape); }
static void let_go(Foe *f);
void pe_enemy_let_go(Foe *f) { let_go(f); }
const char *pe_enemy_import_store(void) { return import_store(); }
static int leaves_for_scene(void);
static int grab_busy(const Foe *f);
void pe_enemy_bleed(Foe *f, int n) { bleed(f, n); }
void pe_enemy_idle(Foe *f) { idle(f); }
int pe_enemy_part_xz(Foe *f, int part, int out_re2, double out[2]) { return part_xz(f, part, out_re2, out); }
int pe_enemy_leaves_for_scene(void) { return leaves_for_scene(); }
int pe_enemy_grab_busy(const Foe *f) { return grab_busy(f); }
void pe_enemy_hit_with(Foe *f, int power) { hit_with(f, power); }
int pe_enemy_staggers_her(Foe *f, int move) {
    f->move = move;
    if (!land(f, -1, 0, 1)) return 0;
    s_re.strike = s_cur, s_re.strike_blow = move;
    return 1;
}
static int start_grip(Foe *f);
int pe_enemy_start_grip(Foe *f) { return start_grip(f); }
PeAttackPace *pe_enemy_pace(void) { return &s_pace; }
int pe_enemy_fin_foe(void) { return s_fin.foe; }
void pe_enemy_fin_set_over(int over) { s_fin.over = over; }
void pe_enemy_carry_aya(double x, double z) {
    if (s_re.state == PE_RE_PLAYER_STRUCK) s_re.pin_x = (int)lround(x * 65536), s_re.pin_z = (int)lround(z * 65536);
}

/* ---- holds ---- */

static int grab_busy(const Foe *f) {
    if ((!f->habit->hold && !f->habit->grip) || f->habit->cling) return 0;
    for (int i = 0; i < FOES; i++) {
        const Foe *o = &s_foe[i];
        if (o == f || !o->used || !(o->holding || o->gripping) || !o->habit || o->habit->cling) continue;
        if (o->gripping && o->habit->grip == f->habit->grip && f->habit->grip->together) continue;
        return 1;
    }
    return 0;
}

static int clinging(void) {
    int n = 0;
    for (int i = 0; i < FOES; i++) n += s_foe[i].used && s_foe[i].holding && s_foe[i].habit && s_foe[i].habit->cling;
    return n;
}
static int s_cling_time;             /* EM29.C's Hold_time */

static int angle_to(double fx, double fz, double tx, double tz, int same);
int pe_enemy_her_way(void) { return g_PlayerEntity ? (g_PlayerEntity->rot_y + 0x800) & 0xFFF : 0; }
void pe_enemy_her_turned(int way) { if (g_PlayerEntity) g_PlayerEntity->rot_y = (short)((way + 0x800) & 0xFFF); }
int pe_enemy_her_along(int facing) { return g_PlayerEntity && pe_pair_along(pe_enemy_her_way(), facing); }

/* A landed hold: she is held in front of it (a clinging one leaves her where she stands) */
static void start_hold(Foe *f) {
    const PeHabit *h = f->habit;
    if (f->dmg.no_hold || grab_busy(f) || s_at_aya || pe_re_slip_busy()) return;   /* (none holds the partner) */
    if (!h->cling && s_ctl->hold(s_cur, h->hold_at ? h->hold_at / f->per : f->pack->radius * 1.6)) return;   /* another holds her */
    f->hold_from = (int)(s_v->aya_dist * f->per);
    if (!h->cling && g_PlayerEntity)
        pe_enemy_pair_begin(f, h->pair, abs(turn_diff(pe_enemy_her_way(), angle_to(s_v->aya_x, s_v->aya_z, f->x, f->z, pe_enemy_her_way()))) > 0x400,
                            h->crawls ? (int)(f->frame * 30.0 / f->pack->fps) : 0);
    f->hold = h->hold + (h->hold_spread ? (int)(rnd() * (h->hold_spread + 1)) : 0);
    f->holding = 1, f->hold_frame = 0;
    if (!h->cling) land(f, -1, 0, 1);                         /* the grab itself takes no life */
    else if (s_cling_time >= 226) land(f, PE_BLOW_KILLS, 0, 1);   /* three held her too long */
    if (f->anim >= 0 && !h->crawls) restart(f, f->anim, 1);   /* its attack clip goes round while it holds */
    pe_mod_log(MOD_ID, "battle: %s holds Aya", f->pack->name);
}

static void let_go(Foe *f) {
    if (!f->habit->cling) s_ctl->hold(s_cur, 0);
    if (f->holding) pe_enemy_pair_parts(f);
    f->holding = f->took = 0;
    const int off = f->habit->crawls && s_v->aya_hp > 0 ? pack_anim(f->pack, "crawl_off") : -1;
    if (off < 0) { idle(f); return; }
    f->state = ST_SPENT, f->attack = 0, f->blow = NULL, f->move = 16;
    restart(f, off, 0);
}

/* What the enemies' own routines start (their sounds, shakes and effects), as the game's service gives it */
#define RE_API_HAS(api, member) ((api) && (api)->struct_size >= offsetof(PeRePlayApi, member) + sizeof (api)->member && (api)->member)
static int player_number(void) {
    const PeRePlayApi *api = re_api();
    return RE_API_HAS(api, player) ? api->player() : 0;
}
static int host_rnd(void *ctx) { (void)ctx; return (int)(rnd() * 256); }
static void host_sound(void *ctx, int se) {
    const Foe *f = ctx;
    const PeRePlayApi *api = re_api();
    if (RE_API_HAS(api, battle_sound)) api->battle_sound((unsigned)f->kind, (unsigned)se);
}
static void host_shake(void *ctx, int motor, int frames, int from, int to, int delay) {
    (void)ctx;
    const PeRePlayApi *api = re_api();
    if (RE_API_HAS(api, battle_shake)) api->battle_shake(motor, frames, from, to, delay);
}
/* RE2's effect at one of its parts, in RE2's turn (0 faces +x) */
static void host_blood(void *ctx, uint32_t effect, int part, int turn, int spread) {
    Foe *f = ctx;
    static const double none[3] = {0, 0, 0};
    const PeRePlayApi *api = re_api();
    double at[3], x = s_v->x, z = s_v->z, up = f->lift;
    if (!RE_API_HAS(api, battle_effect)) return;
    if (part >= 0 && f->actor && !s_ctl->bone_point(s_cur, part, none, at))
        x = at[0], z = at[2], up = f->actor->pos_y / 65536.0 - at[1];
    if (spread)
        x += (rnd() * 2 - 1) * spread / f->per, z += (rnd() * 2 - 1) * spread / f->per, up += (rnd() * 2 - 1) * spread / f->per;
    api->battle_effect(x, z, up * f->per, effect, (f->facing - 0x400 + turn) & 0xFFF);
}

void pe_enemy_foe_blood(Foe *f, uint32_t effect, int part, int turn) { host_blood(f, effect, part, turn, 0); }
void pe_enemy_blood_off(Foe *f, uint32_t effect, int part, int x, int y, int z) {
    const double off[3] = {x / f->per, y / f->per, z / f->per};
    const PeRePlayApi *api = re_api();
    double at[3];
    if (RE_API_HAS(api, battle_effect) && f->actor && !s_ctl->bone_point(s_cur, part, off, at))
        api->battle_effect(at[0], at[2], (f->actor->pos_y / 65536.0 - at[1]) * f->per, effect, (f->facing - 0x400) & 0xFFF);
}
void pe_enemy_foe_sound(const Foe *f, int se) { host_sound((void *)(uintptr_t)f, se); }

/* Em10_mv03, she gets away from one on the floor: Leon stamps on its head (frame 0x16, its sound 2), Claire kicks
 * it (frame 0x1B, its sound 8), and it bleeds from the head; then it is dead */
static void step_spent(Foe *f) {
    const int count = (int)(f->frame * 30.0 / f->pack->fps), stamps = !(player_number() & 1);
    if (f->crawl_turn != count && count == (stamps ? 0x16 : 0x1B)) {
        if (stamps) host_blood(f, 0x8001000, 0, 0, 0);
        pe_enemy_limbs_head_goes(f, stamps);
        host_sound(f, stamps ? 2 : 8), host_shake(f, 1, 4, 250, 250, 0);
    }
    if (f->crawl_turn != count && count >= 23 && count <= 41 && (count & 1))
        host_blood(f, 0x1000, 8, (host_rnd(NULL) << 2) - 0x200, 0);
    f->crawl_turn = count;
    pe_enemy_pair_goes(f, PE_PAIR_PARTS, count);
    if (!s_v->clip_done || pe_enemy_limbs_head_rolls(f)) return;
    s_ctl->set_death_pose(s_cur, 60);
    s_ctl->defeat(s_cur);
}

/* A bite that RE2 never lets be her last (Pl_life_down's floor): 1 if it was, leaving her what little she can have */
static int spare_bite(Foe *f, int damage200) {
    const int life = life200();
    if (hp_of200(damage200) < s_v->aya_hp || life < 2) { land(f, damage200, 0, 1); return 0; }
    land(f, life - 1, 0, 1);
    return 1;
}

/* Holding her: it bites on the habit's frame of each round of its attack clip, or on its own schedule;
 * the hold's timer falls each frame, and more on a frame she presses a key that counts */
enum { GRAB_FRAMES = 5 };            /* EM10's move 11 */
static int room_zombie(const Foe *f) { return f->slot >= 0 && f->kind >= 0x10 && f->kind <= 0x1f; }
enum { LOST_FRAMES = 90 };           /* how long it looks for one who slipped away: 3 seconds */
static void step_hold(Foe *f) {
    const PeHabit *h = f->habit;
    if (pe_re_slip_can() && s_v->aya_hp > 0 && f->hold < 0 && room_zombie(f)) {   /* she is too small to throw it off, or to kick it dead */
        s_ctl->hold(s_cur, 0);
        pe_enemy_pair_parts(f);
        f->holding = f->took = 0, f->lost = LOST_FRAMES, s_re.slipped = 1;
        if (!pe_enemy_flinch_lets_slip(f)) idle(f);
        pe_re_slip_from(s_cur);
        pe_mod_log(MOD_ID, "battle: %s loses her", f->pack->name);
        return;
    }
    if (s_v->aya_hp <= 0 || f->hold < 0 || (h->hold_max && f->hold_frame >= h->hold_max)) {
        const int thrown = s_v->aya_hp > 0 && f->hold < 0 && room_zombie(f) && !h->crawls;
        if (s_v->aya_hp > 0 && f->hold < 0 && room_zombie(f) && !h->crawls) {   /* (one on the floor she kicks off dies) */
            pe_enemy_limbs_break_free(f);
            /* Em10_mv03: thrown back, it staggers a zombie it falls against */
            for (int k = 0; k < FOES; k++) {
                Foe *o = &s_foe[k];
                if (o == f || !o->used || o->gone || !o->pack || !room_zombie(o) || o->habit->crawls) continue;
                const double dx = o->x - f->x, dz = o->z - f->z;
                const double d2 = dx * dx + dz * dz, reach = 2200.0 / f->per;
                if (d2 > 0 && d2 <= reach * reach) {
                    if (!pe_enemy_flinch_shoved(o, f)) continue;
                    o->blow_done = 0;
                    pe_mod_log(MOD_ID, "battle: %s, thrown off, staggers %s", f->pack->name, o->pack->name);
                    break;
                }
            }
        }
        let_go(f);
        if (thrown) pe_enemy_flinch_thrown(f);
        return;
    }
    if (f->took > 1) {   /* the grab: its hold's timer and bites start after it */
        f->took--;
        if (pe_enemy_falls_has(f, PE_RE2_ZOMBIE_GRABS)) pe_enemy_falls_show(f, PE_RE2_ZOMBIE_GRABS, GRAB_FRAMES - f->took);
        else s_ctl->set_frame(s_cur, 0);
        f->frame = 0;
        pe_enemy_pair_goes(f, PE_PAIR_TAKES, GRAB_FRAMES - f->took);
        if (f->took == 1 && pack_anim(f->pack, "grab_hold") >= 0) f->took = 0, restart(f, pack_anim(f->pack, "grab_hold"), 1);
        return;
    }
    if (h->crawls) {   /* its grab plays once, and then it holds */
        const int held = pack_anim(f->pack, "crawl_hold");
        if (f->anim != held) {
            pe_enemy_pair_goes(f, PE_PAIR_TAKES, (int)(f->frame * 30.0 / f->pack->fps));
            if (s_v->clip_done) restart(f, held, 1);
            return;
        }
    }
    pe_enemy_pair_goes(f, PE_PAIR_HOLDS, (int)(f->frame * 30.0 / f->pack->fps));
    if (h->cling) s_cling_time = clinging() >= 3 ? s_cling_time + 1 : 0;
    double bite = h->bite_frame * f->pack->fps / 30.0;
    if (f->attack > 0 && f->attack <= f->pack->attacks) bite = f->pack->attack[f->attack - 1].hit;
    const int crossed = h->bite_every ? f->hold_frame >= h->bite_first && (f->hold_frame - h->bite_first) % h->bite_every == 0 :
                        f->frame < f->prev_frame ? bite > f->prev_frame || bite <= f->frame :
                        bite > f->prev_frame && bite <= f->frame;
    if (h->bite_damage && crossed) {
        if (!h->crawls) land(f, h->bite_damage, 0, 1);
        else if (spare_bite(f, h->bite_damage)) f->hold = -1;
    }
    const uint32_t keys = h->hold_keys == PE_KEYS_ANY ? 0xFFFFFFFFu : PE_PAD_GACHA;
    f->hold -= h->hold_fall + pe_re_struggles(keys) * h->hold_press;
    f->hold_frame++;
}

/* ---- grips ---- */

static unsigned s_let_go_at;         /* the frame one of several on her last let go, and which */
static int s_let_go_by = -1;

static double root_height(const Foe *f) {   /* RE2 units over the floor, as it is drawn */
    static const double none[3] = {0, 0, 0};
    double at[3];
    if (!f->actor || s_ctl->bone_point(s_cur, 0, none, at)) return f->lift * f->per;
    return (f->actor->pos_y / 65536.0 - at[1]) * f->per;
}

static const PeReEnemyPlacement *placed_at(int slot);
static void grip_in(const Foe *f, PeGripIn *in) {
    const FieldActor *aya = g_PlayerEntity;
    const PeReEnemyPlacement *e = f->slot >= 0 ? placed_at(f->slot) : NULL;
    const int together = f->habit->grip->together;
    *in = (PeGripIn){0};
    in->press = pe_re_struggles(PE_PAD_GACHA) != 0;
    in->shot = s_fired_at == (unsigned)g_BattleFrameCounter;
    in->clip_done = s_v->clip_done;
    in->life = life200();
    in->type = e ? e->behaviour : 0;
    in->dist = s_v->aya_dist * f->per;
    in->bearing = s_v->aya_bearing;
    in->round = turn_diff(pe_enemy_her_way(), dir_xz(s_v->aya_x, s_v->aya_z, s_v->x, s_v->z));
    in->behind = abs(in->round) > 0x400;
    in->player = player_number();
    in->taken = s_re.state == PE_RE_PLAYER_STRUCK || (!f->gripping ? 0 : grab_busy(f)) ||
                (together && s_let_go_by >= 0 && s_let_go_by != s_cur && (unsigned)g_BattleFrameCounter - s_let_go_at <= 1);
    in->survived = f->grip_survived;
    in->killed = s_v->aya_hp <= 0;
}

static PeGripHost grip_host(Foe *f) { return (PeGripHost){f, host_rnd, host_sound, host_shake, host_blood}; }

/* What a frame of its grip asks of the battle. Its place is where RE2 puts it: the pack's clips keep RE2's own root
 * heights (seat_clip), so its lift is its origin's height. */
static void grip_does(Foe *f, int did) {
    PeGripState *g = &f->grip;
    const double ax = s_v->aya_x, az = s_v->aya_z;
    if (did & PE_GRIP_CLIP) restart(f, pack_anim(f->pack, pe_grip_clip(f->habit->grip, g->clip)), g->loop);
    double x = s_v->x + f->go_x, z = s_v->z + f->go_z;
    if (g->place == PE_GRIP_ON_HER) {
        const int hers = pe_enemy_her_way();
        const double t = hers * 2 * PE_PI / 4096.0, w = (hers + g->around) * 2 * PE_PI / 4096.0;
        const double ahead = g->at_head ? PE_RE2_HEAD_AHEAD / f->per : 0;
        const double tx = ax + sin(t) * ahead + sin(w) * g->out / f->per, tz = az + cos(t) * ahead + cos(w) * g->out / f->per;
        go(tx - x, tz - z);
        x = tx, z = tz;
    }
    if (g->turn && (x != ax || z != az)) turn_by(f, dir_xz(x, z, ax, az), g->turn);
    if (g->spin) f->facing = (f->facing + g->spin) & 0xFFF, s_ctl->face(s_cur, f->facing);
    if (g->place == PE_GRIP_FREE && g->ahead) {
        const double a = (f->facing + g->drift_turn) * 2 * PE_PI / 4096.0;
        go(sin(a) * g->ahead / f->per, cos(a) * g->ahead / f->per);
    }
    f->lift = (int)lround(g->up / f->per);
    s_ctl->set_lift(s_cur, f->lift);
    if (did & PE_GRIP_LETS_GO) {
        if (!f->holding && s_v->aya_hp > 0) s_re.freed = s_cur;
        s_let_go_at = (unsigned)g_BattleFrameCounter, s_let_go_by = s_cur;
    }
    if (!f->holding && g->held) pe_mod_log(MOD_ID, "battle: %s holds Aya", f->pack->name);
    f->holding = g->held;
    if (did & PE_GRIP_BITES) {
        f->move = f->habit->grip_move;
        if (g->spares) f->grip_survived = spare_bite(f, g->damage);
        else land(f, g->damage, 0, 1);
    }
    if (!(did & (PE_GRIP_OVER | PE_GRIP_DIES))) return;
    pe_mod_log(MOD_ID, "battle: %s is off Aya", f->pack->name);
    f->gripping = f->holding = 0, f->settling = 1;
    if ((did & PE_GRIP_DIES) && f->kind == 0x27) pe_enemy_young_fatal(f, g->speed);
    else if (did & PE_GRIP_DIES) s_ctl->defeat(s_cur);
    else idle(f);
}

/* It sets about getting onto her: 1, or 0 when its pack has none of the clips (one built without RE-Play's) */
static int start_grip(Foe *f) {
    const PeGrip *grip = f->habit->grip;
    const int clip = grip ? pack_anim(f->pack, pe_grip_clip(grip, 0)) : -1;
    if (clip < 0 || !g_PlayerEntity || grab_busy(f) || s_at_aya) return 0;
    PeGripIn in;
    grip_in(f, &in);
    if (in.taken) return 0;
    in.up = root_height(f) + f->pack->anim[clip].data[1] * f->per;
    if (in.up < 0) in.up = 0;
    const PeGripHost h = grip_host(f);
    f->gripping = 1, f->grip_survived = 0, f->settling = 0;
    f->state = ST_ATTACK, f->attack = 0, f->blow = NULL, f->move = f->habit->grip_move;
    f->attacks_started++;
    s_ctl->spend_turn(s_cur);
    pe_mod_log(MOD_ID, "battle: %s goes for Aya (its %s grip)", f->pack->name, grip->name);
    grip_does(f, pe_grip_start(grip, &f->grip, &in, &h));
    return 1;
}
static void step_grip(Foe *f) {
    PeGripIn in;
    grip_in(f, &in);
    const PeGripHost h = grip_host(f);
    f->grip_survived = 0;
    grip_does(f, pe_grip_step(f->habit->grip, &f->grip, &in, &h));
}

/* ---- flinches ---- */

/* The RE2 weapon number of the gun in Aya's hand: an RE2 gun is its own; of Aya's own guns her
 * shotguns count as RE2's shotgun (7), her launchers as its grenade launcher (9), the rest its handgun */
static int re2_weapon(void) {
    const ItemDataRecord *gun = Inv_EquippedWeaponRecord();
    const PeRePlayApi *api = re_api();
    if (gun && api && api->struct_size >= offsetof(PeRePlayApi, weapon_item) + sizeof api->weapon_item && api->weapon_item) {
        const int item = api->weapon_item(gun);
        if (item > 0 && item < 20) return item;
    }
    return gun && gun->kind == 2 ? 7 : gun && gun->kind == 5 ? 9 : 2;
}

/* (the partner's shots are the handgun's, W_no 2) */
int pe_enemy_body_width(const Foe *f) { return body_for(f)->box[0].w; }
int pe_enemy_weapon_on(const Foe *f) { return f->partner_shot > 0 ? 2 : re2_weapon(); }
int pe_enemy_weapon(void) { return pe_enemy_weapon_on(&s_foe[s_cur]); }

static PeFlinchTallyRule tally_rule(const PeHabit *h) {
    return (PeFlinchTallyRule){h->flinch_add, h->flinch_add_low, h->flinch_need, h->flinch_decay, h->flinch_low_force,
                               h->flinch_low_stops};
}

/* A hit that took life: the clip it flinches with, or -1. Counts the hit for a PE_FLINCH_COUNT habit
 * even when it then can't flinch. */
static int flinch(Foe *f) {
    const PeHabit *h = f->habit;
    if (f->g5_due) return -1;                 /* it is finishing its move before it dies (Em36_die_wait) */
    const PeEnemyPack *pack = f->pack;
    const int hurt = pack->role[PE_ANIM_HURT];
    const int back = pack_anim(pack, "hurt_back"), alt = pack_anim(pack, "hurt_alt");
    const double alt_chance = h->flinch_alt16 / 16.0;
    if (h->flinch == PE_FLINCH_NONE) return -1;
    if (h->flinch == PE_FLINCH_WEAPON) {
        const int k = h->flinch_by_weapon[re2_weapon()];
        if (!k) return -1;
        if (k == 1) return alt >= 0 ? alt : hurt;
    }
    if (h->flinch == PE_FLINCH_COUNT) {
        const int cap = s_v->hp_max;
        const int low = h->flinch_low > 0 && cap > 0 && (long long)s_v->hp * h->flinch_life < (long long)h->flinch_low * cap;
        const int own = pe_enemy_g23_flinch(f, low);
        if (own == PE_G23_NOT_COUNTED) return -1;
        const PeFlinchTallyRule rule = tally_rule(h);
        PeFlinchTally t = {f->flinch_count, f->flinch_timer, f->flinch_low_done};
        const int now = pe_flinch_tally_hit(&rule, &t, re2_weapon(), low, own == PE_G23_COUNTED);
        f->flinch_count = t.count, f->flinch_timer = t.timer, f->flinch_low_done = t.low_done;
        if (!now) return -1;
        if (own != PE_G23_USUAL) return own;   /* a clip, or none (-1) */
        if (low && h->flinch_low_alt) return alt >= 0 ? alt : hurt;
    }
    if (h->flinch == PE_FLINCH_ODDS) {
        for (const PeMoveSpan *n = h->flinch_not_in; n && n->to; n++)
            if (f->state == ST_ATTACK && f->move == n->move && f->frame >= n->from && f->frame < n->to) return -1;
        if (f->state == ST_STILL || f->state == ST_LEAP || f->state == ST_ABOUT) return -1;
        if (!h->flinch_odds || !pe_flinch_odds_hit(h->flinch_odds, &f->flinch_odds, re2_weapon(), rnd)) return -1;
    }
    if (h->flinch_front[0] || h->flinch_behind[0]) {
        const char *const *two = abs(s_v->aya_bearing) < 0x400 ? h->flinch_front : h->flinch_behind;   /* (DAMAGE_FLG_HIT_FRONT) */
        const int a = two[0] ? pack_anim(pack, two[0]) : -1, b = two[1] ? pack_anim(pack, two[1]) : -1;
        if (a >= 0) return b >= 0 && rnd() < 0.5 ? b : a;
    }
    if (alt >= 0 && h->flinch_alt_any && rnd() < alt_chance) return alt;
    if (abs(s_v->aya_bearing) > 0x400) {
        if (back >= 0) return back;
    } else if (alt >= 0 && rnd() < (h->flinch_alt16 ? alt_chance : 0.5)) {
        return alt;
    }
    return hurt;
}

static void step_flinch_count(Foe *f) {
    const PeHabit *h = f->habit;
    pe_flinch_odds_frame(&f->flinch_odds);
    if (h->flinch != PE_FLINCH_COUNT) return;
    const PeFlinchTallyRule rule = tally_rule(h);
    PeFlinchTally t = {f->flinch_count, f->flinch_timer, f->flinch_low_done};
    pe_flinch_tally_frame(&rule, &t);
    f->flinch_count = t.count, f->flinch_timer = t.timer;
}

/* ---- leaps ---- */

static int leap_start(Foe *f) {
    const PeLeap *l = f->habit->leap;
    const PeJump *j = f->habit->jump;
    if (!l || !j || f->leap_rest > 0) return 0;
    const double re2 = s_v->aya_dist * f->per;
    const int off = abs(s_v->aya_bearing);
    int k = 0;
    while (l[k].least && !(re2 >= l[k].least && re2 < l[k].most && off >= l[k].cone_lo && off < l[k].cone_hi)) k++;
    if (!l[k].least) { f->leap_rolled = 0; return 0; }
    if (f->leap_rolled == k + 1 || pack_anim(f->pack, pe_jump_clip_name(PE_JUMP_AIR)) < 0) return 0;
    f->leap_rolled = k + 1, f->springs = 0;
    if ((int)(rnd() * 8) >= (life200() >= l[k].split ? l[k].chance8 : l[k].chance8_low)) return 0;
    return pe_enemy_start_leap(f);
}

int pe_enemy_start_leap(Foe *f) {
    const PeJump *j = f->habit->jump;
    const double re2 = s_v->aya_dist * f->per;
    if (!j || pack_anim(f->pack, pe_jump_clip_name(PE_JUMP_AIR)) < 0) return 0;
    const int start = pack_anim(f->pack, pe_jump_clip_name(PE_JUMP_WINDUP));
    f->state = ST_LEAP;
    pe_enemy_g4_pounces(f);
    if (pe_jump_start(j, &f->jump, start >= 0, re2, rnd()) == PE_JUMP_PLAY_AIR)
        restart(f, pack_anim(f->pack, pe_jump_clip_name(PE_JUMP_AIR)), 0);
    else
        restart(f, start, 0);
    s_ctl->spend_turn(s_cur);
    pe_mod_log(MOD_ID, "battle: %s leaps", f->pack->name);
    return 1;
}

static int bite_reaches(Foe *f, const PeJumpBite *b) {
    if (life200() <= 0) return 0;
    if (b->test == PE_JUMP_TEST_PART) {
        double p[2];
        if (part_xz(f, b->part, b->out, p)) return 0;
        return hypot(p[0] - s_v->aya_x, p[1] - s_v->aya_z) * f->per < b->near;
    }
    return s_v->aya_bearing >= b->cone_lo && s_v->aya_bearing < b->cone_hi && s_v->aya_dist * f->per < b->near;
}

static void step_leap(Foe *f) {
    if (pe_enemy_g4_clings(f)) return;
    const PeJump *j = f->springs ? &pe_re2_g4_spring : f->habit->jump;
    const PeEnemyPack *pack = f->pack;
    const int air = pack_anim(pack, pe_jump_clip_name(PE_JUMP_AIR));
    int play_clip = pe_jump_step(j, &f->jump, (int)(f->frame * 30.0 / pack->fps), s_v->clip_done, s_v->aya_dist * f->per, rnd());
    int clip = -1;
    if (play_clip == PE_JUMP_PLAY_AIR) clip = air;
    else if (play_clip == PE_JUMP_PLAY_FALL && (clip = pack_anim(pack, pe_jump_clip_name(PE_JUMP_FALL))) < 0) clip = air;
    else if (play_clip == PE_JUMP_PLAY_LAND && (clip = pack_anim(pack, pe_jump_clip_name(PE_JUMP_LAND))) < 0) {
        f->jump.phase = PE_JUMP_DONE;
        play_clip = PE_JUMP_PLAY_IDLE;
    }
    if (clip >= 0) restart(f, clip, 0);
    turn_by(f, want_facing(), f->jump.phase == PE_JUMP_WINDUP ? j->windup_turn : j->air_turn);
    if (f->jump.phase == PE_JUMP_FALL && j->hold_frame >= 0 && air >= 0 && f->anim == air && pack->anim[air].frames > 0) {
        const double at = j->hold_frame * pack->fps / 30.0;
        s_ctl->set_frame(s_cur, at < pack->anim[air].frames - 1 ? at : pack->anim[air].frames - 1);
    }
    if (f->jump.moved) step_along(f, f->jump.moved / f->per);
    s_ctl->set_lift(s_cur, f->jump.rise > 0 ? (int)lround(f->jump.rise / f->per) : 0);
    if (clip < 0) {
        const int k = pe_jump_bite_open(j, &f->jump, (int)(f->frame * 30.0 / pack->fps));
        if (k >= 0 && bite_reaches(f, &j->bite[k])) {
            pe_jump_bit(&f->jump, k);
            f->move = j->bite[k].move;
            land(f, pe_jump_bite_damage(&j->bite[k], life200()), j->bite[k].floor, 1);
        }
    }
    if (play_clip == PE_JUMP_PLAY_IDLE) {
        f->springs = 0;
        s_ctl->set_lift(s_cur, 0);
        f->leap_rest = j->rest;
        idle(f);
    }
}

static int s_taker;                  /* the room slot of the one that has her as the battle opens, plus 1; 0 none */
static PeReFieldBlow s_taker_blow;   /* what it landed in the room (move -1: nothing) */

static int grabs(Foe *f);
int pe_enemy_grabs(Foe *f) { return grabs(f); }
int pe_enemy_grabs_from_floor(Foe *f) {
    const int none = f->dmg.no_hold;
    f->dmg.no_hold = 0;
    const int holds = grabs(f);
    f->dmg.no_hold = none;
    return holds;
}
/* It has her at once, with nothing to dodge (EM10.C routine 0x301). 1 when it took hold. */
static int grabs(Foe *f) {
    if (f->habit->blows) {
        const PeBlow *b = f->habit->blows;
        while (b->move >= 0 && !b->hold) b++;
        if (b->move < 0 || !start_move(f, b->move)) return 0;
    } else {
        /* RE2's hold (its move 12), begun after as long as its grab (11) takes. A pack holds only so many clips: one
         * with no room for it plays its attack's */
        const int hold = pack_anim(f->pack, "grab_hold");
        if (hold < 0 && (!f->pack->attacks || f->pack->attack[0].anim < 0)) return 0;
        begin_attack(f, ATTACK_NAMED, hold >= 0 ? hold : f->pack->attack[0].anim, NULL, 12);
        f->took = GRAB_FRAMES + 1;
    }
    f->blow_done = 1;
    turn_by(f, want_facing(), 0x800);                      /* (Goto00 0x800: it turns to her as it takes her) */
    start_hold(f);
    if (!f->holding) f->took = 0, idle(f);
    return f->holding;
}

/* A room's zombie that grabs as RE2's do: on its feet, with an arm to do it */
static int grabber(const Foe *f) {
    return room_zombie(f) && f->habit->hold && !f->habit->crawls && !f->habit->blows && !f->dmg.crawling && !f->dmg.no_hold;
}

/* The blow it landed in the room lands: what has her by it holds her from here on, a dog is thrown back off her, and
 * the rest have struck once. */
static int struck_her(Foe *f, const PeReFieldBlow *blow) {
    if (s_v->aya_hp <= 0 || grab_busy(f)) return 0;
    pe_mod_log(MOD_ID, "battle: opens with %s's blow, move %d", f->pack->name, blow->move);
    pe_attack_started(&s_pace, (unsigned)g_BattleFrameCounter);
    if (f->habit == pe_enemy_habit_of(0x21) && blow->move == PE_RE2_CROW_HITS) return pe_enemy_staggers_her(f, blow->move);
    if (f->habit->grip) {
        if (!start_grip(f)) return 0;
        if (blow->up > 0) f->grip.up = blow->up;           /* a crow is up at her head */
        return 1;
    }
    const PeBlow *b = f->habit->blows;
    while (b && b->move >= 0 && b->move != blow->move) b++;
    if (b && b->move >= 0 && b->hold && f->habit->hold) return grabs(f);
    f->move = blow->move;
    if (!land(f, blow->damage, blow->floor, 1)) return 0;
    if (f->kind == 0x22 || f->kind == 0x24) f->wait[0] = 40;   /* Em22_mv08, Em22_mv09, Em24_mv08, Em24_mv09 */
    if (blow->poison && !s_re.poisoned) s_re.poisoned = 1, pe_mod_log(MOD_ID, "battle: Aya is poisoned");
    if (pe_enemy_beast_is(f)) pe_enemy_beast_bit(f, blow);
    else if (f->kind == 0x2A && f->habit->ended) f->habit->ended(f, blow->move);   /* Mr. X's wait before the next */
    s_ctl->spend_turn(s_cur);
    return 1;
}

/* The battle opened on its grab: it has her as in the room. One still busy at what it did in the room, or with no
 * arms, fights like any other. */
static int takes_her(Foe *f) {
    if (!s_taker || s_taker != f->slot + 1) return 0;
    s_taker = 0;
    if (!room_zombie(f)) return s_taker_blow.move >= 0 && struck_her(f, &s_taker_blow);
    if (!f->habit->hold || f->dmg.no_hold || f->state != ST_IDLE || s_v->aya_hp <= 0 || s_v->hurt || grab_busy(f))
        return 0;
    return grabs(f);
}

/* ---- the frame ---- */

/* The attack under way, a frame: its blow's test, its turn, its habit's own rule. 1 while it goes on. */
static int step_attack(Foe *f) {
    const PeEnemyPack *pack = f->pack;
    const PeEnemyAttack *atk = f->attack >= 1 && f->attack <= pack->attacks ? &pack->attack[f->attack - 1] : NULL;
    const PeBlow *bl = f->blow;
    const int count = (int)(f->frame * 30.0 / pack->fps);   /* RE2's Move_cnt */
    int done = s_v->clip_done;
    if (bl && bl->test != PE_TEST_CLIP) {
        const int at_partner = s_at_aya != NULL, frames = f->part_frames;
        int hits = blow_test(f, bl, count);
        if (f->kind == 0x25 && !f->blow_done && (at_partner ? s_at_aya->aya_hp > 0 : !hits && pe_enemy_partner_open(s_cur))) {
            double kept[2][4][2];                          /* (EM25_S0.C Em25_atck_ck: either of them, Aya first) */
            memcpy(kept, f->part_at, sizeof kept);
            pe_enemy_turns_to(!at_partner);
            f->part_frames = frames;
            for (int i = 0; i < 2; i++) memmove(f->part_at[i][0], f->part_at[i][1], 3 * sizeof f->part_at[i][0]);
            const int other = blow_test(f, bl, count);
            memcpy(f->part_at, kept, sizeof kept);
            if (other) hits = 1;
            else pe_enemy_turns_to(at_partner);
        }
        if (hits) {
            f->blow_done = 1;
            if (f->habit->grip && bl->hold && !f->grip.rest && f->from < f->habit->grip_from && start_grip(f)) return 1;
            if (f->habit->hold && bl->hold && !f->dmg.no_hold) start_hold(f);
            else hit_with(f, atk ? atk->power : 1);
            if (f->habit->landed) f->habit->landed(f, bl->move);
        }
        pe_enemy_turns_to(at_partner);
    } else if (atk && !f->blow_done && f->frame >= atk->hit) {
        f->blow_done = 1;
        if (s_v->aya_hp > 0 && s_v->aya_dist <= attack_reach(f, f->attack - 1) * 1.15 && abs(s_v->aya_bearing) < 0x300) {
            /* a hold (every blow of a habit without a list, else the blows marked): its bites take the
             * life, not the grab; a legless crawling zombie bites her ankle for 5 */
            if (f->dmg.crawling && f->kind >= 0x10 && f->kind <= 0x1F) land(f, pe_enemy_habit_on_floor(f->kind)->bite_damage, 0, 1);
            else if (f->habit->hold && !f->dmg.no_hold && (!f->habit->blows || (bl && bl->hold))) start_hold(f);
            else hit_with(f, atk->power);
        }
    }
    if (f->holding) return 1;
    if (bl && bl->turn) turn_by(f, want_facing(), bl->turn);
    if (f->habit->during) {
        const int next = f->habit->during(f, f->move, count, (int)(s_v->aya_dist * f->per), s_v->aya_bearing, life200());
        if (next == PE_STOP) done = 1;
        else if (next >= 0) {
            if (f->habit->ended) f->habit->ended(f, f->move);
            if (start_move(f, next)) return 1;
            done = 1;
        }
    }
    if (!done) return 1;
    if (f->habit->ended) f->habit->ended(f, f->move);
    idle(f);
    return 0;
}

/* Its next attack, its time bar full: its own RE2 choice where its habit has one (and the pack knows
 * its clips' moves), else its clips in turn within reach, else its clipless attack. 1 if it started one. */
static int choose_attack(Foe *f) {
    const PeEnemyPack *pack = f->pack;
    const int diff = s_v->aya_bearing, life = life200();
    const double dist = s_v->aya_dist;
    if (s_v->aya_hp <= 0) return 0;
    const int recovery = pe_enemy_licker_dispatch(f);
    if (recovery >= 0) return recovery;
    if (leap_start(f)) return 1;
    if (grabber(f))
        return pe_re2_zombie_takes(dist * f->per, diff, (f->dmg.limbs & PE_LIMB_ARM_R) != 0, (f->dmg.limbs & PE_LIMB_ARM_L) != 0) &&
               grabs(f);
    /* (Em10_mv03 is all a zombie on its feet has: with no arms it only walks at her) */
    if (room_zombie(f) && !f->habit->crawls && !f->habit->blows && !f->dmg.crawling) return 0;
    if (f->habit->grip && f->habit->grip_reach && pack_anim(pack, pe_grip_clip(f->habit->grip, 0)) >= 0)
        return dist * f->per < f->habit->grip_reach && dist * f->per > f->habit->grip_least &&
               abs(diff) <= (f->habit->cone ? f->habit->cone : 0x800) && start_grip(f);
    if (f->habit->choose && pack->attacks && pack->attack[0].move >= 0) {
        const int move = f->habit->choose(f, (int)(dist * f->per), diff, life);
        return move >= 0 && start_move(f, move);
    }
    if (pack->attacks) {
        const int cone = f->habit->cone ? f->habit->cone : 0x200;
        const PeBlow *named[PE_ENEMY_MAX_ANIMS];
        int nn = 0;
        for (const PeBlow *b = f->habit->blows; b && b->move >= 0 && nn < PE_ENEMY_MAX_ANIMS; b++) {
            int c = 0;
            while (c < pack->attacks && pack->attack[c].move != b->move) c++;
            if (b->clip && b->reach && c == pack->attacks && pack_anim(pack, b->clip) >= 0) named[nn++] = b;
        }
        const int n = pack->attacks + nn;
        /* a blow kept for while she reels is tried first, as RE2 turns to it whatever else it was doing */
        for (int k = 0; k < 2 * n; ++k) {
            const int c = (f->attacks_started + k) % n;
            const PeBlow *b = c < pack->attacks ? blow_of(f, c) : named[c - pack->attacks];
            if (f->habit->blows && !b) continue;   /* a clip RE2's move isn't known for */
            if (k < n && (!b || b->when != PE_WHEN_REELING)) continue;
            if (!blow_may_start(f, b, diff, cone, life)) continue;
            const double least = b && b->least ? b->least / f->per : 0;
            const double reach = c < pack->attacks ? attack_start_reach(f, c) : b->reach / f->per;
            if (dist > reach || dist < least) continue;
            if (c >= pack->attacks) {
                if (start_move(f, b->move)) return 1;
                continue;
            }
            begin_attack(f, c + 1, pack->attack[c].anim, b, b ? b->move : pack->attack[c].move);
            return 1;
        }
    }
    const PeStill *st = &f->habit->still;
    if (st->reach && abs(diff) <= st->cone && dist * f->per <= st->reach && dist * f->per >= st->least &&
        pack->role[PE_ANIM_IDLE] >= 0) {
        if (f->habit->mouth && f->shape.on) {              /* Em37_K_mv00: its rest over (Kuchi_at_timer) */
            if (f->mouth_rest) return 0;
            pe_re2_shape_g5_bite(&f->shaping), f->bite = PE_RE2_G5_REARS;
        }
        f->state = ST_STILL, f->blow_done = 0;
        restart(f, pack->role[PE_ANIM_IDLE], f->bite != PE_RE2_G5_SWAYS);
        s_ctl->spend_turn(s_cur);
        return 1;
    }
    return 0;
}

/* Its clipless attack: it lands half way through its still clip, or, with a mouth that reaches out
 * (Em37_K_mv01), on the first frame of its reach that finds her, with its cry as the reach ends */
static int step_still(Foe *f) {
    const PeStill *st = &f->habit->still;
    const PeEnemyAnim *an = &f->pack->anim[f->anim];
    const int mouth = f->habit->mouth && f->shape.on, reaches = mouth && f->bite == PE_RE2_G5_REACHES;
    if (mouth && f->bite == PE_RE2_G5_SHAKES && !f->cried) f->cried = 1, pe_enemy_foe_sound(f, 10);
    const int flower = pe_enemy_flower_has(f);
    if (!f->blow_done && (flower ? pe_enemy_flower_spits(f, an->event && f->frame < an->frames && an->event[(int)f->frame] & PE_ENEMY_EVENT_HIT) :
                          mouth ? reaches : f->frame >= (an->frames - 1) / 2.0)) {
        if (!mouth) {
            const PeRePlayApi *api = re_api();
            f->blow_done = 1;
            if (!RE_API_HAS(api, battle_sound) || api->battle_sound((unsigned)f->kind, 0))
                s_ctl->sound(s_cur, f->pack->attack_sound);   /* no clip to carry its cue */
        }
        if (s_v->aya_hp > 0 && s_v->aya_dist * f->per <= st->land && abs(s_v->aya_bearing) <= st->cone) {
            f->blow_done = 1;
            f->own_blow = (PeBlow){0, st->damage, st->poison, 0, 0};
            f->blow = &f->own_blow;
            hit_with(f, 1);
        }
    }
    if (flower ? !f->blow_done || !pe_enemy_flower_spat(f, s_v->clip_done) : mouth ? f->bite != PE_RE2_G5_SWAYS : !s_v->clip_done) return 1;
    f->cried = 0;
    idle(f);
    return 0;
}

/* A step forward, else one of two short diagonals, that keeps it out of the other foes' way. The
 * spacing is at most `stop`, the distance it stops at: at that spacing six can ring Aya, so wide bodies
 * can't box each other out of reach. One that gives birth doesn't count its young. 1 if it stepped. */
static int walk_clear(Foe *f, double step, double stop) {
    const double ang = f->facing * 2 * PE_PI / 4096.0, dx = sin(ang) * step, dz = cos(ang) * step;
    for (int side = 0; side < 3; ++side) {
        const double turn = !side ? 0 : (side == 1 ? 0.8 : -0.8);
        const double sx = side ? 0.6 * dx - turn * dz : dx;
        const double sz = side ? 0.6 * dz + turn * dx : dz;
        int clear = 1;
        for (int i = 0; i < FOES && clear; ++i) {
            const Foe *o = &s_foe[i];
            if (o == f || !o->used || o->lift) continue;
            if (f->habit->young && o->kind == f->habit->young) continue;
            double gap = f->pack->radius + o->pack->radius;
            if (stop > 0 && gap > stop) gap = stop;
            clear = pe_crowd_clear(s_v->x, s_v->z, sx, sz, o->x, o->z, gap);
        }
        if (!clear) continue;
        go(sx, sz);
        return 1;
    }
    return 0;
}

/* The way to Aya now: its bearing off her foe's facing, and whether that is straight at her */
static int way_to_aya(Foe *f, int *straight) {
    double way[2];
    *straight = 1;
    if (s_v->aya_hp <= 0) return s_v->aya_bearing;
    pe_enemy_route(f, s_v->aya_x, s_v->aya_z, -1, way);
    if (hypot(way[0] - s_v->aya_x, way[1] - s_v->aya_z) * f->per < WAY_IS_HER) return s_v->aya_bearing;
    *straight = 0;
    return way[0] == f->x && way[1] == f->z ? 0 : turn_diff(f->facing, dir_xz(f->x, f->z, way[0], way[1]));
}

/* Walks to Aya, stopping a little inside its shortest reach; on a way round to her it walks on */
/* how far it walks in a frame */
static double walk_pace(const Foe *f) {
    const PeRePlayApi *api = re_api();
    const double own = s_v->slot >= 0 && api && api->enemy_walk_speed ? api->enemy_walk_speed((uint8_t)s_v->slot) / f->per : 0;
    return (own > 0 ? own : f->pack->speed) * (f->dmg.speed_scale_pct ? f->dmg.speed_scale_pct / 100.0 : 1.0);
}

static void walk(Foe *f, int bearing, int straight) {
    const PeEnemyPack *pack = f->pack;
    double reach = 0;
    for (int k = 0; k < pack->attacks; ++k) {
        if (f->habit->blows && !blow_of(f, k)) continue;
        const double r = attack_start_reach(f, k);
        if (!reach || r < reach) reach = r;
    }
    if (!reach && f->habit->still.reach) reach = f->habit->still.reach / f->per;
    if (!reach) reach = pack->radius * 3;
    if (f->habit->walk_to) reach = f->habit->walk_to / f->per;
    const int moving = f->state == ST_WALK;   /* it starts a little further out than it stops */
    const double dist = s_v->aya_dist;
    if (f->dmg.retreating && s_v->aya_hp > 0 && dist < 3500.0 / f->per) {
        const double scale = f->dmg.speed_scale_pct ? f->dmg.speed_scale_pct / 100.0 : 1.0;
        const double back = pack->speed * scale * 0.6;
        if (back > 0 && walk_clear(f, -back, 0)) {
            f->state = ST_WALK;
            play(f, pack->role[PE_ANIM_WALK] >= 0 ? pack->role[PE_ANIM_WALK] : pack->role[PE_ANIM_IDLE], 1);
            return;
        }
    }
    const int far = dist > reach * (moving ? 0.8 : 0.9) && dist - reach * 0.8 >= 1.0;
    if (s_v->aya_hp > 0 && (far || !straight) && abs(bearing) < 0x400) {
        double speed = walk_pace(f);
        if (f->kind == 0x25 && (f->burn.legs >> PE_RE2_SPIDER_DRAGS & 1)) speed = 100 / f->per;   /* Em25_mv01_tbl's own push */
        const double left = straight ? dist - reach * 0.8 : speed;
        if (speed > 0 && walk_clear(f, speed < left ? speed : left, reach * 0.8)) {
            f->state = ST_WALK;
            const int crawl = f->dmg.crawling ? pack_anim(pack, "crawl") : -1;
            const int anim = crawl >= 0 ? crawl : pack->role[PE_ANIM_WALK] >= 0 ? pack->role[PE_ANIM_WALK] : pack->role[PE_ANIM_IDLE];
            play(f, anim, 1);
            return;
        }
    }
    f->state = ST_IDLE;
    play(f, pack->role[PE_ANIM_IDLE], 1);
}

int pe_enemy_walk_clear(Foe *f, double step, double stop) { return walk_clear(f, step, stop); }

/* ---- Aya ---- */

static int angle_to(double fx, double fz, double tx, double tz, int same) {
    if (fx == tx && fz == tz) return same & 0xFFF;
    return dir_xz(fx, fz, tx, tz);
}

/* RE2's poison (ESP_R.C sets it, PLAYER.C runs it): no life when it lands, then 1 of 200 every 30
 * frames while she has more than 1, until she's cured; here until the battle ends */
static void step_poison(Combatant *ayc) {
    if (!s_re.poisoned || ayc->curHP <= 1 || g_BattleModeState != 0 || (g_GameStateFlags & (4 | 0x100))) return;
    if (++s_re.poison_frames < 30) return;
    s_re.poison_frames = 0;
    long loss = ayc->maxHP ? lround(ayc->maxHP / 200.0) : 1;
    if (loss < 1) loss = 1;
    ayc->curHP = (u16)(ayc->curHP - loss < 1 ? 1 : ayc->curHP - loss);
}

static int life1000(const Combatant *ayc) { return ayc->maxHP ? (int)(ayc->curHP * 1000L / ayc->maxHP) : 1000; }

static void tell(const PeRePlayerState *st) {
    const PeRePlayApi *api = re_api();
    s_re.shown = api && api->struct_size >= offsetof(PeRePlayApi, battle_player_state) + sizeof api->battle_player_state &&
                 api->battle_player_state && api->battle_player_state(st);
}
static void tell_free(const Combatant *ayc) {
    const PeRePlayerState st = {sizeof st, PE_RE_PLAYER_FREE, -1, 0, 0, -1, s_re.hits, ayc ? life1000(ayc) : 1000, 0};
    tell(&st);
    s_re.shown = 0;
}

/* Knocked about, she slides as the game's clip says (battle_player_slide): along her own facing, or the
 * foe's; the game keeps her out of the walls as it keeps her steps, after this */
static void slide(const FieldActor *aya, const Foe *f) {
    const PeRePlayApi *api = re_api();
    s_re.slide_x = s_re.slide_z = 0;
    if (!api || api->struct_size < offsetof(PeRePlayApi, battle_player_slide) + sizeof api->battle_player_slide ||
        !api->battle_player_slide)
        return;
    int by_foe = 0;
    const double v = api->battle_player_slide(&by_foe);
    if (!v || !isfinite(v)) return;
    if (by_foe == 2 && f && !s_re.frames) {                /* toward its body, as she stood when it struck */
        const Foe *body = f->parent >= 0 && f->parent < FOES && s_foe[f->parent].used ? &s_foe[f->parent] : f;
        s_re.toward = angle_to(aya->pos_x / 65536.0, aya->pos_z / 65536.0, body->x, body->z, pe_enemy_her_way());
    }
    const int facing = by_foe == 1 && f ? f->facing : by_foe == 2 ? s_re.toward : pe_enemy_her_way();
    const double a = (facing & 0xFFF) * 2 * PE_PI / 4096.0;
    s_re.slide_x = (int)lround(sin(a) * v * 65536), s_re.slide_z = (int)lround(cos(a) * v * 65536);
    if (by_foe == 3 && f) s_re.slide_x = (int)lround(f->throw_x * v * 65536), s_re.slide_z = (int)lround(f->throw_z * v * 65536);
    s_re.pin_x += s_re.slide_x, s_re.pin_z += s_re.slide_z;
}

/* Where the last slide's step left her, once the game has kept her out of the walls: a wall stopped it
 * when she came less than half of it (RE2's Sca_info SCA_HIT_SOLID, read the frame after); she stays there */
static void slide_stopped(const FieldActor *aya) {
    if (s_re.state != PE_RE_PLAYER_STRUCK || !s_re.shown || (!s_re.slide_x && !s_re.slide_z)) return;
    const double sx = s_re.slide_x, sz = s_re.slide_z, len2 = sx * sx + sz * sz;
    const double ox = s_re.pin_x - sx, oz = s_re.pin_z - sz;   /* where she was before it */
    const double came = ((aya->pos_x - ox) * sx + (aya->pos_z - oz) * sz) / len2;
    if (came < 0.5) s_re.wall = 1;
    s_re.pin_x = aya->pos_x, s_re.pin_z = aya->pos_z;
    s_re.slide_x = s_re.slide_z = 0;
}

/* Each battle frame: Aya held (by one that holds her up, or ones clinging to her), let go, struck by a
 * blow she lives through, killed while held or killed. One clinging foe taking over from another goes
 * on with the same clip. While the game shows her held up she faces her holder, or away from it when it
 * took her from behind; struck, she stays where she stood while the game shows it, and is free once it
 * no longer does. */
static int on_her(const Foe *f) { return f->habit->cling || f->habit->grip; }
static void step_reaction(FieldActor *aya, Combatant *ayc) {
    int held = -1;
    for (int i = 0; i < FOES && held < 0; i++)
        if (s_foe[i].used && s_foe[i].holding) held = i;
    int state = s_re.state, foe = s_re.foe, fresh = 0;
    const int strike = s_re.strike, strike_blow = s_re.strike_blow;
    s_re.strike = -1;
    if (ayc->curHP) s_re.killer = s_re.killer_blow = -1;   /* alive, or revived */
    if (!ayc->curHP) {
        if (state != PE_RE_PLAYER_DIED && state != PE_RE_PLAYER_DIED_HELD) {
            state = state == PE_RE_PLAYER_HELD && !(s_re.foe >= 0 && pe_enemy_ivy_is(&s_foe[s_re.foe]) && !pe_enemy_ivy_bites(&s_foe[s_re.foe])) ? PE_RE_PLAYER_DIED_HELD : PE_RE_PLAYER_DIED;
            if (state == PE_RE_PLAYER_DIED) {
                /* the blow that took the last of her life: known as it landed, else the game's own
                 * damage rule took it, from the foe that landed last */
                foe = s_re.killer >= 0 ? s_re.killer : s_re.last;
                s_re.blow = s_re.killer >= 0 ? s_re.killer_blow : s_re.last_blow;
            }
        }
    } else if (held >= 0) {
        state = PE_RE_PLAYER_HELD, foe = held;
    } else if (state == PE_RE_PLAYER_HELD && s_re.slipped) {
        state = PE_RE_PLAYER_FREE;
    } else if (state == PE_RE_PLAYER_HELD || (s_re.freed >= 0 && state == PE_RE_PLAYER_FREE)) {
        if (state == PE_RE_PLAYER_FREE) foe = s_re.freed;
        state = PE_RE_PLAYER_LET_GO;
    } else if (strike >= 0 && (!(state == PE_RE_PLAYER_STRUCK && s_re.shown) || strike_blow == PE_RE_BLOW_AGAIN)) {
        state = PE_RE_PLAYER_STRUCK, foe = strike, fresh = 1;   /* a new blow starts her reaction again */
        s_re.blow = strike_blow;
    } else if (state != PE_RE_PLAYER_LET_GO && state != PE_RE_PLAYER_STRUCK) {
        state = PE_RE_PLAYER_FREE;   /* back on her feet (revived) */
    }
    if (state == PE_RE_PLAYER_HELD && s_re.state == PE_RE_PLAYER_HELD && foe != s_re.foe && s_re.foe >= 0 &&
        s_foe[s_re.foe].used && s_foe[s_re.foe].habit->cling && s_foe[foe].habit->cling)
        s_re.foe = foe;
    s_re.freed = -1, s_re.slipped = 0;
    const Foe *f = foe >= 0 && foe < FOES && s_foe[foe].used ? &s_foe[foe] : NULL;
    const double ax = aya->pos_x / 65536.0, az = aya->pos_z / 65536.0;
    slide_stopped(aya);
    if (state != s_re.state || foe != s_re.foe || fresh) {
        if ((state == PE_RE_PLAYER_HELD || state == PE_RE_PLAYER_STRUCK) && f)   /* one clinging to her has no side */
            s_re.behind = state == PE_RE_PLAYER_HELD && pe_enemy_pair_has(f) ? pe_enemy_pair_behind() : !on_her(f) && abs(turn_diff(pe_enemy_her_way(), angle_to(ax, az, f->x, f->z, pe_enemy_her_way()))) > 0x400;
        if (state == PE_RE_PLAYER_STRUCK || state == PE_RE_PLAYER_HELD) s_re.pin_x = aya->pos_x, s_re.pin_z = aya->pos_z;
        s_re.slide_x = s_re.slide_z = s_re.wall = 0;
        if (state != PE_RE_PLAYER_STRUCK && state != PE_RE_PLAYER_DIED)
            s_re.blow = state == PE_RE_PLAYER_LET_GO && f && f->state == ST_SPENT ? f->move : -1;
        s_re.state = state, s_re.foe = foe, s_re.frames = 0, s_re.presses = 0;
        pe_enemy_boss_ends();
        if (f && (state == PE_RE_PLAYER_DIED || state == PE_RE_PLAYER_STRUCK) && pe_enemy_boss_kills(f, s_re.blow) && f->kind != 0x36) {
            double her[2] = {ax, az};
            const int from = pe_enemy_boss_begin(&s_foe[foe], s_re.blow, (int)(f->frame * 30.0 / f->pack->fps), state == PE_RE_PLAYER_DIED, her);
            if (from >= 0) s_re.frames = from, aya->pos_x = (s32)lround(her[0] * 65536), aya->pos_z = (s32)lround(her[1] * 65536);
        }
    }
    s_re.presses += (unsigned)pe_re_struggles(PE_PAD_GACHA);
    if (state == PE_RE_PLAYER_FREE) {
        if (s_re.shown) tell_free(ayc);
        return;
    }
    const PeRePlayerState st = {sizeof st, state, f ? f->slot : -1, s_re.behind, (unsigned)s_re.frames,
                                s_re.blow, s_re.hits, life1000(ayc), s_re.presses, s_re.wall};
    tell(&st);
    s_re.wall = 0;
    if (!s_re.shown && (state == PE_RE_PLAYER_LET_GO || state == PE_RE_PLAYER_STRUCK)) {
        s_re.state = PE_RE_PLAYER_FREE;   /* its clip is over, or the game shows none: she is free */
        tell_free(ayc);
    }
    if (f && pe_enemy_boss_has(f)) {
        double her[2] = {aya->pos_x / 65536.0, aya->pos_z / 65536.0};
        int turned = pe_enemy_her_way();
        if (s_re.shown || state == PE_RE_PLAYER_DIED) {
            const int thrown = pe_enemy_boss_her(f, s_re.frames, her, &turned) >= 2;
            const int x = (int)lround(her[0] * 65536), z = (int)lround(her[1] * 65536);
            s_re.slide_x = thrown ? x - aya->pos_x : 0, s_re.slide_z = thrown ? z - aya->pos_z : 0;
            aya->pos_x = s_re.pin_x = x, aya->pos_z = s_re.pin_z = z, pe_enemy_her_turned(turned);
        }
    } else if (s_re.shown && state == PE_RE_PLAYER_STRUCK) {
        slide(aya, f);
        aya->pos_x = s_re.pin_x, aya->pos_z = s_re.pin_z;
    }
    if (s_re.shown && state == PE_RE_PLAYER_HELD && f && f->gripping)   /* she can't walk with it on her */
        aya->pos_x = s_re.pin_x, aya->pos_z = s_re.pin_z;
    if (state == PE_RE_PLAYER_LET_GO && s_re.behind && s_re.blow == 16 && s_re.frames == 8)
        pe_enemy_her_turned(pe_enemy_her_way() + 0x800);   /* Em10_pldm02: she turns to the one at her leg */
    double at[2];
    if ((state == PE_RE_PLAYER_HELD || state == PE_RE_PLAYER_DIED_HELD) && f && pe_enemy_pair_her(f, at)) {
        aya->pos_x = (s32)lround(at[0] * 65536), aya->pos_z = (s32)lround(at[1] * 65536);
        if (s_re.shown) pe_enemy_her_turned(f->facing + (s_re.behind ? 0 : 0x800));
    } else if (state == PE_RE_PLAYER_LET_GO && f && s_re.shown && pe_enemy_pair_her_step(f, at)) {
        aya->pos_x += (s32)lround(at[0] * 65536), aya->pos_z += (s32)lround(at[1] * 65536);
    } else if (s_re.shown && state == PE_RE_PLAYER_HELD && f && !on_her(f))
        pe_enemy_her_turned(angle_to(ax, az, f->x, f->z, pe_enemy_her_way()) + (s_re.behind ? 0x800 : 0));
    if (!s_re.waits || !s_re.frames) s_re.frames++;
    s_re.waits = 0;
}

/* the Flamethrower's burst (step_flames) */
static struct {
    int left, frame;                 /* frames of flames to come; the burst's own count */
    int damage;                      /* what a unit of fuel does, from PE's last hit with it */
    const void *aimed;               /* that hit's actor */
} s_flames;
static int s_shot_said;                 /* the hidden shot is logged once */
static void step_flames(const FieldActor *aya);

/* After the battle's enemies have thought (PE's handler runs early) */
static int on_battle_update(void *ctx, void *user) {
    (void)ctx, (void)user;
    FieldActor *aya = g_PlayerEntity;
    Combatant *ayc = aya ? (Combatant *)aya->state : NULL;
    if (!s_re.active || !ayc) return 0;
    pe_re_death_bars_begin();
    pe_re_stand_in_battle_frame(ayc);
    if (pe_re_death_stands()) return 0;
    step_poison(ayc);
    step_reaction(aya, ayc);
    step_flames(aya);
    if (ayc->curHP) finish_reset(), pe_re_death_reset();   /* alive, or revived */
    for (int i = 0; i < FOES; i++) {
        Foe *f = &s_foe[i];
        if (f->used && !f->gone && f->actor && f->hp > 0) {
            RenderObjectEntity *o = &((FieldActor *)f->actor)->render_object;
            const int crawling = (f->habit && f->habit->crawls) || f->dmg.crawling;
            if (f->headshot_flash > 0) f->headshot_flash--;
            if (f->head_valid && (crawling || f->headshot_flash > 0)) {
                o->target_x = (s16)lrint(f->head_at[0]);
                o->target_y = (s16)lrint(f->head_at[1]);
                o->target_z = (s16)lrint(f->head_at[2]);
            } else if (!crawling && f->kind != 0x26 && f->kind != 0x29 && f->kind != 0x3B) {
                /* Natural RE2 level aim: upper chest / neck (~72% height, matching blood burst height). */
                const int floor_y = (f->actor->pos_y >> 16) - f->lift;
                const int dy = floor_y - o->target_y;
                if (dy > 0) o->target_y = (s16)(floor_y - dy * 6 / 5);
            }
        }
        if (!f->gone) continue;
        step_flecks(i);
        int live = 0;
        for (int k = 0; k < BLOOD_MAX; k++) live |= s_fleck[i][k].life > 0;
        f->gone = live;
    }
    return 0;
}

static const void *s_spared;         /* an enemy the game's rocket is hitting, out of RE2's reach (area_hit) */
static int s_struck = -1;            /* the foe her gun last struck */
static const void *s_target;         /* the enemy last picked: its render object, inside its actor */

/* The battle is over: she is free, her poison gone */
static int on_frame(void *ctx, void *user) {
    (void)ctx, (void)user;
    if (!s_re.active || pe_in_battle()) return 0;
    const FieldActor *aya = g_PlayerEntity;
    tell_free(aya ? (const Combatant *)aya->state : NULL);
    memset(&s_re, 0, sizeof s_re);
    memset(s_foe, 0, sizeof s_foe);
    memset(&s_pace, 0, sizeof s_pace);
    s_target = s_spared = NULL;
    s_struck = -1;
    memset(&s_flames, 0, sizeof s_flames);
    finish_reset();
    pe_re_death_reset();
    return 0;
}

/* ---- riders and the battle ---- */

static struct {
    int effect;                      /* the scripted boss's finish, PE_RE_BOSS_* */
    int detonated;                   /* the canister went up */
    int count;
    PeReEnemyPlacement placed[PE_RE_BATTLE_MAX_FOES * 2];   /* the room's placements, for starts and riders */
    struct { int used, type; PeReEnemyPlacement at; } joined[PE_RE_ENEMIES_MAX];   /* those that joined later, by room slot */
    int summon_slot;                 /* the adult G that gives birth this battle (its room slot), -1 none */
    int born;                        /* it has */
    struct { int foe, angle; double out; int up; } births[8]; /* newborns waiting for their first think to step out */
    int canister;                    /* the Alligator has the gas canister in its mouth: a shot sets it off */
    int launcher;                    /* the Super Tyrant's rocket launcher (LAUNCHER_*) */
    int wears_down;                  /* its first fight: worn down it isn't dead, the room goes on with it */
    unsigned lasted;                 /* its first fight's frames */
} s_battle = {.summon_slot = -1};
enum { LAUNCHER_NONE, LAUNCHER_DROPPED, LAUNCHER_HELD, LAUNCHER_FIRED };
#define BATTLE_SQUARE 0x2000u       /* Square after Boot_BuildRenderFlagTable maps the pad */
#define CHARGE_FULL 0x2328          /* the battle's full time bar */

/* ---- per-game enemy rules dispatch (non-RE2 games register their own PeReEnemyRulesOps) ---- */
enum { PE_RE_ENEMY_OPS_MAX = 8 };
static struct {
    const char *game;
    const PeReEnemyRulesOps *ops;
} s_game_ops[PE_RE_ENEMY_OPS_MAX];
static const PeReEnemyRulesOps *s_active_ops = NULL;

static const PeReEnemyRulesOps *find_ops(const char *game) {
    if (!game || !*game) return NULL;
    for (int i = 0; i < PE_RE_ENEMY_OPS_MAX; i++)
        if (s_game_ops[i].game && !strcmp(s_game_ops[i].game, game)) return s_game_ops[i].ops;
    return NULL;
}

static const PeReEnemyRulesOps *room_ops(void) {
    if (s_active_ops) return s_active_ops;
    const PeRePlayApi *api = re_api();
    PeReRoomEvent ev;
    if (api && api->room && !api->room(&ev)) return find_ops(ev.game);
    return NULL;
}

int pe_re_enemy_rules_register(const char *game, const PeReEnemyRulesOps *ops) {
    if (!game || !*game || !ops) return -1;
    for (int i = 0; i < PE_RE_ENEMY_OPS_MAX; i++) {
        if (s_game_ops[i].game && !strcmp(s_game_ops[i].game, game)) {
            s_game_ops[i].ops = ops;
            return 0;
        }
    }
    for (int i = 0; i < PE_RE_ENEMY_OPS_MAX; i++) {
        if (!s_game_ops[i].game) {
            s_game_ops[i].game = game;
            s_game_ops[i].ops = ops;
            return 0;
        }
    }
    return -1;
}

void pe_re_enemy_rules_unregister(const char *game) {
    if (!game || !*game) return;
    for (int i = 0; i < PE_RE_ENEMY_OPS_MAX; i++) {
        if (s_game_ops[i].game && !strcmp(s_game_ops[i].game, game)) {
            if (s_active_ops == s_game_ops[i].ops) s_active_ops = NULL;
            s_game_ops[i].game = NULL;
            s_game_ops[i].ops = NULL;
        }
    }
}

void pe_re_enemy_rules_battle(const PeReRoomEvent *room, int boss_effect) {
    s_active_ops = find_ops(room ? room->game : NULL);
    if (s_active_ops) {
        if (s_active_ops->battle) s_active_ops->battle(room, boss_effect);
        return;
    }
    memset(&s_battle, 0, sizeof s_battle);
    s_taker = 0;
    s_battle.effect = boss_effect;
    s_battle.summon_slot = -1;
    for (int i = 0; i < (int)(sizeof s_battle.births / sizeof *s_battle.births); i++) s_battle.births[i].foe = -1;
    s_battle.canister = boss_effect == PE_RE_BOSS_CANISTER;
    s_battle.launcher = boss_effect == PE_RE_BOSS_LAUNCHER ? LAUNCHER_DROPPED : LAUNCHER_NONE;
    s_battle.wears_down = boss_effect == PE_RE_BOSS_WEARS_DOWN;
    for (int i = 0; room && i < room->count && s_battle.count < (int)(sizeof s_battle.placed / sizeof *s_battle.placed); i++) {
        const PeReEnemyPlacement *e = &room->enemies[i];
        s_battle.placed[s_battle.count++] = *e;
        /* EM28.C: the first adult G (Type 0) uses move 5 to produce EM27 offspring */
        if (room->game && !strcmp(room->game, "re2") && e->kind == 0x28 && e->behaviour == 0 && s_battle.summon_slot < 0)
            s_battle.summon_slot = e->slot;
    }
}

void pe_re_enemy_rules_taken(int slot, const PeReFieldBlow *blow) {
    if (s_active_ops) {
        if (s_active_ops->taken) s_active_ops->taken(slot, blow);
        return;
    }
    s_taker = slot + 1;
    s_taker_blow = blow ? *blow : (PeReFieldBlow){.move = -1};
}

static const PeReEnemyPlacement *placed_at(int slot) {
    for (int i = 0; slot >= 0 && i < s_battle.count; i++)
        if (s_battle.placed[i].slot == slot) return &s_battle.placed[i];
    return NULL;
}
const PeReEnemyPlacement *pe_enemy_placement(int slot) {
    return slot >= 0 && slot < PE_RE_ENEMIES_MAX && s_battle.joined[slot].used ? &s_battle.joined[slot].at : placed_at(slot);
}
int pe_enemy_placed_type(int slot) {
    const PeReEnemyPlacement *e = placed_at(slot);
    if (!e && slot >= 0 && slot < PE_RE_ENEMIES_MAX && s_battle.joined[slot].used) return s_battle.joined[slot].type;
    return e ? (int)e->behaviour : -1;
}
void pe_re_enemy_rules_joins(const PeReEnemyPlacement *e) {
    if (s_active_ops) {
        if (s_active_ops->joins) s_active_ops->joins(e);
        return;
    }
    if (e->slot < PE_RE_ENEMIES_MAX) s_battle.joined[e->slot].used = 1, s_battle.joined[e->slot].type = e->behaviour, s_battle.joined[e->slot].at = *e;
}

/* The game's enemy_battle: newborns join through it, and an unhurt rider's life is kept full */
static const PeEnemyBattleApi *battle_api(void) {
    const PeEnemyBattleApi *b = pe_service_get(PE_ENEMY_BATTLE, PE_ENEMY_BATTLE_VERSION);
    return b && b->struct_size >= sizeof *b ? b : NULL;
}

/* The actor standing at x, z: an imported enemy's (PE's actor type 0xEE) */
static const FieldActor *actor_at(double x, double z) {
    for (const FieldActor *a = g_FieldActorListHead; a; a = a->next)
        if (a->type_id == 0xEE && fabs(a->pos_x / 65536.0 - x) < 0.01 && fabs(a->pos_z / 65536.0 - z) < 0.01) return a;
    return NULL;
}

/* A parent places each of its riders' seats where its part puts them on its frame now (in the part's
 * own axes); the rider stands there in its own think, which comes after (riders follow their parent in
 * the room's list, and so in the battle) */
static void place_riders(Foe *f) {
    const FieldActor *a = NULL;
    for (int i = 0; i < FOES; i++) {
        Foe *r = &s_foe[i];
        if (!r->used || !r->mount || r->mount->parent != (unsigned)f->kind || r->slot < 0 || f->slot < 0) continue;
        const PeReEnemyPlacement *e = placed_at(r->slot);
        const int seat = e ? pe_re_mount_seat("re2", r->kind, e->behaviour, r->slot, f->kind, f->slot) : -1;
        if (seat < 0) continue;
        if (!a && !(a = actor_at(s_v->x, s_v->z))) return;
        int at[3] = {r->mount->seat[seat][0], r->mount->seat[seat][1], r->mount->seat[seat][2]};
        if (r->habit == pe_enemy_habit_of(0x37)) {
            if (r->parent < 0) {                           /* Em37_Init: it comes in with G */
                pe_g_arm_begin(&r->limb, seat);
                if (f->g5 == G5_ENTERS) pe_g_arm_do(&r->limb, PE_G_ARM_BURSTS, 0);
            }
            pe_g_arm_seat(&r->limb, r->mount->seat[seat], at);
        }
        const double local[3] = {at[0] / f->per, at[1] / f->per, at[2] / f->per};
        double p[3];
        if (s_ctl->bone_point(s_cur, r->mount->part, local, p)) continue;
        r->seat[0] = p[0], r->seat[1] = p[2], r->seat[2] = a->pos_y / 65536.0 - p[1];   /* y grows down */
        r->seat_at = (int)g_BattleFrameCounter, r->parent = s_cur;
    }
}

/* Its source gives it no life to lose (EM37.C: Life -1): nothing of Aya's aims at it or hurts it */
static int out_of_reach(const Foe *f) { return f->gripping && f->grip.safe; }   /* RE2's Damage_cnt 0x80: nothing hits it now */
static int unhurt(const Foe *f) { return (f->mount && f->mount->unhurt && f->parent >= 0) || pe_enemy_climb_unhurt(f) || pe_enemy_crow_unhurt(f) || pe_enemy_flinch_safe(f) || f->falls.on || f->newborn > 0; }
int pe_re_enemy_rules_unhurt(int foe) {
    if (s_active_ops) return s_active_ops->unhurt ? s_active_ops->unhurt(foe) : 0;
    return foe >= 0 && foe < FOES && s_foe[foe].used && (unhurt(&s_foe[foe]) || s_foe[foe].g5 == G5_DIES || (pe_enemy_dying(&s_foe[foe]) && !pe_enemy_spider_body(&s_foe[foe])) ||
                                                           pe_enemy_g23_aloft(&s_foe[foe]));
}

int pe_re_enemy_rules_walled(int foe) {
    if (s_active_ops) return s_active_ops->walled ? s_active_ops->walled(foe) : 0;
    return foe >= 0 && foe < FOES && s_foe[foe].used && s_foe[foe].walled;
}

/* PL_WEP.C: behind a wall it is no target. The game leaves one marked so out of its lists (Battle_BuildTargetList).
 * One that holds her is on her side of it; one that can't be hurt, plays its death or is
 * up in its jump has that mark for itself. */
static void step_walled(Foe *f) {
    pe_enemy_neck_step(f);
    if (f->felled && f->actor) {
        if (!f->walled) ((FieldActor *)(uintptr_t)f->actor)->flags |= 0x4000, f->walled = 1;
        return;
    }
    if (!f->actor || unhurt(f) || f->g5 == G5_DIES || f->g5 == G5_GONE || pe_enemy_g23_aloft(f)) { f->walled = 0; return; }
    const int walled = !f->holding && !f->gripping && f->hp > 0 && pe_enemy_walled(f);
    FieldActor *a = (FieldActor *)(uintptr_t)f->actor;
    if (walled) a->flags |= 0x4000;
    else if (f->walled) a->flags &= ~0x4000u;
    if (walled != f->walled) pe_mod_log(MOD_ID, "battle: %s %s", f->pack->name, walled ? "goes behind a wall" : "is in the open");
    f->walled = walled;
}

int pe_re_enemy_rules_reach(unsigned kind, int behaviour, int *cone) {
    const PeReEnemyRulesOps *ops = room_ops();
    if (ops) {
        if (ops->reach) return ops->reach(kind, behaviour, cone);
        if (cone) *cone = 0x200;
        return 0;
    }
    const PeHabit *h = kind >= 0x10 && kind <= 0x1F && (behaviour & 1) ? pe_enemy_habit_on_floor((int)kind) : pe_habit_of((int)kind);
    *cone = h && h->cone ? h->cone : 0x200;      /* as an attack starts */
    return h ? h->reach : 0;
}
int pe_re_enemy_rules_grab(unsigned kind, int behaviour, int *cone) {
    const PeReEnemyRulesOps *ops = room_ops();
    if (ops) {
        if (ops->grab) return ops->grab(kind, behaviour, cone);
        return pe_re_enemy_rules_reach(kind, behaviour, cone);
    }
    const int reach = pe_re2_zombie_grab(kind, behaviour, cone);
    return reach ? reach : pe_re_enemy_rules_reach(kind, behaviour, cone);
}
/* How long what is thrown at it keeps it down, in the battle's frames: a dog is soon up, the dead are not. What has no
 * fall of its own is only stopped by it */
static int lies_out(const Foe *f) {
    enum { DEAD = 360, DOG = 210, STOPPED = 60 };
    return room_zombie(f) ? DEAD : f->kind == 0x20 ? DOG : STOPPED;
}
int pe_re_enemy_rules_knock(int foe) {
    Foe *f = foe >= 0 && foe < FOES ? &s_foe[foe] : NULL;
    if (s_active_ops || !f || !f->used || !f->actor || f->hp <= 0 || f->felled || f->holding || f->gripping || unhurt(f) || pe_enemy_dying(f))
        return 0;
    return f->knocked = 1;
}
static void step_knocked(Foe *f) {
    if (f->knocked) {
        f->knocked = f->lost = 0, f->felled = 1, f->out = lies_out(f);
        pe_mod_log(MOD_ID, "battle: %s is knocked out of the fight", f->pack->name);
        if (f->kind == 0x20) {                     /* its own rules take it up (step_dog) */
            if (f->state != ST_ABOUT) idle(f);
            f->knocked = 1;
            return;
        }
        if (pe_enemy_flinch_knocked(f)) return;
        if (f->pack->role[PE_ANIM_HURT] >= 0) restart(f, f->pack->role[PE_ANIM_HURT], 0);
    }
    if (!f->felled) return;
    if (f->out > 0) f->out--;
    if (f->out || (room_zombie(f) ? pe_enemy_flinch_down(f) : f->kind == 0x20 && pe_enemy_dog_down(f))) return;
    f->felled = 0;
    pe_mod_log(MOD_ID, "battle: %s comes back into it", f->pack->name);
}
int pe_re_enemy_rules_foe_of(const void *object) {
    for (int i = 0; object && i < FOES; i++)
        if (s_foe[i].used && s_foe[i].actor && object == &((const FieldActor *)s_foe[i].actor)->render_object) return i;
    return -1;
}
int pe_re_enemy_rules_where(int foe, double *x, double *z) {
    if (foe < 0 || foe >= FOES || !s_foe[foe].used || !s_foe[foe].actor || s_foe[foe].hp <= 0) return 0;
    *x = s_foe[foe].x, *z = s_foe[foe].z;
    return 1;
}
int pe_re_enemy_rules_seen(int foe, double *x, double *z) {
    double at[2];
    if (foe < 0 || foe >= FOES || !s_foe[foe].used || !s_foe[foe].actor) return 0;
    pe_enemy_flinch_seen(&s_foe[foe], at);
    *x = at[0], *z = at[1];
    return 1;
}
int pe_re_enemy_rules_player_free(void) { return s_re.state == PE_RE_PLAYER_FREE && !pe_re_slip_busy(); }
int pe_re_enemy_rules_beaten(int foe) {
    if (s_active_ops) return s_active_ops->beaten ? s_active_ops->beaten(foe) : 0;
    return foe >= 0 && foe < FOES && s_foe[foe].used && pe_enemy_crow_beaten(&s_foe[foe]);
}
int pe_re_enemy_rules_dying(int foe) {
    if (s_active_ops) return s_active_ops->dying ? s_active_ops->dying(foe) : 0;
    return foe >= 0 && foe < FOES && s_foe[foe].used && pe_enemy_dying(&s_foe[foe]) && !pe_enemy_spider_body(&s_foe[foe]);
}

/* RE2 keeps an enemy's work while she stays in its room: one she runs from comes into its next fight with its wounds
 * (its life, the limbs and parts it lost, lying on the floor), until she leaves the room. RE-Play keeps them for us
 * (battle_foe_wounded), as the marks below. */
enum { WOUND_FLOOR = 1, WOUND_CRAWLING = 2, WOUND_GROUNDED = 4, WOUND_NO_HOLD = 8 };
static int placed_on_floor(const Foe *f, int slot) {   /* EM10.C: a zombie set down lying (Type bit 0) */
    const PeReEnemyPlacement *e = f->kind >= 0x10 && f->kind <= 0x1F ? placed_at(slot) : NULL;
    return e && (e->behaviour & 1) && pack_anim(f->pack, "crawl_hold") >= 0;
}
void pe_re_enemy_rules_fled(int foe) {
    if (s_active_ops) {
        if (s_active_ops->fled) s_active_ops->fled(foe);
        return;
    }
    if (foe < 0 || foe >= FOES || !s_foe[foe].used) return;
    const Foe *f = &s_foe[foe];
    const PeRePlayApi *api = re_api();
    const EnemyCombatant *core = f->actor ? (const EnemyCombatant *)f->actor->state : NULL;
    if (f->slot < 0 || f->frames < 2 || !core || core->hpAlive <= 0 || pe_enemy_dying(f) || !RE_API_HAS(api, battle_foe_wounded))
        return;   /* (one never in the fight keeps what it had) */
    uint32_t ways = (f->dmg.crawling ? WOUND_CRAWLING : 0u) | (f->dmg.grounded ? WOUND_GROUNDED : 0u) | (f->dmg.no_hold ? WOUND_NO_HOLD : 0u);
    if ((f->habit->crawls && !placed_on_floor(f, f->slot)) || f->halves) ways |= WOUND_FLOOR;
    ways |= (uint32_t)pe_enemy_limbs_kept(f) << 8;
    api->battle_foe_wounded((uint8_t)f->slot, core->hpAlive, core->hpAliveCap, f->dmg.limbs, f->dmg.hidden_parts | pe_enemy_halves_lost(f), ways);
}
/* Before its first frame: what she left it last time. One that went down to the floor comes back on it */
static void wounds_back(Foe *f, int slot) {
    const PeRePlayApi *api = re_api();
    int life = 0, most = 0;
    uint32_t limbs = 0, parts = 0, ways = 0;
    if (slot < 0 || !RE_API_HAS(api, battle_foe_wounds) || !api->battle_foe_wounds((uint8_t)slot, &life, &most, &limbs, &parts, &ways)) return;
    f->kept.on = 1, f->kept.life = life, f->kept.most = most, f->kept.limbs = limbs, f->kept.parts = parts, f->kept.ways = ways;
    if ((ways & WOUND_FLOOR) && !f->habit->crawls && f->kind >= 0x10 && f->kind <= 0x1F && pack_anim(f->pack, "crawl_hold") >= 0) {
        f->kept.floor = 1, f->habit = pe_enemy_habit_on_floor(f->kind), f->crawl_turn = 0;
        s_ctl->set_death(s_cur, pack_anim(f->pack, "crawl_die"));
    }
}
/* Its first frame, its life set: the limbs and parts it lost are gone again, at once */
static void wounds_on(Foe *f) {
    if (!f->kept.on) return;
    f->dmg.limbs |= f->kept.limbs, f->dmg.hidden_parts |= f->kept.parts;
    if (f->kept.ways & WOUND_CRAWLING) f->dmg.crawling = 1;
    if (f->kept.ways & WOUND_GROUNDED) f->dmg.grounded = 1;
    if (f->kept.ways & WOUND_NO_HOLD) f->dmg.no_hold = 1;
    pe_enemy_limbs_keep(f, f->kept.ways >> 8);
    pe_mod_log(MOD_ID, "battle: %s comes back with %d of %d life, limbs 0x%x%s", f->pack->name, f->kept.life, f->kept.most,
               (unsigned)f->kept.limbs, f->kept.floor ? ", on the floor" : "");
}

/* How far off her aim the foe stands: the game turns Aya to the aim point of each round's target as she fires it
 * (Battle_CalcAngleToTarget, half a turn on) */
static int off_aim(const Foe *f) {
    const FieldActor *aya = g_PlayerEntity;
    const RenderObjectEntity *at = &f->actor->render_object;
    const int to = angle_to(aya->pos_x >> 16, aya->pos_z >> 16, at->target_x, at->target_z, pe_enemy_her_way());
    return abs(turn_diff(pe_enemy_her_way(), to));
}

/* 1 when the round she fires is for one dying, so it isn't fired. With two in line it is for the one her burst struck
 * last. (Flames go out all the same: they burn whoever stands in them.) */
static int flames_in_hand(const PeRePlayApi *api, const ItemDataRecord *gun);
static int round_spared(void) {
    enum { IN_LINE = 4 };
    int best = -1, off = 0x1000;
    if (!g_PlayerEntity || flames_in_hand(re_api(), Inv_EquippedWeaponRecord())) return 0;
    for (int i = 0; i < FOES; i++) {
        const int d = s_foe[i].used && s_foe[i].actor ? off_aim(&s_foe[i]) : 0x1000;
        if (d < off) best = i, off = d;
    }
    if (best >= 0 && s_struck >= 0 && s_foe[s_struck].used && s_foe[s_struck].actor && off_aim(&s_foe[s_struck]) <= off + IN_LINE)
        best = s_struck;
    return best >= 0 && pe_enemy_dying(&s_foe[best]) && !pe_enemy_spider_body(&s_foe[best]);
}

/* The game ends a burst only when its target has no life left, and one dying still has some: the rounds it goes on to
 * take for that one stay in the gun (on_weapon_shot leaves out their flash and sound). Once a frame. */
static struct { int frame, left; } s_rounds;
static void keep_rounds(void) {
    BattleAction *gun = g_PlayerEntity && g_PlayerEntity->state ? ((Combatant *)g_PlayerEntity->state)->action : NULL;
    const int frame = (int)g_BattleFrameCounter, since = frame - s_rounds.frame;
    if (!gun || !since) return;
    int left = (int)(gun->attackWord & 0x3FF);
    if (since > 0 && since <= 4 && left == s_rounds.left - 1 && round_spared()) gun->attackWord++, left++;
    s_rounds.frame = frame, s_rounds.left = left;
}

/* A zombie falling dead or in two can't be hurt (Damage_cnt |= 0x80 in EM10.C): no target either. One that crawls on
 * is a target again. */
static void step_dying(Foe *f) {
    const int dying = (pe_enemy_dying(f) && !pe_enemy_spider_body(f)) || pe_enemy_flinch_safe(f);
    FieldActor *a = (FieldActor *)(uintptr_t)f->actor;
    if (!a || (!dying && !f->marked) || (f->felled && !pe_enemy_dying(f))) return;      /* (one knocked out: step_walled) */
    if (dying) a->flags |= 0x4000, f->walled = 0, keep_rounds();
    else a->flags &= ~0x4000u;
    if (dying != f->marked) pe_mod_log(MOD_ID, "battle: %s is %s", f->pack->name, dying ? "no target now" : "a target again");
    f->marked = dying;
}

/* A rider at its seat; when its parent is beaten an unhurt one goes with it, as nothing to beat. 1 while
 * it rides (it doesn't walk), -1 once it has left. */
static int ride(Foe *f) {
    if (!f->mount || f->parent < 0) return 0;
    const Foe *p = &s_foe[f->parent];
    if (!p->used || p->hp <= 0) {
        if (!f->mount->unhurt) return 0;
        pe_mod_log(MOD_ID, "battle: room slot %d goes with room slot %d", f->slot, p->slot);   /* EM37.C */
        s_ctl->leave(s_cur);
        return -1;
    }
    if (f->habit == pe_enemy_habit_of(0x37)) {                            /* step_arm puts it there */
        if (f->seat_at == (int)g_BattleFrameCounter && f->limb.seat != PE_G_ARM_STAYS)
            to_room(f, f->seat[0], f->seat[1], f->seat[2], f->limb.pos);
    } else {
        if (f->seat_at != (int)g_BattleFrameCounter) return 1;
        go(f->seat[0] - s_v->x, f->seat[1] - s_v->z);
        f->lift = (int)lround(f->seat[2]);
        s_ctl->set_lift(s_cur, f->lift);
    }
    if (unhurt(f) && f->actor) ((FieldActor *)(uintptr_t)f->actor)->flags |= 0x4000;   /* the game's own "not a target" */
    const PeEnemyBattleApi *b = unhurt(f) ? battle_api() : NULL;
    if (b && s_v->hp > 0 && s_v->hp < s_v->hp_max) b->set_stats(s_cur, s_v->hp_max, f->pack->exp);
    return 1;
}

/* EM28.C Em28_mv06: the adult G calls its young on its first full charge. */
static int summon_starts(Foe *f) {
    if (s_battle.born || f->slot < 0 || f->slot != s_battle.summon_slot || !s_v->ready) return 0;
    const int clip = pack_anim(f->pack, "summon");
    if (clip < 0) return 0;
    f->state = ST_SUMMON;
    s_battle.born = 1;
    f->tally = 0;
    restart(f, clip, 1);
    s_ctl->spend_turn(s_cur);
    return 1;
}

static void enqueue_birth(int foe, int angle, double out, int up) {
    for (int i = 0; i < (int)(sizeof s_battle.births / sizeof *s_battle.births); i++)
        if (s_battle.births[i].foe < 0) {
            s_battle.births[i].foe = foe, s_battle.births[i].angle = angle & 0xFFF, s_battle.births[i].out = out, s_battle.births[i].up = up;
            return;
        }
}

static int take_birth(int foe, int *angle, double *out, int *up) {
    for (int i = 0; i < (int)(sizeof s_battle.births / sizeof *s_battle.births); i++)
        if (s_battle.births[i].foe == foe) {
            *angle = s_battle.births[i].angle, *out = s_battle.births[i].out, *up = s_battle.births[i].up;
            s_battle.births[i].foe = -1;
            return 1;
        }
    return 0;
}

static int rnd_byte(void) { return (int)(rnd() * 256) & 0xFF; }
/* `count` of `kind` where it is, or as many as the fight has places for */
static void births(Foe *f, unsigned kind, int count, int up, int side) {
    const PeEnemyBattleApi *b = battle_api();
    char pack[64];
    int born = 0;
    if (count <= 0 || !b || !b->active() || pe_re_director_pack(kind, pack)) return;
    while (born < count) {
        const int foe = b->join(pack, -1, f->x, f->z);
        if (foe < 0 || foe >= FOES) break;
        enqueue_birth(foe, side < 0 ? rnd_byte() << 4 : (side << 10) - (0x200 - (rnd_byte() << 2)) + 0x400, -1, up);
        born++;
    }
    pe_mod_log(MOD_ID, "battle: %d of %d young (kind 0x%02x) from %s", born, count, kind, f->pack->name);
}
void pe_enemy_spider_births(Foe *f, int count, int aloft, int side) {
    births(f, 0x26, count, aloft ? (int)lround(f->lift * f->per) : 0, side);
}
/* EM28.C die00: G young from the adult G, as many as make the enemies 4 with it, where it lies and facing any way; and a
 * giant spider killed on the floor (EM25_S0.C Em25_Die_ftl00). */
static void spawn_death_young(Foe *f) {
    if (!f || f->death_born || (f->kind != 0x25 && f->kind != 0x28)) return;
    f->death_born = 1;
    if (f->kind == 0x25) {
        pe_enemy_spider_births(f, pe_re2_spider_young(pe_enemy_weapon_on(f), 0, 1, rnd_byte), 0, -1);
        return;
    }
    int count = 4;
    for (int i = 0; i < FOES; i++) count -= s_foe[i].used && s_foe[i].hp > 0;
    births(f, 0x27, count < 3 ? count : 3, 0, -1);
}
void pe_enemy_adult_g_births(Foe *f) { spawn_death_young(f); }

static void step_summon(Foe *f) {
    const int age = f->tally;
    if (age == 0 || age == 20 || age == 30) {
        const PeEnemyBattleApi *battle = battle_api();
        char pack[64];
        if (battle && !pe_re_director_pack(0x27, pack)) pe_enemy_young_call(f, age, battle, pack);
    }
    if (age >= 120) idle(f);
}

/* Its first frame: the newborn steps out from its parent; a room enemy RE2 placed lying, eating or
 * hiding starts with the clip the room gives it (the importer's starts) */
/* A clip added for the fight (add_clip) comes with its root as high as the source has it, in the source's units:
 * put it in the pack's, from the set it was read from. The same again if it is already right. */
static void seat_clip(const Foe *f, int anim, const char *asset, unsigned move) {
    char why[120];
    const PeImpAnimation *a = anim >= 0 ? pe_re_clips(import_store(), asset, why, sizeof why) : NULL;
    if (!a || move >= a->moves || (int)a->bones != f->pack->bones || f->pack->source_scale <= 0) return;
    const PeEnemyAnim *to = &f->pack->anim[anim];
    const size_t words = 3 + 3 * (size_t)f->pack->bones;
    for (int i = 0; i < to->frames && i < (int)a->move[move].frames; i++)
        to->data[i * words + 1] = (int16_t)lround(a->move[move].data[i * words + 1] * f->pack->source_scale);
}
/* The Alligator's bite: its neck and jaw turned on the ground move it bites in */
static void seat_jaws(const Foe *f, int anim, const PeImpMove *from) {
    if (anim < 0) return;
    const size_t words = 3 + 3 * (size_t)f->pack->bones;
    for (int i = 0; i < f->pack->anim[anim].frames && i < (int)from->frames; i++) {
        int neck, jaw;
        pe_alligator_jaws(i, &neck, &jaw);
        int16_t *to = f->pack->anim[anim].data + i * words;
        to[3 + 3 * PE_ALLIGATOR_NECK + 2] = (int16_t)(from->data[i * words + 3 + 3 * PE_ALLIGATOR_NECK + 2] + neck);
        to[3 + 3 * PE_ALLIGATOR_JAW + 2] = (int16_t)(from->data[i * words + 3 + 3 * PE_ALLIGATOR_JAW + 2] + jaw);
    }
}
/* One of several moves, end to end: where the source has it over its own place in each, as its rules place it by that */
static void seat_joined(const Foe *f, int anim, const char *asset, const PeReBattleClip *c) {
    char why[120];
    const PeImpAnimation *a = pe_re_clips(import_store(), asset, why, sizeof why);
    if (!a || (int)a->bones != f->pack->bones || f->pack->source_scale <= 0) return;
    const PeEnemyAnim *to = &f->pack->anim[anim];
    const size_t words = 3 + 3 * (size_t)f->pack->bones;
    int at = 0;
    for (unsigned k = 0; k <= c->nthen; k++) {
        const unsigned move = k ? c->then[k - 1] : c->move;
        if (move >= a->moves) return;
        for (unsigned i = 0; i < a->move[move].frames && at < to->frames; i++, at++)
            for (int r = 0; r < 3; r++) to->data[at * words + r] = (int16_t)lround(a->move[move].data[i * words + r] * f->pack->source_scale);
    }
}
/* ... and those its kind always gets (PeReBattleRules.battle_clips) */
static void seat_clips(const Foe *f) {
    char asset[PE_IMP_ID_MAX], moves[PE_IMP_ID_MAX];
    const PeReBattleRules *rules = pe_re_battle_rules("re2");
    unsigned n = 0;
    const PeReBattleClip *clip = rules && rules->battle_clips ? rules->battle_clips((unsigned)f->kind, -1, &n) : NULL;
    if (!clip || pe_imp_enemy_kind_asset("re2", (unsigned)f->kind, asset, sizeof asset)) return;
    for (unsigned i = 0; i < n; i++)
        if (pack_anim(f->pack, clip[i].name) >= 0 &&
            snprintf(moves, sizeof moves, "%s/%s", asset, clip[i].set ? clip[i].set : "own") < (int)sizeof moves)
            if (clip[i].nthen) seat_joined(f, pack_anim(f->pack, clip[i].name), moves, &clip[i]);
            else seat_clip(f, pack_anim(f->pack, clip[i].name), moves, clip[i].move);
    char why[120];
    /* the Alligator's bite moves its jaws too */
    if (f->kind != 0x23 || snprintf(moves, sizeof moves, "%s/own", asset) >= (int)sizeof moves) return;
    const PeImpAnimation *own = pe_re_clips(import_store(), moves, why, sizeof why);
    if (own && own->moves && (int)own->bones == f->pack->bones && f->pack->bones > PE_ALLIGATOR_JAW)
        for (unsigned i = 0; i < n; i++)
            if (!strncmp(clip[i].name, "bite", 4)) seat_jaws(f, pack_anim(f->pack, clip[i].name), &own->move[clip[i].move]);
}

static int start_clip(Foe *f) {
    int birth_angle = 0, birth_up = 0;
    double birth_out = 0;
    if (take_birth(s_cur, &birth_angle, &birth_out, &birth_up)) {
        const double out = birth_out < 0 ? 0 : birth_out + f->pack->radius, a = birth_angle * 2 * PE_PI / 4096.0;
        if (birth_out < 0) f->facing = birth_angle, s_ctl->face(s_cur, f->facing);   /* born where its parent lies */
        go(sin(a) * out, cos(a) * out);
        if (f->kind == 0x26) f->newborn = PE_RE2_YOUNG_SAFE;
        if (birth_up > 0 && f->per > 0) f->falls.on = 1, f->falls.at = (PeRe2YoungFall){.up = birth_up}, s_ctl->set_lift(s_cur, (int)lround(birth_up / f->per));
        return 0;
    }
    const PeReEnemyPlacement *e = placed_at(f->slot);
    char asset[PE_IMP_ID_MAX];
    if (!e || pe_imp_enemy_kind_asset("re2", e->kind, asset, sizeof asset)) return 0;
    /* a zombie busy at something in the room (the director loaded it: "feeding_<move>") goes on with it,
     * 90 frames or until it's hit */
    const PeRePlayApi *api = re_api();
    char move[PE_IMP_ID_MAX], name[24];
    if (f->kind >= 0x10 && f->kind <= 0x1F && (e->behaviour & 0x3f) == 10 && api &&
        api->struct_size >= offsetof(PeRePlayApi, enemy_room_move) + sizeof api->enemy_room_move && api->enemy_room_move &&
        !api->enemy_room_move(e->slot, move, sizeof move) && strrchr(move, '/')) {
        snprintf(name, sizeof name, "feeding_%s", strrchr(move, '/') + 1);
        const int busy = pack_anim(f->pack, name);
        if (busy >= 0) {
            seat_clip(f, busy, move, 0);
            f->state = ST_ENTER, f->enter_frames = 90;
            restart(f, busy, 1);
            return 1;
        }
    }
    /* EM10.C Em10_Init: lying or feeding by its Type, else on its feet (the pack's start clips for a zombie are numbered
     * by another bank) */
    if (room_zombie(f)) return pe_enemy_flinch_wakes(f, e->behaviour & 0x3F);
    const PeImpEnemyStart *start = pe_imp_enemy_starts(asset);
    while (start && start->name && (e->behaviour & start->mask) != start->value) start++;
    const int clip = start && start->name ? pack_anim(f->pack, start->name) : -1;
    if (clip < 0) return 0;
    f->state = ST_ENTER;
    restart(f, clip, 0);
    return 1;
}

int pe_re_enemy_rules_canister_detonated(void) {
    if (s_active_ops) return s_active_ops->canister_detonated ? s_active_ops->canister_detonated() : 0;
    return s_battle.detonated;
}

/* RE-Play's combat preset (per-stage life and EXP) and Easy's share of life, once, as it comes in */
static void tune_life(Foe *f) {
    const PeRePlayApi *api = re_api();
    const PeEnemyBattleApi *b = battle_api();
    int easy = 0;
    pe_enemy_g23_begin(f, 0);
    if (f->slot < 0 || !api || !b) return;
    int hp = s_v->hp_max, exp = f->pack->exp;
    const int crawls = f->habit->crawls;
    if (api->struct_size >= offsetof(PeRePlayApi, battle_foe_tuning) + sizeof api->battle_foe_tuning && api->battle_foe_tuning) {
        int th = hp, te = exp;
        api->battle_foe_tuning((uint8_t)f->slot, hp, exp, &th, &te);
        if (th > 0) hp = th;
        if (te > 0) exp = te;
    }
    if (api->struct_size >= offsetof(PeRePlayApi, battle_foe_life_percent) + sizeof api->battle_foe_life_percent &&
        api->battle_foe_life_percent) {
        const int pct = api->battle_foe_life_percent((uint8_t)f->slot);
        if (pct > 0 && pct != 100) hp = (int)(((long long)hp * pct + 50) / 100);
        if (hp < 1) hp = 1;
        easy = pct < 100;
    }
    if (crawls && hp > 1 && !f->kept.floor) hp /= 2;   /* Em10_Init: one set down on the floor has half (one her shots put
                                                          * there keeps what it had) */
    const int most = hp;
    if (f->kept.on && f->kept.most > 0 && f->kept.life < f->kept.most) {   /* she ran from it hurt: its share of that */
        hp = (int)(((long long)most * f->kept.life + f->kept.most / 2) / f->kept.most);
        if (hp < 1) hp = 1;
    }
    pe_enemy_g23_begin(f, easy);
    if (hp != s_v->hp_max) pe_mod_log(MOD_ID, "battle: %s has %d life here, %d on the disc", f->pack->name, hp, s_v->hp_max);
    if (hp != s_v->hp_max || exp != f->pack->exp) b->set_stats(s_cur, hp, exp);
    EnemyCombatant *core = f->actor ? (EnemyCombatant *)f->actor->state : NULL;
    if (hp != most && core && core->hpAlive == hp) core->hpAliveCap = most;   /* its most stays its whole life */
}

/* RE-Play's weapon class for a headshot: its own bowgun, else by the gun's kind */
static int headshot_class(const PeRePlayApi *api, const ItemDataRecord *gun) {
    if (!gun || (api->struct_size >= offsetof(PeRePlayApi, weapon_role) + sizeof api->weapon_role && api->weapon_role &&
                 api->weapon_role(gun) == PE_RE_WEAPON_FLAMES)) return -1;   /* flames take no heads off */
    if (api->struct_size >= offsetof(PeRePlayApi, weapon_item) + sizeof api->weapon_item && api->weapon_item &&
        api->weapon_item(gun) == 0x0C) return 7;   /* PE_RE_WCLASS_BOWGUN */
    switch (gun->kind) {
    case 0: return 6;   /* club */
    case 1: return 0;   /* handgun */
    case 2: return 1;   /* shotgun */
    case 3: return 2;   /* SMG */
    case 4: return 3;   /* rifle, magnum */
    case 5: return 4;   /* grenade */
    case 6: return 5;   /* rocket */
    default: return -1;
    }
}

static Foe *foe_of_actor(const void *actor) {
    for (int i = 0; actor && i < FOES; i++)
        if (s_foe[i].used && s_foe[i].actor == actor) return &s_foe[i];
    return NULL;
}

/* An imported weapon's area, on the hit Aya aimed: who else RE2's own rules (pe_re_area_re2.h) have that
 * shot hit, hurt here, so no more ammo and no more hit hooks. Distances are RE2 units.
 *
 * One shell is one shot: PE's shotguns hit several foes a command, a few frames apart. The command's
 * first hit, the aimed one, alone decides the area; its other hits keep their own damage. */
enum { SHOT_FRAMES = 10, HURT_FRAMES = 15 };   /* HURT_FRAMES: Damage_cnt, before a weapon can hurt it again (most) */
static const void *s_shot_action;
static int s_shot_frame = -1000;
static struct { int frame, safe; } s_hurt[FOES];   /* the last such hit on each foe, and how long it is safe after */
static void hurt_now(int i, int safe) { s_hurt[i].frame = (int)g_BattleFrameCounter, s_hurt[i].safe = safe; }
static int still_safe(int i) {
    const int since = (int)g_BattleFrameCounter - s_hurt[i].frame;
    return since >= 0 && since < s_hurt[i].safe;
}
static int s_fire_damage;            /* the flame round's own damage, behind the fire it left */


/* Where RE2's weapons look for it: its first body's centre at its last think, else where it stands */
static void hit_centre(const Foe *f, double at[2]) {
    const int body = f->box[0][0] != 0 || f->box[0][2] != 0;
    at[0] = body ? f->box[0][0] : f->actor->pos_x / 65536.0;
    at[1] = body ? f->box[0][2] : f->actor->pos_z / 65536.0;
}

void pe_enemy_hit_centre(const Foe *f, double at[2]) { hit_centre(f, at); }

/* EM2B.C: only the launcher's rocket ends the Super Tyrant (its Life never goes under 10000) */
static int tyrant_stands(const Foe *f) {
    return f->habit == pe_enemy_habit_of(0x2B) &&
           (s_battle.wears_down || (s_battle.launcher != LAUNCHER_NONE && s_battle.launcher < LAUNCHER_FIRED));
}

/* PE's own "can't escape" (Battle_RollEscapeChance): Run fails, with its message, while a standing foe has
 * this bit of its second status */
#define FOE_NO_ESCAPE 0x40000u
void pe_re_enemy_rules_no_running(void) {
    for (int i = 0; i < FOES; i++) {
        EnemyCombatant *core = s_foe[i].used && s_foe[i].actor ? (EnemyCombatant *)s_foe[i].actor->state : NULL;
        if (core && core->hpAlive > 0) core->statusFlags2 |= FOE_NO_ESCAPE;
    }
}

static EnemyCombatant *standing(const Foe *f) {
    EnemyCombatant *core = f->used && f->actor ? (EnemyCombatant *)f->actor->state : NULL;
    if (!core || core->hpAlive <= 0) return NULL;
    if (pe_enemy_g23_unhurt(f)) return NULL;
    if (tyrant_stands(f)) return NULL;   /* it stays alive for the launcher */
    if (pe_enemy_dying(f) && !pe_enemy_spider_body(f)) return NULL;   /* one lying weak can still be shot */
    return core;
}

/* As the game takes a hook's `spread` from another foe, which carries two at most: its life, and its hit
 * reaction (Battle_ApplyDamage) */
static void spared(const Foe *f, const EnemyCombatant *core, int *damage);
static void hurt(EnemyCombatant *core, int damage) {
    for (int i = 0; i < FOES; i++)
        if (s_foe[i].used && s_foe[i].actor && s_foe[i].actor->state == (void *)core) spared(&s_foe[i], core, &damage);
    for (int i = 0; i < FOES; i++)   /* some of G's forms play their deaths */
        if (s_foe[i].used && s_foe[i].actor && s_foe[i].actor->state == (void *)core &&
            (g5_lives(&s_foe[i], damage, core->hpAlive) || pe_enemy_beast_lives(&s_foe[i], damage, core->hpAlive) ||
             pe_enemy_halves_lives(&s_foe[i], damage, core->hpAlive) || pe_enemy_flinch_lives(&s_foe[i], damage, core->hpAlive) || pe_enemy_death_lives(&s_foe[i], damage, core->hpAlive) ||
             pe_enemy_climb_lives(&s_foe[i], damage, core->hpAlive) || pe_enemy_crow_lives(&s_foe[i], damage, core->hpAlive) ||
             pe_enemy_moth_lives(&s_foe[i], damage, core->hpAlive) || pe_enemy_ivy_lives(&s_foe[i], damage, core->hpAlive)) &&
            damage >= core->hpAlive)
            damage = core->hpAlive - 1;
    core->hpAlive -= damage;
    core->coreFlags = (core->coreFlags & ~0x6000) | 0x4000;
}

/* Pos_em_at_ck for a flame there: the first foe in its box that can be hurt again, or -1. `reach` is a floor
 * fire's box; 0 the Flamethrower's */
static int foe_in_flame(double x, double z, double up, int dir, int reach) {
    const PeRePlayApi *api = re_api();
    const double scale = api && api->units_per_pe_unit ? api->units_per_pe_unit() : 0, a = dir * PE_PI / 2048;
    if (scale <= 0) return -1;
    for (int i = 0; i < FOES; i++) {
        const Foe *f = &s_foe[i];
        const PeBody *b = standing(f) ? body_for(f) : NULL;
        if (!b || still_safe(i)) continue;
        double at[2];
        hit_centre(f, at);
        const double dx = (at[0] - x) * scale, dz = (at[1] - z) * scale;
        const double centre = -f->box[0][1] * f->per;   /* above its floor */
        const double ahead = dx * cos(a) - dz * sin(a), side = dx * sin(a) + dz * cos(a);
        if (fabs(up - centre) <= b->box[0].h + 100 &&
            (reach ? pe_re_area_in_box(f->kind, ahead, side, reach) : pe_re_area_in_flame(f->kind, ahead, side))) return i;
    }
    return -1;
}

static int shot_burns(int shot) {
    return shot == PE_RE_SHOT_FLAME ? PE_RE2_BURN_ROUND : shot == PE_RE_SHOT_ACID ? PE_RE2_BURN_ACID : PE_RE2_BURN_NONE;
}

static int shot_heavy(int shot, const ItemDataRecord *gun) {
    if (shot_burns(shot) || shot == PE_RE_SHOT_SPARK) return 0;
    return shot >= 0 || (gun && (gun->kind == 2 || gun->kind == 5 || gun->kind == 6));
}

/* Fire or acid (PE_RE2_BURN_*) on one that lives through it; `near`: RE2's nearest column */
static void burns(Foe *f, int how, int near) {
    int arm = 0;
    if (!how || pe_enemy_spider_body(f)) return;
    if (room_zombie(f)) {
        if (pe_re2_burn_zombie(&f->burn, how, near, &arm, host_rnd, f))
            pe_mod_log(MOD_ID, "battle: %s %s", f->pack->name, how == PE_RE2_BURN_ACID ? "melts" : "burns");
        if (arm && !f->habit->crawls && !f->dmg.crawling) pe_enemy_limbs_melt(f, arm);
    } else if (f->kind == 0x3A) {
        uint32_t parts = 0;
        const int had = f->burn.wings > 0;
        const int gone = pe_re2_burn_moth(&f->burn, how) && pe_enemy_damage_sever(f->dmg_prof, &f->dmg, PE_LIMB_WINGS, &parts);
        if (gone) pe_mod_log(MOD_ID, "battle: %s's wings burn away", f->pack->name);
        if (had) pe_enemy_hits_wings(f, how, gone, parts);
    } else if (f->kind == 0x25 && how == PE_RE2_BURN_ACID) {
        const int leg = pe_re2_spider_leg(&f->burn, host_rnd, f);
        if (leg >= 0) pe_enemy_limbs_spider(f, leg, 1);
    }
}
/* EM25_S0.C Em25_dm_ftl: the magnums, the shotguns, the grenade and the rocket take one of the giant spider's legs */
static void breaks_leg(Foe *f, int shot, const ItemDataRecord *gun) {
    if (f->kind != 0x25 || pe_enemy_spider_body(f) || !(shot == PE_RE_SHOT_SHOTGUN || shot == PE_RE_SHOT_CUSTOM_SHOTGUN || shot == PE_RE_SHOT_CUSTOM_MAGNUM ||
                             shot == PE_RE_SHOT_EXPLOSIVE || shot == PE_RE_SHOT_ROCKET || (shot < 0 && gun && gun->kind == 4))) return;
    const int leg = pe_re2_spider_leg(&f->burn, host_rnd, f);
    if (leg >= 0) pe_enemy_limbs_spider(f, leg, 0);
}
/* EM10.C Em10_mv01: a point of its life every 8 frames as it walks, reeling, its walk half as fast again if alight */
static int steps_burning(Foe *f) {
    int turn;
    const int walks = room_zombie(f) && f->state == ST_WALK && !f->habit->crawls && !f->dmg.crawling;
    const int lost = pe_re2_burn_step(&f->burn, walks, &turn, host_rnd, f);
    if (turn) pe_enemy_face(f, (f->facing + turn) & 0xFFF);
    if (walks && f->burn.alight && (int)f->frame % 3 == 2 && f->anim >= 0) {   /* (Joint_move_skip) */
        const int next = (int)f->frame + 1;
        s_ctl->set_frame(s_cur, next < f->pack->anim[f->anim].frames ? next : 0);
    }
    EnemyCombatant *core = f->actor ? (EnemyCombatant *)f->actor->state : NULL;
    if (!lost || !core || core->hpAlive <= 0 || f->pack->hp <= 0) return 0;
    f->burnt += (double)core->hpAliveCap / f->pack->hp;
    const int whole = (int)f->burnt;
    f->burnt -= whole;
    if (whole) f->killed_by = PE_RE2_KILL_BURNS, hurt(core, whole);
    return core->hpAlive <= 0;
}

static void shock_and_limbs(Foe *f, int spark, int heavy, int decap, int hp_after, int hp_max);
static void arms_shot(Foe *f, int pistol, int column, double x, double z);
/* What the partner's shot does to the foe thinking now: `damage` of RE2's life, from the column she was in */
static void partner_hits(Foe *f, int damage, int column) {
    EnemyCombatant *core = standing(f);
    const PeEnemyFoeView *her = pe_enemy_partner_view(s_cur);
    if (!core || !her || f->pack->hp <= 0 || unhurt(f) || out_of_reach(f)) return;
    f->partner_left += damage * (double)core->hpAliveCap / f->pack->hp;
    const int whole = (int)f->partner_left, after = core->hpAlive - whole;
    f->partner_left -= whole;
    if (whole <= 0) return;
    f->partner_shot = 2, f->killed_by = PE_RE2_KILL_OTHER, f->killed_from = column;
    shock_and_limbs(f, 0, 0, 0, after, core->hpAliveCap);
    if (room_zombie(f) && !f->habit->crawls && !f->dmg.crawling && after > 0) arms_shot(f, 1, column, her->aya_x, her->aya_z);
    hurt(core, whole);
    pe_mod_log(MOD_ID, "battle: the partner shoots %s, %d of its life (%d left)", f->pack->name, whole, core->hpAlive);
}

static void shock_and_limbs(Foe *f, int spark, int heavy, int decap, int hp_after, int hp_max) {
    if (!f || !f->dmg_prof || pe_enemy_spider_body(f)) return;
    uint32_t new_parts = 0;
    const uint32_t lost = pe_enemy_damage_hit(f->dmg_prof, &f->dmg, spark ? PE_ELEM_SPARK : PE_ELEM_NONE, heavy, decap, hp_after, hp_max,
                                              (unsigned)(rnd() * 100), &new_parts);
    if (lost) {   /* (drawn without them by pe_enemy_limbs_draw) */
        if (!blood(f)) bleed(f, f->habit->bleed + 4);
        pe_mod_log(MOD_ID, "battle: %s lost limb mask 0x%x (crawl=%d ground=%d no_hold=%d)",
                   f->pack->name, lost, f->dmg.crawling, f->dmg.grounded, f->dmg.no_hold);
    }
}

static void arms_shot(Foe *f, int pistol, int column, double x, double z) {
    pe_enemy_limbs_shot(f, pe_re2_arm_damage(pistol, column), turn_diff(f->facing, angle_to(f->x, f->z, x, z, f->facing)));
}
/* Its arms, by a shot on its middle: a pistol's or the knife's hurts them twice as much as the others */
static void shot_at_arms(Foe *f, const ItemDataRecord *gun, int column, int hp_after) {
    if (!room_zombie(f) || f->habit->crawls || f->dmg.crawling || hp_after <= 0 || !g_PlayerEntity || f->per <= 0) return;
    const double ax = g_PlayerEntity->pos_x / 65536.0, az = g_PlayerEntity->pos_z / 65536.0;
    if (column < 0) column = pe_re2_shot_column(hypot(ax - f->x, az - f->z) * f->per);
    arms_shot(f, gun && gun->kind <= 1, column, ax, az);
}

/* EM10.C Em10_dm02: a near shotgun hit cuts a standing zombie in half, if it lives through it or one time in four that
 * it doesn't: that one goes on with 10 life. In water it only dies. */
static void shot_cuts(Foe *f, int shot, int column, EnemyCombatant *core, int *damage) {
    if (!room_zombie(f) || f->habit->crawls || !g_PlayerEntity || f->per <= 0 || f->pack->hp <= 0 || !pe_enemy_halves_can(f)) return;
    const double ax = g_PlayerEntity->pos_x / 65536.0, az = g_PlayerEntity->pos_z / 65536.0;
    if (column < 0) column = pe_re2_shot_column(hypot(ax - f->x, az - f->z) * f->per);
    if (!pe_re2_zombie_cut(shot == PE_RE_SHOT_SHOTGUN || shot == PE_RE_SHOT_CUSTOM_SHOTGUN, column)) return;
    const PeRePlayApi *api = re_api();
    if (RE_API_HAS(api, battle_water) && api->battle_water(f->x, f->z) > 0) {
        if (*damage < core->hpAlive) *damage = core->hpAlive;
        return;
    }
    if (*damage >= core->hpAlive) {
        if (shot != PE_RE_SHOT_SHOTGUN || host_rnd(NULL) & 3) return;   /* (the custom one's kills are Em10_die02's) */
        const int left = core->hpAliveCap * 10 / f->pack->hp;
        core->hpAlive = *damage + (left > 0 ? left : 1);
        core->coreFlags &= ~0x400u;
    }
    pe_enemy_halves_cut(f, abs(turn_diff(f->facing, angle_to(f->x, f->z, ax, az, f->facing))) < 0x400);
}

/* A foe that can't die yet (PeHabit keeps): a hit that would kill it leaves it that much */
static void spared(const Foe *f, const EnemyCombatant *core, int *damage) {
    int full = 0;
    const int keep = f->habit && f->habit->keeps ? f->habit->keeps(f, &full) : 0;
    if (!keep || full <= 0 || *damage < core->hpAlive) return;
    const int left = (int)ceil((double)keep * core->hpAliveCap / full);
    *damage = core->hpAlive > left ? core->hpAlive - left : 0;
    pe_mod_log(MOD_ID, "battle: %s can't die yet, left with %d", f->pack->name, core->hpAlive - *damage);
}

/* What the shot is to a zombie it kills (EM10.C Em10_die's rows) */
static void shot_kills(Foe *f, const PeRePlayApi *api, const ItemDataRecord *gun, int shot, int column) {
    if (!room_zombie(f) || !g_PlayerEntity || f->per <= 0) return;
    if (column < 0) {
        const double ax = g_PlayerEntity->pos_x / 65536.0, az = g_PlayerEntity->pos_z / 65536.0;
        column = pe_re2_shot_column(hypot(ax - f->x, az - f->z) * f->per);
    }
    f->killed_from = column;
    f->killed_by = shot == PE_RE_SHOT_SHOTGUN ? PE_RE2_KILL_SHOTGUN : shot == PE_RE_SHOT_CUSTOM_SHOTGUN ? PE_RE2_KILL_CUSTOM_SHOTGUN
                 : shot == PE_RE_SHOT_EXPLOSIVE ? PE_RE2_KILL_GRENADE : shot == PE_RE_SHOT_ROCKET ? PE_RE2_KILL_ROCKET
                 : shot == PE_RE_SHOT_BOWGUN ? PE_RE2_KILL_BOWGUN : shot == PE_RE_SHOT_ACID ? PE_RE2_KILL_ACID
                 : shot == PE_RE_SHOT_CUSTOM_MAGNUM || (shot < 0 && api && headshot_class(api, gun) == 3) ? PE_RE2_KILL_MAGNUM
                 : PE_RE2_KILL_OTHER;
}

static int fire_burns(double x, double z, double up, int dir, int reach) {
    const int i = foe_in_flame(x, z, up, dir, reach);
    if (i < 0) return 0;
    Foe *f = &s_foe[i];
    EnemyCombatant *core = standing(f);
    const int damage = pe_re_area_damage(PE_RE_SHOT_FLAME, f->kind, PE_RE_AREA_FAR, s_fire_damage, PE_RE_AREA_DIRECT);
    hurt_now(i, HURT_FRAMES);
    pe_mod_log(MOD_ID, "battle: fire burns %s (life %d, damage %d)", f->pack->name, core->hpAlive, damage);
    hurt(core, damage);
    if (core->hpAlive > 0) burns(f, PE_RE2_BURN_ROUND, 0);
    return 1;
}

/* The Flamethrower: each round PE's gun fires is a unit of fuel, PE_RE_FUEL_FRAMES of RE2's flames. PE's own
 * hit hurts the aimed foe; the flames hurt the others they meet, as much for as long. */

static int flames_in_hand(const PeRePlayApi *api, const ItemDataRecord *gun) {
    return gun && api && api->struct_size >= offsetof(PeRePlayApi, weapon_role) + sizeof api->weapon_role &&
           api->weapon_role && api->weapon_role(gun) == PE_RE_WEAPON_FLAMES;
}

static int flame_burns(double x, double z, double up, int dir) {
    const int i = foe_in_flame(x, z, up, dir, 0);
    if (i < 0) return 0;
    Foe *f = &s_foe[i];
    hurt_now(i, pe_re_area_flame_safe(f->kind));
    EnemyCombatant *core = standing(f);
    if (f->actor == s_flames.aimed || !s_flames.damage) {
        if (core && core->hpAlive > 0) burns(f, PE_RE2_BURN_FLAMES, 1);
        return 1;
    }
    const int damage = pe_re_area_flame_damage(f->kind, s_flames.damage);
    pe_mod_log(MOD_ID, "battle: flame burns %s (life %d, damage %d)", f->pack->name, core->hpAlive, damage);
    hurt(core, damage);
    if (core->hpAlive > 0) burns(f, PE_RE2_BURN_FLAMES, 1);
    return 1;
}

static const Foe *foe_aimed_at(const Foe *struck) {
    for (int i = 0; s_target && i < FOES; i++) {
        const uintptr_t actor = (uintptr_t)s_foe[i].actor, at = (uintptr_t)s_target;
        if (standing(&s_foe[i]) && at >= actor && at - actor < sizeof *s_foe[i].actor) return &s_foe[i];
    }
    return struck;
}

/* A round of a gun whose shot RE-Play draws itself: the game's flash, gunfire and sparks are left out
 * (pe_re_shot.c), as long as RE-Play can draw it */
static int on_weapon_shot(void *ctx, void *user) {
    (void)user;
    PeHookWeaponShot *shot = ctx;
    const PeRePlayApi *api = re_api();
    if (shot && shot->part == PE_SHOT_ROUND && round_spared()) { shot->effect = shot->sound = 0; return 0; }
    if (!shot || !s_re.active || !api || api->struct_size < offsetof(PeRePlayApi, weapon_role) + sizeof api->weapon_role ||
        !api->weapon_role)
        return 0;
    const ItemDataRecord *gun = Inv_EquippedWeaponRecord();
    const int drawn = api->struct_size >= offsetof(PeRePlayApi, battle_flames) + sizeof api->battle_flames &&
                      api->battle_flames && api->units_per_pe_unit && api->units_per_pe_unit() > 0;
    const int part = shot->part == PE_SHOT_HIT ? PE_RE_SHOT_PART_HIT : PE_RE_SHOT_PART_ROUND;
    if (gun && part == PE_RE_SHOT_PART_ROUND && RE_API_HAS(api, weapon_item) && RE_API_HAS(api, battle_shake))
        api->battle_shake(-1, api->weapon_item(gun), 0, 0, 0);
    if (gun && pe_re_shot_shown(api->weapon_role(gun), part, drawn, &shot->effect, &shot->sound) && part == PE_RE_SHOT_PART_ROUND &&
        !s_shot_said++)
        pe_mod_log(MOD_ID, "battle: the game's shot is hidden for this gun; RE-Play draws its own");
    return 0;
}

static int on_weapon_fired(void *ctx, void *user) {
    (void)ctx, (void)user;
    if (round_spared()) return 0;
    s_fired_at = (unsigned)g_BattleFrameCounter;
    if (s_re.active) {
        s_re.fired_at = (unsigned)g_BattleFrameCounter + 1u;
        s_re.loud_until = (unsigned)g_BattleFrameCounter + 150u;
        if (flames_in_hand(re_api(), Inv_EquippedWeaponRecord())) s_flames.left += PE_RE_FUEL_FRAMES;
    }
    return 0;
}

/* A frame of the burst, from where Aya stands to the foe she aims at, level if that is high enough */
static void step_flames(const FieldActor *aya) {
    if (s_flames.left <= 0 || g_BattleModeState != 0 || (g_GameStateFlags & (4 | 0x100))) return;
    const PeRePlayApi *api = re_api();
    const double scale = api && api->units_per_pe_unit ? api->units_per_pe_unit() : 0;
    if (scale <= 0 || api->struct_size < offsetof(PeRePlayApi, battle_flames) + sizeof api->battle_flames || !api->battle_flames) {
        s_flames.left = 0;
        return;
    }
    const double x = aya->pos_x / 65536.0, z = aya->pos_z / 65536.0;
    const Foe *foe = foe_aimed_at(foe_of_actor(s_flames.aimed));
    const PeReFlameNozzle *n = pe_re_flame_nozzle;
    double c = 0, s = 0;
    if (foe && foe->actor) {
        double at[2];
        hit_centre(foe, at);
        const double dx = at[0] - x, dz = at[1] - z, d = hypot(dx, dz);
        if (d > 0) c = dx / d, s = dz / d;
        const PeBody *b = body_for(foe);
        const double centre = -foe->box[0][1] * foe->per;
        for (int k = 0; b && k < 3; k++) {
            const PeReFlameNozzle *m = &pe_re_flame_nozzle[k];
            const double on = d * scale - m->ahead;
            const double up = m->up + (on > 0 ? on * m->rise / sqrt(4096.0 * 4096.0 - (double)m->rise * m->rise) : 0);
            if (fabs(up - centre) <= b->box[0].h + 100) { n = m; break; }
        }
    }
    if (!c && !s) {
        s_flames.left = 0;
        return;
    }
    s_flames.left--;
    if (api->battle_flames(++s_flames.frame, x + (n->ahead * c - n->side * s) / scale, z + (n->ahead * s + n->side * c) / scale,
                           n->up, (int)lround(-atan2(s, c) * 2048 / PE_PI) & 4095, n->rise, flame_burns) && s_flames.frame == 1)
        pe_mod_log(MOD_ID, "battle: no flames from the Flamethrower (no room for them, or no art)");
    if (!s_flames.left) s_flames.frame = 0;
}

/* Which of RE2's area rules the gun in hand has, or -1 */
static int area_shot(const PeRePlayApi *api, const ItemDataRecord *gun) {
    const int item = api->struct_size >= offsetof(PeRePlayApi, weapon_item) + sizeof api->weapon_item && api->weapon_item
                         ? api->weapon_item(gun) : 0;
    if (item == 0x0C) return PE_RE_SHOT_BOWGUN;   /* PL_WEP2.C pl_bow: 3-bolt fan */
    switch (api->weapon_role(gun)) {
    case PE_RE_WEAPON_CLOSE_SHOTGUN: return item == 8 ? PE_RE_SHOT_CUSTOM_SHOTGUN : PE_RE_SHOT_SHOTGUN;
    case PE_RE_WEAPON_SPARK_BEAM: return PE_RE_SHOT_SPARK;
    case PE_RE_WEAPON_PIERCING: return PE_RE_SHOT_CUSTOM_MAGNUM;
    case PE_RE_WEAPON_ROCKET: return PE_RE_SHOT_ROCKET;
    case PE_RE_WEAPON_GRENADE_SPLASH: {
        const char *round = pe_re_weapon_ammo_type(gun);
        return round && !strcmp(round, "re2.flame") ? PE_RE_SHOT_FLAME
             : round && !strcmp(round, "re2.acid") ? PE_RE_SHOT_ACID : PE_RE_SHOT_EXPLOSIVE;
    }
    default: return -1;
    }
}

/* PE's rocket (action 6) hits every enemy on the field (Battle_ResolveHitOnTimer), the aimed one and the rest
 * in the field's order; RE2's only those by where it bursts. The others' hits still to come are taken back,
 * and `s_spared`'s own, under way, once the game has run it (on_enemy_hit_end). */
enum { PE_ROCKET = 6, HIT_BITS = 0x6000, HIT_TO_COME = 0x2000 };
static int on_target_preview(void *ctx, void *user) {
    (void)user;
    const PeHookTargetPreview *p = ctx;
    if (p && p->object) s_target = p->object;
    return 0;
}
static int on_enemy_hit_end(void *ctx, void *user) {
    (void)user;
    const Foe *f = s_spared && ctx == s_spared ? foe_of_actor(ctx) : NULL;
    if (f && f->actor->state) ((EnemyCombatant *)f->actor->state)->coreFlags &= ~HIT_BITS;
    if (f) s_spared = NULL;
    return 0;
}

/* The held room's walls for an area weapon, by the game's own tests (PeRePlayApi.battle_shot_blocked and
 * battle_round_inside): 1 in the way, 0 not, -1 not known */
static int walls_shot(const PeRePlayApi *api, const double me[2], const double at[2], double up) {
    if (api->struct_size < offsetof(PeRePlayApi, battle_shot_blocked) + sizeof api->battle_shot_blocked ||
        !api->battle_shot_blocked)
        return -1;
    const double from = -k_aya_body.y;   /* her body's middle */
    return api->battle_shot_blocked(me[0], me[1], from, at[0], at[1], up);
}
typedef struct { const PeRePlayApi *api; double me[2], c, s, scale; } AreaWalls;
static int round_walled(void *ctx, double ahead, double side, double up) {
    const AreaWalls *w = ctx;
    if (w->api->struct_size < offsetof(PeRePlayApi, battle_round_inside) + sizeof w->api->battle_round_inside ||
        !w->api->battle_round_inside)
        return 0;
    const double x = w->me[0] + (ahead * w->c - side * w->s) / w->scale, z = w->me[1] + (ahead * w->s + side * w->c) / w->scale;
    return w->api->battle_round_inside(x, z, up, 2) == 1;   /* Esp_0f's Sca_get_ground, 2 wide */
}

static void area_hit(PeHookEnemyDamage *hit, const Foe *struck, const EnemyCombatant *core) {
    const Foe *primary = struck;
    if (!hit->ordinary || !g_PlayerEntity || hit->source != g_PlayerEntity->state || !primary->actor) return;
    const Combatant *aya = hit->source;
    const ItemDataRecord *gun = Inv_EquippedWeaponRecord();
    /* a shot from the gun in hand: Aya's action id is the fired weapon's kind (2 shotgun, 5 launcher) */
    if (!gun || !aya->action || aya->action->actionCode.actionId != gun->kind) return;
    const PeRePlayApi *api = re_api();
    if (!api || api->struct_size < offsetof(PeRePlayApi, weapon_role) + sizeof api->weapon_role || !api->weapon_role ||
        !api->units_per_pe_unit)
        return;
    const int shot = area_shot(api, gun);
    if (shot < 0) return;
    const int now = (int)g_BattleFrameCounter, since = now - s_shot_frame;
    if (aya->action == s_shot_action && since >= 0 && since < SHOT_FRAMES) return;
    s_shot_action = aya->action;
    s_shot_frame = now;
    const int rocket = gun->kind == PE_ROCKET;
    if (rocket) primary = foe_aimed_at(struck);
    const double scale = api->units_per_pe_unit();   /* RE2 units to a field unit */
    if (scale <= 0) return;
    const double me[2] = {g_PlayerEntity->pos_x / 65536.0, g_PlayerEntity->pos_z / 65536.0};
    double at[2];
    hit_centre(primary, at);
    const double dx = (at[0] - me[0]) * scale, dz = (at[1] - me[1]) * scale, distance = hypot(dx, dz);
    if (distance <= 0) return;

    PeReAreaFoe foes[FOES];
    int index[FOES], count = 0, aimed = -1;
    for (int i = 0; i < FOES; i++) {
        const Foe *foe = &s_foe[i];
        if (foe != primary && (!standing(foe) || unhurt(foe) || out_of_reach(foe))) continue;
        hit_centre(foe, at);
        const double x = (at[0] - me[0]) * scale, z = (at[1] - me[1]) * scale;
        const PeBody *body = body_for(foe);
        if (foe == primary) aimed = count;
        const double centre = -foe->box[0][1] * foe->per;   /* above her floor */
        foes[count] = (PeReAreaFoe){foe->kind, (x * dx + z * dz) / distance, (z * dx - x * dz) / distance,
                                    body ? body->box[0].w : 0, 0, foe->lift * foe->per, centre,
                                    body ? body->box[0].h : 0, 0, body ? body->reach : 0};
        /* the room's walls in the line of fire, from her body's middle to its (RE2 aims neck to neck) */
        foes[count].walled = foe != primary && walls_shot(api, me, at, centre) == 1;
        index[count++] = i;
    }
    if (aimed < 0) return;
    PeReAreaBurst burst = {0, 0, 0};
    AreaWalls walls = {api, {me[0], me[1]}, dx / distance, dz / distance, scale};
    pe_re_area_shot_walls(shot, foes, count, aimed, rnd, &burst, round_walled, &walls);

    /* The shotguns' near hit is death to RE2's zombies, which PE's shotgun isn't on its own */
    const int shell = shot == PE_RE_SHOT_SHOTGUN || shot == PE_RE_SHOT_CUSTOM_SHOTGUN, base = *hit->damage;
    const int as = foes[aimed].hit ? foes[aimed].hit : PE_RE_AREA_DIRECT;
    if (shell && room_zombie(primary) && pe_re_area_kills(shot, primary->kind, as) && base < core->hpAlive)
        *hit->damage = core->hpAlive;
    hurt_now(index[aimed], HURT_FRAMES);

    static const char *const k_shot[] = {"explosive round", "flame round", "acid round", "Sparkshot", "rocket",
                                         "shotgun shell", "Custom Shotgun shell", "Custom Magnum round"};
    char others[160] = "";
    int hits = 1;
    /* the Sparkshot's arcs, to the aimed foe and from it to the others */
    const int bolts = shot == PE_RE_SHOT_SPARK &&
                      api->struct_size >= offsetof(PeRePlayApi, battle_bolt) + sizeof api->battle_bolt && api->battle_bolt;
    const double px = primary->actor->pos_x / 65536.0, pz = primary->actor->pos_z / 65536.0;
    if (bolts) api->battle_bolt(me[0], me[1], px, pz, 18);
    for (int k = 0; k < count; k++) {
        const Foe *foe = &s_foe[index[k]];
        EnemyCombatant *other = (EnemyCombatant *)foe->actor->state;
        if (rocket && k != aimed && !foes[k].hit) {
            if (foe == struck) *hit->damage = 0, s_spared = foe->actor;
            else if ((other->coreFlags & HIT_BITS) == HIT_TO_COME) other->coreFlags &= ~HIT_BITS;
        }
        if (k == aimed || !foes[k].hit) continue;
        if (foe == struck || (rocket && (other->coreFlags & HIT_BITS) == HIT_TO_COME)) {   /* the game hurts it itself */
            hits++, hurt_now(index[k], HURT_FRAMES);
            continue;
        }
        int damage = pe_re_area_damage(shot, foe->kind, foes[k].hit, base, as);
        if (shell && room_zombie(foe) && pe_re_area_kills(shot, foe->kind, foes[k].hit) && damage < other->hpAlive)
            damage = other->hpAlive;
        const size_t n = strlen(others);
        snprintf(others + n, sizeof others - n, " %d for %d of %d", index[k], damage, other->hpAlive);
        shot_cuts(&s_foe[index[k]], shot, foes[k].hit - PE_RE_AREA_DIRECT, other, &damage);
        shot_kills(&s_foe[index[k]], api, gun, shot, foes[k].hit - PE_RE_AREA_DIRECT);
        hurt(other, damage);
        shock_and_limbs(&s_foe[index[k]], shot == PE_RE_SHOT_SPARK, shot_heavy(shot, gun), 0, other->hpAlive, other->hpAliveCap);
        if (other->hpAlive > 0) {
            burns(&s_foe[index[k]], shot_burns(shot), foes[k].hit == PE_RE_AREA_DIRECT);
            breaks_leg(&s_foe[index[k]], shot, gun);
        }
        shot_at_arms(&s_foe[index[k]], gun, foes[k].hit - PE_RE_AREA_DIRECT, other->hpAlive);
        hurt_now(index[k], HURT_FRAMES), hits++;
        if (bolts) api->battle_bolt(px, pz, foe->actor->pos_x / 65536.0, foe->actor->pos_z / 65536.0, 18);
    }
    pe_mod_log(MOD_ID, "battle: %s hit %d (%s at %.0f, life %d, damage %d; others%s)", k_shot[shot], hits, primary->pack->name,
               distance, primary == struck ? core->hpAlive : standing(primary)->hpAlive, primary == struck ? *hit->damage : base,
               *others ? others : " none");

    /* the flame round's burst and the fire it leaves */
    if (shot == PE_RE_SHOT_FLAME &&
        api->struct_size >= offsetof(PeRePlayApi, battle_fire) + sizeof api->battle_fire && api->battle_fire) {
        const double c = dx / distance, s = dz / distance;
        s_fire_damage = base;
        if (api->battle_fire(me[0] + (burst.ahead * c - burst.side * s) / scale, me[1] + (burst.ahead * s + burst.side * c) / scale,
                             burst.up, (int)lround(-atan2(dz, dx) * 2048 / PE_PI) & 4095, fire_burns))
            pe_mod_log(MOD_ID, "battle: no fire from the flame round (no room for it, or no art)");
    }
}

/* One that has joined and not had its first frame yet: whose it is isn't known by its actor before that */
static int birth_waits(void) {
    for (int i = 0; i < (int)(sizeof s_battle.births / sizeof *s_battle.births); i++) if (s_battle.births[i].foe >= 0) return 1;
    return 0;
}

/* A hit Aya lands on one of ours: RE-Play's headshot rule, an area weapon's other foes, the Alligator's
 * canister, and the Super Tyrant kept alive for the launcher */
static int on_enemy_damage(void *ctx, void *user) {
    (void)user;
    PeHookEnemyDamage *hit = ctx;
    Foe *f = hit && *hit->damage > 0 ? foe_of_actor(hit->target) : NULL;
    EnemyCombatant *core = f && f->actor ? (EnemyCombatant *)f->actor->state : NULL;
    if (!f && hit && *hit->damage > 0 && hit->target != g_PlayerEntity && birth_waits()) { *hit->damage = 0; return 0; }
    if (!core || core->hpAlive <= 0) return 0;
    if (g_PlayerEntity && hit->source == g_PlayerEntity->state && hit->ordinary) s_struck = (int)(f - s_foe);
    if (unhurt(f) || pe_enemy_g23_unhurt(f) || (pe_enemy_dying(f) && !pe_enemy_spider_body(f)) || out_of_reach(f)) { *hit->damage = 0, core->coreFlags &= ~0x400u; return 0; }
    const int aya = g_PlayerEntity && hit->source == g_PlayerEntity->state;
    const PeRePlayApi *api = re_api();
    const ItemDataRecord *gun = Inv_EquippedWeaponRecord();
    int decap = 0, hs = 0;
    const int walled = aya && hit->ordinary && !f->holding && pe_enemy_walled(f);
    if (aya && hit->ordinary && f->slot >= 0 && gun && (gun->kind == 1 || (RE_API_HAS(api, weapon_item) && api->weapon_item(gun))) &&
        RE_API_HAS(api, battle_shot)) {   /* (a club, and her own bigger guns, stay the host's) */
        const double ax = g_PlayerEntity->pos_x / 65536.0, az = g_PlayerEntity->pos_z / 65536.0;
        *hit->damage = api->battle_shot((uint8_t)f->slot, re2_weapon(), pe_re2_shot_column(hypot(ax - f->x, az - f->z) * f->per),
                                        *hit->damage);
    }
    if (aya && hit->ordinary && !walled && f->slot >= 0 && api &&
        api->struct_size >= offsetof(PeRePlayApi, battle_headshot) + sizeof api->battle_headshot && api->battle_headshot) {
        const int wclass = headshot_class(api, gun);
        const int next = wclass < 0 ? 0 : api->battle_headshot((uint8_t)f->slot, wclass, core->hpAlive, core->hpAliveCap,
                                                               *hit->damage, &hs, &decap);
        if (hs) {
            *hit->damage = next;
            if (f->head_valid) {
                f->headshot_flash = 8;
                if (f->actor) {
                    RenderObjectEntity *o = &((FieldActor *)f->actor)->render_object;
                    o->target_x = (s16)lrint(f->head_at[0]);
                    o->target_y = (s16)lrint(f->head_at[1]);
                    o->target_z = (s16)lrint(f->head_at[2]);
                }
                if (RE_API_HAS(api, battle_effect) && f->habit && f->habit->blood) {
                    const double up = (f->actor->pos_y / 65536.0 - f->head_at[1]) * f->per;
                    const int dir = g_PlayerEntity
                        ? ((int)lrint(atan2(f->head_at[0] - g_PlayerEntity->pos_x / 65536.0,
                                            f->head_at[2] - g_PlayerEntity->pos_z / 65536.0) * 2048.0 / PE_PI) - 0x400) & 0xFFF
                        : (f->facing - 0x400) & 0xFFF;
                    api->battle_effect(f->head_at[0], f->head_at[2], up, f->habit->blood, dir);
                }
            }
            pe_mod_log(MOD_ID, "battle: %s on %s (class %d, %d of %d)", decap ? "headshot, decapitated" : "headshot",
                       f->pack->name, wclass, next, core->hpAlive);
            pe_toast(decap ? "Headshot! Decapitated!" : "Headshot!");
        }
    }
    const int flames = aya && hit->ordinary && flames_in_hand(api, gun);
    if (flames) s_flames.damage = *hit->damage, s_flames.aimed = f->actor;
    area_hit(hit, f, core);
    if (walled) {   /* PL_WEP.C: the wall takes the shot */
        *hit->damage = 0, core->coreFlags &= ~0x400u;
        pe_mod_log(MOD_ID, "battle: a wall stops the shot at %s", f->pack->name);
        return 0;
    }
    if (aya && hit->ordinary) {
        const int shot = gun && api && api->struct_size >= offsetof(PeRePlayApi, weapon_role) + sizeof api->weapon_role &&
                                 api->weapon_role
                             ? area_shot(api, gun)
                             : -1;
        shock_and_limbs(f, shot == PE_RE_SHOT_SPARK, !flames && shot_heavy(shot, gun), decap, core->hpAlive - *hit->damage, core->hpAliveCap);
        if (core->hpAlive > *hit->damage) {
            if (!flames) burns(f, shot_burns(shot), 1);
            breaks_leg(f, shot, gun);
        }
        if (!hs) shot_at_arms(f, gun, shot >= 0 && shot <= PE_RE_SHOT_ROCKET ? 0 : -1, core->hpAlive - *hit->damage);
        if (!hs) shot_cuts(f, shot, -1, core, hit->damage);
        shot_kills(f, api, flames ? NULL : gun, shot, shot == PE_RE_SHOT_EXPLOSIVE || shot == PE_RE_SHOT_ROCKET ? 0 : -1);
    }
    spared(f, core, hit->damage);
    if (tyrant_stands(f) || g5_lives(f, *hit->damage, core->hpAlive) || pe_enemy_beast_lives(f, *hit->damage, core->hpAlive) ||
        pe_enemy_halves_lives(f, *hit->damage, core->hpAlive) || pe_enemy_flinch_lives(f, *hit->damage, core->hpAlive) || pe_enemy_death_lives(f, *hit->damage, core->hpAlive) ||
        pe_enemy_climb_lives(f, *hit->damage, core->hpAlive) || pe_enemy_crow_lives(f, *hit->damage, core->hpAlive) ||
        pe_enemy_moth_lives(f, *hit->damage, core->hpAlive) || pe_enemy_ivy_lives(f, *hit->damage, core->hpAlive)) {
        /* EM2B.C: it stays alive until the launcher's shot (the game's instant death too); death_of: some of G's
         * forms until their deaths are over; a dog until its final pose */
        core->coreFlags &= ~0x400u;
        if (*hit->damage >= core->hpAlive) *hit->damage = core->hpAlive - 1;
    }
    /* EM23.C: a shot at the canister in its mouth sets it off (not a punch, not the game's action 8) */
    if (f->habit == pe_enemy_habit_of(0x23) && s_battle.canister && aya && hit->ordinary && gun && gun->kind >= 1 && gun->kind < 8 &&
        ((const Combatant *)hit->source)->action && ((const Combatant *)hit->source)->action->actionCode.actionId != 8) {
        if (*hit->damage < core->hpAlive) *hit->damage = core->hpAlive;
        s_battle.canister = 0, s_battle.detonated = 1;
        const int blast = pack_anim(f->pack, "canister");   /* its head blown apart, its own death */
        if (blast >= 0) s_ctl->set_death((int)(f - s_foe), blast);
        pe_toast("The gas canister exploded.");
        pe_mod_log(MOD_ID, "battle: Aya shot the Alligator's gas canister%s", blast >= 0 ? "" : " (its pack has no \"canister\" clip)");
    }
    if (*hit->damage >= core->hpAlive && (f->kind == 0x25 || f->kind == 0x28))
        spawn_death_young(f);
    return 0;
}

/* The Super Tyrant's two fights in 7-02. The first ends once it is worn down (EM2B.C: Life under 20000), or after
 * 1800 frames (the room's proc 10), and the room shows the launcher thrown to her. The second starts with it at her
 * feet: Square picks it up, and with a full time bar Square fires it; the room shows the rest (pe_re_scd.c boss_end). */
#define WEARS_DOWN_FRAMES 1800u
static int leaves_for_scene(void) {
    s_ctl->set_death_pose(s_cur, 1);
    s_ctl->defeat(s_cur);
    return 1;
}
static int step_launcher(Foe *f) {
    if (!tyrant_stands(f)) return 0;
    EnemyCombatant *core = f->actor ? (EnemyCombatant *)f->actor->state : NULL;
    Combatant *aya = g_PlayerEntity ? (Combatant *)g_PlayerEntity->state : NULL;
    if (!core || core->hpAlive <= 0 || !aya || !aya->curHP) return 0;
    if (s_battle.wears_down) {
        if (core->hpAlive > 1 && ++s_battle.lasted < WEARS_DOWN_FRAMES) return 0;
        s_battle.wears_down = 0;
        pe_mod_log(MOD_ID, "battle: the Tyrant is %s: the room throws her the launcher", core->hpAlive > 1 ? "still up after a minute" : "worn down");
        return leaves_for_scene();
    }
    if (f->frames == 1) pe_toast("The rocket launcher is here. Square to pick it up.");
    if (g_BattleModeState != 0 || (g_GameStateFlags & 0x100) || !(g_FieldPadPressed & BATTLE_SQUARE)) return 0;
    g_FieldPadPressed &= ~BATTLE_SQUARE;
    if (s_battle.launcher == LAUNCHER_DROPPED) {
        s_battle.launcher = LAUNCHER_HELD;
        pe_toast("Rocket launcher ready. At full ATB, press Square to fire.");
        pe_mod_log(MOD_ID, "battle: Aya picked up the Tyrant's rocket launcher");
    } else if (aya->atb >= CHARGE_FULL) {
        s_battle.launcher = LAUNCHER_FIRED;
        aya->atb = 0;
        pe_mod_log(MOD_ID, "battle: Aya fired the rocket launcher");
        return leaves_for_scene();
    } else {
        pe_toast("Wait for full ATB, then press Square to fire.");
    }
    return 0;
}

/* A kind that finishes her, by the move that took the last of her life */
static int devours(const Foe *f) { return f->gripping && f->habit->grip->devour_frames; }
/* Em10_mv03 case 3: she dies in its hands, and it feeds (Em10_mv08) */
static int feeds(const Foe *f) { return room_zombie(f) && !f->habit->crawls && f->holding && pe_enemy_falls_has(f, 24); }
static int finisher_kind(const Foe *f) {
    return (room_zombie(f) && !f->habit->crawls) || f->habit == pe_enemy_habit_of(0x21) || f->habit == pe_enemy_habit_of(0x23) || f->habit == pe_enemy_habit_of(0x2A) || f->habit == pe_enemy_habit_of(0x2B) ||
           devours(f) || f->habit == pe_enemy_habit_of(0x2E) || f->habit == pe_enemy_habit_of(0x39) || f->habit == pe_enemy_habit_of(0x20) ||
           pe_enemy_boss_kills(f, -1) || (f->kind == 0x36 && g5_can(f, pe_g5_swallow, pe_g5_swallow_stages));
}
static int finishes(const Foe *f, int move) {
    return feeds(f) || devours(f) || f->habit == pe_enemy_habit_of(0x21) || f->habit == pe_enemy_habit_of(0x2E) || f->habit == pe_enemy_habit_of(0x39) ||
           (f->habit == pe_enemy_habit_of(0x2A) && move == 2) || (f->kind != 0x36 && pe_enemy_boss_kills(f, move)) || (f->habit == pe_enemy_habit_of(0x20) && move == PE_RE2_DOG_KILL);
}

static void lift_toward(Foe *f, int target, int step) {
    const int delta = target - f->lift;
    s_ctl->set_lift(s_cur, f->lift + (delta < -step ? -step : delta > step ? step : delta));
}

/* Its think with Aya down: PE_CONTROL_DONE, or -1 while its own rules go on (her fall plays, or it isn't
 * one finishing her; once the game stops the battle's time, that one stands). The game asks the defeat
 * to wait after its own step, so the finish's frame `age` is the one it asked for the frame before. */
static int finish(Foe *f) {
    if (!s_fin.decided) {
        s_fin.decided = 1;
        /* the blow that took the last of her life: known as it landed, else the foe that landed last */
        const int k = s_re.killer >= 0 ? s_re.killer : s_re.last;
        const int move = s_re.killer >= 0 ? s_re.killer_blow : s_re.last_blow;
        if (k >= 0 && k < FOES && s_foe[k].used && finishes(&s_foe[k], move)) {
            s_fin.foe = k, s_fin.crow = s_foe[k].habit == pe_enemy_habit_of(0x21);
            pe_mod_log(MOD_ID, "battle: %s finishes Aya (move %d)", s_foe[k].pack->name, move);
        }
        /* G's last form takes her, whatever brought her down (Em36_mv00_br) */
        for (int i = 0; i < FOES && s_fin.foe < 0; i++)
            if (g5_takes(&s_foe[i])) s_fin.foe = i, pe_mod_log(MOD_ID, "battle: %s takes Aya", s_foe[i].pack->name);
    }
    const int in = s_fin.foe == s_cur ||
                   (s_fin.foe >= 0 && s_fin.crow && f->habit == pe_enemy_habit_of(0x21) && f->per > 0 && s_v->aya_dist * f->per < 1800);
    if (f->habit == pe_enemy_habit_of(0x20) && f->hp > 0) {
        /* the dog's is at once, whenever the game starts the defeat; then it eats on, and the others gather */
        const int killer = s_fin.foe == s_cur;
        if (!killer || !pe_enemy_dog_devours(f)) {
            if (killer) s_fin.over = 1;
            pe_enemy_dog_after(f, killer);
        }
        return PE_CONTROL_DONE;
    }
    if (pe_enemy_ivy_is(f) && s_fin.foe == s_cur && f->hp > 0 && !s_fin.over) {      /* at once too */
        step_flecks(s_cur);
        if (pe_enemy_ivy_devours(f)) return PE_CONTROL_DONE;
        s_fin.over = 1;
    }
    if (s_fin.foe == s_cur && pe_enemy_boss_has(f) && f->hp > 0 && f->kind != 0x36) {   /* and so is a boss's */
        step_flecks(s_cur);
        if (!pe_enemy_boss_goes(f, s_re.frames, 1)) s_fin.over = 1;   /* (it stays in its last until the game ends it) */
        return PE_CONTROL_DONE;
    }
    if (f->kind == 0x36 && in && !s_fin.over && f->shape.on) return step_flecks(s_cur), g5_swallow(f);
    if (!in || s_fin.over) {
        s_ctl->think_after_aya(s_cur, 0);
        return -1;
    }
    if (!s_fin.asked) return -1;
    step_flecks(s_cur);
    if (room_zombie(f)) {
        if (!pe_enemy_gait_feeds(f, s_fin.asked - 1)) s_fin.over = 1;
        return PE_CONTROL_DONE;
    }
    if (devours(f)) {   /* on her head still: down her throat (step_grip) */
        step_grip(f);
        if (f->grip.frame >= f->habit->grip->devour_frames) s_fin.over = 1;
        return PE_CONTROL_DONE;
    }
    f->gripping = 0;
    const PeEnemyPack *p = f->pack;
    const int age = s_fin.asked - 1;
    if (f->kind == 0x2A && pe_enemy_joined_has(f, "mr_x", 0, 13)) {
        if (!pe_enemy_mr_x_finish(f, age)) s_fin.over = 1;
        return PE_CONTROL_DONE;
    }
    if (s_fin.crow && age < 120) {   /* EM21: the flock waits 120 frames before landing near the body */
        lift_toward(f, p->altitude, 12);
        turn_by(f, want_facing(), 0x90);
        if (f->anim != p->role[PE_ANIM_WALK]) play(f, p->role[PE_ANIM_WALK], 1);
        return PE_CONTROL_DONE;
    }
    if (s_fin.crow) lift_toward(f, 0, 30);
    const int land = s_fin.crow ? pack_anim(p, "land") : -1;
    const int landing = land >= 0 && age - 120 < p->anim[land].frames * 30.0 / p->fps;
    const int clip = landing ? land : pack_anim(p, s_fin.crow ? "feed" : "finish");
    if (clip < 0) {   /* nothing to play: the killer's finish is over; another stands */
        if (s_fin.foe == s_cur) s_fin.over = 1;
        else s_ctl->think_after_aya(s_cur, 0);
        return PE_CONTROL_DONE;
    }
    if (f->anim != clip) {
        play(f, clip, s_fin.crow);   /* a crow's land and feed go round; a finish plays once */
        f->finish_last = 0;
        return PE_CONTROL_DONE;
    }
    if (!s_fin.crow && f->finish_last) {   /* its last frame was shown: the defeat goes on */
        s_fin.over = 1;
        return PE_CONTROL_DONE;
    }
    f->finish_last = s_v->clip_done;
    if (!s_fin.crow) {
        step_travel(f);
        double pos[2];
        FieldActor *aya = g_PlayerEntity;
        if (aya && f->habit != pe_enemy_habit_of(0x2E) && f->habit != pe_enemy_habit_of(0x39) &&
            !part_xz(f, f->habit == pe_enemy_habit_of(0x2A) ? 12 : 10, 0, pos)) {
            aya->pos_x = (s32)lround(pos[0] * 65536);   /* she goes where its hand has her */
            aya->pos_z = (s32)lround(pos[1] * 65536);
        }
    }
    return PE_CONTROL_DONE;
}

static int killer_part(int foe, int part, double out[3]) {
    static const double none[3] = {0, 0, 0};
    return s_foe[foe].actor ? s_ctl->bone_point(foe, part, none, out) : -1;
}

/* The game's death scene (pe_re_death_pe1.h), and a finishing move goes on through it: 1 while it is on */
static int death_scene(void) {
    const Foe *f = s_re.foe >= 0 && s_re.foe < FOES && s_foe[s_re.foe].used ? &s_foe[s_re.foe] : NULL;
    if (s_re.state != PE_RE_PLAYER_DIED && s_re.state != PE_RE_PLAYER_DIED_HELD) return 0;
    const PeRePlayerState st = {sizeof st, s_re.state, f ? f->slot : -1, s_re.behind, (unsigned)s_re.frames,
                                s_re.blow, s_re.hits, 0, s_re.presses, 0};
    PeReDeathIn in = {.state = &st, .foe = f ? s_re.foe : -1, .part = killer_part, .room = s_battle.placed, .room_count = s_battle.count};
    if (f) in.foe_facing = f->facing, in.foe_at[0] = f->x, in.foe_at[2] = f->z;
    if (f && f->actor) in.foe_at[1] = f->actor->pos_y / 65536.0;
    const int on = pe_re_death_step(&in);
    if (on && !pe_re_death_stands() && s_fin.foe >= 0 && !s_fin.over) s_fin.asked++;
    return on;
}

static int on_battle_bars(void *ctx, void *user) {
    (void)ctx, (void)user;
    pe_re_death_bars_end();
    return 0;
}

/* The game asks whether the defeat waits: while the death scene or a finish plays */
static int on_player_defeat(void *ctx, void *user) {
    (void)ctx, (void)user;
    if (death_scene()) return 1;
    if (pe_re_death_on()) return 0;                    /* it is over: to the title */
    if (s_fin.foe < 0 || s_fin.over) return 0;
    const Foe *f = &s_foe[s_fin.foe];
    if (!f->used || f->hp <= 0 || s_fin.asked >= 300) {
        s_fin.over = 1;
        return 0;
    }
    s_fin.asked++;
    return 1;
}

/* ---- the controller ---- */

/* RE2's kind from the pack's source in the store ("re2:enemy/em10..." is kind 0x10) */
static int kind_of_source(const char *source) {
    unsigned kind;
    return source && !strncmp(source, "re2:enemy/em", 12) && sscanf(source + 12, "%2x", &kind) == 1 ? (int)kind : -1;
}

/* RE2 units to a field unit: the played room's scale, else the pack's own */
static double units(const PeEnemyPack *pack) {
    const PeRePlayApi *api = re_api();
    const double per = api && api->units_per_pe_unit ? api->units_per_pe_unit() : 0;
    return per > 0 ? per : pack->source_scale > 0 ? 1.0 / pack->source_scale : 0;
}

/* ---- bodies that change shape ---- */

static const PeReShapes *shapes_of(const Foe *f) {
    return pe_re_shapes_of(import_store(), "re2", (unsigned)f->kind);
}

/* The pack is drawn, and its bones measured, by the game as this controller's to fight with; the service hands
 * it over to read, and a changed body is written into it in place (its numbers only; pe_re_shape_pack puts all
 * of it back from the disc's own). */
static void wear_shape(const Foe *f, const PeReShape *shape) {
    const PeReShapes *shapes = shapes_of(f);
    unbend(f);
    static double turn[PE_ENEMY_MAX_BONES][3][3];
    const int turned = shape && shape->level && f == &s_foe[s_cur];
    for (int b = 0; turned && b < f->pack->bones; b++) {   /* how each part stands in the room now */
        static const double origin[3] = {0, 0, 0};
        double from[3], to[3];
        const int ok = !s_ctl->bone_point(s_cur, b, origin, from);
        for (int c = 0; c < 3; c++) {
            double unit[3] = {0, 0, 0};
            unit[c] = 1;
            if (!ok || s_ctl->bone_point(s_cur, b, unit, to)) to[0] = from[0] = to[1] = from[1] = to[2] = from[2] = 0, to[c] = 1;
            for (int r = 0; r < 3; r++) turn[b][r][c] = to[r] - from[r];
        }
    }
    if (shapes && f->pack)
        pe_re_shape_pack_turned((PeEnemyPack *)(uintptr_t)f->pack, shapes, shape, turned ? (const double (*)[3][3])turn : NULL);
}

/* The colours its parts have, once every enemy is in the frame's draw list. A beaten one is let go of before
 * its body has faded, and keeps them: its pack is there until the battle is over. */
static int on_foreground(void *ctx, void *user) {
    const PeHookFieldForeground *frame = ctx;
    (void)user;
    for (int i = 0; frame && pe_in_battle() && i < FOES; i++)
        if ((s_foe[i].used || s_foe[i].g5 == G5_GONE || pe_enemy_ivy_dying(&s_foe[i]) ||
             (s_foe[i].lies && s_foe[i].shape.stained)) && s_foe[i].pack && s_foe[i].shape.on)
            pe_re_tint(frame->ordering, 4096, frame->slot, s_foe[i].pack, shapes_of(&s_foe[i]), &s_foe[i].shape,
                       pe_enemy_ivy_triangles(&s_foe[i], frame->slot));
    return 0;
}

/* An importer guesses a pack's size from how tall its idle pose stands, a few hundredths off the room it is
 * fought in. The room's scale is exact, and what RE2 measures (a reach, a body's box) is in it, so the pack is
 * put in that. Once: its scale then says so. */
static void fit_size(const Foe *f) {
    PeEnemyPack *p = (PeEnemyPack *)(uintptr_t)f->pack;
    const double k = p->source_scale > 0 && f->per > 0 ? 1.0 / (f->per * p->source_scale) : 1;
    if (fabs(k - 1) < 1e-4 || k < 0.5 || k > 2) return;
    for (int i = 0; i < p->bones; i++) {
        PeEnemyBone *b = &p->bone[i];
        b->x = (int16_t)lround(b->x * k), b->y = (int16_t)lround(b->y * k), b->z = (int16_t)lround(b->z * k);
    }
    for (int i = 0; i < p->vertices; i++) {
        PeEnemyVertex *v = &p->vertex[i];
        v->x = (int16_t)lround(v->x * k), v->y = (int16_t)lround(v->y * k), v->z = (int16_t)lround(v->z * k);
    }
    for (int a = 0; a < p->anims; a++)
        for (int i = 0; i < p->anim[a].frames; i++)
            for (int c = 0; c < 3; c++) {
                int16_t *at = &p->anim[a].data[i * (3 + 3 * p->bones) + c];
                *at = (int16_t)lround(*at * k);
                if (p->anim[a].travel) p->anim[a].travel[3 * i + c] = (int16_t)lround(p->anim[a].travel[3 * i + c] * k);
            }
    p->source_scale *= k;
}

/* Its body as the fight begins: G's fourth form upright or on all fours, its last form's mouth */
static void begin_shape(Foe *f) {
    const int licker = f->kind == 0x22 || f->kind == 0x24;
    if (!shapes_of(f)) {   /* nothing to grow it with: its tongue stays in, as when it isn't out */
        if (licker) pe_re_shape_pack_fold((PeEnemyPack *)(uintptr_t)f->pack, 1u << PE_RE2_LICKER_TONGUE);
        return;
    }
    f->shaped_attacks = f->attacks_started;
    if (licker) pe_re2_shape_licker(&f->shape, &f->shaping);
    else if (f->kind == 0x28) pe_re2_shape_adult_g(&f->shape, &f->shaping);
    else if (f->kind == 0x2B) pe_re2_shape_tyrant(&f->shape, &f->shaping);
    else if (f->kind == 0x30) pe_re2_shape_g1(&f->shape, &f->shaping);
    else if (f->kind == 0x31) pe_re2_shape_g2(&f->shape, &f->shaping);
    else if (f->kind == 0x33) pe_re2_shape_g3(&f->shape, &f->shaping);
    else if (f->kind == 0x36) pe_re2_shape_g5(&f->shape, &f->shaping), f->reach_out = 2200;
    else if (f->habit == pe_enemy_habit_g4_upright()) pe_re2_shape_g4_upright(&f->shape, &f->shaping);
    else if (f->kind == 0x34) pe_re2_shape_g4_beast(&f->shape, &f->shaping);
    else return;
    if (f->kind == 0x34) pe_re2_shape_g4_neck_from(&f->shape, &f->shaping, pe_re_stage_actor_shape(f->slot));
    wear_shape(f, &f->shape);
}

/* Its move made a sound in the frames it played since the last: a frame the clip marks with one */
static int move_sounded(const Foe *f) {
    const PeEnemyPack *p = f->pack;
    if (!p || f->anim < 0 || f->anim >= p->anims || !p->anim[f->anim].event || p->anim[f->anim].frames <= 0) return 0;
    const int n = p->anim[f->anim].frames, to = (int)f->frame, from = (int)f->prev_frame;
    if (to == from) return 0;
    for (int i = from + 1, k = 0; k < n; i++, k++) {
        const int at = ((i % n) + n) % n;
        if (p->anim[f->anim].event[at] & PE_ENEMY_EVENT_SOUND) return 1;
        if (at == ((to % n) + n) % n) break;
    }
    return 0;
}

static unsigned shape_rnd(void *ctx) { (void)ctx; return (unsigned)(rnd() * 256); }

/* A frame of what moves by itself: the fourth form's jaws, the last form's mouth */
static void step_shape(Foe *f) {
    static const PeReShapeHost h = {NULL, shape_rnd, NULL, NULL};
    if (!f->shape.on) return;
    if (f->kind == 0x36) {   /* its mouth, then its eyes (Em36_core_me_mv, its Move_cnt) */
        const PeReShapeHost g5 = {f, shape_rnd, g5_burst, g5_cry};
        const int was = f->bite;
        if (f->mouth_rest) f->mouth_rest--;
        f->shaping.facing = (int16_t)f->facing;
        f->bite = pe_re2_shape_g5_step(&f->shape, &f->shaping, &g5, mouth_from_aya(f) < 3000);
        pe_re2_shape_g5_eyes(&f->shape, &f->shaping, &g5, (unsigned)f->frames);
        if (was != PE_RE2_G5_SWAYS && f->bite == PE_RE2_G5_SWAYS) f->mouth_rest = 5;
    } else if (f->kind == 0x28) {                       /* its breath, and its eye as its move makes a sound */
        pe_re2_shape_adult_g_step(&f->shape, &f->shaping, &h, shapes_of(f), move_sounded(f));
    } else if (f->kind == 0x30) {                       /* its eye opens wide when hit, flutters dying */
        if (f->hp <= 0) pe_re2_shape_g2_dies(&f->shaping);
        else if (s_v->hurt) pe_re2_shape_g2_hurt(&f->shaping);
        pe_re2_shape_g1_step(&f->shape, &f->shaping, &h);
    } else if (f->kind == 0x31) {                       /* its roar fills it out; its eye blinks when hit */
        if (f->hp <= 0 && f->shaping.mode == 2 && s_v->clip_done) pe_re2_shape_g2_dead(&f->shaping);
        else if (f->hp <= 0 && f->shaping.mode != 2) pe_re2_shape_g2_dies(&f->shaping);
        else if (s_v->hurt) pe_re2_shape_g2_hurt(&f->shaping);
        if (f->move == 14 && f->anim >= 0) pe_re2_shape_g2_roar(&f->shape, &f->shaping, shapes_of(f), (int)f->frame);
        pe_re2_shape_g2_step(&f->shape, &f->shaping, &h);
    } else if (f->kind == 0x33) {                       /* its heart beats; its eye looks at Aya, blinks when hit */
        const int holds = (s_re.state == PE_RE_PLAYER_HELD || s_re.state == PE_RE_PLAYER_DIED_HELD) &&
                          s_re.foe == (int)(f - s_foe);
        if (s_v->hurt && f->hp > 0) pe_re2_shape_g3_hurt(&f->shaping);
        pe_re2_shape_g3_twitch(&f->shaping, holds);
        pe_re2_shape_g3_step(&f->shape, &f->shaping, &h, f->state != ST_ENTER, s_v->aya_bearing);
    } else if (f->kind == 0x2B) {                       /* its heart beats while it lives */
        if (f->hp <= 0) return;
        pe_re2_shape_tyrant_step(&f->shape, &f->shaping);
    } else if (f->kind == 0x22 || f->kind == 0x24) {   /* the tongue lashes out as its tongue attack starts */
        if (f->attacks_started != f->shaped_attacks && f->state == ST_ATTACK && f->move == 7)
            pe_re2_shape_licker_tongue(&f->shaping);
        f->shaped_attacks = f->attacks_started;
        if (!pe_re2_shape_licker_step(&f->shape, &f->shaping)) return;
    } else if (f->kind == 0x34) {                       /* its jaws, and its three eyes looking about */
        if (f->shaping.mouth) pe_re2_shape_g4_mouth(&f->shape, &f->shaping, &h);
        pe_re2_shape_g4_eyes(&f->shape, &f->shaping, &h, f->anim >= 0 ? (int)f->frame : 0, (f->hp <= 0 && s_v->clip_done) || f->shaping.swell.over);
    } else if (f->shaping.mouth) pe_re2_shape_g4_mouth(&f->shape, &f->shaping, &h);
    else return;
    wear_shape(f, &f->shape);
}

static int claim(void *user, int foe, const PeEnemyPack *pack) {
    (void)user;
    const int kind = kind_of_source(pack->source);
    if (foe < 0 || foe >= FOES || !pe_habit_of(kind) || units(pack) <= 0) return 0;
    Foe *f = &s_foe[foe];
    pe_re_pack_bent_free(s_bent[foe], NULL), s_bent[foe] = NULL;   /* (the pack it was for may be gone) */
    memset(f, 0, sizeof *f);
    f->used = 1, f->pack = pack, f->kind = kind, f->habit = pe_habit_of(kind), f->per = units(pack);
    f->anim = -1, f->move = -1, f->travel_at = -1, f->slot = -1, f->parent = -1, f->seat_at = -1;
    f->way_count = foe & 7;                                    /* (they don't all look in one frame) */
    f->mount = pe_re_mount_of("re2", (unsigned)kind);
    pe_enemy_damage_init(&f->dmg);
    pe_enemy_limbs_begin(f);
    pe_re2_burn_begin(&f->burn);
    f->dmg_prof = pe_re2_damage_profile(kind);
    fit_size(f);
    if (f->habit == pe_enemy_habit_of(0x37)) pe_g_arm_begin(&f->limb, 0), arm_skin_on(pack);
    seat_clips(f);
    wear_shape(f, NULL);                                       /* as built, whatever a fight before left */
    s_drawn[foe].falls = 1;                                    /* (a death is its pack's clip until told otherwise) */
    s_bent[foe] = pe_re_pack_bent_new(import_store(), "re2", (unsigned)kind, pack, pe_re_bend_of("re2", (unsigned)kind));
    if (s_bent[foe]) pe_mod_log(MOD_ID, "battle: %s bends %u points of its skin", pack->name, pe_re_pack_bent_count(s_bent[foe]));
    for (int i = 0; i < pack->vertices; i++)
        if (-pack->vertex[i].y > f->height) f->height = -pack->vertex[i].y;   /* floor y 0, -y up */
    memset(s_fleck[foe], 0, sizeof s_fleck[foe]);
    if (!s_re.active) {
        memset(&s_re, 0, sizeof s_re);
        s_re.active = 1, s_re.foe = s_re.blow = s_re.strike = s_re.killer = s_re.last = s_re.freed = -1;
        s_let_go_by = -1, s_fired_at = ~0u;
    }
    pe_mod_log(MOD_ID, "battle: %s fights as RE2's %s", pack->name, f->habit->name);
    return 1;
}

static void release(void *user, int foe) {
    (void)user;
    if (foe < 0 || foe >= FOES || !s_foe[foe].used) return;
    if ((s_foe[foe].kind == 0x25 || s_foe[foe].kind == 0x28) && !s_foe[foe].death_born) {
        const EnemyCombatant *core = s_foe[foe].actor ? (const EnemyCombatant *)s_foe[foe].actor->state : NULL;
        if (core && core->hpAlive <= 0) spawn_death_young(&s_foe[foe]);
    }
    if (s_foe[foe].slot >= 0) pe_re_stage_battle_parts_off((unsigned)s_foe[foe].slot);
    unbend(&s_foe[foe]);
    if (s_drawn[foe].falls)
        pe_re_pack_bent_free(s_bent[foe], (PeEnemyPack *)(uintptr_t)s_foe[foe].pack), s_bent[foe] = NULL;   /* a death the importer plays: unbent */
    s_foe[foe].used = 0, s_foe[foe].gone = s_foe[foe].lies = 1;
    int left = 0;
    for (int i = 0; i < FOES; i++) left += s_foe[i].used && s_foe[i].pack == pe_enemy_g5_arm_skin_pack();
    if (!left) arm_skin_off();             /* the pack as built, for whatever has it next */
}

enum { PE_SPIDER_SWIMS_UNDER = 10 };
/* A small spider swims: it goes along the top of the room's water, sunk in it by a little (EM26.C: Pos_y = Water + 10) */
static void step_swim(Foe *f) {
    if (f->kind != 0x26 || f->state == ST_LEAP) return;
    const PeRePlayApi *api = re_api();
    const int deep = RE_API_HAS(api, battle_water) ? api->battle_water(f->x, f->z) : 0;
    const int swam = f->swims;
    f->swims = deep > PE_SPIDER_SWIMS_UNDER ? deep - PE_SPIDER_SWIMS_UNDER : 0;
    if (f->swims || swam) s_ctl->set_lift(s_cur, (int)lround(f->swims / f->per));
    if (f->swims && !swam) pe_mod_log(MOD_ID, "battle: %s swims (water %d deep)", f->pack->name, deep);
}

/* A small spider on its way down from the giant one (Em26_Mv_fall), onto the floor or the water. 1 while it is */
static int young_falls(Foe *f) {
    if (!f->falls.on) return 0;
    const PeRePlayApi *api = re_api();
    const int deep = RE_API_HAS(api, battle_water) ? api->battle_water(f->x, f->z) : 0, walk = f->pack->role[PE_ANIM_WALK];
    if (walk >= 0) play(f, walk, 1);
    f->state = ST_WALK;
    if (pe_re2_young_falls(&f->falls.at, deep > PE_SPIDER_SWIMS_UNDER ? deep - PE_SPIDER_SWIMS_UNDER : 0)) f->falls.on = 0;
    s_ctl->set_lift(s_cur, (int)lround(f->falls.at.up / f->per));
    step_along(f, PE_RE2_YOUNG_AHEAD / f->per);
    return 1;
}

/* A frame of G's arm: its own rules (pe_enemy_arm_re2.h), on RE2's own moves. One on its own, on PE's Fights
 * page, which RE2 hasn't, waves about and sweeps when Aya is as near as its tip goes. */
/* Rate-limited enemy battle cries: pain on hurt, warning on approach/entry, and walk cues. */
static void step_enemy_cries(Foe *f, const PeEnemyFoeView *v) {
    const PeRePlayApi *api = re_api();
    const PeEnemyPack *pack = f->pack;
    /* Enemies with pitched ENEMSE banks cry through api->battle_sound; pack->sound is unpitched 44.1 kHz PCM. */
    if (!pack || !pack->sounds || (RE_API_HAS(api, battle_sound) && f->kind >= 0x10 && f->kind <= 0x3B)) return;
    if (f->cry_cd > 0) f->cry_cd--;
    if (f->step_sound_cd > 0) f->step_sound_cd--;
    if (v->hurt && !f->cry_cd) {
        const int s = pack->hurt_sound >= 0 ? pack->hurt_sound : pack->attack_sound;
        if (s >= 0 && s < pack->sounds && pack->sound[s].pcm) s_ctl->sound(s_cur, s), f->cry_cd = 18;
    } else if (f->frames == 1 && pack->attack_sound >= 0 && pack->attack_sound < pack->sounds &&
               pack->sound[pack->attack_sound].pcm) {
        s_ctl->sound(s_cur, pack->attack_sound);
        f->cry_cd = 30;
    } else if (f->state == ST_WALK && !f->step_sound_cd && !pe_enemy_gait_has(f) && pack->attack_sound >= 0 &&
               pack->attack_sound < pack->sounds && pack->sound[pack->attack_sound].pcm) {
        s_ctl->sound(s_cur, pack->attack_sound);
        f->step_sound_cd = 55;
    }
}

/* Em10_mv04: it crawls at her on its move 5, turning 0x18 on the frames it pulls itself along by more than 20, and
 * again every 7 to 14 of them */
static void step_crawl(Foe *f, int way) {
    const int to = (f->facing + way) & 0xFFF;
    char asset[PE_IMP_ID_MAX], moves[PE_IMP_ID_MAX], why[120];
    const int crawl = pack_anim(f->pack, "crawl");
    if (s_v->aya_hp <= 0 || crawl < 0 || pe_imp_enemy_kind_asset("re2", (unsigned)f->kind, asset, sizeof asset) ||
        snprintf(moves, sizeof moves, "%s/sub0", asset) >= (int)sizeof moves) { idle(f); return; }
    const PeImpAnimation *a = pe_re_clips(import_store(), moves, why, sizeof why);
    f->state = ST_WALK;
    if (f->anim != crawl) { play(f, crawl, 1); return; }
    const int k = (int)f->frame, was = f->travel_at;
    if (!a || a->moves <= 5 || !a->move[5].speed || k >= (int)a->move[5].frames || k == was) return;
    const int16_t *at = a->move[5].speed;
    const double step = k > was && was >= 0 ? hypot(at[3 * k] - at[3 * was], at[3 * k + 2] - at[3 * was + 2]) : hypot(at[3 * k], at[3 * k + 2]);
    f->travel_at = k;
    if (step > 20) {
        turn_by(f, to, 0x18);
        if (f->crawl_turn-- <= 0) turn_by(f, to, 0x18), f->crawl_turn = (host_rnd(NULL) & 7) + 7;
    }
    if (s_v->aya_dist * f->per > k_aya_body.w + body_for(f)->box[0].w) step_along(f, step / f->per);
}

static int step(void *user, int foe, const PeEnemyFoeView *v) {
    (void)user;
    if (foe < 0 || foe >= FOES || !s_foe[foe].used) return PE_CONTROL_OWN;
    Foe *f = &s_foe[foe];
    s_cur = foe, s_v = v;
    unbend(f);
    /* a room enemy RE-Play's own battle placed: its kind is the room's */
    if (!f->frames && v->slot >= 0) {
        const PeRePlayApi *api = re_api();
        const int kind = api && api->battle_foe_kind ? api->battle_foe_kind((uint8_t)v->slot) : -1;
        if (pe_habit_of(kind)) f->kind = kind, f->habit = pe_habit_of(kind);
        f->dmg_prof = pe_re2_damage_profile(f->kind);
        const PeReEnemyPlacement *e = kind == 0x34 ? placed_at(v->slot) : NULL;
        if (e && !(e->behaviour & 0x3f)) f->habit = pe_enemy_habit_g4_upright();
        if (kind >= 0x10 && kind <= 0x1F && (e = placed_at(v->slot)) && (e->behaviour & 1) && pack_anim(f->pack, "crawl_hold") >= 0) {
            f->habit = pe_enemy_habit_on_floor(kind);
            s_ctl->set_death(foe, pack_anim(f->pack, "crawl_die"));
        }
        wounds_back(f, v->slot);
    }
    f->frames++;
    f->prev_frame = f->frame;
    f->pack = v->pack, f->anim = v->anim, f->frame = v->frame, f->facing = v->facing;
    f->x = v->x, f->z = v->z, f->slot = v->slot, f->lift = v->lift, f->hp = v->hp;
    f->actor = actor_at(v->x, v->z);   /* the view's place is its actor's */
    drop_missed_blow(f);
    f->radius = v->pack->radius;
    if (v->aya_hp > 0 && finisher_kind(f)) s_ctl->think_after_aya(s_cur, 1);   /* it may finish her */
    if (f->frames == 1) {
        pe_enemy_limbs_ready(f);
        tune_life(f);
        wounds_on(f);
        begin_shape(f);
        pe_enemy_climb_begin(f);
        pe_enemy_crow_begin(f);
        pe_enemy_cling_begin(f);
        pe_enemy_g4_ledge_begin(f);
        pe_enemy_licker_begin(f);
        pe_enemy_mr_x_begin(f);
        pe_enemy_flinch_begin(f), pe_enemy_flower_begin(f), pe_enemy_gait_begin(f), pe_enemy_ivy_begin(f), pe_enemy_hits_begin(f);
        double at;
        if (f->kind == 0x36 && f->shape.on && v->slot >= 0 && in_room(f, &at)) {
            f->facing = LANE_FACING, s_ctl->face(s_cur, f->facing);
            if (g5_can(f, pe_g5_entrance, pe_g5_entrance_stages)) {   /* mv02: its mouth's weights from 0 */
                double sx, sz;   /* where mv02 starts it: up the tunnel, out of sight */
                memset(f->shape.weight[2], 0, sizeof f->shape.weight[2]), pe_re_shape_move(&f->shape, 2);
                if (!pe_re_stage_battle_point(0, G5_START_X, G5_START_Z, &sx, &sz)) go(sx - f->x, sz - f->z);
                g5_begin(f, G5_ENTERS);
            } else f->lane = LANE_ARRIVES;
        }
        if (f->habit == pe_enemy_habit_of(0x23) && s_battle.canister) pe_toast("The Alligator has the canister. Shoot it.");
        if (start_clip(f)) return PE_CONTROL_DONE;
    }
    if (f->partner_shot) f->partner_shot--;
    if (pe_enemy_young_step(f)) { step_dying(f); return PE_CONTROL_DONE; }
    if (f->newborn) f->newborn--;
    if (f->frames > 1 && v->aya_hp > 0) {
        int column = 0;
        const int hit = pe_enemy_partner_meets(f, v, pe_enemy_dying(f) || pe_enemy_flinch_safe(f), f->habit->crawls || f->dmg.crawling,
                                               still_safe(foe), &column);
        if (hit > 0) partner_hits(f, hit, column);
        Combatant *aya = g_PlayerEntity ? (Combatant *)g_PlayerEntity->state : NULL;
        if (aya && aya->curHP && pe_enemy_partner_lost()) {   /* SPL_AUTO.C Spl_die00 sets SYS_GAME_OVER */
            pe_mod_log(MOD_ID, "battle: the partner is dead: it is lost");
            aya->curHP = 0;
        }
    }
    step_dying(f);
    pe_enemy_hits_step(f);
    if (pe_enemy_halves_step(f) || pe_enemy_death_step(f) || pe_enemy_ivy_dies(f)) return PE_CONTROL_DONE;
    if (v->aya_hp <= 0) {
        const int r = finish(f);
        if (r >= 0) return r;
    }
    /* EM26.C Em26_Mv_walk: Aya crushes a small spider by walking over it on the ground (not one that swims). */
    if (f->habit == pe_enemy_habit_of(0x26) && f->hp > 0 && f->lift == 0 && !f->swims && f->frames >= 2 && v->aya_hp > 0 &&
        v->aya_dist * f->per <= PE_RE2_PLAYER_WIDTH + 200) {
        pe_mod_log(MOD_ID, "battle: Aya crushed %s", f->pack->name);
        if (!blood(f)) bleed(f, f->habit->bleed);
        s_ctl->defeat(s_cur);
        return PE_CONTROL_DONE;
    }
    /* EM23.C Player_stumble_ck: within 5200 of the Alligator's middle it crushes Aya; its body reaches further, and a
     * touch of that only has it bite (Em23_Bite). */
    double middle[2];
    if (f->habit == pe_enemy_habit_of(0x23) && s_re.state == PE_RE_PLAYER_FREE && !part_xz(f, 0, 0, middle) &&
        hypot(v->aya_x - middle[0], v->aya_z - middle[1]) * f->per < PE_ALLIGATOR_CRUSHES && f->hp > 0 && f->frames > 15 && v->aya_hp > 0 && !s_battle.detonated) {
        land(f, PE_BLOW_KILLS, 0, 1);
        return PE_CONTROL_DONE;
    }
    step_shape(f);
    step_walled(f);
    if (f->lane) lane_bite(f);
    if (step_launcher(f)) return PE_CONTROL_DONE;
    place_riders(f);
    const int riding = ride(f);
    if (riding < 0) return PE_CONTROL_DONE;   /* it left with its parent */
    step_flecks(foe);
    const int dying = f->g5 == G5_DIES || f->g5 == G5_GONE;   /* its death is all it does: no burning, jerking or cries */
    if (f->dmg_prof && !dying) {
        int jitter = 0;
        const int active_elem = pe_enemy_damage_tick(f->dmg_prof, &f->dmg, &jitter);
        if (steps_burning(f)) return PE_CONTROL_DONE;
        if (f->dmg.grounded && f->lift > 0) s_ctl->set_lift(s_cur, 0);
        if (active_elem == PE_ELEM_SPARK && jitter != 0) {
            const double ang = f->facing * 2 * PE_PI / 4096.0;
            go(cos(ang) * jitter / f->per, -sin(ang) * jitter / f->per);
            return PE_CONTROL_DONE;
        }
    }
    if (!dying && !pe_enemy_beast_is(f) && !pe_enemy_ivy_is(f)) step_enemy_cries(f, v);   /* those cry by their own rules */
    if (v->hurt) {
        pe_enemy_turns_to(f->partner_shot > 0);            /* thrown away from who shot it */
        const unsigned own = pe_enemy_hits_hurt(f);
        if (!pe_enemy_ivy_is(f) && f->kind != 0x22 && f->kind != 0x24 && !(own & PE_RE2_HIT_BLOOD) && !blood(f)) bleed(f, f->habit->bleed);   /* (theirs by the weapon) */
        if (!pe_enemy_ivy_is(f) && !(own & PE_RE2_HIT_ELEMENT)) pe_enemy_elemental_hit(f);
        pe_enemy_turns_to(0);
        pe_enemy_mr_x_effect(f);
        pe_enemy_ivy_hurt(f);
    }
    if (f->habit == pe_enemy_habit_of(0x37)) { step_arm(f); return PE_CONTROL_DONE; }
    if (g5_step(f) || pe_enemy_g_adult_react(f)) return PE_CONTROL_DONE;
    for (int i = 0; i < 4; i++) if (f->wait[i] > 0) f->wait[i]--;
    pe_enemy_g23_frame(f);
    f->tally++;
    if (f->leap_rest > 0 && f->state != ST_LEAP) f->leap_rest--;
    step_flinch_count(f);

    if (f->grip.rest > 0) f->grip.rest--;
    if (f->gripping) { step_grip(f); pe_enemy_crow_grips(f); return PE_CONTROL_DONE; }
    step_knocked(f);
    if (!f->felled && !f->lost && !pe_enemy_climb_aloft(f) && !pe_enemy_moth_away(f) && takes_her(f)) return PE_CONTROL_DONE;
    if (f->holding) { step_hold(f), pe_enemy_ivy_holds(f); return PE_CONTROL_DONE; }
    if (f->state == ST_SPENT) { step_spent(f); return PE_CONTROL_DONE; }
    if (f->settling) {   /* back up, or down, to where it flies: RE2's 60 a frame */
        lift_toward(f, f->pack->altitude, (int)ceil(60 / f->per));
        f->settling = abs(f->lift - f->pack->altitude) > (int)ceil(60 / f->per);
    }
    /* (Etc_flg: a hit as it lunges or backs off isn't counted) */
    const int own_way = pe_enemy_climb_aloft(f) || pe_enemy_crow_flies(f) || pe_enemy_moth_away(f) || pe_enemy_ivy_is(f);
    int sways = 0;
    if (pe_enemy_flinch_step(f, f->state != ST_ATTACK && f->state != ST_ENTER, walk_pace(f), &sways)) return PE_CONTROL_DONE;
    if (f->felled && f->kind != 0x20) return PE_CONTROL_DONE;      /* stopped where it is */
    if (f->lost > 0) {
        if (!--f->lost) pe_mod_log(MOD_ID, "battle: %s finds her again", f->pack->name);
        if (!v->hurt) {
            if (f->state != ST_IDLE) idle(f);
            return PE_CONTROL_DONE;
        }
        f->lost = 0;                                       /* (what hurts it tells it where she is) */
    }
    if (pe_enemy_flower_step(f, f->state == ST_IDLE || f->state == ST_WALK)) return PE_CONTROL_DONE;
    if (pe_enemy_licker_hit(f, v->hurt)) return PE_CONTROL_DONE;
    if (pe_enemy_mr_x_step(f, v->hurt)) return PE_CONTROL_DONE;
    if (v->hurt && f->kind != 0x22 && f->kind != 0x24 && f->kind != 0x2A && !sways && !own_way && (!f->lane || f->lane == LANE_RESTS || f->lane == LANE_ARRIVES)) {
        f->tally = 0;   /* (the Super Tyrant's Escape_cnt starts again when it's hit) */
        if (f->pack->stagger && f->pack->role[PE_ANIM_HURT] >= 0) {
            const int c = f->habit->crawls ? pack_anim(f->pack, "crawl_hurt") : flinch(f);
            /* (one that flinches by odds does so from any of its moves but those it names: RE2's damage routine takes over) */
            const int breaks_off = f->habit->flinch == PE_FLINCH_ODDS || pe_enemy_g23_breaks_off(f);
            if (c >= 0 && (f->state != ST_ATTACK || breaks_off) && f->state != ST_STILL && f->state != ST_LEAP && f->state != ST_ABOUT) {
                f->state = ST_STAGGER;
                restart(f, c, 0);
                pe_enemy_g23_flinched(f, c), pe_enemy_hits_flinched(f);
                if (f->habit->crawls) s_ctl->set_frame(s_cur, (int)(rnd() * 8));   /* Em10_dm06 */
                return PE_CONTROL_DONE;
            }
        }
    }
    pe_enemy_turns_to(pe_enemy_partner_wanted(s_cur));     /* (the EM files' Get_target_pl) */
    v = s_v;
    if (!own_way) switch (f->state) {
    case ST_STAGGER:
        if (pe_enemy_g23_stagger(f)) return PE_CONTROL_DONE;
        if (f->state == ST_STAGGER && !v->clip_done) { step_travel(f); return PE_CONTROL_DONE; }
        idle(f);
        if (f->lane) f->lane = LANE_ARRIVES;
        break;
    case ST_LEAP: if (!pe_enemy_g23_leap(f)) step_leap(f); return PE_CONTROL_DONE;
    case ST_ENTER:
        if (f->enter_frames ? !v->hurt && --f->enter_frames > 0 : !v->clip_done) return PE_CONTROL_DONE;
        f->enter_frames = 0;
        idle(f);
        break;
    case ST_SUMMON: step_summon(f); return PE_CONTROL_DONE;
    case ST_STILL: if (step_still(f)) return PE_CONTROL_DONE; break;
    case ST_ATTACK:
        if (pe_enemy_boss_bites(f) && s_re.state == PE_RE_PLAYER_STRUCK) {   /* it has her in its mouth */
            if (pe_enemy_boss_goes(f, s_re.frames, 1)) return PE_CONTROL_DONE;
            idle(f);
            break;
        }
        step_travel(f);
        if (step_attack(f)) return PE_CONTROL_DONE;
        break;
    }
    /* RE-Play's room enemies keep its gap between one attack starting and the next */
    const PeRePlayApi *api = re_api();
    s_pace.gap = v->slot >= 0 && api && api->struct_size >= offsetof(PeRePlayApi, battle_attack_gap) + sizeof api->battle_attack_gap &&
                 api->battle_attack_gap ? api->battle_attack_gap() : 0;
    const unsigned now = (unsigned)g_BattleFrameCounter;
    const int busy = grab_busy(f);
    if (busy) pe_attack_started(&s_pace, now);   /* the others' gap runs from when she's let go, not from the grab */
    const int may = v->ready && !busy && pe_attack_ready(&s_pace, now);
    pe_enemy_climb_spat(f, (s_at_aya ? s_at_aya : s_v)->aya_hp > 0 && !busy);   /* (no spit hits the partner) */
    pe_enemy_ivy_spat(f, (s_at_aya ? s_at_aya : s_v)->aya_hp > 0 && !busy);
    int began = 0;
    if ((may && pe_enemy_climb_starts(f)) || pe_enemy_climb_aloft(f)) {
        pe_enemy_climb_step(f, may, &began);
        if (began) pe_attack_started(&s_pace, now);
        return PE_CONTROL_DONE;
    }
    if (pe_enemy_crow_flies(f)) {
        if (pe_enemy_crow_step(f, may)) pe_attack_started(&s_pace, now);
        return PE_CONTROL_DONE;
    }
    if (pe_enemy_moth_goes(f)) return PE_CONTROL_DONE;
    if (young_falls(f)) return PE_CONTROL_DONE;
    /* EM26.C Em26_Mv_swim; EM10.C Em10_Move, Em10_mv09, Em10_mv0f, Em10_mv11; EM2A.C Em2a_Move; EM36.C Em36_Move. */
    step_swim(f);
    int started = 0;
    if (v->aya_hp > 0 && pe_enemy_g23_step(f, may, &started)) {
        if (started) pe_attack_started(&s_pace, now);
        return PE_CONTROL_DONE;
    }
    const int adult = f->habit == pe_enemy_habit_of(0x28) && v->aya_hp > 0, back = adult ? g_adult_back_off(f, may) : 0;
    if (back == 2) pe_attack_started(&s_pace, now);
    if (back) return PE_CONTROL_DONE;
    if (f->lane) { step_lane(f, may); return PE_CONTROL_DONE; }
    if (pe_enemy_beast_is(f)) {
        if (pe_enemy_beast_step(f, may)) pe_attack_started(&s_pace, now);
        return PE_CONTROL_DONE;
    }
    const int past = f->habit == pe_enemy_habit_of(0x21) && v->aya_hp > 0 && v->aya_dist * f->per <= f->habit->grip_least;   /* it flies on over her */
    int straight = 1;
    const int way = riding ? s_v->aya_bearing : way_to_aya(f, &straight);
    if (pe_enemy_ivy_is(f)) {
        if (pe_enemy_ivy_step(f, way, may)) pe_attack_started(&s_pace, now);
        return PE_CONTROL_DONE;
    }
    if (!riding && v->aya_hp > 0 && !f->dmg.retreating && pe_enemy_gait_has(f)) {
        if (may && pe_enemy_gait_grabs(f) ? choose_attack(f) || pe_enemy_gait_step(f, way, may) : pe_enemy_gait_step(f, way, may))
            pe_attack_started(&s_pace, now);
        return PE_CONTROL_DONE;
    }
    if (!riding && f->kind == 0x27 && pe_enemy_find_anim(f->pack, "young_walk") >= 0) {
        if (pe_enemy_young_walk(f, way, may)) pe_attack_started(&s_pace, now);
        return PE_CONTROL_DONE;
    }
    if (!riding && f->kind == 0x2A) {
        if (may && choose_attack(f)) {
            pe_attack_started(&s_pace, now);
            return PE_CONTROL_DONE;
        }
        if (pe_enemy_mr_x_walk(f, way)) return PE_CONTROL_DONE;
    }
    if (!riding && f->kind == 0x30) {
        if (may && !f->memo && choose_attack(f)) {
            pe_attack_started(&s_pace, now);
            return PE_CONTROL_DONE;
        }
        if (pe_enemy_g1_step(f, way, 0)) return PE_CONTROL_DONE;
    }
    if (!riding && f->kind == 0x34) {
        const int ledges = pe_enemy_g4_ledges(f, may);
        if (ledges == 2) pe_attack_started(&s_pace, now);
        if (ledges) return PE_CONTROL_DONE;
        if (may && !f->memo && choose_attack(f)) {
            pe_attack_started(&s_pace, now);
            return PE_CONTROL_DONE;
        }
        if (pe_enemy_g4_step(f, way, 0)) return PE_CONTROL_DONE;
    }
    if (!riding && !adult && !past && !f->habit->crawls) turn_by(f, f->facing + way, TURN_STEP);   /* a rider turns as its seat does */
    if (summon_starts(f)) { step_summon(f); return PE_CONTROL_DONE; }
    if (may && choose_attack(f)) {
        pe_attack_started(&s_pace, now);
        return PE_CONTROL_DONE;
    }
    if (adult) g_adult_walk(f, way);
    else if (past) step_along(f, f->pack->speed);
    else if (f->habit->crawls) step_crawl(f, way);
    else if (f->habit == pe_enemy_habit_of(0x23)) {   /* EM23.C Em23_Move, Em23_walk, Em23_Damage (7), Em23_turn (2, 3), slow walk (0) */
        if (v->hurt && pack_anim(f->pack, "damage") >= 0) {
            f->state = ST_STAGGER;
            restart(f, pack_anim(f->pack, "damage"), 0);
        } else if (abs(way) > 0x200 && pack_anim(f->pack, way > 0 ? "turn_r" : "turn_l") >= 0) {
            f->state = ST_WALK;
            play(f, pack_anim(f->pack, way > 0 ? "turn_r" : "turn_l"), 1);
            turn_by(f, f->facing + way, TURN_STEP);
        } else if (f->wait[0]) {   /* after a bite it only walks */
            const int slow = pack_anim(f->pack, "slow");
            f->state = ST_IDLE;
            play(f, slow >= 0 ? slow : f->pack->role[PE_ANIM_WALK], 1);
            if (slow >= 0) pe_enemy_goes_by(f, PE_ALLIGATOR_WALKS, (int)f->frame);
        } else if (!riding) walk(f, way, straight);
    } else if (f->kind == 0x29 && v->aya_hp > 0 && v->aya_dist * f->per < 2400 && pack_anim(f->pack, "fly") >= 0) {
        /* EM29.C Em29_Move, Em29_fly: roach takes off and dives toward Aya. */
        f->state = ST_WALK;
        play(f, pack_anim(f->pack, "fly"), 1);
        step_along(f, f->pack->speed * 1.4);
    } else if (f->kind == 0x3A && (f->dmg.grounded || (f->dmg.limbs & PE_LIMB_WINGS)) && pe_enemy_off_clip(f) >= 0) {
        /* EM3A.C Em3a_Move_walk / Em3a_Move_walk3: grounded moth crawls on move 2 at 50 RE2 units/frame. */
        f->state = ST_WALK;
        pe_enemy_off_shows(f, 2, (int)f->frames % (pe_enemy_off_frames(f, 2) > 0 ? pe_enemy_off_frames(f, 2) : 20));
        turn_by(f, f->facing + way, 16);
        step_along(f, 50.0 / f->per);
    } else if (!riding) walk(f, way, straight);
    return PE_CONTROL_DONE;
}

/* Where the foe thinking now has its bodies, its move counted in */
static void place_bodies(Foe *f, const PeBody *b) {
    const double ang = f->facing * 2 * PE_PI / 4096.0;
    PeGArmJoint j[PE_G_ARM_JOINTS];
    if (f->habit == pe_enemy_habit_of(0x37)) {                            /* as RE2 poses it, not as its pack stands */
        double at[3];
        pe_g_arm_joints(&f->limb, j);
        from_room(f, f->limb.pos, at);
        for (int i = 0; i < BODIES && b->box[i].w; i++) {
            const int part = b->box[i].part, next = part + (b->box[i].at == BODY_MID_PART);
            double rel[3];
            for (int k = 0; k < 3; k++) rel[k] = (j[part].t[k] + j[next].t[k]) / 2;
            arm_out(f, rel, f->box[i]);
            for (int k = 0; k < 3; k++) f->box[i][k] += at[k];
            f->box[i][1] += b->box[i].y / f->per;
        }
        return;
    }
    for (int i = 0; i < BODIES && b->box[i].w; i++) {
        const PeBodyBox *c = &b->box[i];
        const int along = c->at == BODY_ALONG_PART, mid = c->at == BODY_MID_PART;
        const double local[3] = {along ? c->x / f->per : 0, 0, 0}, out = along ? 0 : c->x / f->per;
        double at[3] = {s_v->x, 0, s_v->z}, p[3], q[3];
        double y = -f->lift;
        if (c->at != BODY_AT_FEET && !s_ctl->bone_point(s_cur, c->part, local, p) &&
            (!mid || !s_ctl->bone_point(s_cur, c->part + 1, local, q))) {
            for (int k = 0; mid && k < 3; k++) p[k] = (p[k] + q[k]) / 2;
            at[0] = p[0], at[2] = p[2];
            if (c->at != BODY_AT_PART_XZ && f->actor) y = p[1] - f->actor->pos_y / 65536.0;
        }
        f->box[i][0] = at[0] + f->go_x + sin(ang) * out;
        f->box[i][1] = y + c->y / f->per;
        f->box[i][2] = at[2] + f->go_z + cos(ang) * out;
    }
}

/* Oba_ck_hit: how far body 2 is put out of body 1, straight away from its centre */
static int body_push(const double a[3], double wa, double ha, const double b[3], double wb, double hb, double push[2]) {
    const double x = b[0] - a[0], z = b[2] - a[2], d = sqrt(x * x + z * z), in = wa + wb - d;
    if (in <= 0 || fabs(b[1] - a[1]) >= ha + hb || d <= 0) return 0;
    push[0] = x * in / d, push[1] = z * in / d;
    return 1;
}

/* RE2 units to a field unit for Aya herself: the played room's scale, else Leon's 3060 to her 530 (on
 * PE's Fights page each pack has a size of its own) */
static double aya_per(void) {
    const PeRePlayApi *api = re_api();
    const double per = api && api->units_per_pe_unit ? api->units_per_pe_unit() : 0;
    return per > 0 ? per : 3060.0 / 530.0;
}
static void aya_box(double out[3], double per) {
    out[0] = g_PlayerEntity->pos_x / 65536.0, out[1] = k_aya_body.y / per, out[2] = g_PlayerEntity->pos_z / 65536.0;
}

/* Bodies pass through each other while one holds the other or she is down (EM_BE_GRAPPLE_OK, _DYING) */
/* (nor with one who is ducking past it) */
static int bodies_meet(const Foe *f) { return g_PlayerEntity && !(f->lost && pe_re_slip_busy()) && s_v->aya_hp > 0 && !pe_enemy_boss_has(f) && !f->holding && !f->gripping && f->per > 0; }

/* Her own step is put out of it, where it still stands from its last think: RE2 moves her after them */
static void push_aya(Foe *f, const PeBody *b) {
    f->touched = 0;
    if (f->habit == pe_enemy_habit_of(0x37) && (!f->limb.size[0] || f->limb.no_body)) return;   /* in, or dying: it isn't there */
    if (f->kind == 0x27) return;
    if (f->habit == pe_enemy_habit_of(0x26)) return;            /* EM26.C: Aya walks over it to crush it */
    if (f->frames < 2 || !bodies_meet(f)) return;
    double aya[3], push[2];
    const double hers = aya_per();
    aya_box(aya, hers);
    for (int i = 0; i < BODIES && b->box[i].w; i++) {
        if (!body_push(f->box[i], b->box[i].w / f->per, b->box[i].h / f->per, aya, k_aya_body.w / hers,
                       k_aya_body.h / hers, push)) continue;
        f->touched = 1;
        if (f->habit == pe_enemy_habit_of(0x37) && f->limb.gentle) {      /* OBA.C: Be_flg 0x100000, its slip in x and all */
            const double most = 100 / hers;
            if (push[0] < -most) push[0] = -most;
            else if (push[0] > most) push[1] = most;
            if (fabs(push[1]) > most) push[1] = push[1] < 0 ? -most : most;
        }
        aya[0] += push[0], aya[2] += push[1];
        g_PlayerEntity->pos_x += (s32)lround(push[0] * 65536);   /* the game checks her whole step for walls next */
        g_PlayerEntity->pos_z += (s32)lround(push[1] * 65536);
    }
}

/* Its step is put out of her and of the others */
static void give_way(Foe *f, const PeBody *b) {
    if (b->gives == GIVES_NEVER || f->state == ST_LEAP || f->per <= 0) return;   /* EM_BE_FALLING: a leap */
    if ((f->holding && pe_enemy_pair_has(f)) || pe_enemy_boss_has(f)) return;              /* EM_BE_GRAPPLE_OK: its hold's clips place it */
    double aya[3], push[2];
    const int her = bodies_meet(f) && (b->gives == GIVES || f->state == ST_WALK);
    const double hers = aya_per();
    if (her) aya_box(aya, hers);
    for (int k = her ? -1 : 0; k < FOES; k++) {
        const Foe *o = k < 0 ? NULL : &s_foe[k];
        const PeBody *ob = o && o->used && o != f && !o->mount && o->frames && o->per > 0 && o->hp > 0 ? pe_enemy_g23_body(o, body_for(o)) : NULL;
        if (o && !ob) continue;
        for (int j = 0; j < (o ? BODIES : 1) && (!o || ob->box[j].w); j++) {
            const PeBodyBox *c = o ? &ob->box[j] : pe_enemy_aya_body();
            const double per = o ? o->per : hers;
            for (int i = 0; i < BODIES && b->box[i].w; i++) {
                if (!body_push(o ? o->box[j] : aya, c->w / per, c->h / per, f->box[i], b->box[i].w / f->per,
                               b->box[i].h / f->per, push)) continue;
                go(push[0], push[1]);
                f->box[i][0] += push[0], f->box[i][2] += push[1];
            }
        }
    }
}

/* A think: what she walked into, its own step, and that step put out of the other bodies */
/* Where the parts an effect burns on are now, for the stage to draw it there */
static void place_effects(const Foe *f) {
    enum { ARM = 512 };
    if (f->slot < 0) return;
    const uint32_t parts = f->hp > 0 || pe_enemy_ivy_dying(f) ? pe_re_stage_battle_parts((unsigned)f->slot) : 0;
    if (!parts) { pe_re_stage_battle_parts_off((unsigned)f->slot); return; }
    for (int part = 0; part < f->pack->bones && part < 32; part++) {
        static const double none[3] = {0, 0, 0};
        double at[3], end[3][3];
        if (!(parts >> part & 1) || s_ctl->bone_point(s_cur, part, none, at)) continue;
        int known = 1;
        for (int c = 0; c < 3 && known; c++) {
            const double local[3] = {c == 0 ? ARM : 0, c == 1 ? ARM : 0, c == 2 ? ARM : 0};
            known = !s_ctl->bone_point(s_cur, part, local, end[c]);
            end[c][0] += f->go_x, end[c][2] += f->go_z;
        }
        at[0] += f->go_x, at[2] += f->go_z;
        if (known) pe_re_stage_battle_part((unsigned)f->slot, (unsigned)part, at, end, ARM);
    }
}

static int think(void *user, int foe, const PeEnemyFoeView *v) {
    if (foe < 0 || foe >= FOES || !s_foe[foe].used) return PE_CONTROL_OWN;
    Foe *f = &s_foe[foe];
    s_cur = foe, s_v = v;
    s_drawn[foe].anim = v->anim, s_drawn[foe].frame = v->frame;
    if (pe_re_death_stands() && f->frames) {           /* the scene's white: the world runs one frame in three */
        s_ctl->set_frame(foe, f->frame);
        return PE_CONTROL_DONE;
    }
    f->go_x = f->go_z = 0;
    s_at_aya = NULL;
    const PeBody *b = pe_enemy_g23_body(f, body_for(f));
    if (b && !(f->dying && (f->kind == 0x30 || f->kind == 0x33))) push_aya(f, b);
    const int done = step(user, foe, v);
    pe_enemy_turns_to(0);
    if (f->used) pe_enemy_g4_neck(f, s_drawn[foe].anim, (int)s_drawn[foe].frame);
    if (f->used && b && done == PE_CONTROL_DONE && !(f->dying && (f->kind == 0x30 || f->kind == 0x33))) {
        b = pe_enemy_g23_body(f, body_for(f));   /* a room's enemy learns its kind in its first step */
        if (b) place_bodies(f, b), give_way(f, b);
    }
    if (f->used) {
        place_effects(f), pe_enemy_limbs_step(f);
        static const double k_head_ofs[3] = {0, 0, 0};
        const int zombie = f->kind >= 0x10 && f->kind <= 0x1F;
        f->head_valid = zombie && !(f->dmg.limbs & PE_LIMB_HEAD) && f->pack && f->pack->bones > 8 &&
                        !s_ctl->bone_point(foe, 8, k_head_ofs, f->head_at);
    }
    if (f->go_x || f->go_z) s_ctl->move(foe, f->go_x, f->go_z);
    return done;
}

static const PeEnemyController k_controller = {"RE2's enemies", NULL, claim, think, release};

/* Assist: what any loss in RE-Play's battle takes from Aya, a blow, a touch or poison. After the battle's own
 * handler (early), which puts in the blow's exact number, and before the game's challenges and cheats (late). */
static int on_hp_loss(void *ctx, void *user) {
    PeHookHpLoss *h = ctx;
    const PeRePlayApi *api = re_api();
    (void)user;
    if (h && h->loss && g_PlayerEntity && h->actor == g_PlayerEntity->state && api &&
        api->struct_size >= offsetof(PeRePlayApi, battle_player_loss) + sizeof api->battle_player_loss && api->battle_player_loss) {
        const int whole = *h->loss;
        *h->loss = api->battle_player_loss(whole);
        if (*h->loss != whole) pe_mod_log(MOD_ID, "battle: Aya loses %d life, not %d (Assist)", *h->loss, whole);
    }
    return 0;
}

int pe_re_enemy_rules_install(void) {
    s_ctl = pe_service_get(PE_ENEMY_CONTROL, PE_ENEMY_CONTROL_VERSION);
    if (!s_ctl || s_ctl->struct_size < sizeof *s_ctl) return -1;
    static PeEnemyControlApi seen;         /* the importer's own, with what it is made to show kept (s_drawn) */
    s_importer = s_ctl, seen = *s_ctl, seen.struct_size = sizeof seen;
    seen.play = drawn_play, seen.set_frame = drawn_frame, seen.set_death = drawn_death, seen.set_death_pose = drawn_death_pose;
    s_ctl = &seen;
    if (s_ctl->add_controller(&k_controller)) return -1;
    pe_hook_add(PE_HOOK_BATTLE_UPDATE, on_battle_update, NULL, PE_PRIORITY_NORMAL, MOD_ID);
    pe_hook_add(PE_HOOK_FRAME, on_frame, NULL, PE_PRIORITY_NORMAL, MOD_ID);
    pe_hook_add(PE_HOOK_ACTOR_RENDER, on_actor_render, NULL, PE_PRIORITY_EARLY, MOD_ID);
    pe_hook_add(PE_HOOK_ACTOR_RENDER, on_actor_rendered, NULL, PE_PRIORITY_LATE, MOD_ID);
    pe_hook_add(PE_HOOK_FIELD_FOREGROUND, on_foreground, NULL, PE_PRIORITY_NORMAL, MOD_ID);
    pe_hook_add(PE_HOOK_FIELD_FOREGROUND, on_actors_drawn, NULL, PE_PRIORITY_EARLY, MOD_ID);
    pe_hook_add(PE_HOOK_WEAPON_FIRED, on_weapon_fired, NULL, PE_PRIORITY_NORMAL, MOD_ID);
    pe_hook_add(PE_HOOK_WEAPON_SHOT, on_weapon_shot, NULL, PE_PRIORITY_NORMAL, MOD_ID);
    pe_hook_add(PE_HOOK_TARGET_PREVIEW, on_target_preview, NULL, PE_PRIORITY_NORMAL, MOD_ID);
    pe_hook_add(PE_HOOK_ENEMY_HIT_END, on_enemy_hit_end, NULL, PE_PRIORITY_NORMAL, MOD_ID);
    pe_hook_add(PE_HOOK_ENEMY_DAMAGE, on_enemy_damage, NULL, PE_PRIORITY_NORMAL, MOD_ID);
    pe_hook_add(PE_HOOK_HP_LOSS, on_hp_loss, NULL, PE_PRIORITY_NORMAL, MOD_ID);
    pe_hook_add(PE_HOOK_BATTLE_HUD, on_battle_bars, NULL, PE_PRIORITY_LATE, MOD_ID);
    pe_hook_add(PE_HOOK_PLAYER_DEFEAT, on_player_defeat, NULL, PE_PRIORITY_EARLY, MOD_ID);
    return 0;
}
