#ifndef PE_RE_ASIDE_H
#define PE_RE_ASIDE_H
/* Someone else is played for a while (RE2's Ada and Sherry): what the player carries is put aside, the other has her
 * own things, and all of it comes back after. Files stay in the pocket and the item box is the same one, whoever is
 * played. RE2: ROOM.C's change of player at a room's start, STATUS.C's St_chenge_pl.
 *
 * What the host holds (the rounds in reserve, the player's life) changes hands too, a moment later: the room may come
 * up before the host can be asked (PeReAside.due, pe_re_aside_host). */
#include <stddef.h>
#include <stdint.h>

#include "pe_re_rules.h"

struct ReHost;

/* Someone a game has the player be for a while */
typedef struct PeReSubPlayer {
    unsigned id;                                /* the player's number, as the scripts have it */
    const char *name;
    const char *model;                          /* her model as the player, without the game's "<game>:" prefix */
    uint16_t body;                              /* the enemy kind with her body, to draw her with */
    PeReOwnedWeapon weapon;                     /* the gun in her hand; item 0: none */
    const PeReHeld *items;                      /* the rest she comes with */
    unsigned count;
    int pocket;                                 /* how many slots she has */
    unsigned traits;                            /* RE_STAND_IN_*, what is different in the host's fights */
    const char *face;                           /* the picture her portrait is in, without the prefix; NULL: none */
    uint8_t face_at[5];                         /* and where in it: the palette, u, v, w, h */
    const char *armor, *armor_about;            /* what she wears in the host's fights, and the host's line on it; NULL: nothing */
    const char *hands, *hands_about;            /* one with no weapon: what she has in its place there, which can't attack */
    const struct PeReGesture *throws;           /* how she throws something (pe_re_gesture.h); NULL: she doesn't */
    const uint16_t *met_in;                     /* the rooms whose enemies are on her as she comes in: stage << 8 | room, 0xFFFF ends */
    const struct PeReGesture *slips;            /* how she gets out from under what held her; NULL: she throws it off, as the player does */
} PeReSubPlayer;

enum { PE_RE_ASIDE_DONE, PE_RE_ASIDE_TAKE, PE_RE_ASIDE_BACK };   /* PeReAside.due */

/* `sub` is played from here: what `p` carries goes aside, and hers comes. 1, or 0 when somebody already is. */
int pe_re_aside_put(PeReProgress *p, const PeReSubPlayer *sub);
/* The player again: what was put aside is carried, and what the other carried is gone. 1, or 0 when nobody was played. */
int pe_re_aside_back(PeReProgress *p);
/* The host's part of either, once it can be asked. 1 when it was due. */
int pe_re_aside_host(PeReProgress *p, const char *game, const struct ReHost *host);

/* Kept with the save (pe_re_beside.h) and at the end of a room checkpoint.
 * Little-endian: u8 1, u8 on | due << 1 | poisoned << 3, u16 equipped, s32 life, u8 slots, 3 x 0, then
 * 32 x (u16 item, u16 count) the pocket, 24 x (u16 item, u16 loaded, u16 ammo_item, 3 x s16 plus) the guns (bit 15
 * of ammo_item: from the item box),
 * 16 x (u16 item, u16 rounds) the reserve. All zero: nothing aside. */
#define PE_RE_ASIDE_SIZE (12 + 4 * PE_RE_ASIDE_ITEMS + 12 * PE_RE_OWNED_WEAPONS + 4 * PE_RE_ASIDE_AMMO)
void pe_re_aside_encode(const PeReProgress *p, uint8_t out[PE_RE_ASIDE_SIZE]);
void pe_re_aside_decode(const uint8_t in[PE_RE_ASIDE_SIZE], PeReProgress *p);
#endif
