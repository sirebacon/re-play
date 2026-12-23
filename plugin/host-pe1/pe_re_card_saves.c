/* RE2's saves on PE's cards (the game's imported_saves service, pe_imported_saves.h): which card files
 * are RE-Play's saves, and what RE2's own save screen shows for them. A save is RE-Play's when its
 * companion file has an active pe_re_play/progress section (pe_re_save.h). What used to live in the
 * game's card code (MemCard_ReadRe2Progress, Re2SaveInfo) is here. */
#include <stdio.h>
#include <string.h>
#include "pe_imported_saves.h"
#include "pe_mod_api.h"
#include "pe_re2_room_names.h"
#include "pe_re_card_saves.h"

static const PeImportedSavesApi *saves(void) {
    const PeImportedSavesApi *a = pe_service_get(PE_IMPORTED_SAVES, PE_IMPORTED_SAVES_VERSION);
    return a && a->struct_size >= offsetof(PeImportedSavesApi, peek) + sizeof a->peek && a->peek ? a : NULL;
}

/* RE-Play's progress header is shared by versions 1 to 4; byte 1 tells an active imported save from
 * dormant Continue progress. */
static int describe(const char *path, const unsigned char *block, PeImportedSave *out) {
    const PeImportedSavesApi *a = saves();
    unsigned char progress[2048];
    unsigned version = 0, size = 0;
    if (!a || a->peek(path, block, "pe_re_play/progress", 4, &version, progress, sizeof progress, &size) != 1) return 0;
    if (!((version == 1 && size == 1040) || (version == 2 && size == 1808) || (version == 3 && size == 1954) ||
          (version == 4 && size == 1958)) ||
        progress[0] != 2 || progress[1] != 1 || progress[2] > 1)
        return 0;
    out->fields[RE_CARD_PLAYER] = progress[2];
    out->fields[RE_CARD_EASY] = progress[304 + 32] >> 5 & 1;   /* STAT_EASY_MODE: Status_flg bit 5 */
    if (version >= 4) {   /* the save count, the typewriter's area, the scenario */
        out->fields[RE_CARD_KNOWN] = 1;
        out->fields[RE_CARD_COUNT] = progress[1954] | progress[1955] << 8;
        out->fields[RE_CARD_AREA] = progress[1956];
        out->fields[RE_CARD_SCENARIO_B] = progress[1957] & 1;
    }
    const char *name = pe_re2_room_name(progress[3], progress[4]);
    if (name) snprintf(out->location, sizeof out->location, "RE2 %s", name);
    else snprintf(out->location, sizeof out->location, "RE2 Room %X-%02X", (unsigned)progress[3] + 1, (unsigned)progress[4]);
    return 1;
}

static const PeImportedSaveProvider k_provider = {RE_CARD_GAME, describe};

int pe_re_card_saves_install(void) {
    const PeImportedSavesApi *a = saves();
    return a ? a->add_provider(&k_provider) : -1;
}

const PeImportedSave *pe_re_card_save(unsigned port, int slot) {
    const PeImportedSavesApi *a = saves();
    const char *game = NULL;
    const PeImportedSave *save = a ? a->slot(port, slot, &game) : NULL;
    return save && game && !strcmp(game, RE_CARD_GAME) ? save : NULL;
}

int pe_re_card_dialog(PeCardDialogView *view) {
    const PeImportedSavesApi *a = saves();
    return a && a->dialog(view);
}

void pe_re_card_set_art(int on) {
    const PeImportedSavesApi *a = saves();
    if (a) a->set_art(on);
}

static int open_dialog(int load) {
    const PeImportedSavesApi *a = saves();
    if (!a || a->select(RE_CARD_GAME)) return -1;
    if (load) a->open_load();
    else a->open_save();
    return 0;
}
int pe_re_card_open_save(void) { return open_dialog(0); }
int pe_re_card_open_load(void) { return open_dialog(1); }
int pe_re_card_select(void) {
    const PeImportedSavesApi *a = saves();
    return a ? a->select(RE_CARD_GAME) : -1;
}
