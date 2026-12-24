/* PE's key item pocket set aside while a game whose keys sit in the bag is played (host-pe1/pe_re_key_pocket.c),
 * against a made-up key_pocket service: held while such a game plays, given back on every way out, harmless when
 * the game's kit has no such service or an older one. */
#include <assert.h>
#include <stdarg.h>
#include <stddef.h>
#include <string.h>

#include "key_pocket_api.h"
#include "pe_re_game_pack.h"
#include "pe_re_key_pocket.h"

static int s_kit = 1, s_aside, s_calls, s_fail, s_logs;
static size_t s_size = sizeof(PeKeyPocketApi);
static char s_owner[32];

static int set_aside(const char *owner, int on) {
    s_calls++;
    assert(owner && *owner);
    if (s_fail) return -1;
    strncpy(s_owner, owner, sizeof s_owner - 1);
    s_aside = on;
    return 0;
}
static int aside(void) { return s_aside; }
static PeKeyPocketApi s_api = {sizeof s_api, set_aside, aside};

const void *pe_service_get(const char *name, int version) {
    s_api.struct_size = s_size;
    return s_kit && !strcmp(name, PE_KEY_POCKET_SERVICE) && version == PE_KEY_POCKET_SERVICE_VERSION ? &s_api : NULL;
}
void pe_mod_log(const char *mod, const char *fmt, ...) { (void)mod, (void)fmt, s_logs++; }

int main(void) {
    PeReGamePack bag = {0}, page = {0};
    bag.keys_in_bag = 1;

    /* A game with its own key page leaves PE's pocket alone, and so does no game at all. */
    pe_re_key_pocket_play(&page);
    pe_re_key_pocket_play(NULL);
    assert(!s_calls && !pe_re_key_pocket_held());

    /* Keys in the bag: set aside once, not again every frame. */
    pe_re_key_pocket_play(&bag);
    pe_re_key_pocket_play(&bag);
    assert(s_aside && s_calls == 1 && pe_re_key_pocket_held() && s_owner[0] && s_logs == 1);

    /* Leaving gives it back once; leaving again (another end path) asks nothing. */
    pe_re_key_pocket_leave();
    pe_re_key_pocket_leave();
    assert(!s_aside && s_calls == 2 && !pe_re_key_pocket_held());

    /* A game with a key page after one without: the pocket comes back. */
    pe_re_key_pocket_play(&bag);
    pe_re_key_pocket_play(&page);
    assert(!s_aside && s_calls == 4 && !pe_re_key_pocket_held());

    /* The service says no (its owner list is full): not counted as held, asked again the next frame. */
    s_fail = 1;
    pe_re_key_pocket_play(&bag);
    assert(!pe_re_key_pocket_held() && s_calls == 5);
    s_fail = 0;
    pe_re_key_pocket_play(&bag);
    assert(pe_re_key_pocket_held() && s_aside && s_calls == 6);
    pe_re_key_pocket_leave();

    /* A kit before the service, or with a smaller table: nothing asked, nothing held, and it starts working
     * once the service is there. */
    s_kit = 0;
    pe_re_key_pocket_play(&bag);
    assert(!pe_re_key_pocket_held());
    s_kit = 1, s_size = offsetof(PeKeyPocketApi, set_aside);
    pe_re_key_pocket_play(&bag);
    assert(!pe_re_key_pocket_held() && s_calls == 7);
    s_size = sizeof(PeKeyPocketApi);
    pe_re_key_pocket_play(&bag);
    assert(pe_re_key_pocket_held() && s_aside && s_calls == 8);
    pe_re_key_pocket_leave();
    assert(!s_aside);
    return 0;
}
