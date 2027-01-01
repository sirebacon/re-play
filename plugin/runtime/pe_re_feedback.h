/* What a battle does to the player besides her clips: the sounds, blood and pad shakes a game starts
 * when a hold takes her, each time a blow or a bite lands on her, and as it knocks her down or kills her.
 * Each source game brings its own cues (by state, the enemy's kind and its blow, and when: as the state
 * begins, at a frame of it, or with each blow landing in it); the rest is shared: picking the cues due
 * on a frame once each, and the pad's two motors stepping through their requests. RE-Play's own code;
 * RE2's cues follow its enemy routines for the player (EM10, EM22, EM2A, EM2B, PLAYER.C Pl_die). */
#ifndef PE_RE_FEEDBACK_H
#define PE_RE_FEEDBACK_H

#include <stddef.h>
#include <stdint.h>

#include "re_play_api.h"

/* when: as the state begins, at a frame of it, with each blow landing in it; WALL: as she meets a wall she is
 * knocked into (memo.wall); CLEAR: at a frame of it, from the front, unless she met one by then */
enum { PE_RE_CUE_START, PE_RE_CUE_FRAME, PE_RE_CUE_HIT, PE_RE_CUE_WALL, PE_RE_CUE_CLEAR };
/* what; STOP: no later cue applies to the same state, enemy and blow (a game's kill with shakes of its
 * own stands in for the shakes of every death after it) */
enum { PE_RE_CUE_SOUND, PE_RE_CUE_SHAKE, PE_RE_CUE_BLOOD, PE_RE_CUE_STOP, PE_RE_CUE_ROOM_SOUND };
enum { PE_RE_MOTOR_SMALL, PE_RE_MOTOR_LARGE };

/* One cue. SOUND: sound effect `a` of the enemy's bank (`bank`, the game's own number for the set its
 * kind sounds from). SHAKE: motor `a` for `b` frames after a delay of `e`, from strength `c` to `d`
 * (0 to 255; the small motor is on or off). BLOOD: the game's effect `a` on part `c` - 1 of her body (the
 * game's own numbering of its player's parts; 0 names none), moving with it as she falls (pe_re_ride.h); with
 * no part, or no host that knows where it is, at `b` game units above her feet; `off` from that part, ahead, down and
 * to her side the way she faces (the other way round when it is turned by what struck her: `about`), `dir` its way
 * in the room. ROOM_SOUND: the room's own
 * sound of code `a`, where she is. */
typedef struct PeReCue {
    int state;                              /* PE_RE_PLAYER_* */
    uint8_t lo, hi;                         /* the enemy's kinds; 0..0xFF any */
    int16_t blow;                           /* its blow, -1 any */
    uint8_t when;
    uint16_t at;                            /* PE_RE_CUE_FRAME, _CLEAR: the state's frame */
    uint8_t what;
    int16_t bank;
    int32_t a, b, c, d, e;
    int16_t off[3], dir;
    uint8_t about;
} PeReCue;

typedef struct PeReWeaponVib {
    uint8_t small_frames, large_frames, large_power;
    uint8_t fade_from, fade_to, fade_frames;
} PeReWeaponVib;

typedef struct PeReCueRules {
    const char *game;
    const PeReCue *cue;
    size_t cues;
    const PeReWeaponVib *(*weapon_vib)(int weapon_item);
} PeReCueRules;


/* What a game's cues remember of one battle: the state they last saw and how far into it, the blows
 * counted, which of a state's cues have run. Cleared at a battle's start. */
typedef struct PeReCueMemo {
    int state, kind, blow;
    unsigned frames, hits;
    int seen;
    unsigned wall;                          /* the caller's: 1 + the state's frame she met a wall on, 0 none */
} PeReCueMemo;

/* The cues due now for `st` from an enemy of `kind` (-1 unknown): up to `max` into out, the count. */
int pe_re_cues_due(const char *game, const PeRePlayerState *st, int kind, PeReCueMemo *memo,
                   const PeReCue **out, int max);

/* The pad's motors: requests started by cues, stepped once a frame. */
#define PE_RE_RUMBLE_REQS 16      /* RE2's longest kill asks for 10 on one motor */
typedef struct PeReRumble {
    struct PeReRumbleReq {
        int frames, delay;                  /* frames left; frames still to wait */
        int strength, step;                 /* in 1/256ths of a level of 0..255 */
    } req[2][PE_RE_RUMBLE_REQS];
} PeReRumble;

void pe_re_rumble_start(PeReRumble *r, int motor, int frames, int from, int to, int delay);
/* Start a game's recoil pad shake for `weapon_item` (returns 1 if the game has a profile for it). */
int pe_re_rumble_weapon(const char *game, PeReRumble *r, int weapon_item);
/* One frame: the strongest request on each motor (the small one 0 or 1, the large 0..255); 1 while
 * any runs. */
int pe_re_rumble_step(PeReRumble *r, int *small, int *large);
void pe_re_rumble_clear(PeReRumble *r);

#endif
