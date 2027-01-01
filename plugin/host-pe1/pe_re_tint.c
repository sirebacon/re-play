/* See pe_re_tint.h. */
#include "pe_re_tint.h"

#include <stdint.h>
#include <stdlib.h>

#include "common.h"
#include "pe1/render_packets.h"

/* the enemy battle's triangle, and one with a colour at each corner in its place */
typedef struct { RenderNativeTag tag; u32 color, xy0, uv0, xy1, uv1, xy2, uv2; } Flat;
typedef struct { RenderNativeTag tag; u32 color0, xy0, uv0, color1, xy1, uv1, color2, xy2, uv2; } Shaded;

enum { WET_MAX = 1024 };
typedef struct { Flat *at; RenderNativeTag *before; } Found;

static int by_place(const void *a, const void *b) {
    const uintptr_t x = (uintptr_t)((const Found *)a)->at, y = (uintptr_t)((const Found *)b)->at;
    return x < y ? -1 : x > y;
}

/* its picture corners are triangle `t`'s, wherever its texture was put */
static int is_of(const Flat *q, const PeEnemyTriangle *t) {
    unsigned low = t->u[0] < t->u[1] ? t->u[0] : t->u[1];
    if (t->u[2] < low) low = t->u[2];
    low = low / 128 * 128;
    const u32 uv[3] = {q->uv0, q->uv1, q->uv2};
    for (int c = 0; c < 3; c++) if ((uv[c] & 0xFFFF) != ((u32)(t->u[c] - low) | (u32)t->t[c] << 8)) return 0;
    return 1;
}

/* Model_color_plus(0x30, 0x202020) on the corners a face is sorted with: a triangle's second goes to the first
 * colour and its third half way to the second; a quad's second half way to the first, its third half way to the
 * second, and its fourth to the first */
static u32 half_way(u32 c, u32 to) {
    u32 out = 0;
    for (int s = 0; s < 24; s += 8) out |= (((c >> s & 0xFF) + (to >> s & 0xFF)) >> 1) << s;
    return out;
}
static u32 wet_corner(u32 light, int corner, int quad, int stained) {
    const u32 FIRST = stained ? 0x40 : 0x30, SECOND = stained ? 0x30 : 0x202020;   /* (stained: EM34.C Em34_Tume_color) */
    if (corner == 0) return light;
    if (corner == 2) return half_way(light, SECOND);
    return corner == 1 && quad ? half_way(light, FIRST) : FIRST;
}

static u32 tinted(u32 color, const uint8_t rgb[3]) {
    u32 out = 0;
    for (int c = 0; c < 3; c++) {
        const u32 v = (color >> 8 * c & 0xFF) * rgb[c] / 128;
        out |= (v > 255 ? 255 : v) << 8 * c;
    }
    return out;
}

/* which of the pack's triangles each of a run of them is (they lie in its order, the unseen left out); 0: not its */
static int match(const Found *run, int n, const PeEnemyPack *pack, int *of) {
    int t = 0;
    for (int i = 0; i < n; i++, t++) {
        while (t < pack->triangles && !is_of(run[i].at, &pack->triangle[t])) t++;
        if (t >= pack->triangles) return 0;
        of[i] = t;
    }
    return 1;
}

int pe_re_tint(RenderNativeTag *list, int count, int slot, const PeEnemyPack *pack, const PeReShapes *shapes,
               const PeReShape *shape, const uintptr_t only[2]) {
    static Found s_found[PE_ENEMY_MAX_TRIANGLES * 8];
    static int s_of[PE_ENEMY_MAX_TRIANGLES];
    static Shaded s_shaded[2][WET_MAX];
    if (!shape || !shape->on || !(shape->tinted | shape->wet | shape->stained | shape->faint) || !list || count < 1) return 0;
    int found = 0, done = 0, wet = 0;
    RenderNativeTag *before = &list[count - 1];
    for (long steps = 0; before != &list[0] && before->address && steps < 1 << 20; steps++) {
        RenderNativeTag *tag = (RenderNativeTag *)before->address;
        Flat *q = (Flat *)tag;
        const int entry = tag >= list && tag < list + count;
        if (!entry && (!only || ((uintptr_t)tag >= only[0] && (uintptr_t)tag <= only[1])) && tag->length == 7 && q->color >> 24 == 0x24 && found < (int)(sizeof s_found / sizeof *s_found))
            s_found[found].at = q, s_found[found++].before = before;
        before = tag;
    }
    qsort(s_found, (size_t)found, sizeof *s_found, by_place);
    for (int from = 0, n; from < found; from += n) {
        for (n = 1; from + n < found && s_found[from + n].at == s_found[from].at + n; n++) {}
        const Found *run = &s_found[from];
        if (n > pack->triangles || !match(run, n, pack, s_of)) continue;
        for (int i = 0; i < n; i++) {
            const PeEnemyTriangle *t = &pack->triangle[s_of[i]];
            const unsigned part = pack->vertex[t->v[0]].bone;
            Flat *q = run[i].at;
            if (part >= PE_RE_SHAPE_PARTS || !((shape->tinted | shape->wet | shape->stained | shape->faint) >> part & 1)) continue;
            u32 color = q->color & 0xFFFFFF;
            if (shape->tinted >> part & 1) color = tinted(color, shape->rgb[part]);
            q->color = color | 0x24u << 24;
            if (shape->faint >> part & 1)                   /* Late_set(1) with Attribute 2: added to what is behind */
                q->color |= 0x02u << 24, q->uv1 = (q->uv1 & ~(0x60u << 16)) | 0x20u << 16;
            done++;
            if (!((shape->wet | shape->stained) >> part & 1) || wet == WET_MAX) continue;
            /* its corners: a part's triangles come first, then two of each quad, {0, 1, 2} and {1, 3, 2} */
            int first = s_of[i];
            while (first > 0 && pack->vertex[pack->triangle[first - 1].v[0]].bone == part) first--;
            const int in = s_of[i] - first - (shapes && shapes->part[part].tris ? shapes->part[part].tris : pack->triangles);
            const int quad = in >= 0, second = quad && (in & 1);
            const int red = shape->stained >> part & 1;
            const u32 c0 = wet_corner(color, second ? 1 : 0, quad, red), c1 = wet_corner(color, second ? 3 : 1, quad, red);
            const u32 c2 = wet_corner(color, 2, quad, red);
            Shaded *w = &s_shaded[slot & 1][wet++];
            *w = (Shaded){{q->tag.address, 9}, c0 | 0x34u << 24, q->xy0, q->uv0, c1, q->xy1, q->uv1, c2, q->xy2, q->uv2};
            run[i].before->address = (uintptr_t)&w->tag;
            for (int k = 0; k < found; k++)            /* the one after it is found through it from now on */
                if (s_found[k].before == &q->tag) { s_found[k].before = &w->tag; break; }
        }
    }
    return done;
}
