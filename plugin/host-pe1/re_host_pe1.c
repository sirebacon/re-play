#include "pe1/memcard.h"
#include "re_host.h"
#include "pe_re_beside.h"
#include "pe_re_card_saves.h"
#include "pe_re_box.h"
#include "pe_re_director.h"
#include "pe_re_game_pack.h"
#include "pe_re_key_pocket.h"
#include "pe_re_menu_rows.h"
#include "pe_re_shop_row.h"
#include "pe_re_own_things.h"
#include "pe_re_slip_pe1.h"
#include "pe_re_throw_pe1.h"
#include "pe_re_stand_in_pe1.h"
#include "pe_re_status_page.h"
#include "pe_re_pocket_pe1.h"
#include "pe_re_stage.h"
#include "pe_re_ui_pe1.h"
#include "pe_re_words_pe1.h"
#include "pe_re_look_pe1.h"
#include "pe_hd_host.h"

#include "pe_game.h"
#include "pe_extension_section.h"
#include "pe_mod_host.h"
#include "pe1/aya.h"
#include "pe1/inventory_state.h"
#include "pe1/item_ids.h"
#include "pe1/battle_ailment.h"
#include "pe1/field_movement.h"
#include "pe1/akao/spu_voice.h"
#include "pe1/game_state.h"
#include "pe1/script_queue.h"
#include "pe1/menu_dialog.h"
#include "pe1/menu_sound.h"
#include "pe1/pad_state.h"
#include "pe1/scene_transition.h"
#include "pe1/scene_dispatch.h"
#include "pe_mod_menu.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <SDL3/SDL.h>
#include <psyz/video.h>

/* Every image put into texture memory and every wait for the drawing counts toward the frame's cost
 * (pe_frame_cost.h). A macro naming itself isn't expanded again, so these call the real ones. */
#include "pe_frame_cost.h"

void pe_re_weapon_hooks(void);
void pe_re_shop_hooks(void);
void pe_re_shop_add_points(unsigned points);

/* re_host player_level: Aya's level as the status screen shows it (the save keeps it from 0) */
static int pe1_player_level(void) { return (int)g_AyaSaveState.level + 1; }
int pe_re_weapon_pickup(const char *game, uint16_t item, unsigned count);
void pe_re_weapon_loadout(const char *game, struct PeReProgress *progress);
void pe_re_weapon_unload(int inventory_replaced);
int pe_re_weapon_hold_look(const char *id);
int pe_re_weapon_hand_empty(void);
int pe_re_weapon_hide(int hide);
void pe_re_weapon_equip(const char *game, uint16_t item);
int pe_re_weapon_held_rounds(void);
int pe_re_weapon_fire_round(void);
int pe_re_weapon_role(const void *weapon);
int pe_re_weapon_item(const void *weapon);
int pe_re_weapon_round_entries(const char *game, ReRoundEntry *out, int max);
int pe_re_weapon_load_round(const char *game, uint16_t item, char *say, size_t n);
int pe_re_weapon_store(const char *game, uint16_t item, char *say, size_t n);
int pe_re_weapon_withdraw(const char *game, uint16_t item, char *say, size_t n);
int pe_re_weapon_upgrade(const char *game, uint16_t from, uint16_t to, char *say, size_t n);

/* A tester's bug report: bug-reports/re-<date-time>/ beside the preferences, with report.txt, progress.bin,
 * screenshot.bmp (the game frame as it is now) and log-tail.txt (the end of pe_mods.log). */
static int write_file(const char *dir, const char *name, const void *bytes, size_t size) {
    char path[1300];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    const int ok = fwrite(bytes, 1, size, f) == size;
    return fclose(f) || !ok ? -1 : 0;
}
static int write_report(const char *text, const void *progress, size_t size, char *where, size_t n) {
    char name[64], dir[1100], path[1300];
    const time_t now = time(NULL);
    const struct tm *t = localtime(&now);
    if (!t || !strftime(name, sizeof name, "bug-reports/re-%Y%m%d-%H%M%S", t)) return -1;
    if (pe_mod_path(dir, sizeof dir, name) || !SDL_CreateDirectory(dir)) {
        pe_mod_log("pe_re_play", "bug report: can't make %s", name);
        return -1;
    }
    if (write_file(dir, "report.txt", text, strlen(text)) || write_file(dir, "progress.bin", progress, size)) {
        pe_mod_log("pe_re_play", "bug report: can't write into %s", dir);
        return -1;
    }
    int w = 0, h = 0;
    unsigned char *rgb = Psyz_VideoAllocRenderedFrame(&w, &h);
    if (!rgb || w <= 0 || h <= 0) {
        free(rgb);
        rgb = Psyz_VideoAllocCapturedFrame(&w, &h);
    }
    if (rgb && w > 0 && h > 0) {
        SDL_Surface *frame = SDL_CreateSurfaceFrom(w, h, SDL_PIXELFORMAT_RGB24, rgb, w * 3);
        snprintf(path, sizeof path, "%s/screenshot.bmp", dir);
        if (!frame || !SDL_SaveBMP(frame, path)) pe_mod_log("pe_re_play", "bug report: no screenshot (%s)", SDL_GetError());
        SDL_DestroySurface(frame);
    }
    free(rgb);
    if (!pe_mod_path(path, sizeof path, "pe_mods.log")) {            /* the last 64 KB of the mods' log */
        FILE *f = fopen(path, "rb");
        if (f) {
            static char tail[64 << 10];
            fseek(f, 0, SEEK_END);
            const long end = ftell(f);
            fseek(f, end > (long)sizeof tail ? end - (long)sizeof tail : 0, SEEK_SET);
            const size_t got = fread(tail, 1, sizeof tail, f);
            fclose(f);
            write_file(dir, "log-tail.txt", tail, got);
        }
    }
    snprintf(where, n, "%s", dir);
    return 0;
}

/* Questions: drawn with every answer in view, or in PE's text box when the overlay can't show. */
static int say(const char *text) {
    pe_re_ui_pe1_ask_forget();
    return pe_re_box_say(text);
}
static int choose(const char *title, const char *const labels[], int count, int at) {
    pe_re_box_forget();                          /* first: closing a box also frees the field, which the question holds */
    if (pe_re_ui_pe1_ask(title, labels, count, at)) return 1;
    return pe_re_box_choose(title, labels, count, at);
}
static int dialogue_choice(void) {
    const int answer = pe_re_ui_pe1_answer();
    return answer != -1 ? answer : pe_re_box_choice();
}
static int dialogue_busy(void) { return pe_re_ui_pe1_asking() || pe_re_box_busy(); }
static void forget_dialogue(void) {
    pe_re_ui_pe1_ask_forget();
    pe_re_box_forget();
}

static void init(const char *mod_id, const char *store) {
    pe_re_stage_init(mod_id, store);
    pe_re_box_init(mod_id);
    pe_re_ui_pe1_init(mod_id);
    pe_re_words_init(mod_id);
    pe_re_look_init(mod_id);
    pe_re_weapon_hooks();
    pe_re_pocket_hooks();
    pe_re_status_page_hooks();
    pe_re_own_things_hooks();
    pe_re_stand_in_hooks();
    pe_re_shop_hooks();
    pe_re_rewards_hooks(mod_id);
}

static uint16_t held_buttons(void) {
    const uint16_t raw = (uint16_t)~g_PadPackets[0].buttons;
    return (uint16_t)((raw & 0xffu) << 8 | raw >> 8);
}

static void consume_native_interact(void) {
    g_FieldPadPressed &= ~0x0100u;
}

static void room_ahead(const char *game, const PeReEnemyPlacement *placements, int count,
                       const struct PeReSceneActor *actors, int scenes, const uint8_t *kinds, int others) {
    pe_re_stage_room_ahead(game, placements, count, actors, scenes, kinds, others);     /* what is seen first, then what fights */
    pe_re_director_room_ahead(game, placements, count);
}

static void open_save_screen(int arrange) {
    Render_BeginSceneLoad();
    pe_re_card_open_save();
    pe_re_stage_card_open(arrange);                      /* RE2's screen, where its pictures were imported */
    g_GameState.flags |= 0x9000;
    g_GameStateFlags |= 4;
}

static int native_battle_active(void) {
    return (g_GameStateBlock.flags & 2) != 0;
}

static int native_menu_active(void) {
    return (g_GameState.flags & 0x9000) != 0;
}

enum {
    PE_TITLE_SCENE = 0xA9400048u,
    PE_PROLOGUE_SCENE = 0xA80830C8u,
    PE_OPENING_DIALOGUE_SCENE = 0xA8001048u,
    /* The PE room under an imported game started from the title: a Central Park path (map 66), free
     * on Day 2 (story 0xE4). Never shown. Its area's Aya (her own outfit, model bank 12) has her
     * battle moves, which a battle started in place needs: Carnegie Hall's foyer (bank 11) has none,
     * and posed with them she folded up. The Day 1 sewer (bank 10) drew her too large, in pieces,
     * and the imported enemies' textures wrong; the park's entrance (map 59) has a police car whose
     * flashing light showed through the imported room, and map 75 has phone booths. */
    PE_HOST_FIELD_SCENE = 0xA8006348u,
    PE_STORY_VAR = 74,
    PE_HOST_FREE_FIELD_STORY = 0xE4
};

static int s_title_request;
static int s_title_card;                        /* 1 RE2's load screen asked for, 2 shown */

static void open_load_screen(void) {
    if ((unsigned)g_SceneDispatchToken == PE_TITLE_SCENE) {
        if (pe_re_card_select()) return;   /* no imported_saves: no RE2 load screen */
        s_title_request = PE_TITLE_LOAD_IMPORTED;
        s_title_card = 1;
        return;
    }
    Render_BeginSceneLoad();
    pe_re_card_open_load();
    g_GameState.flags |= 0x9000;
    g_GameStateFlags |= 4;
}

static int s_opening_transfer;
static ReHostTitleCallback s_title_cb;
static void *s_title_user;
static int s_title_page;
static uint64_t s_title_last_ns, s_title_rem_ns;

static unsigned map_title_pad(unsigned pad) {
    unsigned out = 0;
    if (pad & 0x1000u) out |= RE_TITLE_UP;
    if (pad & 0x4000u) out |= RE_TITLE_DOWN;
    if (pad & 0x8000u) out |= RE_TITLE_LEFT;
    if (pad & 0x2000u) out |= RE_TITLE_RIGHT;
    if (pad & 0x0020u) out |= RE_TITLE_CROSS;
    if (pad & 0x0040u) out |= RE_TITLE_CIRCLE;
    if (pad & 0x0800u) out |= RE_TITLE_START;
    if (pad & 0x0010u) out |= RE_TITLE_TRIANGLE;
    if (pad & 0x0100u) out |= RE_TITLE_SELECT;
    return out;
}

static int on_title_ui(void *ctx, void *user) {
    (void)user;
    PeHookTitleUi *in = ctx;
    if (!in || !s_title_cb) return 0;
    s_title_page = in->page;
    unsigned dt_ms = 33;
    if (in->stage == 1) {
        const char *clock = SDL_getenv("PSYZ_AUDIO_CLOCK");
        if (clock && !strcmp(clock, "video")) {
            dt_ms = 33;
        } else {
            const uint64_t now = SDL_GetTicksNS();
            if (s_title_last_ns != 0 && now >= s_title_last_ns) {
                uint64_t total_ns = (now - s_title_last_ns) + s_title_rem_ns;
                if (total_ns > 100000000ULL) total_ns = 100000000ULL;
                dt_ms = (unsigned)(total_ns / 1000000ULL);
                s_title_rem_ns = total_ns % 1000000ULL;
            }
            s_title_last_ns = now;
        }
    }
    ReHostTitleEvent ev = {
        .stage = in->stage,
        .menu_ready = in->menu_ready,
        .buttons = in->stage == 1 ? map_title_pad(in->pad) : 0u,
        .dt_ms = dt_ms,
    };
    s_title_cb(&ev, s_title_user);
    in->suppress_native = ev.suppress_native;
    in->reset_timer = ev.reset_timer;
    in->skip_intro_video = ev.skip_intro_video;
    in->skip_redraw = ev.skip_redraw;
    return 0;
}

static void bind_title(const char *mod_id, ReHostTitleCallback cb, void *user) {
    s_title_cb = cb;
    s_title_user = user;
    s_title_last_ns = 0;
    s_title_rem_ns = 0;
    pe_hook_add(PE_HOOK_TITLE_UI, on_title_ui, NULL, PE_PRIORITY_NORMAL, mod_id);
}

static void title_draw_rgb24(const uint8_t *rgb24, int y_start, int height) {
    if (!rgb24 || y_start < 0 || height <= 0 || y_start + height > 240) return;
    const int base_y = s_title_page == 0 ? 240 : 0;
    RECT r = {0, (short)(base_y + y_start), 480, (short)height};
    DrawSync(0);
    /* vram: frame. The title page shown next, not texture memory (pe_vram_api.h) */
    LoadImage(&r, (u_long *)(uintptr_t)rgb24);
    DrawSync(0);
}

static int title_snapshot_native(uint8_t *rgb24_320x240) {
    if (!rgb24_320x240) return 0;
    const int base_y = s_title_page == 0 ? 240 : 0;
    RECT r = {0, (short)base_y, 480, 240};
    DrawSync(0);
    StoreImage(&r, (u_long *)rgb24_320x240);
    DrawSync(0);
    return 1;
}

static void title_sfx(int kind) {
    if (kind == RE_TITLE_SFX_CONFIRM) Menu_PlayConfirmSound();
    else if (kind == RE_TITLE_SFX_CANCEL) Menu_PlayCancelSound();
    else Menu_PlayMoveSound();
}

static int start_from_title(void) {
    if ((unsigned)g_SceneDispatchToken != PE_TITLE_SCENE) return 0;
    s_title_request = PE_TITLE_START_IMPORTED;
    pe_re_stage_set_blackout(1);
    pe_mod_panel_close();
    return 1;
}

static int on_title(void *ctx, void *user) {
    (void)user;
    int *request = ctx;
    if (s_title_request && *request == PE_TITLE_STAY) {
        *request = s_title_request;
        s_opening_transfer = s_title_request == PE_TITLE_START_IMPORTED;
    }
    s_title_request = PE_TITLE_STAY;
    return 0;
}


/* Unlock Aya's Parasite Energy (battle PE gauge + P.E. command in battle and field menus): PE1 New
 * Game initializes menu_clamp_value to 0x3D (pre-awakening Carnegie Hall, bit 1 clear), and RE-Play
 * skips the opera awakening scene. */
static void ensure_parasite_energy_unlocked(void) {
    if (!(g_AyaSaveState.menu_clamp_value & 0x02))
        g_AyaSaveState.menu_clamp_value |= 0x02;
    if (!(Menu_GetItemContextFlag() & 0x02))
        Menu_ClampRange(g_AyaSaveState.menu_clamp_value);
    if (!g_AyaSaveState.parasite_spell_flags)
        g_AyaSaveState.parasite_spell_flags = 1;
}

static void set_stand_in(unsigned body, unsigned id, unsigned main, unsigned traits) {
    pe_re_stand_in_traits(body ? traits : 0);
    pe_re_stage_set_stand_in(body, id, main);
    pe_re_stage_stand_in_wears((traits & RE_STAND_IN_WEARS) != 0);
}

static int show_room(const char *room_id, const PeImpRoomLogic *logic, int camera, int floor, int place,
                     double x, double z, int facing, char *why, size_t n) {
    ensure_parasite_energy_unlocked();
    return pe_re_stage_show(room_id, logic, camera, floor, place, x, z, facing, why, n);
}

/* PE's new game gives her a Medicine 1; an imported game's starts with the next one up. */
static void better_medicine(void) {
    for (int i = 0; i < 50; i++)
        if (g_AyaInventoryItems[i] == ITEM_MEDICINE_1) { g_AyaInventoryItems[i] = ITEM_MEDICINE_2; return; }
}

static int start_ready(void) {
    const unsigned token = (unsigned)g_SceneDispatchToken;
    if (token == PE_TITLE_SCENE || token == PE_PROLOGUE_SCENE ||
        token != (unsigned)g_SceneDispatchCur || !pe_game_loaded()) return 0;
    if (s_opening_transfer && token == PE_OPENING_DIALOGUE_SCENE) {
        /* New Game has created Aya and her inventory. Use PE's normal room transfer
         * to give the imported room an initialized field without its opening dialogue. */
        int target = PE_HOST_FIELD_SCENE, *args[] = {&target};
        g_ScriptVariableBank[PE_STORY_VAR] = PE_HOST_FREE_FIELD_STORY;
        ensure_parasite_energy_unlocked();
        better_medicine();
        Script_EncodeBarcode(args);
        s_opening_transfer = 0;
        return 0;
    }
    s_opening_transfer = 0;
    return pe_free_field();
}

/* Each pad read (once a frame in the title's card dialog loop): RE2's load screen over PE's dialog. */
static int on_pad_read(void *ctx, void *user) {
    (void)ctx, (void)user;
    if (!s_title_card) return 0;
    if ((unsigned)g_SceneDispatchToken != PE_TITLE_SCENE) {
        pe_re_stage_title_card();                  /* closes it if it was up */
        s_title_card = 0;
        return 0;
    }
    const int shown = pe_re_stage_title_card();
    if (shown > 0) s_title_card = 2;
    else if (shown < 0 || s_title_card == 2) s_title_card = 0;
    return 0;
}

enum { ALSO_MAX = 4 };
static PeExtensionSection s_progress, s_also[ALSO_MAX];
static int s_nalso;                        /* those registered */
static ReHostCallback s_save_read;

/* The game has put the save's section back (zero: it has none) before any mod hears of the load. */
static int on_save_read(void *ctx, void *user) {
    uint8_t *bytes = s_progress.data;
    if (bytes && !bytes[0] && pe_re_card_recover(ctx, bytes))
        pe_mod_log("pe_re_play", "save: progress read from the section of an older RE-Play");
    for (int i = 0; i < s_nalso; i++)
        if (!strcmp(s_also[i].key, PE_RE_BESIDE_KEY) && pe_re_card_recover_plus(ctx, s_also[i].data))
            pe_mod_log("pe_re_play", "save: bought points read from the section of an older RE-Play");
    return s_save_read ? s_save_read(ctx, user) : 0;
}

static void bind_lifecycle(const char *mod_id, ReHostCallback frame, ReHostCallback save_read,
                           ReHostCallback new_game) {
    pe_hook_add(PE_HOOK_TITLE_FRAME, on_title, NULL, PE_PRIORITY_LATE, mod_id);
    pe_hook_add(PE_HOOK_PAD_READ, on_pad_read, NULL, PE_PRIORITY_LATE, mod_id);
    pe_hook_add(PE_HOOK_FRAME, frame, NULL, PE_PRIORITY_NORMAL, mod_id);
    s_save_read = save_read;
    pe_hook_add(PE_HOOK_SAVE_READ, on_save_read, NULL, PE_PRIORITY_NORMAL, mod_id);
    pe_hook_add(PE_HOOK_NEW_GAME, new_game, NULL, PE_PRIORITY_NORMAL, mod_id);
}

static PeExtensionSection section_of(const ReHostProgress *p) {
    return (PeExtensionSection){p->key, p->version, p->min_reader, p->size, p->bytes, p->upgrade, NULL, NULL};
}

static uint32_t vblanks(void) { return (uint32_t)Psyz_VideoVSync(-1); }

static int register_progress(const ReHostProgress *progress, ReHostCallback committed)
{
    s_progress = section_of(progress);
    if (pe_extension_register(&s_progress) < 0) return -1;
    for (const ReHostProgress *p = progress->also; p && s_nalso < ALSO_MAX; p = p->also) {
        s_also[s_nalso] = section_of(p);
        if (pe_extension_register(&s_also[s_nalso]) >= 0) s_nalso++;
        else pe_mod_log("pe_re_play", "save: no section for %s", p->key);
    }
    return pe_hook_add(pe_event_id(PE_EVENT_SAVE_COMMITTED), committed, NULL, PE_PRIORITY_NORMAL, "pe_re_play") < 0 ? -1 : 0;
}

static int enable_progress(void)
{
    if (pe_extension_enable(&s_progress) != PE_REG_OK) return -1;
    for (int i = 0; i < s_nalso; i++)
        if (pe_extension_enable(&s_also[i]) != PE_REG_OK) pe_mod_log("pe_re_play", "save: no room for %s", s_also[i].key);
    return 0;
}

/* Parasite Eve, as the shared runtime names it: the title switcher's first channel, the pause menu. */
static const ReHostGame k_pe1_game = {
    .id = "pe1", .label = "PARASITE EVE", .name = "Parasite Eve", .crossover = "AYA BREA CROSSOVER",
    .accent = {122, 208, 232}
};

/* RE2's Plc_heal / Poison_ck / Poison_clr on Aya. Her life is in two places, her combatant and the saved
 * character; poison is her combatant's state (battle_ailment.h), where Cure-P's immunity is kept too.
 * PE clears every ailment when a fight starts and ends (Battle_ResetEnemyStats), so in an RE2 room she
 * is never poisoned: Poison_ck reads PE's state as it is (docs/RE_PLAY_BATTLES.md, Engine facts). */
static void pe1_player_heal(void) {
    Combatant *aya = pe_aya_core();
    if (aya) {
        aya->curHP = aya->maxHP;
        if ((aya->stateFlags & AYA_POISON_MASK) == AYA_POISON) aya->stateFlags &= ~AYA_POISON_MASK;
    }
    g_AyaSaveState.current_hp = g_AyaSaveState.max_hp;
}
static int pe1_player_poisoned(void) {
    const Combatant *aya = pe_aya_core();
    return aya && (aya->stateFlags & AYA_POISON_MASK) == AYA_POISON;
}
static void pe1_player_cure_poison(void) {
    Combatant *aya = pe_aya_core();
    if (aya && (aya->stateFlags & AYA_POISON_MASK) == AYA_POISON) aya->stateFlags &= ~AYA_POISON_MASK;
}

static int pe1_player_life(void) {
    const Combatant *aya = pe_aya_core();
    return aya ? aya->curHP : 0;
}
static void pe1_set_player_life(int life, int poisoned) {
    Combatant *aya = pe_aya_core();
    if (!aya || aya->maxHP <= 0) return;
    aya->curHP = (s16)(life < 1 ? 1 : life > aya->maxHP ? aya->maxHP : life);
    g_AyaSaveState.current_hp = aya->curHP;
    aya->stateFlags = (aya->stateFlags & ~AYA_POISON_MASK) | (poisoned ? AYA_POISON : 0);
}

static int pe1_player_recover(int heal_pct, int cure_poison, int in_battle, char *say, size_t n) {
    if (say && n) say[0] = 0;
    Combatant *aya = pe_aya_core();
    const int live_battle = pe_in_battle() != 0;
    if (!aya || aya->maxHP <= 0 || aya->curHP <= 0 || (in_battle != 0) != live_battle) {
        if (say && n) snprintf(say, n, "Can't use recovery right now.");
        return -1;
    }
    const int poisoned = (aya->stateFlags & AYA_POISON_MASK) == AYA_POISON;
    const int need_hp = (heal_pct > 0 && aya->curHP < aya->maxHP);
    const int need_cure = (cure_poison != 0 && poisoned);
    if (!need_hp && !need_cure) {
        if (say && n) snprintf(say, n, heal_pct > 0 ? "HP is already full." : "Not poisoned.");
        return 0;
    }
    int gained = 0;
    if (need_hp) {
        int amount = heal_pct >= 100 ? (int)(aya->maxHP - aya->curHP)
                                     : (int)(((int)aya->maxHP * heal_pct + 50) / 100);
        if (amount < 1) amount = 1;
        if (aya->curHP + amount > aya->maxHP) amount = (int)(aya->maxHP - aya->curHP);
        aya->curHP = (s16)(aya->curHP + amount);
        g_AyaSaveState.current_hp = aya->curHP;
        gained = amount;
    }
    if (need_cure) aya->stateFlags &= ~AYA_POISON_MASK;
    Menu_PlayConfirmSound();
    if (say && n) {
        if (gained > 0 && need_cure) snprintf(say, n, "Recovered +%d HP and cured poison.", gained);
        else if (gained > 0) snprintf(say, n, "Recovered +%d HP.", gained);
        else snprintf(say, n, "Cured poison.");
    }
    return 1;
}


/* RE2's poison drain on Aya: a point of RE2's 200 is 1/200 of her max HP, carried over between calls so
 * the share comes out right at any max; never her last point, and not while a fight's on (PE's own
 * poison does the work there). */
static void pe1_player_lose_life(void) {
    static unsigned share;
    Combatant *aya = pe_aya_core();
    if (!aya || pe_in_battle() || !aya->maxHP) return;
    share += (unsigned)aya->maxHP;
    while (share >= 200) {
        share -= 200;
        if (aya->curHP > 1) aya->curHP--;
    }
    g_AyaSaveState.current_hp = aya->curHP;
}

/* RE2's Sce_Damage on Aya: `amount` of RE2's 200 life is that share of her max HP, and she dies only when it
 * takes her below none (RE2's Life < 0); what is left of a point stays a point. Not in a fight (zones are the
 * field's). Her life left in thousandths of her most, 0 when she dies. */
static int pe1_player_zone_hurt(int amount, int kind, int heading) {
    (void)kind, (void)heading;
    Combatant *aya = pe_aya_core();
    if (!aya || pe_in_battle() || !aya->maxHP) return -1;
    if (amount < 0) amount = 0;
    const long left = (long)aya->curHP * 200 - (long)amount * aya->maxHP;   /* in 200ths of a point */
    if (left < 0) aya->curHP = 0;
    else aya->curHP = (s16)(left / 200 > 0 ? left / 200 : 1);
    g_AyaSaveState.current_hp = aya->curHP;
    return aya->curHP ? (int)((long)aya->curHP * 1000 / aya->maxHP) : 0;
}

/* re_host weapon_loadout / weapon_unload, each frame a game is played and once it isn't: Aya's gear for the
 * game, PE's key pocket set aside while a game that keeps its keys in the bag is played, and the rows of
 * Aya's menu it has no use for left out, the one it needs put in. */
static void gear_loadout(const char *game, struct PeReProgress *progress) {
    pe_re_own_things_play(pe_re_stand_in_own_things());
    pe_re_weapon_loadout(game, progress);
    pe_re_own_things_check();
    pe_re_pocket_loadout(game, progress);
    pe_re_key_pocket_play(pe_re_game_pack(game));
    pe_re_menu_rows_play();
    pe_re_shop_row_play(game, pe_re_stand_in_powerless());
}
static void gear_unload(int inventory_replaced) {
    pe_re_pocket_unload(inventory_replaced);
    pe_re_weapon_unload(inventory_replaced);
    pe_re_own_things_leave(inventory_replaced);
    pe_re_shop_row_leave(inventory_replaced);
    pe_re_key_pocket_leave();
    pe_re_menu_rows_leave();
    pe_re_stand_in_traits(0);
    pe_re_status_page_leave();
}

static void shutdown_host(void) {
    pe_re_shop_row_leave(0);
    pe_re_key_pocket_leave();
    pe_re_menu_rows_leave();
    pe_re_stand_in_traits(0);
    pe_re_status_page_leave();
    pe_re_look_close();
    pe_re_words_shutdown();
    pe_re_ui_pe1_shutdown();
    pe_re_stage_shutdown();
}

/* the game's music mute is the kit's, read at run time: not a constant for the table */
static void set_native_music_muted(int muted) { Akao_SetMusicMuted(muted); }

static int pe1_picture_file(const char *path, uint8_t **out_rgba, unsigned *out_w, unsigned *out_h) {
    PeImage picture;
    char why[160] = "";
    if (pe_hd_host_file(path, &picture, why, sizeof why)) {
        pe_mod_log("pe_re_play", "%s: %s", path, why);
        return 0;
    }
    *out_rgba = picture.rgba, *out_w = (unsigned)picture.w, *out_h = (unsigned)picture.h;
    return 1;
}

const ReHost *re_host(void) {
    static const ReHost host = {
        .struct_size = sizeof host,
        .init = init,
        .shutdown = shutdown_host,
        .show_room = show_room,
        .hide_room = pe_re_stage_hide,
        .room_active = pe_re_stage_active,
        .room_fade = pe_re_stage_fade,
        .player_pose = pe_re_stage_player,
        .player_floor = pe_re_stage_floor,
        .place_player = pe_re_stage_place,
        .face_player = pe_re_stage_face,
        .position_blocked = pe_re_stage_blocked,
        .set_collision_id = pe_re_stage_collision_id,
        .place_at_ramp = pe_re_stage_to_ramp,
        .in_view = pe_re_stage_in_view,
        .battle_point = pe_re_stage_battle_point,
        .battle_mark = pe_re_stage_battle_mark,
        .pickup_ammo = pe_re_ammo_pickup,
        .pickup_weapon = pe_re_weapon_pickup,
        .weapon_loadout = gear_loadout,
        .weapon_unload = gear_unload,
        .weapon_role = pe_re_weapon_role,
        .round_entries = pe_re_weapon_round_entries,
        .load_round = pe_re_weapon_load_round,
        .battle_bolt = pe_re_stage_battle_bolt,
        .set_masks = pe_re_stage_set_masks,
        .set_player_size = pe_re_stage_set_size,
        .player_scale = pe_re_stage_scale,
        .set_placement_markers = pe_re_stage_set_placement_markers,
        .set_placement_meshes = pe_re_stage_set_placement_meshes,
        .set_placement_idle = pe_re_stage_set_placement_idle,
        .battle_bystanders = pe_re_stage_battle_bystanders,
        .battle_onlookers = pe_re_stage_battle_onlookers,
        .battle_facing = pe_re_stage_battle_facing,
        .set_placements = pe_re_stage_set_placements,
        .room_ahead = room_ahead,
        .say = say,
        .choose = choose,
        .dialogue_choice = dialogue_choice,
        .dialogue_busy = dialogue_busy,
        .forget_dialogue = forget_dialogue,
        .field_free = pe_free_field,
        .held_buttons = held_buttons,
        .consume_native_interact = consume_native_interact,
        .open_save_screen = open_save_screen,
        .open_load_screen = open_load_screen,
        .native_menu_active = native_menu_active,
        .arm_backdrop = pe_re_stage_backdrop_arm,
        .release_backdrop = pe_re_stage_backdrop_release,
        .bind_lifecycle = bind_lifecycle,
        .set_scene_actors = pe_re_stage_set_scene_actors,
        .set_effects = pe_re_stage_set_effects,
        .climb = pe_re_stage_climb,
        .place_at_ledge = pe_re_stage_to_ledge,
        .scene_controls = pe_re_stage_scene_controls,
        .set_mask_groups = pe_re_stage_set_mask_groups,
        .set_native_music_muted = set_native_music_muted,
        .native_battle_active = native_battle_active,
        .register_progress = register_progress,
        .enable_progress = enable_progress,
        .movie_start = pe_re_stage_movie_start,
        .movie_tick = pe_re_stage_movie_tick,
        .movie_stop = pe_re_stage_movie_stop,
        .write_report = write_report,
        .room_collision = pe_re_stage_collision,
        .start_from_title = start_from_title,
        .start_ready = start_ready,
        .set_player_clip = pe_re_stage_set_player_clip,
        .bind_title = bind_title,
        .title_draw_rgb24 = title_draw_rgb24,
        .title_snapshot_native = title_snapshot_native,
        .title_sfx = title_sfx,
        .title_movie_frame = pe_re_stage_title_movie_frame,
        .title_movie_start = pe_re_stage_title_movie_start,
        .title_movie_tick = pe_re_stage_title_movie_tick,
        .title_movie_stop = pe_re_stage_title_movie_stop,
        .title_picture = pe_re_stage_title_picture,
        .set_host_blackout = pe_re_stage_set_blackout,
        .game = &k_pe1_game,
        .equip_weapon = pe_re_weapon_equip,
        .held_rounds = pe_re_weapon_held_rounds,
        .fire_round = pe_re_weapon_fire_round,
        .screen_fade = pe_re_stage_screen_fade,
        .screen_shake = pe_re_stage_screen_shake,
        .rumble = pe_re_stage_rumble,
        .screen_lines = pe_re_stage_screen_lines,
        .screen_scroll = pe_re_stage_screen_scroll,
        .set_shadows = pe_re_stage_set_shadows,
        .set_room_light = pe_re_stage_set_room_light,
        .set_door_models = pe_re_stage_set_door_models,
        .set_part_fx = pe_re_stage_set_part_fx,
        .set_mirror = pe_re_stage_set_mirror,
        .door_scene = pe_re_stage_door_scene,
        .player_heal = pe1_player_heal,
        .player_poisoned = pe1_player_poisoned,
        .player_cure_poison = pe1_player_cure_poison,
        .player_lose_life = pe1_player_lose_life,
        .player_zone_hurt = pe1_player_zone_hurt,
        .set_hidden_actors = pe_re_stage_set_hidden_actors,
        .weapon_item = pe_re_weapon_item,
        .set_player_water = pe_re_stage_set_player_water,
        .set_tank_walk = pe_re_stage_set_tank_walk,
        .set_player_height = pe_re_stage_set_height,
        .player_running = pe_re_stage_player_running,
        .part_matrix = pe_re_stage_part_matrix,
        .camera_view = pe_re_stage_camera_view,
        .hold_weapon_look = pe_re_weapon_hold_look,
        .hand_empty = pe_re_weapon_hand_empty,
        .hide_weapon = pe_re_weapon_hide,
        .set_scene_objects = pe_re_stage_set_scene_objects,
        .ui_present = pe_re_ui_pe1_present,
        .ui_poll = pe_re_ui_pe1_poll,
        .ui_hide = pe_re_ui_pe1_hide,
        .prompt_show = pe_re_ui_pe1_prompt_show,
        .caption_show = pe_re_ui_pe1_caption_show,
        .add_points = pe_re_shop_add_points,
        .player_level = pe1_player_level,
        .ammo_carried = pe_re_rewards_ammo_carried,
        .give_drop = pe_re_rewards_give_drop, .weapon_upgrade = pe_re_weapon_upgrade,
        .weapon_store = pe_re_weapon_store,
        .weapon_withdraw = pe_re_weapon_withdraw,
        .player_recover = pe1_player_recover,
        .open_native_menu = NULL,
        .show_clock = pe_re_stage_show_clock,
        .vblanks = vblanks,
        .show_picture = pe_re_stage_show_picture,
        .picture_file = pe1_picture_file,
        .window_size = pe_re_ui_pe1_window_size,
        .show_window = pe_re_ui_pe1_show_window,
        .set_actor_shapes = pe_re_stage_set_actor_shapes,
        .hide_player = pe_re_stage_hide_player,
        .walk_asked = pe_re_stage_walk_asked,
        .hold_walk = pe_re_stage_hold_walk,
        .walk_by = pe_re_stage_walk_by,
        .climb_to = pe_re_stage_climb_to,
        .death_scene = pe_re_stage_death_scene,
        .climb_frame = pe_re_stage_climb_frame,
        .shown_camera = pe_re_stage_shown_camera,
        .pick_marks = pe_re_stage_pick_marks,
        .pick_show = pe_re_ui_pe1_pick_show,
        .ammo_entries = pe_re_ammo_entries,
        .items_in_bag = pe_re_pocket_all_in_bag,
        .set_quick_turn = pe_re_stage_set_quick_turn,
        .set_steer = pe_re_stage_set_steer,
        .part_angles = pe_re_stage_part_angles,
        .set_player_neck = pe_re_stage_set_player_neck,
        .player_life = pe1_player_life,
        .set_player_life = pe1_set_player_life,
        .set_stand_in = set_stand_in,
        .battle_player_part = pe_re_stage_battle_player_part,
        .stand_in_look = pe_re_status_page_look,
        .stand_in_armor = pe_re_own_things_armor,
        .stand_in_hands = pe_re_own_things_hands,
        .stand_in_gesture = pe_re_stage_stand_in_gesture,
        .stand_in_throws = pe_re_throw_set,
        .stand_in_slips = pe_re_slip_set,
        .player_limb = pe_re_stage_player_limb,
        .ammo_store = pe_re_ammo_store,
        .ammo_withdraw = pe_re_ammo_withdraw,
        .bag_free_slots = pe_re_pocket_free_bag_slots,
    };
    return &host;
}
