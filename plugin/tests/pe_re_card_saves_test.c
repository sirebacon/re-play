/* RE-Play's saves on a card (host-pe1/pe_re_card_saves.c): which files RE2's load screen lists, what it
 * shows for them, and the progress of a save written up to v0.3.1. The card here is made up; its peek
 * keeps the game's rules (pe_extension_peek): the link in the save must be the file's, and a section
 * that asks for a newer reader than the caller's isn't given. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "pe_re_beside.h"
#include "pe_re_card_saves.h"
#include "pe_re_save.h"
#include "pe_re_save_fixtures.h"

typedef struct { const char *path, *key; unsigned link, version, min_reader, size; const uint8_t *bytes; } File;
static File s_file[5];
static int s_files;
static const PeImportedSaveProvider *s_provider;

static int peek(const char *path, const unsigned char *block, const char *key, unsigned reader, unsigned *version,
                void *out, unsigned capacity, unsigned *size) {
    for (int i = 0; i < s_files; i++) {
        const File *f = &s_file[i];
        if (strcmp(f->path, path)) continue;
        if (f->link != block[0]) return -1;
        if (strcmp(f->key, key)) {
            if (i + 1 < s_files && !strcmp(f[1].path, path)) continue;   /* the file's next section */
            return 0;
        }
        if (f->min_reader > reader || f->size > capacity) return -1;
        memcpy(out, f->bytes, f->size);
        *version = f->version, *size = f->size;
        return 1;
    }
    return -1;
}
static int add_provider(const PeImportedSaveProvider *p) { s_provider = p; return 0; }
static const PeImportedSavesApi s_api = {.struct_size = sizeof s_api, .add_provider = add_provider, .peek = peek};
const void *pe_service_get(const char *name, int version) {
    return !strcmp(name, PE_IMPORTED_SAVES) && version == PE_IMPORTED_SAVES_VERSION ? &s_api : NULL;
}

static void golden(unsigned version, uint8_t out[PE_RE_SAVE_SIZE]) {
    memset(out, 0, PE_RE_SAVE_SIZE);
    for (size_t i = 0; i < sizeof pe_re_save_fixtures / sizeof *pe_re_save_fixtures; i++) {
        const PeReSaveFixture *f = &pe_re_save_fixtures[i];
        if (f->version != version) continue;
        for (unsigned r = 0; r < f->nruns; r++) memcpy(out + f->runs[r].at, f->runs[r].bytes, f->runs[r].n);
        return;
    }
    assert(!"no such version");
}

int main(void) {
    static uint8_t now[PE_RE_SAVE_SIZE], v4[PE_RE_SAVE_SIZE], out[PE_RE_SAVE_SIZE];
    unsigned char block[8192] = {0};
    PeImportedSave save;
    golden(7, now), golden(4, v4);
    s_file[0] = (File){"card/new", PE_RE_SAVE_KEY, 1, 7, PE_RE_SAVE_READER, PE_RE_SAVE_SIZE, now};
    s_file[1] = (File){"card/v031", PE_RE_SAVE_KEY_OLD, 2, 7, 7, PE_RE_SAVE_SIZE, now};
    s_file[2] = (File){"card/v4", PE_RE_SAVE_KEY_OLD, 3, 4, 4, PE_RE_SAVE_SIZE_V4, v4};
    s_file[3] = (File){"card/other", "pe_bp/run", 4, 1, 1, 16, now};
    s_files = 4;
    assert(!pe_re_card_saves_install() && s_provider);

    /* Before the card has been listed there is nowhere to look. */
    block[0] = 2;
    assert(!pe_re_card_recover(block, out));

    /* The list: today's, v0.3.1's and an older one, not another mod's; the link must match. */
    for (int i = 0; i < 4; i++) {
        memset(&save, 0, sizeof save);
        block[0] = (unsigned char)s_file[i].link;
        assert(s_provider->describe(s_file[i].path, block, &save) == (i < 3));
        if (i == 3) continue;
        assert(save.fields[RE_CARD_PLAYER] == 1 && save.fields[RE_CARD_KNOWN] == 1 && save.fields[RE_CARD_SCENARIO_B] == 1);
        assert(!strncmp(save.location, "RE2 ", 4));
    }
    block[0] = 9;
    assert(!s_provider->describe("card/new", block, &save));

    /* Loading: the older saves give their progress in today's layout, whichever was listed last. */
    block[0] = 2;
    memset(out, 0, sizeof out);
    assert(pe_re_card_recover(block, out) && !memcmp(out, now, sizeof out));
    block[0] = 3;
    assert(pe_re_card_recover(block, out) && !memcmp(out, v4, sizeof out));
    /* The game itself loads today's; another mod's save, or none, gives nothing and leaves `out` alone. */
    memset(out, 0, sizeof out);
    for (int link = 0; link < 6; link++) {
        if (link == 2 || link == 3) continue;
        block[0] = (unsigned char)link;
        assert(!pe_re_card_recover(block, out) && !out[0]);
    }
    assert(!pe_re_card_recover(NULL, out));
    /* v0.7.0's bought points, from the section they had: once, and never over a whole one. */
    static uint8_t plus[PE_RE_PLUS_SIZE];
    static PeReBeside beside;
    memset(plus, 5, sizeof plus);
    s_file[3] = (File){"card/v070", PE_RE_SAVE_KEY, 5, 7, PE_RE_SAVE_READER, PE_RE_SAVE_SIZE, now};
    s_file[4] = (File){"card/v070", PE_RE_PLUS_KEY, 5, 1, 1, PE_RE_PLUS_SIZE, plus};
    s_files = 5, block[0] = 5;
    assert(!pe_re_card_recover_plus(block, &beside) && !beside.whole);      /* not listed yet */
    assert(s_provider->describe("card/v070", block, &save));
    block[0] = 1;
    assert(!pe_re_card_recover_plus(block, &beside) && !beside.whole);      /* another save */
    block[0] = 5;
    assert(pe_re_card_recover_plus(block, &beside) && beside.whole && !memcmp(beside.plus, plus, sizeof plus));
    memset(beside.plus, 1, sizeof beside.plus);
    assert(!pe_re_card_recover_plus(block, &beside) && beside.plus[0] == 1);
    s_files = 3;
    /* Dormant progress (Stop, then a save) isn't listed as an RE2 save. */
    now[1] &= (uint8_t)~1u;
    block[0] = 1;
    assert(!s_provider->describe("card/new", block, &save));
    printf("RE-Play's card saves: listed, described, and v0.3.1's recovered\n");
    return 0;
}
