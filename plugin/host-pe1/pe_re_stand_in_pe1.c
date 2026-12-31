/* What is different in PE's fights while somebody else is played (pe_re_stand_in_pe1.h). */
#include "pe_re_stand_in_pe1.h"

#include "pe1/battle_runtime.h"
#include "pe1/battle_status.h"
#include "pe1/field_actor.h"
#include "pe1/menu_inventory.h"
#include "pe1/pad_state.h"
#include "pe_mod_api.h"
#include "pe_re_finesse.h"
#include "re_host.h"

#include <math.h>
#include <stdio.h>

#define POWERS 0x02             /* Menu_GetItemContextFlag: the P.E. tab and gauge. Off until Aya's powers wake, in PE's own story */
#define TRIES_AT 25             /* Combatant.stateFlags: how often the escape failed, in 3 bits; at 5 it can't (Battle_RollEscapeChance) */
#define TRIES_SURE 5u
/* One press, of any button, goes on struggling for so many frames, and counts for so many in each: a zombie's hold (148, less 2 a frame and
 * 5 a press) is then over before its first bite, if she presses at once */
#define PRESS_LASTS 45
#define PRESS_COUNTS 3

static unsigned s_traits;
static int s_left, s_tries_ours, s_stripped, s_menu_on;
static const PeReFinesseRule *s_finesse;

/* Her Finesse has its menu entry: the rule names one, and the host's menu is there to show it */
static int by_menu(void) { return s_menu_on && pe_re_aim_by_menu(s_finesse); }

/* One with no powers loses the P.E. tab, unless her Finesse has a menu entry: it takes the tab's place
 * (pe_re_finesse_menu_pe1.c) */
void pe_re_stand_in_traits(unsigned traits) {
    const int tabs = Menu_GetItemContextFlag();
    const int strip = (traits & RE_STAND_IN_NO_POWERS) && !by_menu();
    const int want = strip ? tabs & ~POWERS : s_stripped ? tabs | POWERS : tabs;
    if (want != tabs) Menu_ClampRange(want);
    s_stripped = strip;
    if (traits != s_traits) s_left = 0;
    s_traits = traits;
}

int pe_re_stand_in_own_things(void) { return (s_traits & RE_STAND_IN_OWN_THINGS) != 0; }
int pe_re_stand_in_powerless(void) { return (s_traits & RE_STAND_IN_NO_POWERS) != 0; }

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

/* ---- Finesse ---- */

#define AT_FULL 0x2328          /* Combatant.atb: her turn is ready (Battle_Update's limit) */
#define DODGE 0x2000u           /* the sidestep: Square, as the game maps the pad (Boot_BuildRenderFlagTable); PE's fights
                                 * use it for nothing while she is free */
#define MOD_ID "pe_re_play"

static PeReAim s_aim;
static PeReSidestep s_step;
static int s_last_x, s_last_z, s_placed, s_told, s_steady_said, s_hit_said, s_menu_shot;
/* The signs (pe_re_stand_in_pe1.h): their switches, and how many more frames each may show without word from her
 * fight or the field (they stop coming when either is over) */
enum { SIGN_LASTS = 6 };
static int s_tint_left, s_quiet_left, s_unnoticed, s_dodged_said;
static unsigned s_frames;
/* Her act is under way (pe_re_stand_in_acts): no sidestep then, so she isn't slid about mid-shot. Should the game's end of
 * the act never come, it is let go after so many frames */
enum { ACT_LASTS = 600 };
static int s_acting;

/* What one fight leaves goes with it: a sidestep under way, an aim, an act the fight's end cut off */
static void fight_clear(void) {
    s_aim = (PeReAim){0};
    pe_re_aim_done(&s_aim);
    pe_re_sidestep_reset(&s_step);
    s_placed = s_steady_said = s_hit_said = s_menu_shot = s_acting = s_dodged_said = s_tint_left = 0;
}

void pe_re_stand_in_finesse(const PeReFinesseRule *rule) {
    if (rule == s_finesse) return;
    s_finesse = rule;
    fight_clear();
    s_told = s_quiet_left = s_unnoticed = 0;
    pe_re_stand_in_traits(s_traits);
}

const PeReFinesseRule *pe_re_stand_in_menu_rule(void) { return by_menu() ? s_finesse : NULL; }
void pe_re_stand_in_menu_on(int on) {
    s_menu_on = on != 0;
    pe_re_stand_in_traits(s_traits);
}
int pe_re_stand_in_aim_ready(void) { return pe_re_aim_ready(&s_aim, s_finesse); }
void pe_re_stand_in_menu_shot(void) { if (by_menu()) s_menu_shot = 1; }

void pe_re_stand_in_finesse_frame(FieldActor *aya, Combatant *her, int free, double per) {
    const PeReFinesseRule *r = s_finesse;
    if (!r || !aya || !her) return;
    if (!s_told) {
        char line[160];
        if (by_menu())
            snprintf(line, sizeof line, "%s: stand still with a full ATB to steady the aim, then pick %s. Square to sidestep.",
                     r->name ? r->name : "Finesse", r->aim_menu);
        else
            snprintf(line, sizeof line, "%s: stand still with a full ATB to steady the aim. Square to sidestep.",
                     r->name ? r->name : "Finesse");
        if (r->aim_frames > 0 || r->step_frames > 0) pe_toast(line);
        s_told = 1;
    }
    const int moved = s_placed && (aya->pos_x != s_last_x || aya->pos_z != s_last_z);
    const int ready = her->curHP > 0 && her->atb >= AT_FULL;
    const int percent = pe_re_aim_step(&s_aim, r, ready, moved || pe_re_sidestep_dodging(&s_step));
    if (percent < (r->aim_most > 100 ? r->aim_most : 101)) s_steady_said = 0;
    else if (!s_steady_said) {
        char line[96];
        if (by_menu()) snprintf(line, sizeof line, "Steady aim: %s is ready.", r->aim_menu);
        else snprintf(line, sizeof line, "Steady aim.");
        s_steady_said = 1, pe_toast(line);
    }
    if (s_acting > 0 && --s_acting == 0) pe_mod_log(MOD_ID, "battle: her act never ended; sidestep free again");
    const int press = (g_FieldPadPressed & DODGE) != 0 && !s_acting;
    int move = 0;
    if (pe_re_sidestep_step(&s_step, r, press && free, free && her->curHP > 0, &move) && move && per > 0) {
        if (press) g_FieldPadPressed &= ~DODGE;
        const double a = (aya->rot_y & 0xFFF) * 2 * acos(-1.0) / 4096.0, v = move / per;
        aya->pos_x += (int)lround(sin(a) * v * 65536), aya->pos_z += (int)lround(cos(a) * v * 65536);
    }
    s_last_x = aya->pos_x, s_last_z = aya->pos_z, s_placed = 1;
    if (!pe_re_sidestep_dodging(&s_step)) s_dodged_said = 0;
    s_frames++, s_tint_left = SIGN_LASTS;
}

int pe_re_stand_in_dodging(void) { return s_finesse && pe_re_sidestep_dodging(&s_step); }

int pe_re_stand_in_aimed(int damage) {
    if (!s_finesse) return damage;
    const int d = pe_re_aim_hit(&s_aim, damage);
    if (d != damage) {
        pe_mod_log(MOD_ID, "battle: aimed shot, %d for %d (%d%%)", d, damage, s_aim.spent);
        if (!s_hit_said) s_hit_said = 1, pe_toast("Aimed shot!");
    }
    return d;
}

void pe_re_stand_in_acts(int starts) {
    if (!s_finesse) return;
    if (starts) {
        pe_re_aim_act_as(&s_aim, s_finesse, by_menu() ? s_menu_shot : 1);   /* no menu: every shot takes the aim */
        s_hit_said = 0, s_acting = ACT_LASTS;
        pe_re_sidestep_reset(&s_step);                                     /* acting ends a sidestep */
    } else {
        pe_re_aim_done(&s_aim);
        s_acting = 0;
    }
    s_menu_shot = 0;
    s_steady_said = 0;
}

void pe_re_stand_in_fight(int on) {
    (void)on;
    fight_clear();
}

/* ---- signs ---- */

int pe_re_stand_in_tint(uint8_t rgb[3]) {
    if (!s_finesse || s_tint_left <= 0) return 0;
    s_tint_left--;
    uint8_t tint[3];
    const PeReSign sign = pe_re_finesse_sign(s_finesse, &s_aim, &s_step, s_frames, tint);
    const PeReFinesseSigns *want = pe_re_finesse_signs();
    const int on = sign == PE_RE_SIGN_SIDESTEP ? want->dodge : sign != PE_RE_SIGN_NONE ? want->aim : 0;
    if (!on) return 0;
    if (rgb) rgb[0] = tint[0], rgb[1] = tint[1], rgb[2] = tint[2];
    return 1;
}

void pe_re_stand_in_dodged(void) {
    if (!s_finesse || s_dodged_said || !pe_re_sidestep_dodging(&s_step)) return;
    s_dodged_said = 1;
    pe_mod_log(MOD_ID, "battle: a blow misses her sidestep");
    if (pe_re_finesse_signs()->dodge) pe_toast("Dodged!");
}

void pe_re_stand_in_unnoticed(int unnoticed) {
    s_unnoticed = unnoticed != 0, s_quiet_left = SIGN_LASTS;
}

int pe_re_stand_in_quiet_mark(void) {
    if (s_quiet_left <= 0) return 0;
    s_quiet_left--;
    return pe_re_finesse_signs()->quiet && s_finesse && pe_re_finesse_quiet(s_finesse) && s_unnoticed;
}
