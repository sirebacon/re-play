/* See pe_re_mirror_pe1.h. */
#include "pe_re_mirror_pe1.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "pe_re_mirror.h"
#include "pe_re_scd.h"

static int grow(void **p, size_t *have, size_t want) {
    if (*have >= want) return 1;
    void *n = realloc(*p, want);
    if (!n) return 0;
    *p = n, *have = want;
    return 1;
}

/* Each posed vertex's image on the screen (Render_TransformMorphVertices' parts: the visible ones, rigid on their
 * part's matrix) */
static int project_corners(PeReMirrorPe1Image *image, const RenderObjectEntity *object, const PeReMirrorPe1View *view) {
    const size_t count = object->header->vertex_count;
    size_t have_corner = image->corners * 3 * sizeof(double), have_seen = image->corners;
    if (!grow((void **)&image->corner, &have_corner, count * 3 * sizeof(double)) ||
        !grow((void **)&image->seen, &have_seen, count ? count : 1))
        return 0;
    image->corners = count;
    memset(image->seen, 0, count);
    for (unsigned p = 0; p < object->header->part_count; p++) {
        const RenderObjectPart *part = &object->parts[p];
        if (part->visible != 1) continue;
        const RenderMatrix *m = &object->matrices[p];
        for (unsigned v = part->vertex_start; v < (unsigned)part->vertex_start + part->vertex_count && v < count; v++) {
            const RenderVec3s *at = &object->vertices[v];
            double host[3], room[3], screen[3];
            for (int r = 0; r < 3; r++)
                host[r] = m->translation[r] + (m->rotation[r][0] * (double)at->x + m->rotation[r][1] * (double)at->y +
                                               m->rotation[r][2] * (double)at->z) / 4096.0;
            view->to_room(host, room, view->user);
            pe_re_mirror_point(view->glass, room);
            if (!view->project(room, screen, view->user)) continue;
            memcpy(&image->corner[3 * v], screen, sizeof screen);
            image->seen[v] = 1;
        }
    }
    return 1;
}

static uint32_t sxy(const double *c) {
    const int x = (int)lround(c[0]), y = (int)lround(c[1]);
    return (uint32_t)(uint16_t)(int16_t)x | (uint32_t)(uint16_t)(int16_t)y << 16;
}

static void tint_word(uint32_t tint, uint32_t *word) {
    uint8_t c[3] = {(uint8_t)*word, (uint8_t)(*word >> 8), (uint8_t)(*word >> 16)};
    pe_re_mirror_tint(tint, c);
    *word = (*word & 0xFF000000u) | c[0] | (uint32_t)c[1] << 8 | (uint32_t)c[2] << 16;
}

/* The packet kinds in the order PE walks them (Render_DrawTexturedQuads), with where their corners and colours are */
typedef struct {
    size_t size;
    int corners;
    size_t sxy[4], colour[4];
} PacketKind;
#define KIND(T, n, ...) {sizeof(T), n, __VA_ARGS__}
static const PacketKind k_kinds[4] = {
    KIND(RenderPacket34, 4, {offsetof(RenderPacket34, sxy0), offsetof(RenderPacket34, sxy1), offsetof(RenderPacket34, sxy2),
                             offsetof(RenderPacket34, sxy3)},
         {offsetof(RenderPacket34, values0), offsetof(RenderPacket34, value1), offsetof(RenderPacket34, value2),
          offsetof(RenderPacket34, value3)}),
    KIND(RenderPacket28, 3, {offsetof(RenderPacket28, sxy0), offsetof(RenderPacket28, sxy1), offsetof(RenderPacket28, sxy2)},
         {offsetof(RenderPacket28, values0), offsetof(RenderPacket28, value1), offsetof(RenderPacket28, value2)}),
    KIND(RenderPacket24, 4, {offsetof(RenderPacket24, sxy0), offsetof(RenderPacket24, sxy1), offsetof(RenderPacket24, sxy2),
                             offsetof(RenderPacket24, sxy3)},
         {offsetof(RenderPacket24, values0), offsetof(RenderPacket24, value1), offsetof(RenderPacket24, value2),
          offsetof(RenderPacket24, value3)}),
    KIND(RenderPacket1C, 3, {offsetof(RenderPacket1C, sxy0), offsetof(RenderPacket1C, sxy1), offsetof(RenderPacket1C, sxy2)},
         {offsetof(RenderPacket1C, values0), offsetof(RenderPacket1C, value1), offsetof(RenderPacket1C, value2)}),
};

int pe_re_mirror_pe1_draw(PeReMirrorPe1Image *image, const RenderObjectEntity *object, RenderNativeTag *ordering, int slot,
                          const PeReMirrorPe1View *view) {
    if (!image || !object || !object->header || !object->parts || !object->vertices || !object->matrices ||
        !object->primitive_descriptors || !object->primitive_buffer || !ordering || slot < 0 || slot > 1 || !view ||
        !view->glass || !view->to_room || !view->project)
        return 0;
    const RenderObjectHeader *h = object->header;
    const unsigned counts[4] = {h->packet34_count, h->packet28_count, h->packet24_count, h->packet1c_count};
    size_t bytes = 0;
    for (int k = 0; k < 4; k++) bytes += counts[k] * k_kinds[k].size;
    if (!bytes || !grow((void **)&image->packets[slot], &image->size[slot], bytes) || !project_corners(image, object, view))
        return 0;
    const RenderPrimitiveDescriptor *record = object->primitive_descriptors;
    const uint8_t *from = object->primitive_buffer;
    uint8_t *to = image->packets[slot];
    int linked = 0;
    for (int k = 0; k < 4; k++) {
        const PacketKind *kind = &k_kinds[k];
        for (unsigned i = 0; i < counts[k]; i++, record++, from += 2 * kind->size) {
            const double *c[4];
            int shown = 1;
            for (int n = 0; n < kind->corners; n++) {
                const unsigned v = record->lookup_indices[n];
                if (v >= image->corners || !image->seen[v]) shown = 0;
                else c[n] = &image->corner[3 * v];
            }
            if (!shown) continue;
            /* NCLIP on the first three corners: the image's faces toward the camera wind the other way */
            const double area = (c[1][0] - c[0][0]) * (c[2][1] - c[0][1]) - (c[2][0] - c[0][0]) * (c[1][1] - c[0][1]);
            if (area >= 0) continue;
            double depth = 0;
            for (int n = 0; n < kind->corners; n++) depth += c[n][2];
            int bucket = (int)(depth / kind->corners);
            if (bucket < view->first_depth) bucket = view->first_depth;
            if (bucket > view->last_depth) continue;
            uint8_t *packet = to;
            to += kind->size;
            memcpy(packet, from + (size_t)slot * kind->size, kind->size);       /* as it was posed and lit */
            for (int n = 0; n < kind->corners; n++) {
                const uint32_t word = sxy(c[n]);
                memcpy(packet + kind->sxy[n], &word, sizeof word);
                uint32_t colour;
                memcpy(&colour, packet + kind->colour[n], sizeof colour);
                tint_word(view->tint, &colour);
                memcpy(packet + kind->colour[n], &colour, sizeof colour);
            }
            RenderNativeTag *tag = (RenderNativeTag *)packet;
            tag->address = ordering[bucket].address;
            ordering[bucket].address = (uintptr_t)packet;
            linked++;
        }
    }
    return linked;
}

void pe_re_mirror_pe1_free(PeReMirrorPe1Image *image) {
    if (!image) return;
    for (int s = 0; s < 2; s++) free(image->packets[s]), image->packets[s] = NULL, image->size[s] = 0;
    free(image->corner), free(image->seen);
    image->corner = NULL, image->seen = NULL, image->corners = 0;
}
