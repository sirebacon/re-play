/* The arms of G's last form (RE2's EM37.C): what each does every frame, in RE2's own units and numbers, and when
 * G (EM36.C) sends them. It holds no battle and draws nothing: the host gives it the arm's own moves, where
 * its seat is and where Aya stands, and plays what it asks for.
 *
 * An arm is four joints in a row along x. Its length (size[0], 0x1000 whole) is 0 while it is in. RE2's units
 * and axes: y grows down, a facing of 0 looks along +x and 4096 is a turn; 30 frames a second. */
#ifndef PE_ENEMY_ARM_RE2_H
#define PE_ENEMY_ARM_RE2_H

#include <stdint.h>
#include "pe_imp.h"
#include "pe_re_mount.h"

enum { PE_G_ARMS = 4, PE_G_ARM_JOINTS = 4, PE_G_ARM_WHOLE = 0x1000 };

/* What it does (Em37_mvNN), each with steps of its own */
enum {
    PE_G_ARM_IN,           /* mv00: in, waiting for G */
    PE_G_ARM_SWEEPS,       /* mv03: grows reared back, then sweeps down (move 7 or 8) */
    PE_G_ARM_RETRACTS,     /* mv06 */
    PE_G_ARM_BURSTS,       /* mv08: out of the wall as G comes, shaking, and back in */
    PE_G_ARM_GRIPS,        /* mv09: lashes out until its tip meets the tunnel, holds there and lets go */
    PE_G_ARM_WAVES,        /* mv0a */
    PE_G_ARM_HAULS,        /* mv0b: lashes out as PE_G_ARM_GRIPS as G lunges, and shortens as G comes up to its hold */
    PE_G_ARM_STABS,        /* mv0d: rises over Aya and stabs down (move 21 or 23) */
    PE_G_ARM_DIES,         /* mv0e: bursts out once more, falls, darkens and shrivels */
    PE_G_ARM_THRUSTS,      /* mv02: extends through move 9 to move 1, then retracts */
    PE_G_ARM_CURLS         /* mv0c: extends, curls with move 22 (0x16), then retracts */
};
/* Where its root is (Nemoto_no): on G's body at its seat, left where it is in the room, or on G's body at the
 * lower seat of the arms that come in with it */
enum { PE_G_ARM_SEATED, PE_G_ARM_STAYS, PE_G_ARM_SEATED_LOW };

typedef struct {
    void *ctx;
    unsigned (*rnd)(void *ctx);                    /* a byte, 0..255 */
    void (*sound)(void *ctx, int n);               /* Snd_se_enem: sound n of G's set; NULL: none */
    /* Esp_call: effect `bit` turned to `dir` at joint `joint`, `ofs` along its axes; NULL: none */
    void (*blood)(void *ctx, uint32_t bit, int dir, int joint, const int16_t ofs[3]);
    /* Pad_vib_set and _fade_set: motor 0 the small one, 1 the large; NULL: none */
    void (*shake)(void *ctx, int motor, int frames, int from, int to, int delay);
} PeGArmHost;

typedef struct {
    int aya_x, aya_z;      /* the room's */
    int touched;           /* one of its bodies met hers since the last frame */
    int aya_hurt;          /* she is still reeling from a blow (Damage_cnt) */
    int aya_alive, parent_alive;
} PeGArmView;

typedef struct {
    int no;                /* which arm (its seat), 0..3 */
    int act, step, seat;   /* PE_G_ARM_*, its step (Routine_2), and where its root is */
    int busy;              /* G sent it and it isn't back (Syoku_flg): G passes it over */
    int no_body;           /* its bodies meet nobody (Be_flg 2) */
    int gentle;            /* they put her out by no more than 100 a frame (Be_flg 0x100000) */
    int move, count, blend;            /* Move_no, Move_cnt, Hokan_flg */
    int32_t pos[3];        /* its root, in the room; the host puts it at its seat unless it stays */
    int16_t turn[3];       /* Cdir */
    int16_t root[3], joint[PE_G_ARM_JOINTS][3];   /* its pose: joint 0's place, and each joint's turn */
    int size[3];           /* its length, height and depth */
    int t0, t1, t2, t3, quake;
    int again;             /* the blow that landed met her still reeling from another (stabs) */
    int held, hold_x, hold_size;           /* hauling (EM37_SIZE_HOLD): sized along the room's own axes, as long as its
                                            * root is from hold_x (EF->Pos_x), hold_size of 4096 when 0x2000 short of it */
    uint8_t rgb[3];        /* 0x80 each: its picture's own colours */
} PeGArm;

void pe_g_arm_begin(PeGArm *a, int no);
/* It does `act` from its step `step` on (RE2 writes both at once); with -1 for `act`, the one under way */
void pe_g_arm_do(PeGArm *a, int act, int step);
/* One frame, with its own moves. The share of her 200 life the blow that landed takes, or 0 */
int pe_g_arm_step(PeGArm *a, const PeImpAnimation *moves, const PeGArmView *v, const PeGArmHost *h);
/* Its seat in the axes of G's part, from the seat of its own (PeReMount) */
void pe_g_arm_seat(const PeGArm *a, const int seat[3], int out[3]);

/* Its joints from its root, turned and lengthened: where its bodies are, and what its skin hangs on */
typedef struct { double m[3][3], t[3]; } PeGArmJoint;
void pe_g_arm_joints(const PeGArm *a, PeGArmJoint out[PE_G_ARM_JOINTS]);
/* How its skin hangs on them */
extern const PeReBend pe_g_arm_bend;
/* A point of its model at rest, posed: bent along its joints, then sized along joint 0's axes; from its root */
void pe_g_arm_skin(const PeGArm *a, const PeGArmJoint j[PE_G_ARM_JOINTS], const double rest[3], double out[3]);

/* ---- G ---- */

/* The stage and frame of G's entrance (pe_g5_entrance) now: what it has its arms do */
void pe_g_arms_enter(PeGArm *arm[PE_G_ARMS], int stage, int frame);
/* A lunge (Em36_mv01): which arm goes when (a row of its table, picked as it starts), and what they do on frame
 * `frame` of the lunge, or of the rearing up after it */
int pe_g_arms_order(const PeGArmHost *h);
void pe_g_arms_lunge(PeGArm *arm[PE_G_ARMS], int order, int rears, int frame);
/* The row of attacks G picks from: `at` its choice as it starts to rest or back off, given her distance */
int pe_g_arms_row(int dist, const PeGArmHost *h);
/* As it rests or backs off: sends one arm that is in, at random, or none. That arm's number, or -1 */
int pe_g_arms_send(PeGArm *arm[PE_G_ARMS], int row, int dist, const PeGArmHost *h);
/* Dying: on every fourth frame of G's clip one more arm dies. That arm's number, or -1 */
int pe_g_arms_die(PeGArm *arm[PE_G_ARMS], int parent_count, const PeGArmHost *h);

#endif
