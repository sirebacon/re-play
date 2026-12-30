#ifndef PE_RE_NECK_TURN_H
#define PE_RE_NECK_TURN_H
#include <stdint.h>
#include "pe_imp_pe.h"

/* A source bone's rotation from its clip angles (x, y, z in 4096ths) */
void pe_re_stage_source_rotation(const int16_t angle[3], PeM3 out);
/* Her head's rotation on the joint it hangs from (`parent`, in her model), turned by `yaw` and `pitch` as the source turns
 * its own: added to the head's angles y and z, on a root turned by `look`'s first three. */
void pe_re_stage_neck_turned(const int16_t look[6], int yaw, int pitch, const PeM3 parent, const PeM3 local, PeM3 out);

#endif
