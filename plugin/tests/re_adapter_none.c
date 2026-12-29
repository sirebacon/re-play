/* The parts of the PE adapter that pe_re_play_mod.c installs and the headless host stands in for or does
 * without: none of the game's services is there, so each says so as it does in a game that lacks them. */
#include "pe_re_ammo_types.h"
#include "pe_re_card_saves.h"
#include "pe_re_menu_rows.h"
#include "pe_re_director.h"
#include "pe_re_enemy_rules.h"
#include "pe_re_field_audio.h"

void pe_re_ammo_types_install(void) {}
void pe_re_ammo_types_menu(const char *page) { (void)page; }
int pe_re_card_saves_install(void) { return -1; }
int *pe_re_menu_rows_shown(void) { static int shown; return &shown; }
int pe_re_director_install(void) { return -1; }
void pe_re_director_menu(const char *sub) { (void)sub; }
int pe_re_enemy_rules_install(void) { return -1; }
int pe_re_field_audio_install(void) { return -1; }
void pe_re_field_audio_shutdown(void) {}
