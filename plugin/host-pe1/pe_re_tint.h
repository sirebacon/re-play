/* The colour of a fighting enemy's parts. The game draws an imported enemy in one light; a body whose source game
 * darkens its parts or makes them glisten (PeReShape.tinted, .wet) has its triangles recoloured where they lie in
 * the frame's draw list, once every actor is in it and before it is drawn. The triangles are the enemy battle's
 * own (one PeFt3 each, one after another in the pack's order), known by their picture corners. Main thread only. */
#ifndef PE_RE_TINT_H
#define PE_RE_TINT_H

#include <stdint.h>
#include "pe_enemy_pack.h"
#include "pe_re_shape.h"

struct RenderNativeTag;
/* `list`: a slot's ordering table of `count` entries (drawn from the last down). `only`: the first and last of the body's own
 * triangles, where others of its pack are about; NULL: all of the pack's. Returns the triangles coloured. */
int pe_re_tint(struct RenderNativeTag *list, int count, int slot, const PeEnemyPack *pack, const PeReShapes *shapes,
               const PeReShape *shape, const uintptr_t only[2]);

#endif
