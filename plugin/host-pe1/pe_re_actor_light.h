/* One actor the PE1 host draws lit as RE2 lights a model (SUB.C Set_light, JOINT.C Joint_trans2): the cut's three
 * lights and its ambient colour on each of her parts, in place of PE's one tint and two lights from above and below.
 * The stage says each frame whom and where (pe_re_actor_light_set); the game asks as it draws an actor
 * (PE_HOOK_ACTOR_LIGHT), and only that actor takes them. Game-neutral. Main thread only. */
#ifndef PE_RE_ACTOR_LIGHT_H
#define PE_RE_ACTOR_LIGHT_H

struct PeReRoomLight;
struct PeHookActorLight;

/* `object` (the game's render object of the actor) lit by `light` as a model whose root stands at (x, y, z), in the
 * room's units, until the next set or off. A light with no data for the cut turns it off. */
void pe_re_actor_light_set(const void *object, const struct PeReRoomLight *light, double x, double y, double z);
void pe_re_actor_light_off(void);
/* The game's ask for one actor's lights: filled, and 1, for the actor set, else left as it is and 0. */
int pe_re_actor_light_apply(struct PeHookActorLight *ask);
/* Listen for the game's asks. 1 when the game offers them; else the host's own actor lighting stays the only one. */
int pe_re_actor_light_hooks(const char *mod_id);

#endif
