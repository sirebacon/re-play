/* See pe_re_death_pe1.h. */
#include "pe_re_death_pe1.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#include "pe_re_diedemo.h"
#include "pe_re_stage.h"
#include "pe_mod_host.h"
#include "pe_services.h"

enum { NONE, ON, REFUSED, OVER };
#define TITLE_SCENE ((int)0xA9400048)          /* the title, as Boot_Shutdown names it */
#define ENTRIES 0x1000
static struct {
    int phase, of_foe, part;
    char picture[128];
    PeReDieStep step;
} s_scene;

static const PeRePlayApi *death_api(void) {
    const PeRePlayApi *api = pe_service_get(RE_PLAY_SERVICE, RE_PLAY_SERVICE_VERSION);
    return api && api->struct_size >= offsetof(PeRePlayApi, battle_death_hides) + sizeof api->battle_death_hides &&
           api->battle_death && api->battle_death_step && api->battle_death_hides ? api : NULL;
}

int pe_re_death_on(void) { return s_scene.phase == ON || s_scene.phase == OVER; }
int pe_re_death_stands(void) { return s_scene.phase == ON && s_scene.step.stands; }

int pe_re_death_hides(int slot, double dist) {
    const PeRePlayApi *api = pe_re_death_on() && s_scene.step.scene ? death_api() : NULL;
    return api && slot >= 0 && slot < 256 && api->battle_death_hides((uint8_t)slot, dist);
}

void pe_re_death_reset(void) {
    if (pe_re_death_on()) pe_re_stage_death_end(0);
    memset(&s_scene, 0, sizeof s_scene);
}

static void to_int(const double from[3], int32_t to[3]) {
    for (int i = 0; i < 3; i++) to[i] = (int32_t)lround(from[i]);
}

static void see(const PeReDeathIn *in, PeReDieWorld *w) {
    const FieldActor *aya = g_PlayerEntity;
    const double feet[3] = {aya->pos_x / 65536.0, aya->pos_y / 65536.0, aya->pos_z / 65536.0};
    double at[3], host[3];
    memset(w, 0, sizeof *w);
    if (!pe_re_stage_battle_aya_part(0, at) && pe_re_stage_battle_place(feet, at)) return;
    to_int(at, w->root);
    if (!s_scene.of_foe) {
        if (pe_re_stage_battle_aya_part((unsigned)s_scene.part, at)) to_int(at, w->target);
        else memcpy(w->target, w->root, sizeof w->target);
    } else if (in->foe >= 0 && !pe_re_stage_battle_place(in->part(in->foe, s_scene.part, host) ? in->foe_at : host, at)) {
        to_int(at, w->target);
    } else {
        memcpy(w->target, w->root, sizeof w->target);
    }
    /* The game counts a turn from +x towards -z. Hers is 0 at -z, 1024 at -x; a foe's 0 at +z, 1024 at +x. */
    w->facing = (aya->rot_y + 0x400) & 0xFFF;
    /* Cdir_ck: within a quarter turn of the killer's */
    w->same_way = in->foe < 0 || ((((in->foe_facing - 0x400) - w->facing) + 0x400) & 0xFFF) < 0x800;
    pe_re_stage_room_light(&w->room);
    /* the room's other enemies it leaves out */
    uint32_t hidden = 0;
    for (int i = 0; i < in->room_count; i++) {
        const PeReEnemyPlacement *e = &in->room[i];
        if (e->slot < 32 && pe_re_death_hides(e->slot, hypot(e->x - w->root[0], e->z - w->root[2]))) hidden |= 1u << e->slot;
    }
    pe_re_stage_death_hide(hidden);
}

int pe_re_death_step(const PeReDeathIn *in) {
    const PeRePlayApi *api = death_api();
    if (s_scene.phase == OVER) return 1;
    if (!api || !g_PlayerEntity || s_scene.phase == REFUSED || !pe_re_stage_backdrop_shown()) return 0;
    if (s_scene.phase == NONE) {
        if (api->battle_death(in->state, &s_scene.of_foe, &s_scene.part, s_scene.picture, sizeof s_scene.picture)) {
            s_scene.phase = REFUSED;
            return 0;
        }
        s_scene.phase = ON;
    }
    PeReDieWorld world;
    see(in, &world);
    const int r = api->battle_death_step(&world, &s_scene.step);
    if (r < 0) {
        pe_re_stage_death_end(1);
        s_scene.phase = REFUSED;
        return 0;
    }
    pe_re_stage_death_scene(&s_scene.step, s_scene.picture);
    if (!r) return 1;
    s_scene.phase = OVER;
    pe_mod_log(NULL, "re play: the death scene is over, to the title");
    /* As the last step of PE's own Game Over: the battle is off, and to the title. The script command for a new scene
     * ends the running game (Boot_Shutdown) when it is given the title's. */
    int title = TITLE_SCENE, *args[] = {&title};
    g_BattleModeState = -1;
    Script_EncodeBarcode(args);
    return 1;
}

/* PE draws the battle's bars, panels and numbers between these two: with the scene on, they are taken out of the lists */
static struct { int on, slot; uintptr_t head[ENTRIES]; } s_bars;
void pe_re_death_bars_begin(void) {
    s_bars.on = pe_re_death_on();
    if (!s_bars.on) return;
    s_bars.slot = g_ActiveDrawSlot;
    for (int i = 0; i < ENTRIES; i++) s_bars.head[i] = D_800B0E38.ordering[s_bars.slot][i].address;
}
void pe_re_death_bars_end(void) {
    if (!s_bars.on || s_bars.slot != g_ActiveDrawSlot) return;
    for (int i = 0; i < ENTRIES; i++) D_800B0E38.ordering[s_bars.slot][i].address = s_bars.head[i];
    s_bars.on = 0;
}
