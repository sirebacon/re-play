#ifndef PE_RE_BATTLE_PICK_H
#define PE_RE_BATTLE_PICK_H
/* Choosing whom to fight: while the ready button is held the room waits, those she could call are marked, and the
 * player goes from one to the next and switches each on or off. Letting go fights those left on. */
#include "pe_re_battle.h"

typedef enum { PE_RE_PICK_ON, PE_RE_PICK_FIGHT, PE_RE_PICK_CANCEL } PeRePickStep;
enum { PE_RE_PICK_MOVED = 1, PE_RE_PICK_SWITCHED, PE_RE_PICK_REFUSED };
/* What is held of the pad, edges found here */
enum { PE_RE_PICK_READY = 1, PE_RE_PICK_LEFT = 2, PE_RE_PICK_RIGHT = 4, PE_RE_PICK_SWITCH = 8, PE_RE_PICK_EVERY = 16,
       PE_RE_PICK_BACK = 32 };

typedef struct {
    uint8_t slot[PE_RE_ENEMIES_MAX];       /* the nearest first */
    uint8_t row[PE_RE_ENEMIES_MAX];        /* the same as they stand in the picture, left to right: places in `slot` */
    int count, at;                         /* `at`: a place in `row` */
    uint32_t on;                           /* those chosen: bits of places in `slot` */
    int most;                              /* a fight takes no more */
    unsigned held;
    int open, did;                         /* `did`: PE_RE_PICK_MOVED.. this step, 0 for nothing */
    int full;                              /* one more was refused, and nothing has been done since */
} PeRePick;

/* What a host shows of it: a card for each, as they stand in the picture, left to right. All zero past the last
 * card and each name's end, so two views can be compared whole. */
typedef struct { char name[24]; uint8_t on, nearest; } PeRePickCard;
typedef struct PeRePickView {
    int count, at;                         /* the cards, and the one the choice is at */
    int chosen, most, full;                /* `full`: she wanted more than the `most` a fight takes */
    int adding;                            /* to a fight that is on, which has room for `most` more */
    PeRePickCard card[PE_RE_ENEMIES_MAX];
} PeRePickView;

/* `slots` nearest first, `across` how far right in the picture each stands; `held` counts for nothing until let go.
 * The nearest are on, as many as a fight takes, and it begins at the nearest. */
void pe_re_pick_open(PeRePick *, const uint8_t *slots, const double *across, int count, int most, unsigned held);
PeRePickStep pe_re_pick_step(PeRePick *, unsigned held);
/* The room slots chosen, nearest first: how many. */
int pe_re_pick_chosen(const PeRePick *, uint8_t *slots, int max);
/* By room slot: those on, those off, and the slot it is at (-1: none) */
int pe_re_pick_marks(const PeRePick *, uint32_t *on, uint32_t *off);
/* `name` gives the enemy in a room slot its name; NULL from it, or no `name`: "Enemy". 0 when nothing is being chosen. */
int pe_re_pick_view(const PeRePick *, const char *(*name)(uint8_t slot), PeRePickView *);
/* How far right of the way the camera looks a floor point stands, as a share of its distance ahead */
double pe_re_pick_across(const double eye[3], const double target[3], double x, double z);
#endif
