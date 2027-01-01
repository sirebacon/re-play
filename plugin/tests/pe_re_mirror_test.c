/* A room's mirror (runtime/pe_re_mirror.c): the glass's axis, the image of a point, whether the camera
 * sees a body in the glass, and the tint of what it shows. The numbers follow RE2's rule
 * (MD_SUB.C Mirror_view, Mirror_in_view, Mirror_model_cp). */
#include <assert.h>
#include <stdio.h>

#include "pe_re_mirror.h"
#include "pe_re_scd.h"

int main(void) {
    /* across z at z = 1000, running from x = -2000 to 2000 */
    const PeReMirror wall_z = {.on = 1, .flg = PE_RE_MIRROR_Z, .pos = 1000, .min = -2000, .max = 2000};
    /* across x at x = -500, running from z = 0 to 3000 */
    const PeReMirror wall_x = {.on = 1, .flg = PE_RE_MIRROR_X, .pos = -500, .min = 0, .max = 3000};
    const PeReMirror floor = {.on = 1, .flg = PE_RE_MIRROR_Y, .pos = 0, .min = 0, .max = 0};

    assert(pe_re_mirror_axis(&wall_z) == 2);
    assert(pe_re_mirror_axis(&wall_x) == 0);
    assert(pe_re_mirror_axis(&floor) == 1);

    /* the image is across the glass, as far behind it as the point is in front */
    double p[3] = {300, -1800, 400};
    pe_re_mirror_point(&wall_z, p);
    assert(p[0] == 300 && p[1] == -1800 && p[2] == 1600);
    double q[3] = {100, -1800, 700};
    pe_re_mirror_point(&wall_x, q);
    assert(q[0] == -1100 && q[1] == -1800 && q[2] == 700);
    double r[3] = {5, -1800, 6};
    pe_re_mirror_point(&floor, r);
    assert(r[0] == 5 && r[1] == 1800 && r[2] == 6);

    /* seen: both in front, the line to the image crosses the glass near x = 333 */
    const double eye[3] = {-1000, -2000, -1000}, body[3] = {1000, 0, 0};
    assert(pe_re_mirror_sees(&wall_z, eye, body));
    /* the crossing is off the glass's end: x = 1000 + (4000 - 1000) * 2000 / 2100 is past 2000 */
    const double far_body[3] = {4000, 0, 900};
    assert(!pe_re_mirror_sees(&wall_z, eye, far_body));
    /* behind the glass: not seen, nor when the camera is behind it */
    const double behind[3] = {0, 0, 1500};
    assert(!pe_re_mirror_sees(&wall_z, eye, behind));
    const double eye_behind[3] = {0, -2000, 2000};
    assert(!pe_re_mirror_sees(&wall_z, eye_behind, body));
    /* the glass's min is in, its max is out */
    const double at_min[3] = {-2000, 0, 0}, eye_min[3] = {-2000, 0, 0};
    assert(pe_re_mirror_sees(&wall_z, eye_min, at_min));
    const double at_max[3] = {2000, 0, 0}, eye_max[3] = {2000, 0, 0};
    assert(!pe_re_mirror_sees(&wall_z, eye_max, at_max));
    /* across x: the crossing runs along z */
    const double eye_x[3] = {1500, 0, 500}, body_x[3] = {500, 0, 1500};
    assert(pe_re_mirror_sees(&wall_x, eye_x, body_x));      /* crosses at z = 500 + 1000 * 2000 / 3000 */
    const double body_x_off[3] = {500, 0, 9000};
    assert(!pe_re_mirror_sees(&wall_x, eye_x, body_x_off));
    /* a floor's mirror shows everyone (Mirror_trans skips the check for it) */
    assert(pe_re_mirror_sees(&floor, eye, behind));

    /* RE2's mirror colour 0x807878: red and green at 120/128, blue as it is */
    uint8_t c[3] = {128, 64, 200};
    pe_re_mirror_tint(0x807878u, c);
    assert(c[0] == 120 && c[1] == 60 && c[2] == 200);
    uint8_t d[3] = {250, 250, 250};
    pe_re_mirror_tint(0xFF8080u, d);                   /* past 255 stays 255 */
    assert(d[0] == 250 && d[1] == 250 && d[2] == 255);
    uint8_t e[3] = {1, 2, 3};
    pe_re_mirror_tint(0, e);                           /* no tint */
    assert(e[0] == 1 && e[1] == 2 && e[2] == 3);

    puts("re-mirror: ok");
    return 0;
}
