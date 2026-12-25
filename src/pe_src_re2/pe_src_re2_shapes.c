/* Resident Evil 2 enemies' shapes (an "enemy.shapes" record, pe_imp_enemy_shapes.h), read from an EMD.
 *
 * Morph targets: some enemies bend part of their mesh between whole vertex frames kept in the EMD's
 * first section (G's last form opens and closes its mouth this way). As read here (unconfirmed on a
 * disc): u32 a bit per part that morphs, u32 and u32 for the part positions (not read), then for each
 * part with a bit, in part order, a head of u32: the byte offset of that part's vertex frames from the
 * section's start, the bytes of one frame (8 per vertex, as the mesh's own vertices), the number of
 * targets n, then n words (low 16 bits the target's starting weight, high 16 bits its frame). Frame 0
 * is where the part starts; the game blends toward each target in turn by its weight (4096 = whole),
 * as the record says. A frame is laid over each of the part's MD1 vertex lists (triangles' and
 * quads') that has as many vertices.
 *
 * Face groups: faces whose texture the enemy's own code slides (G's eyes), by the game's polygon
 * numbers in the part's triangle and quad lists. A table, per enemy kind; where they are in the game:
 * EM36.C's eye routine.
 *
 * Everything is checked against the section and mesh bounds; a part, target or face that doesn't
 * read is left out, and an EMD with none gives no record. */
#include <stdlib.h>
#include <string.h>

#include "pe_src_re2.h"
#include "pe_bytes.h"
#include "pe_imp_enemy_shapes.h"

/* ---- face groups ---- */
typedef struct {
    uint32_t em, part, group;
    uint8_t quads;                                /* 0: the numbers are triangles, 1: quads */
    uint16_t face[12];
    uint8_t faces;
} ReFaceGroup;
/* G's last form (EM36): two eyes on its upper body (part 2), each sliding on its own. */
static const ReFaceGroup k_groups[] = {
    {0x36, 2, 0, 0, {3, 4, 122, 123, 133, 150, 194, 201, 205}, 9},
    {0x36, 2, 0, 1, {218, 219}, 2},
    {0x36, 2, 1, 0, {0, 1, 2, 59, 60, 97, 189, 190}, 8},
    {0x36, 2, 1, 1, {39, 53, 91, 92}, 4},
};

/* one of a part's two MD1 objects (triangles 0, quads 1), offsets absolute; 0 if it doesn't read */
typedef struct { uint32_t vo, vc, fo, fc, to, k; } ReObject;
static int object_at(PeBytes b, uint32_t md1, uint32_t parts, uint32_t part, int quads, ReObject *o) {
    if (part >= parts) return 0;
    const uint32_t base = md1 + 12, at = base + 56 * part + 28 * (uint32_t)quads, k = quads ? 4 : 3;
    if (!pe_bytes_has(b, at, 28)) return 0;
    o->vo = base + pe_bytes_le32(b, at), o->vc = pe_bytes_le32(b, at + 4);
    o->fo = base + pe_bytes_le32(b, at + 16), o->fc = pe_bytes_le32(b, at + 20), o->to = base + pe_bytes_le32(b, at + 24), o->k = k;
    return o->vc < 0x10000 && o->fc < 0x10000 && o->vo >= base && o->fo >= base && o->to >= base &&
           pe_bytes_has(b, o->vo, (size_t)8 * o->vc) && pe_bytes_has(b, o->fo, (size_t)4 * k * o->fc) &&
           pe_bytes_has(b, o->to, (size_t)4 * k * o->fc);
}

/* ---- morph points ---- */
typedef struct {
    PeImpShapePoint p;
    const ReObject *o;
    uint32_t vi;
    uint8_t moves;
} Cand;

/* a texel a face corner at vertex vi of o has; 0 if no face uses it */
static int texel_of(PeBytes b, const ReObject *o, uint32_t vi, uint8_t uv[2]) {
    for (uint32_t q = 0; q < o->fc; q++)
        for (uint32_t j = 0; j < o->k; j++)
            if (pe_bytes_le16(b, o->fo + 4 * o->k * q + 4 * j + 2) == vi) {
                const uint32_t t = o->to + 4 * o->k * q + 4 * j;
                uv[0] = (uint8_t)pe_bytes_u8(b, t), uv[1] = (uint8_t)pe_bytes_u8(b, t + 1);
                return 1;
            }
    return 0;
}

static int same_motion(const PeImpShapePoint *a, const PeImpShapePoint *c, unsigned targets) {
    return !memcmp(a->base, c->base, sizeof a->base) && !memcmp(a->to, c->to, sizeof a->to[0] * targets);
}

/* the part's points into *c (grown), the most targets of any part into *targets, where the next head
 * starts into *next: 0, -1 (the head doesn't read: stop there) or -2 (out of memory) */
static int part_points(PeBytes b, uint32_t sa, uint32_t sa_end, uint32_t head, uint32_t md1, uint32_t parts, uint32_t part,
                       Cand **c, unsigned *nc, unsigned *targets, ReObject obj[2], uint32_t *next) {
    if (!pe_bytes_has(b, head, 12) || head + 12 > sa_end) return -1;
    const uint32_t frames = pe_bytes_le32(b, head), len = pe_bytes_le32(b, head + 4), n = pe_bytes_le32(b, head + 8);
    if (n > PE_IMP_ENEMY_SHAPES_TARGETS || head + 12 + 4 * n > sa_end) return -1;
    *next = head + 12 + 4 * n;
    if (!n || !len || len % 8 || frames >= sa_end - sa) return 0;
    uint16_t frame[PE_IMP_ENEMY_SHAPES_TARGETS];
    for (uint32_t t = 0; t < n; t++) {
        frame[t] = (uint16_t)(pe_bytes_le32(b, head + 12 + 4 * t) >> 16);
        if ((uint64_t)sa + frames + (uint64_t)len * (frame[t] + 1u) > sa_end) return 0;   /* a frame past the section */
    }
    if ((uint64_t)sa + frames + len > sa_end) return 0;
    int used = 0;
    for (int q = 0; q < 2; q++) {
        if (!object_at(b, md1, parts, part, q, &obj[q]) || obj[q].vc * 8 != len) continue;
        if (q && obj[1].vo == obj[0].vo && used) continue;                 /* one list for both: once */
        used = 1;
        for (uint32_t vi = 0; vi < obj[q].vc; vi++) {
            Cand *g = realloc(*c, (*nc + 1) * sizeof **c);
            if (!g) return -2;
            *c = g;
            Cand *k = &g[(*nc)++];
            memset(k, 0, sizeof *k);
            k->p.part = (uint8_t)part, k->o = &obj[q], k->vi = vi;
            for (int a = 0; a < 3; a++) {
                k->p.key[a] = pe_bytes_le16s(b, obj[q].vo + 8 * vi + 2 * (uint32_t)a);
                k->p.base[a] = pe_bytes_le16s(b, sa + frames + 8 * vi + 2 * (uint32_t)a);
                for (uint32_t t = 0; t < n; t++)
                    k->p.to[t][a] = pe_bytes_le16s(b, sa + frames + len * frame[t] + 8 * vi + 2 * (uint32_t)a);
            }
            k->moves = memcmp(k->p.key, k->p.base, sizeof k->p.key) != 0;
            for (uint32_t t = 0; t < n; t++) k->moves |= memcmp(k->p.to[t], k->p.base, sizeof k->p.base) != 0;
        }
    }
    if (used && n > *targets) *targets = n;
    return 0;
}

PeImpRecord *re2_enemy_shapes(const uint8_t *data, uint32_t size, uint32_t sa, uint32_t sa_end, uint32_t md1,
                              uint32_t md1_end, uint32_t em) {
    const PeBytes b = pe_bytes(data, md1_end < size ? md1_end : size);
    PeImpEnemyShapes s = {0};
    PeImpRecord *r = NULL;
    Cand *c = NULL;
    unsigned nc = 0, targets = 0;
    uint32_t parts = pe_bytes_has(b, md1, 12) ? pe_bytes_le32(b, md1 + 8) / 2 : 0;
    if (parts > PE_IMP_MODEL_PARTS_MAX) parts = 0;
    ReObject (*obj)[2] = parts ? calloc(parts, sizeof *obj) : NULL;
    if (!obj) parts = 0;

    /* morph targets: the section's part bits, then a head per part with one */
    const uint32_t bits = sa + 12 <= sa_end && sa_end <= size ? pe_bytes_le32(pe_bytes(data, size), sa) : 0;
    uint32_t head = sa + 12;
    for (uint32_t part = 0; part < 32 && bits >> part; part++) {
        if (!(bits >> part & 1)) continue;
        if (part >= parts) break;                              /* a bit for a part the mesh lacks: the rest unread */
        uint32_t next = head;
        const int rc = part_points(pe_bytes(data, size), sa, sa_end, head, md1, parts, part, &c, &nc, &targets, obj[part], &next);
        if (rc == -2) nc = 0, targets = 0;                     /* out of memory: no morphs */
        if (rc) break;
        head = next;
    }
    /* the points that move, and any at a moving point's place (told apart by a texel where they move apart) */
    unsigned np = 0;
    s.point = nc ? calloc(nc, sizeof *s.point) : NULL;
    for (unsigned i = 0; s.point && i < nc; i++) {
        int keep = c[i].moves, apart = 0, dup = 0;
        for (unsigned j = 0; j < nc; j++) {
            if (j == i || c[j].p.part != c[i].p.part || memcmp(c[j].p.key, c[i].p.key, sizeof c[i].p.key)) continue;
            keep |= c[j].moves;
            if (!same_motion(&c[i].p, &c[j].p, targets)) apart = 1;
            else if (j < i) dup = 1;
        }
        if (!keep || (dup && !apart)) continue;
        PeImpShapePoint p = c[i].p;
        if (apart && texel_of(b, c[i].o, c[i].vi, p.uv)) p.has_uv = 1;
        if (apart && dup) {                                    /* the same motion already kept with this texel */
            int again = 0;
            for (unsigned k = 0; k < np; k++)
                again |= !memcmp(s.point[k].key, p.key, sizeof p.key) && s.point[k].part == p.part &&
                         s.point[k].has_uv == p.has_uv && !memcmp(s.point[k].uv, p.uv, 2) && same_motion(&s.point[k], &p, targets);
            if (again) continue;
        }
        s.point[np++] = p;
    }
    if (np > PE_IMP_ENEMY_SHAPES_POINTS) np = 0;
    s.points = targets ? np : 0, s.targets = s.points ? targets : 0;

    /* face groups */
    unsigned nf = 0;
    for (size_t g = 0; g < sizeof k_groups / sizeof *k_groups; g++) nf += k_groups[g].em == em ? k_groups[g].faces : 0;
    s.face = nf ? calloc(nf, sizeof *s.face) : NULL;
    for (size_t g = 0; s.face && g < sizeof k_groups / sizeof *k_groups; g++) {
        const ReFaceGroup *fg = &k_groups[g];
        ReObject o;
        if (fg->em != em || !object_at(b, md1, parts, fg->part, fg->quads, &o)) continue;
        for (unsigned i = 0; i < fg->faces; i++) {
            const uint32_t q = fg->face[i];
            if (q >= o.fc) continue;                           /* not in this mesh */
            const uint32_t v0 = pe_bytes_le16(b, o.fo + 4 * o.k * q + 2);
            if (v0 >= o.vc) continue;
            PeImpShapeFace *f = &s.face[s.faces++];
            f->part = (uint8_t)fg->part, f->group = (uint8_t)fg->group, f->corners = (uint8_t)o.k;
            for (uint32_t j = 0; j < o.k; j++)
                f->uv[j][0] = (uint8_t)pe_bytes_u8(b, o.to + 4 * o.k * q + 4 * j), f->uv[j][1] = (uint8_t)pe_bytes_u8(b, o.to + 4 * o.k * q + 4 * j + 1);
            for (int a = 0; a < 3; a++) f->v0[a] = pe_bytes_le16s(b, o.vo + 8 * v0 + 2 * (uint32_t)a);
        }
    }

    if (s.points || s.faces) {
        const size_t n = pe_imp_enemy_shapes_size(&s);
        uint8_t *bytes = malloc(n);
        if (bytes && !pe_imp_enemy_shapes_encode(&s, bytes, n))
            r = pe_imp_record_new(PE_IMP_ENEMY_SHAPES_SCHEMA, PE_IMP_ENEMY_SHAPES_VERSION, bytes, (uint32_t)n);
        free(bytes);
    }
    free(c), free(obj);
    pe_imp_enemy_shapes_free(&s);
    return r;
}
