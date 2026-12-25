#include "pe_re_play_runtime.h"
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
#include "pe_src_re2.h"

#include "pe_mod_api.h"
#include "pe_mod_menu.h"
#include "pe_hooks.h"
#include "pe_shared_services.h"

extern const PeMod pe_mod_pe_src_re2;   /* src/pe_src_re2/pe_src_re2.c */

#define PAGE "Play imported games"
#define PACKS "Your story packs"

static void open_title(void)
{
    pe_mod_panel_close();
    pe_re_play_controls()->open_title();
}

/* A scan finished: its games are listed at once, without a restart. */
static int on_imported(void *event, void *user) {
    (void)event;
    ((const PeRePlayControls *)user)->refresh();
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
    } else {
        /* fallback on older hosts without pe.import: register compiled-in readers into the local copy */
        if (pe_mod_pe_src_re2.init()) pe_mod_log("pe_re_play", "RE2's readers: some refused by the import library");
    }
    if (pe_re_card_saves_install()) pe_mod_log("pe_re_play", "RE2's saves: the game has no imported_saves service; no RE2 save screen");
    if (pe_re_enemy_rules_install())
        pe_mod_log("pe_re_play", "RE2's enemies: the game has no enemy_control service; they fight by its own rules");
    const int battles = !pe_re_director_install();
    if (!battles) pe_mod_log("pe_re_play", "RE2's battles: the game has no enemy_battle service; the room's enemies start none");
    const PeRePlayControls *controls = pe_re_play_controls();
    pe_hook_add(pe_event_id(PE_EVENT_IMPORT_PUBLISHED), on_imported, (void *)controls, PE_PRIORITY_NORMAL, "pe_re_play");
    pe_re_scan_notice_start();
    pe_hook_add(PE_HOOK_FRAME, on_field_frame, NULL, PE_PRIORITY_LATE, "pe_re_play");
    pe_re_story_files_load();
    pe_re_hd_install();
    pe_menu_begin(PAGE);
    pe_menu_top_page(PAGE, "Walk the rooms of a game you imported, as Aya.", 63);
    pe_menu_register_dynamic_choice(0, "Game", "A game imported from your own disc (F1 > Import).", controls->pick,
                                    PE_RE_GAMES, controls->game_count, controls->game_name);
    pe_menu_register_int(0, "Scenario", "RE2: 0 Leon, 1 Claire.", controls->player, 0, 1, 1);
    /* a plain choice: the game saves and restores one, never a dynamic one (it went back to Classic) */
    static const char *presets[8];
    const unsigned preset_count = controls->tuning_preset_count() < 8 ? controls->tuning_preset_count() : 8;
    for (unsigned i = 0; i < preset_count; i++) presets[i] = controls->tuning_preset_name(i);
    pe_menu_register_choice(0, "Combat preset",
                                    "Classic RE2 (vanilla life/EXP), Parasite Eve RPG (Lv 1-34 + Liberate + Headshots), or Survival Hard.",
                                    controls->tuning_preset, presets, preset_count);
    static const char *assist[PE_RE_ASSIST_LEVELS];
    for (int i = 0; i < PE_RE_ASSIST_LEVELS; i++) assist[i] = pe_re_assist_name(i);
    pe_menu_register_choice(0, "Assist",
                            "Help in any preset, changed whenever you like. Easier: weaker enemies, less damage, more ammo. Very easy: much more of each, for the story.",
                            controls->assist, assist, PE_RE_ASSIST_LEVELS);
    pe_menu_register_choice(0, "Menu style", "Game's own draws the menus in the imported game's look. Plain draws every game's menus as RE-Play's own simple panels, in clearer lettering.",
                            pe_re_menu_style(), pe_re_menu_style_names, PE_RE_MENU_STYLES);
    pe_menu_register_toggle(0, "Foreground", "Let the room's foreground cover Aya.", controls->masks, NULL);
    pe_menu_register_toggle(0, "RE2's knife", "Show RE2's knife in Aya's hand when a script gives it to her. Off keeps her own weapon there.",
                            controls->melee_look, NULL);
    pe_menu_register_toggle(0, "Skip doors", "Go straight to the next room, without the door opening scene and its sounds.",
                            controls->door_skip, NULL);
    pe_menu_register_toggle(0, "Tank controls", "Walk as in the imported game: up walks the way Aya faces, down steps back, left and right turn her. Off walks by the screen.",
                            controls->tank, NULL);
    pe_menu_register_toggle(0, "Items left", "Say when the room still has an item to pick up, and show rooms with items left in orange on the map.",
                            controls->items_left, NULL);
    pe_menu_register_toggle(0, "Story packs", "Use the packs in the re_story folder: other people, messages and voices in an imported game. Off plays it as it was.",
                            controls->story, NULL);
    if (battles) {
        pe_menu_page("Battles", "When the room's enemies start a battle, and how long they leave you be after you run.", 4);
        pe_re_director_menu("Battles");
    }
    pe_re_ammo_types_menu("Ammo");
    pe_re_hd_menu();
    static const char *const k_off_on[] = {"Off", "On"};
    pe_menu_page(PACKS, "Choose which story packs to use, check them for mistakes, and list what a pack can change.", 5);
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
    pe_menu_register_action(PACKS, "Write the lists of names", "Everything a pack can change, room by room, and every look it can use: names_re2.txt and the others, in re_story.",
                            pe_re_story_files_names);
    pe_menu_register_action(PACKS, "Open the packs folder", "Opens re_story. A pack is a folder inside it.", pe_re_story_files_open);
    pe_menu_register_toggle(0, "Keys on the map", "Once a locked door has told you which key it needs, name that key beside the door on the map.",
                            controls->map_keys, NULL);
    pe_menu_register_toggle(0, "Ask before taking", "Ask \"Take the Green Herb?\" before an item is picked up. Off takes it at once.",
                            controls->confirm_pickups, NULL);
    pe_menu_register_toggle(0, "Button prompts", "Show what Cross does where you stand: a door, an item, something to look at.",
                            controls->prompts, NULL);
    pe_menu_register_toggle(0, "All weapons", "Cheat: a new game starts with every weapon Aya can use from it. What her bag can't hold waits in the item box.",
                            controls->all_weapons, NULL);
    pe_menu_register_int(0, "Aya's size", "Percent of an RE person's height (100: as tall as Leon).", controls->size, 50, 200, 5);
    pe_menu_register_action(0, "Title menu", "Choose a new scenario or continue the current save.", open_title);
    pe_menu_register_action(0, "Start", "Starts in the game's first room. Walk with the pad; Cross in a doorway goes through.", controls->start);
    pe_menu_register_action(0, "Continue", "Back where you left this save's imported game.", controls->resume);
    pe_menu_register_action(0, "Stop", "Back to the Parasite Eve room and camera; Continue picks it up again.", controls->stop);
    pe_menu_register_action(0, "Write a bug report", "Saves a folder with a screenshot, where you are and what the room's scripts are doing, for the developers.", controls->bug_report);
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
    pe_menu_register_action(0, "Refresh the list", "Looks for games imported since the game started.", controls->refresh);
    pe_menu_register_info("Testing", "Scene control", "Who controls Aya while a room script plays.", controls->text_scene);
    pe_menu_register_info(0, "Discs", "Whether your discs were read by this version of RE-Play. After an update, scan them again.", pe_re_scan_notice_text);
    pe_menu_register_info(0, "Status", "Where you are, or the last thing said.", controls->text_status);
    pe_menu_register_info(0, "Pocket", "What you've picked up in this game.", controls->text_pocket);
    pe_menu_register_info(0, "Scripts", "What this room's own scripts ran when you came in.", controls->text_scripts);
    pe_menu_register_info(0, "Enemies", "Live enemy placements reported to the encounter mod.", controls->text_enemies);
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
