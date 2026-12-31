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
#include "pe_re_finesse_menu_pe1.h"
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
    pe_re_aim_act_as(&a, &k_rule, 0);
    assert(a.steady == 0 && pe_re_aim_hit(&a, 37) == 74 && pe_re_aim_hit(&a, 0) == 0);
    assert(pe_re_aim_hit(&a, 5) == 10);                            /* every hit of the act (pellets) */
    pe_re_aim_done(&a);
    assert(pe_re_aim_hit(&a, 37) == 37);
    pe_re_aim_act_as(&a, &k_rule, 0);                                     /* acting at once: as usual */
    assert(pe_re_aim_hit(&a, 37) == 37);
    PeReAim b = {0};
    for (int k = 0; k < 100; k++) pe_re_aim_step(&b, NULL, 1, 0);  /* no rule: none */
    pe_re_aim_act_as(&b, NULL, 0);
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

/* Steady first: a rule with a menu entry keeps the P.E. tab for it, the entry shows alone and only once she's steady,
 * costs nothing, and only it takes the aim; it goes as a plain shot */
static const PeReFinesseRule k_menu = {"Finesse", 60, 200, 8, 20, 1000, 70, 200, "Aimed Shot", "Steady: twice the damage."};

static void test_menu(void) {
    PeReAim a = {0};
    assert(pe_re_aim_by_menu(&k_menu) && !pe_re_aim_by_menu(&k_rule) && !pe_re_aim_by_menu(NULL));
    for (int k = 0; k < 60; k++) pe_re_aim_step(&a, &k_menu, 1, 0);
    assert(pe_re_aim_ready(&a, &k_menu));
    pe_re_aim_act_as(&a, &k_menu, 0);                              /* a plain shot: no bonus, and the aim is spent */
    assert(a.steady == 0 && pe_re_aim_hit(&a, 40) == 40 && !pe_re_aim_ready(&a, &k_menu));
    for (int k = 0; k < 60; k++) pe_re_aim_step(&a, &k_menu, 1, 0);
    pe_re_aim_act_as(&a, &k_menu, 1);
    assert(pe_re_aim_hit(&a, 40) == 80);

    /* the host: without the game's menu parts the entry is left out and every shot takes the aim, as before */
    FieldActor aya = {0};
    Combatant her = {0};
    her.curHP = 100, her.atb = 0x2328;
    s_tabs = 0x3F;
    pe_re_stand_in_menu_on(0);
    pe_re_stand_in_finesse(&k_menu);
    pe_re_stand_in_traits(RE_STAND_IN_NO_POWERS);
    assert(s_tabs == 0x3D && !pe_re_stand_in_menu_rule());
    short packed[4] = {0, 1, 2, 3};
    int count = 4, cost = 9, on = 1;
    assert(!pe_re_finesse_menu_list(packed, &count) && count == 4 && !pe_re_finesse_menu_cost(6, &cost));
    for (int k = 0; k < 70; k++) pe_re_stand_in_finesse_frame(&aya, &her, 1, 1.0);
    pe_re_stand_in_acts(1);
    assert(pe_re_stand_in_aimed(40) == 80);
    pe_re_stand_in_acts(0);

    /* with them: the tab stays for her Finesse */
    pe_re_stand_in_menu_on(1);
    assert(s_tabs == 0x3F && pe_re_stand_in_menu_rule() == &k_menu);
    assert(pe_re_finesse_menu_list(packed, &count) && count == 1 && packed[0] == PE_RE_FINESSE_CARRIER);
    assert(pe_re_finesse_menu_cost(PE_RE_FINESSE_CARRIER, &cost) && cost == 0 && !pe_re_finesse_menu_cost(0, &cost));
    assert(!strcmp(pe_re_finesse_menu_text(8, PE_RE_FINESSE_NAMES + PE_RE_FINESSE_CARRIER), "Aimed Shot"));
    assert(!strcmp(pe_re_finesse_menu_text(12, PE_RE_FINESSE_NAMES + PE_RE_FINESSE_CARRIER), k_menu.aim_about));
    assert(!pe_re_finesse_menu_text(8, PE_RE_FINESSE_NAMES) && !strcmp(pe_re_finesse_menu_tab(PE_RE_FINESSE_TAB), "Finesse"));
    assert(!pe_re_finesse_menu_tab(0));
    pe_re_stand_in_finesse_frame(&aya, &her, 1, 1.0);
    on = 1;
    pe_re_finesse_menu_available(PE_RE_FINESSE_CARRIER, 1, &on);
    assert(!on);                                                    /* not steady yet: dimmed */
    for (int k = 0; k < 70; k++) pe_re_stand_in_finesse_frame(&aya, &her, 1, 1.0);
    on = 1, pe_re_finesse_menu_available(PE_RE_FINESSE_CARRIER, 1, &on);
    assert(on);
    on = 0, pe_re_finesse_menu_available(PE_RE_FINESSE_CARRIER, 1, &on);
    assert(!on);                                                    /* the game's no (no gun, no shots) stands */
    on = 1, pe_re_finesse_menu_available(PE_RE_FINESSE_CARRIER, 0, &on);
    assert(!on);                                                    /* not outside a fight */
    on = 1, pe_re_finesse_menu_available(0, 1, &on);
    assert(!on);                                                    /* nor any other power */
    /* a plain shot now: no bonus, the aim is spent */
    pe_re_stand_in_acts(1);
    assert(pe_re_stand_in_aimed(40) == 40);
    pe_re_stand_in_acts(0);
    for (int k = 0; k < 70; k++) pe_re_stand_in_finesse_frame(&aya, &her, 1, 1.0);
    /* the entry, queued as the power on her target, becomes a plain shot she must set going herself */
    short queue[3] = {0x183 + PE_RE_FINESSE_CARRIER, 0, 0};
    int dispatch = 0;
    assert(pe_re_finesse_menu_commit(queue, 1, &dispatch) && queue[0] == 1 && dispatch);
    short mixed[2] = {1, 0x183 + PE_RE_FINESSE_CARRIER};
    assert(pe_re_finesse_menu_commit(mixed, 2, &dispatch) && mixed[1] == 1 && !dispatch);
    short other[1] = {0x183};
    assert(!pe_re_finesse_menu_commit(other, 1, &dispatch) && other[0] == 0x183 && !dispatch);
    pe_re_stand_in_menu_shot();
    pe_re_stand_in_acts(1);
    assert(pe_re_stand_in_aimed(40) == 80);
    pe_re_stand_in_acts(0);
    /* Aya again: her own powers and tab */
    pe_re_stand_in_finesse(NULL);
    pe_re_stand_in_traits(0);
    count = 4;
    assert(s_tabs == 0x3F && !pe_re_finesse_menu_list(packed, &count) && count == 4);
    pe_re_stand_in_menu_on(0);
}

/* The signs: the shared colours, then the host's tint, "Dodged!" and the quiet mark, each with its switch */
static void test_signs(void) {
    uint8_t rgb[3];
    PeReAim a = {0};
    PeReSidestep st = {0};
    assert(pe_re_finesse_sign(&k_rule, &a, &st, 0, rgb) == PE_RE_SIGN_NONE && rgb[0] == 128 && rgb[2] == 128);
    for (int k = 0; k < 30; k++) pe_re_aim_step(&a, &k_rule, 1, 0);
    assert(pe_re_finesse_sign(&k_rule, &a, &st, 0, rgb) == PE_RE_SIGN_STEADYING);
    const uint8_t half[3] = {rgb[0], rgb[1], rgb[2]};
    assert(half[0] > 128 && half[2] < 128);                                 /* toward gold */
    for (int k = 0; k < 30; k++) pe_re_aim_step(&a, &k_rule, 1, 0);
    assert(pe_re_finesse_sign(&k_rule, &a, &st, 0, rgb) == PE_RE_SIGN_STEADY && rgb[0] > half[0]);
    uint8_t lo = 255, hi = 0;                                               /* it breathes */
    for (unsigned f = 0; f < 48; f++) {
        pe_re_finesse_sign(&k_rule, &a, &st, f, rgb);
        if (rgb[0] < lo) lo = rgb[0];
        if (rgb[0] > hi) hi = rgb[0];
    }
    assert(hi > lo && lo > half[0]);
    int move;
    pe_re_sidestep_step(&st, &k_rule, 1, 1, &move);                         /* the sidestep wins: pale */
    assert(pe_re_finesse_sign(&k_rule, &a, &st, 0, rgb) == PE_RE_SIGN_SIDESTEP && rgb[2] > rgb[0] && rgb[0] > 128);
    pe_re_aim_step(&a, &k_rule, 1, 1);                                      /* she moved: none */
    pe_re_sidestep_reset(&st);
    assert(pe_re_finesse_sign(&k_rule, &a, &st, 0, rgb) == PE_RE_SIGN_NONE);
    assert(pe_re_finesse_sign(NULL, &a, &st, 0, rgb) == PE_RE_SIGN_NONE);
    assert(pe_re_finesse_quiet(&k_rule) && !pe_re_finesse_quiet(NULL));
    const PeReFinesseRule loud = {"x", 60, 200, 8, 20, 1000, 0, 0};
    assert(!pe_re_finesse_quiet(&loud));

    FieldActor aya = {0};
    Combatant her = {0};
    her.curHP = 100, her.atb = 0x2328;
    pe_re_stand_in_finesse(NULL);
    assert(!pe_re_stand_in_tint(rgb) && !pe_re_stand_in_quiet_mark());
    pe_re_stand_in_finesse(&k_rule);
    assert(!pe_re_stand_in_tint(rgb));                                      /* no fight yet */
    for (int k = 0; k < 70; k++) pe_re_stand_in_finesse_frame(&aya, &her, 1, 1.0);
    assert(pe_re_stand_in_tint(rgb) && rgb[0] > 128);                       /* steady: gold */
    pe_re_finesse_signs()->aim = 0;
    assert(!pe_re_stand_in_tint(rgb));
    pe_re_finesse_signs()->aim = 1;
    int shown = 0;                                                          /* the fight is over: it goes */
    while (pe_re_stand_in_tint(rgb) && shown < 100) shown++;
    assert(shown < 10);
    g_FieldPadPressed = 0x2000;
    pe_re_stand_in_finesse_frame(&aya, &her, 1, 1.0);
    g_FieldPadPressed = 0;
    assert(pe_re_stand_in_dodging() && pe_re_stand_in_tint(rgb) && rgb[2] > rgb[0]);   /* pale */
    s_toasts = 0;
    pe_re_stand_in_dodged();
    pe_re_stand_in_dodged();
    assert(s_toasts == 1);                                                  /* "Dodged!" once a sidestep */
    pe_re_finesse_signs()->dodge = 0;
    assert(!pe_re_stand_in_tint(rgb));
    pe_re_finesse_signs()->dodge = 1;
    for (int k = 0; k < 40; k++) pe_re_stand_in_finesse_frame(&aya, &her, 1, 1.0);
    g_FieldPadPressed = 0x2000;                                             /* the next sidestep says it again */
    pe_re_stand_in_finesse_frame(&aya, &her, 1, 1.0);
    g_FieldPadPressed = 0;
    pe_re_stand_in_dodged();
    assert(s_toasts == 2);
    for (int k = 0; k < 10; k++) pe_re_stand_in_finesse_frame(&aya, &her, 1, 1.0);
    pe_re_stand_in_dodged();                                                /* not sidestepping: nothing */
    assert(s_toasts == 2);
    /* the quiet mark: while no one notices her, from the field's word alone */
    assert(!pe_re_stand_in_quiet_mark());
    pe_re_stand_in_unnoticed(1);
    assert(pe_re_stand_in_quiet_mark());
    pe_re_stand_in_unnoticed(0);
    assert(!pe_re_stand_in_quiet_mark());
    pe_re_stand_in_unnoticed(1);
    pe_re_finesse_signs()->quiet = 0;
    assert(!pe_re_stand_in_quiet_mark());
    pe_re_finesse_signs()->quiet = 1;
    shown = 0;                                                              /* the field stops: it goes */
    while (pe_re_stand_in_quiet_mark() && shown < 100) shown++;
    assert(shown < 10);
    pe_re_stand_in_finesse(&loud);
    pe_re_stand_in_unnoticed(1);
    assert(!pe_re_stand_in_quiet_mark());                                   /* no quiet steps: no mark */
    pe_re_stand_in_finesse(NULL);
}

/* Hardening: a fight's end takes what is left of her aim and sidestep with it, no sidestep while her act is under way
 * (and the act let go if its end never comes), and a rule with numbers out of range is refused */
static void test_hardening(void) {
    FieldActor aya = {0};
    Combatant her = {0};
    her.curHP = 100, her.atb = 0x2328;
    pe_re_stand_in_finesse(&k_rule);
    pe_re_stand_in_fight(1);
    g_FieldPadPressed = 0x2000;                                             /* a sidestep the fight's end cuts off */
    pe_re_stand_in_finesse_frame(&aya, &her, 1, 1.0);
    g_FieldPadPressed = 0;
    assert(pe_re_stand_in_dodging());
    pe_re_stand_in_fight(0);
    assert(!pe_re_stand_in_dodging());
    pe_re_stand_in_fight(1);
    const int z = aya.pos_z;
    pe_re_stand_in_finesse_frame(&aya, &her, 1, 1.0);
    assert(aya.pos_z == z && !pe_re_stand_in_dodging());                    /* the next fight doesn't slide her */
    for (int k = 0; k < 70; k++) pe_re_stand_in_finesse_frame(&aya, &her, 1, 1.0);
    pe_re_stand_in_acts(1);                                                 /* an aimed act the fight's end cuts off */
    assert(pe_re_stand_in_aimed(40) == 80);
    pe_re_stand_in_fight(0);
    pe_re_stand_in_fight(1);
    assert(pe_re_stand_in_aimed(40) == 40 && !pe_re_stand_in_aim_ready());
    /* her act under way: Square stays the game's, and a sidestep under way ends */
    for (int k = 0; k < 30; k++) pe_re_stand_in_finesse_frame(&aya, &her, 1, 1.0);
    g_FieldPadPressed = 0x2000;
    pe_re_stand_in_finesse_frame(&aya, &her, 1, 1.0);
    assert(pe_re_stand_in_dodging());
    g_FieldPadPressed = 0;
    pe_re_stand_in_acts(1);
    assert(!pe_re_stand_in_dodging());
    for (int k = 0; k < 30; k++) pe_re_stand_in_finesse_frame(&aya, &her, 1, 1.0);
    g_FieldPadPressed = 0x2000;
    pe_re_stand_in_finesse_frame(&aya, &her, 1, 1.0);
    assert((g_FieldPadPressed & 0x2000) && !pe_re_stand_in_dodging());
    pe_re_stand_in_acts(0);                                                 /* the act is over: Square is hers */
    pe_re_stand_in_finesse_frame(&aya, &her, 1, 1.0);
    assert(!(g_FieldPadPressed & 0x2000) && pe_re_stand_in_dodging());
    g_FieldPadPressed = 0;
    for (int k = 0; k < 40; k++) pe_re_stand_in_finesse_frame(&aya, &her, 1, 1.0);
    pe_re_stand_in_acts(1);                                                 /* an end that never comes */
    for (int k = 0; k < 600; k++) pe_re_stand_in_finesse_frame(&aya, &her, 1, 1.0);
    g_FieldPadPressed = 0x2000;
    pe_re_stand_in_finesse_frame(&aya, &her, 1, 1.0);
    assert(pe_re_stand_in_dodging());
    g_FieldPadPressed = 0;
    pe_re_stand_in_fight(0);
    pe_re_stand_in_finesse(NULL);

    /* the rule's numbers */
    char why[48];
    assert(pe_re_finesse_usable(&k_rule, why, sizeof why) == &k_rule && !why[0]);
    assert(pe_re_finesse_usable(&k_menu, NULL, 0) == &k_menu && !pe_re_finesse_usable(NULL, why, sizeof why));
    const PeReFinesseRule none = {"x", 0, 0, 0, 0, 0, 0, 0};                /* nothing at all: fine */
    assert(pe_re_finesse_usable(&none, why, sizeof why) == &none);
    const struct { PeReFinesseRule r; const char *why; } bad[] = {
        {{"x", -1, 200}, "aim_frames -1"},     {{"x", 601, 200}, "aim_frames 601"},
        {{"x", 60, 100}, "aim_most 100"},      {{"x", 60, 501}, "aim_most 501"},
        {{"x", 0, 0, -8}, "step_frames -8"},   {{"x", 0, 0, 61}, "step_frames 61"},
        {{"x", 0, 0, 8, -1}, "step_rest -1"},  {{"x", 0, 0, 8, 20, 5001}, "step_reach 5001"},
        {{"x", 0, 0, 8, 20, -1}, "step_reach -1"},
        {{"x", 0, 0, 0, 0, 0, 201}, "notice_reach 201"}, {{"x", 0, 0, 0, 0, 0, 70, -2}, "notice_slow -2"},
        {{"x", 0, 0, 0, 0, 0, 70, 1001}, "notice_slow 1001"},
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; i++) {
        assert(!pe_re_finesse_usable(&bad[i].r, why, sizeof why));
        if (strcmp(why, bad[i].why)) fprintf(stderr, "rule %zu: %s\n", i, why), assert(0);
    }
}

static unsigned tries(void) { return (unsigned)s_aya.stateFlags >> 25 & 7; }

int main(void) {
    test_aim();
    test_sidestep();
    test_notice();
    test_host();
    test_menu();
    test_signs();
    test_hardening();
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
