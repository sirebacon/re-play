#ifndef PE_RE_BATTLE_H
#define PE_RE_BATTLE_H

#include "pe_re_battle_rules.h"

struct PeReFinesseRule;

typedef enum {
    PE_RE_BATTLE_IDLE, PE_RE_BATTLE_STARTING, PE_RE_BATTLE_RUNNING,
    PE_RE_BATTLE_ENDING, PE_RE_BATTLE_GRACE
} PeReBattlePhase;

typedef enum {
    PE_RE_BATTLE_FOE_NONE, PE_RE_BATTLE_FOE_QUEUED, PE_RE_BATTLE_FOE_JOINED,
    PE_RE_BATTLE_FOE_DEAD, PE_RE_BATTLE_FOE_LEFT
} PeReBattleFoeState;

typedef struct {
    uint8_t slot;
    PeReBattleFoeState state;
    double x, z;
    int visible;
    struct { int known, goes_on; int16_t y, dir; uint16_t type; } stands;   /* how it stands now, by its game's own word */
} PeReBattleFoe;

typedef struct {
    double seconds, distance;
    int halve_on_repeat;
    int outside_pace; /* percent added to the field pace of whoever isn't in the fight; -100: they stand */
    /* A fight starts only once an enemy could take her: within its own reach, with her ahead of it. How near that is
     * for one placed so, in source units, and the turn either side of its facing; 0: contact as the rules have it.
     * NULL: a fight starts as she comes near. The mark over those that have seen her is the same either way. */
    int (*caught_reach)(unsigned kind, int behaviour, int *cone);
    int called_only;  /* a fight the player called for is with those called alone: the others keep where they are */
} PeReBattleSettings;

typedef struct {
    unsigned escapes;
    int frames;
    double distance;
} PeReBattleGrace;

typedef struct {
    PeReBattlePhase phase;
    const PeReBattleRules *rules;
    uint32_t stage, room;
    int floor;
    double aya_x, aya_z;
    int camera;
    PeReBattleFoe foe[PE_RE_ENEMIES_MAX]; /* indexed by room slot */
    uint8_t initial_slots[PE_RE_ENEMIES_MAX]; /* first roster, in join order */
    int initial_count;
    int joined;
    unsigned alert[PE_RE_ENEMIES_MAX];
    uint32_t field_ready, pending_actors;
    unsigned victory_left;
    uint32_t field_generation[PE_RE_ENEMIES_MAX];
    uint8_t field_kind[PE_RE_ENEMIES_MAX], field_flag[PE_RE_ENEMIES_MAX];
    unsigned investigating[PE_RE_ENEMIES_MAX];
    double sound_x, sound_z;
    int sound_pending;
    int (*reachable)(double x, double z, double target_x, double target_z);
    uint8_t waiting[PE_RE_ENEMIES_MAX];
    int waiting_count;
    PeReBattleSettings settings;
    PeReBattleGrace grace[PE_RE_ENEMIES_MAX];
    int grace_frames; /* longest active grace remaining */
    int boss_fight;
    unsigned join_wait;         /* steps till the next of the crowd may join (rules->takes_turns) */
    int closed;                 /* nobody else joins this one (settings.called_only) */
    uint32_t adding;            /* the slots the player brings into it herself, on the next running step */
    PeReBossFight boss;
    uint8_t called[PE_RE_ENEMIES_MAX];   /* the player's own call for a fight: whom, the nearest first */
    int called_count, called_left;       /* and the field ticks it still stands */
    uint32_t waits;                      /* the slots that stay where they are: they can't come to take her */
    uint32_t strikers, struck;           /* the slots that strike in the room by themselves, and those whose blow landed */
    uint32_t may_strike;                 /* out: those whose blow would start a fight */
    /* Who is played moves quietly in the field (pe_re_finesse.h, quiet steps): those near notice her nearer and more
     * slowly before a fight. NULL: as anyone. Those already in a fight, or hearing a shot, notice as ever. */
    const struct PeReFinesseRule *quiet;
} PeReBattle;

typedef enum {
    PE_RE_BATTLE_EV_NONE, PE_RE_BATTLE_EV_JOIN, PE_RE_BATTLE_EV_CAMERA, PE_RE_BATTLE_EV_END
} PeReBattleEventKind;
typedef struct { PeReBattleEventKind kind; uint8_t slot; int camera; } PeReBattleEvent;

/* Initialize before use to set the grace defaults. The adapter may override settings from F1. */
void pe_re_battle_init(PeReBattle *);
/* A new session's director: no battle, grace, alert or room of the one before; the settings stay
 * (they are the player's, set from F1). */
void pe_re_battle_reset(PeReBattle *);
/* Advance only on free field ticks. The return mask marks investigating
 * or approaching enemies. field_ready is the subset eligible to start combat. */
uint32_t pe_re_battle_field(PeReBattle *, const PeReSession *, const PeReBattleRules *,
                            const PeReEnemyPlacement *, int count, double x, double z, int floor);

/* The player calls these for a fight now (pe_re_battle_call.h), whatever grace they have: field_ready is them alone
 * for the next moments, and the battle that begins on the first takes the rest with it. */
void pe_re_battle_call(PeReBattle *, const uint8_t *slots, int count);
int pe_re_battle_called(const PeReBattle *);
/* And these into the fight that is on, on its next running step: near or not, closed to the others or not, and without
 * the crowd's wait. No more than it has room for (pe_re_battle_spare: 0 in a boss's fight, and in none). */
void pe_re_battle_add(PeReBattle *, const uint8_t *slots, int count);
int pe_re_battle_spare(const PeReBattle *);
/* 1 for one of the room that is no part of the fight yet and may still be */
int pe_re_battle_outside(const PeReBattle *, uint8_t slot);

/* A zero-initialized director is also usable with grace disabled. The lead is already selected by the encounter adapter.
 * Visibility affects targeting. Ordinary joins use distance and the optional reachability check. */
int pe_re_battle_begin(PeReBattle *, PeReSession *, const PeReBattleRules *,
                       const PeReEnemyPlacement *lead, int (*in_view)(const PeReEnemyPlacement *));
/* Drive once per frame, including during field grace. The visibility callback uses the
 * current backdrop. A JOIN is committed only when there is room for its event. */
int pe_re_battle_step(PeReBattle *, PeReSession *, double aya_x, double aya_z, int time_runs,
                      int (*in_view)(const PeReEnemyPlacement *), PeReBattleEvent *, int max);
/* A shot is sampled on the next running tick. A rejected actor stays in the field
 * for the rest of the encounter and must never count as a defeat. */
void pe_re_battle_noise(PeReBattle *, double x, double z);
/* A pending actor occupies capacity but stays field-owned until confirmed. */
int pe_re_battle_handoff(PeReBattle *, uint8_t slot, int ready);
int pe_re_battle_reject(PeReBattle *, uint8_t slot);
void pe_re_battle_foe_moved(PeReBattle *, uint8_t slot, double x, double z);
/* One that doesn't stand as its room placed it any more (off its wall, or on another): its height, facing and Type word,
 * kept when she gets away from it. `goes_on`: its room takes it up as it is, not as one just placed. */
/* One that has died here stays lying in the room: 1, and its place there is where it fell */
int pe_re_battle_leaves_body(const PeReBattle *, PeReSession *, uint8_t slot);
void pe_re_battle_foe_stands(PeReBattle *, uint8_t slot, int y, int dir, unsigned type, int goes_on);
/* 1 when this marked a joined foe dead (its kill counts once), else 0 */
int pe_re_battle_foe_died(PeReBattle *, uint8_t slot);
/* On escape, retain survivors' room positions and start their individual grace periods. */
void pe_re_battle_end(PeReBattle *, PeReSession *, int escaped);
/* Global gate allows other foes during grace. Use the slot gate when choosing a lead. */
int pe_re_battle_encounter_allowed(const PeReBattle *);
int pe_re_battle_encounter_allowed_for(const PeReBattle *, const PeReSession *, uint8_t slot);
/* Live joined slots, visible first and then by distance to Aya. Writes at most max slots. */
int pe_re_battle_target_order(const PeReBattle *, uint8_t *slots, int max);

typedef struct { double x, z; } PeReBattlePoint;
typedef struct { PeReBattlePoint min, max; } PeReBattleBounds;

/* Room bounds relative to Aya at battle start, in room units. Host bounds and zone clearance
 * use host units. Returns 1 if the scaled room fits beside the zones. */
int pe_re_battle_anchor(PeReBattleBounds room, PeReBattleBounds host, PeReBattleBounds zones,
                        double scale, double clearance, PeReBattlePoint *out);
PeReBattlePoint pe_re_battle_to_host(PeReBattlePoint room, PeReBattlePoint origin,
                                    PeReBattlePoint anchor, double scale);
PeReBattlePoint pe_re_battle_to_room(PeReBattlePoint host, PeReBattlePoint origin,
                                    PeReBattlePoint anchor, double scale);

/* Room units per host unit (k). In the field it follows the player's size setting (percent):
 * size 200 makes the room twice as big around her. Battles always use size 100's k (S5, D16):
 * weapon ranges, foe reach and positions are in host units, so a battle plays the same at every
 * size. Clamped to 1..40; 0 if the heights aren't known. */
double pe_re_battle_room_scale(double person_height, double player_height, int size_percent, int in_battle);

#endif
