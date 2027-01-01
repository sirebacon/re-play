/* Two bodies moved by one hold: the one that takes her and Aya each follow a path recorded with their clips, laid from
 * one point they share. A pair's paths are read once, as the hold begins; a frame is then a lookup. Any source game's
 * hold can be put so: its moves are data (PePairMoves), its paths the source's units. */
#ifndef PE_ENEMY_PAIR_H
#define PE_ENEMY_PAIR_H
#include <stdint.h>

enum { PE_PAIR_TAKES, PE_PAIR_HOLDS, PE_PAIR_PARTS, PE_PAIR_AFTER, PE_PAIR_STEPS };
enum { PE_PAIR_NONE = 0xFF, PE_PAIR_FRAMES = 256 };
/* The moves of each step: the holder's, and hers taken from the front and from behind; PE_PAIR_NONE: none */
typedef struct { unsigned char own[PE_PAIR_STEPS], her[2][PE_PAIR_STEPS]; } PePairMoves;

/* A path: its steps' frames end to end, each ahead of the shared point and to its side */
typedef struct { short at[PE_PAIR_FRAMES][2]; short from[PE_PAIR_STEPS], frames[PE_PAIR_STEPS]; int used; } PePairPath;
void pe_pair_clear(PePairPath *p);
/* `travel`: x, y, z a frame, as PeImpMove.speed. 0, or -1 when it doesn't fit (the step then has none) */
int pe_pair_add(PePairPath *p, int step, const int16_t *travel, int frames);
/* 1 and where it is on that frame (its last from then on); 0 when the path has no such step */
int pe_pair_at(const PePairPath *p, int step, int frame, double out[2]);
/* The same in the fight: from the shared point, with the holder facing `facing` (4096 a turn), `per` units to one there */
void pe_pair_lay(const double at[2], int facing, double per, double out[2]);
/* Its place `age` frames on when its steps follow one another: 1 with the step and its frame; 0 past the last, which it stays on */
int pe_pair_by_age(const PePairPath *p, int age, int *step, int *frame);

/* A blow that has her go through a move of its own with it, as a boss's that kills her. Frames `from`..from+frames-1 of a
 * move (0 frames: to its end); a move PE_PAIR_NONE is no more of them. */
typedef struct { unsigned char move; short from, frames; } PePairPart;
enum { PE_PAIR_PARTS_MOST = 3 };
typedef struct {
    PePairPart own[PE_PAIR_PARTS_MOST], her[PE_PAIR_PARTS_MOST];
    unsigned char lead;        /* its frame is this far ahead of hers */
    unsigned char runs_on;     /* the blow is own[0] itself, and goes on from the frame it landed on */
    unsigned char faces;       /* it turns to her as it begins */
    unsigned char same_way;    /* she faces the way it does, not it */
    unsigned char again;       /* the shared point is set again as this one of its moves begins (0: never) */
    unsigned char stays;       /* its last move goes round where the one before left it */
    unsigned char loops;       /* its last move goes round, along its path */
    /* her path begins this many frames in: until then she is pulled this much a frame to a place off its own */
    unsigned char waits;
    short pull, pull_to[2];
    unsigned char draws;       /* for her first frames she is drawn half of what is left to the shared point */
    /* then she is thrown, by a move's own travel, turned by this from the way it faces: as she lives, or dies */
    unsigned char thrown, half_more[2];
    short thrown_frames[2], thrown_turn[2];
} PePairKill;
/* A frame of that throw: what its travel moves her. 1, or 0 when it is over */
int pe_pair_thrown(const int16_t *travel, int frames, int half_more, int frame, double out[2]);
/* `at` moved `by` nearer `to`, no farther (a `by` of 0: half the way) */
void pe_pair_nearer(double at[2], const double to[2], double by);
/* Which side of her (Cdir_ck): both ways counted alike, she faces within a quarter turn of `facing`, so what faces
 * that way at her has her back */
static inline int pe_pair_along(int her_way, int facing) { return ((her_way - facing + 0x400) & 0xFFF) < 0x800; }

#endif
