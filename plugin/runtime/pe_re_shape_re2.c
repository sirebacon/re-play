/* See pe_re_shape_re2.h. */
#include "pe_re_shape_re2.h"

#include <stdlib.h>
#include <string.h>

#include "pe_bytes.h"

/* The enemies with key shapes RE-Play reads, and the people a young G swells (SPL_SP.C Spl_sp40_00, Spl_sp44_00) */
int pe_re2_shape_kind(unsigned kind) {
    return kind == 0x22 || kind == 0x24 || kind == 0x28 || kind == 0x2B || kind == 0x30 || kind == 0x31 || kind == 0x33 ||
           kind == 0x34 || kind == 0x36 || kind == 0x40 || kind == 0x44 || kind == 0x46;
}

/* The tongue's shapes as RE2 blends them (Tongue_Rno 1 to 6): 17 frames' wait, the first shape in two frames,
 * the second in four, the last seven one a frame, then all but the last cleared, and that one out in a frame */
static const PeReShapeRamp k_tongue[] = {
    {17, 0, 0, PE_RE_RAMP_SHOWS, 2048},
    {0, 1, 1, 0, 1024},
    {0, 2, 8, PE_RE_RAMP_CLEARS, 4096},
    {0, 8, 8, PE_RE_RAMP_HIDES, -4096},
};

void pe_re2_shape_licker(PeReShape *s, PeReShapeMotion *m) {
    pe_re_shape_begin(s), *m = (PeReShapeMotion){0};
    s->hidden |= 1u << PE_RE2_LICKER_TONGUE;
}

void pe_re2_shape_licker_tongue(PeReShapeMotion *m) {
    if (!m->ramp.on) pe_re_ramp_start(&m->ramp);
}

int pe_re2_shape_licker_step(PeReShape *s, PeReShapeMotion *m) {
    return pe_re_ramp_step(s, PE_RE2_LICKER_TONGUE, k_tongue, sizeof k_tongue / sizeof *k_tongue, &m->ramp);
}

/* Em30_iki and Em34_iki: a breath, 64 frames */
static const int8_t k_breath[64] = {
    12, 23, 35, 43, 51, 60, 66, 71, 75, 79, 82, 86, 89, 92, 94, 96, 97, 98, 99, 100, 99, 98,
    97, 96, 94, 92, 89, 87, 85, 83, 80, 78, 75, 72, 68, 65, 62, 58, 54, 49, 44, 39, 34, 29,
    24, 19, 13, 7, 0, -6, -15, -11, -26, -30, -32, -34, -35, -35, -34, -31, -25, -20, -10, 0};

static int breath(const PeReShapeMotion *m) { return k_breath[m->iki & 63]; }
static void breathe(PeReShapeMotion *m) { m->iki = (m->iki + 1) & 63; }
static int rnd(const PeReShapeHost *h) { return h && h->rnd ? (int)(h->rnd(h->ctx) & 0xFF) : 0; }
static void burst(const PeReShapeHost *h, uint32_t bit, int dir, unsigned part, const int16_t ofs[3]) {
    static const int16_t middle[3] = {0, 0, 0};
    if (h && h->burst) h->burst(h->ctx, bit, dir, part, ofs ? ofs : middle);
}
static void add(int16_t *w, int by) { *w = (int16_t)(*w + by); }
static void less(int16_t *w, int by) { *w = (int16_t)(*w - by); if (*w < 0) *w = 0; }
static void half(int16_t *w) { *w = (int16_t)(*w >> 1); }

/* ---- G's first form ---- */

enum { G1_CHEST = 1, G1_SHOULDERS = 2, G1_ARM = 4, G1_FOREARM = 5, G1_HAND = 6, G1_MANS_HAND = 16, G1_SHAPED = 0x76 };

void pe_re2_shape_g1_before(PeReShape *s, PeReShapeMotion *m) {
    pe_re_shape_begin(s);
    *m = (PeReShapeMotion){.sign = 1};
    s->root_y = 0xEB8;
    for (unsigned p = 0; p < 16; p++) {
        s->size[p][0] = s->size[p][2] = 0xC28, s->size[p][1] = 0xEB8;
        if (!(G1_SHAPED >> p & 1)) s->sized |= 1u << p;
    }
    s->weight[G1_CHEST][0] = s->weight[G1_SHOULDERS][0] = 0x1000;
    pe_re_shape_move(s, G1_CHEST), pe_re_shape_move(s, G1_SHOULDERS);
    s->weight[G1_ARM][0] = 0x1000;
    pe_re_shape_move(s, G1_ARM), pe_re_shape_place(s, G1_ARM);
    s->weight[G1_FOREARM][0] = 0x1000;
    pe_re_shape_move(s, G1_FOREARM);
    s->mesh[G1_HAND] = G1_MANS_HAND + 1;
}

static void g1_tremble(PeReShape *s, PeReShapeMotion *m) {
    add(&s->weight[G1_SHOULDERS][0], m->t1 * m->sign);
    m->sign = (int8_t)-m->sign;
}

/* His mouth (Em30_kuchi_mv), a frame of `says`: a place for its picture and the frames it stays there, 0xFF the end.
 * Each move of the picture is by the two places' difference and they add up (Texture_Move), so one cut off midway
 * leaves it where it was. */
enum { G1_EYE_SLIDE, G1_MOUTH_SLIDE };
static const uint8_t k_g1_says[][2] = {{0, 5}, {1, 4}, {2, 0x40}, {1, 4}, {0, 2}, {0xFF, 0}},        /* mv09_01 */
                     k_g1_says_again[][2] = {{0, 5}, {1, 4}, {2, 0x28}, {1, 4}, {0, 2}, {0xFF, 0}};   /* mv09 */
static void g1_talks(PeReShape *s, PeReShapeMotion *m, const uint8_t (*says)[2]) {
    static const uint8_t k_place[3][2] = {{0, 47}, {62, 67}, {95, 67}};
    const uint8_t *now = says[m->talk.seq];
    if (now[0] == 0xFF) return;
    if (m->talk.timer) { m->talk.timer--; return; }
    for (int c = 0; c < 2; c++)
        s->slide[G1_MOUTH_SLIDE][c] = (int8_t)(s->slide[G1_MOUTH_SLIDE][c] + k_place[now[0]][c] - k_place[m->talk.place][c]);
    m->talk.timer = now[1], m->talk.place = now[0], m->talk.seq++;
}

void pe_re2_shape_g1_change(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h, int step, int frame,
                            int frame_after, int left, int dir) {
    int16_t *chest = s->weight[G1_CHEST], *shoulders = s->weight[G1_SHOULDERS], *arm = s->weight[G1_ARM];
    breathe(m);
    if (step < 4) {
        chest[0] = shoulders[0] = (int16_t)(0x1000 - breath(m) * 5);
        pe_re_shape_move(s, G1_CHEST), pe_re_shape_move(s, G1_SHOULDERS);
    }
    switch (step) {
    case 2:
        m->t1 = 5, m->sign = 1;
        if (frame_after == 0x76) s->mesh[G1_HAND] = 0;     /* the hand it will fight with */
        break;
    case 3:
        if (left >= 40) break;
        g1_tremble(s, m), m->t1 += 5;
        pe_re_shape_move(s, G1_SHOULDERS);
        break;
    case 4:
        g1_talks(s, m, k_g1_says);
        s->root_y = 0x1000;
        for (unsigned p = 0; p < 16; p++) {
            s->size[p][0] += 30, s->size[p][1] += 10, s->size[p][2] += 30;
            if (s->size[p][2] > 0x1000) s->sized &= ~(1u << p), s->size[p][2] = 0x1000;
        }
        if (frame == 15) {
            static const struct { uint32_t bit; int16_t ofs[3]; } k_blood[] = {
                {0x1000, {100, 0, -200}}, {0x11000, {100, -200, -200}}, {0xC18, {100, -400, -200}},
                {0x830, {100, -600, -200}}, {0x10830, {100, 200, -200}}};
            for (unsigned i = 0; i < sizeof k_blood / sizeof *k_blood; i++)
                burst(h, k_blood[i].bit, dir, G1_SHOULDERS, k_blood[i].ofs);
        }
        if (frame >= 21) {
            less(&chest[0], 200), less(&shoulders[0], 200);
            add(&arm[0], -200), add(&arm[1], 200);
            if (arm[0] < 0) arm[0] = 0, arm[1] = 0x1000;
            pe_re_shape_move(s, G1_CHEST), pe_re_shape_move(s, G1_ARM);
        }
        g1_tremble(s, m);
        pe_re_shape_move(s, G1_SHOULDERS);
        less(&s->weight[G1_FOREARM][0], 100);
        pe_re_shape_move(s, G1_FOREARM), pe_re_shape_place(s, G1_FOREARM);
        m->t3 = 10;
        if (!frame_after) memset(&m->talk, 0, sizeof m->talk);
        if (!frame_after) m->iki = 0;                      /* the move is over: the next step starts its breath */
        break;
    case 5:
        chest[0] = shoulders[0] = (int16_t)(-breath(m) * 5);
        pe_re_shape_move(s, G1_CHEST), pe_re_shape_move(s, G1_SHOULDERS);
        if (m->t1 > 0) g1_tremble(s, m), m->t1 -= 10;
        if (left < 70) {
            less(&arm[1], m->t3 * 10), m->t3++;
            pe_re_shape_move(s, G1_ARM);
        }
        break;
    case 6: case 7:
        pe_re_shape_place(s, G1_FOREARM);
        if (step == 6 && !frame_after) m->talk.timer = m->talk.seq = 0;      /* his move starts again, and he with it */
        g1_talks(s, m, k_g1_says_again);
        break;
    default: break;
    }
}

/* ---- G's fourth form ---- */

enum { G4_PARTS = 27, G4_NEW_HEAD = 10, G4_OLD_HEAD = PE_RE2_G4_NECK };

void pe_re2_shape_g4_upright(PeReShape *s, PeReShapeMotion *m) {
    pe_re_shape_begin(s);
    *m = (PeReShapeMotion){.sign = 1, .lead = 2, .other = 3};
    for (unsigned p = 0; p < G4_PARTS; p++) s->weight[p][0] = 0x1000, pe_re_shape_move(s, p);
    pe_re_shape_place(s, 0);
    pe_re_shape_move(s, G4_NEW_HEAD);
    s->stiff = 1, s->nod.part = G4_OLD_HEAD;
}

void pe_re2_shape_g4_beast(PeReShape *s, PeReShapeMotion *m) {
    pe_re_shape_begin(s);
    *m = (PeReShapeMotion){.sign = 1, .lead = 2, .other = 3, .mouth = 1};
    for (unsigned p = 0; p < G4_PARTS; p++) pe_re_shape_move(s, p);
    pe_re_shape_place(s, 0);
    s->nod.part = G4_OLD_HEAD;
}

static void g4_blood(const PeReShapeHost *h, unsigned part, int size) {
    const uint32_t bit = (uint32_t)((rnd(h) & 1) << 16 | ((rnd(h) << 2) + size));
    burst(h, bit, rnd(h) << 4, part, NULL);
}

void pe_re2_shape_g4_change(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h, int step, int left, int frame_after) {
    int16_t *head = &s->weight[G4_NEW_HEAD][0], *old = &s->weight[G4_OLD_HEAD][0];
    const int odd = step < 4 ? left & 1 : m->t0 & 1, sign = odd ? -1 : 1;
    switch (step) {
    case 2: m->t1 = 0x1000, left = 150; /* fall through */
    case 3: {
        int16_t *last = head;                              /* the game goes on with whichever it used last */
        *head = (int16_t)(m->t1 + breath(m) * 3);
        if (left < 80) {
            add(head, (rnd(h) & 0x3F) * sign);
            if (!odd) g4_blood(h, 11, 0x830), g4_blood(h, 15, 0x830), last = &s->weight[15][0];
        }
        if (left < 30) {
            if (!odd) g4_blood(h, 11, 0x1000), g4_blood(h, 15, 0x1000), last = &s->weight[15][0];
            add(last, (rnd(h) & 0x3F) * sign);
            breathe(m);
            *old = (int16_t)(m->t1 + breath(m) * 3);
            pe_re_shape_move(s, G4_OLD_HEAD);
            m->t1 -= 0x30;
        }
        breathe(m);
        pe_re_shape_move(s, G4_NEW_HEAD);
        break;
    }
    case 4: m->t1 = 0, m->t0 = -1; /* fall through */
    case 5: {
        const int turn = m->t0 & 1 ? -1 : 1;
        for (unsigned p = 0; p < G4_PARTS; p++) {
            if (p == G4_NEW_HEAD || p == G4_OLD_HEAD) continue;
            less(&s->weight[p][0], 0x40), pe_re_shape_move(s, p);
        }
        if (frame_after && !m->mouth) {
            add(head, rnd(h) * turn - m->t1);
            if (*head < 0) *head = 0, s->stiff = 0, m->mouth = 1, m->mode = 4, m->step = 0;
            less(old, m->t1);
        }
        m->t1 += 2;
        const int shake = (rnd(h) & 0x3F) * turn;
        add(head, shake), add(old, shake);
        pe_re_shape_move(s, G4_NEW_HEAD), pe_re_shape_move(s, G4_OLD_HEAD);
        m->t0++;
        if (frame_after == 120) m->mode = 3, m->step = 0;
        if (frame_after == 140) m->mode = 4, m->step = 0;
        if ((frame_after & 1) && frame_after < 45)
            g4_blood(h, 11, 0x1000), g4_blood(h, 15, 0xC18), g4_blood(h, 16, 0x1000);
        break;
    }
    case 6: *head = *old = 0, m->mouth = 1, s->stiff = 0; break;
    default: break;
    }
}

void pe_re2_shape_g4_neck(PeReShape *s, PeReShapeMotion *m, int how, int her, int clip) {
    enum { PACE = 0x10, FAR = 0xE4, DROPS = -712 };
    static const int16_t k_drop[4] = {-128, -358, -412, -512};     /* by the first four of its new head's shapes */
    if (how != PE_RE2_NECK_STAYS) {                                /* Rot_neck_em_n */
        int to = how == PE_RE2_NECK_AHEAD ? clip : her;
        to = ((to + 0x800) & 0xFFF) - 0x800;
        if (((to + FAR) & 0xFFF) > 2 * FAR) to = to < 0 ? -FAR : FAR;
        const int off = (PACE + to - m->neck - clip) & 0xFFF;
        m->neck = (int16_t)(m->neck + (off & 0x800 ? -PACE : PACE));
        if (off < 2 * PACE) m->neck = (int16_t)(to - clip);
    }
    int yaw = m->neck & 0xFFF, drop = 0;
    if (yaw > 0x800) yaw -= 0xFFF;                                 /* (one short of the circle, as RE2 has it) */
    for (int i = 0; !s->stiff && i < 4; i++) drop += (k_drop[i] * 16 * s->weight[G4_NEW_HEAD][i]) >> 16;
    s->nod.part = G4_OLD_HEAD, s->nod.yaw = (int16_t)yaw;
    s->nod.pitch = (int16_t)(drop < DROPS ? DROPS : drop > 0 ? 0 : drop);
}

void pe_re2_shape_g4_looks(PeReShape *s, PeReShapeMotion *m, int ahead, const int *her, int clip) {
    pe_re2_shape_g4_neck(s, m, ahead ? PE_RE2_NECK_AHEAD : her ? PE_RE2_NECK_FOLLOWS : PE_RE2_NECK_STAYS, her ? *her : 0, clip);
}

void pe_re2_shape_g4_neck_from(PeReShape *s, PeReShapeMotion *m, const PeReShape *room) {
    if (!room || !room->on || room->nod.part != G4_OLD_HEAD) return;
    m->neck = (int16_t)(room->nod.yaw < 0 ? room->nod.yaw - 1 : room->nod.yaw);   /* (drawn one short of the circle) */
    s->nod = room->nod;
}

void pe_re2_shape_g4_rest(PeReShapeMotion *m) { m->mouth = 1, m->mode = 5, m->step = 0; }

/* Its three eyes (Em34_Me): each springs within its own limits, down then across; every 32 frames of its move
 * each picks a new place (the small middle eye within 10, the others within 15); dead, they settle and stay */
static const PeReDriftRule k_g4_eye_down = {-17, 18, 3, 2, 3}, k_g4_eye_across = {-12, 15, 3, 2, 3},
                           k_g4_eye_small = {-5, 5, 3, 2, 3};

void pe_re2_shape_g4_eyes(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h, int frame, int dead) {
    static const int8_t k_far[3] = {15, 10, 15}, k_dead[3][2] = {{5, 0}, {0, 5}, {7, -8}};
    if (dead && !m->looks_still) {
        m->looks_still = 1;
        for (int e = 0; e < 3; e++) m->look[e][0].to = k_dead[e][0], m->look[e][1].to = k_dead[e][1];
    }
    if (!m->looks_still && !(frame & 31) && frame + 1 != m->t2)   /* (t2: the frame before, plus one) */
        for (int e = 0; e < 3; e++) {
            const int far = k_far[e], down = far - rnd(h) % (2 * far), across = far - rnd(h) % (2 * far);
            m->look[e][0].to = (int8_t)down, m->look[e][1].to = (int8_t)across;
        }
    m->t2 = (int16_t)(frame + 1);
    for (int e = 0; e < 3; e++) {
        pe_re_drift_step(e == 1 ? &k_g4_eye_small : &k_g4_eye_down, &m->look[e][0]);
        pe_re_drift_step(e == 1 ? &k_g4_eye_small : &k_g4_eye_across, &m->look[e][1]);
        s->slide[e][0] = m->look[e][1].at, s->slide[e][1] = m->look[e][0].at;
    }
}

/* Em34_kuchi_mv0 and mv3 to mv6 on the new head's three jaw shapes. `lead` is the one of the last two that
 * opens furthest (Kuchi_no), `other` the other. RE2 has modes 1 and 2 too, but nothing starts them. */
static void g4_jaws_open(PeReShapeMotion *m, const PeReShapeHost *h) {   /* which way, and how far */
    static const int16_t k_open[32] = {
        812, 1900, 63, 900, 1500, 963, 100, 697, 1320, 1597, 32, 530, 1435, 349, 130, 59,
        456, 1912, 756, 692, 1287, 1592, 896, 1400, 30, 478, 597, 960, 687, 1364, 974, 43};
    const int first = rnd(h), shift = rnd(h) & 3;
    m->lead = (uint8_t)(2 + (first >> shift & 1)), m->other = (uint8_t)(5 - m->lead);
    m->m0 = 0, m->m1 = (int16_t)(k_open[rnd(h) & 31] + 0x800);
}

static void g4_jaws(int16_t *w, PeReShapeMotion *m, const PeReShapeHost *h) {
    int16_t *lead = &w[m->lead], *other = &w[m->other];
    switch (m->mode) {
    case 0:                                                /* breathing: each shape in turn, a wave long */
        if (!m->step) m->step = 1, m->iki = 0;
        if (m->step == 1) half(&w[1]), half(&w[2]), w[3] = (int16_t)(breath(m) * 16);
        else w[m->step == 2 ? 1 : 2] = (int16_t)(breath(m) * 16);
        if (m->iki == 63) m->step = m->step == 3 ? 1 : m->step + 1;
        breathe(m);
        return;
    case 3:                                                /* shut, past shut, and back */
        if (!m->step) m->step = 1, m->m0 = 8;
        if (m->step == 1) {
            add(lead, -m->m0), less(other, m->m0);
            m->m0 = (int16_t)(m->m0 * 2);
            half(&w[1]);
            if (*lead < -824) *lead = -824;
            if (*lead == -824 && !*other) m->step = 2, m->m0 = 0;
        } else if (m->step == 2) {
            add(lead, m->m0), m->m0++;
            if (*lead > 0) *lead = 0, m->step = 3;
        } else m->mode = m->step = 0;
        return;
    case 4:                                                /* open */
        if (!m->step) {
            g4_jaws_open(m, h), m->step = 1;
            lead = &w[m->lead], other = &w[m->other];
        }
        add(lead, m->m0), m->m0 += 8, add(other, m->m0 / 3);
        if (*other > 0x1000 - m->m1) *other = (int16_t)(0x1000 - m->m1);
        half(&w[1]);
        if (*lead > m->m1) *lead = m->m1, m->mode = 6, m->step = 0;
        return;
    case 5:                                                /* close */
        if (!m->step) m->step = 1, m->m0 = 0;
        less(lead, m->m0), less(other, m->m0);
        m->m0 += 2;
        half(&w[1]);
        if (!*lead && !*other) m->mode = m->step = 0;
        return;
    case 6: {                                              /* open, working from one side to the other */
        if (!m->step) m->iki = 0, m->step = 1, m->m0 = 0, m->turned = 0, m->m1 = (int16_t)((rnd(h) >> 1) + 128);
        const int over = m->step == 1, way = over ? 1 : -1, pace = over ? 4 : 2;
        if (over) half(&w[1]);
        add(lead, -way * m->m0), add(other, way * m->m0);
        if (!m->turned) m->m0 = (int16_t)(m->m0 + pace > 256 ? 256 : m->m0 + pace);
        else if ((m->m0 = (int16_t)(m->m0 - pace * 2)) < 0) {
            m->m1 = (int16_t)(*other - way * ((rnd(h) >> 1) + (over ? 312 : 376)));
            m->step = over ? 2 : 1, m->m0 = 0, m->turned = 0;
            breathe(m);
            return;
        }
        if (!m->turned && (over ? *other > m->m1 : *other < m->m1)) m->turned = 1;
        breathe(m);
        return;
    }
    default: m->mode = m->step = 0; return;
    }
}

void pe_re2_shape_g4_mouth(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h) {
    if (!m->mouth) return;
    g4_jaws(s->weight[G4_NEW_HEAD], m, h);
    pe_re_shape_move(s, G4_NEW_HEAD);
}

/* ---- bodies that swell as they die ---- */

/* Em28_die00_hen and Em34_die00_hen: a heave's eight steps, after which it rests */
static const int8_t k_heave[8] = {31, 40, 22, -20, -30, 10, 22, 0};

static void sized(PeReShape *s, unsigned part) {
    s->sized |= 1u << part;
    for (int c = 0; c < 3; c++) s->size[part][c] = 0x1000;
}

enum { G4_SWELLS = 4, G4_SHRINKS = 0x2EF };            /* its head's shape; its body and limbs, parts 0-3, 5-7 and 9 */

static void g4_spray(const PeReShapeHost *h, unsigned part, int x, int y, uint32_t kinds, int size, int shift) {
    int16_t ofs[3] = {(int16_t)x, (int16_t)y, 0};
    if (part == G4_NEW_HEAD) ofs[0] = (int16_t)(x - rnd(h) * 2), ofs[1] = (int16_t)(y - rnd(h) * 2), ofs[2] = (int16_t)(125 - rnd(h) * 2);
    else ofs[1] = (int16_t)(y - rnd(h)), ofs[2] = (int16_t)(64 - rnd(h));
    const uint32_t kind = kinds + (uint32_t)(rnd(h) & 1), amount = (uint32_t)((rnd(h) << shift) + size);
    burst(h, kind << 16 | amount, rnd(h) << 4, part, ofs);
}

/* (EM34.C sprays half as much in the Extreme Battle, which RE-Play hasn't) */
void pe_re2_shape_g4_falls(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h, int frame) {
    if (!(s->sized & 1))
        for (unsigned p = 0; p < G4_PARTS; p++) if (G4_SHRINKS >> p & 1) sized(s, p);
    if (frame >= 11 && frame < 90) {
        g4_spray(h, G4_NEW_HEAD, 925, 125, 0, 0x13E8, 2);
        g4_spray(h, G4_NEW_HEAD, 925, 125, 0, 0xC18, 2);
    }
    if (frame >= 91 && !(frame & 3)) {
        g4_spray(h, G4_NEW_HEAD, 925, 125, 0, 0x1000, 3);
        g4_spray(h, G4_NEW_HEAD, 925, 125, 0, 0x830, 3);
    }
    if ((frame >= 6 && frame < 35) || (frame >= 61 && frame < 90)) g4_spray(h, G4_OLD_HEAD, 300, 414, 16, 0x17D0, 2);
    if (frame >= 6 && !(frame & 3)) g4_spray(h, G4_OLD_HEAD, 200, 414, 16, 0x1000, 2);
    if (frame == 50) s->wet |= 1u << G4_NEW_HEAD;
    if (frame >= 60) {   /* (its Move_cnt is a frame on by then) */
        int16_t *w = &s->weight[G4_NEW_HEAD][G4_SWELLS];
        add(w, 4);
        if (*w > 0x800) *w = 0x800;
        s->root_y = (int16_t)(s->root_y - 4 < 0x800 ? 0x800 : s->root_y - 4);
        pe_re_shape_move(s, G4_NEW_HEAD);
    }
    m->swell.frame = 0;
}

int pe_re2_shape_g4_swells(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h) {
    int16_t *w = &s->weight[G4_NEW_HEAD][G4_SWELLS];
    if (m->swell.over) return 1;
    if (!m->swell.frame) s->root_y = 0x1000, m->swell.at = 0, m->swell.wait = (uint8_t)((rnd(h) & 0x1F) + 10);
    if (s->size[0][0] > 128)
        for (unsigned p = 0; p < G4_PARTS; p++)
            for (int c = 0; (G4_SHRINKS >> p & 1) && c < 3; c++) s->size[p][c] = (int16_t)(s->size[p][c] - 8);
    if (!(m->swell.frame & 7)) {
        g4_spray(h, G4_NEW_HEAD, 925, 125, 0, 0x1000, 3);
        g4_spray(h, G4_NEW_HEAD, 325, 125, 0, 0x1000, 3);
    }
    if (m->swell.frame < 30 && !(m->swell.frame & 3)) g4_spray(h, G4_OLD_HEAD, 200, 364, 16, 0x1000, 2);
    m->swell.frame++;
    add(w, 2);
    if (m->swell.wait) m->swell.wait--;
    else {
        add(w, k_heave[m->swell.at] * 2);
        if (++m->swell.at >= 8) m->swell.at = 0, m->swell.wait = (uint8_t)((rnd(h) & 0x1F) + 10);
    }
    pe_re_shape_move(s, G4_NEW_HEAD);
    return m->swell.over = *w > 5096;
}

/* it is where it was sent, and its next step leaves it there (at rest, or held at the end of its way) */
static int look_rests(const PeReDriftRule *r, PeReDrift d) {
    const int at = d.at;
    pe_re_drift_step(r, &d);
    return at == d.to && d.at == at;
}
int pe_re2_shape_g4_still(const PeReShapeMotion *m) {
    for (int e = 0; e < 3; e++)
        if (!look_rests(e == 1 ? &k_g4_eye_small : &k_g4_eye_down, m->look[e][0]) ||
            !look_rests(e == 1 ? &k_g4_eye_small : &k_g4_eye_across, m->look[e][1])) return 0;
    return m->looks_still;
}

/* ---- adult G ---- */

enum { ADULT_G_BODY = 1 };
/* Its eye slides its picture 3 texels down or up and 15 across; a turn keeps two thirds of its pace */
static const PeReDriftRule k_adult_g_down = {-3, 3, 3, 2, 3}, k_adult_g_across = {-15, 15, 3, 2, 3};

void pe_re2_shape_adult_g(PeReShape *s, PeReShapeMotion *m) {
    pe_re_shape_begin(s), *m = (PeReShapeMotion){0};
}

static void adult_g_looks(PeReShapeMotion *m, const PeReShapeHost *h) {
    if (m->looks_still) return;
    const int down = 3 - (int)(rnd(h) % 6), across = 15 - (int)(rnd(h) % 30);
    m->look[0][0].to = (int8_t)down, m->look[0][1].to = (int8_t)across;
}

static void adult_g_eye(PeReShape *s, PeReShapeMotion *m) {
    pe_re_drift_step(&k_adult_g_down, &m->look[0][0]), pe_re_drift_step(&k_adult_g_across, &m->look[0][1]);
    s->slide[0][0] = m->look[0][1].at, s->slide[0][1] = m->look[0][0].at;
}

void pe_re2_shape_adult_g_step(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h, const PeReShapes *data,
                               int sounded) {
    if (sounded) adult_g_looks(m, h);   /* somewhere new as its move makes a sound */
    adult_g_eye(s, m);
    /* it breathes: its body's first shape a little less than the file's, by the breath, five times over */
    const int rest = data ? data->part[ADULT_G_BODY].rest[0] : 0, w = rest - breath(m) * 5;
    s->weight[ADULT_G_BODY][0] = (int16_t)(w < -32768 ? -32768 : w > 32767 ? 32767 : w);
    breathe(m);
    pe_re_shape_move(s, ADULT_G_BODY), pe_re_shape_place(s, ADULT_G_BODY);
}

enum { ADULT_G_PARTS = 23, ADULT_G_ALL = (1 << ADULT_G_PARTS) - 1, ADULT_G_SWELLS = 1 };

void pe_re2_shape_adult_g_falls(PeReShapeMotion *m, const PeReShapeHost *h, int frame) {
    if (!((frame + 1) & 0xF)) adult_g_looks(m, h);
}

/* Its next heave: it waits, then its eight steps go on, the next wait already running */
static int adult_g_heaves(PeReShapeMotion *m, const PeReShapeHost *h, int longest, int least) {
    if (!m->swell.wait) m->swell.at = 0, m->swell.wait = (uint8_t)((rnd(h) & longest) + least);
    else m->swell.wait--;
    return m->swell.at;
}
static void adult_g_heaved(PeReShapeMotion *m) { if (m->swell.at >= 0 && ++m->swell.at >= 8) m->swell.at = -1; }

int pe_re2_shape_adult_g_swells(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h, int frame) {
    static const uint8_t k_dark[3] = {0x40, 0x60, 0x40}, k_darkens[3] = {1, 2, 4};
    int16_t *w = &s->weight[ADULT_G_BODY][ADULT_G_SWELLS];
    if (m->swell.over) return 1;
    if (!m->swell.frame) {
        for (unsigned p = 0; p < ADULT_G_PARTS; p++) if (p != ADULT_G_BODY) sized(s, p), s->level |= 1u << p;
        m->swell.at = -1, m->swell.wait = (uint8_t)((rnd(h) & 0x1F) + 8);
    }
    for (unsigned p = 0; p < ADULT_G_PARTS; p++) {
        if (p == ADULT_G_BODY || s->size[p][1] <= 20) continue;
        s->size[p][0] = (int16_t)(s->size[p][0] - 4), s->size[p][1] = (int16_t)(s->size[p][1] - 7);
        s->size[p][2] = (int16_t)(s->size[p][2] - 4);
    }
    add(w, 10);
    const int at = adult_g_heaves(m, h, 0x1F, 12);
    if (at >= 0) add(w, -k_heave[at] * 2);
    adult_g_heaved(m);
    if (*w > 0x1000) *w = 0x1000, m->swell.over = 1;
    if (!(m->swell.frame % 3)) {
        for (int i = 0; i < 3; i++) pe_re_shape_darken(s, k_darkens[i], k_dark);
        const int16_t ofs[3] = {(int16_t)(0x400 - (rnd(h) << 3)), -200, (int16_t)(0x400 - (rnd(h) << 3))};
        const uint32_t bit = (uint32_t)((rnd(h) << 3) + 0x830) | 0x90000;
        burst(h, bit, rnd(h) << 4, ADULT_G_BODY, ofs);
    }
    m->swell.frame++;
    if (!((frame + 1) & 7)) adult_g_looks(m, h);
    pe_re_shape_move(s, ADULT_G_BODY), pe_re_shape_place(s, ADULT_G_BODY);
    if (m->swell.over) {                                   /* only its back is left, its eye at (0, 10) */
        s->hidden |= ADULT_G_ALL & ~(1u << ADULT_G_BODY);
        m->look[0][0].to = 0, m->look[0][1].to = 10, m->looks_still = 1;
    }
    return m->swell.over;
}

int pe_re2_shape_adult_g_wobbles(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h) {
    const int at = adult_g_heaves(m, h, 0x3F, 16);
    if (at >= 0) s->weight[ADULT_G_BODY][ADULT_G_SWELLS] = (int16_t)(0x1000 + k_heave[at] * 3);
    adult_g_heaved(m);
    pe_re_shape_move(s, ADULT_G_BODY), pe_re_shape_place(s, ADULT_G_BODY);
    return look_rests(&k_adult_g_down, m->look[0][0]) && look_rests(&k_adult_g_across, m->look[0][1]);
}

/* ---- its growth out of the man it was in (Em28_Init's Type 0, Em28_mv08) ---- */

enum { ADULT_G_NECK = 2, ADULT_G_HEAD = 4, ADULT_G_LEFT = 9, ADULT_G_LEGS = 13, ADULT_G_ARM = 16, ADULT_G_CLAW = 18 };
enum { SHRUNK = 1, ARM_LONG = 2, ARM_WIDE = 4, CLAW_LONG = 8, CLAW_WIDE = 16 };   /* PeReShapeMotion.t1 */
/* Its swelling, a frame of 32 each (Em28_mv08_hen) */
static const int8_t k_adult_g_pulse[32] = {
    5, 14, 26, 37, 44, 48, 50, 48, 45, 40, 33, 26, 19, 14, 7, 0,
    -5, -10, -15, -19, -23, -26, -28, -30, -29, -27, -23, -19, -16, -11, -6, -1};

static void adult_g_sizes(PeReShape *s, unsigned first, unsigned n, int x, int y, int z) {
    for (unsigned p = first; p < first + n; p++)
        s->sized |= 1u << p, s->size[p][0] = (int16_t)x, s->size[p][1] = (int16_t)y, s->size[p][2] = (int16_t)z;
}
static void adult_g_adds(PeReShape *s, unsigned first, unsigned n, int axis, int by) {
    for (unsigned p = first; p < first + n; p++) add(&s->size[p][axis], by);
}
static void adult_g_whole(PeReShape *s, unsigned first, unsigned n) {   /* neither its size nor its parent's counts */
    for (unsigned p = first; p < first + n; p++) s->sized &= ~(1u << p), s->follows &= ~(1u << p);
}
/* Toward the picture's own colours, red and blue a step a frame, as far as the first part's have to go */
static void adult_g_clears(PeReShape *s, unsigned first, unsigned last) {
    if (s->rgb[first][0] == 0x80) return;
    s->rgb[first][0]++, s->rgb[first][2]++;
    for (unsigned p = first + 1; p <= last; p++) s->rgb[p][0]++, s->rgb[p][2]++;
}
static void adult_g_bleeds(const PeReShapeHost *h, uint32_t bit, unsigned part, const int16_t ofs[3]) {
    burst(h, bit, rnd(h) << 4, part, ofs);
}
static uint32_t adult_g_splash(const PeReShapeHost *h, int wide) {   /* one of two ways */
    const uint32_t way = (uint32_t)((rnd(h) & 1) << 3) + 8;
    return way << 16 | (uint32_t)((rnd(h) << wide) + 0xC18);
}
static void adult_g_from_back(const PeReShapeHost *h, uint32_t bit) {
    const int x = 0x3F4 - (rnd(h) << 2);
    const int16_t ofs[3] = {(int16_t)x, -200, (int16_t)(0x200 - (rnd(h) << 2))};
    adult_g_bleeds(h, bit, ADULT_G_BODY, ofs);
}
static void adult_g_near(const PeReShapeHost *h, int16_t ofs[3]) {
    for (int c = 0; c < 3; c++) ofs[c] = (int16_t)(0x40 - (rnd(h) & 0x7F));
}

void pe_re2_shape_adult_g_before(PeReShape *s, PeReShapeMotion *m) {
    static const uint32_t k_follow = 1u << 3 | 1u << 4 | 7u << 10 | 3u << 14 | 1u << 17 | 0x1Fu << 18;
    pe_re2_shape_adult_g(s, m);
    for (unsigned p = 0; p < ADULT_G_PARTS; p++) for (int c = 0; c < 3; c++) s->size[p][c] = 0x1000;
    s->weight[ADULT_G_BODY][0] = 0x1000;
    pe_re_shape_move(s, ADULT_G_BODY), pe_re_shape_place(s, ADULT_G_BODY);
    adult_g_sizes(s, ADULT_G_NECK, 2, 0, 0x1000, 0x1000), adult_g_sizes(s, ADULT_G_HEAD, 1, 0x200, 0x1000, 0x1000);
    adult_g_sizes(s, ADULT_G_LEFT, 4, 0x1000, 0, 0x1000), adult_g_sizes(s, ADULT_G_LEGS, 3, 0x1000, 0, 0x1000);
    adult_g_sizes(s, ADULT_G_ARM, 2, 0x400, 0xC00, 0x400), adult_g_sizes(s, ADULT_G_CLAW, 5, 0x800, 0xC00, 0x800);
    s->follows = k_follow;
    s->tinted = 1u << ADULT_G_NECK | 1u << ADULT_G_HEAD | 0xFu << ADULT_G_LEFT | 7u << ADULT_G_LEGS | 3u << ADULT_G_ARM;
    for (unsigned p = 0; p < ADULT_G_PARTS; p++)
        if (s->tinted >> p & 1) s->rgb[p][0] = s->rgb[p][2] = 0x60, s->rgb[p][1] = 0x80;
}

void pe_re2_shape_adult_g_glances(PeReShapeMotion *m, const PeReShapeHost *h) { adult_g_looks(m, h); }
void pe_re2_shape_adult_g_looks_ahead(PeReShapeMotion *m) { m->look[0][0].to = m->look[0][1].to = 0; }

void pe_re2_shape_adult_g_grows(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h) {
    const int t = m->t0, odd = t & 1;
    int16_t *body = &s->weight[ADULT_G_BODY][0], ofs[3];
    if (t >= 2 && t < 15)
        for (int i = 0; i < 2; i++) adult_g_from_back(h, (uint32_t)((rnd(h) << 3) + 0x17D0) | (i ? 0x100000 : 0x80000));
    if (t >= 2 && !(m->t1 & SHRUNK)) {
        add(body, -k_adult_g_pulse[m->t2] * 3);
        m->t2 = (int16_t)((m->t2 + 1) & 0x1F);
        if (*body < 0) *body = 0, m->t1 |= SHRUNK;
        pe_re_shape_move(s, ADULT_G_BODY), pe_re_shape_place(s, ADULT_G_BODY);
        if (!(m->t2 & 1)) adult_g_from_back(h, adult_g_splash(h, 3));
    }
    const int pulse = k_adult_g_pulse[m->t2] * 3;
    if (t >= 0xE7) {                                       /* its head */
        if (s->size[ADULT_G_HEAD][0] < 0x1000) {
            adult_g_adds(s, ADULT_G_HEAD, 1, 0, odd * 100 - 10);
            if (s->rgb[ADULT_G_NECK][0] != 0x80) {
                adult_g_clears(s, ADULT_G_NECK, ADULT_G_NECK);
                s->rgb[ADULT_G_HEAD][0]++, s->rgb[ADULT_G_HEAD][2]++;
            }
        } else adult_g_whole(s, ADULT_G_HEAD, 1);
    }
    if (t >= 0xA1) {                                       /* its neck */
        if (s->size[ADULT_G_NECK][0] < 0x1000) {
            adult_g_adds(s, ADULT_G_NECK, 2, 0, odd * 70 + 10);
            adult_g_near(h, ofs), ofs[1] = 0x40;
            adult_g_bleeds(h, (uint32_t)((rnd(h) << 2) + 0x1000) | 0x80000, ADULT_G_NECK, ofs);
            ofs[1] = -0x40;
            adult_g_bleeds(h, adult_g_splash(h, 2), ADULT_G_NECK, ofs);
        } else {
            adult_g_whole(s, ADULT_G_NECK, 2);
            if (!(t & 7)) adult_g_near(h, ofs), adult_g_bleeds(h, adult_g_splash(h, 2), ADULT_G_NECK, ofs);
        }
    }
    if (t >= 0x65) {                                       /* its left arm */
        if (s->size[ADULT_G_LEFT][1] < 0x1000) adult_g_adds(s, ADULT_G_LEFT, 4, 1, pulse);
        else adult_g_whole(s, ADULT_G_LEFT, 4), adult_g_clears(s, ADULT_G_LEFT, ADULT_G_LEFT + 3);
        if (m->t2 < 15 || !(t & 7))
            adult_g_near(h, ofs), adult_g_bleeds(h, (uint32_t)((rnd(h) << 3) + 0x830) | 0x80000, ADULT_G_LEFT, ofs);
    }
    if (t >= 0x3D) {                                       /* a leg */
        if (s->size[ADULT_G_LEGS][1] < 0x1000) adult_g_adds(s, ADULT_G_LEGS, 3, 1, odd * 80 + 20);
        else adult_g_whole(s, ADULT_G_LEGS, 3), adult_g_clears(s, ADULT_G_LEGS, ADULT_G_LEGS + 2);
    }
    if (t < 2) return;
    int16_t (*arm)[3] = &s->size[ADULT_G_ARM], (*claw)[3] = &s->size[ADULT_G_CLAW];   /* the rest */
    if (arm[0][1] < 0x1000 && !(m->t1 & ARM_LONG)) {
        adult_g_adds(s, ADULT_G_ARM, 2, 1, pulse);
        adult_g_near(h, ofs), adult_g_bleeds(h, adult_g_splash(h, 3), ADULT_G_ARM, ofs);
    } else {
        arm[0][1] = arm[1][1] = 0x1000, m->t1 |= ARM_LONG;
        if (t >= 0xC9) adult_g_clears(s, ADULT_G_ARM, ADULT_G_ARM + 1);
    }
    if (arm[0][0] < 0x1000 && !(m->t1 & ARM_WIDE)) adult_g_adds(s, ADULT_G_ARM, 2, 0, pulse), adult_g_adds(s, ADULT_G_ARM, 2, 2, pulse);
    else {
        for (int p = 0; p < 2; p++) arm[p][0] = arm[p][2] = 0x1000;
        m->t1 |= ARM_WIDE, adult_g_whole(s, ADULT_G_ARM, 2);
    }
    if (claw[0][1] < 0x1000 && !(m->t1 & CLAW_LONG)) adult_g_adds(s, ADULT_G_CLAW, 5, 1, pulse);
    else {
        for (int p = 0; p < 5; p++) claw[p][1] = 0x1000;
        m->t1 |= CLAW_LONG, adult_g_whole(s, ADULT_G_CLAW, 5);
    }
    if (claw[0][0] < 0x1000 && !(m->t1 & CLAW_WIDE))
        for (int c = 0; c < 3; c += 2)
            adult_g_adds(s, ADULT_G_CLAW, 1, c, odd * 20 + 10), adult_g_adds(s, ADULT_G_CLAW + 1, 4, c, odd * 10 + 10);
    else {
        for (int p = 0; p < 5; p++) claw[p][0] = claw[p][2] = 0x1000;
        m->t1 |= CLAW_WIDE, adult_g_whole(s, ADULT_G_CLAW, 5);
    }
}

void pe_re2_shape_adult_g_grown(PeReShape *s, PeReShapeMotion *m) {
    s->weight[ADULT_G_BODY][0] = 0, adult_g_whole(s, ADULT_G_ARM, 7);
    pe_re2_shape_adult_g_looks_ahead(m);
}

/* Its eye slides, and once its body has shrunk to its own shape it breathes */
void pe_re2_shape_adult_g_grew(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h) {
    if (m->t1 & SHRUNK) pe_re2_shape_adult_g_step(s, m, h, NULL, 0);
    else adult_g_eye(s, m);
}

/* ---- G's second form ---- */

enum { G2_BODY = 1, G2_ARM = 2, G2_EYE = 4, G1_EYE = 4 };
enum { G2_EYE_STILL, G2_EYE_BLINKS, G2_EYE_FLUTTERS };
/* Its eye slides its picture from 17 texels one way to 20 the other, on both axes (G3's the same) */
static const PeReDriftRule k_g2_eye = {-17, 20, 3, 2, 3};

void pe_re2_shape_g2(PeReShape *s, PeReShapeMotion *m) {
    pe_re_shape_begin(s), *m = (PeReShapeMotion){0};
}

static void g2_look(PeReShapeMotion *m, const PeReShapeHost *h, int far) {
    const int across = far - rnd(h) % (2 * far), down = far - rnd(h) % (2 * far);
    m->look[0][1].to = (int8_t)across, m->look[0][0].to = (int8_t)down;
}

void pe_re2_shape_g2_roar(PeReShape *s, PeReShapeMotion *m, const PeReShapes *data, int frame) {
    int16_t *arm = s->weight[G2_ARM];
    if (!m->lead) {   /* the roar starts its body from where the file has it */
        m->lead = 1;
        if (data) memcpy(s->weight[G2_BODY], data->part[G2_BODY].rest, sizeof s->weight[G2_BODY]);
    }
    if (frame >= 61 && frame < 92) arm[1] = (int16_t)(arm[1] + 64), arm[0] = (int16_t)(arm[0] + 128);
    pe_re_shape_move(s, G2_ARM);
    if (frame >= 21 && !m->mouth) {   /* its body fills out, and from then on it breathes */
        int16_t *w = &s->weight[G2_BODY][0];
        *w = (int16_t)(*w + 64);
        if (*w > 0x1000) *w = 0x1000, m->mouth = 1;
        pe_re_shape_move(s, G2_BODY);
    }
}

void pe_re2_shape_g2_hurt(PeReShapeMotion *m) {
    if (m->mode != G2_EYE_FLUTTERS) m->mode = G2_EYE_BLINKS, m->step = 0;
}

void pe_re2_shape_g2_dies(PeReShapeMotion *m) {
    if (!m->other && m->mode != G2_EYE_FLUTTERS) m->mode = G2_EYE_FLUTTERS, m->step = 0;
}

void pe_re2_shape_g2_dead(PeReShapeMotion *m) { m->mouth = 0, m->mode = G2_EYE_STILL, m->step = 0, m->other = 1; }

static void g12_eye(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h, int part, int block);

void pe_re2_shape_g2_step(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h) {
    if (m->mouth) {   /* it breathes: its body by the breath, its arm trembling a little each frame */
        const int way = m->iki & 1 ? -128 : 128;
        s->weight[G2_BODY][0] = (int16_t)(0x1000 - breath(m) * 16);
        s->weight[G2_ARM][0] = (int16_t)(s->weight[G2_ARM][0] - way), s->weight[G2_ARM][1] = (int16_t)(s->weight[G2_ARM][1] + way);
        pe_re_shape_move(s, G2_BODY), pe_re_shape_move(s, G2_ARM);
        breathe(m);
        if (m->iki & 0x10) g2_look(m, h, 15);
    }
    g12_eye(s, m, h, G2_EYE, 0);
}

/* G's first and second forms' eye (Em30_core_me_sa, Em31_core_me_sa): its lid is that part's block `block` */
static void g12_eye(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h, int part, int block) {
    int16_t *lid = &s->weight[part][block];
    switch (m->mode) {
    case G2_EYE_BLINKS:   /* it opens wide in four frames, looks somewhere, and shuts ever faster */
        if (!m->step) {
            if ((*lid = (int16_t)(*lid + 1024)) > 0x1000) *lid = 0x1000, m->step = 1, m->t1 = 0, g2_look(m, h, 14);
        } else {
            *lid = (int16_t)(*lid - m->t1), m->t1 = (int16_t)(m->t1 + 100);
            if (*lid < 0) {
                *lid = 0, m->mode = G2_EYE_STILL, m->step = 0;
                m->look[0][0].to = m->look[0][1].to = 0;
            }
        }
        pe_re_shape_move(s, part);
        break;
    case G2_EYE_FLUTTERS:   /* dying: it opens to three quarters, then flutters, four frames each way */
        if (!m->step) {
            if ((*lid = (int16_t)(*lid + 1024)) > 0xC00) *lid = 0xC00, m->step = 1, m->t1 = 3;
        } else {
            *lid = (int16_t)(*lid + (m->step == 1 ? -500 : 500));
            if (!m->t1--) m->t1 = 3, m->step = m->step == 1 ? 2 : 1;
        }
        g2_look(m, h, 14);
        pe_re_shape_move(s, part);
        break;
    default: break;
    }
    pe_re_drift_step(&k_g2_eye, &m->look[0][0]), pe_re_drift_step(&k_g2_eye, &m->look[0][1]);
    s->slide[0][0] = m->look[0][1].at, s->slide[0][1] = m->look[0][0].at;
}

void pe_re2_shape_g1(PeReShape *s, PeReShapeMotion *m) { pe_re2_shape_g2(s, m); }

void pe_re2_shape_g1_step(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h) { g12_eye(s, m, h, G1_EYE, 1); }

/* ---- G's third form ---- */

enum { G3_HEART = 2, G3_EYE = 11 };
enum { G3_EYE_LOOKS, G3_EYE_TWITCHES, G3_EYE_BLINKS };

void pe_re2_shape_g3(PeReShape *s, PeReShapeMotion *m) {
    pe_re_shape_begin(s), *m = (PeReShapeMotion){0};
    m->step = 1;   /* it looks about (Core_rno1 1) */
}

/* ---- its entrance (Em33_Mv_tojo00 to 30): it hangs curled up small, and unfolds ---- */

enum { G3_CURLED = 0xD98, G3_ARM = 10, G3_CLAW = 17, G3_TIPS = 20, G3_TIPS_END = 23 };
/* What is folded (Mof_parts), all but the arm and the claw, which open first: its shoulders and the claw's joints, then
 * its other arms */
static const uint8_t k_g3_folds[] = {2, 3, 18, 19}, k_g3_arms[] = {9, 6};

static void g3_folds(PeReShape *s, unsigned part, int weight) {
    s->weight[part][0] = (int16_t)weight, pe_re_shape_move(s, part);
}
static void g3_fold_all(PeReShape *s, const uint8_t *parts, int weight) {
    for (int i = 0; i < (parts == k_g3_folds ? 4 : 2); i++) g3_folds(s, parts[i], weight);
}

void pe_re2_shape_g3_curled(PeReShape *s, PeReShapeMotion *m) {
    pe_re2_shape_g3(s, m);
    s->whole = G3_CURLED;
    g3_fold_all(s, k_g3_folds, 0xFFF), g3_fold_all(s, k_g3_arms, 0xFFF);
    g3_folds(s, G3_ARM, 0xFFF), g3_folds(s, G3_CLAW, 0xFFF), g3_folds(s, G3_EYE, 0xFFF);
    for (unsigned p = G3_TIPS; p < G3_TIPS_END; p++) sized(s, p), s->size[p][1] = 0;
}

int pe_re2_shape_g3_unfolds(PeReShape *s, PeReShapeMotion *m, int step) {
    const int full = step == PE_RE2_G3_STRAINS || step == PE_RE2_G3_CLAW_OPENS || step == PE_RE2_G3_EYE_OPENS ||
                     step == PE_RE2_G3_OPENS || step == PE_RE2_G3_ARMS_OPEN ? ++m->t2 & 1 : 0;
    int done = 0;
    switch (step) {
    case PE_RE2_G3_STRAINS:
        g3_folds(s, G3_ARM, full ? 0xFFF : 0xF00), g3_folds(s, G3_CLAW, full ? 0xFFF : 0xF00);
        m->m0 = 0xFFF;
        break;
    case PE_RE2_G3_CLAW_OPENS:
        less(&m->m0, 0x180), g3_folds(s, G3_CLAW, m->m0);
        g3_folds(s, G3_ARM, full ? 0xFFF : 0xE00);
        break;
    case PE_RE2_G3_ARM_OPENS: less(&m->m0, 0x100), g3_folds(s, G3_ARM, m->m0), m->m1 = 0xFFF; break;
    case PE_RE2_G3_EYE_OPENS:
        g3_fold_all(s, k_g3_arms, full ? 0xFFF : 0xD00), g3_fold_all(s, k_g3_folds, full ? 0xFFF : 0xD00);
        if ((m->m1 = (int16_t)(m->m1 - 0x100)) < 0) m->m0 = m->m1 = 0xFFF, m->t3 = 4, done = 1;
        g3_folds(s, G3_EYE, done ? 0 : m->m1);
        break;
    case PE_RE2_G3_OPENS:
        less(&m->m1, 0x400), g3_fold_all(s, k_g3_folds, m->m1);
        done = --m->t3 == 0; /* fall through */
    case PE_RE2_G3_ARMS_OPEN: add(&s->whole, full ? 30 : -30); break;
    case PE_RE2_G3_SWELLS:
        add(&s->whole, 500);
        if (s->whole >= 0x1180) s->whole = 0x11FF, done = 1;
        break;
    case PE_RE2_G3_SETTLES: s->whole = (int16_t)(s->whole - 5 < 0xFFF ? 0xFFF : s->whole - 5); break;
    case PE_RE2_G3_TIPS_GROW:
        for (unsigned p = G3_TIPS; p < G3_TIPS_END; p++) s->size[p][1] = (int16_t)(s->size[p][1] + 0x100 >= 0x1000 ? 0xFFF : s->size[p][1] + 0x100);
        break;
    default: break;
    }
    if (step >= PE_RE2_G3_OPENS && step <= PE_RE2_G3_SETTLES) less(&m->m0, 0x200), g3_fold_all(s, k_g3_arms, m->m0);
    return done;
}

void pe_re2_shape_g3_unfolded(PeReShape *s, PeReShapeMotion *m) {
    s->whole = 0;
    g3_fold_all(s, k_g3_folds, 0), g3_fold_all(s, k_g3_arms, 0), g3_folds(s, G3_ARM, 0), g3_folds(s, G3_CLAW, 0);
    for (unsigned p = G3_TIPS; p < G3_TIPS_END; p++) s->sized &= ~(1u << p);
    pe_re2_shape_g3_twitch(m, 0);
}

void pe_re2_shape_g3_hurt(PeReShapeMotion *m) { m->mode = G3_EYE_BLINKS, m->step = 0, m->t1 = 0; }

void pe_re2_shape_g3_twitch(PeReShapeMotion *m, int on) {
    if (on && m->mode == G3_EYE_LOOKS) m->mode = G3_EYE_TWITCHES, m->step = 1, m->t1 = 0;
    else if (!on && m->mode == G3_EYE_TWITCHES) m->mode = G3_EYE_LOOKS, m->step = 1, m->t1 = 0;
}

/* Where its eye looks, kept within 15 texels either way; 1 past the top, -1 past the bottom */
static int g3_aim(PeReDrift *d, int by) {
    const int to = d->to + by;
    d->to = (int8_t)(to > 15 ? 15 : to < -15 ? -15 : to);
    return to > 15 ? 1 : to < -15 ? -1 : 0;
}

void pe_re2_shape_g3_step(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h, int beats, int aya_side) {
    PeReDrift *down = &m->look[0][0], *across = &m->look[0][1];
    if (beats) {   /* its heart fills over twenty frames and empties over six: a beat every 27 */
        if (!m->lead) m->lead = 1, m->t0 = 0;
        else if (m->lead == 1 && (m->t0 = (int16_t)(m->t0 + 512)) > 0x2800) m->t0 = 0x2800, m->lead = 2;
        else if (m->lead == 2 && (m->t0 = (int16_t)(m->t0 - 2048)) < 0) m->t0 = 0, m->lead = 1;
        int16_t *w = s->weight[G3_HEART];
        w[1] = (int16_t)(m->t0 < 0x1000 ? 0 : m->t0 - 0x1000), w[2] = (int16_t)(m->t0 < 0x1000 ? 0x1000 - m->t0 : 0);
        pe_re_shape_move(s, G3_HEART);
    }
    switch (m->mode) {
    case G3_EYE_TWITCHES:   /* now and then a jump of up to 8 texels, one way or both */
        if (!m->t1) {
            const int by = (int)(rnd(h) & 15) - 7, ways = (int)rnd(h);
            if (ways & 1) g3_aim(down, by);
            if (ways & 2) g3_aim(across, by);
            m->t1 = (int16_t)((rnd(h) & 7) * m->step);
        } else m->t1--;
        break;
    case G3_EYE_BLINKS:   /* it opens over eight frames and shuts over eight */
        if (!m->step) m->step = 1, m->t1 = 0;
        if (m->step == 1 && ++m->t1 > 8) m->step = 2, m->t1 = 8;
        else if (m->step == 2 && --m->t1 == 0) m->mode = G3_EYE_LOOKS, m->step = 0;
        s->weight[G3_EYE][0] = (int16_t)(m->t1 << 9);
        pe_re_shape_move(s, G3_EYE);
        break;
    default:   /* up slowly to the top, down to the bottom, a rest of up to three seconds; across toward Aya */
        if (!m->step) m->step = 1, down->to = -15;
        if (m->step == 1 && g3_aim(down, (int)(rnd(h) & 3)) > 0) m->step = 2;
        else if (m->step == 2 && g3_aim(down, -(int)(rnd(h) & 3)) < 0) m->step = 3, m->t1 = (int16_t)((rnd(h) & 3) * 30 + 1);
        else if (m->step == 3 && --m->t1 == 0) m->step = 1;
        g3_aim(across, aya_side > 0 ? 2 : -2);
        break;
    }
    pe_re_drift_step(&k_g2_eye, down), pe_re_drift_step(&k_g2_eye, across);
    s->slide[0][0] = across->at, s->slide[0][1] = down->at;
}

/* ---- the Super Tyrant ---- */

enum { TYRANT_CHEST = 5 };

void pe_re2_shape_tyrant(PeReShape *s, PeReShapeMotion *m) {
    pe_re_shape_begin(s), *m = (PeReShapeMotion){0};
}

/* Its heart beats in its chest every 40 frames: its shape eases in to half over 10 frames, then on to all of it
 * over 10 more, and back out the same way, each quarter as the square of the frames from its still end */
void pe_re2_shape_tyrant_step(PeReShape *s, PeReShapeMotion *m) {
    const int at = m->t0 % 40, quarter = at / 10, in = at % 10, t = quarter & 1 ? 9 - in : in;
    const int low = 2048 * t * t / 100;
    s->weight[TYRANT_CHEST][0] = (int16_t)(quarter == 0 || quarter == 3 ? low : 0x1000 - low);
    m->t0 = (int16_t)((at + 1) % 40);
    pe_re_shape_move(s, TYRANT_CHEST);
}

/* ---- G's last form ---- */

enum { G5_MOUTH = 2 };

void pe_re2_shape_g5(PeReShape *s, PeReShapeMotion *m) {
    pe_re_shape_begin(s);
    *m = (PeReShapeMotion){.mouth = 1};
    pe_re_shape_move(s, G5_MOUTH);
}

void pe_re2_shape_g5_bite(PeReShapeMotion *m) { m->mode = 1, m->step = 0; }

/* the sway: it gathers pace by `pace` a frame up to `most`, and past the end `over` says it slows and turns */
static void g5_sway(PeReShapeMotion *m, int pace, int most, int over, int next, int next_pace) {
    if (m->t0 < most && !m->turned && (m->t0 = (int16_t)(m->t0 + pace)) >= most) m->turned = 1, m->t0 = (int16_t)most;
    if (over && (m->t0 = (int16_t)(m->t0 - pace)) < 0) m->step = (uint8_t)next, m->t0 = (int16_t)next_pace, m->turned = 0;
}

void pe_re2_shape_g5_mouth(PeReShapeMotion *m, int mode) { m->mode = (uint8_t)mode, m->step = 0; }

/* Em37_K_mv03_tbl: as it comes in, its mouth chews slowly, open = 8000 - 24 * each in turn */
static const int16_t k_g5_enter_chew[110] = {
    -15, -30, -50, -70, -60, -30, 0,   31,  64,  99,  136, 175, 215, 257, 301, 341, 384, 414, 440, 460, 467, 473,
    478, 482, 478, 490, 483, 497, 488, 503, 492, 506, 493, 508, 493, 509, 494, 511, 496, 512, 497, 511, 497, 511,
    496, 510, 495, 510, 495, 509, 494, 508, 493, 507, 492, 506, 491, 505, 490, 504, 489, 503, 488, 502, 487, 500,
    485, 473, 461, 449, 437, 425, 410, 400, 390, 380, 370, 358, 344, 330, 315, 300, 285, 270, 256, 240, 222, 202,
    183, 168, 150, 135, 110, 95,  80,  65,  50,  38,  20,  0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0};

enum { G5_SPIT = 4 };                                  /* the part its blood comes from as it chews and dies */

static void cry(const PeReShapeHost *h, int sound) {
    if (h && h->cry) h->cry(h->ctx, sound);
}

/* the sway, up to `top` and down past `bottom`: its idle (mv00) or, wider, as it comes in (mv03) */
static void g5_swing(int16_t *w, PeReShapeMotion *m, int top, int bottom) {
    if (!m->step) m->step = 1, m->t0 = 6, m->turned = 0;
    if (m->step == 1) {
        half(&w[3]), add(&w[0], m->t0);
        g5_sway(m, 6, 162, w[0] > top, 2, 8);
    } else {
        add(&w[0], -m->t0);
        g5_sway(m, 8, 192, w[0] < bottom, 1, 6);
    }
}

/* mv03: the sway until it closes on its way down, then the chew, round and round */
static void g5_enters(int16_t *w, PeReShapeMotion *m) {
    if (m->step == 7) {
        w[0] = (int16_t)(8000 - k_g5_enter_chew[m->t3] * 24);
        if (++m->t3 == 110) m->t3 = 0;
        return;
    }
    const int down = m->step == 2;
    g5_swing(w, m, 8500, -1048);
    if (down && w[0] > 0 && w[0] < 2048) m->step = 7, m->t3 = 0;
}

/* mv04: it shuts, opens wide, and shuts on what it took to a place of chance, crying and bleeding */
static void g5_chews(int16_t *w, PeReShapeMotion *m, const PeReShapeHost *h) {
    switch (m->step) {
    case 0:
        m->step = 1, m->t0 = m->t1 = m->t2 = 0;
        /* fall through */
    case 1:
        if (w[3]) half(&w[3]), m->t0 = 1024;
        add(&w[0], -m->t0);
        if (w[0] < -4048) m->step = 2;
        m->t0 += 32;
        break;
    case 2:
        add(&w[0], m->t0);
        if (w[0] > 10000) {
            m->step = 3, m->t1 = (int16_t)((rnd(h) & 0x3F) + 64), m->t0 = 0;
            const int a = rnd(h), b = rnd(h), c = rnd(h), d = rnd(h), e = rnd(h);
            m->t2 = (int16_t)(a + (b << 1) + (c << 2) + (d << 3) + (e << 4));
            cry(h, (rnd(h) & 1) ? 6 : 14);
            for (int k = 0; k < 2; k++) {
                const int16_t ofs[3] = {0, (int16_t)(256 - (rnd(h) << 1)), (int16_t)(256 - (rnd(h) << 1))};
                burst(h, (uint32_t)(k << 16 | ((rnd(h) << 2) + 0x1FA0)), m->facing, G5_SPIT, ofs);
            }
        }
        break;
    default:
        add(&w[0], -m->t0);
        if (w[0] < m->t2) m->step = 2, m->t0 = (int16_t)((rnd(h) << 2) + 2048);
        m->t0 = (int16_t)(m->t0 + m->t1);
        break;
    }
}

/* mv05: shut hard, then 300 frames of gasps (bleeding every other one, less as it goes), a last gape, shut */
static void g5_dies(int16_t *w, PeReShapeMotion *m, const PeReShapeHost *h) {
    switch (m->step) {
    case 0:
        m->step = 1, m->t0 = m->t1 = m->t2 = 0;
        /* fall through */
    case 1:
        half(&w[3]), add(&w[0], -m->t0);
        if (w[0] < -4048) m->step = 2;
        m->t0 += 32;
        break;
    case 2: {
        const int odd = m->t2 & 1, gasp = 32 + (rnd(h) << 2) * (1 - (odd << 1));
        const int open = w[0] + gasp;
        w[0] = (int16_t)(open > 8000 ? 8000 : open < -5000 ? -5000 : open);
        if (++m->t2 > 300) m->step = 3;
        if (m->t2 & 1) {
            const int size = m->t2 > 250 ? 0xFD0 : m->t2 > 150 ? 0x17D0 : 0x1FA0;
            const int16_t ofs[3] = {(int16_t)(128 - rnd(h)), (int16_t)(128 - rnd(h)), (int16_t)(128 - rnd(h))};
            const int kind = (rnd(h) & 1) + (rnd(h) & 16);
            burst(h, (uint32_t)(kind << 16 | (size + (rnd(h) << 2))), m->facing, G5_SPIT, ofs);
        }
        break;
    }
    case 3:
        add(&w[0], 64);
        if (w[0] > 12000) m->step = 4;
        break;
    case 4:
        add(&w[0], -128);
        if (w[0] < 0) m->step = 5;
        break;
    }
}

int pe_re2_shape_g5_step(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h, int near) {
    int16_t *w = s->weight[G5_MOUTH];
    if (m->mode >= PE_RE2_G5_MOUTH_ENTERS) {
        if (m->mode == PE_RE2_G5_MOUTH_ENTERS) g5_enters(w, m);
        else if (m->mode == PE_RE2_G5_MOUTH_CHEWS) g5_chews(w, m, h);
        else g5_dies(w, m, h);
        pe_re_shape_move(s, G5_MOUTH);
        return PE_RE2_G5_IN_SCENE;
    }
    if (!m->mode) {
        g5_swing(w, m, 8000, -548);
        pe_re_shape_move(s, G5_MOUTH);
        return PE_RE2_G5_SWAYS;
    }
    if (!m->step) m->step = 1, m->t0 = 0;
    const int did = m->step;
    switch (did) {
    case PE_RE2_G5_REARS:
        half(&w[3]), add(&w[0], -m->t0);
        if (w[0] < -4048) m->step = PE_RE2_G5_REACHES;
        add(&w[3], m->t0 >> 1), m->t0 += 32;
        break;
    case PE_RE2_G5_REACHES:
        add(&w[0], m->t0);
        if (w[0] > 0) w[0] = 0;
        add(&w[3], m->t0);
        if (w[3] > 5572) m->step = PE_RE2_G5_SHAKES, m->t1 = 15;
        m->t0 += 0x100;
        break;
    case PE_RE2_G5_SHAKES:
        if (m->t1-- == 0) m->step = PE_RE2_G5_DRAWS_BACK;
        add(&w[3], 0x40 - ((m->t1 & 1) << 8));
        break;
    default:
        add(&w[3], near ? -96 : -64);
        if (w[3] < 0) w[3] = 0, m->mode = m->step = 0;
        break;
    }
    pe_re_shape_move(s, G5_MOUTH);
    return did;
}

/* MEDAMA: both eyes slide their pictures within 15 texels; a turn keeps two thirds of its pace */
static const PeReDriftRule k_g5_eye = {-15, 15, 3, 2, 3};

void pe_re2_shape_g5_hold_eyes(PeReShapeMotion *m) {
    m->looks_still = 1;
    for (int e = 0; e < 2; e++) m->look[e][0].to = m->look[e][1].to = 0;
}

void pe_re2_shape_g5_eyes(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h, unsigned frame) {
    for (int e = 0; e < 2 && !m->looks_still; e++)
        if ((frame & 15) == (e ? 7u : 0u)) {
            const int down = 15 - rnd(h) % 30, across = 15 - rnd(h) % 30;
            m->look[e][0].to = (int8_t)down, m->look[e][1].to = (int8_t)across;
        }
    for (int e = 0; e < 2; e++) {
        pe_re_drift_step(&k_g5_eye, &m->look[e][0]), pe_re_drift_step(&k_g5_eye, &m->look[e][1]);
        s->slide[e][0] = m->look[e][1].at, s->slide[e][1] = m->look[e][0].at;
    }
}

void pe_re2_shape_g5_bleeds(PeReShapeMotion *m, const PeReShapeHost *h, int frame) {
    static const int16_t k_run[4][3] = {{1903, -1046, -2310}, {1703, -2646, -750}, {2393, -546, 1410}, {1443, -2266, 1410}};
    if (!frame) {
        for (unsigned p = 0; p < 7; p++) {
            const uint32_t bit = (uint32_t)((rnd(h) & 1) << 16 | ((rnd(h) << 2) + 0x1FA0));
            burst(h, bit, m->facing, p, NULL);
        }
        m->swell.frame = 0;
    }
    const int k = m->swell.frame >> 4, along = m->swell.frame & 15;
    if (k < 3) {
        int16_t ofs[3];
        for (int c = 0; c < 3; c++) ofs[c] = (int16_t)(k_run[k][c] + (k_run[k + 1][c] - k_run[k][c]) / 16 * along);
        const uint32_t bit = (uint32_t)((rnd(h) & 1) << 16 | ((rnd(h) << 3) + 0x1FA0));
        burst(h, bit, m->facing, G5_MOUTH, ofs);
        m->swell.frame++;
    }
    if (frame == 59) m->swell.frame = 0;
}

void pe_re2_shape_g5_darkens(PeReShape *s, PeReShapeMotion *m) {
    static const uint8_t k_dark[3] = {0x30, 0x30, 0x40};
    if (m->swell.over) pe_re_shape_darken(s, 0, k_dark), pe_re_shape_darken(s, G5_MOUTH, k_dark);
    m->swell.over ^= 1;                                    /* every other frame */
}

int16_t pe_re2_shape_g5_rise(int root_dy) { return (int16_t)(((int64_t)root_dy * 8830) >> 12); }

int pe_re2_shape_g5_sunk(const PeReShape *s) { return s->weight[G5_MOUTH][2] * 2950 / 4096; }

int pe_re2_shape_g5_sink(PeReShape *s) {
    int16_t *w = &s->weight[G5_MOUTH][2];
    add(w, *w > 0xC00 ? 4 : *w > 0x800 ? 8 : *w > 0x400 ? 12 : 16);
    s->lift[G5_MOUTH] = (int16_t)-pe_re2_shape_g5_sunk(s);    /* its mouth stays where it was as its body goes down */
    pe_re_shape_move(s, G5_MOUTH);
    return *w > 0x1000;
}

/* ---- the file ---- */

static int inside(uint64_t at, uint64_t len, uint32_t size) { return at <= size && len <= size - at; }

static int16_t (*vectors(const uint8_t *p, uint32_t count, uint32_t stride))[3] {
    int16_t (*v)[3] = malloc((count ? count : 1) * sizeof *v);
    for (uint32_t i = 0; v && i < count; i++)
        for (int c = 0; c < 3; c++) v[i][c] = (int16_t)pe_le16(p + (size_t)i * stride + 2 * c);
    return v;
}

/* A mesh part's vertices and the order its faces use them in: per part a triangle and a quad object of 7 words
 * (vertices, count, normals, count, faces, count, texture), offsets from the first; a corner is its normal and
 * its vertex. */
static int parse_mesh_part(const uint8_t *b, uint32_t size, uint32_t mesh, unsigned part, PeReShapePart *p) {
    const uint64_t base = (uint64_t)mesh + 12;
    if (!inside(mesh, 12, size) || part >= pe_le32(b + mesh + 8) / 2 || !inside(base + 56ull * part, 56, size)) return -1;
    const uint8_t *o = b + base + 56 * part;
    const uint32_t vo = pe_le32(o), vc = pe_le32(o + 4);
    if (vc != p->verts || !inside(base + vo, 8ull * vc, size)) return -1;
    if (!(p->base = vectors(b + base + vo, vc, 8)) || !(p->order = malloc((vc ? vc : 1) * sizeof *p->order))) return -1;
    for (int quad = 0; quad < 2; quad++, o += 28) {
        const uint32_t corners = quad ? 4 : 3, fo = pe_le32(o + 16), fc = pe_le32(o + 20);
        if (!quad) p->tris = (uint16_t)fc;
        if (!fc) continue;
        if (pe_le32(o) != vo || pe_le32(o + 4) != vc || !inside(base + fo, 4ull * corners * fc, size)) return -1;
        for (uint64_t k = 0; k < (uint64_t)corners * fc; k++) {
            const unsigned v = pe_le16(b + base + fo + 4 * k + 2);
            unsigned i = 0;
            if (v >= vc) return -1;
            while (i < p->ordered && memcmp(p->base[p->order[i]], p->base[v], sizeof *p->base)) i++;
            if (i == p->ordered) p->order[p->ordered++] = (uint16_t)v;
        }
    }
    return 0;
}

int pe_re2_mesh_points(const uint8_t *b, uint32_t size, uint32_t mesh, unsigned part, int16_t (**out)[3]) {
    const uint64_t base = (uint64_t)mesh + 12;
    if (!inside(mesh, 12, size) || part >= pe_le32(b + mesh + 8) / 2 || !inside(base + 56ull * part, 56, size)) return -1;
    const uint32_t vo = pe_le32(b + base + 56 * part), vc = pe_le32(b + base + 56 * part + 4);
    if (!vc || vc > 4096 || !inside(base + vo, 8ull * vc, size)) return -1;
    return (*out = vectors(b + base + vo, vc, 8)) ? (int)vc : -1;
}

int pe_re2_shapes_parse(const uint8_t *b, uint32_t size, uint32_t at, uint32_t len, uint32_t mesh, uint32_t bones,
                        PeReShapes *out) {
    memset(out, 0, sizeof *out);
    if (!inside(at, len, size) || len < 16 || !bones || bones > PE_RE_SHAPE_PARTS) return -1;
    /* a word with a bit for each part that has shapes, where the parts' places begin and how far apart their
     * sets are, then for each such part: where its shapes begin, how far apart they are, how many blend in,
     * and a word for each of those (its weight, and above it its set of places) */
    const uint8_t *s = b + at;
    const uint32_t has = pe_le32(s), places = pe_le32(s + 4), apart = pe_le32(s + 8);
    uint32_t head = 12, first = len;
    if (!has || apart < 6 * bones || places >= len) return -1;
    for (unsigned part = 0; part < PE_RE_SHAPE_PARTS; part++) {
        if (!(has >> part & 1)) continue;
        PeReShapePart *p = &out->part[part];
        if (!inside(head, 12, len)) goto bad;
        const uint32_t from = pe_le32(s + head), step = pe_le32(s + head + 4), blocks = pe_le32(s + head + 8);
        if (!blocks || blocks > PE_RE_SHAPE_BLOCKS || !inside(head, 12 + 4ull * blocks, len) ||
            !inside(from, (uint64_t)step * (blocks + 1), len) || !inside((uint64_t)mesh + 12 + 56ull * part, 8, size)) goto bad;
        const uint32_t verts = pe_le32(b + mesh + 12 + 56 * part + 4);
        if (!verts || verts > 4096 || 6 * verts > step) goto bad;
        p->verts = (uint16_t)verts, p->blocks = (uint16_t)blocks;
        for (uint32_t k = 0; k < blocks; k++) {
            const uint32_t word = pe_le32(s + head + 12 + 4 * k);
            p->place[k] = (uint16_t)(word >> 16), p->rest[k] = (int16_t)(word & 0xFFFF);
        }
        if (!(p->frame = malloc((size_t)verts * (blocks + 1) * sizeof *p->frame))) goto bad;
        for (uint32_t f = 0; f <= blocks; f++)
            for (uint32_t i = 0; i < verts; i++)
                for (int c = 0; c < 3; c++) p->frame[f * verts + i][c] = (int16_t)pe_le16(s + from + f * step + 6 * i + 2 * c);
        if (parse_mesh_part(b, size, mesh, part, p)) goto bad;
        if (from < first) first = from;
        head += 12 + 4 * blocks;
    }
    if (first <= places) goto bad;
    out->bones = bones, out->places = (first - places) / apart;
    if (!out->places || !(out->place = malloc((size_t)out->places * bones * sizeof *out->place))) goto bad;
    for (uint32_t f = 0; f < out->places; f++)
        for (uint32_t i = 0; i < bones; i++)
            for (int c = 0; c < 3; c++) out->place[f * bones + i][c] = (int16_t)pe_le16(s + places + f * apart + 6 * i + 2 * c);
    return 0;
bad:
    pe_re_shapes_free(out);
    return -1;
}

/* The faces whose picture slides (Texture_Move_GT3 and _GT4 over them), by the numbers each kind's code names:
 * G's last form's two eyes on its mouth (Em36's MEDAMA), adult G's eye on its body (Em28_core_me_mv's lists),
 * G's first, second and third forms' eyes (Em30_, Em31_ and Em33_core_me_mv's), and G's fourth form's three
 * (Em34_Me, on parts 16, 5 and 10).
 * RE-Play's own table of those numbers. */
typedef struct { uint8_t part, tris, quads; uint16_t tri[16], quad[14]; uint8_t own, page, row; } SlideFaces;
/* page: Tpage + 2 or 3, its palette 2, for all of them but one with its `own` */
typedef struct { unsigned kind, eyes, page; SlideFaces face[3]; } SlideSet;
static const SlideSet k_slide_sets[] = {
    {0x36, 2, 3, {{G5_MOUTH, 9, 2, {3, 4, 122, 123, 133, 150, 194, 201, 205}, {218, 219}},
               {G5_MOUTH, 8, 4, {0, 1, 2, 59, 60, 97, 189, 190}, {39, 53, 91, 92}}}},
    {0x34, 3, 2, {{16, 3, 14, {46, 54, 58}, {26, 29, 31, 32, 33, 34, 35, 44, 45, 46, 47, 48, 49, 52}},
               {5, 8, 0, {0, 24, 28, 33, 40, 41, 42, 43}, {0}},
               {10, 12, 5, {47, 48, 49, 50, 51, 52, 53, 54, 57, 186, 189, 190}, {23, 24, 25, 26, 68}}}},
    {0x33, 1, 2, {{11, 2, 14, {46, 54}, {26, 29, 31, 32, 33, 34, 35, 44, 45, 46, 47, 48, 49, 52}}}},
    {0x30, 2, 2, {{4, 6, 14, {48, 55, 59, 62, 64, 79}, {19, 22, 24, 25, 26, 27, 35, 36, 37, 38, 39, 40, 42, 50}},
               {3, 4, 2, {32, 85, 92, 104}, {9, 22}, .own = 1, .page = 0, .row = 0}}},   /* Birkin's mouth (Em30_kuchi_mv) */
    {0x31, 1, 2, {{4, 2, 14, {46, 54}, {23, 26, 28, 29, 30, 31, 32, 41, 42, 43, 44, 45, 46, 48}}}},
    {0x28, 1, 2, {{1, 16, 12, {12, 48, 52, 53, 54, 55, 56, 57, 58, 59, 60, 63, 146, 147, 154, 158},
                {1, 9, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26}}}},
};

int pe_re2_shape_slide_sets_ok(void) {
    for (size_t k = 0; k < sizeof k_slide_sets / sizeof *k_slide_sets; k++) {
        const SlideSet *set = &k_slide_sets[k];
        if (!set->eyes || set->eyes > sizeof set->face / sizeof *set->face || set->eyes > PE_RE_SHAPE_SLIDES) return 0;
        for (unsigned e = 0; e < set->eyes; e++) {
            const SlideFaces *f = &set->face[e];
            if (f->tris > sizeof f->tri / sizeof *f->tri || f->quads > sizeof f->quad / sizeof *f->quad ||
                f->tris + f->quads > PE_RE_SHAPE_SLIDE_FACES || f->part >= PE_RE_SHAPE_PARTS)
                return 0;
        }
    }
    return 1;
}

unsigned pe_re2_shape_slides(unsigned kind, const uint8_t *b, uint32_t size, uint32_t mesh, PeReShapes *out) {
    out->slides = 0;
    const SlideSet *set = NULL;
    for (size_t k = 0; k < sizeof k_slide_sets / sizeof *k_slide_sets; k++)
        if (k_slide_sets[k].kind == kind) set = &k_slide_sets[k];
    if (!set || !pe_re2_shape_slide_sets_ok()) return 0;
    const uint64_t base = (uint64_t)mesh + 12;
    for (unsigned e = 0; e < set->eyes; e++) {
        PeReShapeSlide *sl = &out->slide[e];
        const SlideFaces *want = &set->face[e];
        const unsigned part = want->part;
        if (part >= PE_RE_SHAPE_PARTS || !inside(mesh, 12, size) || part >= pe_le32(b + mesh + 8) / 2 ||
            !inside(base + 56ull * part, 56, size))
            goto none;
        PeReShapePart *p = &out->part[part];
        if (!p->order) {   /* an eye on a part with no shapes of its own: the order its faces use its vertices */
            p->verts = pe_le32(b + base + 56ull * part + 4);
            if (parse_mesh_part(b, size, mesh, part, p)) goto none;
        }
        const uint8_t *o = b + base + 56 * part;
        memset(sl, 0, sizeof *sl);
        sl->part = (uint8_t)part, sl->ordered = p->ordered, sl->page = want->own ? want->page : (uint8_t)set->page, sl->row = want->own ? want->row : 2;
        for (int quad = 0; quad < 2; quad++) {
            const uint8_t *q = o + 28 * quad;
            const uint32_t corners = quad ? 4 : 3, fo = pe_le32(q + 16), fc = pe_le32(q + 20);
            const unsigned n = quad ? want->quads : want->tris;
            for (unsigned i = 0; i < n; i++) {
                const unsigned face = quad ? want->quad[i] : want->tri[i];
                if (face >= fc || !inside(base + fo + 4ull * corners * face, 4ull * corners, size) ||
                    sl->faces == PE_RE_SHAPE_SLIDE_FACES)
                    goto none;
                const unsigned k = sl->faces++;
                sl->quad[k] = (uint8_t)quad, sl->face[k] = (uint16_t)face;
                for (unsigned c = 0; c < 4; c++) sl->at[k][c] = 0xFFFF;
                for (unsigned c = 0; c < corners; c++) {
                    const unsigned v = pe_le16(b + base + fo + 4ull * (corners * face + c) + 2);
                    unsigned at = 0;
                    if (v >= p->verts) goto none;
                    while (at < p->ordered && memcmp(p->base[p->order[at]], p->base[v], sizeof *p->base)) at++;
                    if (at == p->ordered) goto none;
                    sl->at[k][c] = (uint16_t)at;
                }
            }
        }
    }
    return out->slides = set->eyes;
none:
    memset(out->slide, 0, sizeof out->slide);
    return out->slides = 0;
}
