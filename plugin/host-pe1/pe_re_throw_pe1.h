#ifndef PE_RE_THROW_PE1_H
#define PE_RE_THROW_PE1_H
/* pe_re_throw_pe1.h - one who has no weapon but throws things (ReHost.stand_in_throws), in PE's fights: with a full time
 * bar she picks a target as for a shot, turns to it and throws. What it hits goes down, is no part of the fight for a
 * while, and then comes at her again. Game-neutral. Main thread only. */
struct PeReGesture;

/* ReHost.stand_in_throws: how she throws; NULL, she doesn't */
void pe_re_throw_set(const struct PeReGesture *how);
int pe_re_throw_can(void);                      /* 1: whoever is played throws */
/* The player took the enemy whose render object this is for a target. 1 when she will throw at it */
int pe_re_throw_at(const void *object);
/* Each frame of a battle, before the game's own; `runs`: its time does */
void pe_re_throw_frame(int runs);
int pe_re_throw_busy(void);                     /* 1 while she is at it */
void pe_re_throw_over(void);                    /* the battle ended */
#endif
