/* See pe_re_hd_menu.h. */
#include "pe_re_hd_menu.h"

#include <stdio.h>

#include "pe_hd_host.h"
#include "pe_mod_api.h"
#include "pe_mod_menu.h"
#include "pe_re_hd.h"
#include "pe_re_hd_models.h"

#define HD_PAGE "HD pictures"

static int s_use = 1;

static void switched(void) {
    if (s_use == pe_hd_host_on()) return;               /* called every frame, and once with the saved setting */
    pe_hd_host_set_on(s_use);
    pe_re_hd_again();
    pe_re_hd_models_again();
}
static void found(char *out, unsigned size) { pe_hd_host_text(out, size); }
static void showing(char *out, unsigned size) {
    char why[160] = "";
    if (!s_use) snprintf(out, size, "Off");
    else if (!pe_re_hd_why_not(why, sizeof why)) snprintf(out, size, "No: %s", why);
    else snprintf(out, size, "%s", pe_re_hd_ready() ? "Yes" : "No HD picture for this view");
}
static void again(void) {
    pe_hd_host_open();
    pe_re_hd_again();
    pe_re_hd_models_again();
}

void pe_re_hd_install(void) {
    pe_re_hd_start();
    pe_re_hd_models_start();
    if (pe_hd_host_open() && !pe_re_hd_can_draw())
        pe_mod_log("pe_re_play", "hd packs: this version of the game can't draw HD pictures for mods; the originals show");
}

void pe_re_hd_menu(void) {
    if (!pe_hd_pack_count() && !pe_hd_problem_count()) return;
    const int draws = pe_re_hd_can_draw();
    pe_menu_page(HD_PAGE, "HD versions of an imported game's pictures, from packs in the hd-packs folder.", 7);
    if (draws) {
        pe_menu_register_toggle(HD_PAGE, "Use HD pictures", "Off shows the game's own pictures.", &s_use, switched);
        pe_menu_register_info(HD_PAGE, "Showing now", "Whether the room you see is in HD, or why not.", showing);
    }
    pe_menu_register_info(HD_PAGE, "Found", draws ? "The HD packs in use." :
                          "The HD packs found. This version of Parasite Eve can't draw them yet, so the game's own pictures show.", found);
    pe_menu_register_action(HD_PAGE, "Look for HD packs again", "After adding or changing a pack.", again);
}
