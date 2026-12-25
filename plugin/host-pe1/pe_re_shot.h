#ifndef PE_RE_SHOT_H
#define PE_RE_SHOT_H
/* What the host game shows of a round from a gun RE-Play gave Aya: a weapon whose shot RE-Play draws
 * itself (its role says which) leaves out the host's shot, its sound and the effect on what it hit, so only
 * RE-Play's own is seen and heard. Game-neutral: it goes by role only. */

enum { PE_RE_SHOT_PART_ROUND, PE_RE_SHOT_PART_HIT };

/* For a round of a weapon of `role` (PE_RE_WEAPON_*), part `part`: clears *effect and *sound for what the
 * host should leave out, and leaves the rest. `drawn` is 0 when RE-Play can't draw that weapon's shot this
 * time (then the host's stays, so the round is still seen). Returns 1 when it left anything out. */
int pe_re_shot_shown(int role, int part, int drawn, int *effect, int *sound);

#endif
