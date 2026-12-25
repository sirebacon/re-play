#ifndef PE_RE_WALLS_H
#define PE_RE_WALLS_H
/* An imported room's walls (its collision list, pe_imp_room.h) between two points, or around one. Game
 * units, y growing downward. `att` picks the walls by the classes in an entry's Id: the game pack says
 * which class stops what (a shot, a flying round, a sound). Shared by the scripts, the 3D sound and a
 * battle's guns and rounds. */
#include "pe_imp_room.h"

/* Whether a wall of class `att` cuts the line from a to b (SCA.C Sca_ck_line). `heights` also asks that
 * the wall reach the line's height: its box from the lowest of its floors up by its floor levels and
 * steps; without it, a wall in the ground plan counts at any height. */
int pe_re_walls_between(const PeRe2RoomCollision *room, const int a[3], const int b[3], unsigned att, int heights);

/* Whether `pos` is inside a wall of class `att`, widened by `r` on each side (SCA.C Sca_get_ground's
 * GROUND_IN_SOLID for the room's entries): within its shape in the ground plan, below its top and at or
 * above its lowest floor. Slopes, stairs and troughs, which Sca_get_ground measures by their surface, and
 * drops, which it skips, never count. */
int pe_re_walls_inside(const PeRe2RoomCollision *room, const int pos[3], int r, unsigned att);

/* The ground under `pos` (SCA.C Sca_get_ground, for the room's entries): the highest top at or below it,
 * widened by `r`, 0 the lowest floor there is. `*inside`: 1 when it is inside a wall, as above. */
int pe_re_walls_ground(const PeRe2RoomCollision *room, const int pos[3], int r, unsigned att, int *inside);
#endif
