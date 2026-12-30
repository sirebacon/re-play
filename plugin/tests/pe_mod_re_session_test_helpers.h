/* Shared includes and tiny synthetic-room helpers for the RE-Play session test suites. */
#pragma once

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
#include "pe_re_quick_turn.h"
#include "pe_re_steer.h"
#include "pe_re_solid.h"
#include "pe_re_clips.h"
#include "pe_re_reaction.h"
#include "pe_re_feedback.h"
#include "pe_re_game_pack.h"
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

static inline void rect(int16_t x[4], int16_t z[4], int x0, int z0, int x1, int z1) {
    x[0] = (int16_t)x0, z[0] = (int16_t)z0, x[1] = (int16_t)x1, z[1] = (int16_t)z0;
    x[2] = (int16_t)x1, z[2] = (int16_t)z1, x[3] = (int16_t)x0, z[3] = (int16_t)z1;
}

static inline PeImpRoomLogic *script_room_text(const uint8_t *code, size_t n, const char *text,
                                               uint32_t texts, size_t tn) {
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
    if (text && pe_imp_logic_add(builder, PE_IMP_LOGIC_TEXT, texts, text, (uint32_t)tn)) return NULL;
    return pe_imp_logic_finish(builder);
}

static inline PeImpRoomLogic *script_room(const uint8_t *code, size_t n) {
    return script_room_text(code, n, NULL, 0, 0);
}

static inline void put_if(uint8_t *rdt, int *at, const uint8_t *cond, int n, uint8_t bit) {
    const uint8_t head[] = { 0x06, 0, (uint8_t)(n + 6), 0 }, tail[] = { 0x22, 4, bit, 1, 0x08, 0 };
    memcpy(rdt + *at, head, 4), *at += 4;
    memcpy(rdt + *at, cond, (size_t)n), *at += n;
    memcpy(rdt + *at, tail, 6), *at += 6;
}
