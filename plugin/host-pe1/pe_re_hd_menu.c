/* See pe_re_hd_menu.h. */
#include "pe_re_hd_menu.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

#include "pe_hd_host.h"
#include "pe_mod_api.h"
#include "pe_mod_menu.h"
#include "pe_re_hd.h"
#include "pe_re_hd_models.h"

#define HD_PAGE "HD pictures"

static int s_use = 1;
static int s_game;   /* 0 = All games, 1..N = pe_hd_host_game_id(s_game - 1) */
static int s_pack;

static const char *selected_game(void) {
    return s_game > 0 ? pe_hd_host_game_id(s_game - 1) : NULL;
}

static int selected_pack_index(void) {
    const char *g = selected_game();
    const int n = pe_hd_host_game_pack_count(g);
    if (n <= 0) return -1;
    if (s_pack >= n) s_pack = 0;
    return pe_hd_host_game_pack_index(g, s_pack);
}

static void refresh_all(void) {
    pe_re_hd_again();
    pe_re_hd_models_again();
}

static void switched(void) {
    if (s_use == pe_hd_host_on()) return;               /* called every frame, and once with the saved setting */
    pe_hd_host_set_on(s_use);
    refresh_all();
}
static void found(char *out, unsigned size) { pe_hd_host_text(out, size); }
static void showing(char *out, unsigned size) {
    char why[160] = "";
    if (!s_use) snprintf(out, size, "Off");
    else if (!pe_re_hd_why_not(why, sizeof why))
        snprintf(out, size, "No: %s (set F1 > Graphics > Internal Resolution >= 2x)", why);
    else snprintf(out, size, "%s", pe_re_hd_ready() ? "Yes" : "No HD picture for this view");
}
static void again(void) {
    pe_hd_host_open();
    if (s_game > pe_hd_host_game_count()) s_game = 0;
    s_pack = 0;
    refresh_all();
}

static unsigned game_count(void) { return (unsigned)(pe_hd_host_game_count() + 1); }
static const char *game_name(unsigned i) {
    if (i == 0) return "All games";
    const char *id = pe_hd_host_game_id((int)i - 1);
    return id ? id : "All games";
}
static int game_used(void) {
    const char *g = selected_game();
    return g ? pe_hd_host_game_enabled(g) : pe_hd_host_on();
}
static int game_use(int on) {
    const char *g = selected_game();
    if (g) pe_hd_host_set_game_enabled(g, on ? 1 : 0);
    else { s_use = on ? 1 : 0; pe_hd_host_set_on(s_use); }
    refresh_all();
    return 0;
}

static unsigned pack_count(void) {
    const int n = pe_hd_host_game_pack_count(selected_game());
    return n > 0 ? (unsigned)n : 1u;
}
static const char *pack_name(unsigned i) {
    static char label[192];
    const int idx = pe_hd_host_game_pack_index(selected_game(), (int)i);
    if (idx < 0) return "(none found)";
    pe_hd_host_pack_label(idx, label, sizeof label);
    return label;
}
static int pack_used(void) {
    const int idx = selected_pack_index();
    return idx >= 0 ? pe_hd_host_pack_enabled(idx) : 0;
}
static int pack_use(int on) {
    const int idx = selected_pack_index();
    const PeHdPackInfo *p = idx >= 0 ? pe_hd_pack_at(idx) : NULL;
    if (!p || !p->id[0]) return -1;
    pe_hd_host_set_pack_enabled(p->id, on ? 1 : 0);
    refresh_all();
    return 0;
}
static void pack_about(char *out, unsigned size) {
    pe_hd_host_pack_about(selected_pack_index(), out, size);
}

static void SDLCALL on_folder_picked(void *user, const char *const *filelist, int filter) {
    (void)user, (void)filter;
    if (!filelist || !filelist[0] || !filelist[0][0]) return;
    pe_hd_host_add_root(filelist[0]);
    if (s_game > pe_hd_host_game_count()) s_game = 0;
    s_pack = 0;
    refresh_all();
    pe_toast("HD pack folder added.");
}
static void add_folder(void) {
    SDL_ShowOpenFolderDialog(on_folder_picked, NULL, NULL, NULL, false);
}
static void clear_folders(void) {
    pe_hd_host_clear_roots();
    s_game = 0, s_pack = 0;
    refresh_all();
    pe_toast("Added HD pack folders cleared.");
}

void pe_re_hd_install(void) {
    pe_re_hd_start();
    pe_re_hd_models_start();
    if (pe_hd_host_open() && !pe_re_hd_can_draw())
        pe_mod_log("pe_re_play", "hd packs: this version of the game can't draw HD pictures for mods; the originals show");
}

void pe_re_hd_menu(void) {
    const int draws = pe_re_hd_can_draw();
    if (!draws && !pe_hd_pack_count() && !pe_hd_problem_count()) return;
    static const char *const k_off_on[] = {"Off", "On"};
    pe_menu_page(HD_PAGE, "HD versions of imported games' pictures, grouped by game with per-pack toggles.", 7);
    if (draws) {
        pe_menu_register_toggle(HD_PAGE, "Use HD pictures", "Off shows every game's own pictures.", &s_use, switched);
        pe_menu_register_info(HD_PAGE, "Showing now", "Whether the room you see is in HD, or why not.", showing);
    }
    pe_menu_register_info(HD_PAGE, "Found", draws ? "The HD packs in use." :
                          "The HD packs found. This version of Parasite Eve can't draw them yet, so the game's own pictures show.", found);
    pe_menu_register_dynamic_choice(HD_PAGE, "Game", "Filter HD packs by game (auto-discovered from installed packs).",
                                    &s_game, 65, game_count, game_name);
    pe_menu_register_live_choice(HD_PAGE, "HD for this game", "Off disables all HD packs for the selected game only.",
                                 k_off_on, 2, game_used, game_use);
    pe_menu_register_dynamic_choice(HD_PAGE, "Pack", "Choose an installed HD pack for the selected game.", &s_pack,
                                    PE_HD_PACKS_MAX, pack_count, pack_name);
    pe_menu_register_live_choice(HD_PAGE, "Use this pack", "Off disables only this HD pack and keeps the others.",
                                 k_off_on, 2, pack_used, pack_use);
    pe_menu_register_info(HD_PAGE, "About this pack", "Which game this pack is for, its file count, priority, or any problem.", pack_about);
    pe_menu_register_action(HD_PAGE, "Add HD pack folder", "Pick a folder containing HD packs or third-party HD mods for any game.", add_folder);
    pe_menu_register_action(HD_PAGE, "Clear added folders", "Forget folders added with Add HD pack folder (keeps hd-packs/).", clear_folders);
    pe_menu_register_action(HD_PAGE, "Look for HD packs again", "After adding or changing a pack.", again);
}
