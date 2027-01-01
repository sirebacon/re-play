#include "pe_re_bend_re2.h"
#include "pe_re_spare_re2.h"
#include "pe_re_battle_rules.h"
#include "pe_re_mount.h"
#include "pe_enemy_arm_re2.h"
#include "pe_re_game_re2.h"
#include "re_encounter_rooms.h"

static int combatant(const PeReSession *s, const PeReEnemyPlacement *foe) {
    /* EM2F.C: of type 0 the plants' tentacle, its model alone; the others are in the wall, and shots do them nothing */
    if (foe->kind == 0x2F) return 0;
    return pe_re2_proximity_enemy(foe, pe_re2_opening_street(s->stage, s->room));
}

static int pursues(const PeReSession *s, const PeReEnemyPlacement *foe) {
    (void)s;
    return pe_re2_ground_pursuit_kind(foe->kind) && !pe_re2_scene_only_enemy(foe);
}

/* The game has no battle of its own, so whoever lies or stands in the room stays: people (0x40 up), the zombies
 * and dogs a scene holds, and what nothing touches (Be_flg 2: 1-19's body). Not the other kinds a scene holds:
 * they are a boss's parts or its next form, which its battle shows itself. */
static int onlooker(const PeReSession *s, const PeReEnemyPlacement *foe) {
    if (foe->slot < PE_RE_ENEMIES_MAX && (s->run.em_prone >> foe->slot & 1)) return 1;
    if (foe->slot >= PE_RE_ENEMIES_MAX || s->run.em_dead[foe->slot] || combatant(s, foe)) return 0;
    if (foe->kind == 0x2F) return pe_re2_in_a_hole(foe->kind, foe->behaviour);
    return foe->kind >= 0x40 || (foe->kind >= 0x10 && foe->kind <= 0x20) ||
           ((uint16_t)s->run.works[2 + foe->slot][0] & 2u) != 0;
}

/* EM2A.C Em2a_dm_down: down, Mr. X keeps his place on the floor until a script raises him or she leaves */
static int body_stays(const PeReSession *s, uint8_t slot) {
    return slot < PE_RE_ENEMIES_MAX && s->run.works[2 + slot][PE_RE_MEMBER_ID] == 0x2A;
}

static double encounter_radius(const PeReSession *s) {
    /* Smaller contact radius in the opening street (1-00) so first-time players
     * can slip past or fight 1-2 zombies at a time instead of pulling the whole pack. */
    return pe_re2_opening_street(s->stage, s->room) ? 1100 : 1400;
}

static int boss(const PeReSession *s, PeReBossFight *out) {
    /* Same ready-slot lookup as pe_trip_select_boss, with no adapter callbacks. */
    const int slot = pe_re_session_ready_boss(s);
    if (slot < 0) return 0;
    PeReEnemyPlacement enemies[PE_RE_ENEMIES_MAX];
    const int count = pe_re_session_enemies(s, enemies, PE_RE_ENEMIES_MAX);
    for (int i = 0; i < count; ++i) {
        if (enemies[i].slot != slot) continue;
        *out = (PeReBossFight){.lead = enemies[i], .effect = PE_RE_BOSS_STANDARD};
        /* Mirror prepare_boss's decisions. The adapter owns presenting the choice. */
        if (pe_re_session_final_tyrant(s, slot)) {
            /* worn down first; the room then throws the launcher down, and with it she ends it */
            out->effect = s->run.em_end.worn ? PE_RE_BOSS_LAUNCHER : PE_RE_BOSS_WEARS_DOWN;
        } else if (pe_re_session_alligator(s, slot)) {
            if (pe_re_scd_running(&s->run, 10)) out->effect = PE_RE_BOSS_WAIT;
            else if (pe_re_session_canister_ready(s)) out->effect = PE_RE_BOSS_CANISTER;
            else out->needs_choice = !s->run.alligator_chosen;
        }
        return 1;
    }
    return 0;
}

/* G's young that is born at its adult's side (the first adult G placement's unflagged offspring) */
static int at_side(unsigned stage, unsigned room, const PeReEnemyPlacement *lead, const PeReEnemyPlacement *foe) {
    if (!lead) return foe->kind == 0x27 && foe->killed_flag == 0xff;
    return lead->kind == 0x28 && lead->slot == 0 && pe_re2_g_attached_embryo(stage, room, foe);
}

static int joins_boss(const PeReSession *s, const PeReBossFight *fight, const PeReEnemyPlacement *foe) {
    if (foe->floor != fight->lead.floor) return 0;
    if (foe->slot == fight->lead.slot) return 1;
    return at_side(s->stage, s->room, &fight->lead, foe);
}

static int scene_only(const PeReEnemyPlacement *foe) { return pe_re2_scene_only_enemy(foe); }

static int approaches(unsigned stage, unsigned room, const PeReEnemyPlacement *foe) {
    return pe_re2_proximity_enemy(foe, pe_re2_opening_street(stage, room));
}

/* A zombie (EM10 to EM1F) busy at something in the room (behaviour 10): feeding, at a door */
/* EM25.C Em25_Set_child, EM28.C */
static unsigned gives_birth_to(unsigned kind) { return kind == 0x25 ? 0x26 : kind == 0x28 ? 0x27 : 0; }
static int keeps_room_move(const PeReEnemyPlacement *foe) {
    return foe->kind >= 0x10 && foe->kind < 0x20 && (foe->behaviour & 0x3f) == 10;
}

/* G's last form (EM36.C): move 5 is its lunge up the tunnel, move 2 how it rears after one and as it backs off
 * (and flails, and chews); the rest its scenes play (pe_enemy_scene_re2.h): 1, 3 and 4 as it comes in (mv02),
 * 9 as it takes Aya (mv04), 6, 7, 8 and 10 as it dies (die00) */
#define CLIPS(list) (*n = sizeof list / sizeof *list, list)
static const PeReBattleClip *battle_clips(unsigned kind, int behaviour, unsigned *n) {
    static const PeReBattleClip k_g5[] = {{"lunge", 5},        {"rear", 2},        {"enter_slide", 1}, {"enter_rise", 3},
                                          {"enter_advance", 4}, {"dying", 6},       {"dying_wait", 7},  {"dying_alt", 8},
                                          {"finish", 9},        {"dying_end", 10}};
    /* the deaths of the adult G and of its fourth form (pe_enemy_scene_re2.c) */
    static const PeReBattleClip k_adult[] = {{"dying", 7}, {"sinks", 14}, {"sinks_on", 15}, {"sunk", 16},
                                            {"arm_hit", 2}, {"arm_recover", 3}, {"recoil", 6}, {"reel", 10}, {"arm_release", 11}};
    /* G's first form (EM30.C Em30_die00, Em30_mv01/02/05/06/08) */
    static const PeReBattleClip k_g1[] = {{"death_turn", 17}, {"death_lunge", 4}, {"die_swipe", 8},
                                          {"enraged_walk", 12}, {"recover_step", 7}, {"runs", 14},
                                          {"swing_alt", 11}, {"jumps", 16}};
    /* G's fourth form (EM34.C Em34_die00, Em34_mv00/01/02/08/09/0a/0b/0c/0d, Em34_Damage) */
    static const PeReBattleClip k_g4[] = {{"dying", 0x11}, {"swells", 0x1C}, {"cling", 7}, {"cling_alt", 16},
                                          {"upright_walk", 2}, {"upright_hurt", 8}, {"upright_turn", 9},
                                          {"upright_roar", 10}, {"upright_idle", 12}, {"beast_roar", 18},
                                          {"leap_up", 19}, {"high_land", 20}, {"perch_launch", 21},
                                          {"rail_leap", 23}, {"rail_land", 25}};
    /* G's second and third forms (pe_enemy_g2_re2.h, pe_enemy_g3_re2.h, EM31.C Em31_mv08/09) */
    static const PeReBattleClip k_g2[] = {{"stride", 1},        {"low_stride", 2}, {"swing", 6},  {"lunge_rears", 9},
                                          {"lunge", 11},        {"claws", 12},     {"claws_alt", 13}, {"roar", 14},
                                          {"ceil_wait", 16},    {"ceil_stab", 17}, {"ceil_sweep", 18}, {"threat", 23},
                                          {"dying", 10}};
    static const PeReBattleClip k_g3[] = {{"stride", 1},  {"low_stride", 3}, {"arm_left", 8}, {"finish", 11},
                                          {"missed", 12}, {"leap", 13},      {"lands", 14},
                                          {"death_start", 4}, {"death_run", 2}, {"death_wall", 17}, {"death_climb", 18},
                                          {"death_jump", 19}, {"death_land", 15}, {"death_exit", 20}};
    /* EM23.C: slow walk (0), bite (1), turns (2, 3: Em23_turn), damage recoil (7: Em23_Damage), with her in its mouth (11: Em23_Chit). */
    static const PeReBattleClip k_alligator[] = {{"slow", 0}, {"bite_slow", 0}, {"bite", 1},
                                                 {"turn_l", 2}, {"turn_r", 3}, {"damage", 7}, {"chews", 11}};
    /* the dog's (EM20.C), each named by its number (pe_re_enemy_beasts_re2.c) */
    static const PeReBattleClip k_dog[] = {{"dog_14", 14}, {"dog_1", 1},   {"dog_2", 2},   {"dog_3", 3},   {"dog_4", 4},
                                           {"dog_7", 7},   {"dog_9", 9},   {"dog_12", 12}, {"dog_13", 13},
                                           {"dog_17", 17}, {"dog_18", 18}, {"dog_20", 20}, {"dog_21", 21},
                                           {"dog_22", 22}, {"dog_23", 23}, {"dog_24", 24}, {"dog_25", 25}, {"dog_0", 0}};
    /* a zombie on the floor (EM10.C, an odd type; its moves are in its first sub set): lying (0x17), crawling
     * (Em10_mv04), hit (Em10_dm06), dying (Em10_die01), and taking, holding and leaving her leg (Em10_mv03); holding her
     * on its feet (Em10_mv03); and in one clip (pe_enemy_falls_show) its falls as it dies or a hit knocks it down, and those
     * of one a close shot cuts in half (Em10_die00, 02 to 04, Em10_dm02), then lying and getting up (Em10_mv06), and last its
     * jerks under a machine gun (Em10_dm08: 28 to 30), its grab (Em10_mv03: 11), one staggering another (Em10_mv0b: 13)
     * getting up from a meal (Em10_mv0a: 21) throwing itself at her (Em10_mv0d: 10),
     * turning on her and its lunge (Em10_mv0e: 25, 27), being sick (Em10_mv10: 17) and going down to feed on her
     * (Em10_mv08: 24). Its two walks and the same with its arms out are another (Em10_mv01, mv02) */
    static const uint8_t k_falls[] = {2, 3, 4, 8, 9, 22, 23, 28, 29, 30, 11, 13, 21, 10, 25, 27, 17, 24, 18, 19, 20};
    static const uint8_t k_walks[] = {2, 4, 6};
    static const PeReBattleClip k_crawler[] = {{"crawl_idle", 0x17, "sub0"}, {"crawl", 5, "sub0"}, {"crawl_hurt", 6, "sub0"},
                                               {"crawl_die", 7, "sub0"}, {"crawl_grab", 14, "sub0"},
                                               {"crawl_hold", 15, "sub0"}, {"crawl_off", 16, "sub0"},
                                               {"grab_hold", 12, "sub0"},
                                               {"falls", 1, "sub0", k_falls, sizeof k_falls},
                                               {"walks", 0, NULL, k_walks, sizeof k_walks}};
    /* those that get onto her (pe_enemy_grip_re2.c) */
    static const uint8_t k_crow_off[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};
    static const PeReBattleClip k_crow[] = {{"grip_fly", 4}, {"grip_peck", 5}, {"off", 0, NULL, k_crow_off, sizeof k_crow_off}};
    static const PeReBattleClip k_young[] = {{"grip_climb", 7}, {"grip_bite", 8}, {"grip_drop", 3}, {"grip_devour", 15}, {"young_birth", 11}, {"young_attached", 12}, {"young_down", 9}, {"young_walk", 0}, {"young_jump", 2}, {"young_rush", 13}, {"young_pause", 1}, {"young_flat", 10}};
    static const uint8_t k_moth_off[] = {1, 2, 3, 4, 5, 8};   /* floor walk (2: Em3a_Move_walk/walk3), wall flight & cling (pe_enemy_cling_re2.h) */
    static const PeReBattleClip k_moth[] = {{"grip_near", 9}, {"grip_drain", 10}, {"grip_leave", 4}, {"off", 0, NULL, k_moth_off, sizeof k_moth_off}};
    /* off the floor (pe_enemy_climb_re2.h, pe_enemy_spider_re2.h): a clip of all it plays there (pe_re_enemy_climb_re2.c) */
    static const uint8_t k_licker_off[] = {1, 3, 6, 9, 11, 12, 14, 16, 17, 18, 19, 22, 23, 24, 25, 26, 27, 34, 28, 29, 5, 30, 8, 10, 2, 4};
    static const uint8_t k_licker2_off[] = {3, 9, 11, 12, 13, 16, 19, 20, 21, 5, 17, 18, 2, 0, 6, 8, 10, 4, 22};
    static const uint8_t k_spider_off[] = {1, 2, 3, 4, 5, 7, 8, 9, 10, 11, 12, 13, 14};   /* 10: Em25_mv08sp */
    /* all the plant does (pe_enemy_ivy_re2.h, EM2E.C Em2e_Mv_rev00: 7, 20) */
    static const uint8_t k_ivy_moves[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 24, 25};
    static const PeReBattleClip k_ivy[] = {{"plant", 0, NULL, k_ivy_moves, sizeof k_ivy_moves}};
    static const PeReBattleClip k_licker[] = {{"off", 0, NULL, k_licker_off, sizeof k_licker_off}};
    static const PeReBattleClip k_licker2[] = {{"off", 1, NULL, k_licker2_off, sizeof k_licker2_off}};
    static const PeReBattleClip k_spider[] = {{"off", 0, NULL, k_spider_off, sizeof k_spider_off}};
    static const uint8_t k_mr_x_moves[] = {5, 9, 10, 11, 1, 8, 13, 2, 12, 14, 15, 16};
    static const PeReBattleClip k_mr_x[] = {{"mr_x", 4, "sub0", k_mr_x_moves, sizeof k_mr_x_moves}};
    static const PeReBattleClip k_vine[] = {{"sway_a", 1}, {"sway_b", 2}, {"recoil", 3}};   /* EM2F.C Em2f_move_hole, Em2f_dmg_down/omake */
    static const PeReBattleClip k_roach[] = {{"fly", 3}};               /* EM29.C Em29_fly */
    static const PeReBattleClip k_super_tyrant[] = {{"stance", 0}, {"spear", 3}};     /* EM2B.C Em2b_Init, Em2a_att_t2 */
    /* G's arms (EM37.C Em37_mv00..0e, pe_enemy_arm_re2.c): idle/retract (0), thrust (1), grip/haul (2),
     * wave/sway (9, 10, 11), burst (14, 15, 16), die (17, 18, 20), stab (21, 23), curl (22). */
    static const uint8_t k_g_arm_moves[] = {1, 2, 9, 10, 11, 14, 15, 16, 17, 18, 20, 21, 22, 23};
    static const PeReBattleClip k_g_arm[] = {{"arm", 0, NULL, k_g_arm_moves, sizeof k_g_arm_moves}};
    *n = 0;
    if (kind >= 0x10 && kind < 0x20) return CLIPS(k_crawler);
    switch (kind) {
    case 0x20: return CLIPS(k_dog);
    case 0x21: return CLIPS(k_crow);
    case 0x22: return CLIPS(k_licker);
    case 0x23: return CLIPS(k_alligator);
    case 0x24: return CLIPS(k_licker2);
    case 0x25: return CLIPS(k_spider);
    case 0x27: return CLIPS(k_young);
    case 0x28: return CLIPS(k_adult);
    case 0x29: return CLIPS(k_roach);
    case 0x2B: return CLIPS(k_super_tyrant);
    case 0x30: return CLIPS(k_g1);
    case 0x2E: case 0x39: return CLIPS(k_ivy);
    case 0x2F: return CLIPS(k_vine);
    case 0x31: return CLIPS(k_g2);
    case 0x33: return CLIPS(k_g3);
    case 0x34: return CLIPS(k_g4);
    case 0x36: return CLIPS(k_g5);
    case 0x37: return CLIPS(k_g_arm);
    case 0x3A: return CLIPS(k_moth);
    case 0x2A: return CLIPS(k_mr_x);
    default: return NULL;
    }
}
#undef CLIPS

/* Full per-enemy ENEMSE sound bank mapping (pe_src_re2_enemies.c, SND.C Snd_se_enem).
 * Adult G shares set 59 with its young, whose sounds come first: its own go from 16 on (Be_flg 0x2000). */
static int battle_sounds(unsigned kind, unsigned *first) {
    if (kind >= 0x10 && kind < 0x20) { *first = 0; return 0; }   /* zombies share bank 0 */
    *first = kind == 0x28 ? 16 : 0;
    switch (kind) {
    case 0x20: return 6;    /* dog */
    case 0x21: return 7;    /* crow */
    case 0x22: return 8;    /* licker */
    case 0x23: return 17;   /* alligator */
    case 0x24: return 9;    /* evolved licker */
    case 0x25:
    case 0x26: return 11;   /* giant spider & small spider */
    case 0x27: return 16;   /* G young */
    case 0x28: return 59;   /* adult G (sounds 16+) */
    case 0x29: return 10;   /* cockroaches */
    case 0x2A: return 12;   /* Mr. X */
    case 0x2B: return 26;   /* Super Tyrant */
    case 0x2D: return 42;   /* wall arms */
    case 0x2E:
    case 0x39: return 13;   /* ivy & poison ivy */
    case 0x2F: return 14;   /* vine */
    case 0x30: return 20;   /* G first form */
    case 0x31: return 21;   /* G second form */
    case 0x33: return 23;   /* G third form */
    case 0x34: return 24;   /* G fourth form */
    case 0x36:
    case 0x37: return 25;   /* G last form & G arms */
    case 0x3A: return 18;   /* giant moth */
    case 0x3B: return 27;   /* moth larvae */
    default: return -1;
    }
}

/* EM3A.C: the moth flies at her from its perch (Em3a_Move_fly) */
static int flies_over(const PeReEnemyPlacement *foe) { return foe->kind == 0x3A; }
static int aloft(const PeReEnemyPlacement *foe) { return pe_re2_aloft(foe->kind, foe->behaviour); }

/* The opening street (1-00) needs no path check: it is open ground, and a wider group comes along */
static int approach_reach(unsigned stage, unsigned room, int path_check, double *lead, double *group) {
    const int street = pe_re2_opening_street(stage, room);
    if (!street && !path_check) return 0;
    *lead = street ? 1600 : 1400;
    *group = street ? 6500 : 3900;
    return 1;
}

/* The host menu's switches: the opening streets, the police station (stage 1), the rest */
static const char *const k_zone_names[] = {"Street battles", "Police station battles", "Other battles"};
static const char *const k_zone_help[] = {"Battles with the enemies on the opening streets.",
                                          "Battles with the enemies in the police station.",
                                          "Battles with the enemies everywhere else."};
static unsigned zone(unsigned stage, unsigned room) {
    return pe_re2_opening_street(stage, room) ? 0 : stage == 1 ? 1 : 2;
}

/* RE2's G arms ride on G's last form (EM37.C EM_MAIN): arm n (G.pEnemy[3 + n],
 * the n + 1st after G's in the room) stands each frame where G's part 2 puts its seat (Em37_pos_xyz);
 * Em37_Init gives it no life and its damage and death routines do nothing. Type 0 is seated from the start; Type 1
 * is the one that hangs from the tunnel's roof in the room's scene (Em37_mv0f), and is an arm like the rest
 * once that is over. */
static const PeReMount k_mounts[] = {
    {0x37, 0x36, 0xFFE, 0, 2, 4, 1, {{965, -2243, -1933}, {1615, -706, -2440}, {1409, -683, 2495}, {957, -2426, 1958}}},
};

/* First playtest values. Fast hunters respond sooner. Lickers can
 * investigate a shot beyond ordinary hearing without gaining extra reach. */
static void awareness(const PeReEnemyPlacement *e, unsigned *delay, double *hearing) {
    if (e->kind == 0x20) {
        *delay = *delay * 2 / 3;
        *hearing *= 1.15;
    } else if (e->kind == 0x22 || e->kind == 0x24) {
        *delay = *delay * 5 / 6;
        *hearing *= 1.25;
    }
}

static void heard(PeReSession *s, const PeReEnemyPlacement *foe) {
    if (foe->slot < PE_RE_ENEMIES_MAX) s->run.em_alerted[foe->slot] = 1;
}

static void chase_step(PeReSession *s, PeReEnemyPlacement *foes, int count, double x, double z, int floor) {
    const PeRe2RoomCollision *live = s->collision ? s->collision() : NULL;
    if (live) {
        pe_re_session_chase(s, live, foes, count, x, z, floor);
        return;
    }
    PeRe2RoomCollision collision;
    uint32_t size;
    const uint8_t *data = pe_imp_logic_section(s->logic, PE_IMP_LOGIC_COLL, NULL, &size);
    if (data && !pe_imp_re2_collision_all(data, size, &collision))
        pe_re_session_chase(s, &collision, foes, count, x, z, floor);
}

/* The zombies; dogs, crows and the rest come at her together, as in RE2 */
static int takes_turns(const PeReEnemyPlacement *foe) { return foe->kind >= 0x10 && foe->kind <= 0x1F; }

/* Short, for a card (PeRePickCard); the kinds are the EMxx.C files' numbers */
static const char *foe_name(unsigned kind) {
    if (kind >= 0x10 && kind <= 0x1F) return "Zombie";
    switch (kind) {
    case 0x20: return "Zombie Dog";
    case 0x21: return "Crow";
    case 0x22: return "Licker";
    case 0x23: return "Alligator";
    case 0x24: return "Evolved Licker";
    case 0x25: return "Giant Spider";
    case 0x26: return "Spider";
    case 0x27: return "G Young";
    case 0x28: return "G Adult";
    case 0x29: return "Cockroach";
    case 0x2A: return "Mr. X";
    case 0x2B: return "Super Tyrant";
    case 0x2D: return "Zombie Arms";
    case 0x2E: return "Ivy";
    case 0x2F: return "Vine";
    case 0x30: case 0x31: case 0x33: case 0x34: case 0x36: case 0x37: return "G";
    case 0x39: return "Poison Ivy";
    case 0x3A: return "Giant Moth";
    case 0x3B: return "Larva";
    default: return NULL;
    }
}

/* PARTS_BE_CUT_CK: a dead licker (Em22_set_cut_ck, Em24_set_cut_ck), a plant (Em2e_Init), a tentacle until it is cut
 * (EM2F.C), G's third form (Em33_Init); a zombie's head and arms once it is dead (Em10_Die), and all above its waist
 * once it is cut there (EM10.C) */
static const PeReLoneParts k_lone[] = {
    {0x22, 0x22, PE_RE_LONE_DEAD, 0x3FFFFF}, {0x24, 0x24, PE_RE_LONE_DEAD, 0x3FFFFF},
    {0x2E, 0x2E, PE_RE_LONE_ALIVE | PE_RE_LONE_DEAD, 0x3FFFFFF}, {0x2F, 0x2F, PE_RE_LONE_ALIVE, 0x6},
    {0x33, 0x33, PE_RE_LONE_ALIVE | PE_RE_LONE_DEAD, 0x1FFFFFFF},
    {0x10, 0x1F, PE_RE_LONE_HALVED, 0xFE}, {0x10, 0x1F, PE_RE_LONE_DEAD, 0x1D8},
};

const PeReBattleRules pe_re_battle_re2_rules = {
    .game = "re2",
    .alert_radius = 2400,
    .pursuit_radius = 0,        /* each by its own notice (pe_re2_pursuer), so nobody freezes as a fight starts */
    .victory_ticks = 60,
    .attack_gap = 24,
    .hearing_radius = 4000,
    .investigate_ticks = 120,
    .awareness = awareness,
    .heard = heard,
    .alert_ticks = 36, /* 0.6 s at 60 simulation steps/s */
    .max_foes = PE_RE_BATTLE_MAX_FOES,
    .floor_height = PE_RE2_FLOOR_HEIGHT,
    .combatant = combatant,
    .pursues = pursues,
    .onlooker = onlooker,
    .body_stays = body_stays,
    .encounter_radius = encounter_radius,
    .boss = boss,
    .joins_boss = joins_boss,
    .chase_step = chase_step,
    .bends = pe_re2_bends,
    .nbends = PE_RE2_BENDS,
    .lone = k_lone,
    .nlone = sizeof k_lone / sizeof *k_lone,
    .spares = pe_re2_spares,
    .nspares = PE_RE2_SPARES,
    .mounts = k_mounts,
    .nmounts = sizeof k_mounts / sizeof *k_mounts,
    .scene_only = scene_only,
    .at_side = at_side,
    .approaches = approaches,
    .keeps_room_move = keeps_room_move,
    .gives_birth_to = gives_birth_to,
    .battle_clips = battle_clips,
    .battle_sounds = battle_sounds,
    .flies_over = flies_over,
    .aloft = aloft,
    .takes_turns = takes_turns,
    .approach_reach = approach_reach,
    .zone_names = k_zone_names,
    .zone_help = k_zone_help,
    .nzones = sizeof k_zone_names / sizeof *k_zone_names,
    .zone = zone,
    .shot_walls = 0x80,   /* SCA.H SCA_WEP: weapon fire and aim lines (PL_WEP.C Weapon_at_ck) */
    .foe_name = foe_name,
    /* RE2's boss fights are the story's: it goes on only once the boss is down, so no menu skips one, and
     * RE2 has no running out of a fight */
    .boss_rules = PE_RE_BOSS_RULE_ALWAYS_FIGHTS | PE_RE_BOSS_RULE_NO_RUNNING,
    .round_walls = 0x2000, /* SCA_ESP: effects in flight (ESP_R.C Esp_0f, Esp_18) */
};
