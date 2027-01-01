/* RE2's game pack (pe_re_game_pack.h): its rule tables and what it does its own way. RE-Play's own
 * code, written to RE2's behaviour; the numbers and where they come from are noted beside each. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_re_diedemo_re2.h"
#include "pe_re_aside.h"
#include "pe_re_game_re2.h"
#include "pe_enemy_mr_x_re2.h"
#include "pe_re_solid.h"
#include "pe_re_drops.h"
#include "pe_re_battle_rules.h"
#include "pe_re_computer.h"
#include "pe_re_feedback.h"
#include "pe_re_item_rules.h"
#include "pe_re_map.h"
#include "pe_re_objects.h"
#include "pe_re_question.h"
#include "pe_re_reach.h"
#include "pe_re_repaint_re2.h"
#include "pe_re_reaction.h"
#include "pe_re_rules.h"
#include "pe_re_scd.h"
#include "pe_re_skip.h"
#include "pe_re_tank.h"
#include "pe_re_tuning.h"
#include "re_encounter_rooms.h"
#include "re_host.h"

/* Map_o_flg: this floor's map can be turned to (St_room_set), and whether the room still has items. */
static void re2_room_frame(PeReSession *s) {
    pe_re2_holes_after(s);
    const int bit = pe_re2_map_bit(s->stage, s->room);
    pe_re_flag_set(&s->progress.flags, PE_RE_FG_MAP_OPENED, (unsigned)pe_re_map_page(s), 1);
    if (bit >= 0) pe_re2_room_left_set(&s->progress.flags, (unsigned)bit, pe_re_pickups_left(s->logic, &s->run, &s->progress) > 0);
}

/* St_map_hint's pages (SCE2.C, the scripts of 3-01, 3-04, 3-07, 3-0B and 6-03): the hint's number is St.dm00,
 * St_init_map_rooms picks the page (Map_no) by it and St_disp_map_rooms blinks room St_room_tbl[dm00] of it
 * (ST_SUB00.C). Which stage each room is of is RE-Play's own reading of Check_map_no (pe_re_map_page), for its
 * name: each is the only stage whose room of that number is on that page. */
static const PeReMapHint k_re2_map_hint[] = {
    {5, 1, 0x16},                                          /* dm00 0: page 5, 2-16 */
    {3, 0, 0x0A},                                          /* 1: page 3, 1-0A */
    {5, 1, 0x1A},                                          /* 2: page 5, 2-1A */
    {16, 5, 0x07},                                         /* 3: page 16, 6-07 */
    {3, 0, 0x08},                                          /* 4: page 3, 1-08 */
};
static const PeReMapHints k_re2_hint_maps = {sizeof k_re2_map_hint / sizeof k_re2_map_hint[0], k_re2_map_hint};

/* RE2's partner is enemy code, not room script: in scenario B Sherry collapses in 5-05 (its scene sets
 * Common 0x6D; "She's unconscious...") and lies there, placed as type 0x4F, until Claire comes back
 * for her (Common 0x78). No script clears STAT_SUB_PLAYER (status bit 3) for that, and the lab's lift
 * (6-01) won't run while it's set, so it's kept off here for that stretch. (Inferred from the scripts:
 * the 0x4F enemy's code isn't in the bio2-ds sources read.) */
#define RE2_COMMON 4                                       /* Common_flg's group */
static void re2_partner_tick(PeReSession *s) {
    PeReFlags *f = &s->progress.flags;
    if (!pe_re_flag(f, PE_RE_FG_STATUS, 1)) return;
    if (pe_re_flag(f, RE2_COMMON, 0x6D) && !pe_re_flag(f, RE2_COMMON, 0x78)) pe_re_flag_set(f, PE_RE_FG_STATUS, 3, 0);
}

static int re2_is_extra_run(const PeReFlags *f) { return pe_re_flag(f, PE_RE_FG_STATUS, 6) != 0; }

/* STATUS.C St_chenge_pl / init_item_tbl_Ada: what Ada (0x0E) and Sherry (0x0F) have, eight slots each. Ada holds her
 * handgun; EM41 and EM45 are the two as others see them. */
static const PeReHeld k_ada[] = {{0x14, 45}, {0x23, 1}, {0x57, 15}}, k_sherry[] = {{0x23, 1}, {0x31, 1}};
/* neither has Aya's powers, and both slip away from what is after them (RE-Play's own rule: RE2 has no such fights).
 * They have only their own things. What they wear is RE-Play's own too: nobody wears armour in RE2, and PE's fights count on
 * it. Sherry has no weapon, there or here: she gets away */
#define RE2_OTHERS (RE_STAND_IN_NO_POWERS | RE_STAND_IN_SLIPS_AWAY)
/* ST_SUB04.C St_init_disp_face: the second face of the status screen, Ada's on one disc and Sherry's on the other. Its
 * Face_subchar_tbl has the face itself in one piece, below the plate with the name; St_disp_face draws the two
 * in CLUT row 0x1E6, the picture's third. */
/* The sewer room Sherry comes down into alone, with dogs or the dead about her */
static const uint16_t k_sherry_met_in[] = {0x205, 0xFFFF};
#define OTHERS_FACE {2, 44, 214, 39, 40}
static const PeReSubPlayer k_sub_players[] = {
    {0x0E, "Ada", "player/ada", 0x41, {0x03, 13, 0x14, 0, {0}}, k_ada, 3, 8, RE2_OTHERS | RE_STAND_IN_OWN_THINGS | RE_STAND_IN_QUICK, "status/st0", OTHERS_FACE,
     "Silk Vest", "Thin Armor Hidden by Her Dress", NULL, NULL, NULL, NULL, NULL},
    {0x0F, "Sherry", "player/sherry", 0x45, {0}, k_sherry, 2, 8, RE2_OTHERS | RE_STAND_IN_OWN_THINGS, "status/st1", OTHERS_FACE,
     "School Uniform", "Not Made for This", "Brave Face", "All She Has Right Now", &k_re2_sherry_throw, k_sherry_met_in, &k_re2_sherry_duck},
};
/* EM50 to EM5F are Leon (even) and Claire (odd), dressed for each scene; the one who isn't played is really there */
static int re2_player_kind(unsigned player, unsigned kind) { return kind >= 0x50 && kind <= 0x5F && (kind & 1) == (player & 1); }

/* What he starts with (STATUS.C init_item_tbl_Leon's third set, "Hunk"), the handgun in hand. */
static void hunk_kit(PeReProgress *p) {
    static const PeReOwnedWeapon k_guns[] = {{0x02, 18, 0x14, 0}, {0x07, 5, 0x15, 0}, {0x05, 8, 0x16, 0}};
    static const PeReHeld k_items[] = {{0x14, 150}, {0x15, 15}, {0x16, 8}, {0x2B, 1}, {0x2B, 1}};
    memcpy(p->weapons, k_guns, sizeof k_guns);
    p->equipped_weapon = k_guns[0].item;
    for (size_t i = 0; i < sizeof k_items / sizeof *k_items; i++) pe_re_give(p, k_items[i].item, k_items[i].count);
}

/* The 4th Survivor: HUNK's run, as Title_game_init sets it up. */
static int re2_extra_scenario(PeReSession *s, const char *store, char *why, size_t n) {
    pe_re_flag_set(&s->progress.flags, 0, 0x1C, 1);        /* SYS_TIMER (System_flg 1 << 3: script bit 0x1C) */
    pe_re_flag_set(&s->progress.flags, PE_RE_FG_STATUS, 6, 1);   /* STAT_SPECIAL_RUN (1 << 25) */
    s->player_id = 12;                                     /* HUNK (To-fu: 13) */
    hunk_kit(&s->progress);
    free(s->logic), s->logic = NULL;                       /* his first room instead: 3-04, as Title_game_init puts him */
    memset(s->progress.flags.bits[PE_RE_FG_MAP], 0, sizeof s->progress.flags.bits[PE_RE_FG_MAP]);
    int16_t *w = s->progress.flags.work;
    w[PE_RE_WORK_STAGE] = 2, w[PE_RE_WORK_ROOM] = 4, w[PE_RE_WORK_CUT] = 3;
    return pe_re_session_enter(s, store, 2, 4, 3, -0x1CFF, -0x5FAC, pe_re_facing_of(0x800), why, n);
}

/* Easy's hint file, there from the start of scenario A (STATUS.C: File_tag_bk[0]). */
static void give_hints(PeReSession *s) {
    if (!pe_re_flag(&s->progress.flags, PE_RE_FG_STATUS, 1))
        pe_re_give(&s->progress, s->player ? PE_RE2_HINTS_CLAIRE : PE_RE2_HINTS_LEON, 1);
}

/* The title's kits (RE2's item numbers). */
static void re2_new_game_kit(PeReSession *s, unsigned mode) {
    PeReProgress *p = &s->progress;
    if (!(mode & PE_RE_MODE_ARRANGE)) {
        if (mode & PE_RE_MODE_EASY) {
            pe_re_give(p, 0x14, 120);                      /* Item_work[3]: handgun bullets */
            for (int i = 0; i < 3; i++) pe_re_box_add(p, PE_RE2_FIRST_AID_SPRAY, 1);   /* Item_boxwork[1-3]: first aid sprays */
            give_hints(s);
        } else {
            /* RE-Play: 18 handgun bullets, Leon's own starting load, on top of the 12 PE starts Aya with. They
             * join her reserve with the first room up (pe_re_move_ammo). */
            pe_re_give(p, 0x14, 18);
        }
        /* RE-Play: the scenario's own handgun waits in the first box with RE2's starting load
         * (init_item_tbl_Leon 18, Claire's 13); Aya's handgun stays in hand. Arrange has it already. */
        if (s->player) pe_re_box_add(p, 0x03, 13);
        else pe_re_box_add(p, 0x02, 18);
        return;
    }
    /* Arrange (STATUS.C): Item_work[0-1] the SMG with 0xFF rounds, endless, in hand; the easy
     * bullets go */
    p->weapons[0] = (PeReOwnedWeapon){0x0F, 0xFF, 0x1B};
    p->equipped_weapon = 0x0F;
    pe_re_box_add(p, 0x12, 0xFF);                          /* Item_boxwork[0]: the Gatling Gun, 0xFF */
    for (int i = 0; i < 3; i++) pe_re_box_add(p, PE_RE2_FIRST_AID_SPRAY, 1); /* [1-3]: Easy's first aid sprays */
    pe_re_box_add(p, 0x11, 0xFF);                          /* [4]: the Rocket Launcher, 0xFF: endless */
    pe_re_box_add(p, 0x01, 1);                             /* knife */
    if (s->player) pe_re_box_add(p, 0x03, 13);             /* Claire's handgun */
    else pe_re_box_add(p, 0x02, 18);                       /* Leon's */
    pe_re_box_add(p, 0x14, 120);
    give_hints(s);
}

/* Every RE2 weapon the host has a gun for (its table: pe_re_gear_re2.c), loaded with Item_max's rounds; the
 * grenade launcher with the 6 it's found with, as its Item_max is a stack's. The Rocket Launcher and the
 * Gatling Gun are endless, as in the arrange game's box. The knife isn't a gun: it stays in
 * the box. The strongest first, as a bag with little room takes them in this order. */
static const PeReHeld k_re2_all_weapons[] = {
    {0x12, 0xFF}, {0x11, 0xFF}, {0x09, 6}, {0x0F, 100}, {0x0E, 100}, {0x0C, 18}, {0x06, 8}, {0x08, 7},
    {0x04, 18}, {0x05, 8}, {0x07, 5}, {0x02, 18}, {0x03, 13}, {0x01, 1},
};

/* Average easy / normal life of each EMxx Init's SYS_ALT_DATA_SET tables (the US game's). */
static int re2_easy_life_percent(unsigned kind) {
    if (kind >= 0x10 && kind <= 0x1F) return 72;           /* EM10: zombies */
    switch (kind) {
    case 0x20: return 74;                                  /* EM20: dog */
    case 0x22: return 84;                                  /* EM22: licker */
    case 0x24: return 118;                                 /* EM24: its US easy table is the higher one */
    case 0x25: return 70;                                  /* EM25: spider */
    case 0x28: return 75;                                  /* EM28: G adult, 450 of 600 */
    case 0x2A: return 78;                                  /* EM2A: Mr. X */
    case 0x2E: return 81;                                  /* EM2E: ivy */
    case 0x30: return 80;                                  /* EM30: G1, 400 of 500 */
    case 0x31: return 86;                                  /* EM31: G2, 600 of 700 */
    case 0x33: return 83;                                  /* EM33: G3, 750 of 900 */
    case 0x34: return 90;                                  /* EM34: 900 of 1000 */
    case 0x36: return 67;                                  /* EM36: G5, 400 of 600 */
    case 0x3A: return 67;                                  /* EM3A: moth, 100 of 150 */
    default: return 100;
    }
}

static double re2_walk_speed(const PeReEnemyPlacement *e, int zombie_mode) {
    if (e->kind == 0x2A && !(e->behaviour & 0x4000)) return 32;   /* EM2A: Mr. X walks to her in the room */
    if (!pe_re2_ground_pursuit_kind(e->kind)) return 0;
    return e->kind == 0x20 ? 62 : e->kind == 0x22 || e->kind == 0x24 ? 44 : e->kind == 0x25 ? 54 :
           pe_re2_ivy(e->kind) ? 26 : zombie_mode == PE_RE_ZOMBIE_CRAWL ? 12 : 22;
}

static int re2_picks_locks(const PeReSession *s) { return s->player == 1; }   /* Claire's lockpick */

static int re2_alligator(const PeReSession *s, unsigned slot) {
    return s->stage == 3 && s->room == 0x0a && slot == 0 &&
           s->run.works[2][0] && s->run.works[2][PE_RE_MEMBER_ID] == 0x23 && !s->run.em_dead[0];
}

static int re2_final_boss(const PeReSession *s, unsigned slot) {   /* the Tyrant on the train platform */
    return s->stage == 6 && s->room == 2 && slot == 0 &&
           s->run.works[2][0] && s->run.works[2][PE_RE_MEMBER_ID] == 0x2b && !s->run.em_dead[0];
}

/* The room scripts release these bosses from their parked state before the battle starts. See the
 * enemy stand-ins in pe_re_scd.c. */
static int re2_ready_boss(const PeReSession *s) {
    const int alligator = s->stage == 3 && s->room == 0x0a;
    const int sewer = s->stage == 4 && s->room == 9;
    const int lift = s->stage == 5 && s->room == 0x17;
    const int tyrant = s->stage == 6 && s->room == 2;
    const int train = s->stage == 6 && s->room == 4;
    const int birkin = s->stage == 2 && (s->room == 3 || s->room == 9);
    if (!alligator && !sewer && !lift && !tyrant && !train && !birkin) return -1;
    const int16_t *work = s->run.works[2];
    if (!work[0] || s->run.em_dead[0]) return -1;
    const unsigned kind = (unsigned)work[PE_RE_MEMBER_ID];
    const unsigned command = (uint16_t)work[PE_RE_MEMBER_SCE_FREE0];
    /* 4-0A calls proc 11 from proc 2 to set the entrance command. Let proc 2
     * finish releasing the player, and EM23's entrance play out, before the host
     * takes over for the battle. */
    if (alligator && kind == 0x23 && command && s->run.em_routine[0].routine == 0xFF &&
        !pe_re_scd_running(&s->run, 2) && !s->run.scene[0].active) return 0;
    if (sewer && kind == 0x31 && (command & 4)) return 0;
    if (sewer && kind == 0x33 && command == 3 && (work[PE_RE_MEMBER_SCE_FREE1] & 1)) return 0;
    if (lift && kind == 0x34 && s->run.em_ready[0]) return 0;
    /* EM30.C: it attacks as soon as it has changed (3-03 proc 17, 3-09 proc 11). */
    if (birkin && kind == 0x30 && s->run.em_ready[0] && !pe_re_scd_running(&s->run, s->room == 3 ? 17 : 11)) return 0;
    /* EM2B.C: the platform entrance's last command hands the Tyrant over to combat. */
    if (tyrant && kind == 0x2b && command == 3 && !pe_re_scd_running(&s->run, 7) &&
        pe_re_scd_tyrant_waits(&s->run, &s->progress.flags, 0)) return 0;
    if (train && kind == 0x36 && (command & 1) && !(command & 2) &&
        !(work[PE_RE_MEMBER_TYPE] & 0x8000)) return 0;
    return -1;
}

/* EM34.C: G's fourth form starts with 1000 (US; Easy 900) and changes below 700, to go on with 700 (Easy 500). */
static int re2_boss_part(const PeReSession *s, unsigned slot, PeReBossPart *out) {
    if (slot < 16 && re2_final_boss(s, slot)) {
        /* EM2B.C: 200 until the launcher is thrown down; then only its rocket ends it, whatever life it has */
        out->last = s->run.em_end.worn;
        out->life = out->listed = 200, out->all = 400;     /* pe_src_re2_enemies.c */
        return 1;
    }
    if (s->stage != 5 || s->room != 0x17 || slot >= 16) return 0;
    const int16_t *work = s->run.works[2 + slot];
    if (!work[0] || work[PE_RE_MEMBER_ID] != 0x34) return 0;
    const int easy = pe_re_flag(&s->progress.flags, PE_RE_FG_SYSTEM, PE_RE_SYS_EASY_MODE) != 0;
    const int first = (easy ? 900 : 1000) - 699, second = easy ? 500 : 700;
    out->last = (work[PE_RE_MEMBER_TYPE] & 0x3F) != 0;
    out->life = out->last ? second : first;
    out->listed = 1100;                                    /* pe_src_re2_enemies.c */
    out->all = first + second;
    return 1;
}
static int re2_boss_change(PeReSession *s, unsigned slot) {
    int16_t *work = s->run.works[2 + slot];
    if (work[0] && work[PE_RE_MEMBER_ID] == 0x2A && !s->run.em_dead[slot]) {
        /* Em2a_dm_down: let the usual defeat mark the kill flag, but keep the scripted pose. */
        work[PE_RE_MEMBER_TYPE] |= 0x4000;
        work[PE_RE_MEMBER_SCE_FREE0] = 0;
        s->run.em_prone |= 1u << slot;
        s->run.em_routine[slot] = (PeReEnemyRoutine){.step = PE_X_WAIT};
        s->run.scene[slot] = (PeReSceneMotion){.active = 1, .direct = 1, .routine = 1,
            .move = 10, .bank = PE_RE_CLIP_SUB0, .mode = PE_RE_CLIP_SUB0, .elapsed = 255, .speed = 1};
        return 0;
    }
    PeReBossPart part;
    if (re2_final_boss(s, slot)) {
        const int fired = s->run.em_end.worn;
        if (!pe_re_scd_tyrant_goes_on(&s->run, slot)) return 0;
        /* the launcher she picked up is hers (room 7-02's zone 5: two rounds), a round spent on it */
        if (fired) pe_re_session_hand_over(s, 5, 1);       /* no room for it: it stays where it lies */
        return 1;
    }
    return re2_boss_part(s, slot, &part) && !part.last && pe_re_scd_g4_change(&s->run, slot);
}

static int re2_weapon_look(unsigned player, uint16_t item, uint16_t ammo_item, char *out, size_t n) {
    if (!item || item > 0x13) return -1;
    if (item == 0x09 && ammo_item == 0x19) item = 0x0A;          /* the launcher with flame rounds */
    else if (item == 0x09 && ammo_item == 0x1A) item = 0x0B;     /* ... with acid rounds */
    const unsigned pl = player < 11 ? (player & 1) : player;
    if (pl > 15) return -1;
    snprintf(out, n, "re2:weapon/pl%02xw%02x/held", pl, (unsigned)item);   /* the weapon alone, out of the hand */
    return 0;
}

/* The moves in the weapon's own file (PLxxWyy.PLW), as the importer files them */
/* Player_set's boxes (PLAYER.C), pl_mv0a's moves 7 and 8 and sounds, OMA.C's climbing reaches. `step`: how far
 * Foot_set_pl takes a player on each frame of move 8 marked for it: how far foot 0 slides in the player's own
 * frame, worked out from the disc's model and moves (re-session checks it against a store). Leon's body and
 * Claire's; the others share them. */
static const PeRePushRule *re2_push_rule(unsigned player) {
    static const uint8_t leon[15] = {25, 28, 28, 30, 36, 40, 46, 50, 54, 49, 49, 43, 35, 23, 11};
    static const uint8_t claire[15] = {46, 30, 22, 22, 25, 33, 32, 34, 39, 41, 63, 69, 49, 24, 6};
#define RE2_PUSH .lean_move = 7, .push_move = 8, .lean_frames = 10, .push_frames = 25, .steps = 15, \
                 .push_sound = 0x2040001, .let_go_sound = 0x2000001, \
                 .climb_reach = 800, .climb_step = 1000, .down_reach = 1000, .down_step = 1000
    static const PeRePushRule him = {.half = 450, .half_high = 1530, .step = leon, RE2_PUSH};
    static const PeRePushRule her = {.half = 350, .half_high = 1350, .step = claire, RE2_PUSH};
#undef RE2_PUSH
    return player == 14 || (player < 10 && (player & 1)) ? &her : &him;
}

/* How a following partner climbs onto a crate and drops off it (pe_re_partner_climb.h), from SPL_AUTO.C Aida_mv08 and
 * Aida_mv09: she squares up playing her walk (sub bank 0's move 0, PL_WMOT_WALK), then the room's move 6 up, or 7, 8 and 9
 * down. How far ahead each takes her is OMA.C's Up_add_Spl_tbl and Down_add_Spl_tbl, by Id - 0x40 (Id + 0x10 for a player's
 * model); Sherry (0x45, 0x4F) climbs on her own, slower frames. */
static const PeRePartnerClimbRule *re2_partner_climb(unsigned id) {
    static const uint16_t up[32] = {800, 800, 800, 800, 800, 600, 800, 800, 800, 800, 800, 800, 800, 800, 800, 600,
                                    800, 800, 800, 800, 800, 800, 800, 800, 800, 800, 800, 800, 800, 800, 800, 600};
    static const int16_t down[32] = {1000, 1000, 1000, 1000, 1000, 600, 1000, 1000, 1000, 1000, 1000, 1000, 1000, 0, 0, 600,
                                     1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000, 600};
    static PeRePartnerClimbRule rules[32];
    const int row = id < 0x10 ? (int)id + 0x10 : (int)id - 0x40;
    if (row < 0 || row >= 32) return NULL;
    PeRePartnerClimbRule *r = &rules[row];
    if (!r->floor_rise) {
        const int sherry = id == 0x45 || id == 0x4F;
        *r = (PeRePartnerClimbRule){.turn_bank = PE_RE_CLIP_SUB0, .turn_move = 0, .bank = PE_RE_CLIP_ROOM,
                                    .up_move = 6, .off_move = 7, .fall_move = 8, .land_move = 9,
                                    .up_hold = 0x11, .up_lift = sherry ? 99 : 0x1D, .up_free = sherry ? 119 : 49,
                                    .off_until = sherry ? 0x1D : 0x0E, .land_from = 4,
                                    .up_step = (int16_t)up[row], .down_step = down[row],
                                    .drop_first = 550, .fall_from = 5, .fall_add = 30, .land_near = 300,
                                    .floor_rise = 1800, .guess = sherry ? 130 : 60};
    }
    return r;
}

static int re2_weapon_moves(unsigned player, unsigned item, char *out, size_t n) {
    /* The guns there is a file of for each of the two; the host's player may hold any of them, and one of the other's guns is
     * held as the other holds it */
    static const uint32_t k_theirs[2] = {0x7A1F7, 0x6FE0B};
    if (!item || item > 0x12) return -1;
    unsigned who = player < 11 ? player & 1u : player;
    if (who < 2 && !(k_theirs[who] >> item & 1) && k_theirs[who ^ 1] >> item & 1) who ^= 1;
    snprintf(out, n, "re2:weapon/pl%02xw%02x/moves", who, item);
    return 0;
}

/* The bare hand's file has her standing with nothing in it (its move 2, the idle). Her own moves, the ones an
 * enemy hands her (its second sub set, from the archive that goes with her) and a room's for her (2-02's talk goes on
 * from her crouch) can open lying, bent or held too. */
static int re2_moves_stand(const char *asset, char *out, size_t n) {
    const size_t len = strlen(asset);
    const char *who = !strncmp(asset, "re2:weapon/pl", 13) || !strncmp(asset, "re2:player/pl", 13) ? asset + 13 : NULL;
    if (!strncmp(asset, "re2:enemy/", 10) && len > 5 && !strcmp(asset + len - 5, "/sub1"))
        who = strstr(asset, "-cdemd1/") ? "01" : "00";
    if (!strncmp(asset, "re2:roomanim/", 13) && len > 3 && (!strcmp(asset + len - 3, "-p0") || !strcmp(asset + len - 3, "-p1")))
        who = asset[len - 1] == '1' ? "01" : "00";
    if (!who || strlen(who) < 2) return -1;
    snprintf(out, n, "re2:weapon/pl%.2sw00/moves", who);
    return 2;
}

/* The clips in which the player holds or touches someone, by the script's Plc_motion */
static int re2_scene_touch(const char *asset, unsigned move, PeReSceneHold *hold) {
    static const struct { const char *asset; uint8_t first, last; PeReSceneHold hold; } k_touch[] = {
        /* he kneels by Ada and holds her, and they kiss. His hand is on the gash in her arm, and sinks into it;
         * hers lies flat on the shoulder, her arm below Ada's face and a little bent (set by eye) */
        {"re2:roomanim/604-0-p0", 0x1C, 0x1C, {12, {2, -27, -5}, {-75, -55, -15}, {30, 50, 80}, {-8, 0, 0}, {0, 10, 0}, 1}},
        {"re2:roomanim/604-0-p0", 0x1D, 0x1D, {12, {14, -28, -18}, {-75, -55, -25}, {30, 50, 80}, {0, 0, 0}, {0, 0, 0}, 1}},
        {"re2:roomanim/611-0-p0", 0x15, 0x16},     /* she hangs over the shaft by his hand, and falls */
        {"re2:roomanim/611-0-p0", 0x1C, 0x1C},
        {"re2:roomanim/505-0-p0", 0x15, 0x16},     /* he leans over her and shakes her awake */
        {"re2:roomanim/10e-0-p1", 0x0E, 0x13},     /* Claire catches Sherry, who holds on to her */
        {"re2:roomanim/21b-0-p1", 0x12, 0x12},     /* she kneels to Sherry, a hand on her */
        {"re2:roomanim/21b-0-p1", 0x1E, 0x23},
        {"re2:roomanim/40e-0-p1", 0x18, 0x1A},     /* Sherry runs to her, and she holds her */
    };
    for (unsigned i = 0; i < sizeof k_touch / sizeof *k_touch; i++)
        if (move >= k_touch[i].first && move <= k_touch[i].last && !strcmp(asset, k_touch[i].asset)) {
            *hold = k_touch[i].hold;
            return 1;
        }
    return 0;
}

/* bio2-ds EM_SET.C, Emd_load_file: Leon (including HUNK) and Claire use different enemy archives. */
static const char *re2_enemy_archive(unsigned player) { return player == 1 ? "cdemd1" : "cdemd0"; }

static int re2_boss_kind(int kind) {        /* alligator, G adult, Mr. X, Tyrant, G1 to G5 and their parts */
    return kind == 0x23 || kind == 0x28 || kind == 0x2A || kind == 0x2B || (kind >= 0x30 && kind <= 0x37);
}

static int re2_decap_kind(int kind) { return kind >= 0x10 && kind <= 0x1F; }   /* zombies */

static int re2_tofu_steps(unsigned player) { return player == PE_RE2_PLAYER_TOFU; }

/* BP a kill pays (inventory doc 13.3). RE2 has no BP, so these are RE-Play's guesses, worked back from what
 * the plan needs (a full RPG clear about 4,500 BP, bosses a big share); a disc run replaces them. Kinds the
 * doc doesn't price (crows, roaches, the moth, G2, G4) are guesses beside their neighbours. */
static int re2_kill_points(int kind) {
    if (kind >= 0x10 && kind <= 0x1F) return 12;           /* EM10: zombies */
    switch (kind) {
    case 0x20: return 15;                                  /* dog */
    case 0x21: return 5;                                   /* crow */
    case 0x22: return 40;                                  /* licker */
    case 0x23: return 250;                                 /* alligator */
    case 0x24: return 60;                                  /* the evolved licker */
    case 0x25: return 35;                                  /* giant spider */
    case 0x28: return 250;                                 /* G adult */
    case 0x29: return 2;                                   /* roaches */
    case 0x2A: return 100;                                 /* Mr. X, each time he goes down (once a stage) */
    case 0x2B: return 400;                                 /* Super Tyrant */
    case 0x2E: return 40;                                  /* ivy */
    case 0x30: return 400;                                 /* G1 */
    case 0x31: return 450;                                 /* G2 */
    case 0x33: return 500;                                 /* G3 */
    case 0x34: return 500;                                 /* G4 */
    case 0x36: return 500;                                 /* G5 */
    case 0x3A: return 60;                                  /* the moth */
    default: return 0;                                     /* parts, wall arms, embryos: no kill of their own */
    }
}

/* SCE_AT.C Item_box_entrance: the lid turns by 1, 4, 7... until it passes 399, then slower by 3 a frame, and is
 * shut 5 frames after it stops. Hikidashi_entrance: the drawer is looked into from step 0x23 down to 5. */
static const PeReFixtureRule k_re2_fixtures = {
    .lid_speed = 1, .lid_add = 3, .lid_half = 399, .lid_rest = 5, .look_frames = 0x23 - 5,
    .lid_sound = 0x2150000, .unlock_sound = 0x2270000, .open_sound = 0x2280000,
    .pick = 0x30,
};

/* PLAYER.C pl_mv06 (Sce_Item's ITEM_ACTION_KNEEL) and pl_mv09, and Pl_water's calls in pl_mv08 and 09 */
static void re2_player_splash(PeReSession *s, double x, double z, int surface) {
    /* PL_WEP.C Pl_water: four rings, a quarter turn apart */
    static const struct { uint16_t bit; int16_t turn; } k_ring[] = {{0x818, 0}, {0x818, 0x400}, {0xC00, 0x800}, {0xC00, 0xC00}};
    const int16_t at[3] = {(int16_t)lround(x), (int16_t)surface, (int16_t)lround(z)};
    for (int i = 0; i < 4; i++) {
        const uint32_t bit = (pe_re_esp_rnd(&s->run.esp) * 4u + k_ring[i].bit) | 0x1A000000u;
        const int dir = s->cdir_y - ((int)pe_re_esp_rnd(&s->run.esp) * 4 - k_ring[i].turn);
        pe_re_session_effect(s, bit, (uint32_t)(int32_t)(int16_t)dir, at);
    }
}

static const PeRePlayerMoveRule k_re2_player_move = {
    .kneel_action = 1, .kneel_move = 6,
    .step_off = 14, .land_from = 4, .land_foot = 6,
    .drop_first = 550, .drop_from = 5, .drop_add = 30, .drop_near = 300,
    .splash_climb = 14, .splash_fall = 5,
    /* SCA.C Sca_hit_stairs (R 0x1C2, 250 in from the sides, 650 past the ends, SCA_LEVEL_H), the player's walls
     * (0x8000); SPL_AUTO.C Aida_mv07's turn (Goto01 0x50, done within Goto01_ck's 0x28) */
    .stairs_shape = 12, .stairs_walls = 0x8000, .stairs_r = 0x1C2, .stairs_side = 250, .stairs_reach = 650,
    .stairs_level = 1800, .stairs_turn = 0x50, .stairs_near = 0x28,
};

const PeReGamePack pe_re_game_pack_re2 = {
    .game = "re2",
    .items = &pe_re_item_rules_re2,
    .battle = &pe_re_battle_re2_rules,
    .cues = &pe_re_cue_re2_rules,
    .computers = &pe_re_computer_re2_rules,
    .objects = &pe_re_objects_re2_rules,
    .questions = &pe_re_question_re2_rules,
    .reaches = &pe_re_reach_re2_rules,
    .reactions = &pe_re_react_re2_rules,
    .skips = &pe_re_skip_re2_rules,
    .tank = &pe_re_tank_re2_rule,
    .tuning = pe_re_tuning_re2_presets,
    .music = &pe_re_music_re2_rules,
    .movies = &pe_re_movies_re2,
    .title = &pe_re_title_re2,
    .skin = &pe_re_skin_re2,

    .walk_sounds = 1,
    .field_encounters = 1,
    .field_chase = 1,
    .menus_hold_room = 1,                                  /* the status screen, map, files, item box */
    .door_scenes = 1,
    .rdt_moves = 22,                                       /* Rbj_set's records (RDT section 22) */
    .fixtures = &k_re2_fixtures,
    .player_move = &k_re2_player_move,
    .player_splash = re2_player_splash,
    .drawer_key = 0x1F,                                    /* the small key */
    .map_key_first = 0x58, .map_keys = 15,                 /* door keys 0x58 to 0x66: 4 bits a mark */
    .hint_maps = &k_re2_hint_maps,                         /* St_map_hint's pages */
    .melee_item = 0x01,                                    /* the knife */
    .mirror_rgb = 0x807878,                                /* a faint blue (MD_SUB.C Mirror_model_cp's Poly_rgb) */
    .keys_in_bag = 1,                                      /* keys sit in the item slots (STATUS.C has no key page) */
    .weapon_names = 1,                                     /* Aya's equipment list shows RE2's gun names */
    .player_names = {"Leon", "Claire"},
    .player_assets = {"player/leon", "player/claire"},
    .extra_player_asset = "player/hunk",
    .extra_player = 12, .extra_player_name = "HUNK",

    .map_bit = pe_re2_map_bit,
    .room_frame = re2_room_frame,
    .partner_tick = re2_partner_tick,
    .partner_frame = pe_re2_partner_frame,
    .partner_wanted = pe_re2_partner_wanted,
    .partner_climb = re2_partner_climb,
    .extra_scenario = re2_extra_scenario,
    .new_game_kit = re2_new_game_kit,
    .all_weapons = k_re2_all_weapons,
    .all_weapon_count = sizeof k_re2_all_weapons / sizeof *k_re2_all_weapons,
    .easy_life_percent = re2_easy_life_percent,
    .walk_speed = re2_walk_speed,
    .picks_locks = re2_picks_locks,
    .ready_boss = re2_ready_boss,
    .boss_part = re2_boss_part,
    .boss_change = re2_boss_change,
    .alligator = re2_alligator,
    .final_boss = re2_final_boss,
    .weapon_look = re2_weapon_look,
    .enemy_archive = re2_enemy_archive,
    .boss_kind = re2_boss_kind,
    .decap_kind = re2_decap_kind,
    .music_room = pe_re2_bgm_room_index,
    .renumber_old_save = pe_re2_renumber_old_save,
    .tofu_steps = re2_tofu_steps,
    .player_moves = pe_re2_player_moves,
    .push_rule = re2_push_rule,
    .weapon_moves = re2_weapon_moves,
    .moves_stand = re2_moves_stand,
    .scene_touch = re2_scene_touch,
    .kill_points = re2_kill_points,
    .drops = &pe_re_drops_re2,
    .score_run = pe_re2_score_run,
    .results = &pe_re_results_re2,
    .rewards = &pe_re_rewards_re2,
    .deaths = &pe_re2_death_rules,
    .is_extra_run = re2_is_extra_run,
    .sub_players = k_sub_players, .sub_player_count = 2,
    .sub_player_var = 0x20,                                /* SaveData.Change_player */
    .sub_player_flag = {RE2_COMMON, 0x7F},
    .player_kind = re2_player_kind,
    .pursuer = pe_re2_pursuer,
    .field_enemy = pe_re2_field_enemy,
    .scene_enemy = pe_re2_scene_climber,
    .room_fire = pe_re2_holes_fired,
    .enemy_parts = pe_re2_petals,
    .swarm = pe_re2_roach_swarm,
    .repaint = pe_re2_repaint, .repaint_waits = pe_re2_repaint_waits,
    .field_striker = pe_re2_field_striker,
    .enemy_change = pe_re2_enemy_change,
    .twins = pe_re2_twins,
    .shadow = pe_re2_shadow,
    .carrier = pe_re2_carrier,
    .list_enemy = pe_re2_list_enemy,
    .gun_light = &pe_re_gun_light_re2,
    .menu_title = "Resident Evil 2",
};
