/* A PE model's image in the mirror (host-pe1/pe_re_mirror_pe1.c): faces copied from the model's own packets,
 * their corners reflected across the glass, those wound the other way kept, tinted, linked at their depth. The player's
 * model and her weapon's are drawn this way (RE2 Mirror_model_cp, Init_mirror_weapon and Mirror_weapon_cp, drawn by
 * Mirror_trans). */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "pe_re_mirror.h"
#include "pe_re_mirror_pe1.h"
#include "pe_re_scd.h"

static void same(const double host[3], double room[3], void *user) {
    (void)user;
    memcpy(room, host, 3 * sizeof *room);
}
static int flat(const double room[3], double screen[3], void *user) {       /* x, y as they are; depth: z / 10 */
    (void)user;
    screen[0] = room[0], screen[1] = room[1], screen[2] = room[2] / 10;
    return screen[2] >= 0;
}
static uint32_t at(int x, int y) { return (uint32_t)(uint16_t)x | (uint32_t)(uint16_t)y << 16; }

int main(void) {
    /* part 0 (shown): a quad wound one way (0 1 2 3) and one the other (0 3 2 1); part 1 (not posed): vertex 4 */
    RenderVec3s vertices[5] = {{0, 0, 30, 0}, {10, 0, 30, 0}, {10, 10, 30, 0}, {0, 10, 30, 0}, {5, 5, 30, 0}};
    RenderObjectPart parts[2] = {{.vertex_start = 0, .vertex_count = 4, .visible = 1}, {.vertex_start = 4, .vertex_count = 1}};
    RenderMatrix matrices[2];
    memset(matrices, 0, sizeof matrices);
    for (int p = 0; p < 2; p++)
        for (int r = 0; r < 3; r++) matrices[p].rotation[r][r] = 4096;
    matrices[0].translation[1] = 20;                                   /* the part is 20 down */
    RenderObjectHeader header = {.part_count = 2, .vertex_count = 5, .packet34_count = 2, .packet28_count = 1};
    RenderPrimitiveDescriptor records[3] = {{.lookup_indices = {0, 1, 2, 3}}, {.lookup_indices = {0, 3, 2, 1}},
                                            {.lookup_indices = {0, 1, 4}}};
    struct { RenderPacket34 quads[2][2]; RenderPacket28 tris[1][2]; } buffer;
    memset(&buffer, 0, sizeof buffer);
    for (int i = 0; i < 2; i++)
        for (int s = 0; s < 2; s++) {
            RenderPacket34 *q = &buffer.quads[i][s];
            q->length = 12;
            q->values0.value = 0x3C000000u | 0x808080u;                /* the command, and grey */
            q->value1 = q->value2 = q->value3 = (uint32_t)(0x40 + s) * 0x010101u;   /* the slot's own light */
            q->u0 = (uint8_t)(i + 1);
        }
    RenderObjectEntity object;
    memset(&object, 0, sizeof object);
    object.header = &header, object.parts = parts, object.vertices = vertices, object.matrices = matrices;
    object.primitive_descriptors = records, object.primitive_buffer = (uint8_t *)&buffer;
    const __typeof__(buffer) before = buffer;

    /* the glass across x at x = 50: the image is at x = 100 - x */
    const PeReMirror glass = {.on = 1, .flg = PE_RE_MIRROR_X, .pos = 50, .min = -1000, .max = 1000};
    const PeReMirrorPe1View view = {&glass, 0x807878u, same, flat, NULL, 2, 8};
    RenderNativeTag ordering[16];
    memset(ordering, 0, sizeof ordering);
    PeReMirrorPe1Image image = {0};
    assert(pe_re_mirror_pe1_draw(&image, &object, ordering, 1, &view) == 1);
    /* the glass runs along the camera's line, so the face PE draws (0 1 2 3) is the one seen in it too, wound the other
     * way; the other face (0 3 2 1) turns away */
    const RenderPacket34 *shown = (const RenderPacket34 *)ordering[3].address;
    assert(shown && shown->u0 == 1);                                   /* the first quad's packet, copied */
    assert(shown->tag == 0 && shown->length == 12);                    /* at the end of its entry's list */
    assert(shown->sxy0 == at(100, 20) && shown->sxy1 == at(90, 20) && shown->sxy2 == at(90, 30) && shown->sxy3 == at(100, 30));
    /* its colours are slot 1's, tinted: red and green 120/128, blue as it is, the command kept */
    assert(shown->values0.value == (0x3C000000u | 0x807878u));
    assert(shown->value1 == 0x413C3Cu && shown->value2 == 0x413C3Cu && shown->value3 == 0x413C3Cu);
    /* the triangle on vertex 4 of the part that wasn't posed isn't drawn; the model's own packets are as they were */
    for (int d = 0; d < 16; d++) assert(d == 3 || ordering[d].address == 0);
    assert(!memcmp(&before, &buffer, sizeof buffer));

    /* a glass behind the model, across z at z = 40: the camera sees the model's back in it, the face PE doesn't draw */
    const PeReMirror behind = {.on = 1, .flg = PE_RE_MIRROR_Z, .pos = 40, .min = -1000, .max = 1000};
    const PeReMirrorPe1View view_z = {&behind, 0, same, flat, NULL, 2, 8};
    memset(ordering, 0, sizeof ordering);
    assert(pe_re_mirror_pe1_draw(&image, &object, ordering, 0, &view_z) == 1);   /* image at z = 50: depth 5 */
    const RenderPacket34 *z_shown = (const RenderPacket34 *)ordering[5].address;
    assert(z_shown && z_shown->u0 == 2 && z_shown->value1 == 0x404040u);          /* slot 0's light, no tint */
    /* a depth past the last entry isn't linked; one before the first goes in the first */
    const PeReMirrorPe1View shallow = {&behind, 0, same, flat, NULL, 7, 8};
    memset(ordering, 0, sizeof ordering);
    assert(pe_re_mirror_pe1_draw(&image, &object, ordering, 0, &shallow) == 1 && ordering[7].address);
    const PeReMirrorPe1View deep = {&behind, 0, same, flat, NULL, 0, 4};
    memset(ordering, 0, sizeof ordering);
    assert(pe_re_mirror_pe1_draw(&image, &object, ordering, 0, &deep) == 0);
    pe_re_mirror_pe1_free(&image);
    puts("re-mirror-pe1: ok");
    return 0;
}
