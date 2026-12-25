#ifndef PE_RE_SHAPE_H
#define PE_RE_SHAPE_H
/* Bodies that change shape. A game keeps some model parts more than once, as key shapes; a part is its first
 * shape with each of the others blended in by a weight (4096: all of it), and the parts hung on it move with
 * it. PeReShapes is a model's key shapes, read from the player's disc (a host's pe_re_shapes.h); PeReShape is
 * how one actor's body stands now, which its game's own code moves (pe_re_shape_re2.h). No game is named here. */
#include <stdint.h>

enum { PE_RE_SHAPE_PARTS = 32, PE_RE_SHAPE_BLOCKS = 9 };

typedef struct {
    uint16_t verts, blocks;                        /* blocks: the shapes that blend into the first; 0: it has none */
    uint16_t place[PE_RE_SHAPE_BLOCKS];            /* the set of parts' places each block goes with */
    int16_t (*base)[3];                            /* verts: as the model has them */
    int16_t (*frame)[3];                           /* (1 + blocks) * verts */
    /* the vertices as the part's faces first use them (triangles, then quads), each place once: a model built
     * from the faces alone has them in this order */
    uint16_t *order, ordered;
} PeReShapePart;

typedef struct {
    PeReShapePart part[PE_RE_SHAPE_PARTS];
    uint32_t bones, places;
    int16_t (*place)[3];                           /* places * bones: each part's place on its parent */
} PeReShapes;

typedef struct PeReShape {
    uint8_t on;                                    /* 0: the model as it is */
    uint8_t placed_by;                             /* the part (+ 1) whose weights placed every part last, 0 none */
    uint32_t moved;                                /* parts blended since then: each places those hung on it */
    uint32_t shown;                                /* parts blended at all; the others are the model's own */
    uint32_t hidden, sized;                        /* parts not drawn; parts drawn at `size` */
    uint8_t mesh[PE_RE_SHAPE_PARTS];               /* the part (+ 1) whose mesh is drawn there, 0 its own */
    int16_t size[PE_RE_SHAPE_PARTS][3];            /* 4096ths, on the part's own axes; what hangs on it stays */
    int16_t root_y;                                /* the root's height, 4096ths of its move's */
    int16_t weight[PE_RE_SHAPE_PARTS][PE_RE_SHAPE_BLOCKS];
} PeReShape;

void pe_re_shape_begin(PeReShape *s);              /* on, with nothing blended */
void pe_re_shape_move(PeReShape *s, unsigned part);       /* the part takes its weights */
void pe_re_shape_place(PeReShape *s, unsigned part);      /* every part's place is blended by this part's weights */

/* Part `part`'s vertices now, into out (its verts): the count, or 0 when it has no key shapes. */
unsigned pe_re_shape_verts(const PeReShapes *data, const PeReShape *s, unsigned part, int16_t (*out)[3]);
/* Each part's place on its parent now; `rel` holds the model's own for those the shapes don't place. */
void pe_re_shape_places(const PeReShapes *data, const PeReShape *s, const int16_t *parent, unsigned bones,
                        int32_t (*rel)[3]);
void pe_re_shapes_free(PeReShapes *data);

#endif
