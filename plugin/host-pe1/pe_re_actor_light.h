/* The game's own models in an imported room's light. The game lights a model with two lights, from above and
 * below, in one tint. RE2 lights the player as it lights everyone: three coloured lights and an ambient one,
 * by the camera on show (SUB.C Set_light, from JOINT.C's drawing of a body). The corner colours of a model lie
 * in the packets it is drawn from, so once the game has queued the frame they are worked out anew. */
#ifndef PE_RE_ACTOR_LIGHT_H
#define PE_RE_ACTOR_LIGHT_H

#include "pe_re_scd.h"
#include "pe1/render_lighting.h"
#include "pe1/render_object.h"

/* A corner's direction (its normal) is one of the game's 240, by number, and the game keeps that table to
 * itself. Its own drawing tells them: a model of ours with a corner for each is lit from many sides, and the
 * brightness each time says which way it faces, to a thousandth. Once is enough. `tint` is the room's
 * (g_RoomLightTint), put back after. 1 known; 0 not: with the game's Dynamic lighting on, its light is
 * another, and the models keep it. */
typedef struct {
    void (*draw)(RenderObjectEntity *object, void *view);      /* Render_DrawEntity */
    int (*lights)(void *object);                               /* Render_InitRoomPrimState */
    RenderLightColor *tint;
    int slot;                                                  /* the draw slot being filled */
} PeReActorLightHost;
int pe_re_actor_normals(const PeReActorLightHost *host);
int pe_re_actor_normal(int number, double out[3]);             /* of length 1; 0 before they are known */

/* Lights what `object` is drawn from in draw slot `slot`; `shade` 128, less while the room is faded out. 1 done; 0 left as the game lit it: no model, or it
 * is fading, flashing or tinted, which is colour of the game's own. */
int pe_re_actor_light(RenderObjectEntity *object, const PeReModelLight *light, int slot, unsigned shade);

#endif
