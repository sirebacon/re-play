/* Places RE-Play adds to Aya's PE bag beyond her Item Capacity, by who asks for them: the baton's own place, and
 * the places the game's own bag item adds to its case (RE2's Side Pack, pe_re_inv_case_growth). PE has one count
 * for them, g_InvExtraSlotCount; this keeps each asker's share so one never undoes the other. */
#ifndef PE_RE_BAG_ROOM_H
#define PE_RE_BAG_ROOM_H

typedef enum {
    PE_RE_BAG_ROOM_BATON,       /* pe_re_weapons.c: the baton never takes one of hers */
    PE_RE_BAG_ROOM_CASE,        /* pe_re_pocket_pe1.c: what the game's case has grown by */
    PE_RE_BAG_ROOM_KINDS
} PeReBagRoomKind;

/* Asks for `n` places for `kind` (0 gives them back), and sets PE's count to the sum. A place given back with
 * something in it is kept until the bag has room below for it: what is there moves down to a free place first.
 * Returns the places `kind` has now. */
int pe_re_bag_room_set(PeReBagRoomKind kind, int n);

#endif
