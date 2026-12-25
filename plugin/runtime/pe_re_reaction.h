/* The player's own clips for how she stands in a battle (re_play_api.h, PeRePlayerState): held by an
 * enemy, struggling, let go, killed while held, killed. Each source game brings its own rules (which
 * move set and which moves, by the enemy's kind and the side it took her from); the rest is shared:
 * playing a first clip once and then the next, looping or holding its last frame. A game with no rules
 * shows nothing, and the host keeps its own pose. Struck by a blow she lives through, she is knocked
 * about, knocked down (lying until she struggles up) or thrown, as the game's rules for that enemy and
 * blow say. RE-Play's own code; RE2's rules follow what its player and enemy routines play (PLAYER.C
 * Pl_die and its damage steps, each enemy's own routines for the player). */
#ifndef PE_RE_REACTION_H
#define PE_RE_REACTION_H

#include <stddef.h>
#include <stdint.h>

#include "pe_imp.h"
#include "re_play_api.h"

#define PE_RE_REACT_NONE 0xFFu
#define PE_RE_REACT_STEPS 6
#define PE_RE_REACT_ANY_BLOW (-1)

enum { PE_RE_REACT_FOE_SUB1, PE_RE_REACT_PLAYER_OWN };
enum { PE_RE_REACT_END_NONE, PE_RE_REACT_END_HOLD, PE_RE_REACT_END_LOOP };
/* A step's flags: from the player's own moves whatever the rule's set; she lies in it (over and over)
 * until she gets up (the game's down time, less for each struggle press); played at twice the speed; at
 * half the speed; from the room's own moves for the player (PeReReactFoe.room_moves), whatever the rule's
 * set; over and over for `to` frames in all; played backwards, from its last frame to its
 * first. */
enum { PE_RE_STEP_OWN = 1, PE_RE_STEP_LIE = 2, PE_RE_STEP_FAST = 4, PE_RE_STEP_SLOW = 8, PE_RE_STEP_ROOM = 16,
       PE_RE_STEP_REPEAT = 32, PE_RE_STEP_BACK = 64 };

/* One clip of a rule: its move, from frame `from` up to (not taking in) frame `to` (0: to its end), then
 * its last frame held `pause` frames more before the next step. A lying step plays the whole move. */
typedef struct PeReReactStep {
    uint8_t move;                           /* PE_RE_REACT_NONE ends the steps */
    uint8_t flags;
    uint8_t from, to, pause;
} PeReReactStep;

/* One state's clips: for enemies of kinds lo..hi (any kind for 0..0xFF) whose type word, masked with
 * type_mask, is type_is, and (blow, PE_RE_REACT_ANY_BLOW for any) whose blow it was; from the enemy's
 * second sub move set (handed to the player, as a grab hands it) or the player's own moves. The steps
 * play one after another, [0] from the front, [1] from behind, and then `end`: the last over and over,
 * its last frame held, or nothing more (the host's own pose comes back). A lying step lasts the game's
 * down time less down_press frames a struggle press. */
/* How she moves while a rule plays, per side as its steps: a speed in the source game's units a frame,
 * along her own facing (+ ahead, - back) or, with PE_RE_SLIDE_FOE, along the facing of the foe that
 * struck her. Each frame she moves by the speed, which then changes by `early` for the first
 * early_frames frames and by `late` after; a change that would take it past zero leaves it at zero.
 * She moves only in the rule's first `steps` steps, and with `frames` (not 0) only in its first that
 * many frames. A side with wall_steps meets a wall the host reports (PeRePlayerState.wall) only during
 * its first wall_steps steps: from then on it plays its `wall` steps instead, from their start, and
 * she moves no more. */
enum { PE_RE_SLIDE_FOE = 1,
       PE_RE_SLIDE_TOWARD = 2,       /* toward the foe's body (what it is a part of), as she stands when struck */
       PE_RE_SLIDE_HALVES = 4,       /* half the speed after each frame, in whole units (early and late unused) */
       PE_RE_SLIDE_THROWN = 8 };     /* the way the foe's blow throws her (the host knows it) */
typedef struct PeReReactSlide {
    int16_t speed, early, late;
    uint8_t early_frames, steps, frames, flags;
} PeReReactSlide;

typedef struct PeReReactRule {
    int state;
    uint8_t lo, hi;
    uint16_t type_mask, type_is;
    int16_t blow;
    uint8_t bank;
    PeReReactStep step[2][PE_RE_REACT_STEPS];
    uint8_t end;
    uint8_t down_press[2];                  /* per side, as step */
    PeReReactSlide slide[2];                /* all zero: she stays where she stood */
    uint8_t wall_steps[2];                  /* per side, as step; 0: no wall changes what she plays */
    PeReReactStep wall[2][PE_RE_REACT_STEPS];
    uint8_t fallback;                       /* 1: without its enemy's clips the next rule that fits is played */
    uint8_t wall_after;                     /* frames of the state before a wall counts */
} PeReReactRule;

typedef struct PeReReactRules {
    const char *game;                       /* "re2" */
    const PeReReactRule *rule;              /* first match wins */
    size_t rules;
    /* the asset holding a set: a model's second sub set, or the player's own moves */
    int (*asset)(int bank, unsigned model, unsigned player, char *out, size_t size);
    /* frames she lies knocked down with no struggle, for her life (thousandths of her most) */
    int (*down_time)(int life);
} PeReReactRules;



/* What to show: an asset's move at a frame, looping or not. */
typedef struct PeRePlayerClip {
    char asset[PE_IMP_ID_MAX];
    unsigned move, frame;
    int loop;
    /* how far she moves this frame, in the source game's units (PeReReactSlide), and whether along the
     * foe's facing; and whether a wall the host meets now would change what she plays */
    double slide;
    int slide_by_foe, wall_counts;          /* slide_by_foe: battle_player_slide's by_foe */
} PeRePlayerClip;

/* A move's length in frames in an asset (0: not there). */
typedef int (*PeReClipLength)(void *ctx, const char *asset, unsigned move);

const PeReReactRules *pe_re_react_rules(const char *game);

/* The enemy holding (or killing) the player: its kind (-1 unknown), its type word, and the model whose
 * move sets it plays (another's where it borrows them, 0: its own kind's); and the asset of the room's
 * own moves for the player, for a step from them (NULL: the room has none, and such a rule shows
 * nothing). */
typedef struct PeReReactFoe {
    int kind;
    unsigned type, model;
    const char *room_moves;
} PeReReactFoe;

/* What a reaction remembers between frames of one state: where she lay down and her presses then. The
 * caller keeps one and clears it when the state begins (frames 0). */
typedef struct PeReReactMemo {
    int lie_step;                           /* the lying step reached, -1 none yet */
    unsigned lie_presses;                   /* her presses when she lay down */
    unsigned lie_len;                       /* frames she lay there, once up (0: still down) */
    unsigned wall_at;                       /* 1 + the state's frame she met a wall on (0: none) */
} PeReReactMemo;

/* The clip that shows the player in `st` by `foe` (NULL: unknown), the player being the game's player
 * `player`. 1 with *out set, 0 when the game has none (or its clip isn't imported), or once its steps
 * are over. A state's later fields (blow, life, presses, wall) are read only when struct_size has them;
 * with no memo a lying step counts her presses from the state's start and a wall changes nothing. */
int pe_re_player_reaction_ex(const char *game, const PeRePlayerState *st, const PeReReactFoe *foe, unsigned player,
                             PeReClipLength length, void *ctx, PeReReactMemo *memo, PeRePlayerClip *out);
int pe_re_player_reaction(const char *game, const PeRePlayerState *st, const PeReReactFoe *foe, unsigned player,
                          PeReClipLength length, void *ctx, PeRePlayerClip *out);

#endif
