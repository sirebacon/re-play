#ifndef PE_RE_GUN_LIGHT_H
#define PE_RE_GUN_LIGHT_H
/* A shot lights the room. For a few frames after a gun fires, one of the camera cut's lights becomes a light ahead of the
 * player, at least as bright as the game's colour for that frame, and then goes back to the cut's own. It falls only on
 * the people, the enemies and the player: the room's objects, its doors and its picture keep the cut's own light (the
 * game lights the bodies with it and puts the cut's light back before the rest is drawn).
 *
 * Game-neutral: the numbers are the game's (PeReGamePack.gun_light; RE2's, from GAME.C Gun_light_set and
 * Gun_light_reset, in pe_re_gun_light_re2.c), and what asks for a flash is the game's own effects (pe_re_esp.h,
 * pe_re_esp_take_light) or a round fired in a battle (pe_re_gun_light_fire). RE-Play's own code, written to the
 * behaviour of those routines. */
#include <stdint.h>
#include "pe_re_esp.h"

struct PeReRoomLight;

enum { PE_RE_GUN_LIGHT_FRAMES = 4 };

typedef struct PeReGunLightRule {
    uint8_t slot;                                  /* which of the cut's three lights the flash takes */
    uint8_t frames;                                /* the frames one flash lasts, 1 to PE_RE_GUN_LIGHT_FRAMES */
    uint8_t rgb[PE_RE_GUN_LIGHT_FRAMES][3];        /* each frame's colour: a channel of the cut's own that is brighter stays */
    uint8_t type;                                  /* the light's kind while it flashes (PeReRoomLightSource.type; 0 a point) */
    int16_t ahead;                                 /* how far ahead of the player, along the way she faces */
    int16_t y;                                     /* its height: the room's own y, not the player's */
    uint16_t reach;                                /* its kido */
} PeReGunLightRule;

/* What a flash is at: on (the game's Plight_flg), and the frames it has lit (Plight_cnt) */
typedef struct PeReGunLight {
    uint8_t on, frame;
} PeReGunLight;

/* A shot asks for a flash. One already on goes on as it is and ends when it would have: a shot in its frames lights none
 * of its own (the game's flag is already up, and it is cleared as that flash ends). */
void pe_re_gun_light_fire(PeReGunLight *g);

/* One drawn frame. With a flash on and the cut lit (`light->active`), it puts the flash in `light` (flash,
 * flash_slot, flash_light) with the player at (x, z) facing `dir` (4096ths of a turn, the room's Cdir_y), and
 * counts the frame; a flash that has lit all its frames is over after it. 1 when this frame is lit. A cut with no light
 * data of its own is lit by nothing, the flash neither, but its frames still go by. `light` NULL: they go by. */
int pe_re_gun_light_frame(PeReGunLight *g, const PeReGunLightRule *rule, struct PeReRoomLight *light, double x, double z,
                          int dir);

/* After the frame: a flash an effect asked for as it moved (pe_re_esp_take_light), which lights the next frame, as the
 * game's effects move after its bodies are drawn. 1 when one was asked for. */
int pe_re_gun_light_take(PeReGunLight *g, PeReEspPool *pool);

/* The light the bodies are drawn with: `light` itself when no flash is on in it, else `scratch`, a copy with the flash
 * in its light. What isn't a body (an object, a door) takes `light` as it is. */
const struct PeReRoomLight *pe_re_light_bodies(const struct PeReRoomLight *light, struct PeReRoomLight *scratch);

#endif
