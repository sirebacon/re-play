/* See pe_re_shapes.h. */
#include "pe_re_shapes.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_mod_api.h"

static const PeReShapeSource *const k_sources[] = {&pe_re_shape_source_re2};

enum { KEPT = 8 };
static struct { const PeReShapeSource *source; unsigned kind; int ok; PeReShapes shapes; } s_kept[KEPT];
static int s_kept_count;

const PeReShapes *pe_re_shapes_of(const char *store, const char *game, unsigned kind) {
    const PeReShapeSource *source = NULL;
    for (unsigned i = 0; game && i < sizeof k_sources / sizeof *k_sources; i++)
        if (!strcmp(k_sources[i]->game, game) && k_sources[i]->has(kind)) source = k_sources[i];
    if (!source || !store || !*store) return NULL;
    for (int i = 0; i < s_kept_count; i++)
        if (s_kept[i].source == source && s_kept[i].kind == kind) return s_kept[i].ok ? &s_kept[i].shapes : NULL;
    if (s_kept_count == KEPT) return NULL;
    char asset[PE_IMP_ID_MAX], why[200] = "";
    snprintf(asset, sizeof asset, "%s:enemy/em%02x", game, kind);
    const int k = s_kept_count++;
    s_kept[k].source = source, s_kept[k].kind = kind;
    s_kept[k].ok = !source->read(store, asset, kind, &s_kept[k].shapes, why, sizeof why);
    if (!s_kept[k].ok) pe_mod_log("pe_re_play", "%s: its body won't change shape (%s)", asset, why);
    return s_kept[k].ok ? &s_kept[k].shapes : NULL;
}

static void slides_forget(const PeEnemyPack *pack);
static void built_forget(void);
void pe_re_shapes_clear(void) {
    built_forget();
    slides_forget(NULL);   /* (the packs it found slides on are gone too) */
    for (int i = 0; i < s_kept_count; i++) pe_re_shapes_free(&s_kept[i].shapes);
    memset(s_kept, 0, sizeof s_kept);
    s_kept_count = 0;
}

/* ---- a field model ---- */

enum { NO_VERTEX = 0xFFFF };
struct PeReShaped {
    const PeImpModel *from;
    const PeReShapes *shapes;
    PeImpModel model;                              /* its parts, rel and pos are its own; the rest is `from`'s */
    PeImpPart *face;                               /* parts: the copied faces, each under its own part */
    uint16_t (*corner[PE_RE_SHAPE_PARTS][2])[4];   /* per face corner: its vertex in the shapes */
    int16_t (*verts)[3];
};

static uint16_t vertex_at(const PeReShapePart *p, const int16_t v[3]) {
    for (unsigned i = 0; i < p->verts; i++) if (!memcmp(p->base[i], v, sizeof *p->base)) return (uint16_t)i;
    return NO_VERTEX;
}

PeReShaped *pe_re_shaped_new(const PeImpModel *model, const PeReShapes *shapes) {
    PeReShaped *m = calloc(1, sizeof *m);
    if (!m) return NULL;
    unsigned most = 1;
    m->from = model, m->shapes = shapes, m->model = *model;
    m->model.part = calloc(model->parts ? model->parts : 1, sizeof *m->model.part);
    m->face = calloc(model->parts ? model->parts : 1, sizeof *m->face);
    m->model.rel = malloc((model->bones ? model->bones : 1) * sizeof *m->model.rel);
    m->model.pos = malloc((model->bones ? model->bones : 1) * sizeof *m->model.pos);
    int bad = !m->model.part || !m->face || !m->model.rel || !m->model.pos;
    for (uint32_t b = 0; !bad && b < model->parts; b++) {
        const PeImpPart *p = &model->part[b];
        const PeReShapePart *s = b < PE_RE_SHAPE_PARTS && shapes->part[b].blocks ? &shapes->part[b] : NULL;
        m->face[b] = *p, m->face[b].tri = m->face[b].quad = NULL;
        if (s && s->verts > most) most = s->verts;
        for (int quad = 0; quad < 2 && !bad; quad++) {
            const uint32_t count = quad ? p->quads : p->tris;
            const PeImpFace *f = quad ? p->quad : p->tri;
            if (!count) continue;
            PeImpFace *own = malloc(count * sizeof *own);
            if (quad) m->face[b].quad = own; else m->face[b].tri = own;
            if (!own) { bad = 1; break; }
            memcpy(own, f, count * sizeof *own);
            if (!s) continue;
            if (!(m->corner[b][quad] = malloc(count * sizeof **m->corner[b]))) { bad = 1; break; }
            for (uint32_t i = 0; i < count; i++)
                for (int k = 0; k < 4; k++) m->corner[b][quad][i][k] = k < 3 + quad ? vertex_at(s, f[i].v[k]) : NO_VERTEX;
        }
    }
    for (unsigned e = 0; !bad && e < shapes->slides; e++) {   /* the page and palette the game puts them on */
        const PeReShapeSlide *sl = &shapes->slide[e];
        for (unsigned k = 0; sl->part < model->parts && k < sl->faces; k++) {
            PeImpFace *own = sl->quad[k] ? m->face[sl->part].quad : m->face[sl->part].tri;
            if (sl->face[k] >= (sl->quad[k] ? model->part[sl->part].quads : model->part[sl->part].tris)) continue;
            own[sl->face[k]].page = (uint16_t)((own[sl->face[k]].page & ~15) | sl->page);
            own[sl->face[k]].clut = (uint16_t)((own[sl->face[k]].clut & 0x3F) | (0x1E0 + sl->row) << 6);
        }
    }
    if (bad || !(m->verts = malloc(most * sizeof *m->verts))) { pe_re_shaped_free(m); return NULL; }
    return m;
}

void pe_re_shaped_free(PeReShaped *m) {
    if (!m) return;
    for (uint32_t b = 0; m->face && b < m->from->parts; b++) free(m->face[b].tri), free(m->face[b].quad);
    for (int b = 0; b < PE_RE_SHAPE_PARTS; b++) free(m->corner[b][0]), free(m->corner[b][1]);
    free(m->face), free(m->verts), free(m->model.part), free(m->model.rel), free(m->model.pos);
    free(m);
}

const PeImpModel *pe_re_shaped_model(PeReShaped *m, const PeReShape *shape) {
    const PeImpModel *from = m->from;
    memcpy(m->model.rel, from->rel, from->bones * sizeof *from->rel);
    pe_re_shape_places(m->shapes, shape, from->parent, from->bones, m->model.rel);
    for (uint32_t b = 0; b < from->bones; b++)
        for (int c = 0; c < 3; c++)
            m->model.pos[b][c] = m->model.rel[b][c] + (from->parent[b] >= 0 ? m->model.pos[from->parent[b]][c] : 0);
    for (uint32_t b = 0; b < from->parts; b++) {
        const int known = b < PE_RE_SHAPE_PARTS;
        uint32_t src = known && shape->mesh[b] ? shape->mesh[b] - 1u : b;
        if (src >= from->parts) src = b;
        PeImpPart *part = &m->model.part[b];
        *part = m->face[src];
        if (known && (shape->hidden >> b & 1)) { part->tris = part->quads = 0; continue; }
        if (b >= from->bones) continue;                    /* not drawn there, and its mesh may be elsewhere */
        const int16_t *size = known && (shape->sized >> b & 1) ? shape->size[b] : NULL;
        const unsigned count = src < PE_RE_SHAPE_PARTS ? pe_re_shape_verts(m->shapes, shape, src, m->verts) : 0;
        for (int quad = 0; quad < 2; quad++) {
            const PeImpPart *was = &from->part[src];
            const uint32_t faces = quad ? was->quads : was->tris;
            for (uint32_t i = 0; i < faces; i++) {
                PeImpFace *f = quad ? &part->quad[i] : &part->tri[i];
                const PeImpFace *own = quad ? &was->quad[i] : &was->tri[i];
                for (int k = 0; k < 3 + quad; k++) {
                    const uint16_t v = count ? m->corner[src][quad][i][k] : NO_VERTEX;
                    const int16_t *at = v < count ? m->verts[v] : own->v[k];
                    for (int c = 0; c < 3; c++) f->v[k][c] = (int16_t)(size ? at[c] * size[c] >> 12 : at[c]);
                }
            }
        }
    }
    return &m->model;
}

/* ---- a skin that bends point by point ---- */

struct PeReBent {
    const PeReBend *bend;
    int16_t (*row[2])[4];                          /* triangles, quads: each corner's row, -1 none */
    uint32_t faces[2];
};

PeReBent *pe_re_bent_new(const char *store, const char *game, unsigned kind, const PeImpModel *model, const PeReBend *bend) {
    const PeReShapeSource *source = NULL;
    for (unsigned i = 0; game && i < sizeof k_sources / sizeof *k_sources; i++)
        if (!strcmp(k_sources[i]->game, game)) source = k_sources[i];
    if (!source || !store || !*store || !bend || !bend->points || bend->mesh >= model->parts) return NULL;
    char asset[PE_IMP_ID_MAX], why[200] = "out of memory";
    int16_t (*at)[3] = NULL;
    snprintf(asset, sizeof asset, "%s:enemy/em%02x", game, kind);
    const int count = source->points(store, asset, kind, bend->mesh, &at, why, sizeof why);
    PeReBent *b = count > 0 ? calloc(1, sizeof *b) : NULL;
    const PeImpPart *part = &model->part[bend->mesh];
    unsigned lost = 0;
    if (b) b->bend = bend;
    for (int quad = 0; b && quad < 2; quad++) {
        const PeImpFace *f = quad ? part->quad : part->tri;
        const uint32_t faces = quad ? part->quads : part->tris;
        if (faces && !(b->row[quad] = malloc(faces * sizeof *b->row[quad]))) { pe_re_bent_free(b), b = NULL; break; }
        b->faces[quad] = faces;
        for (uint32_t i = 0; i < faces; i++)
            for (int k = 0; k < 4; k++) {
                b->row[quad][i][k] = k < 3 + quad ? (int16_t)pe_re_bend_point_at(bend, at, (unsigned)count, f[i].v[k]) : -1;
                if (k < 3 + quad && b->row[quad][i][k] < 0) lost++;
            }
    }
    free(at);
    if (!b) pe_mod_log("pe_re_play", "%s: its skin won't bend (%s)", asset, why);
    else if (lost) pe_mod_log("pe_re_play", "%s: %u corners of its skin don't bend", asset, lost);
    return b;
}

const PeReBendPoint *pe_re_bent_point(const PeReBent *b, int quad, uint32_t face, int corner) {
    const int row = face < b->faces[quad] ? b->row[quad][face][corner] : -1;
    return row < 0 ? NULL : &b->bend->point[row];
}

void pe_re_bent_free(PeReBent *b) {
    if (!b) return;
    free(b->row[0]), free(b->row[1]);
    free(b);
}

/* ---- a fight's pack ---- */

static int16_t scaled(double v) {                  /* as the pack's builder rounds */
    const long r = lround(v);
    return (int16_t)(r > 32767 ? 32767 : r < -32768 ? -32768 : r);
}

/* The pictures that slide on a pack's faces (an eye that looks about): the triangles each slide covers, found
 * once by their corners, and their texels as built, so a slide is always from where they began. */
enum { SLID_PACKS = 4, SLID_TRIS = 2 * PE_RE_SHAPE_SLIDE_FACES };
static struct {
    const PeEnemyPack *pack;
    const PeEnemyTriangle *triangle;   /* as it was found: a pack made since at the same place isn't it */
    int triangles;
    unsigned tris[PE_RE_SHAPE_SLIDES];
    int tri[PE_RE_SHAPE_SLIDES][SLID_TRIS];
    uint16_t u[PE_RE_SHAPE_SLIDES][SLID_TRIS][3];
    uint8_t t[PE_RE_SHAPE_SLIDES][SLID_TRIS][3];
} s_slid[SLID_PACKS];
static unsigned s_slid_next;

static int corner_of(const PeReShapeSlide *sl, unsigned k, int first, unsigned v) {
    for (int c = 0; c < 4; c++) if (sl->at[k][c] != 0xFFFF && first + sl->at[k][c] == (int)v) return 1;
    return 0;
}

static void slides_forget(const PeEnemyPack *pack) {
    for (int i = 0; i < SLID_PACKS; i++)
        if (!pack || s_slid[i].pack == pack) memset(&s_slid[i], 0, sizeof s_slid[i]);
}

static int slides_found(PeEnemyPack *pack, const PeReShapes *shapes) {
    for (int i = 0; i < SLID_PACKS; i++)
        if (s_slid[i].pack == pack && s_slid[i].triangle == pack->triangle && s_slid[i].triangles == pack->triangles) return i;
    slides_forget(pack);
    const int k = (int)(s_slid_next++ % SLID_PACKS);
    memset(&s_slid[k], 0, sizeof s_slid[k]);
    s_slid[k].pack = pack, s_slid[k].triangle = pack->triangle, s_slid[k].triangles = pack->triangles;
    for (unsigned e = 0; e < shapes->slides && e < PE_RE_SHAPE_SLIDES; e++) {
        const PeReShapeSlide *sl = &shapes->slide[e];
        int first = -1, count = 0;
        for (int i = 0; i < pack->vertices; i++)
            if (pack->vertex[i].bone == sl->part) { if (first < 0) first = i; count++; }
        if (first < 0 || count != sl->ordered) continue;   /* not built from the faces alone */
        for (int t = 0; t < pack->triangles && s_slid[k].tris[e] < SLID_TRIS; t++) {
            PeEnemyTriangle *tr = &pack->triangle[t];
            for (unsigned f = 0; f < sl->faces; f++)
                if (corner_of(sl, f, first, tr->v[0]) && corner_of(sl, f, first, tr->v[1]) && corner_of(sl, f, first, tr->v[2])) {
                    const unsigned n = s_slid[k].tris[e]++;
                    s_slid[k].tri[e][n] = t;
                    if (sl->row < pack->palettes && (sl->page + 1) * 128 <= pack->tex_w) {   /* where the game puts it */
                        tr->palette = sl->row;
                        for (int c = 0; c < 3; c++) tr->u[c] = (uint16_t)(sl->page * 128 + tr->u[c] % 128);
                    }
                    memcpy(s_slid[k].u[e][n], tr->u, sizeof tr->u), memcpy(s_slid[k].t[e][n], tr->t, sizeof tr->t);
                    break;
                }
        }
    }
    return k;
}

/* Each slide's texels moved as far as the shape says, but no further than its picture's column (8-bit pages
 * are 128 texels wide) and the picture itself; NULL puts them back. */
static void slide_pack(PeEnemyPack *pack, const PeReShapes *shapes, const PeReShape *shape) {
    if (!shapes->slides || !pack->triangle) return;
    const int k = slides_found(pack, shapes);
    for (unsigned e = 0; e < shapes->slides && e < PE_RE_SHAPE_SLIDES; e++)
        for (unsigned n = 0; n < s_slid[k].tris[e]; n++) {
            PeEnemyTriangle *tr = &pack->triangle[s_slid[k].tri[e][n]];
            const uint16_t *u = s_slid[k].u[e][n];
            const uint8_t *t = s_slid[k].t[e][n];
            int du = shape ? shape->slide[e][0] : 0, dv = shape ? shape->slide[e][1] : 0;
            int ulo = u[0], uhi = u[0], vlo = t[0], vhi = t[0];
            for (int c = 1; c < 3; c++) {
                ulo = u[c] < ulo ? u[c] : ulo, uhi = u[c] > uhi ? u[c] : uhi;
                vlo = t[c] < vlo ? t[c] : vlo, vhi = t[c] > vhi ? t[c] : vhi;
            }
            const int col = ulo / 128 * 128, right = col + 127 < pack->tex_w - 1 ? col + 127 : pack->tex_w - 1;
            const int bottom = pack->tex_h - 1 < 255 ? pack->tex_h - 1 : 255;
            if (du < col - ulo) du = col - ulo;
            if (du > right - uhi) du = right - uhi;
            if (dv < -vlo) dv = -vlo;
            if (dv > bottom - vhi) dv = bottom - vhi;
            for (int c = 0; c < 3; c++) tr->u[c] = (uint16_t)(u[c] + du), tr->t[c] = (uint8_t)(t[c] + dv);
        }
}

/* A pack keeps a part's vertices in the order its faces first use them, in the rest pose. A part's own shape is
 * written from the disc's numbers each time, so nothing adds up; what has no shapes only follows its place. */
void pe_re_shape_pack_fold(PeEnemyPack *pack, uint32_t parts) {
    int32_t at[PE_ENEMY_MAX_BONES][3];
    if (!pack || pack->bones > PE_ENEMY_MAX_BONES) return;
    for (int b = 0; b < pack->bones; b++) {
        const PeEnemyBone *bone = &pack->bone[b];
        at[b][0] = bone->x, at[b][1] = bone->y, at[b][2] = bone->z;
        for (int c = 0; c < 3 && bone->parent >= 0; c++) at[b][c] += at[bone->parent][c];
    }
    for (int i = 0; i < pack->vertices; i++) {
        PeEnemyVertex *v = &pack->vertex[i];
        if (v->bone >= pack->bones || v->bone >= 32 || !(parts >> v->bone & 1)) continue;
        v->x = (int16_t)at[v->bone][0], v->y = (int16_t)at[v->bone][1], v->z = (int16_t)at[v->bone][2];
    }
}

/* The parts without shapes of their own are only where the pack has them, so a body that sizes or hides those
 * keeps them as they were built, from the first time until it is put back. */
static struct { const PeEnemyPack *pack; const PeEnemyVertex *vertex; int vertices; int16_t (*own)[3]; } s_built;

static void built_forget(void) { free(s_built.own), memset(&s_built, 0, sizeof s_built); }
static int built_is(const PeEnemyPack *p) {
    return s_built.own && s_built.pack == p && s_built.vertex == p->vertex && s_built.vertices == p->vertices;
}
static int built_keep(const PeEnemyPack *p, int32_t (*was)[3]) {
    if (built_is(p)) return 1;
    built_forget();
    if (!(s_built.own = malloc((size_t)p->vertices * sizeof *s_built.own))) return 0;
    s_built.pack = p, s_built.vertex = p->vertex, s_built.vertices = p->vertices;
    for (int i = 0; i < p->vertices; i++) {
        const PeEnemyVertex *v = &p->vertex[i];
        s_built.own[i][0] = (int16_t)(v->x - was[v->bone][0]), s_built.own[i][1] = (int16_t)(v->y - was[v->bone][1]);
        s_built.own[i][2] = (int16_t)(v->z - was[v->bone][2]);
    }
    return 1;
}

/* A part's corner `d` (on its own axes) at its size: along those axes, or the room's as it is turned now */
static void size_corner(const PeReShape *shape, int b, const double (*turn)[3][3], double d[3]) {
    if (!shape || b >= PE_RE_SHAPE_PARTS || !(shape->sized >> b & 1)) return;
    const int16_t *size = shape->size[b];
    if (!(shape->level >> b & 1) || !turn) {
        for (int c = 0; c < 3; c++) d[c] = d[c] * size[c] / 4096.0;
        return;
    }
    double at[3];
    for (int r = 0; r < 3; r++) at[r] = (turn[b][r][0] * d[0] + turn[b][r][1] * d[1] + turn[b][r][2] * d[2]) * size[r] / 4096.0;
    for (int c = 0; c < 3; c++) d[c] = turn[b][0][c] * at[0] + turn[b][1][c] * at[1] + turn[b][2][c] * at[2];
}

void pe_re_shape_pack(PeEnemyPack *pack, const PeReShapes *shapes, const PeReShape *shape) {
    pe_re_shape_pack_turned(pack, shapes, shape, NULL);
}

void pe_re_shape_pack_turned(PeEnemyPack *pack, const PeReShapes *shapes, const PeReShape *shape,
                             const double (*turn)[3][3]) {
    static int16_t verts[4096][3];
    int32_t rel[PE_ENEMY_MAX_BONES][3], was[PE_ENEMY_MAX_BONES][3], now[PE_ENEMY_MAX_BONES][3];
    /* each part's place in the model's own units, where the shapes know it: a part past the skeleton's (the
     * importer seats those itself) has only the pack's */
    int32_t at_rest[PE_ENEMY_MAX_BONES][3];
    uint8_t placed[PE_ENEMY_MAX_BONES];
    int16_t parent[PE_ENEMY_MAX_BONES];
    unsigned seen[PE_ENEMY_MAX_BONES] = {0}, count[PE_ENEMY_MAX_BONES] = {0};
    const double sc = pack->source_scale;
    if (!shapes || sc <= 0 || pack->bones > PE_ENEMY_MAX_BONES) return;
    slide_pack(pack, shapes, shape);
    for (int i = 0; i < pack->vertices; i++) count[pack->vertex[i].bone]++;
    for (int b = 0; b < pack->bones; b++) {
        const PeEnemyBone *bone = &pack->bone[b];
        parent[b] = bone->parent;
        was[b][0] = bone->x, was[b][1] = bone->y, was[b][2] = bone->z;
        for (int c = 0; c < 3; c++) {
            if (bone->parent >= 0) was[b][c] += was[bone->parent][c];
            rel[b][c] = (uint32_t)b < shapes->bones ? shapes->place[b][c] : 0;
        }
    }
    pe_re_shape_places(shapes, shape, parent, (unsigned)pack->bones, rel);
    for (int b = 0; b < pack->bones; b++) {
        PeEnemyBone *bone = &pack->bone[b];
        if (b && (uint32_t)b < shapes->bones) bone->x = scaled(rel[b][0] * sc), bone->y = scaled(rel[b][1] * sc), bone->z = scaled(rel[b][2] * sc);
        placed[b] = (uint32_t)b < shapes->bones && (bone->parent < 0 || placed[bone->parent]);
        now[b][0] = bone->x, now[b][1] = bone->y, now[b][2] = bone->z;
        for (int c = 0; c < 3; c++) {
            at_rest[b][c] = rel[b][c] + (bone->parent >= 0 ? at_rest[bone->parent][c] : 0);
            if (bone->parent >= 0) now[b][c] += now[bone->parent][c];
        }
    }
    uint32_t bare = 0;                                     /* parts with no shapes, sized or hidden */
    for (int b = 0; shape && b < pack->bones && b < PE_RE_SHAPE_PARTS; b++)
        if (((shape->sized | shape->hidden) >> b & 1) && !shapes->part[b].blocks) bare |= 1u << b;
    const int kept = bare ? built_keep(pack, was) : built_is(pack);
    int loaded = -1;
    for (int i = 0; i < pack->vertices; i++) {             /* a bone's vertices lie together */
        PeEnemyVertex *v = &pack->vertex[i];
        const int b = v->bone;
        const PeReShapePart *p = b < PE_RE_SHAPE_PARTS ? &shapes->part[b] : NULL;
        const int32_t own[3] = {v->x - was[b][0], v->y - was[b][1], v->z - was[b][2]};
        if (p && p->blocks && p->ordered == count[b] && p->verts <= 4096) {
            const unsigned at = p->order[seen[b]++];
            if (loaded != b) pe_re_shape_verts(shapes, shape, (unsigned)b, verts), loaded = b;
            const int hidden = shape && (shape->hidden >> b & 1);     /* folded into its joint: nothing to draw */
            int16_t *to[3] = {&v->x, &v->y, &v->z};
            double d[3] = {hidden ? 0 : verts[at][0], hidden ? 0 : verts[at][1], hidden ? 0 : verts[at][2]};
            size_corner(shape, b, turn, d);
            for (int c = 0; c < 3; c++)
                *to[c] = placed[b] ? scaled((at_rest[b][c] + d[c]) * sc) : (int16_t)(now[b][c] + scaled(d[c] * sc));
            continue;
        }
        if (kept) {
            const int hidden = shape && b < PE_RE_SHAPE_PARTS && (shape->hidden >> b & 1);
            double d[3] = {hidden ? 0 : s_built.own[i][0], hidden ? 0 : s_built.own[i][1], hidden ? 0 : s_built.own[i][2]};
            size_corner(shape, b, turn, d);
            v->x = scaled(now[b][0] + d[0]), v->y = scaled(now[b][1] + d[1]), v->z = scaled(now[b][2] + d[2]);
            continue;
        }
        v->x = (int16_t)(now[b][0] + own[0]), v->y = (int16_t)(now[b][1] + own[1]), v->z = (int16_t)(now[b][2] + own[2]);
    }
    if (kept && !bare) built_forget();                     /* it is as it was built again */
}

/* ---- a fight's pack whose skin bends point by point ---- */

struct PeRePackBent {
    const PeReBend *bend;
    const PeEnemyVertex *vertex;                   /* the pack's vertices as they were found: another pack isn't it */
    int vertices;
    unsigned count;                                /* its mesh's vertices that bend: */
    int *index;                                    /* each one's place in the pack */
    int16_t *row;                                  /* its row of the bend */
    int16_t (*rest)[3];                            /* where it is unbent, as the pack's rules last left it */
    int16_t (*wrote)[3];                           /* where it was last put bent */
    int bent;                                      /* the pack holds what was last written */
};

PeRePackBent *pe_re_pack_bent_of(const PeEnemyPack *pack, const PeReBend *bend, const int16_t (*at)[3], unsigned count) {
    double rest[PE_ENEMY_MAX_BONES][3];
    const double sc = pack ? pack->source_scale : 0;
    if (!pack || !bend || !bend->points || !at || !count || sc <= 0 || pack->bones > PE_ENEMY_MAX_BONES ||
        (int)bend->mesh >= pack->bones)
        return NULL;
    for (int b = 0; b < pack->bones; b++) {
        const PeEnemyBone *bone = &pack->bone[b];
        rest[b][0] = bone->x, rest[b][1] = bone->y, rest[b][2] = bone->z;
        for (int c = 0; c < 3 && bone->parent >= 0; c++) rest[b][c] += rest[bone->parent][c];
    }
    PeRePackBent *b = calloc(1, sizeof *b);
    if (!b || !(b->index = malloc((size_t)pack->vertices * sizeof *b->index)) ||
        !(b->row = malloc((size_t)pack->vertices * sizeof *b->row))) {
        pe_re_pack_bent_free(b, NULL);
        return NULL;
    }
    /* a pack's numbers are the disc's at its size, rounded (and again as a fight fits it to the room) */
    const double within = 3.0 / sc + 1;
    for (int i = 0; i < pack->vertices; i++) {
        const PeEnemyVertex *v = &pack->vertex[i];
        if (v->bone != bend->mesh || v->bone2 != PE_ENEMY_NO_BONE) continue;
        const double own[3] = {(v->x - rest[v->bone][0]) / sc, (v->y - rest[v->bone][1]) / sc, (v->z - rest[v->bone][2]) / sc};
        const int row = pe_re_bend_point_near(bend, at, count, own, within);
        const PeReBendPoint *p = row >= 0 ? &bend->point[row] : NULL;
        if (!p || p->part < 0 || p->part >= pack->bones || p->other < 0 || p->other >= pack->bones) continue;
        b->index[b->count] = i, b->row[b->count++] = (int16_t)row;
    }
    if (!b->count || !(b->rest = malloc(b->count * sizeof *b->rest)) || !(b->wrote = malloc(b->count * sizeof *b->wrote))) {
        pe_re_pack_bent_free(b, NULL);
        return NULL;
    }
    b->bend = bend, b->vertex = pack->vertex, b->vertices = pack->vertices;
    return b;
}

PeRePackBent *pe_re_pack_bent_new(const char *store, const char *game, unsigned kind, const PeEnemyPack *pack,
                                  const PeReBend *bend) {
    const PeReShapeSource *source = NULL;
    for (unsigned i = 0; game && i < sizeof k_sources / sizeof *k_sources; i++)
        if (!strcmp(k_sources[i]->game, game)) source = k_sources[i];
    if (!source || !store || !*store || !pack || !bend || !bend->points) return NULL;
    char asset[PE_IMP_ID_MAX], why[200] = "its mesh isn't in the pack";
    int16_t (*at)[3] = NULL;
    snprintf(asset, sizeof asset, "%s:enemy/em%02x", game, kind);
    const int count = source->points(store, asset, kind, bend->mesh, &at, why, sizeof why);
    PeRePackBent *b = count > 0 ? pe_re_pack_bent_of(pack, bend, (const int16_t (*)[3])at, (unsigned)count) : NULL;
    free(at);
    if (!b) pe_mod_log("pe_re_play", "%s: its skin won't bend in a fight (%s)", asset, why);
    return b;
}

unsigned pe_re_pack_bent_count(const PeRePackBent *b) { return b ? b->count : 0; }

static int bent_fits(const PeRePackBent *b, const PeEnemyPack *pack) {
    return b && pack && pack->vertex == b->vertex && pack->vertices == b->vertices;
}

/* Vertex k of it holds what was last written there: else the pack's rules have put their own since */
static int bent_as_written(const PeRePackBent *b, const PeEnemyPack *pack, unsigned k) {
    const PeEnemyVertex *v = &pack->vertex[b->index[k]];
    return b->bent && v->x == b->wrote[k][0] && v->y == b->wrote[k][1] && v->z == b->wrote[k][2];
}

void pe_re_pack_unbend(PeRePackBent *b, PeEnemyPack *pack) {
    if (!b || !b->bent || !bent_fits(b, pack)) return;
    for (unsigned k = 0; k < b->count; k++)
        if (bent_as_written(b, pack, k)) {
            PeEnemyVertex *v = &pack->vertex[b->index[k]];
            v->x = b->rest[k][0], v->y = b->rest[k][1], v->z = b->rest[k][2];
        }
    b->bent = 0;
}

/* A part's pose, as pe_enemy_pose moves its points: t + m (v - its joint at rest) */
static int pack_pose(const PeEnemyPack *pack, int anim, int frame, int bone, PeReBendPose *out) {
    static const double origin[3] = {0, 0, 0};
    if (pe_enemy_bone_point(pack, anim, frame, bone, origin, out->t)) return -1;
    for (int c = 0; c < 3; c++) {
        double unit[3] = {0, 0, 0}, to[3];
        unit[c] = 1;
        if (pe_enemy_bone_point(pack, anim, frame, bone, unit, to)) return -1;
        for (int r = 0; r < 3; r++) out->m[r][c] = to[r] - out->t[r];
    }
    return 0;
}

void pe_re_pack_bend(PeRePackBent *b, PeEnemyPack *pack, int anim, int frame) {
    if (!bent_fits(b, pack) || anim < 0 || anim >= pack->anims) return;
    for (unsigned k = 0; k < b->count; k++)        /* what the pack's rules left is where it is unbent */
        if (!bent_as_written(b, pack, k)) {
            const PeEnemyVertex *v = &pack->vertex[b->index[k]];
            b->rest[k][0] = v->x, b->rest[k][1] = v->y, b->rest[k][2] = v->z;
        }
    double rest[PE_ENEMY_MAX_BONES][3];
    PeReBendPose pose[PE_ENEMY_MAX_BONES];
    uint8_t posed[PE_ENEMY_MAX_BONES] = {0};       /* 1 posed, 2 can't be */
    for (int i = 0; i < pack->bones; i++) {
        const PeEnemyBone *bone = &pack->bone[i];
        rest[i][0] = bone->x, rest[i][1] = bone->y, rest[i][2] = bone->z;
        for (int c = 0; c < 3 && bone->parent >= 0; c++) rest[i][c] += rest[bone->parent][c];
    }
    for (unsigned k = 0; k < b->count; k++) {
        const PeReBendPoint *p = &b->bend->point[b->row[k]];
        const int part[3] = {b->bend->mesh, p->part, p->other};
        PeEnemyVertex *v = &pack->vertex[b->index[k]];
        const double at[3] = {b->rest[k][0], b->rest[k][1], b->rest[k][2]};
        PeReBendPose three[3];
        double joint[3][3], out[3];
        int ok = 1;
        for (int j = 0; j < 3; j++) {
            if (!posed[part[j]]) posed[part[j]] = pack_pose(pack, anim, frame, part[j], &pose[part[j]]) ? 2 : 1;
            ok = ok && posed[part[j]] == 1;
            three[j] = pose[part[j]];
            memcpy(joint[j], rest[part[j]], sizeof joint[j]);
        }
        if (!ok || pe_re_bend_onto(three, (const double (*)[3])joint, p->share, at, out)) {
            v->x = b->rest[k][0], v->y = b->rest[k][1], v->z = b->rest[k][2];
        } else
            v->x = scaled(out[0]), v->y = scaled(out[1]), v->z = scaled(out[2]);
        b->wrote[k][0] = v->x, b->wrote[k][1] = v->y, b->wrote[k][2] = v->z;
    }
    b->bent = 1;
}

void pe_re_pack_bent_free(PeRePackBent *b, PeEnemyPack *pack) {
    if (!b) return;
    if (pack) pe_re_pack_unbend(b, pack);
    free(b->index), free(b->row), free(b->rest), free(b->wrote);
    free(b);
}
