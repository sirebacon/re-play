/* The turn an imported script gives a neck, put on the host's own skeleton (pe_re_stage_neck_turned). */
#include <math.h>
#include <stdint.h>
#include <string.h>

#include "pe_re_neck_turn.h"

#define RETARGET_TURN_RADIANS (3.14159265358979323846 / 2048.0)

void pe_re_stage_source_rotation(const int16_t angle[3], PeM3 out) {
    const double sx = sin(angle[0] * RETARGET_TURN_RADIANS), cx = cos(angle[0] * RETARGET_TURN_RADIANS);
    const double sy = sin(angle[1] * RETARGET_TURN_RADIANS), cy = cos(angle[1] * RETARGET_TURN_RADIANS);
    const double sz = sin(angle[2] * RETARGET_TURN_RADIANS), cz = cos(angle[2] * RETARGET_TURN_RADIANS);
    const double rotation[3][3] = {
        {cy * cz, -cy * sz, sy},
        {sx * sy * cz + cx * sz, cx * cz - sx * sy * sz, -sx * cy},
        {sx * sz - cx * sy * cz, cx * sy * sz + sx * cz, cx * cy}
    };
    memcpy(out, rotation, sizeof rotation);
}

void pe_re_stage_neck_turned(const int16_t look[6], int yaw, int pitch, const PeM3 parent, const PeM3 local, PeM3 out) {
    const PeM3 basis = {{0, 0, 1}, {0, 1, 0}, {-1, 0, 0}};      /* the source's +X is PE's -Z (climb_source_angles) */
    const int16_t turned[3] = {look[3], (int16_t)(look[4] + yaw), (int16_t)(look[5] + pitch)};
    PeM3 root, was, is, back, turn;
    pe_re_stage_source_rotation(look, root);
    pe_imp_mm(basis, root, root);
    pe_re_stage_source_rotation(look + 3, was);
    pe_re_stage_source_rotation(turned, is);
    pe_imp_transpose(was, back);
    pe_imp_mm(is, back, turn);                                  /* on the source's root ... */
    pe_imp_mm(root, turn, turn);
    pe_imp_transpose(root, back);
    pe_imp_mm(turn, back, turn);                                /* ... in the model ... */
    pe_imp_transpose(parent, back);
    pe_imp_mm(back, turn, turn);
    pe_imp_mm(turn, parent, turn);                              /* ... on her neck */
    pe_imp_mm(turn, local, out);
}
