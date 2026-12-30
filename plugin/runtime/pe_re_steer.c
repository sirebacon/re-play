#include "pe_re_steer.h"

#include <math.h>
#include <stdlib.h>

static const PeReSteerRule k_rule = {
    .nudge_tries = 3, .nudge_angle = 0.2617993877991494, .nudge_keep = 0.4, .straight_keep = 0.85, .turn = 360,
};

const PeReSteerRule *pe_re_steer_rule(void) { return &k_rule; }

/* how far a step got her the asked way (ux uz: the asked way, unit) */
static double along(PeReSteerTry try_step, void *ctx, double dx, double dz, double ux, double uz) {
    double mx = 0, mz = 0;
    try_step(ctx, dx, dz, &mx, &mz);
    return mx * ux + mz * uz;
}

void pe_re_steer_step(const PeReSteerRule *r, double dx, double dz, PeReSteerTry try_step, void *ctx,
                      double *out_dx, double *out_dz) {
    *out_dx = dx, *out_dz = dz;
    const double len = hypot(dx, dz);
    if (!r || r->nudge_tries <= 0 || !try_step || !(len > 0) || !isfinite(len)) return;
    const double ux = dx / len, uz = dz / len;
    const double straight = along(try_step, ctx, dx, dz, ux, uz);
    if (straight >= r->straight_keep * len) return;
    double best = straight, bx = dx, bz = dz;
    for (int i = 1; i <= r->nudge_tries; i++)
        for (int side = -1; side <= 1; side += 2) {
            const double a = side * i * r->nudge_angle, c = cos(a), s = sin(a);
            const double tx = dx * c - dz * s, tz = dx * s + dz * c;
            const double got = along(try_step, ctx, tx, tz, ux, uz);
            if (got > best + 1e-6) best = got, bx = tx, bz = tz;
        }
    if (best >= r->nudge_keep * len && (bx != dx || bz != dz)) *out_dx = bx, *out_dz = bz;
}

int pe_re_steer_face(const PeReSteerRule *r, int facing, int wanted) {
    facing &= 4095, wanted &= 4095;
    if (!r || r->turn <= 0) return wanted;
    const int d = ((wanted - facing + 2048) & 4095) - 2048;   /* -2048..2047, the short way */
    if (abs(d) <= r->turn) return wanted;
    return (facing + (d > 0 ? r->turn : -r->turn)) & 4095;
}
