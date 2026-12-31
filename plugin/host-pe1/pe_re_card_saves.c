/* RE2's saves on PE's cards (the game's imported_saves service, pe_imported_saves.h): which card files
 * are RE-Play's saves, and what RE2's own save screen shows for them. A save is RE-Play's when its
 * companion file has an active RE-Play section (PE_RE_SAVE_KEY, pe_re_save.h). What used to live in the
 * game's card code (MemCard_ReadRe2Progress, Re2SaveInfo) is here. */
#include <stdio.h>
#include <string.h>
#include "pe_imported_saves.h"
#include "pe_mod_api.h"
#include "pe_re2_room_names.h"
#include "pe_re_beside.h"
#include "pe_re_card_saves.h"
#include "pe_re_save.h"

static const PeImportedSavesApi *saves(void) {
    const PeImportedSavesApi *a = pe_service_get(PE_IMPORTED_SAVES, PE_IMPORTED_SAVES_VERSION);
    return a && a->struct_size >= offsetof(PeImportedSavesApi, peek) + sizeof a->peek && a->peek ? a : NULL;
}

/* The card files with a section only an older RE-Play wrote (all of it up to v0.3.1, the points up to v0.7.0), by path: the game says where a
 * save is when it lists a card, not when it loads one. */
enum { OLD_SAVES = 30 };                          /* two cards of 15 */
static char s_old_path[OLD_SAVES][4096];
static int s_old_next;

static void remember_old(const char *path) {
    if (strlen(path) >= sizeof s_old_path[0]) return;
    for (int i = 0; i < OLD_SAVES; i++) if (!strcmp(s_old_path[i], path)) return;
    strcpy(s_old_path[s_old_next], path);
    s_old_next = (s_old_next + 1) % OLD_SAVES;
}

/* The save's section `key` as today's layout, and the version it was stored in: 1, else 0. */
static int read_section(const char *path, const unsigned char *block, const char *key, unsigned reader,
                        uint8_t out[PE_RE_SAVE_SIZE], unsigned *version) {
    const PeImportedSavesApi *a = saves();
    unsigned char stored[2048];
    unsigned size = 0;
    return a && a->peek(path, block, key, reader, version, stored, sizeof stored, &size) == 1 &&
           !pe_re_save_from_section(out, stored, size, *version);
}

int pe_re_card_recover(const unsigned char *block, uint8_t out[PE_RE_SAVE_SIZE]) {
    uint8_t bytes[PE_RE_SAVE_SIZE];
    unsigned version = 0;
    /* peek checks the file against the link in the save being loaded, so another save's never passes */
    for (int i = 0; block && i < OLD_SAVES; i++)
        if (s_old_path[i][0] && read_section(s_old_path[i], block, PE_RE_SAVE_KEY_OLD, PE_RE_SAVE_VERSION, bytes, &version)) {
            memcpy(out, bytes, sizeof bytes);
            return 1;
        }
    return 0;
}

int pe_re_card_recover_plus(const unsigned char *block, PeReBeside *beside) {
    const PeImportedSavesApi *a = saves();
    uint8_t plus[PE_RE_PLUS_SIZE];
    unsigned version = 0, size = 0;
    for (int i = 0; a && block && !beside->whole && i < OLD_SAVES; i++)
        if (s_old_path[i][0] && a->peek(s_old_path[i], block, PE_RE_PLUS_KEY, PE_RE_PLUS_READER, &version, plus, sizeof plus, &size) == 1 &&
            version == PE_RE_PLUS_VERSION && size == sizeof plus) {
            memcpy(beside->plus, plus, sizeof plus);
            return beside->whole = 1;
        }
    return 0;
}

/* Byte 1's bit 0 tells an active imported save from dormant Continue progress. */
static int describe(const char *path, const unsigned char *block, PeImportedSave *out) {
    uint8_t progress[PE_RE_SAVE_SIZE];
    unsigned version = 0;
    if (!read_section(path, block, PE_RE_SAVE_KEY, PE_RE_SAVE_READER, progress, &version)) {
        if (!read_section(path, block, PE_RE_SAVE_KEY_OLD, PE_RE_SAVE_VERSION, progress, &version)) return 0;
        remember_old(path);
    } else {
        uint8_t plus[PE_RE_PLUS_SIZE];
        unsigned v = 0, size = 0;
        if (saves()->peek(path, block, PE_RE_PLUS_KEY, PE_RE_PLUS_READER, &v, plus, sizeof plus, &size) == 1) remember_old(path);
    }
    if (progress[0] != 2 || !(progress[1] & 1)) return 0;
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
