#include <string.h>
#include "pe_re_play_runtime.h"
#include "pe_re_game_pack.h"
#include "pe_re_skin.h"
#include "pe_re_assist.h"
#include "pe_re_session.h"
#include "pe_re_story_files.h"
#include "pe_re_scan_notice.h"
#include "re_host.h"
#include "pe_re_hd_menu.h"
#include "pe_re_ammo_types.h"
#include "pe_re_card_saves.h"
#include "pe_re_field_audio.h"
#include "pe_re_enemy_rules.h"
#include "pe_re_director.h"
#include "pe_re_import.h"
#include "pe_re_menu_rows.h"
#include "pe_src_re2.h"

#include "pe_mod_api.h"
#include "pe_re_finesse.h"
#include "pe_mod_menu.h"
#include "pe_hooks.h"
#include "pe_shared_services.h"

extern const PeMod pe_mod_pe_src_re2;   /* src/pe_src_re2/pe_src_re2.c */

#define PAGE "Play imported games"
#define GAMEPLAY "Gameplay"
#define CONTROLS "Controls & UI"
#define PACKS "Your story packs"
#define EXTRAS "Extras & Cheats"

static const PeRePlayControls *s_ctl;

/* Dynamic scenario names from the currently selected game's PeReGamePack (zero hardcoded game names). */
static unsigned scenario_count(void) { return 2; }
static const char *scenario_name(unsigned i) {
    const char *id = s_ctl && s_ctl->game_count && s_ctl->game_count() > 0 && s_ctl->pick
                         ? s_ctl->game_name((unsigned)*s_ctl->pick)
                         : NULL;
    const PeReGamePack *pack = pe_re_game_pack(id);
    if (!pack) pack = pe_re_game_pack_first();
    return pe_re_player_name(pack, i);
}

/* Return 1 if `game` (e.g. "re2") is currently present in the imported games list. */
static int game_is_imported(const PeRePlayControls *ctl, const char *game) {
    if (!ctl || !ctl->game_count || !ctl->game_name || !game || !game[0]) return 0;
    const unsigned n = ctl->game_count();
    for (unsigned i = 0; i < n; i++) {
        const char *id = ctl->game_name(i);
        if (id && !strcmp(id, game)) return 1;
    }
    return 0;
}

/* Register any game-specific toggled/choice options declared by an imported PeReGamePack on its own F1 subpage. */
static void register_game_pack_menus(const PeRePlayControls *ctl) {
    static const char *const k_off_on[] = {"Off", "On"};
    static uint32_t s_registered;
    const int n = pe_re_game_pack_count();
    for (int i = 0; i < n && i < 32; i++) {
        if (s_registered & (1u << (unsigned)i)) continue;
        const PeReGamePack *pack = pe_re_game_pack_at(i);
        if (!pack || !pack->options || !pack->option_count || !game_is_imported(ctl, pack->game)) continue;
        const char *sub = pack->menu_title && pack->menu_title[0] ? pack->menu_title : pack->game;
        if (!sub || !sub[0]) continue;
        s_registered |= 1u << (unsigned)i;
        pe_menu_page(sub, "Game-specific options for this imported game.", 20 + i);
        for (unsigned k = 0; k < pack->option_count; k++) {
            const PeReGameOption *o = &pack->options[k];
            if (!o->label || !o->label[0]) continue;
            const char *desc = o->description ? o->description : "";
            if (o->kind == PE_RE_OPT_CHOICE && o->choices && o->choice_count > 0) {
                if (o->get && o->set) pe_menu_register_live_choice(sub, o->label, desc, o->choices, o->choice_count, o->get, o->set);
                else if (o->storage) pe_menu_register_choice(sub, o->label, desc, o->storage, o->choices, o->choice_count);
            } else {
                if (o->get && o->set) pe_menu_register_live_choice(sub, o->label, desc, k_off_on, 2, o->get, o->set);
                else if (o->storage) pe_menu_register_toggle(sub, o->label, desc, o->storage, NULL);
            }
        }
    }
}

static void open_title(void)
{
    pe_mod_panel_close();
    pe_re_play_controls()->open_title();
}

/* A scan finished: its games and any game-specific option subpages appear at once, without a restart. */
static int on_imported(void *event, void *user) {
    (void)event;
    const PeRePlayControls *ctl = (const PeRePlayControls *)user;
    ctl->refresh();
    register_game_pack_menus(ctl);
    pe_re_scan_notice_published();
    return 0;
}

static int on_field_frame(void *ctx, void *user) {
    (void)ctx, (void)user;
    if (pe_re_scan_notice_needed()) pe_re_scan_notice_frame(re_host()->field_free());
    return 0;
}

static int init(void)
{
    char store[1100];
    pe_re_ammo_types_install();
    if (pe_re_field_audio_install()) pe_mod_log("pe_re_play", "RE2's music and voices: refused by the game");
    if (pe_mod_path(store, sizeof store, "import/store") || pe_re_play_init(store)) return 1;
    /* Use the game's shared import library (pe.import) when available so add-ons and plugin share one registry. */
    const PeImportKit *imp = pe_service_get(PE_IMPORT_KIT, PE_IMPORT_KIT_VERSION);
    if (imp && imp->struct_size >= sizeof *imp) {
        pe_re_import_set_kit(imp);
        pe_mod_log("pe_re_play", "import: using the game's shared import library (%s)", PE_IMPORT_KIT);
    }
    /* Always register compiled-in RE2 readers into the plugin's local import library too, since
     * pe_re_stage / pe_re_ahead / pe_re_door call pe_imp_catalog_* directly. */
    if (pe_mod_pe_src_re2.init()) pe_mod_log("pe_re_play", "RE2's readers: some refused by the import library");
    if (pe_re_card_saves_install()) pe_mod_log("pe_re_play", "RE2's saves: the game has no imported_saves service; no RE2 save screen");
    if (pe_re_enemy_rules_install())
        pe_mod_log("pe_re_play", "RE2's enemies: the game has no enemy_control service; they fight by its own rules");
    const int battles = !pe_re_director_install();
    if (!battles) pe_mod_log("pe_re_play", "RE2's battles: the game has no enemy_battle service; the room's enemies start none");
    const PeRePlayControls *controls = pe_re_play_controls();
    s_ctl = controls;
    pe_hook_add(pe_event_id(PE_EVENT_IMPORT_PUBLISHED), on_imported, (void *)controls, PE_PRIORITY_NORMAL, "pe_re_play");
    pe_re_scan_notice_start();
    pe_hook_add(PE_HOOK_FRAME, on_field_frame, NULL, PE_PRIORITY_LATE, "pe_re_play");
    const ReHost *host = re_host();
    pe_re_story_files_host(host && RE_HOST_HAS(host, game) ? host->game->id : NULL);   /* its hero's words */
    pe_re_story_files_builtin(pe_re_story_builtin_packs, pe_re_story_builtin_count);
    pe_re_story_files_load();
    pe_re_hd_install();
    pe_menu_begin(PAGE);
    pe_menu_top_page(PAGE, "Walk the rooms of a game you imported, as Aya.", 63);
    /* Landing page: pick game & scenario and play in 2 clicks (zero scrolling). */
    pe_menu_register_dynamic_choice(0, "Game", "A game imported from your own disc (F1 > Import).", controls->pick,
                                    PE_RE_GAMES, controls->game_count, controls->game_name);
    pe_menu_register_dynamic_choice(0, "Scenario", "Which character or scenario to start in this game.", controls->player,
                                    2, scenario_count, scenario_name);
    pe_menu_register_action(0, "Title menu", "Choose a new scenario or continue the current save.", open_title);
    pe_menu_register_action(0, "Start", "Starts in the game's first room. Walk with the pad; Cross in a doorway goes through.", controls->start);
    pe_menu_register_action(0, "Continue", "Back where you left this save's imported game.", controls->resume);
    pe_menu_register_action(0, "Stop", "Back to the Parasite Eve room and camera; Continue picks it up again.", controls->stop);
    pe_menu_register_info(0, "Status", "Where you are, or the last thing said.", controls->text_status);
    pe_menu_register_info(0, "Discs", "Whether your discs were read by this version of RE-Play. After an update, scan them again.", pe_re_scan_notice_text);

    /* Gameplay & difficulty subpage */
    pe_menu_page(GAMEPLAY, "Combat balance, difficulty assist, melee weapon look, battles, and ammo.", 1);
    static const char *presets[8];
    const unsigned preset_count = controls->tuning_preset_count() < 8 ? controls->tuning_preset_count() : 8;
    for (unsigned i = 0; i < preset_count; i++) presets[i] = controls->tuning_preset_name(i);
    pe_menu_register_choice(GAMEPLAY, "Combat preset",
                            "Classic (vanilla life/EXP), Parasite Eve RPG (Lv 1-34 + Liberate + Headshots), or Survival Hard.",
                            controls->tuning_preset, presets, preset_count);
    static const char *assist[PE_RE_ASSIST_LEVELS];
    for (int i = 0; i < PE_RE_ASSIST_LEVELS; i++) assist[i] = pe_re_assist_name(i);
    pe_menu_register_choice(GAMEPLAY, "Assist",
                            "Help in any preset, changed whenever you like. Easier: weaker enemies, less damage, more ammo. Very easy: much more of each, for the story.",
                            controls->assist, assist, PE_RE_ASSIST_LEVELS);
    pe_menu_register_toggle(GAMEPLAY, "Game's melee weapon", "Show the imported game's melee weapon in Aya's hand when a script gives it to her. Off keeps her own weapon there.",
                            controls->melee_look, NULL);
    pe_menu_register_toggle(GAMEPLAY, "Finesse: aim glow", "When the one played has Finesse: she glows gold as her aim steadies, brighter once the aimed shot is ready, until she fires or moves.",
                            &pe_re_finesse_signs()->aim, NULL);
    pe_menu_register_toggle(GAMEPLAY, "Finesse: dodge flash", "When the one played has Finesse: she turns pale for the whole sidestep, and \"Dodged!\" shows when a blow misses because of it.",
                            &pe_re_finesse_signs()->dodge, NULL);
    pe_menu_register_toggle(GAMEPLAY, "Finesse: quiet steps mark", "When the one played has Finesse: a small mark of two steps in the top left corner while no enemy in the room has begun to notice her.",
                            &pe_re_finesse_signs()->quiet, NULL);
    if (battles) {
        pe_menu_page("Battles", "When the room's enemies start a battle, and how long they leave you be after you run.", 2);
        pe_re_director_menu("Battles");
    }
    pe_re_ammo_types_menu("Ammo");

    /* Controls & UI subpage */
    pe_menu_page(CONTROLS, "Movement, menu style, doors, prompts, map hints, and display comfort.", 3);
    pe_menu_register_toggle(CONTROLS, "Tank controls", "Walk as in the imported game: up walks the way Aya faces, down steps back, left and right turn her. Off walks by the screen.",
                            controls->tank, NULL);
    if (controls->quick_turn)
        pe_menu_register_toggle(CONTROLS, "Quick turn", "With Tank controls: back and the run button together turn Aya round on the spot, as in later fixed-camera games.",
                                controls->quick_turn, NULL);
    if (controls->steer_corners)
        pe_menu_register_toggle(CONTROLS, "Steer round corners", "With Tank controls off: when a corner or a door frame catches Aya, steer her round the edge instead of stopping her. Off walks straight into it, as the imported game does.",
                                controls->steer_corners, NULL);
    if (controls->smooth_turn)
        pe_menu_register_toggle(CONTROLS, "Smooth turning", "With Tank controls off: Aya turns toward the way you push over a few frames, so a camera cut or a sweep of the stick doesn't snap her round. Off faces her that way at once.",
                                controls->smooth_turn, NULL);
    pe_menu_register_choice(CONTROLS, "Menu style", "Game's own draws the menus in the imported game's look. Plain draws every game's menus as RE-Play's own simple panels, in clearer lettering.",
                            pe_re_menu_style(), pe_re_menu_style_names, PE_RE_MENU_STYLES);
    pe_menu_register_toggle(CONTROLS, "Catalog and Key Items", "Show Parasite Eve's Mod Catalog and Key Items in Aya's menu during an imported game. Off leaves them out: such a game uses neither.",
                            pe_re_menu_rows_shown(), NULL);
    pe_menu_register_toggle(CONTROLS, "Skip doors", "Go straight to the next room, without the door opening scene and its sounds.",
                            controls->door_skip, NULL);
    pe_menu_register_toggle(CONTROLS, "Button prompts", "Show what Cross does where you stand: a door, an item, something to look at.",
                            controls->prompts, NULL);
    if (controls->examine_near)
        pe_menu_register_toggle(CONTROLS, "Examine nearby", "When Cross finds nothing straight ahead, look a little to each side and turn Aya to what is there. Off checks straight ahead only, as the imported game does.",
                                controls->examine_near, NULL);
    pe_menu_register_toggle(CONTROLS, "Ask before taking", "Ask before an item is picked up. Off takes it at once.",
                            controls->confirm_pickups, NULL);
    pe_menu_register_toggle(CONTROLS, "Items left", "Say when the room still has an item to pick up, and show rooms with items left in orange on the map.",
                            controls->items_left, NULL);
    pe_menu_register_toggle(CONTROLS, "Keys on the map", "Once a locked door has told you which key it needs, name that key beside the door on the map.",
                            controls->map_keys, NULL);
    pe_menu_register_toggle(CONTROLS, "Foreground", "Let the room's foreground cover Aya.", controls->masks, NULL);
    pe_menu_register_int(CONTROLS, "Aya's size", "Percent of the imported game's character height (100: same height).", controls->size, 50, 200, 5);

    /* HD packs & Story packs subpages */
    pe_re_hd_menu();
    static const char *const k_off_on[] = {"Off", "On"};
    pe_menu_page(PACKS, "Choose which story packs to use, check them for mistakes, and list what a pack can change.", 8);
    pe_menu_register_toggle(PACKS, "Story packs", "Use the packs in the re_story folder: other people, messages and voices in an imported game. Off plays it as it was.",
                            controls->story, NULL);
    pe_menu_register_info(PACKS, "Found", "What is in the re_story folder.", pe_re_story_files_text);
    pe_menu_register_dynamic_choice(PACKS, "Pack", "The pack the rows below are about. When two change the same thing, the later one here wins.",
                                    pe_re_story_files_chosen(), 256, pe_re_story_files_count, pe_re_story_files_name);
    pe_menu_register_live_choice(PACKS, "Use this pack", "Off leaves this one out and keeps the others. New looks show at once, new words from the next line.",
                                 k_off_on, 2, pe_re_story_files_used, pe_re_story_files_use);
    pe_menu_register_info(PACKS, "About it", "How much this pack changes, its mistakes, and who made it.", pe_re_story_files_about);
    pe_menu_register_info(PACKS, "First mistake", "The file and line. A mistake leaves the original there; the rest of the pack still works.", pe_re_story_files_mistake);
    pe_menu_register_action(PACKS, "Check the packs", "Reads them again and tries every change against your imported games. All mistakes are listed in re_story/check.txt.",
                            pe_re_story_files_check);
    pe_menu_register_action(PACKS, "Read story packs again", "After changing a pack's files. New looks show at once, new words from the next line.", pe_re_story_files_load);
    pe_menu_register_action(PACKS, "Write the lists of names", "Everything a pack can change, room by room, and every look it can use, in re_story.",
                            pe_re_story_files_names);
    pe_menu_register_action(PACKS, "Open the packs folder", "Opens re_story. A pack is a folder inside it.", pe_re_story_files_open);

    /* Per-game custom option subpages (auto-registered only for imported PeReGamePacks that declare options) */
    register_game_pack_menus(controls);

    /* Extras & Cheats subpage */
    pe_menu_page(EXTRAS, "Optional cheats and bonus modes.", 30);
    pe_menu_register_toggle(EXTRAS, "All weapons", "Cheat: a new game starts with every weapon Aya can use from it. What her bag can't hold waits in the item box.",
                            controls->all_weapons, NULL);

    /* Developer & Testing subpage */
    pe_menu_page("Testing", "Developer warps, diagnostics, and bug reports.", 40);
    pe_menu_register_action("Testing", "Write a bug report", "Saves a folder with a screenshot, where you are and what the room's scripts are doing, for the developers.", controls->bug_report);
    pe_menu_register_action("Testing", "Refresh the list", "Looks for games imported since the game started.", controls->refresh);
    pe_menu_register_info("Testing", "Pocket", "What you've picked up in this game.", controls->text_pocket);
    pe_menu_register_info("Testing", "Scripts", "What this room's own scripts ran when you came in.", controls->text_scripts);
    pe_menu_register_info("Testing", "Enemies", "Live enemy placements reported to the encounter mod.", controls->text_enemies);
    pe_menu_register_action("Testing", "Load the next rounds",
                            "The launcher in hand loads its next kind of rounds that has any (explosive, flame, acid).",
                            controls->next_round);
    pe_menu_register_toggle("Testing", "Placement markers", "Mark enemy positions using the room camera.", controls->placement_markers, NULL);
    pe_menu_register_toggle("Testing", "Placement meshes", "Draw imported enemy meshes at their placements.", controls->placement_meshes, NULL);
    pe_menu_register_toggle("Testing", "Placement idle animation", "Animate supported placement meshes in place.", controls->placement_idle, NULL);
    pe_menu_register_action("Testing", "Go to the next door", "Puts Aya in the room's doorways, one after another.", controls->to_door);
    pe_menu_register_action("Testing", "Go to the next pickup", "Puts Aya on the room's items, one after another.", controls->to_pickup);
    pe_menu_register_action("Testing", "Go to the next ramp", "Puts Aya at the foot of the room's slopes and stairs, one after another.", controls->to_ramp);
    pe_menu_register_action("Testing", "Go to a climbable ledge", "Puts Aya in front of a one-level ledge in this room.", controls->to_ledge);
    pe_menu_register_action("Testing", "Go to the next message", "Puts Aya where the room's messages are read, one after another.", controls->to_message);
    pe_menu_register_action("Testing", "Go to the next place to use an item", "Puts Aya facing where the room takes an item (a jewel in a statue), one after another.", controls->to_item_spot);
    pe_menu_register_action("Testing", "Give the item used there", "Puts the item that place takes in the pocket.", controls->give_use_here);
    pe_menu_register_action("Testing", "Go to the next typewriter", "Puts Aya at the room's typewriter: press Cross.", controls->to_typewriter);
    pe_menu_register_action("Testing", "Give an Ink Ribbon", "One Ink Ribbon into the pocket, for a typewriter.", controls->give_ribbon);
    pe_menu_register_action("Testing", "Give all weapons", "Every weapon of this game's Aya doesn't have yet: in her bag, then in the item box.", controls->give_weapons);
    pe_menu_register_action("Testing", "Go to the next item box", "Puts Aya at the room's item box: press Cross.", controls->to_item_box);
    pe_menu_register_action("Testing", "Go to the next event zone", "Puts Aya where the room's events start (examined: press Cross), one after another.", controls->to_event);
    pe_menu_register_int("Testing", "Stage", "The room to jump to: its stage.", controls->jump_stage, 1, 7, 1);
    pe_menu_register_int("Testing", "Room", "The room to jump to: its number in the stage (1-05 is 5).", controls->jump_room, 0, 63, 1);
    pe_menu_register_action("Testing", "Go to that room", "Jumps there, keeping what's been picked up: camera 0, or a doorway where camera 0 shows no floor.", controls->to_room);
    pe_menu_register_int("Testing", "Door", "A door of this room by its number (0 first), for Go to that door.", controls->door_pick, 0, 31, 1);
    pe_menu_register_action("Testing", "Go to that door", "Puts Aya in that doorway (or the next one the scripts set up).", controls->to_that_door);
    pe_menu_register_info("Testing", "Scene control", "Who controls Aya while a room script plays.", controls->text_scene);
    pe_menu_register_int("Testing", "Enemy slot", "Choose a slot for movement details. -1 shows the room summary.",
                         controls->enemy_debug_slot, -1, 15, 1);
    pe_menu_register_info("Testing", "Enemy movement", "Enemy position, script routine and movement status in this room.", controls->text_enemy_movement);
    return 0;
}

static void shutdown(void)
{
    pe_re_play_shutdown();
    pe_re_field_audio_shutdown();
}

const PeMod pe_mod_pe_re_play = {"pe_re_play", PAGE, "0.1", NULL, init, shutdown};
