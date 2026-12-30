/* Two bodies moved by one hold: the one that takes her and Aya each follow a path recorded with their clips, laid from
 * one point they share. A pair's paths are read once, as the hold begins; a frame is then a lookup. Any source game's
 * hold can be put so: its moves are data (PePairMoves), its paths the source's units. */
#ifndef PE_ENEMY_PAIR_H
#define PE_ENEMY_PAIR_H
#include <stdint.h>

enum { PE_PAIR_TAKES, PE_PAIR_HOLDS, PE_PAIR_PARTS, PE_PAIR_AFTER, PE_PAIR_STEPS };
enum { PE_PAIR_NONE = 0xFF, PE_PAIR_FRAMES = 160 };
/* The moves of each step: the holder's, and hers taken from the front and from behind; PE_PAIR_NONE: none */
typedef struct { unsigned char own[PE_PAIR_STEPS], her[2][PE_PAIR_STEPS]; } PePairMoves;

/* A path: its steps' frames end to end, each ahead of the shared point and to its side */
typedef struct { short at[PE_PAIR_FRAMES][2]; short from[PE_PAIR_STEPS], frames[PE_PAIR_STEPS]; int used; } PePairPath;
void pe_pair_clear(PePairPath *p);
/* `travel`: x, y, z a frame, as PeImpMove.speed. 0, or -1 when it doesn't fit (the step then has none) */
int pe_pair_add(PePairPath *p, int step, const int16_t *travel, int frames);
/* 1 and where it is on that frame (its last from then on); 0 when the path has no such step */
int pe_pair_at(const PePairPath *p, int step, int frame, double out[2]);
/* The same in the fight: from the shared point, with the holder facing `facing` (4096 a turn), `per` units to one there */
void pe_pair_lay(const double at[2], int facing, double per, double out[2]);
#endif
