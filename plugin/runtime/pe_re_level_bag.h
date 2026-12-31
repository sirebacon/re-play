/* RE-Play's rule that the host's level-ups leave the player's bag alone (inventory doc 13.3; Chris,
 * 2026-12-31: "Only the BP usage or item(side bag) can do this"). Only the BP shop's Item Capacity step and
 * the game's own bag item (RE2's Side Pack, the field case's count) make room; a level-up raises the
 * player's other stats as the host does and leaves the bag stat as it was.
 *
 * Game-neutral. The game pack's profile says whether the host's level-ups may grow the bag
 * (PeReCombatTuning host_level_bag, 0 for every RE-Play game so far). The host says when its level-up
 * starts, with the player's level and the bag stat then, and each frame after gives the two again; this
 * says what to write back. A host that can keep its level-up from touching the bag in the first place
 * needs none of it. */
#ifndef PE_RE_LEVEL_BAG_H
#define PE_RE_LEVEL_BAG_H

typedef struct PeReLevelBag {
    int watching;   /* a level-up has started and isn't written yet */
    int level;      /* the player's level when it started, in the host's own count */
    int bag;        /* the host's bag stat then */
} PeReLevelBag;

/* The host's level-up starts (before it has changed anything) with the player at `level` and the bag stat
 * at `bag`. Nothing is watched while no game is played (`game` NULL) or the profile lets the host's
 * level-ups grow the bag. */
void pe_re_level_bag_begin(PeReLevelBag *w, const char *game, int level, int bag);

/* Each frame after the start: the bag stat to write back (what it was when the level-up started), or -1 to
 * leave it. Once the host has written a higher level, it says so once and stops watching; it also stops,
 * saying nothing, when the fight is over with the level as it was (no level gained, or the level-up was
 * never written). A bag stat at or under the start's is left as it is. */
int pe_re_level_bag_step(PeReLevelBag *w, int level, int bag, int in_fight);

#endif
