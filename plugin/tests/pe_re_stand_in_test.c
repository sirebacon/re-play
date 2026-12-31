/* PE's fights while somebody else is played (host-pe1/pe_re_stand_in_pe1.c): no powers, an easy way out, and her own
 * Finesse (pe_re_finesse.h): an aimed shot, a sidestep, and quiet steps in the field. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "pe1/battle_runtime.h"
#include "pe1/battle_status.h"
#include "pe1/field_actor.h"
#include "pe1/menu_inventory.h"
#include "pe_re_finesse.h"
#include "pe_re_stand_in_pe1.h"
#include "re_host.h"

static int s_tabs = 0x3F;
int Menu_GetItemContextFlag(void) { return s_tabs; }
int Menu_ClampRange(int value) { return s_tabs = value, 0; }
unsigned int g_FieldPadPressed;
static Combatant s_aya;
static int s_toasts;
void pe_toast(const char *text) { (void)text, s_toasts++; }
void pe_mod_log(const char *mod_id, const char *fmt, ...) { (void)mod_id, (void)fmt; }

static const PeReFinesseRule k_rule = {"Finesse", 60, 200, 8, 20, 1000, 70, 200};

/* The shared rule alone: aim builds only standing still with a turn ready, and the act takes it */
static void test_aim(void) {
    PeReAim a = {0};
    assert(pe_re_aim_step(&a, &k_rule, 0, 0) == 100);              /* no turn ready: nothing */
    for (int k = 0; k < 30; k++) pe_re_aim_step(&a, &k_rule, 1, 0);
    assert(pe_re_aim_percent(&k_rule, a.steady) == 150);           /* halfway */
    assert(pe_re_aim_step(&a, &k_rule, 1, 1) == 100);              /* a step: it starts again */
    for (int k = 0; k < 200; k++) pe_re_aim_step(&a, &k_rule, 1, 0);
    assert(a.steady == 60 && pe_re_aim_step(&a, &k_rule, 1, 0) == 200);
    pe_re_aim_act(&a, &k_rule);
    assert(a.steady == 0 && pe_re_aim_hit(&a, 37) == 74 && pe_re_aim_hit(&a, 0) == 0);
    assert(pe_re_aim_hit(&a, 5) == 10);                            /* every hit of the act (pellets) */
    pe_re_aim_done(&a);
    assert(pe_re_aim_hit(&a, 37) == 37);
    pe_re_aim_act(&a, &k_rule);                                     /* acting at once: as usual */
    assert(pe_re_aim_hit(&a, 37) == 37);
    PeReAim b = {0};
    for (int k = 0; k < 100; k++) pe_re_aim_step(&b, NULL, 1, 0);  /* no rule: none */
    pe_re_aim_act(&b, NULL);
    assert(pe_re_aim_hit(&b, 37) == 37);
}

static void test_sidestep(void) {
    PeReSidestep s = {0};
    int move = 1, total = 0, frames = 0;
    assert(!pe_re_sidestep_step(&s, &k_rule, 0, 1, &move) && move == 0);   /* no press */
    assert(!pe_re_sidestep_step(&s, &k_rule, 1, 0, &move));                 /* not free (held, struck) */
    while (pe_re_sidestep_step(&s, &k_rule, frames == 0, 1, &move)) {
        assert(pe_re_sidestep_dodging(&s) || frames == k_rule.step_frames - 1);
        total += move, frames++;
    }
    assert(frames == 8 && total == 1000 && !pe_re_sidestep_dodging(&s));
    int rest = 0;                                                            /* then a rest before the next */
    while (!pe_re_sidestep_step(&s, &k_rule, 1, 1, &move) && rest < 100) rest++;
    assert(rest + 1 == 20);                                             /* (the call that ended the loop was one) */
    pe_re_sidestep_reset(&s);
    pe_re_sidestep_step(&s, &k_rule, 1, 1, &move);                           /* knocked about mid-step: it ends */
    assert(pe_re_sidestep_dodging(&s));
    assert(!pe_re_sidestep_step(&s, &k_rule, 0, 0, &move) && !pe_re_sidestep_dodging(&s) && s.rest == 20);
    PeReSidestep n = {0};
    assert(!pe_re_sidestep_step(&n, NULL, 1, 1, &move));                     /* no rule: none */
}

static void test_notice(void) {
    assert(pe_re_finesse_notice_reach(&k_rule, 2400) == 1680 && pe_re_finesse_notice_ticks(&k_rule, 36) == 72);
    assert(pe_re_finesse_notice_reach(NULL, 2400) == 2400 && pe_re_finesse_notice_ticks(NULL, 36) == 36);
    const PeReFinesseRule loud = {"x", 60, 200, 0, 0, 0, 0, 0};
    assert(pe_re_finesse_notice_reach(&loud, 2400) == 2400 && pe_re_finesse_notice_ticks(&loud, 36) == 36);
}

/* In PE's fights: Square sidesteps her the way she faces and blows miss meanwhile; her aim builds standing with a
 * full ATB and her next act's hits do more */
static void test_host(void) {
    FieldActor aya = {0};
    Combatant her = {0};
    her.curHP = 100, her.atb = 0x2328;
    pe_re_stand_in_finesse(&k_rule);
    s_toasts = 0;
    pe_re_stand_in_finesse_frame(&aya, &her, 1, 1.0);
    assert(s_toasts == 1);                                         /* told once how it goes */
    for (int k = 0; k < 70; k++) pe_re_stand_in_finesse_frame(&aya, &her, 1, 1.0);
    assert(s_toasts == 2);                                         /* and once that her aim is steady */
    pe_re_stand_in_acts(1);
    assert(pe_re_stand_in_aimed(40) == 80 && pe_re_stand_in_aimed(40) == 80 && s_toasts == 3);
    pe_re_stand_in_acts(0);
    assert(pe_re_stand_in_aimed(40) == 40);
    /* the sidestep: rot_y 0 is +z */
    g_FieldPadPressed = 0x2000;
    pe_re_stand_in_finesse_frame(&aya, &her, 1, 1.0);
    assert(!(g_FieldPadPressed & 0x2000) && pe_re_stand_in_dodging() && aya.pos_z > 0 && aya.pos_x == 0);
    g_FieldPadPressed = 0;
    for (int k = 0; k < 10; k++) pe_re_stand_in_finesse_frame(&aya, &her, 1, 1.0);
    assert(!pe_re_stand_in_dodging() && aya.pos_z == 1000 * 65536);
    g_FieldPadPressed = 0x2000;                                    /* held or struck: Square stays the game's */
    pe_re_stand_in_finesse_frame(&aya, &her, 0, 1.0);
    assert((g_FieldPadPressed & 0x2000) && !pe_re_stand_in_dodging());
    g_FieldPadPressed = 0;
    /* Aya, or anyone without it: nothing changes */
    pe_re_stand_in_finesse(NULL);
    g_FieldPadPressed = 0x2000;
    pe_re_stand_in_finesse_frame(&aya, &her, 1, 1.0);
    assert((g_FieldPadPressed & 0x2000) && !pe_re_stand_in_dodging() && aya.pos_z == 1000 * 65536);
    pe_re_stand_in_acts(1);
    assert(pe_re_stand_in_aimed(40) == 40);
    g_FieldPadPressed = 0;
}

static unsigned tries(void) { return (unsigned)s_aya.stateFlags >> 25 & 7; }

int main(void) {
    test_aim();
    test_sidestep();
    test_notice();
    test_host();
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
    puts("ok: no powers, an easy way out and Finesse while somebody else is played");
    return 0;
}
