/* The room's enemies striking at the player where they stand, for fights that start with a blow that landed ("When
 * you're hit"). The host turns it on and says how much life she has; each game's enemies strike by its own rules
 * (PeReGamePack.field_enemy, with field_striker saying which do); a blow that lands is kept here for the fight it
 * starts. Nothing of it is saved. */
#ifndef PE_RE_STRIKES_H
#define PE_RE_STRIKES_H

#include <stdint.h>

#include "re_play_api.h"

typedef struct {
    int on, life, most;               /* hers, and at her fullest, in the host's own scale */
    uint32_t strikers;                /* the slots that strike by themselves: near her isn't enough for them */
    uint32_t may;                     /* those whose blow may start a fight now */
    uint32_t struck;                  /* those whose blow just landed */
    uint8_t stands[16];               /* the field ticks such a blow still counts */
    PeReFieldBlow blow[16];           /* the last each landed */
    unsigned epoch;                   /* counts the fights: what an enemy was at before one is over */
} PeReStrikes;

enum { PE_RE_BLOW_STANDS = 5 };       /* field ticks for the host to begin the fight */

/* A tick: old blows run out */
void pe_re_strikes_tick(PeReStrikes *s);
void pe_re_strikes_land(PeReStrikes *s, unsigned slot, const PeReFieldBlow *blow);

#endif
