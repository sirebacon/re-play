#ifndef PE_RE_BLAST_RE2_H
#define PE_RE_BLAST_RE2_H
/* RE2's Super Tyrant blown apart (EM2B_SUB.C): fifteen parts of its body fly off, spin, bounce and come to lie,
 * and the other six burst into their faces. How each stands, a frame at a time; a caller draws them. */
#include <stdint.h>

enum { PE_RE_BLAST_FLYING = 15, PE_RE_BLAST_BURSTING = 6, PE_RE_BLAST_PARTS = PE_RE_BLAST_FLYING + PE_RE_BLAST_BURSTING };
enum { PE_RE_BLAST_GONE, PE_RE_BLAST_FLIES, PE_RE_BLAST_BURSTS };

typedef struct {
    uint8_t part, state;                       /* the body's part, PE_RE_BLAST_* */
    int32_t at[3];                             /* where it is in the room */
    int16_t turn[3];                           /* its turn about x, y and z (RotMatrix), 4096 to a circle */
    int16_t heading, speed, rise, timer;       /* Dir_y from the body's facing, Spd, Spd_y, the frames it has fallen */
    int16_t spin, spin_add;                    /* Cdirspd, Cdiradd */
    uint8_t over;                              /* Cflg: upside down */
} PeReBlastPart;

typedef struct {
    uint8_t on, slot;                          /* whose body: the enemy's slot */
    uint8_t frame;                             /* frames the bursting parts have been apart */
    uint8_t dark;                              /* burnt out (Color_chg 0x40) */
    int16_t facing;
    PeReBlastPart part[PE_RE_BLAST_PARTS];     /* the flying ones, then the bursting */
} PeReBlast;

typedef struct {
    void *ctx;
    unsigned (*rnd)(void *ctx);                /* EM_SUB.C Rnd */
    /* the part as the body is drawn now: its rotation in 4096ths and its place in the room; 0 when not known */
    int (*matrix)(void *ctx, unsigned part, int16_t m[3][3], int32_t t[3]);
} PeReBlastHost;

/* Em2b_parts_fly_init and Em_explosion_set, for a body at `at` facing `facing`. The caller seeds Rnd. */
void pe_re2_blast_begin(PeReBlast *b, unsigned slot, const int32_t at[3], int facing, const PeReBlastHost *h);
void pe_re2_blast_step(PeReBlast *b);          /* Em2b_parts_fly_move and JOINT.C Parts_bomb: one frame */
void pe_re2_blast_burst_over(PeReBlast *b);    /* the bursting parts go (Be_flg 0) */
/* Em2b_parts_fly_end: the parts lie as far from (to_x, to_z) as they did from (from_x, from_z), burnt out; one
 * that would lie where `blocked` says goes. */
void pe_re2_blast_rest(PeReBlast *b, int from_x, int from_z, int to_x, int to_z,
                       int (*blocked)(void *ctx, int x, int z), void *ctx);
int pe_re2_blast_smokes(const PeReBlastPart *p);   /* PARTS_FLY Smoke_flg */

/* How far a bursting part's faces are along their normals (each axis >> 10) on frame `frame` (0 to 29): MD_SUB.C
 * Bomb_tbl's two rows, which are these sums. */
int32_t pe_re2_burst_push(int far_row, int frame);
#endif
