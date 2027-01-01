/* A shot lights the room (pe_re_gun_light.h) */
#include <math.h>
#include <string.h>

#include "pe_re_gun_light.h"
#include "pe_re_scd.h"

void pe_re_gun_light_fire(PeReGunLight *g) {
    if (g) g->on = 1;
}

int pe_re_gun_light_frame(PeReGunLight *g, const PeReGunLightRule *rule, PeReRoomLight *light, double x, double z,
                          int dir) {
    if (!g) return 0;
    if (!rule || !rule->frames || rule->slot > 2) {
        *g = (PeReGunLight){0};
        return 0;
    }
    const unsigned frames = rule->frames < PE_RE_GUN_LIGHT_FRAMES ? rule->frames : PE_RE_GUN_LIGHT_FRAMES;
    int lit = 0;
    if (g->on && g->frame < frames) {
        if (light && light->active) {
            /* the cut's own light, brighter where the frame's colour is, ahead of the player and at the room's height */
            const PeReRoomLightSource *own = &light->light[rule->slot];
            PeReRoomLightSource *f = &light->flash_light;
            const double turn = (dir & 0xFFF) * acos(-1.0) / 2048.0;
            for (int c = 0; c < 3; c++) {
                const uint8_t want = rule->rgb[g->frame][c];
                f->rgb[c] = own->rgb[c] > want ? own->rgb[c] : want;
            }
            f->pos[0] = (int16_t)lround(x + rule->ahead * cos(turn));
            f->pos[1] = rule->y;
            f->pos[2] = (int16_t)lround(z - rule->ahead * sin(turn));
            f->kido = rule->reach;
            f->type = rule->type;
            light->flash = 1, light->flash_slot = rule->slot;
            lit = 1;
        }
        g->frame++;
    }
    if (g->on && g->frame >= frames) *g = (PeReGunLight){0};   /* its last frame drawn: over */
    return lit;
}

int pe_re_gun_light_take(PeReGunLight *g, PeReEspPool *pool) {
    if (!pe_re_esp_take_light(pool)) return 0;
    pe_re_gun_light_fire(g);
    return 1;
}

const PeReRoomLight *pe_re_light_bodies(const PeReRoomLight *light, PeReRoomLight *scratch) {
    if (!light || !light->flash || light->flash_slot > 2 || !scratch) return light;
    *scratch = *light;
    scratch->light[light->flash_slot] = light->flash_light;
    scratch->flash = 0;
    return scratch;
}
