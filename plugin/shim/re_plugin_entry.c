/* RE-Play as a native plugin (the game's mods/host/pe_plugin.h): its entry, and the kit's tables that
 * kit_names.h reads the game's names from. */
#include <stddef.h>
#include <string.h>
#include "pe_plugin.h"
#include "kit_names.h"
#include "re_plugin.h"

const PeHostApi *re_pe_host;
const Pe1FieldKit *pe1_field;
const Pe1RenderKit *pe1_render;
const Pe1UiKit *pe1_ui;
const Pe1InventoryKit *pe1_inventory;
const Pe1BattleKit *pe1_battle;
const Pe1StatsKit *pe1_stats;
const PeDrawKit *re_draw;
const PeGameKit *re_game;
const PeModelKit *re_model;
const PeExtensionKit *re_extension;
const PeMenuKit *re_menu;

/* The carried record a table 8 text lookup names now (the PE1 kit's named_record, Text_LookupItemRecord),
 * for pe_re_weapons.c. A game whose kit came before it names none: its struct_size says so, and nothing
 * past the table's end is read. */
#ifdef PE1_INVENTORY_KIT_NAMED_RECORD
typedef Pe1InventoryKit NamedRecordKit;
#else
typedef struct { Pe1InventoryKit kit; const void *(*named_record)(void); } NamedRecordKit;   /* as it was appended */
_Static_assert(offsetof(NamedRecordKit, named_record) == sizeof(Pe1InventoryKit), "named_record sits right after the old table");
#endif
const void *pe_re_named_record(void) {
    const NamedRecordKit *k = (const NamedRecordKit *)(const void *)pe1_inventory;
    if (!k || pe1_inventory->struct_size < offsetof(NamedRecordKit, named_record) + sizeof k->named_record) return NULL;
    return k->named_record ? k->named_record() : NULL;
}

extern const PeMod pe_mod_pe_re_play;   /* host-pe1/pe_re_play_mod.c */
int re_sdl_bind(void);                   /* re_sdl.c */

#define TABLE(var, name, version) (var = re_pe_host->service_get(name, version)) && var->struct_size >= sizeof *var
/* pe.draw up to its colours: the caption after them is optional (re_plugin_host.c). */
#define DRAW_NEEDED offsetof(PeDrawKit, gpu_show_caption)
static int kits(void) {
    return TABLE(pe1_field, PE1_FIELD_KIT, PE1_KIT_VERSION) && TABLE(pe1_render, PE1_RENDER_KIT, PE1_KIT_VERSION) &&
           TABLE(pe1_ui, PE1_UI_KIT, PE1_KIT_VERSION) && TABLE(pe1_inventory, PE1_INVENTORY_KIT, PE1_KIT_VERSION) &&
           TABLE(pe1_battle, PE1_BATTLE_KIT, PE1_KIT_VERSION) && TABLE(pe1_stats, PE1_STATS_KIT, PE1_KIT_VERSION) &&
           (re_draw = re_pe_host->service_get(PE_DRAW_KIT, PE_HOST_KIT_VERSION)) && re_draw->struct_size >= DRAW_NEEDED && TABLE(re_game, PE_GAME_KIT, PE_HOST_KIT_VERSION) &&
           TABLE(re_model, PE_MODEL_KIT, PE_HOST_KIT_VERSION) && TABLE(re_extension, PE_EXTENSION_KIT, PE_HOST_KIT_VERSION) &&
           TABLE(re_menu, PE_MENU_KIT, PE_HOST_KIT_VERSION);
}

/* The kit is fetched as the mod starts (the game publishes it before any mod's init). */
static int init(void) {
    if (!kits() || !re_sdl_bind()) {
        re_pe_host->mod_log(pe_mod_pe_re_play.id, "the game's kit services are missing or too old: not started");
        return 1;
    }
    return pe_mod_pe_re_play.init();
}

static PeMod s_mod;
static const PePluginService k_needs[] = {
    {PE1_FIELD_KIT, PE1_KIT_VERSION}, {PE_DRAW_KIT, PE_HOST_KIT_VERSION}, {NULL, 0},
};
static const PePlugin k_plugin = {sizeof k_plugin, PE_HOST_API_VERSION, &s_mod, k_needs};

PE_PLUGIN_EXPORT const PePlugin *pe_plugin_entry(const PeHostApi *host) {
    if (!host || host->version != PE_HOST_API_VERSION || host->struct_size < sizeof *host) return NULL;
    re_pe_host = host;
    s_mod = pe_mod_pe_re_play;
    s_mod.init = init;
    return &k_plugin;
}
