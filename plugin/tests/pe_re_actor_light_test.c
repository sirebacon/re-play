/* A game model in RE2's light (host-pe1/pe_re_actor_light.h): a made-up model of two parts, one face of each
 * kind, against the light's own rule for a corner. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_re_actor_light.h"

static int s_failed;
#define CHECK(x) ((x) ? (void)0 : (void)(s_failed++, printf("%s:%d: %s\n", __FILE__, __LINE__, #x)))

typedef struct { RenderPacket34 a[2]; RenderPacket28 b[2]; RenderPacket24 c[2]; RenderPacket1C d[2]; } Packets;
static Packets s_packets;
static RenderObjectHeader s_header = {.part_count = 2, .vertex_count = 6, .packet34_count = 1, .packet28_count = 1,
                                      .packet24_count = 1, .packet1c_count = 1};
static RenderObjectPart s_part[2] = {{.vertex_start = 0, .vertex_count = 3, .visible = 1}, {.vertex_start = 3, .vertex_count = 3, .visible = 1}};
static RenderVec3s s_vertex[6] = {{.pad = 0}, {.pad = 1}, {.pad = 2}, {.pad = 0}, {.pad = 1}, {.pad = 2}};
static unsigned s_own[6];
static RenderPrimitiveDescriptor s_face[4] = {{.lookup_indices = {0, 1, 2, 3}}, {.lookup_indices = {3, 4, 5}},
                                              {.lookup_indices = {0, 1, 3, 4}}, {.lookup_indices = {3, 4, 5}}};
static RenderMatrix s_matrix[2];

static uint32_t expect(const PeReModelLight *l, double x, double y, double z, int r, int g, int b) {
    const double n[3] = {x, y, z};
    const uint8_t rgb[3] = {(uint8_t)r, (uint8_t)g, (uint8_t)b};
    uint8_t out[3];
    pe_re_light_corner(l, n, rgb, out);
    return out[0] | (uint32_t)out[1] << 8 | (uint32_t)out[2] << 16;
}

/* The game's side: 240 directions of its own and its light from above, in whole numbers as the GTE has it */
static RenderVec3s s_table[240];
static RenderLightColor s_tint = {90, 80, 70};
static int s_strength, s_smooth, s_draws;
static int lights(void *object) {
    const RenderObjectEntity *o = object;
    s_strength = (o->shade + o->lightPositiveY) * 16 * s_tint.r / 256;
    return 0;
}
static void draw(RenderObjectEntity *o, void *view) {
    (void)view;
    s_draws++;
    RenderPacket28 *p = (RenderPacket28 *)o->primitive_buffer;
    for (int i = 0; i < o->header->vertex_count; i++) {
        const RenderVec3s *n = &s_table[o->vertices[i].pad];
        const s16 *row = o->matrices[0].rotation[1];
        long fall = ((long)row[0] * n->x + (long)row[1] * n->y + (long)row[2] * n->z) >> 12;
        if (s_smooth) fall = (long)(4096 * pow(fall > 0 ? fall / 8192.0 : 0, 3));      /* a light by another rule */
        if (fall < 0) fall = 0;
        long c = (0x80 * 16 * ((s_strength * fall) >> 12)) >> 16;
        if (c > 255) c = 255;
        RenderPacket28 *to = &p[i / 3 * 2 + 1];
        if (i % 3 == 0) to->values0.value = (u32)c; else if (i % 3 == 1) to->value1 = (u32)c; else to->value2 = (u32)c;
    }
}

static void test_normals(void) {
    for (int i = 0; i < 240; i++) {
        const double y = 1 - (2 * i + 1) / 240.0, r = sqrt(1 - y * y);
        s_table[i].x = (s16)lround(4096 * r * cos(i * 1.7)), s_table[i].y = (s16)lround(4096 * y), s_table[i].z = (s16)lround(4096 * r * sin(i * 1.7));
    }
    s_table[0] = (RenderVec3s){4096, 0, 0, 0}, s_table[1] = (RenderVec3s){0, 4096, 0, 0}, s_table[2] = (RenderVec3s){0, 0, 4096, 0};
    const PeReActorLightHost host = {draw, lights, &s_tint, 1};
    double n[3];
    s_smooth = 1;
    CHECK(!pe_re_actor_normals(&host) && !pe_re_actor_normal(0, n));      /* Dynamic lighting: not told */
    CHECK(s_tint.r == 90 && s_tint.g == 80 && s_tint.b == 70);
    s_smooth = 0;
    CHECK(pe_re_actor_normals(&host) == 1);
    CHECK(s_tint.r == 90 && s_tint.g == 80 && s_tint.b == 70);
    double worst = 0;
    for (int i = 0; i < 240; i++) {
        CHECK(pe_re_actor_normal(i, n));
        const double at[3] = {s_table[i].x / 4096.0, s_table[i].y / 4096.0, s_table[i].z / 4096.0};
        for (int k = 0; k < 3; k++) if (fabs(n[k] - at[k]) > worst) worst = fabs(n[k] - at[k]);
    }
    printf("directions: off by %.5f at most\n", worst);
    CHECK(worst < 0.0015);
    const int draws = s_draws;
    CHECK(pe_re_actor_normals(&host) == 1 && s_draws == draws);           /* once is enough */
}

/* Colours a step apart at most: the directions are measured */
static int near_(uint32_t a, uint32_t b) {
    for (int k = 0; k < 24; k += 8) if (abs((int)(a >> k & 255) - (int)(b >> k & 255)) > 1) return 0;
    return 1;
}

int main(void) {
    test_normals();
    /* part 0 upright at half size; part 1 a quarter turn about y: x goes to -z, z to x */
    for (int i = 0; i < 3; i++) s_matrix[0].rotation[i][i] = 2048;
    s_matrix[1].rotation[0][2] = 4096, s_matrix[1].rotation[1][1] = 4096, s_matrix[1].rotation[2][0] = -4096;
    const RenderColor red = {200, 40, 0, 0x30};
    memcpy(&s_own[4], &red, 4);                              /* part 1's plain colour, on its second corner */
    RenderObjectEntity o = {.header = &s_header, .parts = s_part, .vertices = s_vertex, .vertex_colours = s_own,
                            .primitive_descriptors = s_face, .primitive_buffer = (u8 *)&s_packets, .matrices = s_matrix,
                            .primitive_red = 0x80, .primitive_green = 0x80, .primitive_blue = 0x80, .draw_count = 1};
    s_packets.a[1].tag = s_packets.b[1].tag = s_packets.d[1].tag = 1;      /* the plain quad isn't queued */
    s_packets.a[1].values0.bytes.command = 0x3C, s_packets.d[1].values0.bytes.command = 0x30;
    s_packets.c[1].value1 = 7;

    PeReRoomLight room = {.active = 1, .mag = 1, .ambient = {40, 30, 20}};
    room.light[0] = (PeReRoomLightSource){{0, 0, 0}, 8000, {255, 120, 0}, 0};
    room.light[1] = (PeReRoomLightSource){{0, 4096, 0}, 0, {0, 0, 200}, 1};
    PeReModelLight l;
    pe_re_light_model(&room, 1000, -1500, 2000, &l);
    CHECK(l.on);
    CHECK(pe_re_actor_light(&o, &l, 1, 128) == 1);
    CHECK(s_packets.a[1].values0.bytes.command == 0x3C);
    CHECK(near_(s_packets.a[1].values0.value, expect(&l, 4096, 0, 0, 128, 128, 128)));   /* the size left out */
    CHECK(near_(s_packets.a[1].value1, expect(&l, 0, 4096, 0, 128, 128, 128)));
    CHECK(near_(s_packets.a[1].value3, expect(&l, 0, 0, -4096, 128, 128, 128)));       /* turned with its part */
    CHECK(near_(s_packets.b[1].value2, expect(&l, 4096, 0, 0, 128, 128, 128)));
    CHECK(s_packets.d[1].values0.bytes.command == 0x30);
    CHECK(near_(s_packets.d[1].value1, expect(&l, 0, 4096, 0, 200, 40, 0)));
    CHECK(s_packets.a[1].values0.value != s_packets.a[1].value1);
    CHECK(s_packets.c[1].value1 == 7 && !s_packets.a[0].values0.value);          /* not queued; the other slot */
    CHECK(o.flags_9C & 1);                                                       /* the game lights it again after */

    const uint32_t lit = s_packets.a[1].value1;
    CHECK(pe_re_actor_light(&o, &l, 1, 0) == 1 && !s_packets.a[1].value1);        /* a room faded out */
    CHECK(pe_re_actor_light(&o, &l, 1, 128) == 1 && s_packets.a[1].value1 == lit);
    s_packets.a[1].value1 = 9;
    o.flags_9C |= 4;                                                             /* fading: the game's */
    CHECK(!pe_re_actor_light(&o, &l, 1, 128) && s_packets.a[1].value1 == 9);
    o.flags_9C = 0, o.primitive_red = 0x40;                                      /* tinted: the game's */
    CHECK(!pe_re_actor_light(&o, &l, 1, 128) && s_packets.a[1].value1 == 9);
    o.primitive_red = 0x80;
    pe_re_light_model(NULL, 0, 0, 0, &l);
    CHECK(!pe_re_actor_light(&o, &l, 1, 128) && s_packets.a[1].value1 == 9);      /* no light known */
    if (!s_failed) printf("actor light: ok\n");
    return s_failed != 0;
}
