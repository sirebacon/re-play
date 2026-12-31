/* See pe_re_throw_pe1.h. */
#include "pe_re_throw_pe1.h"

#include <math.h>
#include <stdlib.h>

#include "pe1/battle_runtime.h"
#include "pe_game.h"
#include "pe_mod_api.h"
#include "pe_re_enemy_rules.h"
#include "pe_re_gesture.h"
#include "pe_re_stage.h"

#define STRIKE 0x200u           /* g_FieldPadPressed: the button that picks a target */
enum { FOES = 7, AT_FULL = 0x2328, TURNS_IN = 8 };        /* PE's full time bar; the throw's frames she turns to her target in */

static const PeReGesture *s_how;
static struct {
    int foe, on, turns, locked;                 /* its target, -1 none; under way */
} s = {.foe = -1};

void pe_re_throw_set(const PeReGesture *how) { s_how = how; }
int pe_re_throw_can(void) { return s_how != NULL; }
int pe_re_throw_busy(void) { return s.foe >= 0; }

static void stands_still(int on) {              /* the field's lock on her walking, if nobody had it */
    if (on && !(g_FieldMoveLock & 1)) g_FieldMoveLock |= 1, s.locked = 1;
    else if (!on && s.locked) g_FieldMoveLock &= ~1, s.locked = 0;
}
void pe_re_throw_over(void) {
    stands_still(0);
    s.foe = -1, s.on = 0;
}

int pe_re_throw_at(const void *object) {
    const int foe = s_how && s.foe < 0 ? pe_re_enemy_rules_foe_of(object) : -1;
    if (foe < 0 || pe_re_enemy_rules_walled(foe)) return 0;
    s.foe = foe, s.on = 0, s.turns = TURNS_IN;
    return 1;
}

static void turns_to(FieldActor *her, double x, double z) {
    const double dx = x - her->pos_x / 65536.0, dz = z - her->pos_z / 65536.0;
    if (!s.turns || (dx == 0 && dz == 0)) return;
    const int want = (int)lrint(atan2(dx, dz) * 2048 / 3.14159265358979) - 0x800;
    const int off = ((want - her->rot_y + 0x800) & 0xFFF) - 0x800;
    her->rot_y = (short)((her->rot_y + off / s.turns--) & 0xFFF);
}

void pe_re_throw_frame(int runs) {
    FieldActor *her = g_PlayerEntity;
    if (!runs || !her) return;
    double x, z;
    if (s.foe < 0) {                            /* with nobody to pick, PE's panel would only stop the fight */
        int picks = 0;
        for (int i = 0; i < FOES; i++) picks |= pe_re_enemy_rules_where(i, &x, &z) && !pe_re_enemy_rules_walled(i);
        if (!picks) g_FieldPadPressed &= ~STRIKE;
        return;
    }
    const int there = pe_re_enemy_rules_where(s.foe, &x, &z);
    if (!s.on) {
        Combatant *core = pe_aya_core();
        if (!there || !core || !pe_re_enemy_rules_player_free() || !pe_re_stage_stand_in_gesture(s_how)) {
            pe_re_throw_over();
            return;
        }
        s.on = 1;
        core->atb = 0;
        stands_still(1);
        pe_mod_log("pe_re_play", "battle: she throws at foe %d", s.foe);
    }
    if (there) turns_to(her, x, z), pe_re_stage_gesture_to(x, z);
    switch (pe_re_stage_gesture_state()) {
    case PE_RE_GESTURE_MEETS:
        if (!pe_re_enemy_rules_knock(s.foe)) pe_mod_log("pe_re_play", "battle: it does nothing to foe %d", s.foe);
        break;
    case PE_RE_GESTURE_BROKEN: {                /* something took hold of her before it left her hand: it still does */
        Combatant *core = pe_aya_core();
        if (core) core->atb = AT_FULL;
    }   /* fallthrough */
    case PE_RE_GESTURE_NONE: pe_re_throw_over(); break;
    default: break;
    }
}
