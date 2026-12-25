#ifndef PE_RE_ASSIST_H
#define PE_RE_ASSIST_H
/* pe_re_assist.h - RE-Play's Assist: help on top of whichever combat preset is played, for a player who wants the
 * story more than the fight. It can be changed at any time, also in a game already begun, and is no part of a save:
 * the damage Aya takes changes at once, an enemy's life with the next battle.
 *
 * The shared code asks the functions below, never a level's number. Off changes nothing. No game's name or number is
 * here: every level is a share of what the game and the preset give. */

enum { PE_RE_ASSIST_OFF, PE_RE_ASSIST_EASIER, PE_RE_ASSIST_VERY_EASY, PE_RE_ASSIST_LEVELS };

typedef struct PeReAssist {
    const char *name;
    int hurt_pct;                   /* what a blow, poison or a room's trap takes from Aya */
    int foe_life_pct;               /* the enemies' and bosses' life */
    int gap_pct;                    /* the wait between two enemies' attacks */
    int ammo_pct;                   /* the rounds an ammo pickup holds, and how many she can carry */
    int clock_field, clock_fight;   /* half frames the escape clock may count a frame, at most (pe_re_clock.h) */
} PeReAssist;

int *pe_re_assist_level(void);              /* the level in use, for a menu */
const char *pe_re_assist_name(int level);
const PeReAssist *pe_re_assist(void);       /* the one in use; a level out of range is Off */
const PeReAssist *pe_re_assist_at(int level);

int pe_re_assist_hurt(int loss);            /* rounded up: a blow that hurts always takes something */
int pe_re_assist_foe_life(int percent);     /* a percent of an enemy's life, at least 1 */
unsigned pe_re_assist_gap(unsigned ticks);
int pe_re_assist_ammo(int rounds);
int pe_re_assist_clock(int half_frames, int fight);

#endif
