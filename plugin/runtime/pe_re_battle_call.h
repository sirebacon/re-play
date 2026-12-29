#ifndef PE_RE_BATTLE_CALL_H
#define PE_RE_BATTLE_CALL_H
/* The player starts a fight before an enemy reaches her: a tap of the ready button calls the nearest enemy
 * she can see and shoot at, holding it calls all of them. */
#include "pe_re_battle.h"

enum {
    PE_RE_CALL_HOLD = 30,      /* vertical blanks the button is held for everyone in view */
    PE_RE_CALL_SHOW = 8,       /* and from when those it would call are marked: a tap marks nobody */
    PE_RE_CALL_PICK = 18,      /* where she chooses them (pe_re_battle_pick.h): from when that begins */
};

typedef enum { PE_RE_CALL_NONE, PE_RE_CALL_NEAREST, PE_RE_CALL_ALL } PeReCallWish;
typedef struct {
    int held;                  /* vertical blanks */
    int spent;                 /* this press is done with, or was never for this: let go first */
} PeReCall;

/* One room frame, `blanks` long. `free`: she is the player's to move now. */
PeReCallWish pe_re_call_step(PeReCall *, int down, int free, int blanks);
/* 1 while the button is held long enough to mark those a hold would call */
int pe_re_call_shows(const PeReCall *);

/* 1 once in a press, when it has been held long enough to choose; the press is spent on that */
int pe_re_call_picks(PeReCall *);

/* What the caller knows of the room: whether an enemy is in the picture, and whether a shot from her gets to it */
typedef struct {
    int (*seen)(const PeReEnemyPlacement *);
    int (*shot_clear)(double x, double z, const PeReEnemyPlacement *);
} PeReCallSight;
/* Whether a shot from (x, z), her floor at height `y`, reaches the enemy past the room's walls of class `att` (what
 * stops a gun: PeReBattleRules.shot_walls). No room or no class: nothing is in the way. */
int pe_re_call_shot_clear(const PeRe2RoomCollision *room, unsigned att, double x, int y, double z, const PeReEnemyPlacement *);
/* The enemies she could call from (x, z), nearest first: up to `max` slots, and `callable` no more than a fight takes. */
int pe_re_battle_in_sight(const PeReBattle *, const PeReSession *, const PeReBattleRules *,
                          const PeReEnemyPlacement *, int count, double x, double z, int floor,
                          const PeReCallSight *, uint8_t *slots, int max);
int pe_re_battle_callable(const PeReBattle *, const PeReSession *, const PeReBattleRules *,
                          const PeReEnemyPlacement *, int count, double x, double z, int floor,
                          const PeReCallSight *, uint8_t *slots, int max);
/* The same while a fight is on: those she could bring into it (pe_re_battle_add), also when it has no room for all */
int pe_re_battle_addable(const PeReBattle *, const PeReSession *, const PeReEnemyPlacement *, int count, double x, double z,
                         const PeReCallSight *, uint8_t *slots, int max);
#endif
