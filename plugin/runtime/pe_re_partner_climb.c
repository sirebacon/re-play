/* A following partner's climb onto a thing and drop off it (pe_re_partner_climb.h). RE-Play's own code for what
 * SPL_AUTO.C's Aida_mv08 and Aida_mv09 do, read for behaviour. */
#include "pe_re_partner_climb.h"

#include <math.h>
#include <string.h>

void pe_re_partner_climb_start(PeRePartnerClimb *c, int down, int32_t ground) {
    memset(c, 0, sizeof *c);
    c->part = PE_RE_PCLIMB_SQUARE, c->down = down != 0, c->ground = ground;
}

/* Aida_mv08's turn: from the bottom half of a quarter she turns back by a quarter of how far she is into it, from the top
 * half on by the same toward the next; square once what is left of it is under 32 */
int pe_re_partner_climb_square(int *dir) {
    int d = *dir & 4095;
    const int by = (d >> 2) & 0xFF;
    d = d & 0x200 ? d + by : d - by;
    const int square = (d & 0x3E0) == 0;
    if (square) d &= 0xFF00;
    *dir = d & 4095;
    return square;
}

static void ahead(PeRePartnerClimbBody *b, int by) {
    const double yaw = b->dir * (acos(-1.0) / 2048.0);    /* (EM_SUB.C Add_speedXZ) */
    b->x += by * cos(yaw), b->z -= by * sin(yaw);
}

/* The floor she is on at height y (y / -floor, toward 0 as C divides) */
static int floor_at(const PeRePartnerClimbRule *r, int32_t y) { return r->floor_rise ? (int)(y / -r->floor_rise) : 0; }

static void play(PeRePartnerClimbClip *clip, unsigned bank, unsigned move, unsigned from, int loop) {
    *clip = (PeRePartnerClimbClip){.start = 1, .bank = (uint8_t)bank, .move = (uint8_t)move, .loop = (uint8_t)(loop != 0),
                                   .from = (uint16_t)from};
}

/* The clip she shows has played its last frame this frame (JOINT.C Joint_move's end) */
static int played(const PeRePartnerClimbRule *r, unsigned frame, unsigned frames) {
    return frame + 1 >= (frames ? frames : r->guess ? r->guess : 30u);
}

int pe_re_partner_climb_step(PeRePartnerClimb *c, const PeRePartnerClimbRule *r, PeRePartnerClimbBody *b, unsigned frame,
                             unsigned frames, PeRePartnerClimbClip *clip) {
    memset(clip, 0, sizeof *clip);
    if (!c->part || !r) return c->part = 0, 0;
    const int first = !c->begun;
    c->begun = 1;
    switch (c->part) {
    case PE_RE_PCLIMB_SQUARE:                              /* Aida_mv08 PL_MV08_TURN, both ways */
        if (first) play(clip, r->turn_bank, r->turn_move, 0, 1);
        if (pe_re_partner_climb_square(&b->dir)) c->part = c->down ? PE_RE_PCLIMB_OFF : PE_RE_PCLIMB_UP, c->begun = 0;
        return 1;
    case PE_RE_PCLIMB_UP: {                                /* PL_MV08_CLIMB_START, PL_MV08_CLIMB */
        if (first) play(clip, r->bank, r->up_move, 0, 0), frame = 0;
        if (frame == r->up_hold) c->held = 1;
        if (frame == r->up_lift) {
            ahead(b, r->up_step);
            b->y -= r->floor_rise, b->floor++;
        }
        if (frame == r->up_free) c->held = 0;
        /* (her move is longer than the frame she lets go at; one shorter, or of a length not known, still takes her up) */
        if (played(r, frame, frames) && frame >= r->up_lift && frame >= r->up_free) c->part = PE_RE_PCLIMB_END, c->begun = 0;
        return 1;
    }
    case PE_RE_PCLIMB_OFF:                                 /* Aida_mv09 PL_MV09_STEP_OFF */
        if (first) play(clip, r->bank, r->off_move, 0, 0), frame = 0;
        if (frame + 1 >= r->off_until) c->part = PE_RE_PCLIMB_FALL, c->begun = 0;
        return 1;
    case PE_RE_PCLIMB_FALL:                                /* PL_MV09_FALL_START, PL_MV09_FALL */
        if (first) {
            play(clip, r->bank, r->fall_move, 0, 1);
            c->held = 1;
            ahead(b, r->down_step);
            b->y += r->drop_first, b->floor--;
            c->fall = r->fall_from;
        }
        b->y += c->fall * r->fall_add;
        if (c->fall < 255) c->fall++;
        b->floor = floor_at(r, b->y);
        if (c->ground - r->land_near < b->y) c->part = PE_RE_PCLIMB_LAND, c->begun = 0;
        return 1;
    case PE_RE_PCLIMB_LAND:                                /* PL_MV09_LAND_START, PL_MV09_LAND */
        if (first) {
            play(clip, r->bank, r->land_move, r->land_from, 0), frame = r->land_from;
            b->y = c->ground;
            c->held = 0;
        }
        b->floor = floor_at(r, b->y);
        if (played(r, frame, frames)) c->part = PE_RE_PCLIMB_END, c->begun = 0;
        return 1;
    case PE_RE_PCLIMB_END:                                 /* PL_MV08_END, PL_MV09_END: she stands (PL_R1_MV_STAND) */
        c->part = 0, c->held = 0;
        return 1;
    default:
        c->part = 0;
        return 0;
    }
}
