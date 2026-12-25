/* RE2's Alligator's bite (EM23.C Em23_Bite, Em23_mouse_move, Pl_bite_dm), as rules a host's battle asks: RE-Play's own
 * code, the numbers the decompilation's. Its body touching the player has it open its jaws, 8 frames, and shut them,
 * 6; if it still touches her as they shut it bites. The bite isn't a move of its own: its neck and jaw turn on
 * whatever move it plays. */
#ifndef PE_ENEMY_ALLIGATOR_RE2_H
#define PE_ENEMY_ALLIGATOR_RE2_H

enum { PE_ALLIGATOR_WALKS = 0, PE_ALLIGATOR_RUNS = 1,   /* its moves on the ground: it bites in either, going on as it does */
       PE_ALLIGATOR_BITES = 0x100,          /* + the ground move: the moves a host's list has for that */
       PE_ALLIGATOR_NECK = 6, PE_ALLIGATOR_JAW = 7, PE_ALLIGATOR_SHUTS = 8, PE_ALLIGATOR_BITE_ENDS = 14,
       PE_ALLIGATOR_SLOWS = 70,             /* after a bite it walks, not runs, for as long (Bite_wait_cnt) */
       PE_ALLIGATOR_CRUSHES = 0x1450 };     /* nearer to its middle than this it crushes her (Player_stumble_ck) */

/* How far its neck and jaw are turned about their z on frame `count` of a bite, 4096 a turn */
void pe_alligator_jaws(int count, int *neck, int *jaw);

#endif
