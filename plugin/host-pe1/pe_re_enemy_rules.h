#ifndef PE_RE_ENEMY_RULES_H
#define PE_RE_ENEMY_RULES_H
/* RE2's enemies fight by RE2's rules, through the game's enemy_control service (pe_re_enemy_rules.c). */
#include "pe_re_mount.h"
#include "re_play_api.h"

/* Optional per-game battle enemy rules vtable. Games other than RE2 register their own ops via
 * pe_re_enemy_rules_register() (and their own PeEnemyController via PE_ENEMY_CONTROL). Any NULL
 * callback safely defaults to a no-op / 0. RE2's built-in implementation runs when no custom ops
 * are registered for the active room's game id. */
typedef struct PeReEnemyRulesOps {
    void (*battle)(const PeReRoomEvent *room, int boss_effect);
    void (*taken)(int slot, const PeReFieldBlow *blow);
    void (*joins)(const PeReEnemyPlacement *e);
    int (*unhurt)(int foe);
    int (*walled)(int foe);
    int (*dying)(int foe);
    int (*beaten)(int foe);
    int (*reach)(unsigned kind, int behaviour, int *cone);
    int (*grab)(unsigned kind, int behaviour, int *cone);
    int (*canister_detonated)(void);
    void (*fled)(int foe);
} PeReEnemyRulesOps;

/* Register or unregister battle enemy rules for a game id (e.g. "pe2"). 0 on ok, -1 if invalid/full. */
int pe_re_enemy_rules_register(const char *game, const PeReEnemyRulesOps *ops);
void pe_re_enemy_rules_unregister(const char *game);

/* In init: 0, or -1 (the game has no enemy_control, or no room for another controller). */
int pe_re_enemy_rules_install(void);
/* The room battle about to start (the director): the placements it stands in for, and the scripted
 * boss's finish (PE_RE_BOSS_*). */
void pe_re_enemy_rules_battle(const PeReRoomEvent *room, int boss_effect);
/* One of the room's joins the fight under way (the director), before its first frame in it */
void pe_re_enemy_rules_joins(const PeReEnemyPlacement *e);
/* 1 when foe number `foe` can't be hurt: it rides on another one (pe_re_mount.h), or is a boss playing its death */
int pe_re_enemy_rules_unhurt(int foe);
/* 1 when a wall hides foe number `foe` from Aya's gun: she can't aim at it, and nothing points to it */
int pe_re_enemy_rules_walled(int foe);
/* It is falling dead or in two, and can't be hurt or aimed at. */
int pe_re_enemy_rules_dying(int foe);
int pe_re_enemy_rules_beaten(int foe);
/* Something thrown hits it: it goes down, is out of the fight (walled: no target) for a while, and gets up. 1, or 0 when
 * that does nothing to it now */
int pe_re_enemy_rules_knock(int foe);
int pe_re_enemy_rules_foe_of(const void *object);                       /* the foe drawn by that render object, -1 none */
int pe_re_enemy_rules_where(int foe, double *x, double *z);             /* 1 and its place, while it lives */
int pe_re_enemy_rules_seen(int foe, double *x, double *z);              /* and where it is drawn: a mark over it goes there */
int pe_re_enemy_rules_player_free(void);                                /* nothing holds her, or knocks her about */
/* The fight ended with the player running, and foe number `foe` lives: its wounds stay with it until she leaves the room */
void pe_re_enemy_rules_fled(int foe);     /* dead but for its twitching: beaten, if the fight ends now */
/* How near one of `kind`, placed with `behaviour`, takes her (RE2 units; 0: its rules give no one distance), and the turn
 * either side of its facing she must be in for it */
int pe_re_enemy_rules_reach(unsigned kind, int behaviour, int *cone);
/* The same, for a fight that starts with her taken: a zombie's is where it has her in the room */
int pe_re_enemy_rules_grab(unsigned kind, int behaviour, int *cone);
/* The battle about to start (after pe_re_enemy_rules_battle) began with the enemy of room slot `slot` reaching her: a
 * zombie has hold of her from its first frame, and `blow`, the one that landed in the room (NULL: none), lands then */
void pe_re_enemy_rules_taken(int slot, const PeReFieldBlow *blow);
/* The last battle's boss went up with the alligator's gas canister */
int pe_re_enemy_rules_canister_detonated(void);
/* Each battle frame of a fight she can't run from: its standing foes answer Run as PE's own bosses do
 * ("can't escape") */
void pe_re_enemy_rules_no_running(void);
#endif
