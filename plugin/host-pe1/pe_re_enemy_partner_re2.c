/* The player's partner in RE-Play's battle, for the enemies in it: each is told of her as it thinks, goes for her rather
 * than Aya when RE2's would (pe_enemy_partner_re2.h), and takes what her shots do. She herself is RE-Play's to move
 * (pe_re_partner_re2.c). */
#include <math.h>
#include <stddef.h>
#include <string.h>

#include "pe_enemy_flinch_re2.h"
#include "pe_mod_api.h"
#include "pe_re_enemy_internal.h"
#include "pe_re_stage.h"
#include "re_play_api.h"

#define HAS(api, field) ((api) && (api)->struct_size >= offsetof(PeRePlayApi, field) + sizeof (api)->field && (api)->field)

static struct {
    int here;
    PeRePartner p;
    PeEnemyFoeView v;                /* the foe's view, with her where Aya would be */
} s_with[PE_ENEMY_FOES];

static const PeRePlayApi *re_api(void) { return pe_service_get(RE_PLAY_SERVICE, RE_PLAY_SERVICE_VERSION); }
static int off(int turn) { return ((turn + 0x800) & 0xFFF) - 0x800; }

int pe_enemy_partner_meets(Foe *f, const PeEnemyFoeView *v, int down, int floored, int safe, int *column) {
    const PeRePlayApi *api = re_api();
    const int i = pe_enemy_cur_index();
    s_with[i].here = 0;
    if (f->slot < 0 || f->per <= 0 || !HAS(api, battle_partner) || !HAS(api, battle_partner_hurt)) return 0;
    const PeRePartnerFoe me = {.y = -f->lift * f->per, .width = pe_enemy_body_width(f), .dir = (f->facing - 0x400) & 0xFFF, .dead = f->hp <= 0,
                               .lies = down || floored, .floored = floored, .safe = safe};
    PeRePartner *p = &s_with[i].p;
    if (api->battle_partner((uint8_t)f->slot, &me, v->aya_dist * f->per, p) != 1) return 0;
    PeEnemyFoeView *her = &s_with[i].v;
    *her = *v;
    her->aya_x = p->x, her->aya_z = p->z, her->aya_dist = hypot(p->x - v->x, p->z - v->z);
    her->aya_bearing = off((int)lround(atan2(p->x - v->x, p->z - v->z) * 2048 / PE_ENEMY_PI) - v->facing);
    her->aya_hp = p->life > 0 ? p->life : 1, her->aya_hp_max = 200;
    s_with[i].here = 1;
    *column = p->column;
    return p->hit;
}

const PeEnemyFoeView *pe_enemy_partner_view(int foe) { return s_with[foe].here ? &s_with[foe].v : NULL; }
int pe_enemy_partner_wanted(int foe) { return s_with[foe].here && s_with[foe].p.wanted; }
int pe_enemy_partner_open(int foe) { return s_with[foe].here && s_with[foe].p.open; }
int pe_enemy_partner_facing(int foe) { return (s_with[foe].p.facing + 0x400) & 0xFFF; }

int pe_enemy_partner_struck(const Foe *f, int damage) {
    const PeRePlayApi *api = re_api();
    enum { SMALL_SPIDER = 0x26 };
    if (damage <= 0 || !HAS(api, battle_partner_hurt)) return 0;
    if (!api->battle_partner_hurt((uint8_t)f->slot, damage, f->kind == SMALL_SPIDER ? PE_RE_PARTNER_SPARED : PE_RE_PARTNER_PUSHED)) return 0;
    pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s lands move %d on the partner (%d of 200)", f->pack->name, f->move, damage);
    return 1;
}

int pe_enemy_partner_lost(void) {
    const PeRePlayApi *api = re_api();
    return HAS(api, battle_partner_lost) && api->battle_partner_lost();
}
