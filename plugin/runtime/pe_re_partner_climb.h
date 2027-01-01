#ifndef PE_RE_PARTNER_CLIMB_H
#define PE_RE_PARTNER_CLIMB_H
/* A partner who follows the player climbs onto a thing in front of her, or drops off the one she stands on, by moves
 * and not in one frame: she squares up to it, then climbs with one of the room's moves and is a floor up partway
 * through it; or she steps off, falls and lands. RE-Play's own code for what SPL_AUTO.C's Aida_mv08 (up) and Aida_mv09
 * (down) do once OMA.C's Oma_Spl_updown_ck has found her a way (pe_re_solid_partner_climb_check). The numbers are the
 * pack's (PeRePartnerClimbRule), by her model; a frame of hers is a script tick. */
#include <stdint.h>

typedef struct PeRePartnerClimbRule {
    uint8_t turn_bank, turn_move;    /* what she plays while she squares up (PE_RE_CLIP_*, its move) */
    uint8_t bank;                    /* the bank of the moves she climbs and drops with (the room's) */
    uint8_t up_move;                 /* the move she climbs with */
    uint8_t off_move, fall_move, land_move;   /* the moves she steps off, falls and lands with */
    uint16_t up_hold;                /* from this frame of up_move nothing can hurt her, */
    uint16_t up_lift;                /* at this one she goes up_step ahead and a floor up, */
    uint16_t up_free;                /* and at this one she can be hurt again */
    uint16_t off_until;              /* she drops once this many frames of off_move have played */
    uint16_t land_from;              /* land_move starts at this frame */
    int16_t up_step, down_step;      /* how far ahead she goes at the lift, and as she drops */
    int16_t drop_first;              /* how far down she is at once as she drops, */
    uint8_t fall_from, fall_add;     /* then fall_add times fall_from a frame, fall_from + 1 the next... */
    int16_t land_near;               /* she has landed once she is this near the ground */
    int16_t floor_rise;              /* a floor's height (y grows downward) */
    uint16_t guess;                  /* how long a move is when its length isn't known */
} PeRePartnerClimbRule;

/* Where she is in it (PeRePartnerClimb.part); 0 she isn't climbing */
enum { PE_RE_PCLIMB_NONE, PE_RE_PCLIMB_SQUARE, PE_RE_PCLIMB_UP, PE_RE_PCLIMB_OFF, PE_RE_PCLIMB_FALL, PE_RE_PCLIMB_LAND,
       PE_RE_PCLIMB_END };
typedef struct PeRePartnerClimb {
    uint8_t part;
    uint8_t down;                    /* she drops off, rather than climbs up */
    uint8_t begun;                   /* the part's first frame has been played */
    uint8_t held;                    /* nothing can hurt her now (EM_BE.H DAMAGE_CNT_HOLD) */
    uint8_t fall;                    /* the fall's frame count (Timer0) */
    int32_t ground;                  /* where she lands, going down */
} PeRePartnerClimb;

/* Her place, as the climb moves it: y grows downward, the floor is the room's floor number */
typedef struct { double x, z; int32_t y; int dir, floor; } PeRePartnerClimbBody;

/* A clip to start now: its bank (PE_RE_CLIP_*), move, first frame, and whether it loops */
typedef struct { uint8_t start, bank, move, loop; uint16_t from; } PeRePartnerClimbClip;

/* She starts to climb (down 0), or to drop off to a ground at `ground` (down 1) */
void pe_re_partner_climb_start(PeRePartnerClimb *c, int down, int32_t ground);
/* One frame of hers. `frame`: the frame of the clip she shows now (Move_cnt), `frames` its length (0 not known: the rule's
 * guess). Moves `b`; *clip says when a new clip starts. 1 while she climbs; 0 once she is done (or wasn't climbing): she
 * stands, and her own routine has her again from the next frame. */
int pe_re_partner_climb_step(PeRePartnerClimb *c, const PeRePartnerClimbRule *r, PeRePartnerClimbBody *b, unsigned frame,
                             unsigned frames, PeRePartnerClimbClip *clip);
/* The turn she squares up by, a frame of it: a quarter of the way to the nearest quarter turn (4096 a full one); 1 once she
 * is square, and the facing is then the quarter itself */
int pe_re_partner_climb_square(int *dir);

#endif
