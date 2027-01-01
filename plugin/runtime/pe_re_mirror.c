#include "pe_re_mirror.h"

#include "pe_re_scd.h"

int pe_re_mirror_axis(const PeReMirror *m) {
    return m->flg == PE_RE_MIRROR_Z ? 2 : m->flg == PE_RE_MIRROR_X ? 0 : 1;
}

void pe_re_mirror_point(const PeReMirror *m, double p[3]) {
    const int a = pe_re_mirror_axis(m);
    p[a] = 2.0 * m->pos - p[a];
}

int pe_re_mirror_sees(const PeReMirror *m, const double eye[3], const double at[3]) {
    if (m->flg != PE_RE_MIRROR_Z && m->flg != PE_RE_MIRROR_X) return 1;   /* a floor's shows everyone */
    const int across = pe_re_mirror_axis(m), along = across == 2 ? 0 : 2;
    const double body = at[across] - m->pos, camera = eye[across] - m->pos;
    if ((body < 0) != (camera < 0) || body + camera == 0) return 0;      /* the glass is between them */
    /* where the line from the camera to the image crosses the plane */
    const double cross = eye[along] + (at[along] - eye[along]) * camera / (body + camera);
    return cross >= m->min && cross < m->max;
}

void pe_re_mirror_tint(uint32_t rgb, uint8_t colour[3]) {
    if (!rgb) return;
    for (int k = 0; k < 3; k++) {
        const unsigned scaled = colour[k] * ((rgb >> (8 * k)) & 0xFFu) / 0x80u;
        colour[k] = (uint8_t)(scaled > 255 ? 255 : scaled);
    }
}
