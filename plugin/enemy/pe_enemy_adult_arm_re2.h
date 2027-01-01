#ifndef PE_ENEMY_ADULT_ARM_RE2_H
#define PE_ENEMY_ADULT_ARM_RE2_H
/* The adult G's arm once it gives out (EM28.C Em28_ude, started by Em28_dm00): it drops where its shoulder was,
 * bounces, melts flat on the floor and fades, and another grows from the shoulder, hand first. RE2's units, y down,
 * 30 frames a second. */
#include <stdint.h>

enum { PE_RE2_ADULT_ARM = 9, PE_RE2_ADULT_ARM_PARTS = 4 };
enum { PE_RE2_ARM_ON, PE_RE2_ARM_FALLS, PE_RE2_ARM_MELTS, PE_RE2_ARM_FADES, PE_RE2_ARM_GONE, PE_RE2_ARM_GROWS };

typedef struct {
    int stage, frame;              /* PE_RE2_ARM_* and the frames of it */
    int down, speed, bounces;      /* how far below the shoulder it is, how fast it falls, the bounces left */
    int due;                       /* its next may grow */
    int grows, odd;                /* GROWS: the segment that does (3 the hand), and every other frame */
    int size[PE_RE2_ADULT_ARM_PARTS][3];   /* 4096ths: MELTS and FADES on the room's axes, GROWS on each part's own */
    uint8_t rgb[3];                /* 128: as its picture is */
} PeRe2Arm;

/* Blood `ofs` off the shoulder (segment -1) or a segment of the arm where it now is; `turn` from its own facing */
typedef void (*PeRe2ArmBleeds)(void *ctx, uint32_t effect, int turn, int segment, const int16_t ofs[3]);
void pe_re2_arm_drops(PeRe2Arm *a);
void pe_re2_arm_due(PeRe2Arm *a);                           /* its hurt pose is over (Em28_dm00) */
/* A frame, the floor `floor` below the shoulder */
void pe_re2_arm_step(PeRe2Arm *a, int floor, int (*rnd)(void *ctx), PeRe2ArmBleeds bleeds, void *ctx);
#endif
