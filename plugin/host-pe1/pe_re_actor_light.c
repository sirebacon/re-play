/* A game model's packets in RE2's light (see the header). */
#include "pe_re_actor_light.h"

#include <math.h>
#include <string.h>

/* flags_9C: 2 colouring, 4 fading, 8 covered from a height, 0x200 left coloured (Render_DrawEntity) */
enum { OWN_COLOUR = 0x2 | 0x4 | 0x8 | 0x200, LIT_EACH_FRAME = 0x1, VERTICES_MAX = 4096 };

enum { NORMALS = 240, SIDES = 96, SIDE_LENGTH = 7900 };              /* 7900: 247 of 255 at the brightest */
static double s_normal[NORMALS][3];
static int s_known;

/* a x = b for the symmetric 3 x 3 `a`; 0 when it has no one answer */
static int solve(const double a[3][3], const double b[3], double x[3]) {
    double c[3][3];
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) {
            const int p = (i + 1) % 3, q = (i + 2) % 3, r = (j + 1) % 3, s = (j + 2) % 3;
            c[i][j] = a[p][r] * a[q][s] - a[p][s] * a[q][r];
        }
    const double det = a[0][0] * c[0][0] + a[0][1] * c[0][1] + a[0][2] * c[0][2];
    if (fabs(det) < 1e-6) return 0;
    for (int j = 0; j < 3; j++) x[j] = (c[0][j] * b[0] + c[1][j] * b[1] + c[2][j] * b[2]) / det;
    return 1;
}

int pe_re_actor_normals(const PeReActorLightHost *host) {
    static RenderPacket28 packets[NORMALS / 3][2];
    static RenderPrimitiveDescriptor faces[NORMALS / 3];
    static RenderVec3s vertices[NORMALS];
    static unsigned colours[NORMALS];
    static RenderObjectHeader header = {.part_count = 1, .vertex_count = NORMALS, .packet28_count = NORMALS / 3};
    static RenderObjectPart part = {.vertex_count = NORMALS, .visible = 1};
    static RenderMatrix matrix;
    static RenderObjectEntity probe;
    if (s_known) return 1;
    if (!host || !host->draw || !host->lights || !host->tint || host->slot < 0 || host->slot > 1) return 0;
    for (int i = 0; i < NORMALS; i++) vertices[i].pad = (s16)i, faces[i / 3].lookup_indices[i % 3] = (u16)i;
    probe = (RenderObjectEntity){.header = &header, .parts = &part, .vertices = vertices, .vertex_colours = colours,
                                 .primitive_descriptors = faces, .primitive_buffer = (u8 *)packets, .matrices = &matrix,
                                 .lightPositiveY = 255, .primitive_red = 0x80, .primitive_green = 0x80, .primitive_blue = 0x80,
                                 .draw_count = 1};
    static double a[NORMALS][3][3], b[NORMALS][3];
    memset(a, 0, sizeof a), memset(b, 0, sizeof b);
    static int16_t side[SIDES][3];
    static uint8_t seen[SIDES][NORMALS];
    const RenderLightColor was = *host->tint;
    *host->tint = (RenderLightColor){255, 255, 255};
    for (int k = 0; k < SIDES; k++) {
        /* sides spread evenly over a ball (a spiral from pole to pole); the light is down the matrix's second row */
        const double y = 1 - (2 * k + 1) / (double)SIDES, r = sqrt(1 - y * y), turn = k * 2.399963229728653;
        side[k][0] = (int16_t)lround(SIDE_LENGTH * r * cos(turn));
        side[k][1] = (int16_t)lround(SIDE_LENGTH * y);
        side[k][2] = (int16_t)lround(SIDE_LENGTH * r * sin(turn));
        memset(&matrix, 0, sizeof matrix);
        for (int i = 0; i < 3; i++) matrix.rotation[1][i] = side[k][i];
        for (int f = 0; f < NORMALS / 3; f++) packets[f][0].tag = packets[f][1].tag = 1;      /* as if queued */
        probe.flags_9C = LIT_EACH_FRAME;
        host->lights(&probe);
        host->draw(&probe, NULL);
        for (int i = 0; i < NORMALS; i++) {
            const RenderPacket28 *p = &packets[i / 3][host->slot];
            seen[k][i] = (uint8_t)(i % 3 == 0 ? p->values0.value : i % 3 == 1 ? p->value1 : p->value2);
            if (!seen[k][i] || seen[k][i] == 255) continue;           /* facing away, or too bright to tell */
            for (int u = 0; u < 3; u++) {
                for (int v = 0; v < 3; v++) a[i][u][v] += (double)side[k][u] * side[k][v] / 1e6;
                b[i][u] += side[k][u] * (seen[k][i] + 0.5) / 1e6;     /* the game rounds down */
            }
        }
    }
    *host->tint = was;
    for (int i = 0; i < NORMALS; i++) {
        double n[3], length;
        if (!solve(a[i], b[i], n)) return 0;
        /* a plain light answers every side by one rule; anything else was at work if one is off by 2 */
        for (int k = 0; k < SIDES; k++) {
            const double due = side[k][0] * n[0] + side[k][1] * n[1] + side[k][2] * n[2];
            if (fabs((due > 0 ? due : 0) - seen[k][i]) > 2) return 0;
        }
        length = sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (length <= 0) return 0;
        for (int u = 0; u < 3; u++) s_normal[i][u] = n[u] / length;
    }
    return s_known = 1;
}

int pe_re_actor_normal(int number, double out[3]) {
    if (!s_known || number < 0 || number >= NORMALS) return 0;
    memcpy(out, s_normal[number], sizeof s_normal[number]);
    return 1;
}

static uint32_t s_textured[VERTICES_MAX], s_plain[VERTICES_MAX];     /* by vertex, as the game's own two tables */

static uint32_t packed(const uint8_t rgb[3]) { return rgb[0] | (uint32_t)rgb[1] << 8 | (uint32_t)rgb[2] << 16; }

/* The colours of one part's vertices. The plain faces' own colour is kept once for each three vertices, in the
 * first of them that has one (Render_DrawObject). */
static void light_part(const RenderObjectEntity *o, const RenderObjectPart *part, const RenderMatrix *m,
                       const PeReModelLight *light, uint8_t shade) {
    const uint8_t as_it_is[3] = {shade, shade, shade};
    const int vertices = o->header->vertex_count;
    for (int j = 0; j < part->vertex_count; j++) {
        const int v = part->vertex_start + j;
        if (v >= vertices || v >= VERTICES_MAX) return;
        double n[3], turned[3], length = 0;
        if (!pe_re_actor_normal(o->vertices[v].pad, n)) n[0] = n[2] = 0, n[1] = 1;      /* none: the game reads past its table */
        for (int r = 0; r < 3; r++) {
            turned[r] = m->rotation[r][0] * n[0] + m->rotation[r][1] * n[1] + m->rotation[r][2] * n[2];
            length += turned[r] * turned[r];
        }
        length = sqrt(length);                                       /* a model's size is in its matrices */
        for (int r = 0; r < 3; r++) turned[r] = length > 0 ? turned[r] * 4096.0 / length : 0;
        uint8_t out[3];
        pe_re_light_corner(light, turned, as_it_is, out);
        s_textured[v] = packed(out);
        const int three = v - j % 3;
        const RenderColor *own = NULL;
        for (int k = 0; o->vertex_colours && k < 3 && three + k < vertices && !own; k++) {
            const RenderColor *c = (const RenderColor *)&o->vertex_colours[three + k];
            if (c->code) own = c;
        }
        if (own) {
            const uint8_t rgb[3] = {(uint8_t)(own->r * shade / 128), (uint8_t)(own->g * shade / 128), (uint8_t)(own->b * shade / 128)};
            pe_re_light_corner(light, turned, rgb, out);
            s_plain[v] = packed(out);
        } else s_plain[v] = s_textured[v];
    }
}

static void first(RenderPacketValue *to, uint32_t colour) {
    const u8 command = to->bytes.command;
    to->value = colour;
    to->bytes.command = command;
}

int pe_re_actor_light(RenderObjectEntity *o, const PeReModelLight *light, int slot, unsigned shade) {
    if (!s_known || !o || !light->on || slot < 0 || slot > 1 || !o->header || !o->draw_count || !o->parts || !o->vertices ||
        !o->matrices || !o->primitive_buffer || !o->primitive_descriptors) return 0;
    if ((o->flags_9C & OWN_COLOUR) || o->primitive_red != 0x80 || o->primitive_green != 0x80 || o->primitive_blue != 0x80)
        return 0;
    const RenderObjectHeader *h = o->header;
    if (h->vertex_count > VERTICES_MAX) return 0;
    if (shade > 128) shade = 128;
    for (int i = 0; i < h->part_count; i++)
        if (o->parts[i].visible == 1) light_part(o, &o->parts[i], &o->matrices[i], light, (uint8_t)shade);

    /* the packets, two of each: as Render_UpdateClutTable goes through them. One not queued has no tag. */
    const RenderPrimitiveDescriptor *d = o->primitive_descriptors;
    u8 *at = o->primitive_buffer;
#define EACH(type, count) \
    for (int i = 0; i < (count); i++, d++, at += 2 * sizeof(type)) { \
        type *p = (type *)(at + (size_t)slot * sizeof(type)); \
        const u16 *v = d->lookup_indices; \
        if (!p->tag || v[0] >= h->vertex_count || v[1] >= h->vertex_count || v[2] >= h->vertex_count) continue;
    EACH(RenderPacket34, h->packet34_count)
        if (v[3] >= h->vertex_count) continue;
        first(&p->values0, s_textured[v[0]]);
        p->value1 = s_textured[v[1]], p->value2 = s_textured[v[2]], p->value3 = s_textured[v[3]];
    }
    EACH(RenderPacket28, h->packet28_count)
        first(&p->values0, s_textured[v[0]]);
        p->value1 = s_textured[v[1]], p->value2 = s_textured[v[2]];
    }
    EACH(RenderPacket24, h->packet24_count)
        if (v[3] >= h->vertex_count) continue;
        first(&p->values0, s_plain[v[0]]);
        p->value1 = s_plain[v[1]], p->value2 = s_plain[v[2]], p->value3 = s_plain[v[3]];
    }
    EACH(RenderPacket1C, h->packet1c_count)
        first(&p->values0, s_plain[v[0]]);
        p->value1 = s_plain[v[1]], p->value2 = s_plain[v[2]];
    }
#undef EACH
    o->flags_9C |= LIT_EACH_FRAME;                 /* the game lights it anew each frame, so nothing here outlasts it */
    return 1;
}
