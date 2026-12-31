/* PE's fights while somebody else is played (host-pe1/pe_re_stand_in_pe1.c): no powers, and an easy way out. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "pe1/battle_runtime.h"
#include "pe1/battle_status.h"
#include "pe1/menu_inventory.h"
#include "pe_hooks.h"
#include "pe_mod_api.h"
#include "pe_re_stand_in_pe1.h"
#include "re_host.h"

static int s_tabs = 0x3F;
int Menu_GetItemContextFlag(void) { return s_tabs; }
int Menu_ClampRange(int value) { return s_tabs = value, 0; }
unsigned int g_FieldPadPressed;
static Combatant s_aya;
static PeHookFn s_charge;
int pe_hook_add(int id, PeHookFn fn, void *user, int priority, const char *mod) {
    (void)user, (void)priority, (void)mod;
    if (id == PE_HOOK_AT_CHARGE) s_charge = fn;
    return 0;
}
static int grows(int by) {
    PeHookAtCharge q = {.increment = &by};
    s_charge(&q, NULL);
    return by;
}

static unsigned tries(void) { return (unsigned)s_aya.stateFlags >> 25 & 7; }

int main(void) {
    /* Aya: nothing is touched, and a press is one frame's */
    pe_re_stand_in_traits(0);
    s_aya.stateFlags = 0x40;
    g_FieldPadPressed = 0x20;
    pe_re_stand_in_battle_frame(&s_aya);
    assert(s_tabs == 0x3F && !tries() && pe_re_struggles(0x20) == 1 && !pe_re_struggles(0x10));
    g_FieldPadPressed = 0;
    pe_re_stand_in_battle_frame(&s_aya);
    assert(!pe_re_struggles(0x20));

    /* somebody else: the P.E. tab alone goes, though a load or RE-Play itself puts it back */
    pe_re_stand_in_traits(RE_STAND_IN_NO_POWERS | RE_STAND_IN_SLIPS_AWAY);
    assert(s_tabs == 0x3D);
    s_tabs |= 2;
    pe_re_stand_in_traits(RE_STAND_IN_NO_POWERS | RE_STAND_IN_SLIPS_AWAY);
    assert(s_tabs == 0x3D);
    /* the escape can't fail, and her other states stay */
    pe_re_stand_in_battle_frame(&s_aya);
    assert(tries() == 5 && (s_aya.stateFlags & 0x40));
    /* one press struggles on for a while, whichever button it was, and then no more */
    g_FieldPadPressed = 0x20;
    pe_re_stand_in_battle_frame(&s_aya);
    g_FieldPadPressed = 0;
    assert(pe_re_struggles(0x20) > 1);        /* and counts for more than Aya's */
    int frames = 0;
    while (pe_re_struggles(0x20) && frames < 1000) { assert(pe_re_struggles(0x10)); pe_re_stand_in_battle_frame(&s_aya); frames++; }
    assert(frames >= 30 && frames < 120);

    /* the player again: her powers are back, once, and the press is forgotten */
    g_FieldPadPressed = 0x20;
    pe_re_stand_in_battle_frame(&s_aya);
    g_FieldPadPressed = 0;
    pe_re_stand_in_traits(0);
    assert(s_tabs == 0x3F && !pe_re_struggles(0x20));
    pe_re_stand_in_battle_frame(&s_aya);
    assert(!tries() && (s_aya.stateFlags & 0x40));
    s_aya.stateFlags |= 2u << 25;             /* her own failed tries count, as in PE */
    pe_re_stand_in_battle_frame(&s_aya);
    assert(tries() == 2);
    s_tabs = 0x3D;             /* not woken yet, in PE's own game: not ours to turn on */
    pe_re_stand_in_traits(0);
    assert(s_tabs == 0x3D);
    /* the time bar: quicker for one who is quick, unless the setting is off; as ever for the rest */
    pe_re_stand_in_hooks();
    assert(grows(40) == 40);
    pe_re_stand_in_traits(RE_STAND_IN_NO_POWERS | RE_STAND_IN_SLIPS_AWAY);
    assert(grows(40) == 40);
    pe_re_stand_in_traits(RE_STAND_IN_QUICK);
    assert(grows(40) == 60 && grows(24) == 36 && !grows(0));        /* slowed, she is still the quicker */
    *pe_re_stand_in_quick() = 0;
    assert(grows(40) == 40);
    puts("ok: no powers and an easy way out while somebody else is played");
    return 0;
}
