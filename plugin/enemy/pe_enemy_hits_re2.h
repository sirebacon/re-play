#ifndef PE_ENEMY_HITS_RE2_H
#define PE_ENEMY_HITS_RE2_H
/* What a hit leaves on RE2's enemies for some frames after it: sparks that go over a body, a shotgun's bursts, the
 * magnum's line of blood on the floor, the grey of fire; the blood the Alligator's bite draws; and the moth's wings
 * as it is struck or burns. RE2's units and its turn (0 faces +x, 4096 a circle, y down), 30 frames a second. */
#include <stdint.h>

enum { PE_RE2_BY_PART, PE_RE2_BY_BODY, PE_RE2_BY_FEET };
typedef struct PeRe2HitHost {
    void *ctx;
    int (*rnd)(void *ctx);                                  /* RE2's Rnd, 0-255 */
    int (*has)(void *ctx, unsigned part);                   /* it still has that part */
    /* an effect `ofs` off a part, in the part's own axes */
    void (*on)(void *ctx, uint32_t effect, int dir, unsigned part, const int16_t ofs[3]);
    /* one in the room's axes, off PE_RE2_BY_PART a part, BY_BODY where it stands but at the part's height, BY_FEET its feet */
    void (*by)(void *ctx, uint32_t effect, int dir, unsigned part, int from, const int ofs[3]);
    /* one off the player's feet, in the room's axes */
    void (*her)(void *ctx, uint32_t effect, int dir, const int ofs[3]);
    int facing;                                             /* its own way */
    int along;                                              /* the player faces the way it does (Cdir_ck): its back is hit */
    int fires;                                              /* the player still fires (RE2: the button is held) */
} PeRe2HitHost;

typedef struct {
    int runs, at, last;            /* what goes on now (sparks, bursts), its frame, and the bursts' last */
    int sparks;                    /* the giant spider's: the frames left */
    int again, point;              /* the Alligator's: frames a burst's next round bleeds at the same point, and that one */
    int line, along, to_her;       /* the magnum's line: on, how far along it is, the way to her as it struck */
    int flinched, place;           /* the Super Tyrant's: how its last hit had it flinch, and where this burst bleeds */
    int bite, to_it;               /* the bite's blood: its frame, the way from her to it */
    uint8_t grey;                  /* all its parts' colour, 0 (as they are) until fire or a spark greys them */
} PeRe2Hits;

/* A hit by `weapon` (RE2's number), `dead` the one that kills; `to_her` the way from it to the player. What of the
 * usual effects of a hit these stand in for: PE_RE2_HIT_* */
enum { PE_RE2_HIT_BLOOD = 1, PE_RE2_HIT_ELEMENT = 2 };
unsigned pe_re2_hit(PeRe2Hits *h, int kind, int weapon, int dead, int to_her, const PeRe2HitHost *host);
/* The Alligator's bite took life (EM23.C Bite_blood); `to_it` the way from the player to it */
void pe_re2_hits_bite(PeRe2Hits *h, int to_it);
/* What the Super Tyrant did at that hit (EM2B.C Damage_no): it picks where the next one bleeds */
enum { PE_RE2_FLINCH_NONE, PE_RE2_FLINCH_BEHIND, PE_RE2_FLINCH_FRONT };
void pe_re2_hits_flinched(PeRe2Hits *h, int how);
void pe_re2_hits_step(PeRe2Hits *h, int kind, const PeRe2HitHost *host);

/* A zombie wades with her in its hold (EM10_S0.C Em10_water, as PLDAMEGE_EM starts it): four splashes on frame 1 of
 * every 16, `to_surface` from its feet up to the water, 0: none there. `facing` its own. */
void pe_re2_hold_splashes(int frame, int to_surface, int facing, const PeRe2HitHost *host);

/* The moth's wings (EM3A.C Em3a_Wing, Wing_fast_main, Em3a_dmg_fire20). Its parts 3 and 4 and, on those, 5 and 6 */
enum { PE_RE2_WINGS = 3, PE_RE2_WING_PARTS = 4, PE_RE2_WINGS_BURN = 24 };
typedef struct {
    int flaps, stroke;             /* the frames it still flaps, and the one of the beat it is in */
    int angle;                     /* each wing's turn about x: -angle on 3 and 4, +angle on 5 and 6; 0: its clip's */
    int burns, shrinks;            /* the frames since a flame took hold (1 on), 0 none; whether it takes the wings */
    int fire;                      /* the frames of fire on them left */
    int size;                      /* 4096ths of their own, 0: that */
    int rest;                      /* until a touch of the flamethrower shows again */
} PeRe2Wings;
int pe_re2_wings_hit(PeRe2Wings *w, int weapon);            /* on the floor: 1 if the hit has it flap */
void pe_re2_wings_burn(PeRe2Wings *w, int gone);            /* a flame round or the last of the flames; `gone`: they go */
void pe_re2_wings_touched(PeRe2Wings *w, int facing, const PeRe2HitHost *host);   /* the flamethrower's, short of that */
void pe_re2_wings_falling(int facing, const PeRe2HitHost *host);   /* alight on its way down: each frame */
/* A frame: 1 as burnt wings have gone */
int pe_re2_wings_step(PeRe2Wings *w, int facing, const PeRe2HitHost *host);
#endif
