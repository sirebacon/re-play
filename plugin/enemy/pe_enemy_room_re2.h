/* What RE2's enemies do to the player in the room itself, for fights that start only once one of them has hit her: when
 * each strikes, how it moves as it does, and what of it hits (EM22.C, EM24.C, EM25.C, EM28.C, EM2A.C, EM2E.C; a
 * reference only, no RE2 code copied). A strike can miss, and one that does starts nothing. The numbers are the
 * routines' own. The dog, the crow and G's young have their own rules (pe_enemy_dog_re2.h, pe_enemy_grip_re2.h).
 *
 * The host walks the enemy to her while `does` is PE_RE2_ROOM_WALKS, and otherwise asks each frame what it does
 * (pe_re2_room_step), plays that, and asks whether it hit (pe_re2_room_hits). RE2's units, 30 frames a second, 4096 to
 * a circle (0 faces +x, a turn's sign as RE2's Cdir_y), its player's life of 200. */
#ifndef PE_ENEMY_ROOM_RE2_H
#define PE_ENEMY_ROOM_RE2_H

#include "pe_enemy_jump.h"

enum { PE_RE2_ROOM_WALKS, PE_RE2_ROOM_LEADS, PE_RE2_ROOM_STRIKES, PE_RE2_ROOM_LEAPS, PE_RE2_ROOM_TURNS, PE_RE2_ROOM_CHARGES,
       PE_RE2_ROOM_BACKS, PE_RE2_ROOM_SPITS, PE_RE2_ROOM_WAITS };
enum { PE_RE2_ROOM_PARTS = 4 };

typedef struct {
    int kind;
    int does, at;                    /* PE_RE2_ROOM_*, and the step of it */
    int strike;                      /* which, of its table */
    int plan, planned;               /* a licker's walk (its Routine_1) and the frames it has walked it */
    int rest, wait[4], timer;        /* frames before it may strike again, or by one blow (Mr. X's) */
    int hit;                         /* this strike has */
    int parts;                       /* frames its parts have been followed */
    double was[2];                   /* where the one that swings was */
    PeJumpState jump;
} PeRe2Room;

typedef struct {
    int dist, bearing;               /* her distance, and how far off its facing she is (signed) */
    int life;                        /* hers */
    int may;                         /* she can be struck now, and it may start on her */
    int stopped;                     /* a wall or another enemy stopped it last frame */
    int tongue_out;                  /* another licker's tongue is */
    int walk_frames;                 /* how long its walk clip is (its move 1) */
    double x, z, her_x, her_z;
    /* a part of its body as it stands: 1 when known */
    int (*part)(void *ctx, int part, double out[2]);
    void *ctx;
    int (*rnd)(void);                /* RE2's random byte */
} PeRe2RoomView;

typedef struct {
    int clip, back;                  /* the move it plays this frame, backwards; -1 its walk (the host's) */
    int hold;                        /* that move held at this frame, -1 none */
    int turn;                        /* it turns by this first */
    int travels;                     /* the clip's own travel carries it */
    int ahead;                       /* or this far along its facing */
    int rise;                        /* it is this far up */
    int sound;                       /* one of its own sounds, -1 none */
    int tongue;                      /* a licker's tongue goes out */
    /* a spit leaves it: the effect it is (Esp_call's bit, 0 none), from this part of it and so far off that, the way it
     * faces. Whether it hits is the effect's own to say. */
    unsigned spit;
    int spit_part, spit_ofs[3];
} PeRe2RoomStep;

/* `move` 9 of a plant is its hold. `floor`: the least it leaves her; `turn`: hit or not, it turns by this as it ends */
typedef struct { int move, damage, floor, turn; } PeRe2RoomHit;

/* The move a kind's spit is, and so the blow one that hits is (EM25 11; a plant's is its still pose) */
int pe_re2_room_spit_move(int kind);

/* Whether one of `kind` strikes in the room by these rules */
int pe_re2_room_kind(int kind);
void pe_re2_room_begin(PeRe2Room *r, int kind);
/* A frame of it, `count` the frame of its clip shown last. While it walks the answer's clip is -1. */
PeRe2RoomStep pe_re2_room_step(PeRe2Room *r, const PeRe2RoomView *v);
/* Once that frame is played: `count` RE2's Move_cnt after it (0 as the clip ended, with `ended`), `marked` whether the
 * frame shown is one the clip marks as hitting. 1 when it hit her. */
int pe_re2_room_hits(PeRe2Room *r, const PeRe2RoomView *v, int count, int ended, int marked, PeRe2RoomHit *out);

/* its tongue is out (a licker's) */
int pe_re2_room_tongue(const PeRe2Room *r);
/* EM_SUB.C Goto00 and Goto00_ck: the turn of `step` toward her, 0 once she is within it; and whether any is left */
int pe_re2_room_turn(int bearing, int step);
int pe_re2_room_off(int bearing, int step);

/* Mr. X's choice (EM2A.C Em2a_mv01_br): his next blow's move, or -1. `wait`: frames before each may come again. `roll`
 * 0 to 31. */
enum { PE_RE2_X_PUNCH, PE_RE2_X_SWING, PE_RE2_X_GRAB, PE_RE2_X_LONG };
int pe_re2_mr_x_choose(const int wait[4], int dist, int bearing, int life, int roll);

#endif
