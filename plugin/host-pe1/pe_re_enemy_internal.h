/* Internal shared types and helpers for RE-Play's enemy battle controller (host-pe1).
 * Game-specific habit tables, body definitions, and boss routines live in sibling files
 * (e.g. pe_re_enemy_habits_re2.c) and link into the controller through this header. */
#pragma once

#include <stdint.h>
#include "pe_enemy_pair.h"
#include "pe_enemy_control.h"
#include "pe_re_walls.h"
#include "pe_enemy_blow.h"
#include "pe_enemy_damage.h"
#include "pe_enemy_burn_re2.h"
#include "pe_enemy_flinch_odds.h"
#include "pe_enemy_grip.h"
#include "pe_enemy_jump.h"
#include "pe_enemy_stage.h"
#include "pe_enemy_arm_re2.h"
#include "pe_enemy_dog_re2.h"
#include "pe_enemy_larva_re2.h"
#include "pe_enemy_spider_re2.h"
#include "pe_enemy_blows_re2.h"
#include "pe_re_shape_re2.h"
#include "pe_re_battle_rules.h"
#include "pe_crowd.h"
#include "pe_game.h"

#define PE_ENEMY_MOD_ID "pe_re_play"
#define PE_ENEMY_PI 3.14159265358979323846
#define PE_ENEMY_TURN_STEP 0x60
#define PE_ENEMY_FOES 32
#define PE_ENEMY_PLAYER_WIDTH PE_RE_PLAYER_WIDTH

typedef struct Foe Foe;

/* PeHabit.during's answers besides a move to go on into */
enum { PE_GO_ON = -1, PE_STOP = -2 };

/* An attack with no clip of its own (a morph or an effect from a still pose): it plays the idle
 * clip once and lands half way through it. */
typedef struct {
    int least, reach;                /* it starts it with Aya between these */
    int cone;                        /* ... and within this turn of its facing */
    int land;                        /* it lands with her within this */
    int damage, poison;              /* as PeBlow */
} PeStill;

/* Keys that count as struggling in a hold: aim, run, fire and d-pad, or any button. */
#include "pe_re_stand_in_pe1.h"
enum { PE_KEYS_GACHA = 1, PE_KEYS_ANY };
#define PE_PAD_GACHA (0x08u | 0x10u | 0x20u | 0x40u | 0x200u | 0x400u | 0x08000000u | 0x20000000u | 0x40000000u)

typedef struct {
    int least, most, cone_lo, cone_hi, chance8, chance8_low, split;
} PeLeap;

typedef struct { int move, from, to; } PeMoveSpan;        /* frames from to to - 1 of move `move` */

typedef struct PeHabit {
    const char *name;
    int reach;
    int walk_to;
    int cone;
    int damage;
    const PeBlow *blows;
    PeStill still;
    int mouth;
    int hold, hold_spread, hold_fall, hold_press, hold_keys;
    int bite_frame, bite_damage;
    int bite_first, bite_every, hold_max;
    int cling;
    int bleed;
    uint32_t blood;
    int flinch, flinch_alt16, flinch_alt_any;
    const unsigned char *flinch_by_weapon;
    int flinch_need, flinch_decay, flinch_life, flinch_low, flinch_low_force, flinch_low_alt;
    const unsigned char *flinch_add, *flinch_add_low;
    int flinch_low_stops;            /* PE_FLINCH_COUNT: under flinch_low, after its first hit there, no more count */
    const PeFlinchOddsRule *flinch_odds;         /* PE_FLINCH_ODDS */
    const PeMoveSpan *flinch_not_in;             /* frames of its moves it doesn't flinch in (to 0 ends the list) */
    const char *flinch_front[2], *flinch_behind[2];  /* clips by the side it is hit from, one of two by half (NULL: usual) */
    int young;
    const PeLeap *leap;
    const PeJump *jump;
    /* it gets onto her and holds on (pe_enemy_grip.h): from between these distances, or (grip_reach 0) as its
     * blow marked `hold` lands within grip_from; the move its bites are told by */
    const PeGrip *grip;
    int grip_least, grip_reach, grip_from, grip_move;
    /* it lies on the floor and crawls: its clips by name in place of its pack's; it holds her this far off,
     * spares her last life, and dies as she gets away */
    int crawls, hold_at;
    const PePairMoves *pair;         /* the moves that place it and her while it holds her; NULL: hold_at does */
    int (*choose)(Foe *f, int dist, int bearing, int life);
    int (*during)(Foe *f, int move, int count, int dist, int bearing, int life);
    void (*landed)(Foe *f, int move);
    void (*ended)(Foe *f, int move);
    /* a hit that would kill it leaves it this much of its life, in its own game's count (0: it dies), and the
     * whole of that life in the same count */
    int (*keeps)(const Foe *f, int *full);
} PeHabit;

enum { PE_FLINCH_EVERY, PE_FLINCH_NONE, PE_FLINCH_WEAPON, PE_FLINCH_COUNT, PE_FLINCH_ODDS };

enum { BODY_AT_FEET, BODY_AT_PART, BODY_AT_PART_XZ, BODY_ALONG_PART, BODY_MID_PART, BODIES = 4 };
enum { GIVES_NEVER, GIVES_WALKING, GIVES };
typedef struct { signed char at, part; short x, y, w, h; } PeBodyBox;
/* `reach`: its Eff_at_r to the weapons where it isn't its kind's (0: its kind's) */
typedef struct { unsigned char first, last, gives; PeBodyBox box[BODIES]; short reach; } PeBody;

enum { ST_IDLE, ST_WALK, ST_ATTACK, ST_STAGGER, ST_STILL, ST_LEAP, ST_ENTER, ST_SUMMON, ST_BACK_OFF, ST_ABOUT, ST_SPENT };
#define ATTACK_NAMED 100

struct Foe {
    int used;
    const PeEnemyPack *pack;
    const PeHabit *habit;
    int kind;
    double per;
    int state, anim, attack;
    const PeBlow *blow;
    PeReShape shape;
    PeReShapeMotion shaping;
    int shaped_attacks;
    int cried, bite, mouth_rest;
    int lane, lane_left, lane_quiet, lane_at, lane_speed;
    int reach_out;
    int g5, g5_due, g5_at, g5_move;
    int g5_waited;                   /* frames it has gone on since it was killed (Em36_die_wait) */
    PeStageRun g5_run;
    PeBlow own_blow;
    int move, blow_done;
    double part_at[2][4][2];
    int part_frames;
    int holding, hold, hold_frame;
    int hold_from;                   /* how far she was as it took her (source units) */
    int took;                        /* this hold opened the battle: the frames left of its grab, plus 1 */
    int flinch_count, flinch_timer, flinch_low_done;
    PeFlinchOdds flinch_odds;
    int leap_rest, leap_rolled;
    PeJumpState jump;
    int wait[4], tally, memo, every_left, attacks_started;
    int travel_at;
    double frame, prev_frame;
    int facing;
    unsigned frames;
    double x, z;
    int slot;
    int lift, height;
    int hp;
    const PeReMount *mount;
    int seat_at;
    double seat[3];
    int parent;
    const FieldActor *actor;
    double radius;
    int gone;                        /* beaten, its blood still in the air */
    int lies;                        /* beaten: its body, less what it lost, for as long as it is drawn */
    int death_born;
    PeAdultReaction adult_reaction;
    int newborn;                     /* a small spider just out of its parent: frames nothing hurts it (EM26.C's Damage_cnt) */
    struct { int on; PeRe2YoungFall at; } falls;             /* a small spider dropping from its parent */
    int finish_last;
    int enter_frames;
    double go_x, go_z;
    int touched;
    int back_left, back_count;
    int aside;
    PeGArm limb;
    int row, order;                  /* G: the row it picks its arms' attacks from, and their order in a lunge */
    int pace, shook;                 /* G: how far it last went in a frame (Spd_x), and the pad shakes under way for it */
    double box[BODIES][3];
    const PeDamageProfile *dmg_prof;
    PeDamageState dmg;
    PeRe2Burn burn;                  /* fire and acid on it */
    double burnt;                    /* the part of a life point still owed */
    int swims;                       /* how far up a small spider swims, 0 it doesn't (source units) */
    int springs;                     /* G's fourth form: it comes off a wall in this jump */
    int cry_cd, step_sound_cd;
    double neck_up;                  /* its neck above its floor, in room units */
    double head_at[3];               /* live 3D head bone world position for crawler aim & headshots */
    int head_valid;
    int headshot_flash;              /* frames to anchor target/sparks at head_at after a headshot crit */
    int walled;                      /* a wall is between Aya's gun and it: marked as no target */
    int marked;                      /* it plays its death or its cut: marked as no target */
    int killed_by, killed_from;      /* PE_RE2_KILL_* and the column of the hit that takes the last of its life */
    int dying;                       /* a zombie or a swimming spider playing its own death (pe_re_enemy_death_re2.c) */
    int halves;                      /* a zombie cut in half: 0 whole (pe_re_enemy_halves_re2.c) */
    struct {                         /* the wounds she left it when she last ran from it in this visit to the room */
        int on, floor;               /* kept; it lies on the floor by them, not as placed */
        int life, most;
        uint32_t limbs, parts, ways;
    } kept;
    PeRe2Larva larva;                /* the moth's larvae */
    PeRe2Dog dog;                    /* the dog: and where it stood, how far it meant to go, where it flees to */
    double dog_x, dog_z, dog_goal[2];
    double throw_x, throw_z;         /* the way its last blow throws her, a unit of the slide's speed */
    unsigned dog_marked;             /* the frame whose marks were last seen to (move << 16 | frame) */
    int dog_area;                    /* the walking area it flees to, -1 none */
    int way_count, way_set;          /* the way round the room: frames until it looks again (RE2's Root_ck_cnt) */
    double way_x, way_z;             /* the point it heads for */
    int dog_asked, dog_leapt;
    int dog_kill;                    /* its kill's frames so far, 0 none */
    double dog_base[2], dog_root[2]; /* its kill: the point it and Aya are placed about */
    PeGripState grip;                /* on her, while `gripping` */
    int gripping, grip_survived;
    int from;                        /* how far she was as its attack started (source units) */
    int settling;                    /* off her: it goes back to the height it flies at */
    int crawl_turn;                  /* a crawling one's frames to its next double turn */
    int partner_shot;                /* the last hit on it was the partner's: frames that counts for */
    int lost;                        /* she slipped away from it: the frames it still has no idea where she is */
    int knocked, felled, out;        /* something thrown hit it just now; it is down from that; the frames it still lies */
    double partner_left;             /* what her shots took of its life beyond whole points */
};

/* Helpers provided by pe_re_enemy_rules.c to habit/boss submodules */
double pe_enemy_rnd(void);
void pe_enemy_foe_blood(Foe *f, uint32_t effect, int part, int turn);   /* RE2's effect at a part, `turn` off its facing */
void pe_enemy_foe_sound(const Foe *f, int se);                          /* one of its kind's own sounds */
/* Lost parts (pe_re_enemy_limbs_re2.c): f->dmg.hidden_parts on that body alone, and what comes off one */
void pe_enemy_limbs_begin(const Foe *f);
void pe_enemy_limbs_ready(const Foe *f);   /* its kind is known: its torn parts, for when it needs them */
void pe_enemy_limbs_shot(Foe *f, int damage, int bearing);
unsigned pe_enemy_limbs_kept(const Foe *f);           /* the arm it lost and the torn parts it wears, as one word to keep */
void pe_enemy_limbs_keep(Foe *f, unsigned kept);      /* those again, as pe_enemy_limbs_kept gave them, at once */
void pe_enemy_limbs_break_free(Foe *f);
void pe_enemy_limbs_melt(Foe *f, int arm);
void pe_enemy_limbs_spider(Foe *f, int leg, int acid);
void pe_enemy_limbs_step(Foe *f);
void pe_enemy_limbs_draw(const Foe *f, uint32_t unseen);   /* `unseen`: parts out of the camera's area (pe_re_lone_unseen) */
void pe_enemy_limbs_drawn(void);
/* A zombie cut in half (pe_re_enemy_halves_re2.c) */
int pe_enemy_halves_can(const Foe *f);
void pe_enemy_halves_cut(Foe *f, int front);
int pe_enemy_halves_safe(const Foe *f);
uint32_t pe_enemy_halves_lost(const Foe *f);
int pe_enemy_halves_lives(Foe *f, int damage, int hp);
int pe_enemy_halves_step(Foe *f);
void pe_enemy_halves_place(Foe *f);
/* A standing zombie's death (pe_re_enemy_death_re2.c), which it plays itself before it is beaten */
void pe_enemy_limbs_dies(Foe *f, int heading, uint32_t tint, int arm, int other);
void pe_enemy_limbs_head_melts(Foe *f);
void pe_enemy_limbs_crow(Foe *f, int parts, unsigned burst, int heading);
int pe_enemy_limbs_flying(const Foe *f);   /* a part of it is loose still */
int pe_enemy_mr_x_finish(Foe *f, int age);
int pe_enemy_mr_x_walk(Foe *f, int way);
void pe_enemy_mr_x_begin(Foe *f);
int pe_enemy_mr_x_lives(Foe *f, int damage, int hp);
void pe_enemy_mr_x_effect(Foe *f);
int pe_enemy_mr_x_step(Foe *f, int hurt);
void pe_enemy_licker_blood(Foe *f, int back);
void pe_enemy_licker_begin(Foe *f);
int pe_enemy_start_leap(Foe *f);
int pe_enemy_licker_dispatch(Foe *f);
int pe_enemy_licker_hit(Foe *f, int hurt);
int pe_enemy_licker_lives(Foe *f, int damage, int hp);
int pe_enemy_licker_death(Foe *f);
int pe_enemy_death_lives(Foe *f, int damage, int hp);   /* its last hit: 1 to leave it a life for now */
int pe_enemy_death_step(Foe *f);                        /* 1 while its death is all it does */
void pe_enemy_death_place(Foe *f);                       /* once it stands where it is drawn */
int pe_enemy_dying(const Foe *f);                       /* that, or in halves and past being hurt */
int pe_enemy_life200(void);
/* The player's partner in the fight (pe_re_enemy_partner_re2.c). `meets`: as the foe begins to think; what a shot of hers
 * has just taken of its life (0 none), and how far off she was. Then its view with her for Aya (NULL: she isn't there),
 * whether it goes for her, whether a blow would land, the way she faces, and a blow of its that does. */
int pe_enemy_partner_meets(Foe *f, const PeEnemyFoeView *v, int down, int floored, int safe, int *column);
const PeEnemyFoeView *pe_enemy_partner_view(int foe);
int pe_enemy_partner_wanted(int foe);
int pe_enemy_partner_open(int foe);
int pe_enemy_partner_facing(int foe);
/* The way the player faces, counted as an enemy's facing is (0 at +z). PE keeps hers in rot_y half a turn off that (0 at
 * -z, in her own poses and in RE2's clips on her alike), so nothing here reads or sets rot_y but through these. */
int pe_enemy_her_way(void);
void pe_enemy_her_turned(int way);
int pe_enemy_her_along(int facing);                         /* Cdir_ck: she faces within a quarter turn of that way */
int pe_enemy_partner_struck(const Foe *f, int damage);
int pe_enemy_partner_lost(void);               /* she lies dead: the fight is lost */
int pe_enemy_body_width(const Foe *f);         /* RE2's At_w of its first body */
int pe_enemy_at_partner(void);                 /* the foe thinking now has her for its target */
void pe_enemy_turns_to(int partner);           /* it has now (while she is there), or Aya */
int pe_enemy_want_facing(void);
/* G's fourth form's neck, each frame it thinks, as it is drawn: frame `frame` of clip `anim` (pe_re_enemy_g4_re2.c) */
void pe_enemy_g4_neck(Foe *f, int anim, int frame);
int pe_enemy_player_state(void);
const Foe *pe_enemy_her_foe(void);            /* the one that has her, or last had, or NULL */
void pe_enemy_takes_her(Foe *f);              /* down already, she is its to kill: its move and hers begin */
int pe_enemy_her_frames(void);               /* the frames since that began */
void pe_enemy_her_waits(void);               /* its clip stays where it is this frame */
/* A hold whose clips place both (pe_re_enemy_pair_re2.c) */
/* 1 when it has her by those moves (NULL: none), on that frame of the first */
int pe_enemy_pair_begin(const Foe *f, const PePairMoves *m, int behind, int frame);
int pe_enemy_pair_has(const Foe *f);
int pe_enemy_pair_behind(void);
int pe_enemy_pair_goes(const Foe *f, int step, int frame);        /* both where that frame has them */
int pe_enemy_pair_her(const Foe *f, double at[2]);
void pe_enemy_pair_parts(const Foe *f);                           /* she got away: her path goes on by itself */
int pe_enemy_pair_her_step(const Foe *f, double by[2]);           /* and how far it takes her this frame */
/* A boss's killing blow, and G's bite (pe_re_enemy_boss_kill_re2.c): whether that move is one (-1: any of its kind) */
int pe_enemy_boss_kills(const Foe *f, int move);
/* It has her by it, as she dies or not: the frame her own clip starts on, or -1; `her` (where she is) may be moved */
int pe_enemy_boss_begin(Foe *f, int move, int count, int dies, double her[2]);
void pe_enemy_boss_ends(void);
int pe_enemy_boss_has(const Foe *f);
int pe_enemy_boss_bites(const Foe *f);                            /* and she lives */
int pe_enemy_boss_goes(Foe *f, int age, int shows);               /* it, that frame of hers, with its clip; 0 once over */
int pe_enemy_boss_her(const Foe *f, int age, double her[2], int *facing);   /* and she: 1 put there, 2 thrown, 3 lies, 0 not */
void pe_enemy_blood_off(Foe *f, uint32_t effect, int part, int x, int y, int z);   /* off that part, along its axes */
int pe_enemy_flinch_thrown(Foe *f);                               /* thrown off her: 1 when that is its own move */
int pe_enemy_clip_root(unsigned kind, const char *set, unsigned move, int frame, double out[2]);
const PeEnemyFoeView *pe_enemy_cur_view(void);
const PeEnemyControlApi *pe_enemy_ctl(void);
int pe_enemy_cur_index(void);
Foe *pe_enemy_foes(void);
/* The point it heads for to reach (gx, gz) round the room's furniture (RE2's Root_ck; area: see battle_route), counted
 * once a frame. (gx, gz) itself for a kind that goes straight, or in a room without walking areas. */
void pe_enemy_route(Foe *f, double gx, double gz, int area, double out[2]);
void pe_enemy_go(double dx, double dz);
void pe_enemy_goes_by(const Foe *f, unsigned move, int n);   /* as far as its kind's own move goes on frame n */
/* ... that step in the field, so much of it ahead and aside, and `more` of its units ahead */
void pe_enemy_goes_part(const Foe *f, unsigned move, int n, double ahead, double aside, double more, double out[2]);
void pe_enemy_face(Foe *f, int facing);
void pe_enemy_set_frame(double frame);
void pe_enemy_play(Foe *f, int anim, int loop);
void pe_enemy_turn_by(Foe *f, int want, int step);
void pe_enemy_restart(Foe *f, int anim, int loop);
void pe_enemy_step_along(Foe *f, double step);
void pe_enemy_step_travel(Foe *f);
int pe_enemy_start_move(Foe *f, int move);
int pe_enemy_find_anim(const PeEnemyPack *pack, const char *name);
int pe_enemy_land(Foe *f, int damage200, int floor200, int power);
void pe_enemy_step_shape(Foe *f);
void pe_enemy_wear_shape(const Foe *f, const PeReShape *shape);
void pe_enemy_let_go(Foe *f);
void pe_enemy_adult_g_births(Foe *f);   /* the young its death gives birth to, once */
struct PeEnemyBattleApi;
void pe_enemy_young_call(Foe *parent, int age, const struct PeEnemyBattleApi *battle, const char *pack);
int pe_enemy_young_step(Foe *f);
int pe_enemy_young_death(Foe *f);
void pe_enemy_young_fatal(Foe *f, int speed);
int pe_enemy_young_scale(const Foe *f, int axis);
void pe_enemy_young_tint(const Foe *f);
void pe_enemy_body_tint(const uint8_t rgb[3]);
int pe_enemy_young_walk(Foe *f, int way, int may);
const char *pe_enemy_import_store(void);
void pe_enemy_bleed(Foe *f, int n);
void pe_enemy_idle(Foe *f);
int pe_enemy_part_xz(Foe *f, int part, int out_re2, double out[2]);
int pe_enemy_leaves_for_scene(void);
int pe_enemy_grab_busy(const Foe *f);
int pe_enemy_grabs_from_floor(Foe *f);               /* one on the floor takes her leg at once, whatever arms it has: 1 when it holds her */
void pe_enemy_hit_with(Foe *f, int power);
PeAttackPace *pe_enemy_pace(void);
int pe_enemy_fin_foe(void);
void pe_enemy_fin_set_over(int over);
void pe_enemy_carry_aya(double x, double z);   /* while she reels: she is there now */

/* G's second and third forms (pe_re_enemy_g23_re2.c): each does nothing for any other kind */
int pe_enemy_g3_death_ready(const Foe *f);
int pe_enemy_g3_death(Foe *f);
int pe_enemy_g2_keeps(const Foe *f, int *full);
int pe_enemy_g2_death_ready(const Foe *f);
int pe_enemy_g2_death(Foe *f);
void pe_enemy_g23_begin(Foe *f, int easy);
void pe_enemy_g23_frame(Foe *f);                     /* its timers, each frame it fights */
int pe_enemy_g23_step(Foe *f, int may, int *started); /* what it does while no attack has it; 1 when it did it */
int pe_enemy_g23_unhurt(const Foe *f);               /* nothing hurts it now (its roar, its jump) */
int pe_enemy_g23_aloft(const Foe *f);                /* ... and nothing aims at it (its jump) */
/* what a hit does by its own rules, `low` its life being low: the clip it flinches with, or none (-1); ... */
enum { PE_G23_USUAL = -2, PE_G23_COUNTED = -3, PE_G23_NOT_COUNTED = -4 };   /* ... any other kind; only counted; not even that */
int pe_enemy_g23_flinch(const Foe *f, int low);
int pe_enemy_g23_breaks_off(const Foe *f);           /* a flinch stops its attack */
void pe_enemy_g23_flinched(Foe *f, int clip);
int pe_enemy_g23_stagger(Foe *f);                    /* a frame of its flinch: 1 when it has left it for a jump */
int pe_enemy_g23_leap(Foe *f);                       /* a frame of its jump: 0 when it isn't its */
const PeBody *pe_enemy_g23_body(const Foe *f, const PeBody *b);   /* b, or its own as it grows */
int pe_enemy_g2_during(Foe *f, int move, int count, int dist, int bearing, int life);
void pe_enemy_g2_ended(Foe *f, int move);
int pe_enemy_g3_during(Foe *f, int move, int count, int dist, int bearing, int life);
void pe_enemy_g3_ended(Foe *f, int move);

/* G5 and G's arms submodule (pe_re_enemy_g5_re2.c) */
enum { PE_G5_LANE_NONE, PE_G5_LANE_ARRIVES, PE_G5_LANE_RESTS, PE_G5_LANE_LUNGES, PE_G5_LANE_REARS, PE_G5_LANE_BACKS_OFF };
enum { PE_G5_LANE_END = 12000, PE_G5_LANE_FACING = 1024, PE_G5_START_X = -9000, PE_G5_START_Z = -23400 };
enum { PE_G5_FIGHT, PE_G5_ENTERS, PE_G5_TAKES, PE_G5_DIES, PE_G5_GONE };
void pe_enemy_g5_to_room(const Foe *f, double x, double z, double up, int32_t out[3]);
void pe_enemy_g5_from_room(const Foe *f, const int32_t at[3], double out[3]);
void pe_enemy_g5_arm_out(const Foe *f, const double rel[3], double out[3]);
int pe_enemy_g5_in_room(const Foe *f, double *x);
const PeEnemyPack *pe_enemy_g5_arm_skin_pack(void);
void pe_enemy_g5_arm_skin_off(void);
void pe_enemy_g5_arm_skin_on(const PeEnemyPack *pack);
void pe_enemy_g5_arm_pose(const Foe *f, const FieldActor *a);
void pe_enemy_g5_arm_tint_begin(const Foe *f);
void pe_enemy_g5_arm_tint_end(void);
void pe_enemy_tint_finds(const Foe *f);                                   /* this body is drawn next: pe_enemy_ivy_drew has its triangles */
double pe_enemy_g5_mouth_from_aya(const Foe *f);
void pe_enemy_g5_step_lane(Foe *f, int may);
void pe_enemy_g5_lane_bite(Foe *f);
void pe_enemy_g5_step_arm(Foe *f);
void pe_enemy_g5_cry(void *ctx, int n);
void pe_enemy_g5_burst(void *ctx, uint32_t bit, int dir, unsigned part, const int16_t ofs[3]);
int pe_enemy_g5_can(const Foe *f, const PeStage *list, int n);
void pe_enemy_g5_begin(Foe *f, int scene);
int pe_enemy_g5_step(Foe *f);
int pe_enemy_g5_takes(const Foe *f);
int pe_enemy_g5_swallow(Foe *f);
int pe_enemy_g5_lives(Foe *f, int damage, int hp);

int pe_enemy_player_fired(void);
int pe_enemy_placed_type(int slot);
const struct PeReEnemyPlacement *pe_enemy_placement(int slot);   /* as the room had it when it joined, NULL: none */
int pe_enemy_weapon_on(const Foe *f);                             /* RE2's number for what hits this one: hers, or the partner's */
/* `count` small spiders from the giant one (EM25.C Em25_Set_child): off the floor (`side` its wall's, or -1) they fall */
void pe_enemy_spider_births(Foe *f, int count, int aloft, int side);
void pe_enemy_poison(Foe *f, int damage, int poison);             /* its spit has reached her */

/* What moves off the floor by rules of its own plays one clip of its pack, "off": all of its moves, one after another
 * (PeReBattleClip.then). -1 a pack without it; a frame of one of those moves; how long one is */
int pe_enemy_off_clip(const Foe *f);
void pe_enemy_off_shows(Foe *f, int move, int frame);
int pe_enemy_off_frames(void *foe, int move);
void pe_enemy_off_stands(Foe *f, const int pos[3], int floor, int facing, double out[3]);
void pe_enemy_off_lies(Foe *f, double m[3][3], const double was_at[3]);
/* It hits her and takes nothing: she staggers all the same */
int pe_enemy_staggers_her(Foe *f, int move);
int pe_enemy_start_grip(Foe *f);
/* A crow on the wing (pe_re_enemy_crow_re2.c) */
void pe_enemy_crow_begin(Foe *f);
int pe_enemy_crow_flies(const Foe *f);
void pe_enemy_crow_grips(Foe *f);
int pe_enemy_crow_unhurt(const Foe *f);
int pe_enemy_crow_lives(Foe *f, int damage, int hp);
int pe_enemy_crow_dying(const Foe *f);
int pe_enemy_crow_beaten(const Foe *f);       /* dead, and only twitching still */
int pe_enemy_crow_step(Foe *f, int may);      /* 1 as it attacks */
void pe_enemy_crow_place(Foe *f);
/* Lickers and the giant spider off the floor (pe_re_enemy_climb_re2.c) */
/* The moth off on a wall, and G's fourth form catching one as it jumps (pe_re_enemy_cling_re2.c) */
/* A zombie's falls are one clip of its pack, "falls", a move after another (PeReBattleClip.then): whether `move` is in it,
 * and showing a frame of that */
int pe_enemy_falls_has(const Foe *f, int move);
void pe_enemy_falls_show(Foe *f, int move, int frame);
/* The same of any clip of several, of its kind's own set or the first sub set */
int pe_enemy_joined_has(const Foe *f, const char *name, int own, int move);
int pe_enemy_joined_from(const Foe *f, const char *name, int own, int move);   /* where it begins, -1 */
void pe_enemy_joined_show(Foe *f, const char *name, int own, int move, int frame);
/* How a standing zombie comes at her (pe_re_enemy_gait_re2.c) */
int pe_enemy_gait_has(const Foe *f);
void pe_enemy_gait_begin(Foe *f);
int pe_enemy_gait_grabs(const Foe *f);               /* as it walks its grab is the ordinary one */
int pe_enemy_gait_step(Foe *f, int way, int may);    /* 1 as it takes her */
int pe_enemy_gait_treads(Foe *f, int goes);
void pe_enemy_gait_after(Foe *f, int after);
int pe_enemy_gait_feeds(Foe *f, int age);
int pe_enemy_grabs(Foe *f);
int pe_enemy_walk_clear(Foe *f, double step, double stop);
/* How a standing zombie takes a hit (pe_re_enemy_flinch_re2.c) */
void pe_enemy_flinch_begin(Foe *f);
void pe_enemy_flinch_cries(Foe *f, int se);          /* unless it cried out just now */
int pe_enemy_flinch_safe(const Foe *f);
void pe_enemy_flinch_seen(const Foe *f, double at[2]);     /* the place it is drawn at while it eases out of a pose */
int pe_enemy_flinch_lets_slip(Foe *f);               /* she is gone from its hands: it sways back, and stays up. 0: it can't */
int pe_enemy_flinch_knocked(Foe *f);                 /* 1: it goes down, and lies while f->out counts */
int pe_enemy_flinch_down(const Foe *f);
int pe_enemy_flinch_lives(Foe *f, int damage, int hp);
int pe_enemy_flinch_step(Foe *f, int takes, double pace, int *walks);
int pe_enemy_flinch_shoved(Foe *f, const Foe *by);   /* `by` is thrown against it: 1 when it staggers */
int pe_enemy_flinch_wakes(Foe *f, int type);         /* it lay, or fed, in the room: 1 when it gets up from that */
void pe_enemy_flinch_place(Foe *f);
/* The plant and its tentacles (pe_re_enemy_ivy_re2.c) */
int pe_enemy_ivy_is(const Foe *f);           /* it goes by its own rules */
void pe_enemy_ivy_begin(Foe *f);
int pe_enemy_ivy_step(Foe *f, int way, int may);     /* 1 as an attack of its begins */
void pe_enemy_ivy_holds(Foe *f);
void pe_enemy_ivy_hurt(Foe *f);
void pe_enemy_ivy_spat(Foe *f, int may);
int pe_enemy_ivy_lives(Foe *f, int damage, int hp);
int pe_enemy_ivy_dying(const Foe *f);
int pe_enemy_ivy_dies(Foe *f);               /* 1 while its death is all it does */
int pe_enemy_ivy_devours(Foe *f);
int pe_enemy_ivy_bites(const Foe *f);        /* the kill is its bite: not for one that stands the wrong way round */
void pe_enemy_ivy_poses(Foe *f);
void pe_enemy_ivy_turns(const Foe *f, int part, double on[3][3]);
void pe_enemy_ivy_place(Foe *f);
void pe_enemy_ivy_drawn(const Foe *f);
void pe_enemy_ivy_drew(const Foe *f, int slot, const uintptr_t own[2]);
const uintptr_t *pe_enemy_ivy_triangles(const Foe *f, int slot);           /* the first and last of its own, NULL: no plant */
void pe_enemy_limbs_breaks(Foe *f, int first, int last);   /* those parts of it, each on its own */
/* The plant's flower (pe_re_enemy_flower_re2.c) */
int pe_enemy_flower_has(const Foe *f);
void pe_enemy_flower_begin(Foe *f);
int pe_enemy_flower_spits(Foe *f, int marked);
int pe_enemy_flower_spat(Foe *f, int clip_done);
int pe_enemy_flower_step(Foe *f, int free);
void pe_enemy_flower_place(Foe *f);
int pe_enemy_weapon(void);               /* the RE2 weapon (1-19) hers stands for */
void pe_enemy_cling_begin(Foe *f);
int pe_enemy_moth_away(const Foe *f);
int pe_enemy_moth_goes(Foe *f);              /* 1 while that is all it does */
int pe_enemy_moth_dying(const Foe *f);
int pe_enemy_moth_lives(Foe *f, int damage, int hp);
void pe_enemy_moth_place(Foe *f);
/* G's fourth form on its room's ledges (pe_re_enemy_g4_re2.c): as it joins, as it jumps at her, and each frame, 1 when
 * they had its frame and 2 when that started a blow */
void pe_enemy_g4_ledge_begin(Foe *f);
void pe_enemy_g4_pounces(Foe *f);
int pe_enemy_g4_ledges(Foe *f, int may);
int pe_enemy_g4_clings(Foe *f);              /* a frame of its jump: 1 while a wall has it */
void pe_enemy_climb_begin(Foe *f);
int pe_enemy_climb_aloft(const Foe *f);
int pe_enemy_climb_dying(const Foe *f);
int pe_enemy_spider_body(const Foe *f);   /* a giant spider dead but lying weak: still a target */
void pe_enemy_spider_struck(Foe *f);     /* a hit on it as it lies so */
int pe_enemy_climb_unhurt(const Foe *f);
int pe_enemy_climb_leap_hit(Foe *f, int dead);
int pe_enemy_climb_lives(Foe *f, int damage, int hp);
int pe_enemy_spider_death(Foe *f);
void pe_enemy_climb_spat(Foe *f, int may);
int pe_enemy_climb_step(Foe *f, int may, int *began);
int pe_enemy_climb_starts(Foe *f);
void pe_enemy_climb_place(Foe *f);

/* The dog and the larvae (pe_re_enemy_beasts_re2.c): each frame's step, 1 as an attack starts */
int pe_enemy_beast_is(const Foe *f);
/* its blow landed in the room and has just landed here: a dog is thrown back off her */
void pe_enemy_beast_bit(Foe *f, const PeReFieldBlow *blow);
int pe_enemy_beast_step(Foe *f, int may);
int pe_enemy_dog_down(const Foe *f);
int pe_enemy_dog_death(Foe *f);
int pe_enemy_beast_lives(Foe *f, int damage, int hp);
void pe_enemy_dog_after(Foe *f, int killer);
int pe_enemy_dog_devours(Foe *f);

/* The walls between Aya's gun and it (pe_re_enemy_walls_re2.c) */
void pe_enemy_hit_centre(const Foe *f, double at[2]);
void pe_enemy_neck_step(Foe *f);
int pe_enemy_walled(const Foe *f);
void pe_enemy_go_by_walls(const Foe *f, double dx, double dz);     /* pe_enemy_go, stopped by the room's walls */

/* Tables and routines provided by pe_re_enemy_habits_re2.c */
const PeHabit *pe_enemy_habit_of(int kind);
const PeHabit *pe_enemy_habit_g4_upright(void);
const PeHabit *pe_enemy_habit_on_floor(int kind);   /* a zombie placed lying: it crawls */
const PeBody *pe_enemy_body_of(int kind);
const PeBody *pe_enemy_body_for(const Foe *f);
const PeBodyBox *pe_enemy_aya_body(void);
int pe_enemy_g_adult_react(Foe *f);
int pe_enemy_g_adult_back_off(Foe *f, int may);
void pe_enemy_g_adult_walk(Foe *f, int way);
/* G's first form (pe_re_enemy_g1_re2.c) */
int pe_enemy_g1_has(const Foe *f);                /* its pack has all of its moves: its own rules see to it */
void pe_enemy_g1_begin(Foe *f);
int pe_enemy_g1_step(Foe *f, int way, int may);   /* 1 when it has started an attack */
int pe_enemy_g1_death(Foe *f);
int pe_enemy_g4_step(Foe *f, int way, int may);   /* way: its way to Aya, off its facing */
void pe_enemy_elemental_hit(Foe *f);

/* What a hit leaves for some frames (pe_re_enemy_hits_re2.c): sparks, bursts, blood on the floor, grey, the adult G's
 * arm, the moth's wings */
void pe_enemy_hits_begin(Foe *f);
unsigned pe_enemy_hits_hurt(Foe *f);                         /* PE_RE2_HIT_*: the usual effects it stands in for */
void pe_enemy_hits_flinched(Foe *f);                         /* and had it flinch */
void pe_enemy_hits_landed(Foe *f, int damage);               /* its blow took life */
void pe_enemy_hits_wings(Foe *f, int how, int gone, uint32_t parts);   /* PE_RE2_BURN_* on the moth */
void pe_enemy_hits_arm(Foe *f, int move);                    /* the adult G starts that move of its arm's injury */
void pe_enemy_hits_step(Foe *f);
void pe_enemy_hits_place(Foe *f);
int pe_enemy_hits_grey(const Foe *f, uint8_t rgb[3]);        /* 1: its whole body is in that colour */
void pe_enemy_limbs_head_goes(Foe *f, int stamped);
int pe_enemy_limbs_head_rolls(const Foe *f);                 /* kicked off, and not come to rest */
