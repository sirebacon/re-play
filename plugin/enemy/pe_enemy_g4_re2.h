/* RE2's G in its fourth form (EM34.C) on the two ledges of its room: which spots up there it faces, the jumps up, across
 * and down, and when it takes them. RE-Play's own code, no RE2 code copied; the numbers are the routines' own.
 *
 * RE2's units, 30 frames a second, 4096 to a circle (0 faces +x, as Direction_ck gives it). Heights here grow upward:
 * a ledge stands PE_G4_LEDGE above the floor. */
#ifndef PE_ENEMY_G4_RE2_H
#define PE_ENEMY_G4_RE2_H

enum {
    PE_G4_LEDGE = 3600,      /* the ledges' height (Ground -3600) */
    PE_G4_UPS = 4,           /* the spots up on a ledge in each half of the room (Em34_mv10_pos) */
    PE_G4_DOWNS = 8,         /* the spots on the floor in each half (Em34_mv10_downpos) */
    PE_G4_UP_CONE = 0x270,   /* a spot counts once it is within this of its facing */
};

/* ---- Em34_pos_set: the spots, each frame ---- */

typedef struct {
    int ups, up[PE_G4_UPS];  /* the ledge spots it faces, by their number in the table */
    int down;                /* the floor spot nearest her */
} PeG4Spots;

void pe_g4_up_spot(int n, int out[2]);      /* spot n (0 to 7) up on a ledge: x, z */
void pe_g4_down_spot(int n, int out[2]);    /* spot n (0 to 15) on the floor: x, z */
/* `pos` its x z, `dir` its facing, `her` her x z, `on_ledge` whether it stands up on one; `pick` RE2's coin for which
 * half of the room (0 or 1): below x -15000 it is the first, above -11800 the second. From a ledge it faces the other
 * half's spots. */
void pe_g4_spots(PeG4Spots *s, const int pos[2], int dir, const int her[2], int on_ledge, int pick);

/* The spot a jump up or across goes to: one of those it faces, by `rnd` (Em34_mv10's Timer2). -1: none */
int pe_g4_jump_spot(const PeG4Spots *s, int rnd);
/* The floor spot a jump down goes to (Em34_mv0b's fifth way): three to five on round from the one nearest her, `rnd`
 * picking which */
int pe_g4_drop_spot(const PeG4Spots *s, int rnd);

/* ---- Em34_mv03_br: when it goes up, across or down ---- */

enum {
    PE_G4_STAYS,             /* nothing of the ledges this frame */
    PE_G4_UP,                /* up to a ledge (routine 16) */
    PE_G4_ACROSS,            /* from its ledge to the other (routine 17) */
    PE_G4_POUNCE,            /* its jump at her (Em34_mv05) */
    PE_G4_DOWN,              /* down beside her (Em34_mv0b, its fifth way) */
};

typedef struct {
    int on_ledge;
    int etc_timer, up_cnt, jump_num;  /* RE2's counts of the same names */
    int rest;                         /* J_timer0: frames until it may go up again */
} PeG4Ledge;

typedef struct {
    PeG4Spots spots;
    int off0, off1, off2;    /* Goto00_ck at her, 1524, 712 and 0x338 wide: 0 once she is within it */
    int dist;                /* to her */
    int sees;                /* nothing stands between them (Status_flg 0x800, Root_ck) */
    int stays_down;          /* its Type 3 room has no ledges to go up to */
} PeG4LedgeView;

/* A frame it is free to choose, off a ledge after it found no blow to start: PE_G4_*. `rnd` gives RE2's random byte. */
int pe_g4_ledge_choose(PeG4Ledge *l, const PeG4LedgeView *v, int (*rnd)(void));
/* It jumps at her (Em34_mv05 starts again from no Etc_timer); off a ledge Up_cnt counts the jumps (routine 5 chosen
 * in the floor's branch). pe_g4_ledge_choose leaves them to this, so a jump it chose that the fight's pace holds back
 * is counted once, when it comes. */
static inline void pe_g4_ledge_pounced(PeG4Ledge *l) { l->up_cnt += !l->on_ledge, l->etc_timer = 0; }
/* It jumps up or across (Em34_mv10 starts again from no Up_cnt or Etc_timer) */
static inline void pe_g4_ledge_jumps(PeG4Ledge *l) { l->up_cnt = 0, l->etc_timer = 0; }
/* Em34_mv06, once it lands: up on a ledge or not by the ground, 90 frames before it may go up again */
void pe_g4_ledge_landed(PeG4Ledge *l, int ground);
/* Each frame (EM_MAIN's J_timer0) */
static inline void pe_g4_ledge_frame(PeG4Ledge *l) { if (l->rest > 0) l->rest--; }

/* ---- the jumps ---- */

enum {
    PE_G4_WINDS_UP,          /* its wind-up clip: move 6 up or across, move 19 down */
    PE_G4_RISES,             /* move 13 (up, across) */
    PE_G4_FALLS,             /* move 14 (up, across) */
    PE_G4_LANDS,             /* move 15 (up, across: Em34_mv06) or 20 (down) */
    PE_G4_LANDED,            /* its landing is over */
};

typedef struct {
    int way;                 /* PE_G4_UP, PE_G4_ACROSS or PE_G4_DOWN */
    int phase, frame;        /* PE_G4_*, and the frames of its wind-up */
    int to[2];               /* the spot */
    int rise, spd_y, jyu;    /* its height above the floor, its rise speed (up negative) and its growth (Jyu) */
    int left;                /* up and across: frames it still closes on the spot (Timer3) */
    int spd[2], slow[2];     /* down: its speed along the floor, and the change a frame once it lands (Timer0, Timer1) */
} PeG4Jump;

typedef struct {
    int go[2];               /* its step along the floor this frame */
    int clip;                /* a clip to start: PE_G4_RISES, PE_G4_FALLS, PE_G4_LANDS; -1 none */
    int off;                 /* it leaves the ground this frame */
    int landed;              /* it touched down this frame */
} PeG4JumpStep;

/* From `rise` (0 on the floor, PE_G4_LEDGE on a ledge) to spot `to` */
void pe_g4_jump_begin(PeG4Jump *j, int way, const int to[2], int rise);
/* One frame: `pos` its x z, `wound_up` its wind-up clip just ended, `landing_done` its landing clip just ended,
 * `ground` the floor's height under it */
PeG4JumpStep pe_g4_jump_step(PeG4Jump *j, const int pos[2], int wound_up, int landing_done, int ground);

#endif
