#ifndef PE_RE_SLIP_PE1_H
#define PE_RE_SLIP_PE1_H
/* pe_re_slip_pe1.h - one too small to throw off what has hold of her (ReHost.stand_in_slips), in PE's fights: free of it she
 * ducks under its arms and out behind it or to its side, clear of the walls and of the others. Nothing takes hold of her on the way.
 * What it does meanwhile is pe_re_enemy_rules.c's. Game-neutral. Main thread only. */
struct PeReGesture;

/* ReHost.stand_in_slips: how she ducks; NULL, she doesn't */
void pe_re_slip_set(const struct PeReGesture *how);
int pe_re_slip_can(void);
/* She is free of that enemy of the fight (pe_re_enemy_rules_where) */
void pe_re_slip_from(int foe);
/* Each frame of a battle; `runs`: its time does */
void pe_re_slip_frame(int runs);
int pe_re_slip_busy(void);                      /* 1 while she is at it */
void pe_re_slip_over(void);                     /* or the battle is */
#endif
