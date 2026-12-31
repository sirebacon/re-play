/* PS1 RDT camera and PRI records, and BSS mask atlases. Format references:
 * https://github.com/pmandin/reevengi-tools/wiki (RDT, ARD and BSS). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_imp_room.h"
#include "pe_bytes.h"

enum { ROOM_WIDTH = 320, ROOM_HEIGHT = 240, ROOM_HEADER = 40, ROOM_HEADER_COLLISION = 44,
       TIM_MAX = 256 * 256 * 2 + 2048 };
typedef struct { const uint8_t *data; uint32_t size; } Bytes;
typedef struct {
    const uint8_t *pixels, *palette;
    uint32_t width, height, mode, size;
} Tim;

static int32_t signed32(uint32_t v) { return v <= INT32_MAX ? (int32_t)v : -1 - (int32_t)(UINT32_MAX - v); }
static int32_t signed16(uint32_t v) { return v <= INT16_MAX ? (int32_t)v : (int32_t)v - 65536; }

static void put32(uint8_t *p, uint32_t value) {
    for (unsigned i = 0; i < 4; ++i) p[i] = (uint8_t)(value >> (8 * i));
}

static Bytes tail(Bytes b, uint32_t off) {
    if (off >= b.size) return (Bytes){0};
    return (Bytes){b.data + off, b.size - off};
}

static int find_nonempty(PeImpDisc *disc, const char *path) {
    int i = pe_imp_disc_find(disc, path);
    return i >= 0 && pe_imp_disc_size(disc, i) ? i : -1;
}

int pe_imp_re_room_companion(PeImpDisc *disc, const char *path, unsigned game) {
    const char *slash = strrchr(path, '/'), *ext = strrchr(path, '.');
    const char *base = slash ? slash + 1 : path;
    char sibling[PE_IMP_PATH_MAX];
    if (!ext || ext <= base || (size_t)(ext - path) + 6 > sizeof sibling) return -1;
    if (game == PE_IMP_RE3) {
        snprintf(sibling, sizeof sibling, "%.*s.ARD", (int)(ext - path), path);
        return find_nonempty(disc, sibling);
    }
    /* RE1 shares BSS across Chris/Jill. RE2 retail usually has one player per disc. */
    for (int player = 0; player <= 1; player++) {
        if (game == PE_IMP_RE1)
            snprintf(sibling, sizeof sibling, "%.*s%d.RDT", (int)(ext - path), path, player);
        else
            snprintf(sibling, sizeof sibling, "PL%d/RDT/%.*s%d.RDT", player, (int)(ext - base), base, player);
        int index = find_nonempty(disc, sibling);
        if (index >= 0) return index;
    }
    return -1;
}

static Bytes ard_rdt(Bytes ard) {
    /* Entry 8 is the RDT. Entries start after the directory and have sector alignment. */
    if (ard.size < 2048 || pe_le32(ard.data + 4) < 9 || pe_le32(ard.data + 4) > 255) return (Bytes){0};
    uint32_t pos = 2048;
    for (unsigned i = 0; i <= 8; i++) {
        uint32_t size = pe_le32(ard.data + 8 + i * 8);
        if (pos > ard.size || size > ard.size - pos) return (Bytes){0};
        if (i == 8) return (Bytes){ard.data + pos, size};
        pos += (size + 2047u) & ~2047u;
    }
    return (Bytes){0};
}

int pe_imp_re3_ard_rdt(const uint8_t *ard, uint32_t size, const uint8_t **rdt, uint32_t *rdt_size) {
    Bytes b = ard_rdt((Bytes){ard, size});
    *rdt = b.data, *rdt_size = b.size;
    return b.data && b.size ? 0 : -1;
}

static const uint8_t *camera(Bytes rdt, unsigned game, uint32_t slot) {
    int re1 = game == PE_IMP_RE1;
    if (rdt.size < (re1 ? 148u : 40u) || slot >= rdt.data[1]) return NULL;
    uint32_t offset = re1 ? 148 : pe_le32(rdt.data + 36);
    uint32_t stride = re1 ? 44 : 32;
    if (offset < (re1 ? 148u : 40u) || offset > rdt.size || (slot + 1) * stride > rdt.size - offset) return NULL;
    return rdt.data + offset + slot * stride;
}

/* Walk the PRI groups and normalize their rectangles. Return the exact raw size so the importer
 * can keep the original packed records in the store. */
static uint32_t read_pri(Bytes pri, int re1, PeImpRoomView *view) {
    if (pri.size < 4) return 0;
    uint32_t groups = pe_le16(pri.data), count = 0, pos = 4 + 8 * groups;
    if (!groups || groups > PE_IMP_ROOM_MASK_MAX || pos > pri.size) return 0;
    for (uint32_t g = 0; g < groups; g++) {
        const uint8_t *group = pri.data + 4 + g * 8;
        uint32_t tiles = pe_le16(group);
        if (tiles > PE_IMP_ROOM_MASK_MAX - count) return 0;
        for (uint32_t t = 0; t < tiles; t++) {
            if (pri.size - pos < 8) return 0;
            const uint8_t *p = pri.data + pos;
            uint32_t square = re1 ? p[7] : pe_le16(p + 6);
            uint32_t stride = square ? 8 : 12;
            if (pri.size - pos < stride) return 0;
            uint32_t w = square ? square : pe_le16(p + 8), h = square ? square : pe_le16(p + 10);
            if (!w || !h || w > ROOM_WIDTH || h > 256) return 0;
            if (view) view->masks[count] = (PeImpRoomMask){
                signed16(pe_le16(group + 4)) + p[2], signed16(pe_le16(group + 6)) + p[3],
                p[0], p[1], (uint16_t)w, (uint16_t)h, (uint16_t)pe_le16(p + 4), (uint16_t)(groups - g)
            };
            count++;
            pos += stride;
        }
    }
    if (!count || (!re1 && count != pe_le16(pri.data + 2))) return 0;
    if (view) view->mask_count = count;
    return pos;
}

static int tim_read(Bytes bytes, unsigned game, Tim *tim) {
    if (bytes.size < 20 || pe_le32(bytes.data) != 0x10) return -1;
    uint32_t flags = pe_le32(bytes.data + 4), mode = flags & 7, pos = 8;
    if (flags & ~15u || mode > 2 || (mode < 2 && !(flags & 8))) return -1;
    const uint8_t *palette = NULL;
    if (flags & 8) {
        const uint8_t *clut = bytes.data + pos;
        uint32_t len = pe_le32(clut), colors = mode == 0 ? 16 : 256;
        if (len < 12 + colors * 2 || len > bytes.size - pos || pe_le16(clut + 8) < colors ||
            !pe_le16(clut + 10)) return -1;
        palette = clut + 12;
        pos += len;
    }
    if (bytes.size - pos < 12) return -1;
    const uint8_t *image = bytes.data + pos;
    uint32_t len = pe_le32(image), words = pe_le16(image + 8), height = pe_le16(image + 10);
    uint32_t width = words << (2 - mode);
    if (!words || width > 256 || !height || height > 256) return -1;
    uint32_t pixel_bytes = words * height * 2;
    /* BSS mask TIMs can declare just the pixels in the image block length. */
    if (game != PE_IMP_RE1 && len == pixel_bytes) len += 12;
    if (len < 12 + pixel_bytes || len > bytes.size - pos) return -1;
    *tim = (Tim){image + 12, palette, width, height, mode, pos + len};
    return 0;
}

/* The compressed atlas immediately follows the MDEC data. A trailer after the atlas holds
 * its offset and the count of additional files. A zero count is followed by slot padding. */
static Bytes bss_atlas(Bytes frame, uint32_t *frame_size) {
    uint32_t end = *frame_size;
    if (end < 20 || pe_le32(frame.data + end - 4) != 1) return (Bytes){0};
    uint32_t offset = pe_le32(frame.data + end - 8);
    if (offset < 12 || offset >= end - 8 || offset % 4) return (Bytes){0};
    *frame_size = offset;
    return (Bytes){frame.data + offset, end - 8 - offset};
}

typedef struct {
    const uint8_t *cam;
    Bytes pri, atlas;
    uint32_t slot, offset;
} RoomFrame;

int pe_imp_emit_re_room(PeImpSink *sink, unsigned game, const char *path,
                        const uint8_t *bss, uint32_t bss_size, const uint8_t *rdt_data, uint32_t rdt_size) {
    const char *base = strrchr(path, '/');
    base = base ? base + 1 : path;
    const char *prefix = game == PE_IMP_RE3 ? "R" : "ROOM";
    size_t prefix_size = strlen(prefix);
    if (strncmp(base, prefix, prefix_size) || strlen(base + prefix_size) != 7 ||
        strcmp(base + prefix_size + 3, ".BSS")) return 0;
    char digits[4] = {0};
    for (size_t i = 0; i < 3; i++) {
        char c = base[prefix_size + i];
        if ('0' <= c && c <= '9') digits[i] = c;
        else if ('A' <= c && c <= 'F') digits[i] = (char)(c - 'A' + 'a');
        else return 0;
    }
    int re1 = game == PE_IMP_RE1;
    uint32_t slot_size = re1 ? 0x8000 : 0x10000, count = 0;
    if (pe_imp_sink_indexing(sink)) {
        for (uint32_t slot = 0; slot < PE_IMP_IMAGESET_VIEWS && slot * slot_size + 12 <= bss_size; slot++) {
            const uint8_t *hdr = bss + slot * slot_size;
            uint32_t version = pe_le16(hdr + 6);
            if (!pe_le16(hdr) || pe_le16(hdr + 2) != 0x3800 || (version != 2 && version != 3)) continue;
            char id[32], name[48];
            snprintf(id, sizeof id, "room/%s", digits);
            snprintf(name, sizeof name, "Room %c-%s", digits[0], digits + 1);
            return pe_imp_emit(sink, PE_IMP_IMAGESET, id, name, NULL) ? -1 : 0;
        }
        return 0;
    }
    Bytes rdt = {rdt_data, rdt_size};
    if (game == PE_IMP_RE3) rdt = ard_rdt(rdt);
    uint32_t sizes[PE_IMP_IMAGESET_VIEWS], extras[PE_IMP_IMAGESET_VIEWS];
    RoomFrame frames[PE_IMP_IMAGESET_VIEWS] = {0};
    for (uint32_t slot = 0; slot < PE_IMP_IMAGESET_VIEWS && slot * slot_size + 12 <= bss_size; slot++) {
        uint32_t offset = slot * slot_size, len = bss_size - offset;
        Bytes frame = {bss + offset, len < slot_size ? len : slot_size};
        uint32_t version = pe_le16(frame.data + 6);
        if (!pe_le16(frame.data) || pe_le16(frame.data + 2) != 0x3800 || (version != 2 && version != 3)) continue;
        len = frame.size;
        while (len > 12 && !frame.data[len - 1]) len--;
        len = (len + 3) & ~3u;
        if (len > frame.size) len = frame.size;
        Bytes atlas = re1 ? (Bytes){0} : bss_atlas(frame, &len);
        const uint8_t *cam = camera(rdt, game, slot);
        Bytes pri = {0};
        if (cam) {
            pri = tail(rdt, pe_le32(cam + (re1 ? 0 : 28)));
            pri.size = read_pri(pri, re1, NULL);
            if (re1 && pri.size) {
                atlas = tail(rdt, pe_le32(cam + 4));
                Tim tim;
                atlas.size = tim_read(atlas, game, &tim) ? 0 : tim.size;
            }
        }
        if (!pri.size) atlas.size = 0;
        frames[count] = (RoomFrame){cam, pri, atlas, slot, offset};
        sizes[count] = len;
        extras[count] = ROOM_HEADER + pri.size + atlas.size;
        count++;
    }
    if (!count) return 0;
    PeImpImageSet *set = pe_imp_imageset_alloc_extra(PE_IMP_IMAGESET_MDEC, ROOM_WIDTH, ROOM_HEIGHT,
                                                     count, sizes, extras);
    if (!set) return -1;
    uint8_t *out = set->payload;
    for (uint32_t i = 0; i < count; i++) {
        memcpy(out, bss + frames[i].offset, sizes[i]);
        out += sizes[i];
    }
    for (uint32_t i = 0; i < count; i++) {
        RoomFrame *frame = &frames[i];
        /* RMV1: slot, source game (zero if no camera), projection, eye/target, PRI byte count. */
        memcpy(out, "RMV1", 4);
        out[4] = (uint8_t)frame->slot;
        const uint8_t *cam = frame->cam;
        if (cam) {
            out[5] = (uint8_t)game;
            put32(out + 8, pe_le32(cam + (re1 ? 40 : 0)));
            memcpy(out + 12, cam + (re1 ? 8 : 4), 24);
        }
        put32(out + 36, frame->pri.size);
        if (frame->pri.size) memcpy(out + ROOM_HEADER, frame->pri.data, frame->pri.size);
        if (frame->atlas.size) memcpy(out + ROOM_HEADER + frame->pri.size, frame->atlas.data, frame->atlas.size);
        out += extras[i];
    }
    char id[32], name[48];
    snprintf(id, sizeof id, "room/%s", digits);
    snprintf(name, sizeof name, "Room %c-%s", digits[0], digits + 1);
    return pe_imp_emit(sink, PE_IMP_IMAGESET, id, name, set) ? -1 : 0;
}

static int room_data(const PeImpImageSet *set, uint32_t frame, Bytes *data, Bytes *pri, Bytes *atlas) {
    if (frame >= set->count) return -1;
    data->data = pe_imp_imageset_extra(set, frame, &data->size);
    if (!data->data) return 1;
    if (data->size < ROOM_HEADER || memcmp(data->data, "RMV", 3) ||
        (data->data[3] != '1' && data->data[3] != '2') ||
        data->data[4] >= PE_IMP_IMAGESET_VIEWS || data->data[5] > PE_IMP_RE3) return -1;
    /* The collision preview stored an explicit atlas size and appended the SCA block. */
    int has_collision = data->data[3] == '2';
    uint32_t header = has_collision ? ROOM_HEADER_COLLISION : ROOM_HEADER;
    uint32_t len = pe_le32(data->data + 36);
    if (header > data->size || len > data->size - header) return -1;
    uint32_t remaining = data->size - header - len;
    uint32_t atlas_size = has_collision ? pe_le32(data->data + 40) : remaining;
    if (atlas_size > remaining) return -1;
    *pri = (Bytes){data->data + header, len};
    *atlas = (Bytes){pri->data + len, atlas_size};
    return 0;
}

int pe_imp_re2_collision(const uint8_t *sca, uint32_t size, PeRe2RoomCollision *out) {
    return pe_imp_re2_collision_floor(sca, size, 0, out);
}

static int collision(const uint8_t *sca, uint32_t size, unsigned floor, int all, PeRe2RoomCollision *out) {
    out->count = 0;
    if (!sca) return 1;
    /* The count includes the 16-byte header. The next RDT section may
     * begin after padding, so only inspect the counted entries. */
    if (size < 16) return -1;
    uint32_t count = pe_le32(sca + 4);
    if (!count || count - 1 > PE_RE2_COLLIDER_MAX || count > size / 16) return -1;
    out->ceiling = (int32_t)pe_le32(sca + 8);
    for (uint32_t i = 1; i < count; i++) {
        const uint8_t *p = sca + i * 16;
        unsigned shape = pe_le16(p + 8) & 15;
        const uint32_t floors = pe_le32(p + 12);
        if (shape > 13 || (!all && (floor > 31 || !(floors & (1u << floor))))) continue;   /* this floor's */
        int32_t x = signed16(pe_le16(p)), z = signed16(pe_le16(p + 2));
        out->entries[out->count++] = (PeRe2Collider){
            x, z, x + (int32_t)pe_le16(p + 4), z + (int32_t)pe_le16(p + 6), (uint8_t)shape, (uint16_t)pe_le16(p + 10), floors,
            (uint16_t)pe_le16(p + 8), (uint16_t)i
        };
    }
    return out->count ? 0 : 1;
}

int pe_imp_re2_collision_floor(const uint8_t *sca, uint32_t size, unsigned floor, PeRe2RoomCollision *out) {
    return collision(sca, size, floor, 0, out);
}
int pe_imp_re2_collision_all(const uint8_t *sca, uint32_t size, PeRe2RoomCollision *out) {
    return collision(sca, size, 0, 1, out);
}

int pe_imp_re2_image_collision(const PeImpImageSet *set, PeRe2RoomCollision *out) {
    Bytes data, pri, atlas;
    out->count = 0;
    int rc = room_data(set, 0, &data, &pri, &atlas);
    if (rc) return rc;
    if (data.data[3] != '2' || data.data[6] != PE_IMP_RE2) return 1;
    const uint8_t *sca = atlas.data + atlas.size;
    return pe_imp_re2_collision(sca, (uint32_t)(data.data + data.size - sca), out);
}

/* whose walls: an entry stops what shares a bit of `stops` with its id and none of `spares` (SCA.C Sca_ck_hit).
 * Everyone's walls are asked for with 0x1000000 (OBA.C Sca_ck_em): what has bit 0x100 stops nobody that walks. */
typedef struct { uint16_t stops, spares; } Walls;
static const Walls k_player = {0x8000, 0x100}, k_enemy = {0x400, 0x100};
enum { SHAPE_DIAMOND = 5, SHAPE_CIRCLE, SHAPE_ALONG_X, SHAPE_ALONG_Z, SHAPE_SLOPE = 11, SHAPE_STAIRS };

static int stops(const PeRe2Collider *c, int floor, Walls walls) {
    return floor < 0 || ((c->floors & (1u << floor)) && (c->id & walls.stops) && !(c->id & walls.spares));
}

/* Within the entry's box widened by r, in whole units as the game counts them */
static int in_box(const PeRe2Collider *c, double x, double z, double r) {
    const double gx = floor(x) + r - c->x0, gz = floor(z) + r - c->z0;
    return gx >= 0 && gz >= 0 && gx < c->x1 - c->x0 + 2 * r && gz < c->z1 - c->z0 + 2 * r;
}

/* A slanted side as the body's centre meets it: the line from (x0, z0) to (x1, z1), x rising, and the wall's own
 * side it stands for. solid: +1 solid toward +z, -1 toward -z. slope: the push's dx for its dz. */
typedef struct { double x0, z0, x1, z1, wx0, wz0, wx1, wz1, slope; int solid; } Slant;

/* SCA.C Sca_hit_naname_a to _d (shapes 1 to 4) and Sca_hit_hishi's four sides (5), by where the body is. Neither
 * moves the line out by the body's radius: they shift the box's corners by it, which on a slant is less. */
static Slant slant_of(const PeRe2Collider *c, double x, double z, double r) {
    const double x0 = c->x0, x1 = c->x1, z0 = c->z0, z1 = c->z1, w = x1 - x0, d = z1 - z0;
    if (c->shape == SHAPE_DIAMOND) {
        const double cx = x0 + floor(w / 2), cz = z0 + floor(d / 2);
        if (x >= cx && z >= cz) return (Slant){cx, z1 + r, x1 + r, cz, cx, z1, x1, cz, (x1 + r - cx) / (z1 + r - cz), -1};
        if (z >= cz) return (Slant){x0 - r, cz, cx, z1 + r, x0, cz, cx, z1, (cx - x0 + r) / (z1 + r - cz), -1};
        if (x >= cx) return (Slant){cx, z0 - r, x1 + r, cz, cx, z0, x1, cz, (x1 + r - cx) / (cz - z0 + r), 1};
        return (Slant){x0 - r, cz, cx, z0 - r, x0, cz, cx, z0, (cx - x0 + r) / (cz - z0 + r), 1};
    }
    const double slope = (w + r) / (d + r);
    switch (c->shape) {
    case 1: return (Slant){x0 - r, z1, x1 + r, z0 - 2 * r, x0, z1, x1, z0, slope, 1};
    case 2: return (Slant){x0, z0 - r, x1 + r, z1, x0, z0, x1, z1, slope, 1};
    case 3: return (Slant){x0 - r, z0, x1, z1 + r, x0, z0, x1, z1, slope, -1};
    default: return (Slant){x0, z1 + r, x1 + r, z0, x0, z1, x1, z0, slope, -1};
    }
}

/* How far past the slant's line (x, z) is, along z: above 0 on its solid side */
static double past(const Slant *s, double x, double z) {
    const double run = s->x1 - s->x0;
    const double line = run ? (s->z1 - s->z0) * (x - s->x0) / run : 0;
    return (z - s->z0 - line) * s->solid;
}

/* Whether (x, z) is through the wall's own side, on the grid of 18 the game asks it on */
static int through(const Slant *s, double x, double z) {
    const double x0 = trunc(s->wx0 / 18), z0 = trunc(s->wz0 / 18), x1 = trunc(s->wx1 / 18), z1 = trunc(s->wz1 / 18);
    return ((trunc(x / 18) - x0) * (z1 - z0) - (trunc(z / 18) - z0) * (x1 - x0)) * s->solid < 0;
}

/* How deep a body is in a round wall of width `d` whose box starts at (x0, z0) (SCA.C Sca_hit_circle) */
static double depth_in_circle(double x0, double z0, double d, double x, double z, double r, double *dx, double *dz) {
    const double half = floor(d / 2);
    *dx = x - (x0 + half), *dz = z - (z0 + half);
    return half + r - floor(hypot(*dx, *dz));
}

/* A rounded wall's end where the body is (SCA.C Sca_hit_koban_x, _z): 1 and its circle's corner, 0 between the ends */
static int round_end(const PeRe2Collider *c, double x, double z, double *x0, double *z0, double *d) {
    *x0 = c->x0, *z0 = c->z0;
    *d = c->shape == SHAPE_ALONG_X ? c->z1 - c->z0 : c->x1 - c->x0;
    if (c->shape == SHAPE_CIRCLE) return 1;
    const int along_x = c->shape == SHAPE_ALONG_X;
    const double at = along_x ? x : z, from = along_x ? c->x0 : c->z0, to = along_x ? c->x1 : c->z1;
    if (at >= to - floor(*d / 2)) *(along_x ? x0 : z0) = to - *d;
    else if (at >= from + floor(*d / 2)) return 0;
    return 1;
}

/* The body's centre at (x, z) is where this wall would push it out */
static int in_wall(const PeRe2Collider *c, double x, double z, double r) {
    double x0, z0, d, dx, dz;
    if (!in_box(c, x, z, r)) return 0;
    if (c->shape >= 1 && c->shape <= SHAPE_DIAMOND) {
        const Slant s = slant_of(c, x, z, r);
        return past(&s, x, z) > 0;
    }
    if (c->shape >= SHAPE_CIRCLE && c->shape <= SHAPE_ALONG_Z && round_end(c, x, z, &x0, &z0, &d))
        return depth_in_circle(x0, z0, d, x, z, r, &dx, &dz) >= 1;
    return 1;
}

/* A body on its way: where it was, where it is */
typedef struct { double old_x, old_z, x, z, r; } Body;

static void push_back(Body *b) { b->x = b->old_x, b->z = b->old_z; }

/* SCA.C Sca_hosei_box: from inside a box to its nearer sides, (x, z) away */
static void push_nearest(Body *b, double x, double z) {
    const int against_x = (x < 0) != (b->x - b->old_x < 0), against_z = (z < 0) != (b->z - b->old_z < 0);
    if (against_x && !against_z && fabs(x) < 401) { b->x += x; return; }
    if (against_z && !against_x && fabs(z) < 401) { b->z += z; return; }
    const int along_x = fabs(x) < fabs(z);
    if ((against_x || against_z) && fabs(along_x ? x : z) >= 801) push_back(b);
    else if (along_x) b->x += x;
    else b->z += z;
}

/* SCA.C Sca_hit_box: out by the side the body came from, or, when it was inside already, the nearest (Sca_hit_box2) */
static void push_box(const PeRe2Collider *c, Body *b) {
    const double w = c->x1 - c->x0, d = c->z1 - c->z0, r = b->r;
    const double gap_x = floor(b->old_x) + r - c->x0, gap_z = floor(b->old_z) + r - c->z0;
    int by_x = gap_x < 0 || gap_x >= w + 2 * r, by_z = gap_z < 0 || gap_z >= d + 2 * r;
    if (gap_x == -1 || gap_x == w + 2 * r + 1) by_x = 1, by_z = 0;   /* against that side already: along it */
    if (gap_z == -1 || gap_z == d + 2 * r + 1) by_x = 0, by_z = 1;
    if (!by_x && !by_z) {
        const double far_x = c->x1 + r - b->x + 1, near_x = c->x0 - r - b->x - 1;
        const double far_z = c->z1 + r - b->z + 1, near_z = c->z0 - r - b->z - 1;
        push_nearest(b, -near_x < far_x ? near_x : far_x, -near_z < far_z ? near_z : far_z);
        return;
    }
    if (by_x) b->x = b->x >= b->old_x ? c->x0 - r - 1 : c->x0 + 2 * floor(w / 2) + r + 1;
    if (by_z) b->z = b->z >= b->old_z ? c->z0 - r - 1 : c->z0 + 2 * floor(d / 2) + r + 1;
}

/* Off a slanted side, square to it, and along it by what is left of the step. A push over 400, or a centre that got
 * through the wall itself, is not made: the body stays where it was. */
static void push_slant(const PeRe2Collider *c, Body *b) {
    const Slant s = slant_of(c, b->x, b->z, b->r);
    const double deep = past(&s, b->x, b->z), x = b->x, z = b->z;
    if (deep <= 0) return;
    if (c->shape != SHAPE_DIAMOND && through(&s, b->old_x, b->old_z)) {      /* from behind: it is a box there */
        const double from_x = c->shape == 2 || c->shape == 4 ? c->x0 - b->r : c->x0;
        const double from_z = c->shape >= 3 ? c->z0 - b->r : c->z0;
        if (x >= from_x && x < from_x + c->x1 - c->x0 + b->r && z >= from_z && z < from_z + c->z1 - c->z0 + b->r) push_box(c, b);
        return;
    }
    const double part = deep * s.slope / (s.slope * s.slope + 1), up = part * s.slope;
    if (part > 400 || up > 400) { push_back(b); return; }
    b->x += (s.z1 > s.z0 ? 1 : -1) * s.solid * part;
    b->z -= s.solid * up;
    if (c->shape == SHAPE_DIAMOND ? through(&s, b->x, b->z) : through(&s, x, z)) push_back(b);
}

static void push_round(const PeRe2Collider *c, Body *b) {
    double x0, z0, d, dx, dz;
    if (!round_end(c, b->x, b->z, &x0, &z0, &d)) { push_box(c, b); return; }
    const double deep = depth_in_circle(x0, z0, d, b->x, b->z, b->r, &dx, &dz);
    if (deep < 1) return;
    const double away = fmax(1, floor(hypot(dx, dz)));
    b->x += (dx + 8) * deep / away, b->z += (dz + 8) * deep / away;          /* the 8 is the game's */
}

/* SCA.C Sca_hit_slope: a ramp is walked onto by its ends and is a box from its sides */
static int beside_slope(const PeRe2Collider *c, const Body *b) {
    return c->type & 0x20 ? b->old_x < c->x0 - b->r || b->old_x > c->x1 + b->r
                          : b->old_z < c->z0 - b->r || b->old_z > c->z1 + b->r;
}

/* SCA.C Sca_ck_hit: the room's list once through, each wall moving the body before the next one looks */
static void push_out(const PeRe2RoomCollision *room, int floor, Walls walls, Body *b) {
    for (unsigned i = 0; i < room->count; i++) {
        const PeRe2Collider *c = &room->entries[i];
        if (!stops(c, floor, walls) || c->shape >= SHAPE_STAIRS || !in_box(c, b->x, b->z, b->r)) continue;
        if (c->shape >= 1 && c->shape <= SHAPE_DIAMOND) push_slant(c, b);
        else if (c->shape >= SHAPE_CIRCLE && c->shape <= SHAPE_ALONG_Z) push_round(c, b);
        else if (c->shape != SHAPE_SLOPE || beside_slope(c, b)) push_box(c, b);
    }
}

/* floor < 0: every entry, as decoded (pe_imp_re2_blocked); else that floor's walls */
static int blocked(const PeRe2RoomCollision *room, int floor, Walls walls, double x, double z, double radius) {
    if (fabs(x) > 32000 || fabs(z) > 32000) return 1;
    for (unsigned i = 0; i < room->count; i++) {
        const PeRe2Collider *c = &room->entries[i];
        if (stops(c, floor, walls) && (floor < 0 || c->shape < SHAPE_SLOPE) && in_wall(c, x, z, radius)) return 1;
    }
    return 0;
}

int pe_imp_re2_blocked(const PeRe2RoomCollision *room, double x, double z, double radius) {
    return blocked(room, -1, k_player, x, z, radius);
}
int pe_imp_re2_blocked_on(const PeRe2RoomCollision *room, unsigned floor, double x, double z, double radius) {
    return blocked(room, floor > 31 ? 31 : (int)floor, k_player, x, z, radius);
}

void pe_imp_re2_collision_set_id(PeRe2RoomCollision *room, unsigned slot, unsigned id) {
    for (unsigned i = 0; i < room->count; i++)
        if (room->entries[i].slot == slot) room->entries[i].id = (uint16_t)((room->entries[i].id & 0x7F) | (id & 0xFF80));
}

/* A step as the game takes it: there, then out of what is in the way. A room's corner can push a body from one wall
 * into another; the game sorts that out over its next frames, and here it is done at once, or the step isn't taken. */
static void slide(const PeRe2RoomCollision *room, int floor, Walls walls, double *x, double *z, double dx, double dz, double radius) {
    const double distance = hypot(dx, dz);
    if (!isfinite(distance) || distance > 64000 || radius < 1) return;
    const unsigned steps = (unsigned)fmax(1, ceil(distance / radius));   /* a wall can't be stepped over */
    for (unsigned i = 0; i < steps; i++) {
        Body b = {*x, *z, *x + dx / steps, *z + dz / steps, radius};
        push_out(room, floor, walls, &b);
        if (blocked(room, floor, walls, b.x, b.z, radius)) {
            const int stuck = blocked(room, floor, walls, *x, *z, radius);
            b.old_x = b.x, b.old_z = b.z;
            push_out(room, floor, walls, &b);
            if (!stuck && blocked(room, floor, walls, b.x, b.z, radius)) return;
        }
        *x = b.x, *z = b.z;
    }
}

void pe_imp_re2_slide(const PeRe2RoomCollision *room, double *x, double *z, double dx, double dz, double radius) {
    slide(room, -1, k_player, x, z, dx, dz, radius);
}
void pe_imp_re2_slide_on(const PeRe2RoomCollision *room, unsigned floor, double *x, double *z, double dx, double dz,
                         double radius) {
    slide(room, floor > 31 ? 31 : (int)floor, k_player, x, z, dx, dz, radius);
}
void pe_imp_re2_slide_enemy(const PeRe2RoomCollision *room, unsigned floor, double *x, double *z, double dx, double dz,
                            double radius) {
    slide(room, floor > 31 ? 31 : (int)floor, k_enemy, x, z, dx, dz, radius);
}
int pe_imp_re2_blocked_enemy(const PeRe2RoomCollision *room, unsigned floor, double x, double z, double radius) {
    return blocked(room, floor > 31 ? 31 : (int)floor, k_enemy, x, z, radius);
}
void pe_imp_re2_slide_class(const PeRe2RoomCollision *room, unsigned floor, uint16_t stopped_by, double *x, double *z,
                            double dx, double dz, double radius) {
    slide(room, floor > 31 ? 31 : (int)floor, (Walls){stopped_by, 0x100}, x, z, dx, dz, radius);
}

static int ground_span(const PeRe2RoomCollision *room, double x, double z, double *y,
                       int *low, int *high) {
    for (unsigned i = 0; i < room->count; i++) {
        const PeRe2Collider *c = &room->entries[i];
        if ((c->shape != 11 && c->shape != 12 && c->shape != 13) || x < c->x0 || x > c->x1 || z < c->z0 || z > c->z1) continue;
        /* the top: its floor level only (the steps field is a box's height, not a ramp's: SCA.C's
         * ground walk sets High_y = level * -1800 for these) */
        const double top = -(double)((c->type >> 6) & 0x1F) * PE_RE2_FLOOR_HEIGHT;
        double bottom = top + PE_RE2_FLOOR_HEIGHT;                 /* a slope: one floor */
        if (c->shape == 12 || c->shape == 13) {                    /* stairs / curve: from their lowest floor */
            uint32_t f = c->floors;
            bottom = 0;
            for (int k = 0; f && !(f & 1) && k < 31; k++, f >>= 1) bottom -= PE_RE2_FLOOR_HEIGHT;
        }
        if (c->shape == 13) {                                      /* SCA.C Sca_hit_curve / Sca_get_curve_high */
            const double half = (c->z1 - c->z0) * 0.5;
            const double dz = (c->z0 + half) - z;
            const double rad2 = half * half - dz * dz;
            *y = (bottom - half) + (rad2 > 0 ? sqrt(rad2) : 0.0);
            *low = *high = (int)lround(-bottom / PE_RE2_FLOOR_HEIGHT);
            if (*low < 0) *low = *high = 0;
            return 1;
        }
        const double w = c->x1 - c->x0, d = c->z1 - c->z0;
        double t;                                                  /* 0 at the bottom end, 1 at the top */
        switch ((c->type >> 4) & 3) {
        case 0: t = w ? (x - c->x0) / w : 0; break;
        case 1: t = w ? (c->x1 - x) / w : 0; break;
        case 2: t = d ? (z - c->z0) / d : 0; break;
        default: t = d ? (c->z1 - z) / d : 0; break;
        }
        *y = bottom + (top - bottom) * fmin(1, fmax(0, t));
        *low = (int)lround(-bottom / PE_RE2_FLOOR_HEIGHT);
        *high = (int)lround(-top / PE_RE2_FLOOR_HEIGHT);
        if (*low < 0) *low = 0;
        return 1;
    }
    return 0;
}

int pe_imp_re2_ground(const PeRe2RoomCollision *room, double x, double z, double *y) {
    int low, high;
    return ground_span(room, x, z, y, &low, &high);
}

/* SCA.C Sca_hit_curve: in a trough whoever is over half way out from its middle slips down, the faster the farther out
 * (`slips`: once a frame), and is pulled onto the round of it when more than 10 off. 1 when (x, z) is in one. */
static int in_trough(const PeRe2RoomCollision *room, double x, double *y, double *z, int slips) {
    for (unsigned i = 0; i < room->count; i++) {
        const PeRe2Collider *c = &room->entries[i];
        if (c->shape != 13 || !(c->id & k_player.stops) || x < c->x0 || x > c->x1 || *z < c->z0 || *z > c->z1) continue;
        double low = 0;
        uint32_t f = c->floors;
        for (int k = 0; f && !(f & 1) && k < 31; k++, f >>= 1) low -= PE_RE2_FLOOR_HEIGHT;
        const double r = (c->z1 - c->z0) / 2, middle = c->z0 + r, out = fabs(*z - middle);
        if (r <= 0) return 0;
        if (slips && out > r / 2) *y += (out * 2 - r) * 160 / r;
        const double dz = *z - middle, dy = *y - (low - r), d = hypot(dz, dy), off = r - d;
        if (fabs(off) > 10) *z += dz * off / (d + 1), *y += dy * off / (d + 1);
        return 1;
    }
    return 0;
}
void pe_imp_re2_slip(const PeRe2RoomCollision *room, double x, double *y, double *z) { in_trough(room, x, y, z, 1); }

static void walk_step(const PeRe2RoomCollision *room, int *floor, double *x, double *y,
                      double *z, double dx, double dz, double radius) {
    int low, high;
    double here, ahead;
    /* The floor under the visual height can still have a wall across the
     * staircase. Switch early when moving toward the other landing, or
     * recover a pose previously saved on the blocked side of that switch. */
    if (ground_span(room, *x, *z, &here, &low, &high)) {
        const int stuck = blocked(room, *floor, k_player, *x, *z, radius);
        const int on_stairs = pe_imp_re2_ground(room, *x + dx, *z + dz, &ahead);
        const int other = *floor == high ? low : high;
        if (other != *floor && !blocked(room, other, k_player, *x, *z, radius) &&
            (stuck || (on_stairs && (other > *floor ? ahead < here : ahead > here) &&
                       blocked(room, *floor, k_player, *x + dx, *z + dz, radius) &&
                       !blocked(room, other, k_player, *x + dx, *z + dz, radius))))
            *floor = other;
    }
    pe_imp_re2_slide_on(room, (unsigned)*floor, x, z, dx, dz, radius);
    if (in_trough(room, *x, y, z, 0)) return;                  /* all of it is its own floor's */
    if (ground_span(room, *x, *z, y, &low, &high)) {
        int sampled = (int)lround(-*y / PE_RE2_FLOOR_HEIGHT);
        if (sampled < 0) sampled = 0;
        if (sampled != *floor && !blocked(room, sampled, k_player, *x, *z, radius)) *floor = sampled;
    } else {
        *y = -(double)*floor * PE_RE2_FLOOR_HEIGHT;
    }
}

void pe_imp_re2_walk(const PeRe2RoomCollision *room, int *floor, double *x, double *y,
                     double *z, double dx, double dz, double radius) {
    const double distance = hypot(dx, dz);
    if (!isfinite(distance) || distance > 64000 || radius < 1) return;
    /* Sample the floor along the sweep too. A fast step can otherwise skip
     * the short passable strip at the end of a stair entirely. */
    const unsigned steps = (unsigned)fmax(1, ceil(distance / (radius * .25)));
    for (unsigned i = 0; i < steps; i++)
        walk_step(room, floor, x, y, z, dx / steps, dz / steps, radius);
}

int pe_imp_room_view(const PeImpImageSet *set, uint32_t frame, PeImpRoomView *view) {
    Bytes data, pri, atlas;
    int rc = room_data(set, frame, &data, &pri, &atlas);
    view->slot = frame;
    view->game = view->projection = view->mask_count = 0;
    memset(view->eye, 0, sizeof view->eye);
    memset(view->target, 0, sizeof view->target);
    if (rc) return rc < 0 ? -1 : 0;
    const uint8_t *p = data.data;
    view->slot = p[4];
    view->game = p[5];
    view->projection = pe_le32(p + 8);
    for (unsigned i = 0; i < 3; i++) {
        view->eye[i] = signed32(pe_le32(p + 12 + 4 * i));
        view->target[i] = signed32(pe_le32(p + 24 + 4 * i));
    }
    if (pri.size && read_pri(pri, view->game == PE_IMP_RE1, view) != pri.size) return -1;
    return 0;
}

/* RE2 uses a length header and RE3 uses a count of literal/back-reference commands.
 * Matches can overlap and must be expanded byte by byte. */
static uint32_t unpack_atlas(Bytes src, unsigned game, uint8_t *out) {
    int re3 = game == PE_IMP_RE3;
    uint32_t pos = re3 ? 4 : 6, written = 0;
    if (src.size < pos) return 0;
    uint32_t header = pe_le32(src.data);
    uint32_t limit = re3 ? TIM_MAX : header, commands = re3 ? header : src.size;
    if (limit > TIM_MAX || commands > src.size - (re3 ? 4u : 0u)) return 0;
    while (commands && (re3 || written < limit)) {
        commands--;
        if (pos >= src.size) return 0;
        uint32_t op = src.data[pos++], count, distance = 0;
        if (re3 && (op & 0x80)) {
            count = op & 0x7f;
        } else if (!re3 && (op & 0x10)) {
            if (op == 0xff) break;
            count = 32 - (op & 31);
            if (count == 16) {
                if (pos >= src.size) return 0;
                count += src.data[pos++];
            }
        } else {
            if (pos >= src.size) return 0;
            uint32_t next = src.data[pos++];
            if (re3) {
                count = (op >> 3) + 2;
                distance = ((op & 7) * 256 + next) + 4;
            } else {
                count = (op & 15) + 3;
                distance = 2048 - ((op & 0xe0) * 8 + next);
                if (count == 18) {
                    if (pos >= src.size) return 0;
                    count += src.data[pos++];
                }
            }
        }
        if (count > limit - written) return 0;
        if (distance) {
            if (distance > written) return 0;
            for (uint32_t i = 0; i < count; i++) out[written + i] = out[written + i - distance];
        } else {
            if (count > src.size - pos) return 0;
            memcpy(out + written, src.data + pos, count);
            pos += count;
        }
        written += count;
    }
    return written;
}

static uint32_t tim_pixel(const Tim *tim, uint32_t x, uint32_t y) {
    uint32_t i = y * tim->width + x;
    if (tim->mode == 0) return pe_le16(tim->palette + 2 * ((tim->pixels[i / 2] >> ((i & 1) * 4)) & 15));
    if (tim->mode == 1) return pe_le16(tim->palette + 2 * tim->pixels[i]);
    return pe_le16(tim->pixels + 2 * i);
}

static uint8_t expand_5(uint32_t channel) {
    channel &= 31;
    return (uint8_t)((channel << 3) | (channel >> 2));
}

static int decode_foreground(const PeImpImageSet *set, uint32_t frame, const PeImpRoomView *view,
                             uint8_t *rgba, uint16_t *depth, const uint8_t *groups) {
    Bytes data, pri, atlas;
    int rc = room_data(set, frame, &data, &pri, &atlas);
    if (rc) return rc;
    if (!atlas.size || !view->mask_count) return 1;
    if (view->mask_count > PE_IMP_ROOM_MASK_MAX || set->width != ROOM_WIDTH || set->height != ROOM_HEIGHT ||
        view->game != data.data[5] || view->slot != data.data[4]) return -1;

    uint8_t *decoded = NULL;
    if (view->game != PE_IMP_RE1) {
        decoded = malloc(TIM_MAX);
        if (!decoded) return -1;
        atlas = (Bytes){decoded, unpack_atlas(atlas, view->game, decoded)};
    }
    Tim tim;
    if (tim_read(atlas, view->game, &tim)) {
        free(decoded);
        return -1;
    }
    memset(depth, 0xff, ROOM_WIDTH * ROOM_HEIGHT * sizeof *depth);
    if (rgba) memset(rgba, 0, ROOM_WIDTH * ROOM_HEIGHT * 4);
    for (uint32_t i = 0; i < view->mask_count; i++) {
        const PeImpRoomMask *m = &view->masks[i];
        if (groups && m->group < 128 && !(groups[m->group >> 3] & (1u << (m->group & 7)))) continue;
        for (uint32_t row = 0; row < m->height && m->v + row < tim.height; row++) {
            int64_t y = (int64_t)m->y + row;
            if (y < 0 || y >= ROOM_HEIGHT) continue;
            for (uint32_t col = 0; col < m->width && m->u + col < tim.width; col++) {
                int64_t x = (int64_t)m->x + col;
                if (x < 0 || x >= ROOM_WIDTH) continue;
                uint32_t color = tim_pixel(&tim, m->u + col, m->v + row);
                uint32_t pixel = (uint32_t)(y * ROOM_WIDTH + x);
                if (!color || m->depth > depth[pixel]) continue;
                depth[pixel] = m->depth;
                if (!rgba) continue;
                uint8_t *dst = rgba + pixel * 4;
                dst[0] = expand_5(color);
                dst[1] = expand_5(color >> 5);
                dst[2] = expand_5(color >> 10);
                dst[3] = 255;
            }
        }
    }
    free(decoded);
    return 0;
}

int pe_imp_room_foreground(const PeImpImageSet *set, uint32_t frame, const PeImpRoomView *view, uint8_t *rgba) {
    uint16_t *depth = malloc(ROOM_WIDTH * ROOM_HEIGHT * sizeof *depth);
    if (!depth) return -1;
    int rc = decode_foreground(set, frame, view, rgba, depth, NULL);
    free(depth);
    return rc;
}

int pe_imp_room_foreground_depth_groups(const PeImpImageSet *set, uint32_t frame,
                                        const PeImpRoomView *view, const uint8_t groups[16], uint16_t *depth) {
    return decode_foreground(set, frame, view, NULL, depth, groups);
}

int pe_imp_room_foreground_depth(const PeImpImageSet *set, uint32_t frame,
                                 const PeImpRoomView *view, uint16_t *depth) {
    return pe_imp_room_foreground_depth_groups(set, frame, view, NULL, depth);
}
