/* See pe_re_aya_hand.h. */
#include "pe_re_aya_hand.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "pe_game.h"
#include "pe1/draw_buffers.h"
#include "pe1/psyq_gpu.h"
#include "pe1/render_packets.h"
#include "pe_mod_api.h"
#include "pe_tex_api.h"

/* The hand's own frame, in her units: its fingers lie down -z, its thumb is on the -y side. */
#define ACROSS_FROM (-17.0)
#define DOWN_FROM (-8.0)
#define TEXELS_A_UNIT 4.0
#define FINGERS_FROM (-7.0)                     /* the forefinger's outer side */
#define FINGER 4.25                             /* across one */
#define KNUCKLES (-22.0)
enum { FACES = 64, SLOTS = 2, TEXTURED_QUAD = 0x3C, TEXTURED_TRI = 0x34, BANKS = PE_TEX_TPAGE_BANK_MASK };

static double clamp01(double v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

/* How bright the hand is there, 1: the skin's own colour; negative: past a fingertip */
static double hand_shade(double y, double z) {
    static const double k_tip[4] = {-38, -39.5, -38.5, -36};
    const double in = clamp01((KNUCKLES - z) / 4);
    if (in <= 0 || y < FINGERS_FROM - 0.5) return 1;
    int finger = (int)floor((y - FINGERS_FROM) / FINGER);
    finger = finger < 0 ? 0 : finger > 3 ? 3 : finger;
    double t = (y - FINGERS_FROM - FINGER * finger) / FINGER * 2 - 1;            /* -1..1 across it */
    const double half = FINGER / 2, end = k_tip[finger] + half;
    const double off = clamp01(fabs(t)) * half;
    if (z < end && off * off + (end - z) * (end - z) > half * half) return -1;
    if ((finger == 0 && t < 0) || (finger == 3 && t > 0)) t = 0;                 /* the hand's sides, not gaps */
    const double gap = fabs(t) > 0.84 ? 0.45 : 0.30 * t * t * t * t;
    return 1 - in * gap;
}

void pe_re_aya_hand_picture(uint16_t skin, uint16_t out[PE_RE_HAND_TEXELS * PE_RE_HAND_TEXELS]) {
    for (int v = 0; v < PE_RE_HAND_TEXELS; v++)
        for (int u = 0; u < PE_RE_HAND_TEXELS; u++) {
            const double shade = hand_shade(ACROSS_FROM + (u + 0.5) / TEXELS_A_UNIT, DOWN_FROM - (v + 0.5) / TEXELS_A_UNIT);
            unsigned c = 0x8000u;                                               /* bit 15 keeps black from being clear */
            for (int k = 0; shade >= 0 && k < 3; k++) {
                const double deep = k ? shade : (1 + 3 * shade) / 4;                /* skin's shadows are warm */
                c |= (unsigned)lround((skin >> 5 * k & 31) * deep) << 5 * k;
            }
            out[v * PE_RE_HAND_TEXELS + u] = shade < 0 ? 0 : (uint16_t)c;
        }
}

typedef struct { u8 uv[4][2]; u16 page; } Words;
static struct {
    const void *buffer;                         /* the object's packets these faces are among */
    int faces;
    struct { int corners; void *packet; Words was; } face[FACES];
} s_on[SLOTS];
static PeTexHold s_picture;
static uint16_t s_skin;
static int s_refused;

/* A packet's texture words, whichever kind it is */
static void words(void *packet, int corners, Words *get, const Words *put) {
#define WORDS_OF(kind, last) do { kind *p = packet; \
        u8 *at[4][2] = {{&p->u0, &p->v0}, {&p->u1, &p->v1}, {&p->u2, &p->v2}, last}; \
        for (int i = 0; i < corners; i++) for (int k = 0; k < 2; k++) if (get) get->uv[i][k] = *at[i][k]; else *at[i][k] = put->uv[i][k]; \
        if (get) get->page = p->page_bits; else p->page_bits = put->page; } while (0)
#define QUAD_LAST {&p->u3, &p->v3}
#define TRI_LAST {NULL, NULL}
    if (corners == 4) WORDS_OF(RenderPacket34, QUAD_LAST); else WORDS_OF(RenderPacket28, TRI_LAST);
#undef WORDS_OF
#undef QUAD_LAST
#undef TRI_LAST
}

static int one_colour(const Words *w, int corners) {
    for (int i = 1; i < corners; i++)
        for (int k = 0; k < 2; k++) if (abs(w->uv[i][k] - w->uv[0][k]) > 1) return 0;
    return 1;
}

/* The colour a face's first corner samples; 0: not known */
static uint16_t texel(const Words *w, u16 clut) {
    const int depth = w->page >> 7 & 3, x = (w->page & 15) * 64, y = (w->page >> 4 & 1) * 256;
    if (depth > 1) return 0;
    const int texels = depth ? 2 : 4;
    uint32_t cell = 0, colour = 0;                                             /* two halfwords: the smallest read */
    RECT r = {(short)((x + w->uv[0][0] / texels) & ~1), (short)(y + w->uv[0][1]), 2, 1};
    StoreImage(&r, (void *)&cell), DrawSync(0);
    const unsigned word = cell >> 16 * (w->uv[0][0] / texels & 1) & 0xFFFF;
    const int index = (int)(word >> 16 / texels * (w->uv[0][0] % texels)) & (depth ? 255 : 15);
    const int px = (clut & 63) * 16 + index;
    r = (RECT){(short)(px & ~1), (short)(clut >> 6), 2, 1};
    StoreImage(&r, (void *)&colour), DrawSync(0);
    return (uint16_t)(colour >> 16 * (px & 1));
}

static int hold_picture(uint16_t skin) {
    if (pe_tex_held(&s_picture) && s_skin == skin) return 1;
    static uint16_t picture[PE_RE_HAND_TEXELS * PE_RE_HAND_TEXELS];
    pe_re_aya_hand_picture(skin, picture);
    const PeTexRequest request = {
        .struct_size = sizeof request, .owner = "pe_re_play", .tag = "her hand", .scope = PE_TEX_SCOPE_ROOM,
        .flags = PE_TEX_FLAG_ALLOW_SUBPAGE, .bpp = PE_TEX_15BPP, .tex_w = PE_RE_HAND_TEXELS, .tex_h = PE_RE_HAND_TEXELS, .pixels = picture,
    };
    s_skin = skin;
    return pe_tex_hold(&s_picture, &request);
}

static u8 place(double v, uint16_t offset) {
    const long at = lround(v);
    return (u8)(offset + (at < 0 ? 0 : at > PE_RE_HAND_TEXELS - 1 ? PE_RE_HAND_TEXELS - 1 : at));
}

static void slot_off(int slot, const RenderObjectEntity *o) {
    /* her model may have been read again since: its packets are then new, and not these */
    if (s_on[slot].buffer && o && o->primitive_buffer == s_on[slot].buffer)
        for (int i = 0; i < s_on[slot].faces; i++) {
            Words now;
            words(s_on[slot].face[i].packet, s_on[slot].face[i].corners, &now, NULL);
            if (now.page & BANKS) words(s_on[slot].face[i].packet, s_on[slot].face[i].corners, NULL, &s_on[slot].face[i].was);
        }
    memset(&s_on[slot], 0, sizeof s_on[slot]);
}

void pe_re_aya_hand_off(const RenderObjectEntity *object) {
    for (int slot = 0; slot < SLOTS; slot++) if (s_on[slot].buffer) slot_off(slot, object);
    s_refused = 0;
}

void pe_re_aya_hand_on(RenderObjectEntity *o, int part) {
    const int slot = g_ActiveDrawSlot;
    if (slot < 0 || slot >= SLOTS || s_refused || !o || !o->header || !o->parts || !o->vertices || !o->primitive_buffer ||
        !o->primitive_descriptors || part < 0 || part >= o->header->part_count) return;
    slot_off(slot, o);
    const int first = o->parts[part].vertex_start, last = first + o->parts[part].vertex_count;
    const int quads = o->header->packet34_count, faces = quads + o->header->packet28_count;
    const RenderPrimitiveDescriptor *d = o->primitive_descriptors;
    RenderPacket34 *quad = (RenderPacket34 *)o->primitive_buffer;
    RenderPacket28 *tri = (RenderPacket28 *)(quad + SLOTS * quads);
    for (int i = 0; i < faces && s_on[slot].faces < FACES; i++, d++) {
        const int corners = i < quads ? 4 : 3;
        int hers = 1;
        for (int k = 0; k < corners; k++) hers &= d->lookup_indices[k] >= first && d->lookup_indices[k] < last;
        if (!hers) continue;
        void *packet = corners == 4 ? (void *)(quad + SLOTS * i + slot) : (void *)(tri + SLOTS * (i - quads) + slot);
        const u16 clut = corners == 4 ? ((RenderPacket34 *)packet)->clut : ((RenderPacket28 *)packet)->clut;
        Words was, now;
        words(packet, corners, &was, NULL);
        if (was.page & BANKS || !one_colour(&was, corners)) continue;            /* a worn skin's, or painted already */
        if (!s_on[slot].buffer) {               /* the first of them: its colour is the hand's */
            const uint16_t skin = pe_tex_held(&s_picture) ? s_skin : texel(&was, clut);
            if (!skin || !hold_picture(skin)) {
                s_refused = 1;                  /* asked once, not every frame */
                pe_mod_log("pe_re_play", "her hand stays plain: %s", skin ? pe_tex_why_not() : "its colour isn't known");
                return;
            }
            s_on[slot].buffer = o->primitive_buffer;
        }
        const PeTexPlacement *at = &s_picture.at;
        now.page = (u16)(at->tpage | (was.page & 0x60));                         /* its own blending */
        for (int k = 0; k < corners; k++) {
            const RenderVec3s *v = &o->vertices[d->lookup_indices[k]];
            now.uv[k][0] = place((v->y - ACROSS_FROM) * TEXELS_A_UNIT, at->u_offset);
            now.uv[k][1] = place((DOWN_FROM - v->z) * TEXELS_A_UNIT, at->v_offset);
        }
        words(packet, corners, NULL, &now);
        s_on[slot].face[s_on[slot].faces].corners = corners, s_on[slot].face[s_on[slot].faces].packet = packet;
        s_on[slot].face[s_on[slot].faces++].was = was;
    }
}
