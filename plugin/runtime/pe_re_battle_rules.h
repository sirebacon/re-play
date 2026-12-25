#ifndef PE_RE_BATTLE_RULES_H
#define PE_RE_BATTLE_RULES_H

#include "pe_re_session.h"

struct PeReMount;

typedef struct {
    PeReEnemyPlacement lead;
    int effect;
    int needs_choice; /* The adapter may ask about the canister. */
} PeReBossFight;

typedef struct { const char *name; unsigned move; } PeReBattleClip;
typedef struct PeReBattleRules {
    const char *game;
    int max_foes;
    double floor_height;
    /* Source units and running simulation ticks. Zero alert radius means contact only. */
    double alert_radius;
    double pursuit_radius; /* during a fight the others walk only within this of her; 0: whoever would in the field */
    unsigned alert_ticks;
    unsigned attack_gap; /* running ticks between independent attack starts */
    unsigned victory_ticks; /* ordinary field encounters only, zero disables */
    double hearing_radius;
    unsigned investigate_ticks;
    /* Optional per-placement tuning. Providers may adjust the defaults. */
    void (*awareness)(const PeReEnemyPlacement *, unsigned *delay, double *hearing);
    void (*heard)(PeReSession *, const PeReEnemyPlacement *);
    int (*combatant)(const PeReSession *, const PeReEnemyPlacement *);
    int (*pursues)(const PeReSession *, const PeReEnemyPlacement *);
    double (*encounter_radius)(const PeReSession *);
    int (*boss)(const PeReSession *, PeReBossFight *);
    int (*joins_boss)(const PeReSession *, const PeReBossFight *, const PeReEnemyPlacement *);
    void (*chase_step)(PeReSession *, PeReEnemyPlacement *, int, double x, double z, int floor);

    /* ---- what rides on what (pe_re_mount.h): RE2's G arms on G's last form; NULL: nothing does ---- */
    const struct PeReMount *mounts;
    unsigned nmounts;

    /* ---- the room's own rules, for a host that has the room and no session (pe_trip_result.h) ---- */
    /* a scene's foe: it fights only riding on one that does (pe_re_mount_seat). NULL: none is */
    int (*scene_only)(const PeReEnemyPlacement *foe);
    /* a foe with no defeat flag of its own that fights only at a lead's side (RE2's G young beside its
     * adult): `lead` NULL asks whether `foe` is one at all, else whether it is this lead's. NULL: none is */
    int (*at_side)(unsigned stage, unsigned room, const PeReEnemyPlacement *lead, const PeReEnemyPlacement *foe);
    /* a foe that walks up to her in the field and starts a fight. NULL: none does */
    int (*approaches)(unsigned stage, unsigned room, const PeReEnemyPlacement *foe);
    /* Optional: moves a kind fights with that its pack doesn't have, by the names the enemy rules play them
     * by, from its own set of moves ("<asset>/own"): `n` of them, or NULL. */
    const PeReBattleClip *(*battle_clips)(unsigned kind, unsigned *n);
    /* a foe busy at something in the room when the fight starts (RE2's feeding zombie) that goes on with it
     * in the battle, as the room's move names it. NULL: none does */
    int (*keeps_room_move)(const PeReEnemyPlacement *foe);
    /* how near the one that reaches her comes before the fight starts and how far round it its group
     * gathers, in source units: 1, or 0 when the room has no such fights. `path_check`: the host can tell
     * whether a foe can walk to her */
    int (*approach_reach)(unsigned stage, unsigned room, int path_check, double *lead, double *group);
    /* the parts of the game a host's menu can turn battles off in (RE2's streets, police station, the
     * rest), each with its help line, and the part a room is in (under nzones). nzones 0: one part */
    const char *const *zone_names;
    const char *const *zone_help;
    unsigned nzones;
    unsigned (*zone)(unsigned stage, unsigned room);

    /* The classes of the room's walls (bits of a collision entry's Id, pe_re_walls.h) that a gun's line
     * of fire stops at, and that a flying round (a launcher's, a rocket) bursts in. Zero: none. */
    unsigned shot_walls;
    unsigned round_walls;

    /* What the story's own fights (those `boss` names) keep whatever the player's menus say: bits of
     * PE_RE_BOSS_RULE_*. Zero: a boss fight is like any other. */
    unsigned boss_rules;
} PeReBattleRules;

/* A boss fight starts even with battles turned off (the story goes on only once it is won) */
#define PE_RE_BOSS_RULE_ALWAYS_FIGHTS 1u
/* She can't run from a boss fight: the game's own "can't escape" answer */
#define PE_RE_BOSS_RULE_NO_RUNNING 2u

/* The boss rules of a game's battles (0 when it has none, or no battle rules) */
unsigned pe_re_battle_boss_rules(const char *game);

const PeReBattleRules *pe_re_battle_lookup(const PeReBattleRules *const *providers, size_t count, const char *game);
const PeReBattleRules *pe_re_battle_rules(const char *game);

#endif
