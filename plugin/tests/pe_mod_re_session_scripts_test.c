/* Standalone SCD/script/routine unit tests (RE2 own functions, partner routes, parts, enemy/entrance/travel routines).
 * Split from pe_mod_re_session_test.c so CTest runs them in parallel. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_imp.h"
#include "pe_imp_enemy.h"
#include "pe_imp_world.h"
#include "pe_imp_internal.h"
#include "pe_imp_logic.h"
#include "pe_imp_room.h"
#include "pe_re_assist.h"
#include "pe_re_battle.h"
#include "pe_re_mount.h"
#include "pe_re_door.h"
#include "pe_re_movie.h"
#include "pe_re_music.h"
#include "pe_re_objects.h"
#include "pe_re_reach.h"
#include "pe_re_walk_axes.h"
#include "pe_re_tank.h"
#include "pe_re_solid.h"
#include "pe_re_clips.h"
#include "pe_re_reaction.h"
#include "pe_re_feedback.h"
#include "pe_re_game_pack.h"
#include "pe_re_game_re2.h"
#include "re_encounter_rooms.h"
#include "pe_re_computer.h"
#include "pe_re_question.h"
#include "pe_re_item_rules.h"
#include "pe_re_tuning.h"
#include "pe_re_save.h"
#include "pe_re_session.h"
#include "pe_re_skip.h"
#include "pe_re_tex_slots.h"
#include "pe_re_title.h"
#include "pe_src_re2.h"
#include "pe_trip_result.h"
#include "re_encounter_rooms.h"
#include "pe_re_game_re2.h"

static int s_fail;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); s_fail = 1; } } while (0)

static void rect(int16_t x[4], int16_t z[4], int x0, int z0, int x1, int z1) {
    x[0] = (int16_t)x0, z[0] = (int16_t)z0, x[1] = (int16_t)x1, z[1] = (int16_t)z0;
    x[2] = (int16_t)x1, z[2] = (int16_t)z1, x[3] = (int16_t)x0, z[3] = (int16_t)z1;
}

static PeImpRoomLogic *script_room(const uint8_t *code, size_t n) {
    static uint8_t rdt[700];
    memset(rdt, 0, sizeof rdt);
    rdt[8 + 17 * 4] = 100;
    const size_t end = 4 + n + 2;
    if (100 + end + 1 > sizeof rdt) return NULL;
    const uint8_t head[] = { 4, 0, (uint8_t)end, 0 };
    memcpy(rdt + 100, head, 4);
    memcpy(rdt + 104, code, n);
    rdt[104 + n] = 0x01;
    rdt[100 + end] = 0x01;
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    if (!builder) return NULL;
    if (pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt)) return NULL;
    return pe_imp_logic_finish(builder);
}

static void test_re2_own_functions(void) {
    static const uint8_t proc0[] = {
        0x24, 0x40, 0, 0,                                          /* v40 = 0 */
        0x0D, 0, 8, 0, 3, 0, 0x26, 0, 0, 0x40, 1, 0, 0x0E, 0,      /* for 3: v40 += 1 */
        0x18, 2,                                                   /* gosub 2: v41 += 5 */
        0x06, 0, 14, 0, 0x23, 0, 0x40, 0, 3, 0, 0x22, 4, 0x50, 1,  /* if v40 == 3: flag 0x50 */
        0x07, 0, 8, 0, 0x22, 4, 0x51, 1,                           /* else: flag 0x51 */
        0x06, 0, 14, 0, 0x23, 0, 0x40, 0, 9, 0, 0x22, 4, 0x52, 1,  /* if v40 == 9: flag 0x52 */
        0x07, 0, 8, 0, 0x22, 4, 0x53, 1,                           /* else: flag 0x53 */
        0x0F, 6, 28, 0, 0x23, 0, 0x42, 3, 4, 0,                    /* while v42 < 4: */
        0x26, 0, 0, 0x42, 1, 0,                                    /*   v42 += 1 */
        0x06, 0, 10, 0, 0x23, 0, 0x42, 0, 2, 0, 0x1A, 0, 0x08, 0,  /*   if v42 == 2: break */
        0x10, 0,
        0x24, 0x43, 2, 0,                                          /* v43 = 2 */
        0x13, 0x43, 32, 0,                                         /* switch v43: */
        0x14, 0, 6, 0, 1, 0, 0x22, 4, 0x54, 1, 0x1A, 0,            /*   case 1: flag 0x54 */
        0x14, 0, 6, 0, 2, 0, 0x22, 4, 0x55, 1, 0x1A, 0,            /*   case 2: flag 0x55 */
        0x15, 0, 0x22, 4, 0x56, 1, 0x16, 0,                        /*   default: flag 0x56 */
        0x24, 0x44, 7, 0, 0x1D, 0x44, 2, 1, 0x24, 0x45, 0, 0,      /* v44 = 7, copied into "v45 = 0" */
        0x09, 0x0A, 2, 0, 0x22, 4, 0x57, 1,                        /* sleep 2, then flag 0x57 */
        0x01, 0
    };
    static const uint8_t proc2[] = { 0x26, 0, 0, 0x41, 5, 0, 0x19, 0 };
    static uint8_t rdt[400];
    memset(rdt, 0, sizeof rdt);
    rdt[8 + 17 * 4] = 100;
    uint8_t *scd = rdt + 100;
    const unsigned at0 = 6, at1 = at0 + sizeof proc0, at2 = at1 + 2;
    scd[0] = (uint8_t)at0, scd[2] = (uint8_t)at1, scd[4] = (uint8_t)at2;
    memcpy(scd + at0, proc0, sizeof proc0);
    scd[at1] = 0x01;
    memcpy(scd + at2, proc2, sizeof proc2);
    CHECK(100 + at2 + sizeof proc2 <= sizeof rdt && at2 < 256);
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    CHECK(builder);
    if (!builder) return;
    CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    PeImpRoomLogic *logic = pe_imp_logic_finish(builder);
    CHECK(logic);
    if (!logic) return;
    static PeReScdRun run;
    static PeReFlags flags;
    memset(&flags, 0, sizeof flags);
    pe_re_scd_run(logic, &flags, NULL, &run);
    CHECK(run.skipped == 0);
    CHECK(flags.work[0x40] == 3 && flags.work[0x41] == 5 && flags.work[0x42] == 2);
    CHECK(pe_re_flag(&flags, 4, 0x50) && !pe_re_flag(&flags, 4, 0x51));
    CHECK(!pe_re_flag(&flags, 4, 0x52) && pe_re_flag(&flags, 4, 0x53));
    CHECK(!pe_re_flag(&flags, 4, 0x54) && pe_re_flag(&flags, 4, 0x55) && !pe_re_flag(&flags, 4, 0x56));
    CHECK(flags.work[0x45] == 7 && run.npatch == 1);
    CHECK(!pe_re_flag(&flags, 4, 0x57) && run.task[1].status);
    CHECK(run.task[1].ifel[0] == -1 && run.task[1].loop[0] == 0 && run.task[1].sub == 0);   /* in the sleep */
    pe_re_scd_tick(logic, &flags, NULL, &run);                 /* Sleeping counts to 0 and yields */
    CHECK(!pe_re_flag(&flags, 4, 0x57) && run.task[1].status);
    pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(pe_re_flag(&flags, 4, 0x57) && !run.task[1].status && run.skipped == 0);
    free(logic);
    printf("ok: RE2's own scheduler and command functions\n");
}

/* Scripts run until they yield, as RE2's scheduler runs them (pe_re_run_guard.h): a 128 x 255 loop
 * finishes inside one frame, and a task that never yields is ended once, counted, with where it stood,
 * and the task after it still gets its whole turn that frame. */
static void test_run_to_yield(void) {
    static const uint8_t init0[] = {
        0x24, 0x42, 0, 0,                                          /* v42 = 0 */
        0x0F, 6, 8, 0, 0x23, 0, 0x42, 3, 4, 0, 0x10, 0,            /* while v42 < 4: nothing (never ends) */
        0x22, 4, 0x61, 1, 0x01, 0                                  /* never reached: flag 0x61 */
    };
    static const uint8_t main0[] = {
        0x24, 0x40, 0, 0,                                          /* v40 = 0 */
        0x0D, 0, 16, 0, 128, 0,                                    /* for 128: */
        0x0D, 0, 8, 0, 255, 0, 0x26, 0, 0, 0x40, 1, 0, 0x0E, 0,    /*   for 255: v40 += 1 */
        0x0E, 0,
        0x22, 4, 0x60, 1,                                          /* flag 0x60 */
        0x09, 0x0A, 1, 0, 0x01, 0                                  /* sleep 1, end */
    };
    static uint8_t rdt[400];
    memset(rdt, 0, sizeof rdt);
    rdt[8 + 16 * 4] = 200, rdt[8 + 17 * 4] = 100;
    rdt[200] = 2, memcpy(rdt + 202, init0, sizeof init0);
    rdt[100] = 2, memcpy(rdt + 102, main0, sizeof main0);
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    CHECK(builder);
    if (!builder) return;
    CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    PeImpRoomLogic *logic = pe_imp_logic_finish(builder);
    CHECK(logic);
    if (!logic) return;
    static PeReScdRun run;
    static PeReFlags flags;
    memset(&flags, 0, sizeof flags);
    pe_re_scd_run(logic, &flags, NULL, &run);
    CHECK(run.skipped == 0);
    CHECK(flags.work[0x40] == 128 * 255 && pe_re_flag(&flags, 4, 0x60));          /* the whole loop, one frame */
    CHECK(!pe_re_flag(&flags, 4, 0x61) && run.stopped == 1 && !run.task[0].status); /* the stuck task ended */
    CHECK(run.hung_at >= 202 + 4 && run.hung_at < 202 + 16 && run.hung_level == 0);  /* in its while */
    CHECK(run.guard.longest == PE_RE_RUN_LIMIT && run.task[1].status);              /* main sleeps */
    const int executed = run.executed;
    for (int f = 0; f < 3; f++) pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(run.stopped == 1 && run.executed - executed < 10 && !run.task[1].status);  /* ended once, not every frame */
    CHECK(!pe_re_run_margin_ok(PE_RE_RUN_LIMIT / 4 + 1, 0) && pe_re_run_margin_ok(5000, 0));
    free(logic);
    printf("ok: scripts run until they yield; a task that never yields is ended once\n");
}

/* SCE1.C Message_on: the record's Stop_hi << 16 is on until the message closes (MOJIDISP.C puts
 * back Stop_flg as it was); STOP_ROOM_TRANS stops the scheduler meanwhile. */
static void test_message_stop(void) {
    static uint8_t rdt[200];
    memset(rdt, 0, sizeof rdt);
    rdt[8 + 17 * 4] = 100;
    const uint8_t script[] = {
        4, 0, 12, 0,
        0x2b, 0, 3, 0, 0x00, 0x22,                         /* proc 0: message 3, stop bits 25 and 29 */
        0x01, 0,
        0x22, 4, 0x41, 1, 0x01, 0                          /* proc 1, every frame: a flag */
    };
    memcpy(rdt + 100, script, sizeof script);
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    CHECK(builder);
    if (!builder) return;
    CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    PeImpRoomLogic *logic = pe_imp_logic_finish(builder);
    CHECK(logic);
    if (!logic) return;
    static PeReScdRun run;
    PeReFlags flags = {0};
    pe_re_flag_set(&flags, PE_RE_FG_STOP, 31 - 27, 1);    /* on before: stays after */
    pe_re_scd_run(logic, &flags, NULL, &run);
    CHECK(run.message == 3 && run.stop_held);
    CHECK(pe_re_flag(&flags, PE_RE_FG_STOP, PE_RE_STOP_EVENTS) && pe_re_flag(&flags, PE_RE_FG_STOP, 31 - 29));
    pe_re_flag_set(&flags, 4, 0x41, 0);
    pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(!pe_re_flag(&flags, 4, 0x41));                   /* the scheduler waits */
    pe_re_scd_message_closed(&flags, &run);
    CHECK(!run.stop_held && !pe_re_flag(&flags, PE_RE_FG_STOP, PE_RE_STOP_EVENTS));
    CHECK(!pe_re_flag(&flags, PE_RE_FG_STOP, 31 - 29) && pe_re_flag(&flags, PE_RE_FG_STOP, 31 - 27));
    pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(pe_re_flag(&flags, 4, 0x41));
    free(logic);
    printf("ok: Message_on's stop bits until the message closes\n");
}

/* Se_on in the room's bank finds its waves as SND.C Snd_se_stad does: the EDT entry (RDT section 0)
 * names a program, a tone and how many tones follow, and each tone's VagAtr in the VAB header
 * (section 1) its wave; an entry of 0xFF bytes and one past the table play nothing */
static unsigned test_script_bank(void *ctx, unsigned bank, unsigned se, PeReSeTone tones[8], uint8_t *code) {
    (void)ctx;
    *code = bank == 4 ? PE_RE_SOUND_CORE : PE_RE_SOUND_ARMS;
    tones[0] = (PeReSeTone){(uint8_t)se, 100, -12};
    return 1;
}

static void test_room_se_waves(void) {
    static uint8_t rdt[3000];
    memset(rdt, 0, sizeof rdt);
    rdt[8 + 17 * 4] = 100;
    rdt[8 + 0 * 4] = 200;                                  /* EDT, three entries */
    rdt[8 + 1 * 4] = 212;                                  /* VAB header */
    const uint8_t edt[] = {0, 1, 0x20, 0x20, 0xFF, 0xFF, 0xFF, 0xFF, 0, 0, 0, 0};
    memcpy(rdt + 200, edt, sizeof edt);
    uint8_t *vh = rdt + 212;
    memcpy(vh, "pBAV", 4);
    vh[22] = 9;                                            /* waves */
    vh[0x820 + 512 + 2 * 32 + 22] = 7;                     /* program 1, tone 2 */
    vh[0x820 + 512 + 3 * 32 + 22] = 8;                     /* its extra tone */
    vh[0x820 + 0 * 32 + 22] = 3;                           /* program 0, tone 0 */
    const uint8_t script[] = {
        2, 0,
        0x36, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,              /* SE 0: two tones */
        0x36, 2, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0,              /* SE 1: none */
        0x36, 2, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0,              /* SE 2: one tone */
        0x36, 2, 9, 0, 0, 0, 0, 0, 0, 0, 0, 0,              /* past the table */
        0x36, 1, 5, 0, 1, 0, 0, 0, 0, 0, 0, 0,
        0x36, 4, 6, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0x36, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0,              /* bank 0 outside a door: silent no-op, not skipped */
        0x01, 0
    };
    memcpy(rdt + 100, script, sizeof script);
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    CHECK(builder);
    if (!builder) return;
    CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    PeImpRoomLogic *logic = pe_imp_logic_finish(builder);
    CHECK(logic);
    if (!logic) return;
    static PeReScdRun run;
    PeReFlags flags = {0};
    const PeReScdHost host = {.bank_tones = test_script_bank};
    pe_re_scd_run(logic, &flags, &host, &run);
    CHECK(!run.skipped && run.sound_bank[3] == PE_RE_SOUND_ARMS && run.sound_cues[3] == 5);
    CHECK(run.sound_bank[4] == PE_RE_SOUND_CORE && run.sound_cues[4] == 6);
    CHECK(run.sound_semis[3] == -12 && run.sound_left[4] == 100);   /* each at its tone's note and volume */
    CHECK(run.sound_count == 5 && run.sound_cues[0] == 7 && run.sound_cues[1] == 8 && run.sound_cues[2] == 3);
    /* and her own cry, asked for from outside the scripts (EM29.C Em29_Pl0f): the core bank's */
    const int32_t at[3] = {0, 0, 0};
    CHECK(pe_re_scd_player_sound(logic, &flags, &host, &run, 0, at) == 1 && run.sound_count == 6);
    CHECK(run.sound_bank[5] == PE_RE_SOUND_CORE && run.sound_cues[5] == 0 && run.sound_semis[5] == -12);
    free(logic);
    printf("ok: Se_on plays the waves its EDT entry names\n");
}

/* Sce_bgm_control packs the bytes before splitting channel and command, as Snd_bgm_ctr's code word does,
 * and a master volume byte (stored plus one) for the channel's VAB; a program's volume changes nothing */
static void test_bgm_control_bytes(void) {
    static uint8_t rdt[200];
    memset(rdt, 0, sizeof rdt);
    rdt[8 + 17 * 4] = 100;
    const uint8_t script[] = {
        2, 0,
        0x51, 0x10, 0x21, 0, 0x41, 0,                      /* channel 2: play, the sub VAB at 0x40 */
        0x51, 0, 6, 2, 0x20, 5,                            /* no command; program 2's volume and pan */
        0x51, 0, 0, 0, 0x50, 0,                            /* channel 0: the main VAB at 0x4F */
        0x01, 0
    };
    memcpy(rdt + 100, script, sizeof script);
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    CHECK(builder);
    if (!builder) return;
    CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    PeImpRoomLogic *logic = pe_imp_logic_finish(builder);
    CHECK(logic);
    if (!logic) return;
    static PeReScdRun run;
    PeReFlags flags = {0};
    pe_re_scd_run(logic, &flags, NULL, &run);
    CHECK(run.bgm_command[2] == 1 && run.bgm_revision[2] == 1);
    CHECK(run.bgm_revision[0] == 0 && run.bgm_command[0] == 0);
    CHECK(run.bgm_volume[1] == 0x41 && run.bgm_volume[0] == 0x50);
    CHECK(run.skipped == 0);
    free(logic);
    printf("ok: Sce_bgm_control's channel, command and master volume bytes\n");
}

/* Splc_sce and Splc_ret set the work's routine and Type bits as SCE2.C does, with STAT_SUB_PLAYER */
static void test_partner_held(void) {
    static uint8_t rdt[200];
    memset(rdt, 0, sizeof rdt);
    rdt[8 + 17 * 4] = 100;
    const uint8_t script[] = {
        2, 0,
        0x2e, 2, 0,                                        /* the partner */
        0x71,                                              /* held by the scene */
        0x01, 0
    };
    memcpy(rdt + 100, script, sizeof script);
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    CHECK(builder);
    if (!builder) return;
    CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    PeImpRoomLogic *logic = pe_imp_logic_finish(builder);
    CHECK(logic);
    if (!logic) return;
    static PeReScdRun run;
    PeReFlags flags = {0};
    pe_re_flag_set(&flags, PE_RE_FG_STATUS, 3, 1);
    pe_re_scd_run(logic, &flags, NULL, &run);
    const int16_t *w = run.works[1];
    CHECK(w[PE_RE_MEMBER_ROUTINE0] == 4 && w[PE_RE_MEMBER_ROUTINE1] == 6 && !w[PE_RE_MEMBER_ROUTINE1 + 1]);
    CHECK((uint16_t)w[PE_RE_MEMBER_TYPE] == 0x5000 && !pe_re_flag(&flags, PE_RE_FG_STATUS, 3));
    free(logic);
    rdt[105] = 0x70;                                       /* back to following */
    builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    CHECK(builder);
    if (!builder) return;
    CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    logic = pe_imp_logic_finish(builder);
    CHECK(logic);
    if (!logic) return;
    pe_re_scd_run(logic, &flags, NULL, &run);
    w = run.works[1];
    CHECK(w[PE_RE_MEMBER_ROUTINE0] == 1 && !w[PE_RE_MEMBER_ROUTINE1]);
    CHECK((uint16_t)w[PE_RE_MEMBER_TYPE] == 0x400 && pe_re_flag(&flags, PE_RE_FG_STATUS, 3));
    free(logic);
    printf("ok: Splc_sce and Splc_ret set the partner's routine and Type\n");
}

/* The following partner steers along the room's walking areas (RDT section 12; ROOT_CK.C read for
 * behaviour): an L of three boxes, her in the first, the player in the third. The route is looked at on
 * the seventh frame; the line from her to the second doorway passes inside the first doorway less 800 at
 * each end, so she heads straight for the second. In the goal's own area she heads for the goal. */
static void partner_route_room(uint8_t *rdt, size_t size) {
    memset(rdt, 0, size);
    rdt[8 + 17 * 4] = 100;
    rdt[100] = 2, rdt[102] = 0x01;                        /* proc 0: evt_end */
    rdt[8 + 12 * 4] = 120;                                /* pBlock */
    static const int16_t box[3][6] = {{0, 0, 4000, 4000, 0, 2}, {4000, 0, 8000, 4000, 0, 5},
                                      {4000, 4000, 8000, 8000, 0, 2}};
    rdt[120] = 3;
    for (int i = 0; i < 3; i++)
        for (int k = 0; k < 6; k++) {
            rdt[124 + 12 * i + 2 * k] = (uint8_t)(box[i][k] & 0xFF);
            rdt[124 + 12 * i + 2 * k + 1] = (uint8_t)((uint16_t)box[i][k] >> 8);
        }
}

static void test_partner_route(void) {
    static uint8_t rdt[200];
    partner_route_room(rdt, sizeof rdt);
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    CHECK(builder);
    if (!builder) return;
    CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    PeImpRoomLogic *logic = pe_imp_logic_finish(builder);
    CHECK(logic);
    if (!logic) return;
    /* an enemy's way there (pe_re_scd_route): the same doorway, only when it looks; an area's middle; none outside */
    int to[2];
    CHECK(pe_re_scd_route(logic, 0, 2000, 2000, 6000, 7000, -1, to) == 0);
    CHECK(pe_re_scd_route(logic, 1, 2000, 2000, 6000, 7000, -1, to) == 1 && to[0] == 6000 && to[1] == 4000);
    CHECK(pe_re_scd_route(logic, 0, 7000, 5000, 6000, 7000, -1, to) == 1 && to[0] == 6000 && to[1] == 7000);
    CHECK(pe_re_scd_route(logic, 0, 7000, 5000, 0, 0, 5, to) == 1 && to[0] == 6000 && to[1] == 6000);
    CHECK(pe_re_scd_route(logic, 1, 9000, 9000, 6000, 7000, -1, to) == 0);
    CHECK(pe_re_scd_route(NULL, 1, 2000, 2000, 6000, 7000, -1, to) == -1);
    static PeReScdRun run;
    memset(&run, 0, sizeof run);
    PeReFlags flags = {0};
    pe_re_flag_set(&flags, PE_RE_FG_STATUS, 3, 1);
    int16_t *w = run.works[1], *pl = run.works[0];
    w[0] = 1, w[PE_RE_MEMBER_ROUTINE0] = 1, w[PE_RE_MEMBER_ID] = 0x41;
    w[PE_RE_MEMBER_POS_X] = 2000, w[PE_RE_MEMBER_POS_Z] = 2000;
    pl[0] = 1, pl[PE_RE_MEMBER_POS_X] = 6000, pl[PE_RE_MEMBER_POS_Z] = 7000;
    double dx, dz;
    for (int i = 0; i < 6; i++) CHECK(pe_re_scd_partner_follow(logic, &run, &flags, 0, &dx, &dz));
    CHECK(!run.partner_way_set);
    CHECK(pe_re_scd_partner_follow(logic, &run, &flags, 0, &dx, &dz));
    CHECK(run.partner_way_set && run.partner_way[0] == 6000 && run.partner_way[1] == 4000);
    /* in the player's own area: the goal itself (Spl_r_pos row 0, the nearer of the two points) */
    w[PE_RE_MEMBER_POS_X] = 7000, w[PE_RE_MEMBER_POS_Z] = 5000;
    CHECK(pe_re_scd_partner_follow(logic, &run, &flags, 0, &dx, &dz));
    CHECK(run.partner_way_set && run.partner_way[0] > 4000 && run.partner_way[1] > 4000);
    /* any other walker's: the area, its box, and the way there (straight on in the same one, none outside) */
    int areas, box[4], wx, wz;
    CHECK(pe_re_scd_area(logic, 5000, 5000, &areas) == 2 && areas == 3 && pe_re_scd_area(logic, 100, 7000, NULL) == -1);
    CHECK(!pe_re_scd_area_box(logic, 1, box) && box[0] == 4000 && box[1] == 0 && box[2] == 8000 && box[3] == 4000);
    CHECK(pe_re_scd_area_box(logic, 3, box) && pe_re_scd_area_box(logic, -1, box));
    CHECK(pe_re_scd_way(logic, 2000, 2000, 6000, 7000, &wx, &wz) && wx == 6000 && wz == 4000);
    CHECK(pe_re_scd_way(logic, 5000, 5000, 7000, 7000, &wx, &wz) && wx == 7000 && wz == 7000);
    CHECK(!pe_re_scd_way(logic, 100, 7000, 7000, 7000, &wx, &wz));
    free(logic);
    printf("ok: the partner follows the room's walking areas\n");
}

/* A battle holds the room's own frame, not the partner's: she walks after the player where the battle has them, at
 * the room's pace and in her own clips, and the room's player isn't moved for it. A scene's hold on her stands, and
 * an enemy where she is does nothing by standing there. */
static void test_partner_in_battle(void) {
    static uint8_t rdt[200];
    partner_route_room(rdt, sizeof rdt);
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    CHECK(builder && !pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    if (!builder) return;
    static PeReSession s, field;
    memset(&s, 0, sizeof s);
    s.game = pe_re_game_named("re2");
    s.logic = pe_imp_logic_finish(builder);
    CHECK(s.game && s.logic);
    if (!s.game || !s.logic) return;
    CHECK(!pe_re_session_partner_step(&s, 6000, 7000, 0));   /* nobody */
    int16_t *w = s.run.works[1], *pl = s.run.works[0];
    w[0] = 1, w[PE_RE_MEMBER_ROUTINE0] = 1, w[PE_RE_MEMBER_ID] = 0x45;
    w[PE_RE_MEMBER_POS_X] = 5000, w[PE_RE_MEMBER_POS_Z] = 5000;
    pl[0] = 1, pl[PE_RE_MEMBER_POS_X] = 100, pl[PE_RE_MEMBER_POS_Z] = 200, pl[PE_RE_MEMBER_CDIR_Y] = 300;
    CHECK(!pe_re_session_partner_step(&s, 7000, 7000, 0));   /* placed, not following */
    pe_re_flag_set(&s.progress.flags, PE_RE_FG_STATUS, 3, 1);
    field = s;
    int16_t *fl = field.run.works[0];
    fl[PE_RE_MEMBER_POS_X] = 7000, fl[PE_RE_MEMBER_POS_Z] = 7000, fl[PE_RE_MEMBER_CDIR_Y] = 0;
    int same = 1;
    for (int i = 0; i < 90; i++) {
        double dx, dz;
        CHECK(pe_re_session_partner_step(&s, 7000, 7000, 4096));
        int16_t *fw = field.run.works[1];
        if (pe_re_scd_partner_follow(field.logic, &field.run, &field.progress.flags, 0, &dx, &dz))
            fw[PE_RE_MEMBER_POS_X] = (int16_t)lround(fw[PE_RE_MEMBER_POS_X] + dx),
            fw[PE_RE_MEMBER_POS_Z] = (int16_t)lround(fw[PE_RE_MEMBER_POS_Z] + dz);
        pe_re_scd_partner_animate(&field.run);
        same &= fw[PE_RE_MEMBER_POS_X] == w[PE_RE_MEMBER_POS_X] && fw[PE_RE_MEMBER_POS_Z] == w[PE_RE_MEMBER_POS_Z];
    }
    CHECK(same && hypot(w[PE_RE_MEMBER_POS_X] - 7000, w[PE_RE_MEMBER_POS_Z] - 7000) < 1500);
    CHECK(s.run.pl_motion[1].active && s.run.pl_motion[1].routine && s.run.pl_motion[1].elapsed > 0);
    int16_t *e = s.run.works[2];                             /* a zombie on the very spot: it is what strikes that hurts her */
    e[0] = 1, e[PE_RE_MEMBER_ID] = 0x10, e[PE_RE_MEMBER_POS_X] = w[PE_RE_MEMBER_POS_X], e[PE_RE_MEMBER_POS_Z] = w[PE_RE_MEMBER_POS_Z];
    for (int i = 0; i < 20; i++) CHECK(pe_re_session_partner_step(&s, 7000, 7000, 4096));
    CHECK(w[PE_RE_MEMBER_ROUTINE0] == 1 && !s.run.partner_hurt_left && pe_re_session_partner_open(&s));
    CHECK(s.run.partner_mind.sees && s.run.partner_mind.type);
    CHECK(pl[PE_RE_MEMBER_POS_X] == 100 && pl[PE_RE_MEMBER_POS_Z] == 200 && pl[PE_RE_MEMBER_CDIR_Y] == 300);
    const int16_t x = w[PE_RE_MEMBER_POS_X];
    CHECK(!pe_re_session_partner_step(&s, NAN, 7000, 0));
    s.run.actor_stopped[1] = 1;                              /* a script holds her */
    CHECK(!pe_re_session_partner_step(&s, 100, 100, 0) && w[PE_RE_MEMBER_POS_X] == x);
    free(s.logic);
    printf("ok: the partner follows through a battle\n");
}

/* The nest over 6-14 (pe_re_larvae_re2.c; Set_child): while the room lets it, it drops two or five larvae where she is, sooner as
 * she moves; they fall, crawl to her and spit, one at a time; no more than the room has slots for, and no fights */
static void test_larva_nest(void) {
    static uint8_t rdt[200];
    memset(rdt, 0, sizeof rdt);
    static const uint8_t nest[22] = {0x44, 0, 0, 0x3b, 2, 0x60, 0, 0x28, 0, 0xff, 0, 0, 0x84, 0xea};   /* 5500 up */
    memcpy(rdt + 104, nest, sizeof nest);
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    CHECK(builder && !pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    if (!builder) return;
    static PeReSession s;
    static PeRe2RoomCollision room;
    memset(&s, 0, sizeof s);
    s.game = pe_re_game_named("re2"), s.logic = pe_imp_logic_finish(builder), s.stage = 5, s.room = 0x14;
    CHECK(s.game && s.logic);
    if (!s.game || !s.logic) return;
    s.run.ran = 1, s.run.nenemy = 1, s.run.enemy[0] = 104, s.run.esp.random = 0x1234;
    int16_t *w = s.run.works[2];
    w[0] = 1, w[PE_RE_MEMBER_ID] = 0x3b, w[PE_RE_MEMBER_TYPE] = 0x6002, w[PE_RE_MEMBER_POS_Y] = -5500;
    PeReEnemyPlacement e[PE_RE_ENEMIES_MAX];
    double x = 1000;
    int took[2] = {0};
    for (int pass = 0; pass < 3; pass++) {                          /* not let; let, standing; let, walking */
        s.run.nenemy = 1, s.run.em_routine[0] = (PeReEnemyRoutine){0};
        memset(s.run.works[3], 0, sizeof s.run.works[3] * 15);
        w[PE_RE_MEMBER_SCE_FREE0] = pass > 0;
        int tick = 0;
        for (; tick < 600 && s.run.nenemy == 1; tick++) {
            pe_re_session_chase_field(&s, &room, e, pe_re_session_enemies(&s, e, PE_RE_ENEMIES_MAX), x, 0, 0, NULL, 0, 0, 0);
            if (pass == 2) x += 50;
        }
        if (!pass) CHECK(s.run.nenemy == 1);
        else took[pass - 1] = tick;
    }
    CHECK(took[0] >= 269 && took[0] < 330 && took[1] >= 25 && took[1] < 45);
    int n = pe_re_session_enemies(&s, e, PE_RE_ENEMIES_MAX);
    CHECK(n >= 2 && e[1].slot == 1 && e[1].kind == 0x3b && e[1].behaviour == 0x6001 && e[1].y <= -5400 && fabs(e[1].x - x) < 200);
    CHECK(!pe_re2_proximity_enemy(&e[1], 0));
    int fell = 0, spits = 0;
    while (fell < 100 && e[1].y < 0) {
        n = pe_re_session_enemies(&s, e, PE_RE_ENEMIES_MAX);
        pe_re_session_chase_field(&s, &room, e, n, x, 0, 0, NULL, 0, 0, 0), fell++;
    }
    CHECK(fell > 10 && fell < 25 && s.run.works[3][PE_RE_MEMBER_TYPE] == 0x2001);
    CHECK(!pe_re2_proximity_enemy(&e[1], 0));
    const double was = e[1].x;
    for (int tick = 0; tick < 4000; tick++) {
        n = pe_re_session_enemies(&s, e, PE_RE_ENEMIES_MAX);
        s.run.em_drip_count = 0;
        pe_re_session_chase_field(&s, &room, e, n, x + 1500, 0, 0, NULL, 0, 0, 0);
        spits += s.run.em_drip_count;
        CHECK(s.run.em_drip_count < 2);
    }
    CHECK(spits > 5 && fabs(e[1].x - was) + fabs((double)e[1].z) > 100 && e[1].y == 0);
    CHECK(s.run.nenemy == PE_RE_ENEMIES_MAX && n == PE_RE_ENEMIES_MAX);        /* it stops at a full room */
    s.run.em_dead[7] = 1;                                               /* one gone makes room for one more */
    for (int tick = 0; tick < 2000 && s.run.em_dead[7]; tick++)
        pe_re_session_chase_field(&s, &room, e, pe_re_session_enemies(&s, e, PE_RE_ENEMIES_MAX), x, 0, 0, NULL, 0, 0, 0);
    CHECK(!s.run.em_dead[7] && s.run.works[9][PE_RE_MEMBER_TYPE] & 1);
    free((void *)s.logic);
    puts("ok: the nest drops its larvae");
}

/* Plc_heal, Poison_clr, Evt_next2 and Break_point run (none is skipped); Poison_clr ends the player's
 * scripted walk as plc_ret does. `last` is the opcode after the heal: Poison_clr, or a Break_point. */
static void heal_run(uint8_t last, PeReScdRun *run) {
    static uint8_t rdt[200];
    memset(rdt, 0, sizeof rdt);
    rdt[8 + 17 * 4] = 100;
    const uint8_t script[] = {
        4, 0, 25, 0,
        0x2e, 1, 0,                                        /* the player */
        0x40, 0, 4, 0x10, 0xe8, 0x03, 0, 0,                /* plc_dest: walk to x 1000 */
        0x83, 0x1c, 0x89, last,                            /* Plc_heal, Break_point, Evt_next2, then `last` */
        0x22, 4, 0x50, 1, 0x01, 0,                         /* a flag: the task got here */
        0x01, 0                                            /* proc 1 */
    };
    memcpy(rdt + 100, script, sizeof script);
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    CHECK(builder);
    if (!builder) return;
    CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    PeImpRoomLogic *logic = pe_imp_logic_finish(builder);
    CHECK(logic);
    if (!logic) return;
    PeReFlags flags = {0};
    pe_re_scd_run(logic, &flags, NULL, run);
    CHECK(pe_re_flag(&flags, 4, 0x50));
    CHECK(run->skipped == 0);
    CHECK(run->heals == 1);
    free(logic);
}

static void test_heal_and_poison_clear(void) {
    static PeReScdRun run;
    heal_run(0x1c, &run);
    CHECK(run.player_dest.moving);                         /* nothing ended the walk */
    heal_run(0x87, &run);
    CHECK(!run.player_dest.moving && !run.pl_motion[0].active);
}

/* Cut_be_set: a script switches camera 0's switch zone to camera 1 off, then back on. */
static void test_cut_be_set(void) {
    PeImpCameraZone cz[4];
    memset(cz, 0, sizeof cz);
    for (int i = 0; i < 4; i++) cz[i].flag = 0xff01;
    cz[0].from = 0, cz[0].to = 0, rect(cz[0].x, cz[0].z, 0, 0, 2100, 1000);
    cz[1].from = 0, cz[1].to = 1, rect(cz[1].x, cz[1].z, 2000, 0, 4000, 1000);
    cz[2].from = 1, cz[2].to = 0, rect(cz[2].x, cz[2].z, 0, 0, 4000, 1000);
    cz[3].from = 1, cz[3].to = 0, rect(cz[3].x, cz[3].z, 0, 0, 1800, 1000);
    static uint8_t rdt[400];
    memset(rdt, 0, sizeof rdt);
    rdt[8 + 8 * 4] = 200, rdt[8 + 17 * 4] = 100;            /* RVD at 200, the main script at 100 */
    const uint8_t script[] = {
        4, 0, 14, 0,
        0x61, 0, 1, 0, 0x22, 4, 0x50, 1, 0x01, 0,              /* camera 0's first zone + 1 off; a flag */
        0x01, 0                                                /* proc 1 */
    };
    memcpy(rdt + 100, script, sizeof script);
    for (int k = 0; k < 4; k++) {
        uint8_t *r = rdt + 200 + 20 * k;
        r[0] = 0x01, r[1] = 0xff, r[2] = cz[k].from, r[3] = cz[k].to;
        for (int c = 0; c < 4; c++) {
            r[4 + 4 * c] = (uint8_t)cz[k].x[c], r[5 + 4 * c] = (uint8_t)(cz[k].x[c] >> 8);
            r[6 + 4 * c] = (uint8_t)cz[k].z[c], r[7 + 4 * c] = (uint8_t)(cz[k].z[c] >> 8);
        }
    }
    rdt[280] = rdt[281] = 0xff;
    PeImpLogicBuilder *b = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    CHECK(b && !pe_imp_logic_add(b, PE_IMP_LOGIC_RDT0, 1, rdt, 300) && !pe_imp_logic_add_camera_zone(b, cz, 4));
    PeImpRoomLogic *l = b ? pe_imp_logic_finish(b) : NULL;
    CHECK(l);
    if (!l) return;
    static PeReScdRun run;
    PeReFlags flags = {0};
    pe_re_scd_run(l, &flags, NULL, &run);
    CHECK(pe_re_flag(&flags, 4, 0x50) && run.cut_be[1] == 0x100);
    CHECK(pe_re_camera_at(l, 0, 0, 2500, 500) == 1);                 /* as built */
    CHECK(pe_re_camera_at_run(l, &run, 0, 0, 2500, 500) == 0);      /* switched off: the camera holds */
    CHECK(pe_re_camera_at_run(l, &run, 1, 0, 1000, 500) == 0);      /* camera 1's own switch still works */
    run.cut_be[1] = 0x101;                                           /* on again (Be_flg 1) */
    CHECK(pe_re_camera_at_run(l, &run, 0, 0, 2500, 500) == 1);
    free(l);
}

/* Flag groups 36-39 (ExData0-3): set and checked like the others (Dual Shock room B-16 checks 38, 172). */
static void test_ex_data_groups(void) {
    const uint8_t rdt[] = {
        [8 + 17 * 4] = 100,
        [100] = 4, 0, 26, 0,
        0x22, 38, 172, 1, 0x22, 39, 255, 1,
        0x06, 0, 10, 0, 0x21, 38, 172, 1, 0x22, 4, 0x52, 1, 0x08, 0,
        0x01, 0
    };
    PeImpLogicBuilder *b = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    CHECK(b && !pe_imp_logic_add(b, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    PeImpRoomLogic *l = b ? pe_imp_logic_finish(b) : NULL;
    CHECK(l);
    if (!l) return;
    static PeReScdRun run;
    PeReFlags flags = {0};
    pe_re_scd_run(l, &flags, NULL, &run);
    CHECK(pe_re_flag(&flags, 38, 172) && pe_re_flag(&flags, 39, 255) && pe_re_flag(&flags, 4, 0x52));
    CHECK(!pe_re_flag(&flags, 40, 0));                                       /* past Flg_addr: none */
    free(l);
}

static void test_part_commands(void) {
    const uint8_t rdt[] = {
        [8 + 17 * 4] = 100,
        [100] = 8, 0, 10, 0, 12, 0, 49, 0,
        1, 0, 1, 0,
        0x2e, 3, 4,
        0x7a, 0, 12, 64, 16, 16, 0x53, 3, 100, 0, 10, 0, 0, 0, 20, 0,
        0x7b, 13, 0x53, 3, 200, 0, 0, 0, 20, 0, 0, 0, 0, 0, 0, 0,
        1, 0,
        0x44, 0, 4, 0x1f, 0, 0, 0, 0, 0, 0xff, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        1, 0
    };
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 1);
    if (!builder) { CHECK(0); return; }
    CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    PeImpRoomLogic *logic = pe_imp_logic_finish(builder);
    if (!logic) { CHECK(0); return; }
    static PeReScdRun run;
    PeReFlags flags = {0};
    pe_re_scd_run(logic, &flags, NULL, &run);
    pe_re_scd_exec(logic, &run, 2, 3);
    pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(run.works[6][PE_RE_MEMBER_ID] == 0x1f);
    pe_re_scd_exec(logic, &run, 2, 2);
    pe_re_scd_tick(logic, &flags, NULL, &run);
    const PeRePartCommand *burst = &run.parts[2 + 4][12], *fall = &run.parts[2 + 4][13];
    CHECK(burst->action == PE_RE_PART_BURST && burst->heading == 0x353 && burst->speed == 100);
    CHECK(burst->rgb[0] == 64 && burst->rgb[1] == 16 && burst->rgb[2] == 16);
    CHECK(burst->drag == 10 && burst->vertical_speed == 0 && burst->gravity == 20);
    CHECK(fall->action == PE_RE_PART_FALL && fall->heading == 0x353 && fall->speed == 200);
    CHECK(fall->gravity == 20 && fall->spin[0] == 0 && fall->spin[1] == 0 && fall->spin[2] == 0);
    CHECK(run.parts[2][12].action == PE_RE_PART_ATTACHED);
    {
        PeRePartFx fx[PE_RE_PART_FX_MAX];
        CHECK(pe_re_scd_part_fx(&run, fx, PE_RE_PART_FX_MAX) == 2);
        CHECK(fx[0].slot == 4 && fx[0].kind == 0x1f && fx[0].part == 12 && fx[0].action == PE_RE_PART_BURST && fx[0].seq > 0);
        CHECK(fx[1].slot == 4 && fx[1].kind == 0x1f && fx[1].part == 13 && fx[1].action == PE_RE_PART_FALL && fx[1].seq > fx[0].seq);
        PeReSceneActor actors[16];
        const int nactors = pe_re_scd_scene_actors(&run, actors, 16);
        int found = 0;
        for (int i = 0; i < nactors; i++)
            if (actors[i].slot == 4) { found = 1; CHECK(actors[i].part_hidden == ((1u << 12) | (1u << 13))); }
        CHECK(found);
    }
    pe_re_scd_exec(logic, &run, 2, 3);
    pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(burst->action == PE_RE_PART_ATTACHED && fall->action == PE_RE_PART_ATTACHED);
    {
        PeRePartFx fx[PE_RE_PART_FX_MAX];
        CHECK(pe_re_scd_part_fx(&run, fx, PE_RE_PART_FX_MAX) == 0);
    }
    free(logic);
}

/* ROOM.C Em_init_move: a placement's Motion (mode + 1, move) and Ctr_flg are the clip it starts in, over what a
 * script gave it in that frame; none without one, and none for one placed after the room has opened. */
static void test_start_poses(void) {
    const uint8_t rdt[] = {
        [8 + 17 * 4] = 100,
        [100] = 6, 0, 103, 0, 105, 0,
        0x44, 0, 0, 0x48, 0, 1, 0, 0, 0, 0xff, 0, 0, 0, 0, 0, 0, 0, 0, 0x07, 0x01, 0x44, 0,
        0x44, 0, 1, 0x48, 0, 0, 0, 0, 0, 0xff, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0x44, 0, 2, 0x1f, 0, 0, 0, 0, 0, 0xff, 0, 0, 0, 0, 0, 0, 0, 0, 0x00, 0x01, 0x04, 0,
        0x44, 0, 0xff, 0x45, 0, 0, 0, 0, 0, 0xff, 0, 0, 0, 0, 0, 0, 0, 0, 0x02, 0x03, 0x08, 0,
        0x2e, 3, 0, 0x3f, 0, 3, 0,                                    /* and a clip for the first in that frame */
        1, 0,
        1, 0,
        0x44, 0, 3, 0x48, 0, 0, 0, 0, 0, 0xff, 0, 0, 0, 0, 0, 0, 0, 0, 0x07, 0x01, 0x44, 0,
        1, 0
    };
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 1);
    if (!builder) { CHECK(0); return; }
    CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    PeImpRoomLogic *logic = pe_imp_logic_finish(builder);
    if (!logic) { CHECK(0); return; }
    static PeReScdRun run;
    PeReFlags flags = {0};
    pe_re_scd_run(logic, &flags, NULL, &run);
    CHECK(run.scene[0].active && run.scene[0].direct && run.scene[0].move == 7);
    CHECK(run.scene[0].bank == PE_RE_CLIP_ROOM && run.scene[0].loop && run.scene[0].speed == 1);
    CHECK(run.works[2][PE_RE_MEMBER_ROUTINE0] == 4 && run.works[2][PE_RE_MEMBER_ROUTINE1] == 0);
    CHECK(run.works[2][PE_RE_MEMBER_SCE_FLAGS] == 0x44);
    CHECK(run.works[3][PE_RE_MEMBER_ID] == 0x48 && !run.scene[1].direct);
    CHECK(run.scene[2].direct && run.scene[2].move == 0 && run.scene[2].bank == PE_RE_CLIP_ROOM && run.scene[2].loop);
    CHECK(run.pl_motion[1].direct && !run.pl_motion[1].routine && run.pl_motion[1].move == 2);
    CHECK(run.pl_motion[1].bank == PE_RE_CLIP_SUB0 && !run.pl_motion[1].loop && run.pl_motion[1].speed == 2);
    PeReSceneActor actors[16];
    const int n = pe_re_scd_scene_actors(&run, actors, 16);
    CHECK(n == 3 && actors[2].slot == 0xff && actors[0].slot == 0 && actors[0].room_clip && actors[0].move == 7);
    pe_re_scd_exec(logic, &run, 2, 2);
    pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(run.works[5][PE_RE_MEMBER_ID] == 0x48 && !run.scene[3].direct);
    free(logic);
}

/* The player is in the room before its scripts start: a lift's Speed_set / Add_speed (SCE1.C) moves them from
 * where they came in, and nothing else of the last room's work is kept. */
static void test_scripts_find_the_player(void) {
    const uint8_t rdt[] = {
        [8 + 17 * 4] = 100,
        [100] = 2, 0,
        0x2e, 1, 0, 0x2f, 1, 40, 0, 0x30,                             /* the player, 40 down */
        1, 0
    };
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 1);
    if (!builder) { CHECK(0); return; }
    CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    PeImpRoomLogic *logic = pe_imp_logic_finish(builder);
    if (!logic) { CHECK(0); return; }
    static PeReScdRun run;
    PeReFlags flags = {0};
    int16_t *me = run.works[0];
    me[PE_RE_MEMBER_POS_X] = -500, me[PE_RE_MEMBER_POS_Y] = -1800, me[PE_RE_MEMBER_POS_Z] = 700;
    me[PE_RE_MEMBER_CDIR_Y] = 1024, me[PE_RE_MEMBER_ROUTINE0] = 4;
    pe_re_scd_run(logic, &flags, NULL, &run);
    CHECK(run.player_set && me[PE_RE_MEMBER_POS_X] == -500 && me[PE_RE_MEMBER_POS_Y] == -1760);
    CHECK(me[PE_RE_MEMBER_POS_Z] == 700 && me[PE_RE_MEMBER_CDIR_Y] == 1024 && !me[PE_RE_MEMBER_ROUTINE0]);
    free(logic);
}

/* T0-18: a script's burst or drop reaches any work with parts (the player here), a scene object's burst
 * breaks it apart and takes it away after 30 frames (a wall broken through), its drop shows nothing, a
 * burst on a door is skipped with its reason, and every skip reason is named in the game's list. */
static void test_parts_any_work(void) {
    const uint8_t rdt[] = {
        [8 + 17 * 4] = 100,
        [100] = 10, 0, 12, 0, 14, 0, 51, 0, 72, 0,
        1, 0, 1, 0,
        0x2e, 4, 2,                                                   /* proc 2: object 2 (work 20) */
        0x7a, 0, 0, 96, 80, 64, 0, 0, 50, 0, 0, 0, 0, 0, 10, 0,       /* bursts */
        0x7b, 0, 0, 0, 0, 0, 0, 0, 10, 0, 0, 0, 0, 0, 0, 0,           /* and drops: nothing to see */
        1, 0,
        0x2e, 1, 0,                                                   /* proc 3: the player */
        0x7a, 0, 5, 64, 16, 16, 0, 1, 80, 0, 0, 0, 0, 0, 20, 0,       /* part 5 bursts */
        1, 0,
        0x2e, 5, 0,                                                   /* proc 4: door 0 (work 50) */
        0x7a, 0, 0, 64, 64, 64, 0, 0, 10, 0, 0, 0, 0, 0, 10, 0,       /* no parts there: skipped */
        1, 0
    };
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 1);
    if (!builder) { CHECK(0); return; }
    CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    PeImpRoomLogic *logic = pe_imp_logic_finish(builder);
    if (!logic) { CHECK(0); return; }
    static PeReScdRun run;
    PeReFlags flags = {0};
    pe_re_scd_run(logic, &flags, NULL, &run);
    run.works[0][0] = 1, run.works[20][0] = 1, run.works[50][0] = 1;
    pe_re_scd_exec(logic, &run, 2, 2);
    pe_re_scd_tick(logic, &flags, NULL, &run);
    int frame = -1;
    const PeRePartCommand *burst = pe_re_scd_object_bursting(&run, 2, &frame);
    CHECK(burst && frame == 0);
    CHECK(burst && burst->rgb[0] == 96 && burst->rgb[1] == 80 && burst->rgb[2] == 64 && burst->speed == 50);
    CHECK(run.skipped_by_form[PE_RE_SKIP_PARTS] == 0);                /* the drop isn't a skip */
    {
        PeRePartFx fx[PE_RE_PART_FX_MAX];
        CHECK(pe_re_scd_part_fx(&run, fx, PE_RE_PART_FX_MAX) == 0);    /* drawn with the object instead */
    }
    for (int i = 0; i < PE_RE_OBJECT_BURST_FRAMES - 1; i++) pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(run.works[20][0] != 0 && pe_re_scd_object_bursting(&run, 2, &frame) && frame == PE_RE_OBJECT_BURST_FRAMES - 1);
    pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(run.works[20][0] == 0 && !pe_re_scd_object_bursting(&run, 2, NULL));   /* gone: Be_flg 0 */
    CHECK(run.object_bursts_done == 1);

    pe_re_scd_exec(logic, &run, 2, 3);
    pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(run.parts[0][5].action == PE_RE_PART_BURST && run.parts[0][5].heading == 0x100);
    {
        PeRePartFx fx[PE_RE_PART_FX_MAX];
        CHECK(pe_re_scd_part_fx(&run, fx, PE_RE_PART_FX_MAX) == 1);
        CHECK(fx[0].work == 0 && fx[0].slot == PE_RE_PART_NO_SLOT && fx[0].part == 5 && fx[0].action == PE_RE_PART_BURST);
    }

    pe_re_scd_exec(logic, &run, 2, 4);
    pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(run.skipped_by_form[PE_RE_SKIP_PARTS] == 1 && run.skipped_by_op[0x7a] == 1);
    free(logic);

    /* every reason a command can be skipped is in each game's list, once, with what it loses */
    const PeReSkipRules *rules = pe_re_skip_rules("re2");
    CHECK(rules != NULL);
    for (unsigned form = 0; rules && form < PE_RE_SKIP_FORMS; form++) {
        int named = 0;
        for (int i = 0; i < rules->count; i++) named += rules->rule[i].form == form;
        if (named != 1) printf("  re2 skip list: form %u (%s) named %d times\n", form, pe_re_skip_form_name(form), named);
        CHECK(named == 1);
        const PeReSkipRule *r = pe_re_skip_rule(rules, form);
        CHECK(r && r->lost && r->lost[0] && strcmp(pe_re_skip_form_name(form), "?"));
    }
    CHECK(rules && rules->count == PE_RE_SKIP_FORMS);
    CHECK(pe_re_skip_rules("nothing") == NULL);
}

static void test_enemy_routines(void)
{
    const uint8_t rdt[] = {
        [8 + 17 * 4] = 100,
        [100] = 12, 0, 14, 0, 22, 0, 30, 0, 38, 0, 46, 0,
        0x01, 0,
        0x52, 7, 1, 0x16, 3, 0, 0x01, 0,   /* proc 1: id 7 type 1 on enemy 0 to routine 0x16 */
        0x52, 7, 1, 5, 3, 2, 0x01, 0,      /* proc 2: on enemy 2 to routine 5 */
        0x52, 7, 1, 9, 0, 9, 0x01, 0,      /* proc 3: at a position (any no) to routine 9 */
        0x52, 7, 1, 0x23, 3, 2, 0x01, 0,   /* proc 4: on enemy 2 to Esp_23, which ends it */
        0x01, 0
    };
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    if (!builder) { CHECK(0); return; }
    CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    PeImpRoomLogic *logic = pe_imp_logic_finish(builder);
    if (!logic) { CHECK(0); return; }
    static PeReScdRun run;
    PeReFlags flags = {0};
    pe_re_scd_run(logic, &flags, NULL, &run);

    /* 1. Crow (0x21): its scripts only have it sit where it is; the field wakes it (pe_re2_field_crow). */
    run.works[0][PE_RE_MEMBER_POS_X] = 0;
    run.works[0][PE_RE_MEMBER_POS_Y] = 0;
    run.works[0][PE_RE_MEMBER_POS_Z] = 0;
    run.works[2][0] = 1;
    run.works[2][PE_RE_MEMBER_ID] = 0x21;
    run.works[2][PE_RE_MEMBER_POS_X] = 3000;
    run.works[2][PE_RE_MEMBER_POS_Y] = -2400;
    run.works[2][PE_RE_MEMBER_POS_Z] = 0;
    for (int i = 0; i < 20; i++) pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(!run.em_alerted[0] && run.works[2][PE_RE_MEMBER_POS_X] == 3000);
    run.works[2][PE_RE_MEMBER_POS_X] = 1700;
    for (int i = 0; i < 20; i++) pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(!run.em_alerted[0] && run.scene[0].active && run.scene[0].routine);
    CHECK(run.works[2][PE_RE_MEMBER_POS_X] == 1700 && run.works[2][PE_RE_MEMBER_POS_Y] == -2400);
    {
        PeReSceneActor actors[16];
        CHECK(pe_re_scd_scene_actors(&run, actors, 16) == 1 && actors[0].kind == 0x21);
    }

    /* 2. A spider on the ceiling (0x25, type low nibble 2) stays there, lying as it hangs. */
    memset(&run.works[2], 0, sizeof run.works[2]);
    run.scene[0] = (PeReSceneMotion){0};
    run.em_alerted[0] = 0;
    run.works[2][0] = 1;
    run.works[2][PE_RE_MEMBER_ID] = 0x25;
    run.works[2][PE_RE_MEMBER_TYPE] = 2;
    run.works[2][PE_RE_MEMBER_POS_X] = 1000;
    run.works[2][PE_RE_MEMBER_POS_Y] = -1800;
    run.works[2][PE_RE_MEMBER_POS_Z] = 0;
    for (int i = 0; i < 25; i++) pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(run.scene[0].active && run.scene[0].routine && run.em_climbs[0]);
    CHECK(run.works[2][PE_RE_MEMBER_POS_Y] == -1800 && (run.works[2][PE_RE_MEMBER_TYPE] & 0xf) == 2);
    CHECK(run.em_lies[0][0] || run.em_lies[0][2]);

    /* 3. G2 (0x31) pod exit: plays routine clip 0 then clears bit 0x10. */
    memset(&run.works[2], 0, sizeof run.works[2]);
    run.scene[0] = (PeReSceneMotion){0};
    run.em_busy[0] = 0;
    run.works[2][0] = 1;
    run.works[2][PE_RE_MEMBER_ID] = 0x31;
    run.works[2][PE_RE_MEMBER_SCE_FREE0] = 0x11;
    pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(run.scene[0].active && run.scene[0].routine && run.scene[0].move == 0);
    for (int i = 0; i < 65; i++) pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(!(run.works[2][PE_RE_MEMBER_SCE_FREE0] & 0x10));

    /* 3b. G2 (0x31) shell exit (Em31_mv0a): plays 0x13 -> 0x14 -> 0x15 -> 0x16 -> sets bit 2 & em_ready,
     * then on bit 4 plays 0x0F and ends. */
    memset(&run.works[2], 0, sizeof run.works[2]);
    run.scene[0] = (PeReSceneMotion){0};
    run.em_routine[0] = (PeReEnemyRoutine){0};
    run.em_ready[0] = 0;
    run.works[2][0] = 1;
    run.works[2][PE_RE_MEMBER_ID] = 0x31;
    run.works[2][PE_RE_MEMBER_SCE_FREE0] = 1;
    for (int i = 0; i < 360 && !run.em_ready[0]; i++) pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(run.em_ready[0] && (run.works[2][PE_RE_MEMBER_SCE_FREE0] & 2));
    run.works[2][PE_RE_MEMBER_SCE_FREE0] |= 4;
    for (int i = 0; i < 120 && run.em_routine[0].routine != 0xFF; i++) pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(run.em_routine[0].routine == 0xFF);

    /* 3c. G1 (0x30) rail entrance (Type 2, Em30_mv0a): holds 0x14 until Sce_free0 bit 1, plays 0x14, sets em_ready. */
    memset(&run.works[2], 0, sizeof run.works[2]);
    run.scene[0] = (PeReSceneMotion){0};
    run.em_routine[0] = (PeReEnemyRoutine){0};
    run.em_ready[0] = 0;
    run.works[2][0] = 1;
    run.works[2][PE_RE_MEMBER_ID] = 0x30;
    run.works[2][PE_RE_MEMBER_TYPE] = 2;
    pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(run.em_routine[0].move == 0x14 && !run.em_ready[0]);
    run.works[2][PE_RE_MEMBER_SCE_FREE0] = 1;
    for (int i = 0; i < 120 && !run.em_ready[0]; i++) pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(run.em_ready[0] && run.em_routine[0].routine == 0xFF);

    /* 4. Neither Mizu_div_set (its count only limits the water cells parted: pe_re_objects.c) nor
     * Sce_scr_move (Swap_Cbuff draws it from a second picture: pe_re_scd_scroll) moves a screen line. */
    run.looks.scroll_set = 1;
    run.looks.scroll_y = 20;
    int ldx = 0, ldy = 0;
    CHECK(!pe_re_scd_screen_line(&run, 10, &ldx, &ldy) && pe_re_scd_scroll(logic, &run, NULL) == 20);
    run.looks.scroll_set = 0;
    run.looks.scroll_y = 0;
    run.looks.mizu_div = 16;
    int mizu_hit = 0;
    for (unsigned y = 0; y < 240; y++)
        if (pe_re_scd_screen_line(&run, y, &ldx, &ldy)) { mizu_hit = 1; break; }
    CHECK(!mizu_hit);

    /* 5. OP_ESPR_CONTROL (ESP.C Esp_ctrl): sets the routine of the sprites of that id and type on that
     * matrix and kills none. A position's matrix is the same for every work no. */
    /* drawn but not running (no 0x8000), so Esp_move runs none of these routines: only Esp_ctrl moves them */
    const PeReEspMat ctrl_mat[4] = {pe_re_esp_mat(3, 0), pe_re_esp_mat(3, 2), pe_re_esp_mat(0, 4), pe_re_esp_mat(0, 4)};
    memset(run.esp.slot, 0, sizeof run.esp.slot);
    for (int i = 0; i < 4; i++)
        run.esp.slot[i] = (PeReEspWork){.Be_flg = 0x2000, .Id = 7, .Type = (uint8_t)(i == 3 ? 2 : 1), .pMat = ctrl_mat[i]};
    pe_re_scd_exec(logic, &run, 2, 1);
    pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(run.esp.slot[0].Routine0 == 0x16 && !run.esp.slot[1].Routine0);
    pe_re_scd_exec(logic, &run, 2, 2);
    pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(run.esp.slot[0].Routine0 == 0x16 && run.esp.slot[1].Routine0 == 5 && !run.esp.slot[2].Routine0);
    pe_re_scd_exec(logic, &run, 2, 3);
    pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(run.esp.slot[2].Routine0 == 9 && !run.esp.slot[3].Routine0);
    pe_re_scd_exec(logic, &run, 2, 4);
    pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(run.esp.slot[1].Routine0 == 0x23 && run.esp.slot[1].Be_flg == 0x2000 && run.esp.slot[0].Routine0 == 0x16);
    run.esp.slot[1].Be_flg = 0xA000;                                 /* running: ESP_R.C Esp_23 ends it */
    pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(!run.esp.slot[1].Be_flg && run.esp.slot[0].Be_flg == 0x2000);

    free(logic);
}

static int entrance_clip_frames(void *ctx, unsigned slot, unsigned bank, unsigned move) {
    (void)ctx, (void)slot;
    if (bank == PE_RE_CLIP_SUB0 && move == 14) return 70;      /* Mr. X's entrance move */
    if (bank == PE_RE_CLIP_OWN && move == 6) return 90;        /* the alligator's: up, then the approach */
    if (bank == PE_RE_CLIP_OWN && move == 3) return 40;
    return 0;
}

/* Mr. X's (EM2A.C) and the alligator's (EM23.C) entrance routines, frame by frame. */
static void test_entrance_routines(void)
{
    const uint8_t rdt[] = {[8 + 17 * 4] = 100, [100] = 2, 0, 0x01, 0};
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    if (!builder) { CHECK(0); return; }
    CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    PeImpRoomLogic *logic = pe_imp_logic_finish(builder);
    if (!logic) { CHECK(0); return; }
    const PeReScdHost host = {.clip_frames = entrance_clip_frames};
    static PeReScdRun run;
    PeReFlags flags = {0};
    flags.work[PE_RE_WORK_STAGE] = 0, flags.work[PE_RE_WORK_ROOM] = 0x17;
    pe_re_scd_run(logic, &flags, &host, &run);

    /* Em2a_117 (Type 0): nothing until Sce_free0, then sub 0's move 14 from the ceiling */
    int16_t *w = run.works[2];
    w[0] = 1, w[PE_RE_MEMBER_ID] = 0x2a, w[PE_RE_MEMBER_TYPE] = 0x4100;
    pe_re_scd_tick(logic, &flags, &host, &run);
    CHECK(!run.scene[0].active && run.em_routine[0].routine == 1);
    w[PE_RE_MEMBER_SCE_FREE0] = 1;
    pe_re_scd_tick(logic, &flags, &host, &run);
    CHECK(w[PE_RE_MEMBER_POS_X] == -0x5D3B && w[PE_RE_MEMBER_POS_Y] == -0x2C88 && w[PE_RE_MEMBER_CDIR_Y] == 0x800);
    CHECK(run.camera_lock && !run.scene[0].active);
    for (int i = 0; i < 0x33; i++) pe_re_scd_tick(logic, &flags, &host, &run);   /* frames 0 to 0x32 */
    CHECK(run.scene[0].active && run.scene[0].direct && run.scene[0].routine && run.scene[0].bank == PE_RE_CLIP_SUB0);
    CHECK(run.scene[0].move == 14 && run.scene[0].elapsed == 0x32 && w[PE_RE_MEMBER_POS_Y] == -0x2C88 - 1000);
    for (int i = 0; i < 9; i++) pe_re_scd_tick(logic, &flags, &host, &run);    /* frame 0x32 held, rising */
    CHECK(run.scene[0].elapsed == 0x32 && w[PE_RE_MEMBER_POS_Y] == -0x2C88 - 10000 && w[PE_RE_MEMBER_SCE_FREE1] == 1);
    CHECK(w[PE_RE_MEMBER_TYPE] & 0x4000);
    pe_re_scd_tick(logic, &flags, &host, &run);                                 /* then down where he lands */
    CHECK(w[PE_RE_MEMBER_POS_X] == -0x6432 && w[PE_RE_MEMBER_POS_Z] == -0x1068 && w[PE_RE_MEMBER_CDIR_Y] == 0xC20);
    CHECK(!(w[PE_RE_MEMBER_TYPE] & 0x4000) && run.scene[0].active);
    int ticks = 0;
    while (run.scene[0].active && ticks++ < 100) pe_re_scd_tick(logic, &flags, &host, &run);
    CHECK(ticks == 70 - 0x33 && run.em_routine[0].routine == 0xFF);           /* the move's last frames, then fights */

    /* Em2a_602 (Type 2): fightable at once, dropping 1000 a frame on frame 0x33, then waits for Sce_free1 */
    memset(&run.works[2], 0, sizeof run.works[2]);
    run.scene[0] = (PeReSceneMotion){0}, run.em_routine[0] = (PeReEnemyRoutine){0};
    w[0] = 1, w[PE_RE_MEMBER_ID] = 0x2a, w[PE_RE_MEMBER_TYPE] = 0x4202;
    pe_re_scd_tick(logic, &flags, &host, &run);
    w[PE_RE_MEMBER_SCE_FREE0] = 1;
    pe_re_scd_tick(logic, &flags, &host, &run);
    CHECK(!(w[PE_RE_MEMBER_TYPE] & 0x4000) && w[PE_RE_MEMBER_POS_Y] == -3000 && run.scene[0].elapsed == 0x33);
    for (int i = 0; i < 3 + (70 - 0x34) + 5; i++) pe_re_scd_tick(logic, &flags, &host, &run);
    CHECK(!w[PE_RE_MEMBER_POS_Y] && run.em_routine[0].step == 4 && run.scene[0].active);
    w[PE_RE_MEMBER_SCE_FREE1] = 1;
    pe_re_scd_tick(logic, &flags, &host, &run);
    CHECK(!run.scene[0].active && run.em_routine[0].routine == 0xFF);

    /* placed to fight (no Type 0x4000): no routine */
    memset(&run.works[2], 0, sizeof run.works[2]);
    run.scene[0] = (PeReSceneMotion){0}, run.em_routine[0] = (PeReEnemyRoutine){0};
    w[0] = 1, w[PE_RE_MEMBER_ID] = 0x2a, w[PE_RE_MEMBER_SCE_FREE0] = 1;
    pe_re_scd_tick(logic, &flags, &host, &run);
    CHECK(!run.scene[0].active && run.em_routine[0].routine == 0xFF && !w[PE_RE_MEMBER_POS_X]);

    /* Em23_ent in 4-0A: move 6 cuts to camera 0 at frame 0x46 and camera 1 at its end, then move 3 */
    free(logic);
    const uint8_t rdt4[] = {[8 + 17 * 4] = 100, [100] = 2, 0, 0x01, 0};
    builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 3, 0x0a);
    if (!builder) { CHECK(0); return; }
    CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt4, sizeof rdt4));
    logic = pe_imp_logic_finish(builder);
    if (!logic) { CHECK(0); return; }
    memset(&flags, 0, sizeof flags);
    flags.work[PE_RE_WORK_STAGE] = 3, flags.work[PE_RE_WORK_ROOM] = 0x0a;
    pe_re_scd_run(logic, &flags, &host, &run);
    run.camera = 4;
    w[0] = 1, w[PE_RE_MEMBER_ID] = 0x23, w[PE_RE_MEMBER_CDIR_Y] = 0x100;
    pe_re_scd_tick(logic, &flags, &host, &run);
    CHECK(!run.scene[0].active && run.camera == 4);
    w[PE_RE_MEMBER_SCE_FREE0] = 1;
    pe_re_scd_tick(logic, &flags, &host, &run);
    CHECK(!run.scene[0].active && !run.camera_lock && run.em_routine[0].step == 1);
    for (int i = 0; i < 0x46; i++) pe_re_scd_tick(logic, &flags, &host, &run);
    CHECK(run.camera == 4 && run.camera_lock && pe_re_flag(&flags, PE_RE_FG_STATUS, PE_RE_STAT_CINESCO));
    CHECK(run.scene[0].move == 6 && run.scene[0].bank == PE_RE_CLIP_OWN && run.scene[0].elapsed == 0x45);
    pe_re_scd_tick(logic, &flags, &host, &run);
    CHECK(run.camera == 0 && run.scene[0].elapsed == 0x46);
    for (int i = 0; i < 90 - 0x47; i++) pe_re_scd_tick(logic, &flags, &host, &run);
    CHECK(run.camera == 1 && w[PE_RE_MEMBER_POS_Z] == -0x52DC);
    for (int i = 0; i < 39; i++) pe_re_scd_tick(logic, &flags, &host, &run);
    CHECK(run.scene[0].move == 3 && run.scene[0].elapsed == 38 && run.camera_lock);
    pe_re_scd_tick(logic, &flags, &host, &run);
    CHECK(!run.scene[0].active && !run.camera_lock && w[PE_RE_MEMBER_CDIR_Y] == 0x500);
    CHECK(!pe_re_flag(&flags, PE_RE_FG_STATUS, PE_RE_STAT_CINESCO));

    /* without the clip lengths it still plays through, on assumed ones */
    memset(&flags, 0, sizeof flags);
    flags.work[PE_RE_WORK_STAGE] = 3, flags.work[PE_RE_WORK_ROOM] = 0x0a;
    pe_re_scd_run(logic, &flags, NULL, &run);
    w[0] = 1, w[PE_RE_MEMBER_ID] = 0x23, w[PE_RE_MEMBER_SCE_FREE0] = 1;
    for (ticks = 0; ticks < 400 && run.em_routine[0].routine != 0xFF; ticks++) pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(run.em_routine[0].routine == 0xFF && run.camera == 1 && !run.camera_lock);
    free(logic);
}

/* Travel: room moves 1 to 4 last 8 frames (move 0, 16) and carry the body 100 a frame forward (z, model frame);
 * the alligator's own move 6 carries it 50 a frame; Mr. X's own moves don't move him. */
static int travel_clip_frames(void *ctx, unsigned slot, unsigned bank, unsigned move) {
    (void)ctx, (void)slot;
    if (bank == PE_RE_CLIP_ROOM && move <= 4) return move ? 8 : 16;
    if (bank == PE_RE_CLIP_SUB0) return move == 0xE ? 70 : 10;
    return entrance_clip_frames(ctx, slot, bank, move);
}
static int travel_clip_speed(void *ctx, unsigned slot, unsigned bank, unsigned move, unsigned frame, int16_t out[3]) {
    (void)ctx, (void)slot;
    const int step = bank == PE_RE_CLIP_ROOM && move <= 4 ? 100 : bank == PE_RE_CLIP_OWN && move == 6 ? 50 : 0;
    if (!step) return 0;
    out[0] = 0, out[1] = 0, out[2] = (int16_t)(step * (int)frame);
    return 1;
}

/* G's fourth form looks ahead through its change (Em34_kubi, NECK_FLG_LOCK_BODY_YAW): a clip that turns its neck
 * further than it may is held back, as the room draws it */
static int neck_clip_turn(void *ctx, unsigned slot, unsigned bank, unsigned move, unsigned frame, unsigned part, int16_t out[3]) {
    (void)ctx, (void)slot, (void)frame;
    if (bank != PE_RE_CLIP_OWN || part != 26) return 0;
    out[0] = out[2] = 0, out[1] = move == 0x0B ? 383 : 100;
    return 1;
}
/* Its neck at (0, 0), her own (part 8) 5000 off, at s_her_way from +x as RE2 measures it */
static int s_her_way;
static int neck_part_matrix(void *ctx, unsigned work, unsigned part, int16_t m[3][3], int32_t t[3]) {
    (void)ctx, (void)m;
    if (!(work == 2 && part == 26) && !(work == 0 && part == 8)) return 0;
    const double way = s_her_way * acos(-1.0) / 2048;
    t[0] = work ? 0 : (int32_t)lround(5000 * cos(way)), t[1] = 0, t[2] = work ? 0 : (int32_t)lround(-5000 * sin(way));
    return 1;
}
static void test_g4_neck_in_its_change(void)
{
    const uint8_t rdt[] = {[8 + 17 * 4] = 100, [100] = 2, 0, 0x01, 0};
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 5, 0x17);
    if (!builder) { CHECK(0); return; }
    CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    PeImpRoomLogic *logic = pe_imp_logic_finish(builder);
    if (!logic) { CHECK(0); return; }
    const PeReScdHost host = {.clip_frames = travel_clip_frames, .clip_speed = travel_clip_speed, .clip_turn = neck_clip_turn,
                              .part_matrix = neck_part_matrix};
    static PeReScdRun run;
    PeReFlags flags = {0};
    flags.work[PE_RE_WORK_STAGE] = 5, flags.work[PE_RE_WORK_ROOM] = 0x17;
    pe_re_scd_run(logic, &flags, &host, &run);
    int16_t *w = run.works[2];
    w[0] = 1, w[PE_RE_MEMBER_ID] = 0x34, w[PE_RE_MEMBER_TYPE] = 0;
    pe_re_scd_tick(logic, &flags, &host, &run);
    /* before it, it looks after her: 16 a frame from its clip's own 100, as far as 228 from its body, either way */
    CHECK(run.em_shape[0].on && run.em_shape[0].stiff && run.em_shape[0].nod.yaw == -16 + 1);
    w[PE_RE_MEMBER_CDIR_Y] = 1000, s_her_way = 1150;
    for (int i = 0; i < 40; i++) pe_re_scd_tick(logic, &flags, &host, &run);
    CHECK(run.em_shape[0].nod.yaw == 150 - 100);
    s_her_way = 1000 + 900;
    for (int i = 0; i < 40; i++) pe_re_scd_tick(logic, &flags, &host, &run);
    CHECK(run.em_shape[0].nod.yaw == 228 - 100);
    s_her_way = 1000 - 900;
    for (int i = 0; i < 40; i++) pe_re_scd_tick(logic, &flags, &host, &run);
    CHECK(run.em_shape[0].nod.yaw == -228 - 100 + 1);
    run.em_ready[0] = 1;
    CHECK(pe_re_scd_g4_change(&run, 0));
    int ahead = 0;
    for (int i = 0; i < 2000 && !run.em_ready[0]; i++) {
        w[PE_RE_MEMBER_SCE_FREE0] |= 0x10;
        pe_re_scd_tick(logic, &flags, &host, &run);
        if (run.scene[0].move == 0x0B && run.em_shape[0].nod.yaw == 228 - 383 + 1) ahead++;
    }
    CHECK(ahead > 100 && run.em_ready[0] && !run.em_shape[0].stiff && run.em_shape[0].nod.part == 26);
    CHECK(run.em_shape[0].nod.yaw == -16 + 1);             /* over, it is after her again that same frame */
    free(logic);
}

/* EM_SUB2.C Mot_play_sp and EM2A.C's 604 routines move the body by its moves' travel (Spd_get,
 * Add_speedXZ: the step turned by Cdir_y, none on the frame a Mot_play_sp move ends). */
static void test_travel_routines(void)
{
    const uint8_t rdt[] = {[8 + 17 * 4] = 100, [100] = 2, 0, 0x01, 0};
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 5, 4);
    if (!builder) { CHECK(0); return; }
    CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    PeImpRoomLogic *logic = pe_imp_logic_finish(builder);
    if (!logic) { CHECK(0); return; }
    const PeReScdHost host = {.clip_frames = travel_clip_frames, .clip_speed = travel_clip_speed};
    static PeReScdRun run;
    PeReFlags flags = {0};
    flags.work[PE_RE_WORK_STAGE] = 5, flags.work[PE_RE_WORK_ROOM] = 4;
    pe_re_scd_run(logic, &flags, &host, &run);
    int16_t *w = run.works[2];

    /* Em2a_604c (Type 5): his own moves in place, then the room's move 1 walks him on */
    w[0] = 1, w[PE_RE_MEMBER_ID] = 0x2a, w[PE_RE_MEMBER_TYPE] = 0x4005;
    pe_re_scd_tick(logic, &flags, &host, &run);
    w[PE_RE_MEMBER_SCE_FREE0] = 1;
    pe_re_scd_tick(logic, &flags, &host, &run);
    CHECK(run.scene[0].move == 1 && run.scene[0].bank == PE_RE_CLIP_SUB0 && run.em_routine[0].step == 2);
    w[PE_RE_MEMBER_SCE_FREE0] = 2;
    for (int i = 0; i < 20; i++) pe_re_scd_tick(logic, &flags, &host, &run);
    CHECK(run.em_routine[0].step == 4 && !w[PE_RE_MEMBER_POS_X] && !w[PE_RE_MEMBER_POS_Z]);
    w[PE_RE_MEMBER_SCE_FREE0] = 6;
    pe_re_scd_tick(logic, &flags, &host, &run);
    w[PE_RE_MEMBER_SCE_FREE0] = 3;
    pe_re_scd_tick(logic, &flags, &host, &run);
    CHECK(run.em_routine[0].step == 6 && !w[PE_RE_MEMBER_POS_Z]);
    for (int i = 0; i < 3; i++) pe_re_scd_tick(logic, &flags, &host, &run);   /* frames 0, 1, 2 */
    CHECK(run.scene[0].bank == PE_RE_CLIP_ROOM && run.scene[0].move == 1 && run.scene[0].elapsed == 2);
    CHECK(w[PE_RE_MEMBER_POS_Z] == 200 && !w[PE_RE_MEMBER_POS_X]);
    for (int i = 0; i < 5; i++) pe_re_scd_tick(logic, &flags, &host, &run);   /* to its end, the last frame moving too */
    CHECK(w[PE_RE_MEMBER_POS_Z] == 700 && run.em_routine[0].step == 7);
    w[PE_RE_MEMBER_SCE_FREE0] = 4;                                             /* turns about */
    pe_re_scd_tick(logic, &flags, &host, &run);
    CHECK(w[PE_RE_MEMBER_CDIR_Y] == 0x800 && w[PE_RE_MEMBER_POS_Z] == 700 && run.em_routine[0].step == 8);
    w[PE_RE_MEMBER_SCE_FREE0] = 5;                                             /* room move 4, back the way he came */
    for (int i = 0; i < 8; i++) pe_re_scd_tick(logic, &flags, &host, &run);
    CHECK(run.em_routine[0].step == 10 && w[PE_RE_MEMBER_POS_Z] == 700 - 600 && !w[PE_RE_MEMBER_POS_X]);
    pe_re_scd_tick(logic, &flags, &host, &run);                               /* a quarter turn; move 0 from frame 10 */
    CHECK(w[PE_RE_MEMBER_CDIR_Y] == 0xC00 && run.em_routine[0].step == 11 && run.scene[0].elapsed == 10);
    CHECK(w[PE_RE_MEMBER_POS_Z] == 100 && !w[PE_RE_MEMBER_POS_X]);              /* its travel read from frame 10 */
    pe_re_scd_tick(logic, &flags, &host, &run);
    CHECK(w[PE_RE_MEMBER_POS_X] == -100 && w[PE_RE_MEMBER_POS_Z] == 100);

    /* Em2a_604l (Type 4): drops 1000 a frame on frame 0x33 of move 14 until y -0x4650 */
    memset(&run.works[2], 0, sizeof run.works[2]);
    run.scene[0] = (PeReSceneMotion){0}, run.em_routine[0] = (PeReEnemyRoutine){0};
    w[0] = 1, w[PE_RE_MEMBER_ID] = 0x2a, w[PE_RE_MEMBER_TYPE] = 0x4004;
    pe_re_scd_tick(logic, &flags, &host, &run);
    CHECK(w[PE_RE_MEMBER_POS_Y] == -0x61A8 && run.em_routine[0].step == 1);
    w[PE_RE_MEMBER_SCE_FREE0] = 1;
    for (int i = 0; i < 6; i++) pe_re_scd_tick(logic, &flags, &host, &run);
    CHECK(w[PE_RE_MEMBER_POS_Y] == -0x4650 && run.em_routine[0].step == 3 && run.scene[0].elapsed == 0x33);
    free(logic);

    /* Em23_ent: move 6 carries the alligator along its facing until the move's last frame */
    const uint8_t rdt4[] = {[8 + 17 * 4] = 100, [100] = 2, 0, 0x01, 0};
    builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 3, 0x0a);
    if (!builder) { CHECK(0); return; }
    CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt4, sizeof rdt4));
    logic = pe_imp_logic_finish(builder);
    if (!logic) { CHECK(0); return; }
    memset(&flags, 0, sizeof flags);
    flags.work[PE_RE_WORK_STAGE] = 3, flags.work[PE_RE_WORK_ROOM] = 0x0a;
    pe_re_scd_run(logic, &flags, &host, &run);
    w[0] = 1, w[PE_RE_MEMBER_ID] = 0x23, w[PE_RE_MEMBER_CDIR_Y] = 0x100, w[PE_RE_MEMBER_SCE_FREE0] = 1;
    pe_re_scd_tick(logic, &flags, &host, &run);   /* latch the entrance command */
    for (int i = 0; i < 0x46; i++) pe_re_scd_tick(logic, &flags, &host, &run);   /* frames 0 to 0x45 */
    CHECK(w[PE_RE_MEMBER_POS_X] == 19 * 0x45 && w[PE_RE_MEMBER_POS_Z] == 46 * 0x45);   /* 50 turned by 0x100 */
    for (int i = 0; i < 90 - 0x46; i++) pe_re_scd_tick(logic, &flags, &host, &run);
    CHECK(w[PE_RE_MEMBER_POS_X] == 19 * 88 && w[PE_RE_MEMBER_POS_Z] == -0x52DC && run.em_routine[0].step == 2);
    free(logic);
}

/* Sce_em_set (SCE2.C) on a work's neck and route: the new work keeps no neck turn from the one it
 * replaces; a scene enemy (Type 0x4000) and the partner (Spl_Init) hold their heads with the body's yaw
 * locked, the partner at 0x60 a frame; the partner's Root_ck_cnt starts at her work number, 1. */
static void test_em_set_neck(void) {
    const uint8_t code[] = {
        0x41, 5, 2, 0, 0, 0, 0, 0, 0x22, 0x11,                                                      /* enemy 0's neck traces the partner */
        0x44, 0, 0, 0x10, 0, 0, 0, 0, 0, 0xff, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,                  /* enemy 0 set again */
        0x44, 0, 0, 0x10, 0, 0, 0, 0, 0, 0xff, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,                  /* enemy 0 set again */
        0x44, 0, 1, 0x10, 0, 0x40, 0, 0, 0, 0xff, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,               /* enemy 1, Type 0x4000 */
        0x44, 0, 0xff, 0x50, 0, 0, 0, 0, 0, 0xff, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0                /* the partner */
    };
    PeImpRoomLogic *room = script_room(code, sizeof code);
    CHECK(room);
    if (!room) return;
    PeReFlags flags = {0};
    static PeReScdRun run;
    memset(&run, 0, sizeof run);
    pe_re_scd_run(room, &flags, NULL, &run);
    CHECK(run.em_generation[0] == 2 && run.em_generation[1] == 1 && !run.em_generation[2]);
    const PeReLooks *lk = &run.looks;
    CHECK(!lk->neck[2].set && lk->neck[2].flags == 0);
    CHECK(lk->neck[3].set && lk->neck[3].flags == (2 | 0x10 | 0x80) && lk->neck[3].attr == 0);
    CHECK(lk->neck[1].set && lk->neck[1].flags == (2 | 0x10 | 0x80) && lk->neck[1].attr == 0x6060);
    CHECK(run.partner_route_cnt == 1 && !run.partner_way_set);
    free(room);
    printf("ok: a new work's neck and the partner's route count\n");
}

/* Sce_em_set (SCE2.C): Em_no + 2 is the work, so Em_no 0xFF is the partner's (work 1), with the
 * fields the game gives a new work; a zone on G.pEnemy[n] (Super 0xC0 | n) goes with work n itself. */
static void test_partner_em_set(void) {
    const uint8_t code[] = {
        0x44, 0, 0xff, 0x50, 0, 0, 1, 0, 0, 0xff, 0xd2, 0x04, 0, 0, 0x2e, 0xfb, 0, 0x04, 0, 0, 0, 0,   /* partner: x 1234, z -1234, floor 1 */
        0x44, 0, 0, 0x10, 0, 0, 0, 0, 0, 0xff, 0x10, 0, 0, 0, 0x20, 0, 0, 0, 0, 0, 0, 0                /* enemy 0: x 16, z 32 */
    };
    PeImpRoomLogic *room = script_room(code, sizeof code);
    CHECK(room);
    if (!room) return;
    PeReFlags flags = {0};
    static PeReScdRun run;
    memset(&run, 0, sizeof run);
    pe_re_scd_run(room, &flags, NULL, &run);
    const int16_t *p = run.works[1], *e = run.works[2];
    CHECK(p[0] == 1 && p[PE_RE_MEMBER_ID] == 0x50 && p[PE_RE_MEMBER_POS_X] == 1234 && p[PE_RE_MEMBER_POS_Z] == -1234);
    CHECK(p[PE_RE_MEMBER_NFLOOR] == 1 && p[PE_RE2_MEMBER_GROUND] == -1800 && p[PE_RE_MEMBER_CDIR_Y] == 0x400);
    CHECK(p[PE_RE2_MEMBER_AT_H] == 0x5FA && p[PE_RE2_MEMBER_SCA_OLD_X] == 1234 && p[PE_RE2_MEMBER_PARTS0_POS_Y] == 0x1000);
    CHECK(e[0] == 1 && e[PE_RE_MEMBER_ID] == 0x10 && e[PE_RE_MEMBER_POS_X] == 16 && e[PE_RE_MEMBER_POS_Z] == 32);
    PeImpZone z = {0}, placed;
    z.super = 0xC1;                                         /* on G.pEnemy[1]: the partner */
    for (int c = 0; c < 4; c++) z.x[c] = (int16_t)(c * 10), z.z[c] = 5;
    CHECK(!pe_re_zone_placed(&run, &z, &placed) && placed.x[2] == 1254 && placed.z[0] == -1229);
    z.super = 0xC2;                                         /* G.pEnemy[2]: enemy 0 */
    CHECK(!pe_re_zone_placed(&run, &z, &placed) && placed.x[1] == 26 && placed.z[3] == 37);
    z.super = 0xC3;                                         /* G.pEnemy[3]: no enemy 1 here */
    CHECK(pe_re_zone_placed(&run, &z, &placed));
    free(room);
    printf("ok: partner em_set and enemy-borne zones\n");
}


static void test_esp_poison_and_flash(void) {
    /* ESP poison projectile (Esp_20) hitting the player sets esp_poison_timer via esp_host();
     * Spark Shot flash (Esp_0e) drives run.fade[0] via esp_screen_flash(). */
    const uint8_t code[] = {0x01}; /* Evt_end */
    PeImpRoomLogic *room = script_room(code, sizeof code);
    CHECK(room != NULL);
    if (!room) return;
    PeReFlags flags = {0};
    static PeReScdRun run;
    memset(&run, 0, sizeof run);
    pe_re_scd_run(room, &flags, NULL, &run);
    run.works[0][0] = 1;
    run.works[0][PE_RE_MEMBER_POS_X] = 500;
    run.works[0][PE_RE_MEMBER_POS_Y] = 0;
    run.works[0][PE_RE_MEMBER_POS_Z] = 500;

    /* Place an active Esp_20 poison cloud right on the player */
    run.esp.slot[10] = (PeReEspWork){
        .Be_flg = 0xA003, .Routine0 = 0x20, .Type = 8, .Free0 = 0x23,
        .Pos_x = 500, .Pos_y = -200, .Pos_z = 500,
    };
    pe_re_scd_tick(room, &flags, NULL, &run);
    CHECK(pe_re_scd_take_esp_poison(&run) == 0x1518);
    CHECK(pe_re_scd_take_esp_poison(&run) == 0);
    CHECK(flags.work[PE_RE_WORK_POISON] == 0x1518);
    CHECK(!run.esp.slot[10].Be_flg);

    /* Place an active Esp_0e Spark Shot flash at Free0 = 1 (Fade_adjust 0x1800) */
    run.esp.slot[11] = (PeReEspWork){.Be_flg = 0xA003, .Routine0 = 0x0e, .Free0 = 1};
    pe_re_scd_tick(room, &flags, NULL, &run);
    CHECK(run.fade[0].on == 1 && run.fade[0].kido == 0x1800);
    free(room);
    printf("ok: esp poison and screen flash runtime hooks\n");
}

static void test_actor_vertical_lighting(void) {
    /* Plan #5: Aya takes RE2's per-camera lights (hue + top/bottom contrast) instead of PE's room lights. */
    PeReRoomLight lit = {0};
    lit.active = 1;
    lit.mag = 1;
    lit.ambient[0] = 16; lit.ambient[1] = 16; lit.ambient[2] = 32;
    /* Overhead warm point light directly above Aya (y grows downward, so -3000 is above -900) */
    lit.light[0].pos[0] = 0; lit.light[0].pos[1] = -3000; lit.light[0].pos[2] = 0;
    lit.light[0].rgb[0] = 200; lit.light[0].rgb[1] = 100; lit.light[0].rgb[2] = 40;
    lit.light[0].kido = 8000;
    uint8_t tint[3], shade = 0, pos_y = 0, neg_y = 0;
    pe_re_light_actor_vertical(&lit, 0.0, -900.0, 0.0, tint, &shade, &pos_y, &neg_y);
    /* Top (-Y) must be brighter than underside (+Y), and warm red tint > blue */
    CHECK(neg_y > pos_y && tint[0] > tint[2] && shade < 100);

    /* Inactive light restores neutral full brightness */
    lit.active = 0;
    pe_re_light_actor_vertical(&lit, 0.0, -900.0, 0.0, tint, &shade, &pos_y, &neg_y);
    CHECK(tint[0] == 255 && tint[1] == 255 && tint[2] == 255 && shade == 128);
    printf("ok: actor vertical per-camera lighting\n");
}

static int dummy_core_effect(void *ctx, unsigned id, unsigned type, PeImpRe2CoreEffect *out) {
    static const uint8_t k_anm[20] = {0, 0, 0, 0, 1, 10, 10, 10, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    (void)ctx, (void)type;
    if (id != 5) return -1;
    *out = (PeImpRe2CoreEffect){.sequence = {.frames = k_anm + 4, .frame_count = 1}};
    return 0;
}

static int s_hand_known;
static int hand_part(void *ctx, unsigned work, unsigned part, int16_t m[3][3], int32_t t[3]) {
    (void)ctx, (void)part;
    static const int16_t straight[3][3] = {{4096, 0, 0}, {0, 4096, 0}, {0, 0, 4096}};
    memcpy(m, straight, sizeof straight);
    t[0] = t[1] = t[2] = 0;
    return work == 2 && s_hand_known;
}

/* The burning hand of 6-03 (EM2C.C Em2c_esp_set): three flames that stay on its first three parts, lit once, as soon
 * as the parts have a place; no other enemy has them */
static void test_hand_burns(void) {
    static const struct { uint16_t mag; int16_t y, z; } k_want[3] = {{0x1600, 0, 0}, {0x1600, 200, 0}, {0x1200, 0, -100}};
    for (int pass = 0; pass < 2; pass++) {
        const uint8_t code[] = {0x44, 0, 0, pass ? 0x3e : 0x2c, 0, 0, 0, 0, 0, 0xff, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
        PeImpRoomLogic *room = script_room(code, sizeof code);
        CHECK(room);
        if (!room) return;
        PeReFlags flags = {0};
        static PeReScdRun run;
        memset(&run, 0, sizeof run);
        const PeReScdHost host = {.core_effect = dummy_core_effect, .part_matrix = hand_part};
        s_hand_known = 0;
        pe_re_scd_run(room, &flags, &host, &run);
        for (int tick = 0; tick < 8; tick++) {
            s_hand_known = tick > 2;
            pe_re_scd_tick(room, &flags, &host, &run);
            unsigned lit = 0;
            for (int i = 0; i < PE_RE_ESP_SLOTS; i++) {
                const PeReEspWork *e = &run.esp.slot[i];
                if (!(e->Be_flg & PE_RE_ESP_RUN)) continue;
                const int part = e->pMat.kind - 0xC0;
                CHECK(e->Id == 5 && part >= 0 && part < 3 && e->pMat.no == 0);
                if (part >= 0 && part < 3) {
                    CHECK(e->Mag == k_want[part].mag && e->Hot_x == 0);
                    CHECK(e->Hot_y == k_want[part].y && e->Hot_z == k_want[part].z);
                }
                lit++;
            }
            CHECK(lit == (!pass && s_hand_known ? 3u : 0u));
        }
        free(room);
    }
    printf("ok: the hand of 6-03 comes up burning\n");
}

/* An effect 0x1D of one step: Esp_20 (what a spit is as it flies) moving 300 a frame, gone (Esp_23) as it hits */
static int spit_effect(void *ctx, unsigned id, unsigned type, PeImpRe2CoreEffect *out) {
    static const uint8_t k_anm[4 + 16] = {0, 0, 0, 0, 0, 1, 200, 0, 0, 0, 0, 0, 0, 1, 200};
    static const uint8_t k_moves[] = {4, 0, 4, 0, 4, 0, 4, 0, 4, 0, 4, 0, 4, 0, 4, 0, 1, 0, 0, 0, 1, 0, 0, 0,
                                      0x20, 0, 0x23, 0, 0, 0x10, 0, 0x10, 0, 0, 0, 0, 0x2C, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    (void)ctx, (void)type;
    if (id != 0x1D) return -1;
    *out = (PeImpRe2CoreEffect){.sequence = {.frames = k_anm + 4, .frame_count = 2, .moves = k_moves, .move_size = sizeof k_moves}};
    return 0;
}
static int s_no_part;
static int spit_part(void *ctx, unsigned work, unsigned part, int16_t m[3][3], int32_t t[3]) {
    (void)ctx;
    CHECK(work == 2 && part == 11);
    static const int16_t quarter[3][3] = {{0, 0, 4096}, {0, 4096, 0}, {-4096, 0, 0}};
    memcpy(m, quarter, sizeof quarter);
    t[0] = 1000, t[1] = -500, t[2] = 200;
    return !s_no_part;
}

/* A spit leaves from where the part is and flies on its own; one that reaches her is a blow of the enemy that spat,
 * with what RE2 takes for it, and one that may start no fight goes through her */
static void test_spit_lands(void) {
    const uint8_t rdt[] = {[8 + 16 * 4] = 100, [8 + 17 * 4] = 104, [100] = 2, 0, 0x01, 0, [104] = 2, 0, 0x01, 0};
    PeImpLogicBuilder *b = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    if (!b) { CHECK(0); return; }
    CHECK(!pe_imp_logic_add(b, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    PeImpRoomLogic *logic = pe_imp_logic_finish(b);
    if (!logic) { CHECK(0); return; }
    static PeReSession s;
    const PeReScdHost host = {.core_effect = spit_effect, .part_matrix = spit_part};
    const PeReEnemyPlacement foe = {.slot = 0, .kind = 0x39};
    const PeReFieldSight sight = {.x = 4000, .dist = 3000, .same_floor = 1};
    const int ofs[3] = {0, 0, 100};
    /* a poison spit; a plain one; none may start a fight; a scene is on; the part isn't known */
    for (int pass = 0; pass < 5; pass++) {
        memset(&s, 0, sizeof s);
        PeReFlags flags = {0};
        pe_re_scd_run(logic, &flags, &host, &s.run);
        int16_t *her = s.run.works[0];
        her[0] = 1, her[PE_RE_MEMBER_POS_X] = 4000, her[PE_RE_MEMBER_POS_Z] = 200;
        s.strikes.on = pass != 2, s.strikes.life = 200, s.strikes.most = 200, s.strikes.may = 1;
        s_no_part = pass == 4;
        pe_re_scd_enemy_blood(&s.run, 0, 11, 0x1D000C00u, 0);           /* blood is nobody's */
        CHECK(!s.run.em_drip[0].spit);
        s.run.em_drip_count = 0;
        pe_re_scd_enemy_spit(&s.run, 0, 11, ofs, pass == 1 ? 0x1D000C00u : 0x1D080C00u, 0);
        int began = -1, landed = -1, out = 0;
        for (int i = 0; i < 30; i++) {
            pe_re2_field_spits(&s, &foe, &sight);
            if (s.strikes.struck && landed < 0) landed = i;
            s.run.camera_lock = pass == 3;
            pe_re_scd_tick(logic, &flags, &host, &s.run);
            for (int k = 0; k < PE_RE_ESP_SLOTS; k++)
                if (s.run.esp.slot[k].Be_flg && s.run.esp.slot[k].Id == 0x1D) {
                    if (began < 0) {
                        began = i;                                      /* 100 off it, turned with the part */
                        CHECK(s.run.esp.slot[k].Hot_x == 1100 && s.run.esp.slot[k].Hot_y == -500 && s.run.esp.slot[k].Hot_z == 200);
                    }
                    if (s.run.esp.slot[k].Pos_x > 5000) out = 1;
                }
        }
        if (pass == 4) { CHECK(began < 0); continue; }
        CHECK(!began && !flags.work[PE_RE_WORK_POISON]);
        if (pass > 1) { CHECK(landed < 0 && out); continue; }
        CHECK(landed > 6 && landed < 11 && !out && s.strikes.struck == 1);
        CHECK(s.strikes.blow[0].move == 0 && s.strikes.blow[0].damage == 20 && s.strikes.blow[0].poison == !pass);
    }
    free(logic);
    puts("ok: a spit that reaches her is a blow");
}

static void test_kirakira_and_room_fade(void) {
    /* SCE0.C Sce_fade_chk (Set Status_flg bit 12 = STAT_ROOM_FADE 1<<19) + Sce_kirakira_set
     * (Obj_model_set slot 0 with Be_flg=1, Free0=0xA0 -> size 1, ESP bit (1*8+7)<<16 | 0x5002800). */
    const uint8_t rdt[] = {
        [8 + 16 * 4] = 100,
        [8 + 17 * 4] = 140,
        [100] = 2, 0,
        /* Set(PE_RE_FG_STATUS=1, bit=12, on=1): 0x22, 1, 12, 1 */
        0x22, 1, 12, 1,
        /* Work_set(OBJ=4, no=0): 0x2E, 4, 0 */
        0x2E, 4, 0,
        /* Member_set(BE_FLG=0, 1): 0x34, 0, 1, 0 */
        0x34, 0, 1, 0,
        /* Member_set(SCE_FREE0, 0xA0): 0x34, PE_RE_MEMBER_SCE_FREE0, 0xA0, 0 */
        0x34, (uint8_t)PE_RE_MEMBER_SCE_FREE0, 0xA0, 0,
        /* Member_set(POS_X, 500): 0x34, PE_RE_MEMBER_POS_X, 0xF4, 0x01 */
        0x34, (uint8_t)PE_RE_MEMBER_POS_X, 0xF4, 0x01,
        0x01, 0,
        [140] = 2, 0, 0x01, 0,
    };
    PeImpLogicBuilder *b = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    if (!b) { CHECK(0); return; }
    CHECK(!pe_imp_logic_add(b, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    PeImpRoomLogic *logic = pe_imp_logic_finish(b);
    if (!logic) { CHECK(0); return; }
    static PeReScdRun run;
    PeReFlags flags = {0};
    const PeReScdHost host = {.core_effect = dummy_core_effect};
    pe_re_scd_run(logic, &flags, &host, &run);
    CHECK(run.fade[2].on == 1 && run.fade[2].blend == 1 && run.fade[2].mask == 2 &&
          run.fade[2].add == (int16_t)-0x8000 && run.fade[2].kido == 0x800);
    int glint = 0;
    for (int i = 0; i < PE_RE_ESP_SLOTS; i++)
        if (run.esp.slot[i].Be_flg && run.esp.slot[i].Id == 5 && run.esp.slot[i].Type == 15 &&
            run.esp.slot[i].Mag == 0x2800 && run.esp.slot[i].Hot_x == 500 &&
            run.esp.slot[i].Hot_y == -90) glint = 1;
    CHECK(glint);
    /* LINE_SCR.C Scr_effect / Scr_quake: STAT_QUAKE_LARGE (Status_flg bit 2 -> index 29) drives shake */
    pe_re_flag_set(&flags, PE_RE_FG_STATUS, 31 - 2, 1);
    int dx = 0, dy = 0, shook = 0;
    for (int i = 0; i < 4; i++) {
        pe_re_scd_tick(logic, &flags, &host, &run);
        if (pe_re_scd_shake(&run, &dx, &dy) && dy == 3) shook = 1; /* quake_tbl2[7] == 3 on step 3 */
    }
    CHECK(shook);
    free(logic);
    printf("ok: Sce_kirakira_set glint, Sce_fade_chk room fade, and Scr_quake\n");
}

int main(void) {
    test_g4_neck_in_its_change();
    test_re2_own_functions();
    test_run_to_yield();
    test_message_stop();
    test_room_se_waves();
    test_bgm_control_bytes();
    test_partner_held();
    test_partner_route();
    test_partner_in_battle();
    test_larva_nest();
    test_hand_burns();
    test_spit_lands();
    test_heal_and_poison_clear();
    test_cut_be_set();
    test_ex_data_groups();
    test_part_commands();
    test_start_poses();
    test_scripts_find_the_player();
    test_parts_any_work();
    test_enemy_routines();
    test_entrance_routines();
    test_travel_routines();
    test_em_set_neck();
    test_partner_em_set();
    test_esp_poison_and_flash();
    test_actor_vertical_lighting();
    test_kirakira_and_room_fade();
    if (s_fail) return 1;
    puts("re-session-scripts: ok");
    return 0;
}
