#ifndef PE_RE_SHAPE_H
#define PE_RE_SHAPE_H
/* Bodies that change shape. A game keeps some model parts more than once, as key shapes; a part is its first
 * shape with each of the others blended in by a weight (4096: all of it), and the parts hung on it move with
 * it. PeReShapes is a model's key shapes, read from the player's disc (a host's pe_re_shapes.h); PeReShape is
 * how one actor's body stands now, which its game's own code moves (pe_re_shape_re2.h). No game is named here. */
#include <stdint.h>

enum { PE_RE_SHAPE_PARTS = 32, PE_RE_SHAPE_BLOCKS = 9, PE_RE_SHAPE_SLIDES = 4, PE_RE_SHAPE_SLIDE_FACES = 32 };

typedef struct {
    uint16_t verts, blocks;                        /* blocks: the shapes that blend into the first; 0: it has none */
    uint16_t place[PE_RE_SHAPE_BLOCKS];            /* the set of parts' places each block goes with */
    int16_t rest[PE_RE_SHAPE_BLOCKS];              /* each block's weight as the file gives it */
    int16_t (*base)[3];                            /* verts: as the model has them */
    int16_t (*frame)[3];                           /* (1 + blocks) * verts */
    /* the vertices as the part's faces first use them (triangles, then quads), each place once: a model built
     * from the faces alone has them in this order */
    uint16_t *order, ordered;
    uint16_t tris;                                 /* its faces are this many triangles, then quads */
} PeReShapePart;

/* Some of a part's faces whose picture slides over them (an eye that looks about): each face by its number among
 * the part's triangles or quads, and its corners as the places the part's faces first use (PeReShapePart.order),
 * which is how a model built from the faces alone numbers its vertices */
typedef struct {
    uint8_t part, faces;
    uint16_t ordered;                              /* the part's places in all */
    uint8_t page, row;                             /* the picture page and palette row the game puts them on */
    uint8_t quad[PE_RE_SHAPE_SLIDE_FACES];         /* 0: a triangle, 1: a quad */
    uint16_t face[PE_RE_SHAPE_SLIDE_FACES];
    uint16_t at[PE_RE_SHAPE_SLIDE_FACES][4];
} PeReShapeSlide;

typedef struct {
    PeReShapePart part[PE_RE_SHAPE_PARTS];
    uint32_t bones, places;
    int16_t (*place)[3];                           /* places * bones: each part's place on its parent */
    uint32_t slides;
    PeReShapeSlide slide[PE_RE_SHAPE_SLIDES];
} PeReShapes;

typedef struct PeReShape {
    uint8_t on;                                    /* 0: the model as it is */
    uint8_t placed_by;                             /* the part (+ 1) whose weights placed every part last, 0 none */
    uint32_t moved;                                /* parts blended since then: each places those hung on it */
    uint32_t shown;                                /* parts blended at all; the others are the model's own */
    uint32_t hidden, sized;                        /* parts not drawn; parts drawn at `size` */
    uint8_t mesh[PE_RE_SHAPE_PARTS];               /* the part (+ 1) whose mesh is drawn there, 0 its own */
    uint32_t level;                                /* sized parts whose size is along the room's axes, not their own */
    int16_t size[PE_RE_SHAPE_PARTS][3];            /* 4096ths, on the part's own axes; what hangs on it stays */
    uint32_t follows;                              /* parts whose place on their parent goes by the parent's size */
    int16_t whole;                                 /* the whole body's size about where it stands, 4096ths; 0: its own */
    uint32_t tinted, wet;                          /* parts drawn in `rgb`; parts that glisten (pe_re_tint.h) */
    uint32_t stained, faint;                       /* parts reddened by blood; parts that only add their light to what is behind */
    uint8_t rgb[PE_RE_SHAPE_PARTS][3];             /* a part's colour, 128: as its picture is */
    int16_t root_y;                                /* the root's height, 4096ths of its move's */
    int16_t weight[PE_RE_SHAPE_PARTS][PE_RE_SHAPE_BLOCKS];
    int8_t slide[PE_RE_SHAPE_SLIDES][2];           /* texels each slide's picture has moved: across (u), down (v) */
    uint8_t stiff;                                 /* its skin doesn't bend at its joints now (pe_re_mount.h) */
    struct { uint8_t part; int16_t yaw, pitch; } nod;   /* a part turned past its clip's own angles; part 0: none */
    int16_t lift[PE_RE_SHAPE_PARTS];               /* a part moved down (+) or up (-) on its parent, model units */
} PeReShape;

/* One axis of a slide that wanders to places its game picks (an eye): it pushes a texel a frame faster toward
 * where it is to go; a push that turns round keeps `keep_num`/`keep_den` of its pace; there with a pace below
 * `settle` it stops. It stays within lo..hi. */
typedef struct { int8_t lo, hi, settle, keep_num, keep_den; } PeReDriftRule;
typedef struct { int8_t at, to, push; int16_t pace; } PeReDrift;
void pe_re_drift_step(const PeReDriftRule *r, PeReDrift *d);

/* A part's shapes blended in one after another, as some bodies grow a part and draw it back (a tongue that
 * lashes out). A step waits `wait` frames, then each frame adds `by` to block `first`'s weight (a negative `by`
 * takes it away) until it is full (4096, or 0), then goes on to the next block up to `last`. PE_RE_RAMP_SHOWS:
 * the part is drawn from this step; PE_RE_RAMP_CLEARS: once the step is done, the blocks below `last` go to 0;
 * PE_RE_RAMP_HIDES: once it is done, the part isn't drawn. */
enum { PE_RE_RAMP_SHOWS = 1, PE_RE_RAMP_CLEARS = 2, PE_RE_RAMP_HIDES = 4 };
typedef struct { uint8_t wait, first, last, then; int16_t by; } PeReShapeRamp;
typedef struct { uint8_t on, step, block, waited; } PeReRamp;
void pe_re_ramp_start(PeReRamp *r);
/* A frame of `steps` on `part`: 1 while it runs (this frame included), 0 once it is over or not started */
int pe_re_ramp_step(PeReShape *s, unsigned part, const PeReShapeRamp *steps, unsigned n, PeReRamp *r);

void pe_re_shape_begin(PeReShape *s);              /* on, with nothing blended */
void pe_re_shape_move(PeReShape *s, unsigned part);       /* the part takes its weights */
void pe_re_shape_place(PeReShape *s, unsigned part);      /* every part's place is blended by this part's weights */

/* A colour channel of a part goes down by 1 until it is `least`; every channel starts at 128 */
void pe_re_shape_darken(PeReShape *s, unsigned part, const uint8_t least[3]);

/* Part `part`'s vertices now, into out (its verts): the count, or 0 when it has no key shapes. */
unsigned pe_re_shape_verts(const PeReShapes *data, const PeReShape *s, unsigned part, int16_t (*out)[3]);
/* Each part's place on its parent now; `rel` holds the model's own for those the shapes don't place. */
void pe_re_shape_places(const PeReShapes *data, const PeReShape *s, const int16_t *parent, unsigned bones,
                        int32_t (*rel)[3]);
void pe_re_shapes_free(PeReShapes *data);

/* `frame` of a clip (3 numbers for the root, then 3 angles a part) with what `s` turns turned, in `out`; or `frame`
 * itself when it turns nothing (`s` may be NULL). */
const int16_t *pe_re_shape_nodded(const PeReShape *s, const int16_t *frame, unsigned parts, int16_t *out);
#endif
