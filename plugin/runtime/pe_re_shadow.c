#include "pe_re_shadow.h"

#include <stddef.h>

static int16_t clamp16(long v) { return (int16_t)(v < 0 ? 0 : v > INT16_MAX ? INT16_MAX : v); }

int pe_re_shadow_look(const PeReShadowRule *rule, int height, unsigned dead_frames, PeReShadowLook *out) {
    if (!rule || !out || rule->unseen || rule->half_x <= 0 || rule->half_z <= 0) return 0;
    long hx = rule->half_x, hz = rule->half_z;
    if (rule->height == PE_RE_SHADOW_FADES_UP && rule->reach > 0) {
        long left = (long)rule->reach - height;          /* a body on a wall or the ceiling: smaller the higher it is */
        if (left < 0) left = 0;
        if (left > rule->reach) left = rule->reach;
        hx = hx * left / rule->reach, hz = hz * left / rule->reach;
    } else if (rule->height == PE_RE_SHADOW_NEAR_FAR) {
        const long over = (long)height - rule->lift;     /* a body in the air: smaller the higher it flies */
        long d = (over + rule->spread) / 2;
        if (over > 0 && d > 0) hx = hz = rule->reach / d;
        else hx = hz = rule->low;
    }
    out->rgb[0] = rule->rgb[0], out->rgb[1] = rule->rgb[1], out->rgb[2] = rule->rgb[2];
    if (dead_frames && rule->pool.frames) {              /* dead: it stains the floor, growing for a while */
        if (rule->pool.from_x || rule->pool.from_z) hx = rule->pool.from_x, hz = rule->pool.from_z;
        const unsigned grown = dead_frames < rule->pool.frames ? dead_frames : rule->pool.frames;
        hx += (long)rule->pool.grow_x * grown, hz += (long)rule->pool.grow_z * grown;
        out->rgb[0] = rule->pool.rgb[0], out->rgb[1] = rule->pool.rgb[1], out->rgb[2] = rule->pool.rgb[2];
    }
    out->half_x = clamp16(hx), out->half_z = clamp16(hz);
    return out->half_x > 0 && out->half_z > 0 && (out->rgb[0] | out->rgb[1] | out->rgb[2]);
}
