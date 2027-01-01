#ifndef PE_RE_WALLS_H
#define PE_RE_WALLS_H
/* An imported room's walls (its collision list, pe_imp_room.h) between two points, or around one. Game
 * units, y growing downward. `att` picks the walls by the classes in an entry's Id: the game pack says
 * which class stops what (a shot, a flying round, a sound). Shared by the scripts, the 3D sound and a
 * battle's guns and rounds. */
#include "pe_imp_room.h"

/* Half the player's width against walls, landings and enemies: Aya has the build RE2 gives Claire (PLAYER.C Pl_init's
 * Atd[0].At_w 0x15E; Leon's is 0x1C2) */
#define PE_RE_PLAYER_WIDTH 350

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

/* A wall's bottom and top, y down (SCA.C Sca_get_low, Sca_get_high): its bottom the lowest of its floors, its top
 * Type's floor levels and steps up from floor 0 */
void pe_re_walls_heights(const PeRe2Collider *c, int *low, int *high);

/* ---- which side of a wall ---- */

/* What a body stands on (SCA.C Get_axis2): the floor, the ceiling, or a wall by the way it stands off it */
enum { PE_RE_ON_FLOOR, PE_RE_ON_CEILING, PE_RE_ON_WALL_X_MINUS, PE_RE_ON_WALL_X_PLUS, PE_RE_ON_WALL_Z_MINUS, PE_RE_ON_WALL_Z_PLUS };
/* The sides of a wall's box in the ground plan, a quarter turn (0x400) apart as facings are */
enum { PE_RE_SIDE_X_PLUS, PE_RE_SIDE_Z_MINUS, PE_RE_SIDE_X_MINUS, PE_RE_SIDE_Z_PLUS };

/* The side of wall `c` that `pos` is on, by the box's diagonals (SCA.C Sca_get_dir), and where that side is, on x or z
 * (Sca_get_pos) */
int pe_re_walls_side(const PeRe2Collider *c, const int pos[3]);
int pe_re_walls_edge(const PeRe2Collider *c, int side);
/* The same in the plane of the surface a body is on, the wall's height (its floors, levels and steps) for its depth
 * there: x and z on the floor and ceiling, z and y on a wall across x, y and x on one across z. `turned` has the sides
 * go round the way they look to a body on that surface (Sca_get_dir_super). `edge` puts `out` at that side of the box,
 * and leaves its other two (Sca_get_pos_super). */
int pe_re_walls_side_on(const PeRe2Collider *c, const int pos[3], int surface, int turned);
void pe_re_walls_edge_on(const PeRe2Collider *c, const int pos[3], int surface, int out[3]);
/* The walls of class `att`, in the room's order: every one of them on `floors` (SCA.C Sca_search), and those whose box,
 * widened by r, has (x, z) in it (Sca_ck_hit's list). How many; at most `max` go in `out`. */
int pe_re_walls_of(const PeRe2RoomCollision *room, unsigned att, uint32_t floors, const PeRe2Collider **out, int max);
int pe_re_walls_at(const PeRe2RoomCollision *room, int x, int z, int r, unsigned att, uint32_t floors,
                   const PeRe2Collider **out, int max);
/* Whether `pos` is past what is above and below it (Sca_get_ground with a radius of 0): under the floor, inside a solid of
 * class `att` or over the ceiling, which is the room's own or the underside of what hangs lower there. `at` is then the
 * height it met. */
int pe_re_walls_past(const PeRe2RoomCollision *room, const int pos[3], unsigned att, int *at);
#endif
