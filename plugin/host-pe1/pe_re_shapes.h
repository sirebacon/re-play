#ifndef PE_RE_SHAPES_H
#define PE_RE_SHAPES_H
/* The key shapes of the enemies whose bodies change (pe_re_shape.h), read from the player's disc, and a shape
 * put on what the PE1 host draws: a field model, or the pack an enemy fights with. A game that has such bodies
 * gives a reader of its own (pe_re_shapes_re2.c), listed in pe_re_shapes.c. Main thread only. */
#include "pe_enemy_pack.h"
#include "pe_imp.h"
#include "pe_re_mount.h"
#include "pe_re_shape.h"

typedef struct {
    const char *game;
    int (*has)(unsigned kind);                     /* its body changes: worth reading */
    /* from the disc `asset`'s catalog entry (the enemy's model) names: 0, or -1 with why */
    int (*read)(const char *store, const char *asset, unsigned kind, PeReShapes *out, char *why, size_t n);
    /* one part's points as the disc numbers them: how many (the caller frees them), or -1 with why */
    int (*points)(const char *store, const char *asset, unsigned kind, unsigned part, int16_t (**out)[3], char *why,
                  size_t n);
} PeReShapeSource;
extern const PeReShapeSource pe_re_shape_source_re2;

/* An enemy kind's key shapes, read the first time they're asked for and kept; NULL: it has none. */
const PeReShapes *pe_re_shapes_of(const char *store, const char *game, unsigned kind);
void pe_re_shapes_clear(void);                     /* the discs may have changed, or it's over */

/* A copy of a model whose vertices follow a shape: the model itself is only read, and must outlive it. */
typedef struct PeReShaped PeReShaped;
PeReShaped *pe_re_shaped_new(const PeImpModel *model, const PeReShapes *shapes);   /* NULL: out of memory */
const PeImpModel *pe_re_shaped_model(PeReShaped *m, const PeReShape *shape);
void pe_re_shaped_free(PeReShaped *m);

/* Which row of `bend` each corner of its mesh's faces goes by (pe_re_mount.h), for a body that bends point by
 * point: read once for a model, and never changed. */
typedef struct PeReBent PeReBent;
PeReBent *pe_re_bent_new(const char *store, const char *game, unsigned kind, const PeImpModel *model, const PeReBend *bend);
const PeReBendPoint *pe_re_bent_point(const PeReBent *b, int quad, uint32_t face, int corner);   /* NULL: stiff */
void pe_re_bent_free(PeReBent *b);

/* A fight's pack whose mesh bends point by point (pe_re_mount.h), as the two parts each point hangs on are posed
 * now: its vertices of that mesh are found among the disc's points once, then each frame written bent just before
 * the pack is drawn, and put back before anything else reads or reshapes it (whatever those write stands). */
typedef struct PeRePackBent PeRePackBent;
PeRePackBent *pe_re_pack_bent_new(const char *store, const char *game, unsigned kind, const PeEnemyPack *pack,
                                  const PeReBend *bend);   /* NULL: it can't bend, or nothing of it does */
/* ... from the mesh's points (`count` of them, as the disc numbers them, in the model's own units) */
PeRePackBent *pe_re_pack_bent_of(const PeEnemyPack *pack, const PeReBend *bend, const int16_t (*at)[3], unsigned count);
unsigned pe_re_pack_bent_count(const PeRePackBent *b);      /* its vertices that bend */
void pe_re_pack_bend(PeRePackBent *b, PeEnemyPack *pack, int anim, int frame);   /* as frame `frame` of `anim` */
void pe_re_pack_unbend(PeRePackBent *b, PeEnemyPack *pack);
void pe_re_pack_bent_free(PeRePackBent *b, PeEnemyPack *pack);                   /* unbent first; pack NULL: not */

/* Parts (a bit each) of a fight's pack drawn as nothing, their vertices at their joints: for a part a body
 * shows only while its shapes move it, when its shapes can't be read. It stays so for that pack. */
void pe_re_shape_pack_fold(PeEnemyPack *pack, uint32_t parts);
/* The shape on a fight's pack, in place; NULL puts it back as it was built. */
void pe_re_shape_pack(PeEnemyPack *pack, const PeReShapes *shapes, const PeReShape *shape);
/* ... with how each part is turned now (rows: the room's axes; bones of them), for parts sized along the room's
 * axes (PeReShape.level); NULL: those are sized along their own. */
void pe_re_shape_pack_turned(PeEnemyPack *pack, const PeReShapes *shapes, const PeReShape *shape,
                             const double (*turn)[3][3]);
#endif
