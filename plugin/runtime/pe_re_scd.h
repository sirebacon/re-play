#ifndef PE_RE_SCD_H
#define PE_RE_SCD_H
/* The RE2 room script interpreter. Instruction set: IntelOrca's biohazard-utils / BioRand
 * (Bio2ConstantTable.cs g_instructionSignatures, OpcodeV2.cs; MIT). How the engine runs them: the
 * bio2-ds decompilation of RE2 Dual Shock (SCE0.C Sce_scheduler_main / Event_exec / Event_init,
 * SCE1.C's handlers), read for behaviour only, no code taken. PE-free: it reads the stored room file
 * (RoomLogic RDT0), the game's flags and work variables, and says which zone instructions ran.
 *
 * Tasks, as the game keeps them: up to 10 room tasks, each a script position with its own gosub
 * levels, open ifs and loops. Entering a room starts task 0 on the init script's (RDT section 16)
 * procedure 0 and task 1 on the main script's (17) procedure 0, then runs every task until it
 * yields (pe_re_scd_run); each frame after runs them again from where they stopped (pe_re_scd_tick),
 * after restarting task 0 on the main script's procedure 1, the room's every-frame handler (GAME.C
 * calls Sce_scheduler each frame: Event_exec(0, 1), then every task, then Sce_work_clr).
 * gosub and evt_exec index the main script, as the game's do.
 *   control  if / else / endif (if pushes its block end; a false condition pops it and jumps there;
 *            outside any if the task stops for the frame and goes on after it), gosub / return, goto, evt_end
 *   loops    for / for2 / next, while / ewhile, do / edwhile (conditions joined by and / or),
 *            switch / case / default / eswitch, break
 *   waits    sleep / sleeping (frames), wsleep / wsleeping (while a message is up or a voice line
 *            plays: SCE1.C Wsleeping checks STAT_XA_VOICE too), evt_next
 *   tasks    evt_exec (the first free task 2-9), evt_kill, evt_chain
 *   flags    ck / set (36 groups of 256: script bits count from each word's top bit, so FG_STATUS
 *            bit 0 is STAT_PLAYER, off Leon, on Claire; bit 1 STAT_SCENARIO_B: bio2-ds def/FLAG.H)
 *   work     cmp / save / copy / calc / calc2 on the game's work variables (save-data halfwords,
 *            so they last across rooms)
 *   items    keep_item_ck (the pocket), sce_item_lost / sce_item_ck_lost (out of it, all or some),
 *            sce_item_get (into it) (SCE2.C Sce_Item_lost / Sce_Item_lost2 / Sce_Item_get)
 *   pad      sce_key_ck (held) / sce_trg_ck (pressed this frame) against the game's key bits
 *            (bio2-ds SCE2.C Sce_key_ck / Sce_trg_ck; PAD.C Pad_set's Key_type table)
 *   zones    aot_set, door_aot_se, item_aot_set and their 4-point forms: run = live, in the slot
 *            of its id (a later zone with the same id replaces it, and clears that id's
 *            aot_reset); aot_reset: a zone's kind, check bits and data replaced (kind 0: gone)
 *   text     message_on: the room's message, for the caller to show
 *   objects  work_set picks a task's object (the player, the partner, an enemy, a scene object,
 *            a door); member_set / member_set2 / member_copy / member_cmp / member_calc /
 *            member_calc2 / pos_set / dir_set read and write its fields (SCE1.C, def/SCENARIO.H's
 *            MEMBER_*). The player's position, facing and floor follow the session; pos_set or
 *            dir_set on her moves her (the caller places her). sce_em_set fills its enemy's.
 *   actors   plc_motion submits a clip for an imported enemy or person; plc_dest moves the selected
 *            enemy or player over successive ticks and publishes its Room_flg on arrival.
 *            plc_ret releases the command, plc_stop suspends it, and plc_flg / plc_rot / plc_cnt
 *            update its script flags, scratch words and starting sample.
 *   camera   cut_chg (that camera; camera zones locked out), cut_old (back to the one before,
 *            unlocked), cut_auto (lock on / off) (SCE1.C Cut_chg / Cut_old / Cut_auto)
 *   enemies  sce_em_set: run = placed (its offset kept; the caller reads the record)
 * Every other instruction is skipped (counted). Entering a room, and the end of every frame's run,
 * clears what the frame's zones and item use left (Sce_work_clr): F_atari (work 0), U_atari (1),
 * Use_id (2) and Get_id (3) become -1, and Use_flg (group 10) and Room_flg's second word (group 5,
 * bits 32-63) are cleared. So the zone check after a frame's run sets them for the next one. */
#include <stdint.h>

#include "pe_imp_logic.h"
#include "pe_imp_rdt.h"
#include "pe_imp_room.h"
#include "pe_re2_decomp.h"
#include "pe_re_esp.h"
#include "pe_re_gun_light.h"
#include "pe_re_run_guard.h"
#include "pe_re_blast_re2.h"
#include "pe_re_shape_re2.h"
#include "pe_re_twins.h"
#include "pe_re_carrier.h"
#include "pe_re_partner_climb.h"

#define PE_RE_FLAG_GROUPS 40                   /* SCE1.C Flg_addr: groups 0-39 */
#define PE_RE_FG_EX0 36                        /* ExData0-3 (36-39): the Dual Shock disc's Item_aot_set2 and
                                                * Sce_em_set2 keep their rolls there (Extreme Battle rooms only);
                                                * not in the save (pe_re_save.h) */
/* Script bit n of a group is bit (31 - n) of its 32-bit word, so FLAG.H's (1 << k) is script bit 31 - k. */
#define PE_RE_FG_SYSTEM 0
#define PE_RE_SYS_ALT_DATA_SET 25              /* (1 << 6): set at boot on the US game (MAIN.C Init_system),
                                                * never cleared; scripts pick enemy sets by it (1-00) */
#define PE_RE_SYS_EASY_MODE 26                 /* (1 << 5): the title's Easy (TITLE.C), in the save */
#define PE_RE_SYS_ARRANGE 12                   /* (1 << 19): the arrange game */
#define PE_RE_SYS_EX_BATTLE 7                  /* (1 << 24): Extreme Battle */
#define PE_RE_SYS_GAME_OVER 5                  /* (1 << 26): Game Over (DIEDEMO.BIN / Spl_die00) */
#define PE_RE_FG_STATUS 1
#define PE_RE_STAT_EASY_MODE 5                 /* (1 << 26): Easy, as Title_game_init copies it */
#define PE_RE_STAT_OM_MOVE 18                  /* (1 << 13): player is pushing a room object (OM.C Om_move) */
#define PE_RE_STAT_XA_VOICE 26                 /* (1 << 5): a voice line is playing (SCE2.C Xa_on sets it) */
#define PE_RE_FG_STOP 2
#define PE_RE_STOP_OM 4                        /* (1 << 27): pause room object updates (STOP_OM) */
#define PE_RE_FG_PRI 13
#define PE_RE_PRI_CAMERAS 16
#define PE_RE_STOP_PLAYER 0                     /* (1 << 31): the player's own move doesn't run */
#define PE_RE_STOP_PAD_LOCK 7
#define PE_RE_STOP_EVENTS 6
#define PE_RE_STAT_CINESCO 27
#define PE_RE_STAT_BG_JUST_DRAWN 11          /* (1 << 20): set by Cut_chg / Cut_old (SCE1.C) */
#define PE_RE_FG_ITEM 8
#define PE_RE_FG_MAP 9                         /* Map_flg: rooms visited (the pack's map_bit, else pe_re_map_bit), and
                                                * from 0x80 the map's halves of lifts and tunnels, set by scripts */
#define PE_RE_FG_ITEM2 34                      /* Item_flg2: taken items from stage 5 on (SCE_AT.C, Stage_no >= 4) */
#define PE_RE_WORK 256
#define PE_RE_LIVE_MAX 256
#define PE_RE_RESETS_MAX 64
#define PE_RE_TASKS 10
#define PE_RE_AOT_ON_MAX 8
#define PE_RE_ENEMIES_MAX 16
#define PE_RE_SWARM_MAX 8                      /* those a script places past the last enemy's work: a swarm's own code has them */
#define PE_RE_BODIES_MAX (PE_RE_ENEMIES_MAX + PE_RE_SWARM_MAX)      /* what a room can show of both, the partner aside */
#define PE_RE_FG_ENEMY 6                       /* Enemy_flg: placements killed (Enemy_flg2, 7, from stage 4) */
#define PE_RE_FG_USE 10                        /* Use_flg: items usable here (bit = item) */
#define PE_RE_FG_RBJ 30                        /* Rbj_set_flg: room moves an Rbj_reset drops (G, cleared per room) */
#define PE_RE_FG_MAP_OPENED 35                 /* Map_o_flg: map pages been on (bit = page, pe_re_map.h) */
#define PE_RE_FG_KEY 31                        /* Key_flg: door locks opened (bit = lock id & 0x3F) */
#define PE_RE_FG_CHECKED 32                    /* items looked at. RE2's Item_c_flg is in none of its groups: kept past the */
#define PE_RE_CHECKED_AT 64                    /* 32 bits group 32 has there (Map_c_flg[1]), from this one, PE_RE_CHECKED_MOST */
#define PE_RE_CHECKED_MOST 64
#define PE_RE_LEVELS 4                         /* gosub levels a task keeps */
#define PE_RE_CUT_ZONES 160                    /* camera switch zones kept (PE_IMP_RDT_CUTS) */
#define PE_RE_WORKS 64                         /* objects: 0 player, 1 partner, 2-17 enemies, 18-49 scene objects, 50-63 doors */
#define PE_RE_PATCHES 512                      /* work_copy: values written into the room's script (a hash) */
#define PE_RE_MEMBERS 44                       /* MEMBER_BE_FLAG0 .. MEMBER_DAMAGE_CNT */
enum { PE_RE_MEMBER_ID = PE_RE2_MEMBER_ID, PE_RE_MEMBER_TYPE = PE_RE2_MEMBER_TYPE, PE_RE_MEMBER_SCE_FLAGS = PE_RE2_MEMBER_SCE_FLAG, PE_RE_MEMBER_SCE_FREE0 = PE_RE2_MEMBER_SCE_FREE0, PE_RE_MEMBER_SCE_FREE1 = PE_RE2_MEMBER_SCE_FREE1,
       PE_RE_MEMBER_SCE_FREE3 = PE_RE2_MEMBER_SCE_FREE3,
       PE_RE_MEMBER_DEST_X = PE_RE2_MEMBER_DEST_X, PE_RE_MEMBER_DEST_Z = PE_RE2_MEMBER_DEST_Z,
       PE_RE_MEMBER_AT_SCE_NO = PE_RE2_MEMBER_AT_SCE_NO, PE_RE_MEMBER_POS_X = PE_RE2_MEMBER_POS_X, PE_RE_MEMBER_POS_Y = PE_RE2_MEMBER_POS_Y, PE_RE_MEMBER_POS_Z = PE_RE2_MEMBER_POS_Z, PE_RE_MEMBER_CDIR_Y = PE_RE2_MEMBER_CDIR_Y,
       PE_RE_MEMBER_NFLOOR = PE_RE2_MEMBER_NFLOOR, PE_RE_MEMBER_ROUTINE0 = PE_RE2_MEMBER_ROUTINE0, PE_RE_MEMBER_ROUTINE1 = PE_RE2_MEMBER_ROUTINE1,
       PE_RE_MEMBER_ROUTINE2 = PE_RE2_MEMBER_ROUTINE2 };

typedef enum {
    PE_RE_ZOMBIE_IDLE, PE_RE_ZOMBIE_PURSUIT, PE_RE_ZOMBIE_CRAWL, PE_RE_ZOMBIE_PRONE,
    PE_RE_ZOMBIE_CORPSE, PE_RE_ZOMBIE_FEEDING, PE_RE_ZOMBIE_SCRIPT, PE_RE_ZOMBIE_UNSUPPORTED
} PeReZombieMode;

PeReZombieMode pe_re_zombie_mode(unsigned type, int routine);
#define PE_RE_SLOTS 256                        /* zone ids */
#define PE_RE_WORK_F_ATARI 0                   /* the zone hit in front of the player (SCE_AT.C) */
#define PE_RE_WORK_U_ATARI 1                   /* the zone hit under the player */
#define PE_RE_WORK_USE_ID 2                    /* the item last used */
#define PE_RE_WORK_GET_ID 3                    /* the item last picked up */
#define PE_RE_WORK_STAGE 0x18                  /* Stage_no, Room_no, Cut_no (MEM_CARD.H's SaveData order) */
#define PE_RE_WORK_ROOM 0x19
#define PE_RE_WORK_CUT 0x1A
#define PE_RE_WORK_RANDOM 0x1D                 /* Sce_random: rolled each frame, at room entry and by sce_rnd */
#define PE_RE_WORK_DEF_EM_SET 0x21             /* Def_em_set, Def_aot_set: -1 as a room is entered */
#define PE_RE_WORK_DEF_AOT_SET 0x22
#define PE_RE_WORK_ROOM_OLD 0x1B               /* the room before: room + (stage + 1) * 256 */
/* The partner's life and poison, which RE2 keeps in SaveData Dummy[0] and Dummy1[1]: outside the 256
 * words the scripts reach (F_atari on), so RE-Play keeps them in two of the work words no script uses
 * (they lie in Pri_be_flg's place, which RE-Play keeps as flags). STATE bit 0 is Dummy1[1] bit 0
 * (poisoned), bit 15 says LIFE has been set (a save from before this reads as a new game's 200). */
#define PE_RE_WORK_SPL_LIFE 0xFE
/* The player's poison, RE2's G.Player.Poison_timer and Poison_down, kept beside them: the timer is
 * only ever 0 or the 0x1518 a poisoning hit sets (nothing counts it down), and Poison_down counts the
 * 31 frames between each point of life lost (PLAYER.C Player_move). */
#define PE_RE_WORK_POISON 0xFC
#define PE_RE_WORK_POISON_DOWN 0xFD
#define PE_RE_POISON_HIT 0x1518                /* ESP_R.C: what a poisoning hit sets the timer to */

/* SPL_TBL.H's sub-player speed tables as RE-Play has them (speed, turn) by row: Id - 0x40 for people,
 * Id + 0x10 for the players (pe_re_scd.c) */
extern const uint8_t (*const pe_re_subpl_walk)[2], (*const pe_re_subpl_run)[2], (*const pe_re_subpl_back)[2],
                     (*const pe_re_subpl_ato)[2], (*const pe_re_subpl_dir)[2];
#define PE_RE_WORK_SPL_STATE 0xFF
#define PE_RE_SPL_MAX_LIFE 200                 /* SCE2.C Splc_ret, Evt_next2; TITLE.C's new game */

typedef struct {
    uint8_t bits[PE_RE_FLAG_GROUPS][32];
    int16_t work[PE_RE_WORK];                  /* the game's work variables (not in the save yet) */
} PeReFlags;

int pe_re_flag(const PeReFlags *f, unsigned group, unsigned bit);
void pe_re_flag_set(PeReFlags *f, unsigned group, unsigned bit, int on);
/* Bit index in PE_RE_FG_MAP for (stage, room), or -1 if out of range (stage >= 8 or room >= 32). */
int pe_re_map_bit(unsigned stage, unsigned room);
/* SND.C Snd_se_stad: the waves (one-based, the importer's waveNN) that SE `se` of a bank plays, from the
 * bank's EDT table and its VAB header ("pBAV"). 0 when the entry is empty or doesn't fit. */
unsigned pe_re_se_waves(const uint8_t *edt, uint32_t edt_len, unsigned se, const uint8_t *vh, uint32_t vh_len,
                        uint8_t out[8]);
/* The same, with what Snd_se_stad keys each tone with: its VAB volume (0 to 127, both sides) and the note
 * it's played at, the tone's lowest (min), as semitones from its centre note. The fine tune it passes is the
 * tone's own shift, so only the note moves the pitch (2 ^ (semis / 12) of the wave's own rate). */
typedef struct { uint8_t wave, vol; int8_t semis; } PeReSeTone;
unsigned pe_re_se_tones(const uint8_t *edt, uint32_t edt_len, unsigned se, const uint8_t *vh, uint32_t vh_len,
                        PeReSeTone out[8]);
/* A door file's EDT length: its 16-byte head (DoorScene EDT0) is the PS1's DOOR_SND_HEAD cut down, the EDT
 * table, then Vh_offset, which points just past the head at the VAB. Where a word that would be Vh_offset
 * reads 16 the table stops before it; otherwise all 16 bytes are taken as table. */
uint32_t pe_re_door_edt_len(const uint8_t *head, uint32_t n);
/* How SE `se`'s entry maps onto the bank, by the same walk as pe_re_se_tones: EMPTY (no entry, or all
 * 0xFF), OK (every tone it keys has a wave in the bank), PARTIAL (some keyed tones have none, so a voice
 * stays silent), BROKEN (it keys no wave at all, or the header isn't a VAB). For audits (pe_re_audio.h). */
typedef enum { PE_RE_SE_EMPTY, PE_RE_SE_OK, PE_RE_SE_PARTIAL, PE_RE_SE_BROKEN } PeReSeMap;
PeReSeMap pe_re_se_map(const uint8_t *edt, uint32_t edt_len, unsigned se, const uint8_t *vh, uint32_t vh_len);

/* Number tables from the player's own RE2 executable (the importer's PE_IMP_EXE_TABLES_ID): SND.C LRVT (and the
 * byte after it, which Snd_se_3D reads at the edge), PANVT, MIZU_SYS.C Div_prim_coord and ST_SUB04.C's map
 * tables and ST_SUB00.C's locked-door marks (pe_re_map.h). */
typedef struct {
    uint8_t lrvt[129], panvt[128];
    uint8_t div_coord[13][8];
    uint8_t map[PE_IMP_EXE_MAP_SIZE];
    uint8_t map_locks[PE_IMP_EXE_MAP_LOCKS][8];
    uint8_t have_sound, have_div, have_map, have_map_locks;
} PeReExeTables;

/* SND.C Snd_se_3D: the two sides' volumes (0 to 127) for a sound at pos heard from the camera at eye looking
 * at target, as SND.C works them out: the far side by the angle off the view (LRVT), both lowered by the
 * distance (PANVT), and by 65 in 100 when a wall (attribute 0x8400) stands between the eye and a point
 * 1500 above the sound, unless flag is 2. room may be NULL (no walls). */
void pe_re_scd_sound_3d(const PeReExeTables *t, const PeRe2RoomCollision *room, const int32_t eye[3],
                        const int32_t target[3], const int32_t pos[3], unsigned flag, uint8_t *left, uint8_t *right);
/* EM_SUB.C Direction_ck and SND.C Snd_se_dir_ck: the angle from (bx, bz) to (tx, tz), 4,096 to a turn,
 * through the slope dz * 4096 / dx as RE2 divides it (towards 0). */
int pe_re_scd_direction(int32_t bx, int32_t bz, int32_t tx, int32_t tz);

typedef struct { uint8_t id, sce, sat; uint8_t data[6]; } PeReReset;

enum { PE_RE_KENDO = 0x48, PE_RE_ACTOR_PARTS = 32, PE_RE_PART_FX_MAX = 32 };
/* Works whose models have parts a script can burst or drop (Sce_parts_bomb / Sce_parts_down act on
 * pSin_parts_ptr + part of any work): the player (0), the partner (1) and the enemies (2-17). The scene
 * objects (works 18-49) each have one piece, Parts, embedded in OBJ_MODEL_WORK: OM.C only reads its
 * burst (Be_flg & 8), draws the model as flying pieces and counts the drawn frames (Free Cnt0) to 30,
 * when the object's own Be_flg goes to 0 and it is gone. A drop (Be_flg 0x20) on one shows nothing. */
enum { PE_RE_PART_WORKS = 2 + PE_RE_ENEMIES_MAX, PE_RE_OBJECT_WORK0 = 18, PE_RE_OBJECT_WORKS = 32,
       PE_RE_OBJECT_BURST_FRAMES = 30, PE_RE_PART_NO_SLOT = 0xFF };
/* PLACED: drawn where `at` and `turn` say, which its own game's code moves; SCATTERED: the same with each face
 * `push` along its normal, at colour `rgb`, unlit */
typedef enum { PE_RE_PART_ATTACHED, PE_RE_PART_BURST, PE_RE_PART_FALL, PE_RE_PART_PLACED, PE_RE_PART_SCATTERED } PeRePartAction;

/* Why a command was stepped over. Every place RE-Play steps over a command names one of these, and each
 * game's list (pe_re_skip.h) says what that costs the player, so nothing is skipped without a name and a
 * new skip can't be added without saying what it loses (the session test checks every form is listed). */
typedef enum {
    PE_RE_SKIP_NO_HANDLER,                     /* an opcode nothing in RE-Play runs */
    PE_RE_SKIP_NO_TASK,                        /* RE-Play's own handler had no task to run it on */
    PE_RE_SKIP_PLACE,                          /* a work the host can't place (no place hook) */
    PE_RE_SKIP_MUSIC_CHANNEL,                  /* a music command on a channel past the three kept */
    PE_RE_SKIP_MUSIC_TABLE,                    /* a room music table the host didn't take */
    PE_RE_SKIP_SOUND,                          /* a sound with no audio, or from a bank RE-Play doesn't play */
    PE_RE_SKIP_EFFECT,                         /* an effect RE-Play can't place or doesn't have */
    PE_RE_SKIP_NO_WORK,                        /* a command on a work RE-Play doesn't keep */
    PE_RE_SKIP_MOTION,                         /* a scripted move RE-Play can't play on that work */
    PE_RE_SKIP_PARTS,                          /* a part burst or drop on a work with no such part */
    PE_RE_SKIP_FORMS
} PeReSkipForm;

typedef struct {
    uint32_t seq;
    uint8_t action;
    uint8_t rgb[3];
    int16_t heading, speed, vertical_speed, gravity, drag;
    int16_t spin[3];
} PeRePartCommand;

typedef struct PeRePartFx {
    uint32_t seq;
    uint8_t slot, kind, part, action;          /* slot: the enemy's (0-15), PE_RE_PART_NO_SLOT for any other */
    uint8_t work;                              /* the work it's on: 0 player, 1 partner, 2-17 enemies */
    uint8_t rgb[3];
    int16_t heading, speed, vertical_speed, gravity, drag;
    int16_t spin[3];
    int16_t actor_x, actor_y, actor_z, actor_dir;
    int32_t at[3];                             /* PLACED and SCATTERED: in the room */
    int16_t turn[3];                           /* about x, y and z, 4096 to a circle */
    int32_t push;                              /* SCATTERED: times each face's normal >> 10 */
} PeRePartFx;

/* the neck's turn limits, for the player and the people (PLAYER.C / SPL.C: L_rot_y, L_rot_z of part 8) */
enum { PE_RE_ACTOR_EDITS = 8, PE_RE_NECK_YAW_MAX = 0x200, PE_RE_NECK_PITCH_MAX = 0x138 };
typedef struct {
    uint8_t part;
    uint8_t pos_set, rot_set;        /* bit k: pos[k] / rot[k] replaces the model's */
    int16_t pos[3], rot[3];
} PeReActorPartEdit;

/* An enemy routine a stand-in follows step by step (PeReScdRun.em_routine). */
typedef struct {
    uint8_t routine, step, bank, move, move_cnt, timer;
    uint8_t hokan;                             /* Hokan_flg: the frames left of easing out of the pose before */
    int16_t spd_base[3];                       /* EM_SUB.C Spd_get's Spd_base: the travel read last */
    int16_t spd[3];                            /* the step Spd_get gave last (Spd_x, y, z), kept between frames */
    int16_t base[3];                           /* Base_pos: where a clip's own travel is laid from (Null_pos_set) */
} PeReEnemyRoutine;

typedef struct PeReSceneActor {
    uint8_t slot, kind, move;
    uint16_t frame;
    int16_t x, y, z, dir;
    int16_t dir_x, dir_z;            /* full 3D pitch & roll (Super_on / Super_set / work Cdir_x/z) */
    int16_t part_y[3]; /* EM3F: parts 1, 2 and 4/6/8/10 */
    uint8_t absolute_parts;
    uint8_t field_pose;              /* field clip laid over the actor's simulated position */
    uint8_t direct, room_clip, reverse, start_frame, destination_pose;
    uint8_t loop;                    /* a direct clip that loops (Sce_flg 0x04) rather than holding its last frame */
    /* A direct clip's bank (PE_RE_CLIP_*): `move` counts from the start of that bank, not of the
     * actor's whole move list. own_from_player: Model_type 0x40, the own bank is the player's. */
    uint8_t clip_bank, own_from_player;
    uint16_t ease;                   /* 4096ths of the pose drawn before kept in this one, mixed in once for each `eased` */
    uint32_t eased;
    /* The model whose clip_bank holds the clip: `kind` itself, or for a sub bank one borrowed from
     * another model (Sce_em_set's Model_type 0x80, or a grabber handing its sub bank to its victim);
     * pe_re_scd_clip_model. */
    uint8_t clip_kind;
    char bank[PE_IMP_ID_MAX];        /* the asset that holds clip_bank's moves (or the room's), when known */
    /* Plc_neck: the head's turn from the body (4096 a full turn; yaw as dir, pitch > 0 down), clamped
     * as a neck can; 0, 0 when it looks ahead. */
    int16_t neck_yaw, neck_pitch;
    /* Parts_set, with its own field numbers (SCENARIO.H PARTS_*, through pe_re2_decomp.h): Be_flg's
     * low half without PARTS_BE_PRESENT hides part n (bit n of part_hidden); Cdir x, y, z replace its
     * angles. The colour fields and Be_flg's high half are kept, not drawn. RE2's Parts_set has no
     * position fields, so it never sets an edit's pos. */
    uint32_t part_hidden;
    /* parts that turn into their twins (pe_re_twins.h): what is drawn in each part's place now */
    PeReTwinLook twins;
    uint16_t painted;                /* the marks it is repainted for (PeReGamePack.repaint) */
    const PeReRepaint *opening;      /* how far it is repainted as something comes out of it (pe_re_carrier.h), over that */
    uint8_t wears;                   /* what hangs on them shows (pe_re_spare.h) */
    uint8_t nedits;
    PeReActorPartEdit edit[PE_RE_ACTOR_EDITS];
} PeReSceneActor;

enum { PE_RE_EFFECT_MAX = PE_RE_ESP_SLOTS };
/* An effect sprite as TRANS.C draws it this frame, from ESP.C's pool (pe_re_esp.h, which runs the
 * game's own move routines): where it is, which of its animation frames shows, and how. */
typedef struct PeReEffect {
    int x, y, z;
    /* Id, Type (its palette is type >> 3), Id2 (the *2 calls' tag: handle, tagged when not 0), Mag's
     * high byte; the work it was started on (SCE2.C Get_matrix's kind and number) */
    uint8_t id, type, handle, scale, attachment, target, tagged, hidden;
    uint8_t frame;                             /* Anm_cnt: the SSEQUENCE frame drawn */
    /* Mag is the script's 16-bit Bit (0x1000 is 1.0); Transx/Transy its move step's stretch. Flat
     * (Be_flg 0x200) is a quad in the scene (Esp_trans_3d), lying along ax and ay, whose size also grows with
     * the camera's projection distance; else a sprite facing the camera. Half (Be_flg 0x1000) draws it
     * semi-transparent (code 0x2E) with the blend in its Tpage's abr bits; else opaque (0x2C). */
    uint16_t mag, transx, transy;
    uint8_t flat, half, abr;
    uint8_t routine;                           /* Routine0, the ESP.C Esp_tblj index now running */
    /* flat: the ways the picture's x and y run in the scene (the first two columns of m * RotMatrix(Cdir)),
     * 4096ths, in the frame x, y, z are in (body_off's, for one on a body) */
    int16_t ax[3], ay[3];
    PeImpRe2CoreEffect common;                 /* borrowed from the active session bank */
    /* On the player's (attachment 0x80 | part) or partner's (0xA0 | part) body: that RE2 part's joint
     * plus one (PE_JOINT_*, pe_imp_rig.h; 0 none) and the offset from it, turned with the body.
     * pe_re_scd_effects places it at the body's origin; a host that draws that body can move it to
     * its own bone for the joint. The partner's (0xA0) offset is in the part's own frame instead, not
     * turned, as the partner is drawn with RE2's model and its part (attachment & 31) can be posed. */
    uint8_t body_joint;
    int16_t body_off[3];
} PeReEffect;

/* A scripted clip (plc_motion). For the player, the partner and people (0x40 up) the mode picks the
 * bank as Spl_Scenario does (SPL_SCE.C): 0 the room's clips, 1 the actor's own, 2 and 3 its two sub
 * banks; 10-13 the same with authored root motion (not applied yet). Sce_flg: 0x04 loops it (else it
 * holds its last frame), 0x08 plays it at double speed, 0x10 at half (EM_SUB.H SCE_FLG_*). */
enum { PE_RE_CLIP_ROOM, PE_RE_CLIP_OWN, PE_RE_CLIP_SUB0, PE_RE_CLIP_SUB1,
       PE_RE_CLIP_WEAPON,                      /* the player's only: the moves of the weapon in run->scene_weapon */
       PE_RE_CLIP_LEGACY = 0xFF };
typedef struct {
    uint8_t active, move, reverse, next;
    uint8_t routine;                           /* a walk or idle clip the actor's scenario routine plays, not a script's */
    uint16_t elapsed;                          /* sequence frames played: one per 30 Hz script tick, by its speed */
    uint8_t reset_parts, direct, start_frame;
    uint8_t mode, bank, loop, speed, half;     /* plc_motion's mode, PE_RE_CLIP_*, loop, 2 double 0 half 1 normal */
    uint16_t ticks;                            /* frames since it started, whatever its speed */
    uint16_t ease;                             /* 4096ths of the pose before kept in this one (Joint_move's Hokan) */
    uint32_t eased;                            /* the tick that pose came with: it is mixed in once */
} PeReSceneMotion;

typedef struct {
    uint8_t moving, owned, mode;
    uint16_t arrival;                          /* the Room_flg bit to set on arrival, plus one (0 none) */
    int16_t x, z;
    /* RE2's scenario walks (SPL_SCE.C Spl_sce04-09): `retail` when the actor has a row in the speed
     * table. Phase 0 turns toward the point, phase 1 steps `speed` a tick along the facing while
     * steering by `turn`. */
    uint8_t retail, phase;
    int16_t speed, turn;
} PeReActorDestination;

/* Advance in RE2 room units, returning true on arrival. Facing is RE2 yaw. */
enum { PE_RE_DEST_TURN = 0x15, PE_RE_DEST_STAIRS = 0x12 };   /* Plc_dest's turn in place; its walk that climbs stairs */
int pe_re_actor_destination_step(PeReActorDestination *dest, double *x, double *z, int *facing);

typedef struct {
    uint8_t status;                            /* 0 idle */
    int16_t proc;                              /* the main script's procedure it started on (-1 init) */
    int8_t work;                               /* work_set's object, -1 none */
    int16_t spd[12];                           /* speed_set: speed x/y/z, turn x/y/z, then their accelerations */
    int8_t sub;                                /* gosub level */
    int8_t ifel[PE_RE_LEVELS], loop[PE_RE_LEVELS], loop_if[PE_RE_LEVELS][4];
    uint32_t pc, ret[PE_RE_LEVELS];
    uint32_t ifend[PE_RE_LEVELS][8];
    uint32_t lstack[PE_RE_LEVELS][4], lbreak[PE_RE_LEVELS][4];
    int16_t lcnt[PE_RE_LEVELS][4];
    /* SCE_TASK's other fields, for pe_re_sce.c, which runs RE2's own handlers on the task */
    uint8_t routine0, level;                   /* Routine0, Task_level */
    int8_t sp;                                 /* pS_SP, as an index into ifend (Stack) counted from ifend[0][0] */
    uint32_t r_no_bak;                         /* R_no_bak */
} PeReScdTask;

/* MAIN.C's four screen fades (Main.Fade): a full-screen tile whose brightness (Kido, 0 to 0x7FFF; below 0
 * the fade is off) steps by Add each frame, in the colours its mask lets through, blended by the GPU's
 * semi-transparency mode (Hrate). */
#define PE_RE_FADES 4
typedef struct {
    int16_t kido, add;
    uint8_t on, blend, mask;
    uint8_t shown, rgb[3];                     /* this frame's tile, as System_trans set it */
} PeReFade;

/* SCE2.C's actor and room looks, kept as the scripts set them, for a host that draws them (RE-Play
 * draws none yet) and for the scripts' own member reads. Actor entries are by work (0 the player, 1
 * the partner, 2 on enemies). All of it is the room's: cleared on entry. */
#define PE_RE_LOOK_ACTORS 18                   /* the player, the partner, 16 enemies */
#define PE_RE_LIGHT_EDITS 32
#define PE_RE_PART_EDITS 32
#define PE_RE_DOOR_MODELS 14                   /* work_set type 5's door works */
#define PE_RE_ESPR3D 16
#define PE_RE_LINES 240                        /* the screen's scanlines */
#define PE_RE_VIB_REQS 8                       /* per motor (the game queues 32) */
enum { PE_RE_LIGHT_POS, PE_RE_LIGHT_KIDO, PE_RE_LIGHT_COLOR };
/* index 0-2 a light; a COLOR edit of index 3 is the ambient colour (LIGHT_CUT_DATA Col[3]) */
typedef struct { uint8_t cut, kind, index, axis; int16_t value; uint8_t rgb[3]; } PeReLightEdit;
typedef struct { uint8_t work; int8_t part, field; int16_t value; } PeRePartEdit;
typedef struct {
    uint8_t set, id, type, be, model;
    uint16_t attr2;                            /* 0x10: on door (attr2 & 15)'s matrix; 0x100: its brightness
                                                * ramps; 0x800: Door_exit's closing sound; 0x1000: brighter
                                                * ambient (DOOR.H DOOR_ATTR2_*) */
    int16_t attr, pos[3], dir[3];
    uint16_t ramp, rgb;                        /* DOOR_WORK.Free and its colour (0x80 as set, 0 to 0x100 ramping) */
} PeReDoorModel;
typedef struct {                               /* Sce_espr3d_on / on2: a 3D sprite on a work's matrix */
    uint8_t on2, arg, kind;
    int8_t target;
    uint16_t d0, bit;
    int16_t pos[3], pos2[3], dir_y;
} PeReEspr3d;
typedef struct PeReMirror {
    uint8_t on, flg;
    int16_t pos, min, max;
} PeReMirror;
typedef struct { uint8_t on, pow; int16_t time, delay, step; uint16_t pow_cur; } PeReVibReq;
/* A crate's fall: the way it goes, its speeds along, turning and down, how far it has turned, its frames,
 * and the ground it lands on */
typedef struct { int8_t dx, dz; int16_t along, turn, turned, down, frame, ground; } PeReThingFall;
/* Her pushing: the step she is at and its frame (`shown`: the ones to draw), the way she pushes (the game's
 * angle) and how far she goes a frame */
typedef struct { uint8_t step, frame, shown, shown_frame, begun, speed; int16_t dir; } PeRePush;
/* OM.C's Cc_parts slot: ctr (0x80 a colour change, 0x40 a texture change, the low bits the step), cnt,
 * wait, num as the game keeps them (cnt a byte), the block shown last (frame) and whether the room's
 * Sce_col_chg_init found it (inited) */
typedef struct PeReColorCycle { uint8_t set, ctr, cnt, wait, num, frame, inited; } PeReColorCycle;

typedef struct {
    uint8_t floor_set[32];                     /* Flr_set: 0 as built, 1 the floor record on (floor word's 0x80 clear), 2 off */
    int16_t super[PE_RE_WORKS];                /* Super_set: the work's parent, 0x100 | Sup_val, 0 none */
    uint8_t super_part[PE_RE_WORKS];           /* Super_set's Sup_no when bit 7 names a part of a person's or
                                                * an enemy's body (0x80 | part), else 0 */
    /* Plc_neck: the record, then EM_SUB.C Rot_neck's state, stepped each frame: Neck_flg, the point
     * (its scratch for nodding and shaking), and the head's turn from the body (N_rot_y, N_rot_z) */
    struct { uint8_t set, flags; int16_t point[3]; uint16_t attr; int16_t turn_y, turn_z; } neck[PE_RE_LOOK_ACTORS];
    uint8_t player_neck_cnt;                 /* PLAYER.C Pl_neck: 45-frame target scan cadence */
    uint8_t quake_ctr;                       /* LINE_SCR.C Line.Quake_ctr0: 0..15 quake table index */
    struct { uint8_t set, rgb[3]; int16_t half_x, half_z, off_x, off_z; } shadow[PE_RE_LOOK_ACTORS];   /* Kage_set */
    PeReColorCycle color_cycle[PE_RE_WORKS];   /* Obj_model_set's Cc_parts slot, Col_chg_set */
    uint8_t item_action[32];                  /* an item zone's object model: its action byte (0 once taken) */
    PeRePartEdit part_edit[PE_RE_PART_EDITS];  /* Parts_set, the latest per (work, part, field) */
    int nparts;
    int rbj_resets;                            /* Rbj_reset: the room's moves reloaded (ROOM.C Replace_rdt) */
    /* The room's moves (RDT section 22) Rbj_reset left, by their first index, in order; before any
     * Rbj_reset (rbj_set 0) every one is there */
    uint8_t rbj_set, rbj_count, rbj_kept[64];
    PeReLightEdit light[PE_RE_LIGHT_EDITS];    /* Light_*_set(2), the latest per (cut, kind, index, axis) */
    int nlight;
    PeReMirror mirror;                         /* Mirror_set */
    uint8_t mizu_div;                          /* Mizu_div_set: water ripple strips */
    uint8_t scroll_set;
    int16_t scroll_y;                          /* Sce_scr_move: the background's vertical scroll */
    uint8_t line_on, line_ot;                  /* Sce_line_start: where this frame's moves chain */
    int16_t line_prio;
    uint8_t line_set[PE_RE_LINES];             /* Sce_line_main this tick: line n from (dx, dy) */
    int16_t line_dx[PE_RE_LINES], line_dy[PE_RE_LINES];
    int nlines;
    PeReDoorModel door[PE_RE_DOOR_MODELS];     /* Door_model_set */
    uint8_t espr_ctrl[5];                      /* Sce_espr_control's last record */
    int espr_ctrls;
    PeReEspr3d espr3d[PE_RE_ESPR3D];           /* the latest Sce_espr3d_on / on2 calls, oldest first */
    int nespr3d;
    PeReVibReq vib[2][PE_RE_VIB_REQS];         /* Vib_set0 (small motor), Vib_set1 / Vib_fade_set (large) */
    uint8_t rumble[2];                         /* this tick's motors: small 0/1, large 0-255 */
    uint8_t map_hint;                          /* St_map_hint: the status screen's map, plus one; 0 none */
    int map_hints;
    /* St_map_hint as GAME.C's door demo goes on with it: 1 waits for the message and fade 0, 2 fades
     * out, 3 the map is up (the scripts and the room wait), 4 fades back in; 0 none */
    uint8_t map_phase, map_wait;
    /* Aot_on on a door that opens or a typewriter: SCE_AT.C's Sce_Door / Sce_Save raise Stop_flg's top
     * byte right in the command, so the frame's later commands see the game stopped; RE-Play takes the
     * door or the save once the frame is done (pe_re_scd_aot_stops_release), and the stops as they were
     * before come back then, as the door's room swap or the save screen's end gives them back. */
    uint8_t aot_stopped, aot_stop_keep[4];
    uint8_t map_stop[4];                       /* Game.Stop_bak: Stop_flg as the command found it */
} PeReLooks;

typedef struct {
    int ran;                                   /* 1: the scripts ran (else every record is live) */
    uint32_t live[PE_RE_LIVE_MAX];             /* RDT offsets of zone instructions that ran */
    int nlive;
    uint32_t slot[PE_RE_SLOTS];                /* each zone id's instruction (RDT offset), 0 none */
    PeReReset reset[PE_RE_RESETS_MAX];         /* aot_reset, in order */
    int nreset;
    int executed, skipped, stopped;            /* instructions run, skipped (not handled), tasks ended for never
                                                * yielding (pe_re_run_guard.h) */
    PeReRunGuard guard;                        /* how long a task has run since it yielded; the longest so far */
    uint32_t hung_at;                          /* the last task ended for never yielding: where it stood */
    uint8_t hung_level;                        /* and its task level */
    uint8_t first_skipped;                     /* an opcode skipped, for the log */
    uint16_t skipped_by_op[256];               /* how often each skipped opcode was met (saturates) */
    uint16_t skipped_by_form[PE_RE_SKIP_FORMS];  /* and why (PeReSkipForm; saturates) */
    int message;                               /* message_on's message, waiting to be shown; -1 none */
    unsigned movie_request;                    /* Movie_on ID plus one, 0 when idle: the scripts go on, and the
                                                * movie plays once the frame's scripts are done (the last asked) */
    int messages;                              /* message_on run so far */
    uint8_t stop_held;                         /* Message_on's stop bits are on until the message closes */
    uint8_t asking;                            /* the message asks a question and waits for its answer */
    uint8_t stop_keep[4];                      /* Stop_flg (PE_RE_FG_STOP 0-31) from before them (MOJIDISP.C Stop_keep) */
    PeReScdTask task[PE_RE_TASKS];
    uint32_t sec[2], len[2];                   /* init and main scripts in the room file */
    int waiting;                               /* tasks running after the last tick */
    uint8_t aot_on[PE_RE_AOT_ON_MAX];          /* aot_on: zones the scripts set off, for the caller (doors, items,
                                                * messages, saves, the screens; events, flags and water act inside
                                                * the command) */
    uint8_t zone_nothing[PE_RE_SLOTS / 8];     /* zone ids an item zone set as Nothing: its item was already taken
                                                * when Item_aot_set ran (until the id is set or reset again) */
    uint32_t enemy[PE_RE_ENEMIES_MAX];         /* sce_em_set instructions that ran (RDT offsets); of one another
                                                * enemy bore, that one's, with its own slot + 1 above PE_RE_ENEMY_AT */
    uint8_t sound_cues[16], sound_count;
    /* each cue's bank: PE_RE_SOUND_ROOM (the room's own, bank 2), or the core bank (Snd bank 4) or a
     * weapon's bank (Snd bank 1) or'ed with that bank's file number (COREnn, ARMSnn) */
    uint8_t sound_bank[16];
    /* each cue's two sides as Snd_se_call keys them (0 to 127, before Volume_Se): a flat sound at its
     * tone's VAB volume, a 3D one at Snd_se_3D's (pe_re_scd_sound_3d), a bank the host resolves at 127.
     * And its pitch, in semitones from the wave's own rate. */
    uint8_t sound_left[16], sound_right[16];
    int8_t sound_semis[16];
    /* the player in water, for PLAYER.C's wading: the surface y the player's water zone gives
     * (G.Player.Water, 0 for none) and whether she walked since the last tick; the session sets both */
    int16_t player_water;
    uint8_t player_walking;
    uint8_t door_se[8], door_se_count;         /* a door's script: Se_on in its own bank, for the caller (it clears them) */
    uint8_t door_close_sound;                  /* a door's script: a Door_model_set with attr2 0x800 ran */
    uint16_t door_frames;                      /* a door's script: frames run (DOOR.C pDoor->Ctr2) */
    uint16_t voice_track;
    uint8_t voice_mode, voice_pending, voice_busy, voice_managed, voice_volume, voice_volume_set;
    uint32_t bgm_revision[3];
    uint8_t bgm_command[3];
    uint8_t bgm_volume[2];                     /* Sce_bgm_control's master volume plus one, 0 none: the main
                                                * VAB's (channel 0), the sub VAB's (1 and 2), SND.C Snd_bgm_ctr */
    int camera, camera_old;                    /* the camera now (the caller keeps it current), the last */
    int cut_old;                               /* SCE0.H Sce.Cut_old: the camera before the last Cut_chg or
                                                * Cut_old (a zone's switch leaves it) */
    int camera_lock;                           /* the scripts hold the camera: zones don't switch it */
    int bg_drawn, bg_camera;                   /* STAT_BG_JUST_DRAWN's ticks left, the camera it last saw */
    int picture_kept;                          /* Cut_chg with 0x80: the camera number moved on, the picture and
                                                * view stayed (SCE1.C clears Bg_chg_flg, so Swap_Cbuff draws no
                                                * new background) until the next real cut change */
    uint8_t cut_swapped;                       /* cut_replace has run: cut_to / cut_from below hold */
    uint8_t cut_to[256], cut_from[256];        /* cut_replace's camera swaps in the switch zones, both ways */
    uint8_t cut_stale;                         /* cut_replace renamed the switch zones the camera reads (G.Cccut_next)
                                                * after another camera: none switch until the camera changes */
    uint8_t cut_block;                         /* with cut_stale: those zones' own camera number in the room file */
    int cut_stale_camera;                      /* with cut_stale: the camera it holds for */
    uint16_t cut_be[PE_RE_CUT_ZONES];          /* cut_be_set: switch zone n (RVD order) on or off, 0x100 | its
                                                * Be_flg (0: as built) */
    uint16_t arrived[PE_RE_WORKS];             /* plc_dest's arrival flag (Room_flg bit) plus one per walker, to set
                                                * before the scripts next run (every frame under HOLD_STEP); 0 none.
                                                * Bit 0 counts: SCE2.C Plc_dest keeps Set_no as given (2-02, 4-09). */
    PeReActorDestination player_dest;
    uint8_t player_row;                        /* the player's row in RE2's walk tables (Id + 0x10); 0 unknown */
    PeReActorDestination enemy_dest[PE_RE_ENEMIES_MAX];
    struct { uint8_t kind; int16_t x, y, z; } em_swarm[PE_RE_SWARM_MAX];    /* kind 0: none */
    PeReActorDestination partner_dest;         /* Plc_dest on work 1 (the partner), walked as a person's */
    PeRePartCommand parts[PE_RE_PART_WORKS][PE_RE_ACTOR_PARTS];   /* by work: player, partner, enemies */
    PeRePartCommand object_burst[PE_RE_OBJECT_WORKS];  /* a scene object bursting (works 18-49) */
    uint8_t object_burst_frames[PE_RE_OBJECT_WORKS];   /* frames it has burst for; at 30 the object goes */
    uint32_t object_bursts_done;                /* objects a burst took away this room */
    uint32_t part_cmd_seq;                      /* increments on every 0x7A/0x7B part burst/detach */
    uint8_t actor_stopped[PE_RE_WORKS];         /* plc_stop suspends the active scripted action */
    int16_t works[PE_RE_WORKS][PE_RE_MEMBERS]; /* the objects' fields (the player's kept current by the caller) */
    int player_set;                            /* pos_set / dir_set moved the player: works[0] */
    struct { uint32_t at; int16_t value; uint8_t wide; } patch[PE_RE_PATCHES];  /* work_copy's script patches,
                                                * by address (0 empty) */
    int npatch;
    uint16_t sca_id[256];                      /* sca_id_set: box slot -> its Id's top bits | 1 (0: as built) */
    int sca_changed;                           /* set when one changes: the caller tells the walker, clears it */
    uint8_t em_busy[16];                       /* enemy stand-ins: frames left on a scripted order (see the .c) */
    uint16_t em_prone;                         /* defeated bodies still controlled by the room */
    uint8_t em_ready[16];                      /* emergence acknowledged, even after the script clears its reply */
    uint8_t alligator_chosen;                  /* the player chose how to enter the battle in 4-0A */
    uint8_t em_dead[16];                       /* beaten (pe_re_session_beaten): 1, then 2 once the stand-in saw it
                                                * (the Alligator's: 3 once it let the player go) */
    uint8_t dog_alarm;                            /* first sleeping dog to hear a disturbance */
    uint8_t em_alerted[16];                    /* room-local awareness survives movement and camera cuts */
    uint16_t em_idle_ticks[16];                /* standing zombie's time since script release */
    uint16_t em_dead_frames[16];               /* frames since it was beaten, while its body stays (its pool grows) */
    uint8_t partner_model_type;                /* Sce_em_set's Model_type for work 1 (Em_no 0xFF) */
    /* SPL_AUTO.C's state for the partner following the player (Routine_0 1): Routine_1, Routine_2
     * (0 until the routine's first frame), Timer0 and Timer1, and D_life_u (0 well, 1 hurt, 2 badly) */
    uint8_t partner_routine, partner_step, partner_life_u, partner_hurt_left;   /* the last: 1 while a hit or her death plays */
    uint8_t partner_timer[2];
    /* What she knows of the enemies and the player, told before each of her frames (pe_re_session.c; the game's own
     * rules, PeReGamePack.partner_frame), and what comes of it */
    struct {
        uint8_t type;                          /* how the enemies she sees stand about her: 0 none near */
        uint8_t moved_on;                      /* that has changed: she gets going */
        uint8_t hangs_back;                    /* the point she goes to is the one further behind the player */
        uint8_t sees, aims;                    /* there is a nearest one; she would shoot now */
        uint8_t player_moves;                  /* 0 he stands, 1 walks, 2 runs */
        uint8_t walled;                        /* a wall held her last step */
        uint8_t turning, apart;                /* she turns away from the wall; she has been left behind (or hides) */
        uint8_t stuck, sits;                   /* frames at a wall, or left of the turn from it; how far she sits down */
        int16_t turn_to, aside;                /* the way she turns from it, and by what each frame as she steps aside */
        int16_t x, z;                          /* the nearest's place */
        int32_t dist;
        uint16_t frames;                       /* how long the clip she plays is, 0 not known */
        uint32_t rnd;
    } partner_mind;
    /* ROOT_CK.C's route for her: Root_ck_cnt, and Dest_x and Dest_z once one is set */
    int8_t partner_flag;                       /* STAT_SUB_PLAYER once the scripts are done: 1 on, -1 off, 0 as it is */
    uint8_t partner_route_cnt, partner_way_set;
    int16_t partner_way[2];
    /* her climb onto a thing or drop off it as she follows (pe_re_partner_climb.h), and its rule */
    PeRePartnerClimb partner_climb;
    const PeRePartnerClimbRule *partner_climb_rule;
    uint8_t em_model_type[16];                 /* Sce_em_set's Model_type: 0x40 shares the player's own bank (EM_SET.C) */
    /* Move sets one enemy plays from another model (0 its own): per slot, the model Id whose sub bank 0
     * and 1 it uses. SCE2.C Sce_em_set: a new model with Model_type 0x80, of the same kind as the model
     * loaded before it, takes that one's sub banks; the same model again shares all of them. A grab
     * hands the grabber's sub bank 1 to its victim (EM10_S0.C). em_last_* is the model loaded last in
     * the room (Sce.C_id, C_kind; 0 none) and the sub banks it plays. */
    uint8_t em_sub_from[16][2];
    uint8_t em_last_id, em_last_kind, em_last_sub[2];
    /* An enemy routine a stand-in follows step by step (Mr. X's Em2a_117 and the others, the alligator's
     * Em23_ent): which (0 not begun, 0xFF over), its Routine_2, Move_no in `bank` (0xFF none), Move_cnt
     * (the frame Joint_move shows next) and Timer0. */
    uint32_t em_generation[16]; /* increases on placement, scoped to this room run */
    /* SCE_EM_SET_WORK's Motion and Ctr_flg by work (1 the partner), 0 none: the clip a figure is in as the
     * room opens (ROOM.C Em_init_move). Read once, after the scripts' first frame. */
    struct { uint16_t motion, flags; } em_start[2 + 16];
    PeReEnemyRoutine em_routine[16];
    int16_t em_lies[16][3];                    /* how the surface it is on lies (pSuper), RotMatrix's angles: 0 the floor */
    uint8_t em_climbs[16];                     /* its game's own routine for that has begun with it */
    /* Bodies that change shape (pe_re_shape.h): how each stands, what moves it, and the blood its change
     * throws this tick, on a part of enemy `slot` (Esp_call's bits and direction). */
    PeReShape em_shape[16];
    PeReShapeMotion em_shaping[16];
    struct { uint32_t bit; int16_t dir, ofs[3]; uint8_t slot, part; } em_burst[8];
    uint8_t em_burst_count;
    /* blood a field enemy's routine asked for since the last tick, at a part of it (pe_re_scd_enemy_blood) */
    struct { uint32_t bit; int16_t dir, ofs[3]; uint8_t slot, part, spit; } em_drip[24];
    uint8_t em_drip_count;
    struct { uint32_t bit; int16_t ofs[3]; uint8_t part; } partner_flash[2];   /* the same for the partner's gun */
    uint8_t partner_flashes;
    /* spits (pe_re_scd_enemy_spit): by room slot, those whose spit may hit her now, those whose has, what it takes of her
     * life, and whether it poisons */
    uint16_t em_spit_may, em_spat, em_spat_poison;
    struct { uint8_t on; int16_t x, z; } em_spit_her;   /* where she is for those, in a fight (her own work stays the room's) */
    int16_t em_spat_life[16];
    /* The Super Tyrant's launcher and end (scd.c boss_end): whether it has been worn down enough for the launcher
     * to be thrown, the step its end is at (0 not begun), that step's frames, and what the end puts back. */
    struct {
        uint8_t slot, worn, step, timer, shot, let_go, aim, aim_frame;
        int16_t body[2], her[4], camera;
    } em_end;
    PeReBlast blast;                           /* the body it blows apart */
    uint8_t em_kill_group, em_kill_flag;       /* the flag a kill sets, for an end the room plays (pe_re_session_beaten) */
    uint16_t scene_weapon;                     /* the weapon a scene has her hold, over the one in hand (0 none) */
    uint8_t player_hidden;                     /* her Be_flg 0x80400: neither she nor her shadow is drawn */
    uint8_t frame_vblanks;                     /* MAIN.C Main.Vloop: how long a frame lasts (0: the usual 2) */
    uint8_t em_burning;                        /* bit n: enemy n's flames are lit (scd.c body_flames) */
    uint8_t em_glow;                           /* which of its two strengths a burning body's light is at */
    PeReGunLight gun_light;                    /* a shot's flash on the bodies (pe_re_gun_light.h) */
    PeReSceneMotion scene[16];
    /* Enemies that come at the player through the room (pe_re_reach.h): those whose own code has them
     * out of sight now (EM2D's Hand_display sets Be_flg 2: in the wall), the parts each keeps hidden (the
     * arm on the side it doesn't use), where each wall arm stands in its wall and the way the wall
     * faces, whether it has come out before (its out sound waits for the second time), the zombies
     * reaching through a window (EM10's routine 0xA01: the field's chase sets it when one walks into a
     * wall the scene marked), the arm holding the player (slot + 1, 0 none), the hold's time left, and
     * the frames before any arm may take hold again (G.Room_enemy_flg) or sound its coming out. */
    uint16_t em_hidden;
    uint16_t em_half[16];   /* half a body's width where an enemy has changed its own (EM21.C Em21_atd_set); 0: the usual */
    uint32_t em_part_hidden[16];
    PeReTwins em_twins[16];                    /* the people whose parts turn into twins (pe_re_twins.h) */
    PeReCarrier em_carrier[16];                /* the people something comes out of (pe_re_carrier.h) */
    uint16_t em_painted[16];                   /* the marks each body has been repainted for (pe_re_repaint.h) */
    int16_t em_flower[16];                     /* the plant's: how far open it holds its petals, 0 as its clip has them */
    struct { int16_t x, z, dir; uint8_t out_before; } em_home[16];
    uint8_t em_reach[16];
    uint8_t held_by;
    int16_t hold_left;
    uint8_t hold_cooldown, out_se_gap;
    /* sounds an enemy's own routine asks for, by its bank (the game's number) and sound: for the caller,
     * which plays and clears them */
    struct { uint8_t bank, se; } em_se[8];
    uint8_t em_se_count;
    PeReSceneMotion pl_motion[2];              /* the player's and the partner's scripted clips (works 0, 1) */
    int nenemy;
    int naot_on;
    /* ESP.C's effect pool, run by the scripts' Sce_espr_* commands and moved once a script tick
     * (pe_re_esp.h). The common bank's effects it uses are looked up once and kept here; a slot's tag
     * is the entry's index plus one (0 for the room's own effects). */
    PeReEspPool esp;
    struct { uint8_t used, id, palette; PeImpRe2CoreEffect effect; } esp_common[16];
    uint16_t esp_poison_timer;                 /* ESP_R.C Poison_timer set by Esp_20/38/4c on player hit */
    int heals;                                 /* Plc_heal run (the host's heal does it, when it has one) */
    uint8_t se_scaled, se_percent;             /* Se_vol: effects at se_percent of their volume while scaled */
    PeReFade fade[PE_RE_FADES];                /* Sce_fade_set / Sce_fade_adjust, off on entry */
    int8_t shake_dx, shake_dy;                 /* Sce_shake_on this tick: the picture moved by (0, 0 none) */
    uint32_t ticks;                            /* script ticks elapsed since room entry */
    PeReLooks looks;                           /* what the scripts set that only a renderer or the pad shows */
    /* The body part each work rides on (looks.super_part), as the host's part_matrix last gave it:
     * place and turn (Cdir x, y, z); known 0 while the host can't say, and the whole body is used */
    struct { uint8_t known; int32_t pos[3]; int16_t rot[3]; } part_frame[PE_RE_WORKS];
    /* The room's solid things (pe_re_solid.h), cleared on room entry: how long she has walked against each,
     * each crate's fall, her pushing, and the thing she stands on (its number + 1, 0 none) */
    uint8_t om_push_cnt[32];
    PeReThingFall om_fall[32];
    PeRePush push;
    uint8_t on_thing;
    int32_t climbed_x, climbed_z;                  /* and where she climbed from, a floor below, to be put back there: a
                                                    * room loaded again has its things where they began */
    int climbed_floor;
    uint8_t shooting;                              /* she fires the gun in hand with no fight on: whose moves pl_motion names */
} PeReScdRun;

/* The gain for the room's sound effects now: 1, or Se_vol's share while a script holds it down. */
float pe_re_scd_effect_gain(const PeReScdRun *run);
/* Consume and clear any poison timer set by an ESP projectile hitting the player (0 if none). */
unsigned pe_re_scd_take_esp_poison(PeReScdRun *run);

int pe_re_scene_kind(unsigned kind);
int pe_re_scd_scene_actors(const PeReScdRun *run, PeReSceneActor *out, int max);
/* The model Id whose `bank` (PE_RE_CLIP_*) enemy `slot` plays: its own Id, or the model a sub bank is
 * borrowed from (PeReScdRun.em_sub_from). Hosts load the bank's moves from it. */
unsigned pe_re_scd_clip_model(const PeReScdRun *run, unsigned slot, unsigned bank);
int pe_re_scd_effects(const PeReScdRun *run, PeReEffect out[PE_RE_EFFECT_MAX]);

/* An optional record of the effects room scripts start, for audits (tests/pe_re_route_test.c): each
 * Esp_call's id and palette type, the room it ran in (stage 0 = stage 1), where its art came from and, when it could
 * not be placed, the matrix it named. One entry per distinct call; NULL (the default) records none. */
enum { PE_RE_EFFECT_ROOM, PE_RE_EFFECT_COMMON, PE_RE_EFFECT_NO_ART, PE_RE_EFFECT_NO_PLACE };
typedef struct { uint8_t player, stage, room, id, type, source, mat_kind, mat_no; } PeReEffectSeen;
enum { PE_RE_EFFECT_AUDIT_MAX = 512 };
typedef struct {
    PeReEffectSeen seen[PE_RE_EFFECT_AUDIT_MAX];
    unsigned count, lost;                      /* lost: distinct calls past the end */
} PeReEffectAudit;
void pe_re_scd_effect_audit(PeReEffectAudit *sink);

/* An optional look at the scripts' state right before and after they run, on entering a room and each frame
 * (tools/re2_trace_diff.py): the room file, the state as the call has it, and Sce.Random_base. NULL: none. */
typedef struct PeReScdHost PeReScdHost;
typedef enum { PE_RE_TRACE_ENTER, PE_RE_TRACE_ENTERED, PE_RE_TRACE_FRAME, PE_RE_TRACE_FRAME_DONE } PeReScdTracePoint;
typedef void (*PeReScdTrace)(PeReScdTracePoint at, const uint8_t *rdt, uint32_t size, const PeReFlags *flags,
                             const PeReScdHost *host, const PeReScdRun *run, uint32_t random_base);
void pe_re_scd_trace(PeReScdTrace fn);

/* Layer `i`'s tile this frame: 1 with its blend mode (0 half each, 1 add, 2 subtract, 3 add a quarter)
 * and colour, or 0 when it isn't drawn. */
int pe_re_scd_fade(const PeReScdRun *run, unsigned i, int *blend, uint8_t rgb[3]);
/* MAIN.C System_trans: fade `i` goes over the actors and the foreground too (its count runs down from 4, so 0 to 2:
 * pOt0), or only over the room's picture, behind them (3: pOt2) */
static inline int pe_re_scd_fade_over(unsigned i) { return i < 3; }

/* Sce_shake_on this frame: 1 with how far the picture moves (dx < 0 left, dy < 0 up), or 0. */
int pe_re_scd_shake(const PeReScdRun *run, int *dx, int *dy);

/* Work `work`'s place in the room: its own, or with Super_set's parent applied (the parent's place and
 * full 3D rotation; a parent part counts as the parent itself). 0 when there is no such work. */
int pe_re_scd_world(const PeReScdRun *run, int work, int *x, int *y, int *z, int *dir);
int pe_re_scd_world_rot(const PeReScdRun *run, int work, int *x, int *y, int *z, int *rx, int *ry, int *rz);

/* Plc_neck for `work` standing at (x, y, z) facing `dir`: where its head aims, as a turn from the body
 * within the neck's limits (EM_SUB.C Neck_Dir_ZY). Only Plc_neck's COORD and TRACE (NECK_FLG_CUSTOM_TARGET: a point, or a work's eyes)
 * aim at something; 1 when the aim turns the head. */
int pe_re_scd_neck(const PeReScdRun *run, const PeReScdHost *host, int work, int x, int y, int z, int dir, int16_t *yaw,
                   int16_t *pitch);
/* The head's turn now, as EM_SUB.C Rot_neck steps it each frame toward the aim (or the mode's own
 * angles: front, a fixed angle, nodding, shaking) at the record's speed: PeReSceneActor.neck_yaw /
 * neck_pitch. 1 when the head is turned. */
int pe_re_scd_neck_turn(const PeReScdRun *run, int work, int16_t *yaw, int16_t *pitch);
/* SPL.C Spl_Damage / Spl_Die / Spl_Dead + SPL_AUTO.C Spl_dm00 / Spl_dm01 / Spl_die00:
 * apply `damage` to the following partner (work 1), as Spl_life_down does: `from_behind`, she had her back to it;
 * PE_RE_PARTNER_PUSHED (re_play_api.h), it throws her that way (Spl_dm01); PE_RE_PARTNER_SPARED, it can't kill her. Returns 1 on hit
 * (Routine0 = 5, Spl_dm00/01), 2 on death (Routine0 = 6 -> 7, sets PE_RE_SYS_GAME_OVER; only a life under 0 is one), or
 * 0 when no partner / invulnerable. */
int pe_re_scd_partner_hurt(PeReScdRun *run, PeReFlags *flags, int damage, int from_behind, int how);
/* Her routine: she shoots (SPL_AUTO.C's fifth), by the game's own rules; pe_re_scd_partner_rests ends it. The clip those
 * rules show, of her moves: `back`, counted from its end. */
int pe_re_scd_partner_shoots(const PeReScdRun *run);
void pe_re_scd_partner_rests(PeReScdRun *run);
void pe_re_scd_partner_shows(PeReScdRun *run, unsigned bank, unsigned move, unsigned frame, int back);
/* She starts to climb onto the thing before her (down 0), or drops off hers to a ground at `ground` (down 1), by `rule`
 * (SPL_AUTO.C Aida_mv08, Aida_mv09): 1, or 0 when she can't now (no rule, not following, already at it). Her frames of
 * it are pe_re_scd_partner_follow's; once it is done she stands. */
int pe_re_scd_partner_climb(PeReScdRun *run, const PeRePartnerClimbRule *rule, int down, int32_t ground);
/* Nothing can hurt her now: the climb's part where she is held (EM_BE.H DAMAGE_CNT_HOLD) */
int pe_re_scd_partner_held(const PeReScdRun *run);
void pe_re_scd_partner_cries(PeReScdRun *run, unsigned se);           /* one of her own sounds */
/* An effect at one of her parts, `ofs` off it (Esp_call's bits), as the room's effects go on */
void pe_re_scd_partner_flash(PeReScdRun *run, unsigned part, const int ofs[3], uint32_t bit);
/* One frame of Rot_neck for `work` (pe_re_scd_tick does this for every look actor). */
void pe_re_scd_neck_step(PeReScdRun *run, int work);
/* PLAYER.C Pl_neck: every 45 frames when no script holds the player's neck (NECK_SCE), scan active field
 * works (1..17) within 7000 units and +-0x400 of her facing with clear line of sight (pe_re_walls_between),
 * aiming looks.neck[0] at the nearest target (or clearing it when none is in range). Returns the tracked
 * work index (1..17), or 0 when looking ahead or held by a script. */
int pe_re_scd_player_neck(PeReScdRun *run, const PeRe2RoomCollision *room);

/* Parts_set for `work` into `actor`'s part_hidden and edit list (see PeReSceneActor). */
void pe_re_scd_part_edits(const PeReScdRun *run, int work, PeReSceneActor *actor);

/* What OM.C Tex_ctr shows this frame for scene object `work` (Obj_model_set's colour or texture change):
 * PE_RE_CC_NONE, PE_RE_CC_COLOUR (the object's 16 colours are block `frame` of its palette row: colours
 * 16 * frame on, in VRAM), PE_RE_CC_TEXTURE (block `frame` of its texture page, 32 VRAM columns and 64
 * rows each, four down then on to the right, drawn over the page's first block) or PE_RE_CC_TEXTURE_VRAM
 * (step 0: block `frame` counted the same way from VRAM's top left, not the page). */
#define PE_RE_CC_NONE 0
#define PE_RE_CC_COLOUR 1
#define PE_RE_CC_TEXTURE 2
#define PE_RE_CC_TEXTURE_VRAM 3
int pe_re_scd_color_frame(const PeReScdRun *run, int work, unsigned *frame);

/* RDT FLR (section 11) footstep type at room point (x, z) on `floor`, as SCE_AT.C Floor_check, with the
 * script's Flr_set switches in `run->looks.floor_set`. Returns the record's type byte, or -1 if no record
 * covers that point (Floor_check gives 0x1D there; the caller picks its own default). */
int pe_re_scd_floor_surface(const PeImpRoomLogic *logic, const PeReScdRun *run, double x, double z, int floor);

/* SND.C Snd_se_walk's sound number in the room's own bank (2): the floor's type, 0x1D where no record
 * covers the point, 0x1A in water (`water`, G.Player.Water), plus 1 when running. There is no sound for
 * a left or right foot: lr only picks the voice. */
#define PE_RE_WALK_FLOOR_NONE 0x1D
#define PE_RE_WALK_WATER 0x1A
#define PE_RE_WALK_ON_THING 6                    /* standing on one of the room's things (pOn_om), walking or running */
#define PE_RE_WALK_TOFU 11                       /* Id 0x0D's, in the core bank (4) */
unsigned pe_re_scd_walk_se(const PeImpRoomLogic *logic, const PeReScdRun *run, double x, double z, int floor,
                           int water, int running);

/* The pad's motors this tick (Vib_set0/1, Vib_fade_set): 1 when either runs, small 0/1, large 0-255. */
int pe_re_scd_rumble(const PeReScdRun *run, int *small, int *large);
/* SND.C Snd_se_stad: sound `se` of the player's core bank (4), at `pos` in the room. How many tones it cued */
int pe_re_scd_player_sound(const PeImpRoomLogic *l, PeReFlags *flags, const PeReScdHost *host, PeReScdRun *run, unsigned se, const int32_t pos[3]);
/* A body turned by `turn` on what it lies on (an enemy's em_lies, then its own angles), as one turn */
void pe_re_scd_turn_on(const int16_t lies[3], const int turn[3], int16_t out[3]);
/* The angles RotMatrix would build turn `r` from (an enemy's em_lies) */
void pe_re_scd_turn_of(const double r[3][3], int16_t out[3]);
/* Ask for a pad vibration from outside the scripts (as the game's engine code does, a hit say):
 * `motor` 0 the small one (on), 1 the large one at `pow` (0-255), for `frames` frames. 0, or -1 when
 * every request slot is taken. */
int pe_re_scd_vibrate(PeReScdRun *run, int motor, int frames, int pow);
/* The large motor from one power to another over `frames`, after `delay`: 0, or -1 */
int pe_re_scd_vibrate_fade(PeReScdRun *run, int frames, int from, int to, int delay);
/* Every rumble asked for ends (Pad_vib_init) */
void pe_re_scd_vibrate_stop(PeReScdRun *run);

/* Sce_line_main this tick: 1 when line `line` (0-239) is drawn from `dy` lines down, `dx` pixels over. */
int pe_re_scd_line(const PeReScdRun *run, unsigned line, int *dx, int *dy);

/* Composed scanline offset for the renderer: Sce_line_main plus Mizu_div_set ripples. */
int pe_re_scd_screen_line(const PeReScdRun *run, unsigned line, int *dx, int *dy);

/* Sce_scr_move as MAIN.C Swap_Cbuff draws it: the room's picture moved down `rows` lines (0-240), and
 * the screen's top `rows` lines filled from the bottom of the room's scroll picture (RDT section 15,
 * pScrl: 320 x 240 PS1 15-bit pixels, little-endian). `above` gets that picture, or NULL when the room
 * has none (those lines then stay black). Returns the rows, 0 when the background isn't scrolled. */
#define PE_RE_SCROLL_PICTURE_BYTES (320u * 240u * 2u)
int pe_re_scd_scroll(const PeImpRoomLogic *logic, const PeReScdRun *run, const uint8_t **above);

/* Resolved floor shadow for an actor (RE2 Kage_set): subtractive darkness rgb, oval half-extents
 * half_x/half_z, center (x, y, z) on the actor's floor including rotated (off_x, off_z), and facing dir. */
typedef struct PeReActorShadow {
    int work;                   /* 0 player, 1 partner, 2..17 enemy slot (work - 2) */
    uint8_t r, g, b;
    int16_t half_x, half_z;
    int16_t off_x, off_z;
    double x, y, z;
    int dir;
    uint8_t own;                /* the body's own shadow, by its game (no script set it): a host may size it to the
                                 * body it draws in its place */
} PeReActorShadow;

/* The shadows this frame: each body's Kage_set one where its script set one (non-zero rgb, positive half_x/half_z,
 * live actor), and every other body's own by `pack`'s shadow rules (pe_re_shadow.h): the player's (of `player_kind`,
 * its Id), the partner's and the room's enemies' and people's, a dead one's pool while its body is still there.
 * NULL `pack`: the scripts' only. Writes at most `max` entries and returns how many. */
struct PeReGamePack;
int pe_re_scd_body_shadows(const PeReScdRun *run, const struct PeReGamePack *pack, unsigned player_kind,
                           PeReActorShadow *out, int max);

/* A door Door_model_set placed, this frame: the room's object model `model` at its door work (works
 * 50-63, which the scripts may move or turn), on another door's matrix when its attr2 has 0x10. */
typedef struct PeReDoorModelDraw {
    uint8_t index, model;
    int16_t x, y, z, dir_x, dir_y, dir_z;
    char asset[PE_IMP_ID_MAX];       /* the model's catalog id: set by the caller, which knows the room */
    uint16_t attr2;                  /* Door_model_set's (PeReDoorModel.attr2) */
    uint16_t rgb;                    /* its colour: 0x80 as set, 0 to 0x100 while it ramps (attr2 0x100) */
    int16_t z_scale;                 /* attr2 0x2000's squeeze, of 256: Sce_work[0] (work 4), set by the caller */
} PeReDoorModelDraw;

/* Door models set and live this frame (asset left empty). Writes at most `max`; returns how many. */
int pe_re_scd_door_models(const PeReScdRun *run, PeReDoorModelDraw *out, int max);

/* One drawn frame of a door model with attr2 0x2000 (DOOR.C DoorSort): every triangle of the door's
 * object, front or back, has its corners' z times `scale` / 256, rounded down, in place, so a corner
 * shared by n triangles is squeezed n times a frame and the squeeze builds up from frame to frame
 * until the model is loaded again. Corners at the same place count as one vertex (the import keeps
 * no vertex numbers). scale 256 changes nothing. */
void pe_re_door_squeeze(PeImpPart *part, int scale);


/* Resolved lighting for one camera cut: RDT LIT base (section 9) plus script Light_*_set(*2) edits. */
typedef struct PeReRoomLightSource {
    int16_t pos[3];             /* world position (x, y, z) in RE room units */
    uint16_t kido;              /* luminosity / falloff radius (0 = off) */
    uint8_t rgb[3];             /* light colour (0-255) */
    uint8_t type;               /* RE2's Mode: 0 = a point light, else a fixed direction (pos) at full colour */
} PeReRoomLightSource;

typedef struct PeReRoomLight {
    int active;                 /* 1 when base LIT data or script edits apply to this camera */
    uint8_t ambient[3];         /* ambient RGB (0-255) */
    uint8_t mag;                /* how strongly the lights fall on a model (RE2's Mag, 1 or 2) */
    PeReRoomLightSource light[3];
    /* a shot's flash (pe_re_gun_light.h): while `flash` is 1, light `flash_slot` is `flash_light` for the people, the
     * enemies and the player (pe_re_light_bodies), and the cut's own for everything else */
    uint8_t flash, flash_slot;
    PeReRoomLightSource flash_light;
} PeReRoomLight;

/* The room's lights as they fall on one model (SUB.C Set_light): each light's direction towards the model's
 * surfaces and its colour there, in the GTE's 4096ths. */
typedef struct PeReModelLight {
    int on;                     /* 0: no light data for this camera, a model keeps its own colour */
    int16_t dir[3][3];          /* LIGHTMATRIX: light, axis */
    int32_t color[3][3];        /* COLORMATRIX: light, channel */
    int32_t back[3];            /* the ambient colour (SetBackColor) */
} PeReModelLight;

/* The same lights as a PlayStation GTE is loaded with them before a model is drawn (SUB.C Set_light:
 * SetLightMatrix, SetColorMatrix, SetBackColor; JOINT.C Joint_trans2 then turns the light matrix by each part's
 * own): for a host whose renderer lights its actors on the GTE, so a model it draws itself takes a cut's three
 * lights as RE2's do. */
typedef struct PeReGteLight {
    int on;                     /* 0: no light data, the host keeps its own */
    int16_t light[3][3];        /* the light matrix: a light's world direction a row (PeReModelLight.dir) */
    int16_t color[3][3];        /* the colour matrix: a channel a row, a light a column, 4096 = full */
    int back[3];                /* the ambient colour, 0-255, as SetBackColor takes it */
} PeReGteLight;

/* Resolve lighting for `camera` from `logic`'s RDT LIT section (section 9) overlaid with `run->looks.light`.
 * Returns 1 if active lighting was found, 0 if none (out->active == 0). */
int pe_re_scd_room_light(const PeImpRoomLogic *logic, const PeReScdRun *run, int camera, PeReRoomLight *out);
/* The enemy whose flames light the room now (light 2, at its place), or -1 */
int pe_re_scd_glowing(const PeReScdRun *run);

/* The lights on a model whose root stands at (x, y, z), as RE2 sets them before drawing it. */
void pe_re_light_model(const PeReRoomLight *light, double x, double y, double z, PeReModelLight *out);
/* `model` in the GTE's own form (PeReGteLight). */
void pe_re_light_gte(const PeReModelLight *model, PeReGteLight *out);
/* One corner's colour (gte_ncct): `normal` in the room, 4096 long, `rgb` the model's own (128: its texture as
 * it is). A surface turned away from a light gets none of it. */
void pe_re_light_corner(const PeReModelLight *light, const double normal[3], const uint8_t rgb[3], uint8_t out[3]);

/* The room's light at (x, y, z) as one colour, 0-255 (255 each with no light data): for Aya, whom the host
 * lights itself with a single tint. What the mod draws takes pe_re_light_model. */
void pe_re_light_sample(const PeReRoomLight *light, double x, double y, double z, uint8_t rgb[3]);
/* Sample RE2's per-camera lighting into a colour tint plus top (-Y) / bottom (+Y) intensities (0..255)
 * for a host renderer whose actor lighting uses one tint and two opposite vertical lights. */
void pe_re_light_actor_vertical(const PeReRoomLight *light, double x, double y, double z,
                                uint8_t tint[3], uint8_t *shade, uint8_t *pos_y, uint8_t *neg_y);

/* What the scripts ask of the game. */
struct PeReScdHost {
    int (*has)(void *ctx, uint16_t item);      /* keep_item_ck: the pocket holds it */
    int (*talking)(void *ctx);                 /* wsleeping: a message is still up */
    uint32_t key, key_trg;                     /* the game's key bits held / pressed this frame
                                                  (pe_re_scd_keys) */
    void *ctx;
    void (*lose)(void *ctx, uint16_t item, uint16_t count);   /* count 0: all of it */
    void (*give)(void *ctx, uint16_t item, uint16_t count);
    int (*set_room_bgm)(void *ctx, unsigned stage, unsigned room, uint16_t cue);
    int (*core_effect)(void *ctx, unsigned id, unsigned palette, PeImpRe2CoreEffect *out);
    /* Sce_Item_cmp: the equipped item's count (a gun's loaded rounds), 0 with nothing equipped, or -1
     * when it isn't known (a host that can't say what its own gun holds): the check then counts it as
     * 1. After equip(0), or equip of a weapon not carried, 0 until the player picks a weapon, as RE2's
     * Equip_item_no then names no pocket slot (0x80, 0xFF). NULL: -1. */
    int (*equipped_count)(void *ctx);
    /* Sce_em_pos_ck: the room's walls, as the walker has them now (wall switches included). NULL, or
     * a NULL result: nothing blocks the line. */
    const PeRe2RoomCollision *(*collision)(void *ctx);
    /* Weapon_chg: equip the carried weapon `item`, or 0 for none (the host's own weapon). An item not
     * carried equips nothing, as the game's Search_item_id finds no slot. NULL: ignored. */
    void (*equip)(void *ctx, uint16_t item);
    /* St_map_hint: open the status screen on map `map` (the game's St.dm00). NULL: only recorded. */
    void (*map_hint)(void *ctx, unsigned map);
    /* Item_aot_set2 / Sce_em_set2 (Extreme Battle): is this the room's first visit (Map_flg clear)? Only
     * then do they roll whether each placement is there this time. NULL: never rolled, so all of them are. */
    int (*first_visit)(void *ctx);
    /* The player's condition (SCE2.C Plc_heal, Poison_ck, Poison_clr): life back to full with no poison;
     * poisoned now?; the poison gone. NULL: Plc_heal is only counted, nobody is poisoned. */
    void (*heal)(void *ctx);
    int (*poisoned)(void *ctx);
    void (*cure_poison)(void *ctx);
    /* Poison's drain (PLAYER.C Player_move): one point of RE2's life (of 200) gone, never the last. The
     * host's poison is the hit: while it says poisoned, RE-Play keeps RE2's own poison on and leaves the
     * drain to the host's; once it lets go (PE clears ailments as a fight ends) RE2's poison stays until a
     * heal, draining through this. NULL: RE2's poison is kept but drains nothing. */
    void (*lose_life)(void *ctx);
    /* Joint_move's f_num: how many frames move `move` of enemy slot `slot` has in `bank` (PE_RE_CLIP_ROOM:
     * the room's moves for it; OWN, SUB0, SUB1: its own sets as EM_SET.C loads them). The stand-ins that
     * follow an enemy's own routine frame by frame (Mr. X's and the alligator's entrances) wait on it.
     * NULL, or 0: not known, and they assume a length (see the .c). */
    int (*clip_frames)(void *ctx, unsigned slot, unsigned bank, unsigned move);
    /* Spd_get's source: frame `frame` of that move's travel (PeImpMove.speed: x, y, z, a running total in
     * the model's frame). 1 when known; NULL, or 0: the stand-ins don't move the body by its moves. */
    int (*clip_speed)(void *ctx, unsigned slot, unsigned bank, unsigned move, unsigned frame, int16_t out[3]);
    /* SND.C Snd_se_stad for the banks the room file doesn't hold: sound `se` of Snd bank `bank` (1 the
     * player's weapon, 4 the player's core bank) as its tones; *code is that bank's PE_RE_SOUND_* code.
     * How many tones; NULL, or 0: not played. */
    unsigned (*bank_tones)(void *ctx, unsigned bank, unsigned se, PeReSeTone out[8], uint8_t *code);
    /* A body part's world matrix (RE2's pSin_parts_ptr[part].Workm), for works that Super_set or
     * Super_on put on a part (Sup_no bit 7): part `part` (RE2's own part numbering) of work `work`'s body
     * (0 the player, 1 the partner, 2 + n enemy n), as the frame now drawn poses it. m is its rotation in
     * 4096ths (row-major, as libgte's MATRIX), t its place in room units. 1 when known; NULL, or 0: the
     * work rides the whole body instead; 2: only t is known, and the part keeps the body's own turn. */
    int (*part_matrix)(void *ctx, unsigned work, unsigned part, int16_t m[3][3], int32_t t[3]);
    /* The number tables read from the player's executable, or NULL when none were found. */
    const PeReExeTables *(*exe_tables)(void *ctx);
    /* The shown camera's eye and look-at point (RCUT View_p, View_r). 1 when known; NULL, or 0: a 3D
     * sound plays at full volume on both sides. */
    int (*camera_view)(void *ctx, int32_t eye[3], int32_t target[3]);
    /* How many frames move `move` of the player's moves with weapon `item` has; NULL, or 0: not known. */
    int (*weapon_frames)(void *ctx, unsigned item, unsigned move);
    /* A body part's own turn in the clip now drawn (RE2's pSin_parts_ptr[part].Cdir_x, y, z, which Joint_move
     * sets and Rot_neck turns the head from), the works and parts as part_matrix has them. 1 when known;
     * NULL, or 0: taken as none. */
    int (*part_angles)(void *ctx, unsigned work, unsigned part, int16_t out[3]);
};

/* Ask the host again where the body parts that works ride on are (PeReScdHost.part_matrix). Each tick
 * does this before its scripts; a renderer can call it once the frame's poses are set, before it reads
 * where the works are. */
void pe_re_scd_refresh_parts(PeReScdRun *run, const PeReScdHost *host);

/* The joint (PE_JOINT_*, pe_imp_rig.h) for part `part` of RE2's human rig (the players and the people),
 * the person's own side; -1 for a part the rig doesn't have. */
int pe_re_scd_human_joint(unsigned part);

enum { PE_RE_SOUND_ROOM = 0, PE_RE_SOUND_CORE = 0x40, PE_RE_SOUND_ARMS = 0x80 };

/* Enter room `l`: start its init and main tasks and run every task until it yields. RE2 only;
 * another game, or a room without its file, gives ran = 0. */
void pe_re_scd_run(const PeImpRoomLogic *l, PeReFlags *flags, const PeReScdHost *host, PeReScdRun *out);
/* A frame: every task again, from where it stopped. */
/* MOJIDISP.C: the message closed, so Stop_flg goes back to what it was before Message_on, and
 * Mess_flg's 0x80 (a message is up) goes off. */
void pe_re_scd_message_closed(PeReFlags *flags, PeReScdRun *run);
/* MOJIDISP.C Branch_disp: the player took answer `answer` (from 0) of the message's question; its
 * number stays in Mess_flg's low nibble, where the scripts read it (flag group 11), and the message closes. */
void pe_re_scd_message_answer(PeReFlags *flags, PeReScdRun *run, unsigned answer);
/* MOJIDISP.C Moji.Mess_flg, which the scripts read as flag group 11 (SCE1.C Flg_addr): read and set. */
unsigned pe_re_scd_mess_flg(const PeReFlags *flags);
void pe_re_scd_mess_flg_set(PeReFlags *flags, unsigned value);
void pe_re_scd_tick(const PeImpRoomLogic *l, PeReFlags *flags, const PeReScdHost *host, PeReScdRun *run);
/* The room's effect pool outside its scripts, while a battle holds the room: one effect started as an
 * enemy starts one (Esp_call with the identity matrix, `pos` in room units), and the pool's frame
 * (Esp_move) without a script tick. The start gives the slot, or -1. */
int pe_re_scd_effect_start(const PeImpRoomLogic *l, PeReFlags *flags, const PeReScdHost *host, PeReScdRun *run,
                           uint32_t bit, uint32_t dir, const int16_t pos[3]);

/* Snd_se_walk for the player: queues the step in run->sound_cues as a 3D sound at `pos`, its EDT entry's
 * one tone. 1 when queued, 0 when the bank has no sound for this floor (RE2 plays none either).
 * Not done: the sound for standing on an object (pOn_om, number 6), which the session doesn't track. */
int pe_re_scd_walk_sound(const PeImpRoomLogic *l, PeReFlags *flags, const PeReScdHost *host, PeReScdRun *run,
                         const int32_t pos[3], int floor, int running, int tofu);
/* Any sound by its code (Snd_se_stad) at `pos`; 0 when the room has no such sound */
int pe_re_scd_sound_at(const PeImpRoomLogic *l, PeReFlags *flags, const PeReScdHost *host, PeReScdRun *run, uint32_t code,
                        const int32_t pos[3]);
/* A frame of the Flamethrower's burst there (pe_re_esp_flamethrower): 0, or -1 */
int pe_re_scd_flamethrower(const PeImpRoomLogic *l, PeReFlags *flags, const PeReScdHost *host, PeReScdRun *run,
                           int frame, const int16_t pos[3], int dir, int rise);
/* What a gun of the player's draws as she fires it in a room: an effect (Esp_call's bits) at `ofs` from the hand that has it,
 * turned `turn` from the way she faces, or `rot` in the matrix's own (Esp_call3D); one that flies may have a speed of its own.
 * `hand` is that hand's place and turn */
typedef struct {
    uint32_t bit;
    int16_t ofs[3], turn, rot[3], speed[3];
    uint8_t faces, spins, flies;
    int8_t add_x;
} PeReGunEffect;
int pe_re_scd_gun_effect(const PeImpRoomLogic *l, PeReFlags *flags, const PeReScdHost *host, PeReScdRun *run, const PeReGunEffect *e,
                         const PeReEspMatrix *hand);
/* What a game's own field enemies do in their routines (PeReGamePack.field_enemy), as the stand-ins here do: a frame of
 * its own move `move` (1 as it ends; PeReEnemyRoutine.move_cnt is the frame it shows), that frame's travel, the end of
 * the routine; a sound of the game's bank `bank`, and an effect (Esp_call's bits) at one of its parts */
/* A new enemy of `parent`'s kind and model (Set_enemy_work): its slot, -1 when the room has no more */
int pe_re_scd_enemy_child(PeReScdRun *run, const PeImpRoomLogic *l, int parent, unsigned type, int x, int y, int z, int dir);
unsigned pe_re_scd_routine_bank(const PeReScdRun *run, int slot);   /* the set those moves are in */
int pe_re_scd_routine_clip(PeReScdRun *run, const PeReScdHost *host, int slot, unsigned move);
/* ... the same as Joint_move alone, `guess` its frames when the host doesn't know; and a step gone (Add_speedXZ) */
int pe_re_scd_routine_frame(PeReScdRun *run, const PeReScdHost *host, int slot, unsigned move, unsigned guess);
void pe_re_scd_routine_goes(PeReScdRun *run, int slot, const int16_t spd[3]);
void pe_re_scd_routine_turns(PeReScdRun *run, int slot, int x, int z, int step);   /* a step toward (x, z) (Goto00) */
void pe_re_scd_routine_travel(PeReScdRun *run, const PeReScdHost *host, int slot, unsigned move, int16_t spd[3]);
void pe_re_scd_routine_end(PeReScdRun *run, int slot);
void pe_re_scd_enemy_sound(PeReScdRun *run, int bank, unsigned se);
void pe_re_scd_enemy_blood(PeReScdRun *run, int slot, int part, uint32_t bit, int dir);
/* The same for a spit of its own, `ofs` off that part: one that reaches her goes to em_spat, and does nothing else */
void pe_re_scd_enemy_spit(PeReScdRun *run, int slot, int part, const int ofs[3], uint32_t bit, int dir);
/* The middle (x, z) of the room's walking area `pick`, counted round (ROOT_CK.C Rnd_area): 0, or -1 if it has none */
int pe_re_scd_walk_area(const PeImpRoomLogic *l, unsigned pick, int out[2]);
/* The point an enemy at (x, z) heads for to reach (gx, gz) by the room's walking areas, or area `area`'s middle when
 * that isn't -1 (ROOT_CK.C Root_ck): 1 with it; 0 to keep the last one (it or its goal is outside every area, no way
 * leads there, or they are in different areas and it isn't time to `look`: every 7th frame); -1: the room has none */
int pe_re_scd_route(const PeImpRoomLogic *l, int look, int x, int z, int gx, int gz, int area, int out[2]);
/* A flame round's burst there (pe_re_esp_flame_burst): 0, or -1 */
int pe_re_scd_flame_burst(const PeImpRoomLogic *l, PeReFlags *flags, const PeReScdHost *host, PeReScdRun *run,
                          const int16_t pos[3], int dir);
/* the same as a spit of the enemy in room slot `by`, which hits her as those do (em_spit_may) */
int pe_re_scd_spit_start(const PeImpRoomLogic *l, PeReFlags *flags, const PeReScdHost *host, PeReScdRun *run,
                         unsigned by, uint32_t bit, uint32_t dir, const int16_t pos[3]);
void pe_re_scd_effects_step(const PeImpRoomLogic *l, PeReFlags *flags, const PeReScdHost *host, PeReScdRun *run);
/* The partner's life (SaveData Dummy[0]) and whether she's poisoned (Dummy1[1] bit 0). */
int pe_re_scd_partner_life(const PeReFlags *flags);
int pe_re_scd_partner_poisoned(const PeReFlags *flags);
/* One frame of SPL_AUTO.C's partner (Aida_move, or Sherry_move for 0x45 and 0x4F) while she follows the
 * player: work 1 with Routine_0 1, STAT_SUB_PLAYER on, nothing in Stop_flg 0x40000000 and no script
 * clip or walk holding her. With no enemy near (RE-Play's battles are PE's, so the partner never sees
 * one) her goal is the nearer of the two points beside the player (Spl_soba_pos_set, Spl_r_pos), or the
 * player's own spot when that point is outside the room's walking areas, and she idles, walks, runs,
 * steps back and turns to it as the routines' distance tests say. Walking, running and stepping back
 * steer along the route between the room's walking areas (RDT section 12, ROOT_CK.C) from `logic`'s RDT;
 * a room without them steers straight at the goal. Her facing
 * and clip are set; the step she wants is left in `dx`, `dz` (room units) for the caller to slide
 * through the room's walls. `water` is the surface y under her (0 none): wading slows her by a third.
 * 1 when she's hers to move this frame. */
int pe_re_scd_partner_follow(const PeImpRoomLogic *logic, PeReScdRun *run, const PeReFlags *flags, int water,
                             double *dx, double *dz);
/* 1 while she is there to follow (her own code has her: Routine_0 1, 5 or 6, STAT_SUB_PLAYER, no script clip or walk). */
int pe_re_scd_partner_following(const PeReScdRun *run, const PeReFlags *flags);
/* The rest of her frame where no pe_re_scd_tick runs (a battle in the room): her head's turn and her clip. */
void pe_re_scd_partner_animate(PeReScdRun *run);
/* The room's walking areas (RDT section 12). The one at (x, z), or -1: in none, or the room has none; `count`:
 * how many it has (NULL: not asked). Area `area`'s box (x0, z0, x1, z1): 0, or -1. */
int pe_re_scd_area(const PeImpRoomLogic *logic, int x, int z, int *count);
int pe_re_scd_area_box(const PeImpRoomLogic *logic, int area, int box[4]);
/* Where a walker at (x, z) heads for (gx, gz), as RE2 routes one between the areas (Root_ck): there itself from
 * the same area, else the next doorway. 0 when no route is known. */
int pe_re_scd_way(const PeImpRoomLogic *logic, int x, int z, int gx, int gz, int *ox, int *oz);
/* A door transition (DOOR.C Door_init / Door_move / Door_scheduler_main): the door file's own script,
 * run on this interpreter with the game's flags and work variables. `scene` is the file's scene as the
 * importer keeps it (DoorScene SCN0, DOOR.H DOOR_DATA: u32 offsets of the door's model and texture,
 * then the script: a table of u16 procedure offsets, then the procedures). The game keeps the door's
 * tasks as 10-13 (Evt_exec 14 and up picks the first free of them); here they are run->task[0-3].
 * Start: task 10 on procedure 0, nothing run yet. 1 when it started, 0 when `scene` holds no script.
 * The caller sets DSce_work (work 12-15) first, as Door_init does: Door_type & 0x7F, 1 while the next
 * room loads, Door_type & 0x80, Dtex_type. */
int pe_re_scd_door_start(const uint8_t *scene, uint32_t size, PeReFlags *flags, const PeReScdHost *host,
                         PeReScdRun *out);
/* One of the door's frames (the game runs them at 60 a second: Door_move sets Main.Vloop 0): every door
 * task from where it stopped, then the fades and the doors' brightness ramps step. 1 while task 10 runs
 * (the door is still playing), 0 once it has ended. */
int pe_re_scd_door_tick(const uint8_t *scene, uint32_t size, PeReFlags *flags, const PeReScdHost *host,
                        PeReScdRun *run);
/* Did the zone instruction at `at` run? (1 when the scripts didn't run, or `at` is 0: a record
 * stored before RoomLogic kept its origin, ZAT0.) */
int pe_re_scd_live(const PeReScdRun *r, uint32_t at);
/* 1 when zone `id` is Nothing: Item_aot_set found its item taken when it ran */
int pe_re_scd_zone_nothing(const PeReScdRun *r, unsigned id);
/* 1 when the camera's switch zones read nothing after a Cut_replace (see cut_stale) */
int pe_re_scd_cut_stale(const PeReScdRun *r, int camera);
/* 1 when the room's move `index` (its place in RDT section 22) is still loaded: Rbj_reset drops some */
void pe_re_scd_aot_stops_release(PeReFlags *flags, PeReScdRun *run);
/* SCE_AT.C Sce_Item_get: mark a picked-up item zone Nothing and put away its room object model. */
void pe_re_scd_take_item(PeReScdRun *run, unsigned zone_id, unsigned model);
int pe_re_scd_room_move_kept(const PeReScdRun *r, unsigned index);
/* Diagnostics: every skipped instruction met so far, by opcode, across every run. */
extern uint32_t pe_re_scd_skips[256];
extern uint32_t pe_re_scd_skip_forms[PE_RE_SKIP_FORMS];   /* the same, by why, for the run's report */
/* Diagnostics: every command met so far (run or skipped), by opcode, across every run. Tests read it
 * to see which commands a room's scripts use. */
extern uint32_t pe_re_scd_met[256];

/* G's fourth form (enemy 0x34), beaten in its first fight, changes instead of dying (EM34.C Em34_mv00). 1 when it
 * does; 0 when this enemy isn't it, or it has changed already. */
int pe_re_scd_g4_change(PeReScdRun *run, unsigned slot);
/* The Super Tyrant's fights (boss_end): the first over, the room throws the launcher down; the second, it shows its
 * end. 1 when it goes on with one. */
int pe_re_scd_tyrant_goes_on(PeReScdRun *run, unsigned slot);
/* Whether that enemy waits to be fought: neither being shown the launcher nor its end. */
int pe_re_scd_tyrant_waits(const PeReScdRun *run, const PeReFlags *flags, unsigned slot);
/* Start procedure `proc` of the main script on task `level` (10 and up: the first free task 2-9),
 * as an event zone does (Event_exec). It runs from the next tick. */
void pe_re_scd_exec(const PeImpRoomLogic *l, PeReScdRun *run, unsigned level, unsigned proc);
/* The game's key bits for a pad in libetc order (up 0x1000, cross 0x40, ...): bit n is set when the
 * pad holds Key_type[0][n]'s button (bit 6/7/12 Cross, 8 R1, 9 Square, 13 Triangle, 14 Circle). */
uint32_t pe_re_scd_keys(uint16_t pad);
/* Is a task running main-script procedure `proc`? */
int pe_re_scd_running(const PeReScdRun *run, unsigned proc);

/* Active detached/bursted actor parts (RE2 0x7A Parts_bomb, 0x7B Parts_down). */
int pe_re_scd_part_fx(const PeReScdRun *run, PeRePartFx *out, int max);
/* Scene object n (work 18 + n) bursting: drawn as its flying pieces, not whole, until it goes. Its burst
 * (colour and the rest as Sce_parts_bomb gave them) and in *frame the frames it has burst for; NULL if not. */
const PeRePartCommand *pe_re_scd_object_bursting(const PeReScdRun *run, int object, int *frame);
/* OM.C Om_explosion_set: trigger a charred (0x404040) flying-parts burst on scene object `object` (work 18 + object). */
void pe_re_scd_object_explode(PeReScdRun *run, int object);

#define PE_RE_ENEMY_AT 0xFFFFFFu               /* PeReScdRun.enemy's RDT offset */
static inline int pe_re_scd_enemy_slot(const uint8_t *rdt, uint32_t enemy) {
    return enemy >> 24 ? (int)(enemy >> 24) - 1 : rdt[enemy + 2];
}

#endif
