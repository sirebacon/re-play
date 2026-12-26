#ifndef PE_ENEMY_GRAB_RE2_H
#define PE_ENEMY_GRAB_RE2_H
/* Where one of RE2's zombies takes hold of the player in the room. It has no lunge to dodge: on the frame she is
 * near enough before it, it has her (EM10.C Em10_mv01_br and Em10_mv02_br, routine 0x301). On its feet: within 1200,
 * its two arms each taking the 0x200 of turn on their own side (Dir_pos_ck about its facing plus and minus 0x100).
 * One on the floor (an odd type): within 1300 and 0x200 (Em10_mv04_br). RE2 units, turns of 4096. 0: no zombie. */
static inline int pe_re2_zombie_grab(unsigned kind, int type, int *cone) {
    if (kind < 0x10 || kind > 0x1F) return 0;
    *cone = 0x200;
    return type & 1 ? 1300 : 1200;
}
/* One on its feet with her `dist` off and `bearing` from its facing: whether an arm it still has takes her. A lost one
 * leaves its own side open (its flags 0x20, the right, and 0x40). */
static inline int pe_re2_zombie_takes(double dist, int bearing, int lost_right, int lost_left) {
    if (dist >= 1200) return 0;
    return (!lost_right && bearing >= 0 && bearing < 0x200) || (!lost_left && bearing >= -0x200 && bearing < 0);
}
#endif
