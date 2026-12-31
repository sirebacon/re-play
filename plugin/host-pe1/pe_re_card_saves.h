#ifndef PE_RE_CARD_SAVES_H
#define PE_RE_CARD_SAVES_H
/* RE2's saves on PE's cards, through the game's imported_saves service (pe_re_card_saves.c). */
#include "pe_hooks.h"
#include "pe_imported_saves.h"
#include "pe_re_save.h"

#define RE_CARD_GAME "re2"
/* PeImportedSave.fields: what RE2's save screen shows for a file (MEM_CARD.C Card_mess_disp) */
enum { RE_CARD_PLAYER, RE_CARD_EASY, RE_CARD_KNOWN, RE_CARD_COUNT, RE_CARD_AREA, RE_CARD_SCENARIO_B };

int pe_re_card_saves_install(void);                       /* in init: 0, or -1 without the service */
const PeImportedSave *pe_re_card_save(unsigned port, int slot);   /* RE-Play's save in that slot, or NULL */
int pe_re_card_dialog(PeCardDialogView *view);            /* 1 and view while RE2's dialog is open */
void pe_re_card_set_art(int on);                          /* RE2's own screen in place of PE's boxes */
int pe_re_card_open_save(void);
int pe_re_card_open_load(void);
/* A card save written up to v0.3.1, whose section the game won't load: 1 and its progress in today's
 * layout. `block` is the card file being loaded. */
int pe_re_card_recover(const unsigned char *block, uint8_t out[PE_RE_SAVE_SIZE]);
/* The same for one written up to v0.7.0, whose bought points had a section of their own: 1, and `beside` whole. */
struct PeReBeside;
int pe_re_card_recover_plus(const unsigned char *block, struct PeReBeside *beside);
int pe_re_card_select(void);                              /* before PE_TITLE_LOAD_IMPORTED */
#endif
