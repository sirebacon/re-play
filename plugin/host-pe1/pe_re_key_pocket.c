/* PE's key item pocket set aside while a game that keeps its keys in the bag is played (pe_re_key_pocket.h). */
#include "pe_re_key_pocket.h"

#include "key_pocket_api.h"
#include "pe_mod_api.h"
#include "pe_re_game_pack.h"

#define OWNER "pe_re_play"

static int s_held;

static const PeKeyPocketApi *pocket(void) {
    const PeKeyPocketApi *api = pe_service_get(PE_KEY_POCKET_SERVICE, PE_KEY_POCKET_SERVICE_VERSION);
    if (!api || api->struct_size < offsetof(PeKeyPocketApi, set_aside) + sizeof api->set_aside || !api->set_aside)
        return NULL;
    return api;
}

static void hold(int on) {
    const PeKeyPocketApi *api;
    if (on == s_held || !(api = pocket())) return;   /* no service: asked again next frame, it costs a lookup */
    if (api->set_aside(OWNER, on)) return;
    s_held = on;
    pe_mod_log(OWNER, on ? "key items share the bag: PE's key pocket set aside" : "PE's key pocket back as the player set it");
}

void pe_re_key_pocket_play(const PeReGamePack *pack) { hold(pack && pack->keys_in_bag); }
void pe_re_key_pocket_leave(void) { hold(0); }
int pe_re_key_pocket_held(void) { return s_held; }
