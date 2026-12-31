/* What is different in PE's fights while somebody else is played (pe_re_stand_in_pe1.h). */
#include "pe_re_stand_in_pe1.h"

#include "pe1/battle_runtime.h"
#include "pe1/battle_status.h"
#include "pe1/menu_inventory.h"
#include "pe_hooks.h"
#include "pe_mod_api.h"
#include "re_host.h"

#define POWERS 0x02             /* Menu_GetItemContextFlag: the P.E. tab and gauge. Off until Aya's powers wake, in PE's own story */
#define TRIES_AT 25             /* Combatant.stateFlags: how often the escape failed, in 3 bits; at 5 it can't (Battle_RollEscapeChance) */
#define TRIES_SURE 5u
/* One press, of any button, goes on struggling for so many frames, and counts for so many in each: a zombie's hold (148, less 2 a frame and
 * 5 a press) is then over before its first bite, if she presses at once */
#define PRESS_LASTS 45
#define PRESS_COUNTS 3

static unsigned s_traits;
static int s_quick = 1;
static int s_left, s_tries_ours;

void pe_re_stand_in_traits(unsigned traits) {
    const int tabs = Menu_GetItemContextFlag();
    const int want = traits & RE_STAND_IN_NO_POWERS ? tabs & ~POWERS : s_traits & RE_STAND_IN_NO_POWERS ? tabs | POWERS : tabs;
    if (want != tabs) Menu_ClampRange(want);
    if (traits != s_traits) s_left = 0;
    s_traits = traits;
}

int pe_re_stand_in_own_things(void) { return (s_traits & RE_STAND_IN_OWN_THINGS) != 0; }
int pe_re_stand_in_powerless(void) { return (s_traits & RE_STAND_IN_NO_POWERS) != 0; }

int *pe_re_stand_in_quick(void) { return &s_quick; }

/* What the time bar grows by in this frame, her speed and what slows or hastens her already in it: half as much again */
static int on_charge(void *ctx, void *user) {
    const PeHookAtCharge *q = ctx;
    (void)user;
    if (s_quick && s_traits & RE_STAND_IN_QUICK && q && q->increment && *q->increment > 0) *q->increment += *q->increment / 2;
    return 0;
}

void pe_re_stand_in_hooks(void) { pe_hook_add(PE_HOOK_AT_CHARGE, on_charge, NULL, PE_PRIORITY_NORMAL, "pe_re_play"); }

void pe_re_stand_in_battle_frame(Combatant *her) {
    const int slips = (s_traits & RE_STAND_IN_SLIPS_AWAY) != 0;
    /* the enemies nobody runs from still say so: that is asked before this is. Aya starts from none again */
    if (her && (slips || s_tries_ours))
        her->stateFlags = (her->stateFlags & ~(7u << TRIES_AT)) | (slips ? TRIES_SURE << TRIES_AT : 0);
    s_tries_ours = slips;
    if (!slips) return;
    if (s_left > 0) s_left--;
    if (g_FieldPadPressed) s_left = PRESS_LASTS;
}

int pe_re_struggles(uint32_t keys) {
    if (s_left > 0) return PRESS_COUNTS;
    return (g_FieldPadPressed & keys) != 0;
}
