/* Battle recovery drawn as PE's own menu (host-pe1/pe_re_recovery_pe1.c), with a made-up font and fight: when the
 * fight is held and let go, the letters' widths from the font, and what is drawn stays inside the panels. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include <psyz/video.h>

#include "pe_game.h"
#include "pe_hooks.h"
#include "pe_mod_host.h"
#include "pe1/battle_runtime.h"
#include "pe1/game_state.h"
#include "pe1/psyq_gpu.h"
#include "pe1/render_packets.h"
#include "pe1/render_prim.h"
#include "pe_re_menu.h"
#include "pe_re_recovery_pe1.h"

enum { LETTER_A = 16, LETTER_I = 56, CELL = 12, ACROSS = 21 };
static RenderNativeTag s_ordering[4096];
static PeHookFn s_draw;
static int s_in_battle = 1, s_blank_font, s_vblank;

#undef g_BattleModeState
#undef g_GameStateBlock
int g_BattleModeState;
GameStateBlock g_GameStateBlock;

int pe_in_battle(void) { return s_in_battle; }
int pe_hook_add(int id, PeHookFn fn, void *user, int priority, const char *mod) {
    (void)user, (void)priority, (void)mod;
    assert(id == PE_HOOK_FIELD_BACKGROUND);
    s_draw = fn;
    return 0;
}
int DrawSync(int mode) { (void)mode; return 0; }
int Psyz_VideoVSync(int mode) { (void)mode; return s_vblank; }
/* Every letter inked from column 1 to 7, but 'i' (one column, 3) */
int StoreImage(RECT *r, void *p) {
    uint16_t *out = p;
    assert(r->x == 320 && r->y == 0 && r->w == 64);
    memset(out, 0, (size_t)r->w * (size_t)r->h * 2);
    if (s_blank_font) return 0;
    const int i_at = LETTER_I;
    for (int y = 0; y < r->h; y++)
        for (int x = 0; x < ACROSS * CELL; x++) {
            const int cell = y / CELL * ACROSS + x / CELL, col = x % CELL;
            if (cell == i_at ? col == 3 : col >= 1 && col <= 7) out[y * 64 + x / 4] |= (uint16_t)(1u << 4 * (x % 4));
        }
    return 0;
}

static PeReUiFrame frame_of(int rows, int cursor) {
    static PeReUiFrame f;
    memset(&f, 0, sizeof f);
    f.screen = PE_RE_SCREEN_BATTLE_RECOVERY, f.row_count = rows, f.cursor = cursor;
    snprintf(f.title, sizeof f.title, "Battle Recovery (%d)", rows);
    for (int i = 0; i < rows; i++) f.rows[i].enabled = 1, snprintf(f.rows[i].label, sizeof f.rows[i].label, "Aii (25%% HP)");
    return f;
}

typedef struct { int letters, dimmed, lights, pictures, light_y, i_width, a_width, right, bottom; } Drawn;

static Drawn draw(int slot) {
    Drawn d = {0};
    memset(s_ordering, 0, sizeof s_ordering);
    PeHookFieldBackground b = {.stage = 1, .slot = slot, .ordering = s_ordering};
    s_draw(&b, NULL);
    for (const RenderNativeTag *p = (const RenderNativeTag *)s_ordering[0].address; p; p = (const RenderNativeTag *)p->address) {
        const unsigned code = p->length == 1 || p->length == 2 ? 0 : ((const RenderPacketColor *)(p + 1))->bytes.code;
        if (code == 0x2C) {
            const RenderTexturedQuad *q = (const void *)p;
            const int cell = q->v0 / CELL * ACROSS + q->u0 / CELL;
            d.letters++, d.dimmed += (q->color.word & 0xFFFFFF) == 0x404040;
            if (cell == LETTER_I) d.i_width = q->x1 - q->x0;
            if (cell == LETTER_A) d.a_width = q->x1 - q->x0;
            if (q->x1 > d.right) d.right = q->x1;
            if (q->y2 > d.bottom) d.bottom = q->y2;
        } else if (code == 0x62) d.lights++, d.light_y = ((const RenderFlatTilePacket *)p)->y0;
        else if (code == 0x64) d.pictures++;
    }
    return d;
}

int main(void) {
    pe_re_recovery_init("test");
    assert(s_draw);
    PeReUiFrame f = frame_of(3, 0);

    /* No fight, PE's own menu up, or the actors held already: nothing is touched */
    s_in_battle = 0;
    assert(!pe_re_recovery_show(&f) && !g_BattleModeState && !g_GameStateFlags);
    s_in_battle = 1, g_BattleModeState = 1;
    assert(!pe_re_recovery_show(&f) && g_BattleModeState == 1);
    g_BattleModeState = 0, g_GameStateFlags = 4;
    assert(!pe_re_recovery_show(&f) && !g_BattleModeState);
    g_GameStateFlags = 0x20;
    s_blank_font = 1;
    assert(!pe_re_recovery_show(&f) && !g_BattleModeState && g_GameStateFlags == 0x20);
    s_blank_font = 0;
    PeReUiFrame none = frame_of(0, 0);
    assert(!pe_re_recovery_show(&none) && !pe_re_recovery_show(NULL));
    assert(!draw(0).letters);

    /* Up: the fight is held, and goes on as it was after */
    f = frame_of(3, 1);
    f.rows[2].enabled = 0;
    assert(pe_re_recovery_show(&f) && pe_re_recovery_up());
    assert(g_BattleModeState != 0 && g_BattleModeState > 12 && g_GameStateFlags == (0x20 | 4));
    Drawn d = draw(0);
    assert(d.lights == 1 && d.light_y == 74 + 2 + 16 && !d.pictures);
    assert(d.i_width == 1 && d.a_width == 7);
    assert(d.dimmed > 0 && d.dimmed * 3 < d.letters);
    assert(d.right <= 28 + 252 && d.bottom <= 74 + 4 + 3 * 16);
    assert(pe_re_recovery_show(&f) && draw(1).letters == d.letters);
    pe_re_recovery_hide();
    assert(!pe_re_recovery_up() && !g_BattleModeState && g_GameStateFlags == 0x20 && !draw(0).letters);
    pe_re_recovery_hide();
    assert(!g_BattleModeState && g_GameStateFlags == 0x20);

    /* A list longer than the panel: eight rows, the bar, and the light always on a row shown */
    for (int at = 0; at < 10; at++) {
        f = frame_of(10, at);
        assert(pe_re_recovery_show(&f));
        d = draw(at & 1);
        assert(d.light_y >= 76 && d.light_y <= 76 + 7 * 16 && d.bottom <= 74 + 4 + 8 * 16);
        assert(d.pictures == 1 + (at > 4) + (at < 6));
    }
    /* A label far too long is cut at what the item does */
    memset(f.rows[9].label, 'A', sizeof f.rows[9].label - 1);
    memcpy(f.rows[9].label + sizeof f.rows[9].label - 10, " (25% HP)", 10);
    assert(pe_re_recovery_show(&f) && draw(0).right <= 28 + 252);

    /* A fight PE ended meanwhile keeps the state PE gave it */
    g_BattleModeState = 5;
    pe_re_recovery_hide();
    assert(g_BattleModeState == 5 && !pe_re_recovery_up());

    /* The same hold for something else of ours: not over PE's own menu, nor over this one */
    assert(!pe_re_fight_hold() && g_BattleModeState == 5);
    g_BattleModeState = 0, g_GameStateFlags = 0x20;
    assert(pe_re_fight_hold() && g_BattleModeState > 12 && g_GameStateFlags == (0x20 | 4));
    assert(!pe_re_fight_hold() && !pe_re_recovery_show(&f) && !pe_re_recovery_up());
    pe_re_fight_let_go();
    assert(!g_BattleModeState && g_GameStateFlags == 0x20);
    puts("battle recovery: ok");
    return 0;
}
