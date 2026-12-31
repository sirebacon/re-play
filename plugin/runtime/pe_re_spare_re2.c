/* RE2's people's meshes past their 15 parts (pe_re_spare.h), by the numbers of SPL.C's Spl_in40 to Spl_in51 and
 * EM_SUB.C's Op_PartsSort05 and Op_PartsSort06. RE-Play's own table of them. */
#include "pe_re_spare_re2.h"

/* Op_PartsSort05: a ponytail's four parts, from the head down; Op_PartsSort06: the pendant */
static const PeReSwing k_tail[4] = {
    {{400, 400}, {100, 100}, {0x28, 0x18}, {2, 4}, {0, 0}},
    {{0x15E, 0x96}, {0, 0}, {0x30, 0x18}, {4, 6}, {0x96, 0}},
    {{300, 0x96}, {0, 0}, {0x30, 0x18}, {4, 6}, {0, 0}},
    {{0xFA, 100}, {0, 0}, {0x30, 0x18}, {4, 6}, {0, 0}}};
static const PeReSwing k_pendant = {{400, 0x32}, {100, 0}, {0x30, 0x30}, {4, 6}, {0, 0}};

#define HAND(type) .hand = 11, .hand_mesh = 15, .hand_type = (type)
#define ADA(id) {.kind = (id), HAND(0xC00), .parts = 1, .needs_flag = 1, .flag_group = 3, .flag = 0x50, \
                 .part = {{16, 0, {0x42, -0x28E, 0}, 0}}}                       /* Spl_in41; Scenario_flg 0x50 */
#define SHERRY(id) {.kind = (id), .parts = 1, .needs_flag = 1, .flag_group = 4, .flag = 0xFF, .runs = 0x78, \
                    .part = {{15, 0, {8, -0x1AD, 0}, &k_pendant}}}              /* Spl_in45; Common_flg 0xFF; Subpl_run */
/* Spl_in40, Spl_in44: Irons's part 16 and Ben's part 15 are their chests, the root's twins where it is (its parent and place,
 * not turned), drawn once the young G in them begins to come out (Spl_sp40_00, Spl_sp44_00), or as they are placed opened */
#define CHEST(id, mesh) {.kind = (id), .parts = 1, .needs_flag = PE_RE_SPARE_CARRIED, .part = {{(mesh), 0, {0, 0, 0}, 0, 1}}}
#define CLAIRE(id) {.kind = (id), .parts = 4, .part = { \
    {15, 8, {-0x28, -0x170, 0}, &k_tail[0]}, {16, 15, {-0x30, -0x20, 0}, &k_tail[1]}, \
    {17, 16, {-0x5B, 0x61, 0}, &k_tail[2]}, {18, 17, {-1, 0x7F, 0}, &k_tail[3]}}}   /* Spl_in51 */

const PeReSpares pe_re2_spares[PE_RE2_SPARES] = {
    {.kind = 0x40, HAND(0x800), .parts = 1, .needs_flag = PE_RE_SPARE_CARRIED, .part = {{16, 0, {0, 0, 0}, 0, 1}}}, ADA(0x41), {.kind = 0x42, HAND(0x800)}, ADA(0x43),
    CHEST(0x44, 15), SHERRY(0x45), CHEST(0x46, 15), {.kind = 0x47, HAND(0x800)}, {.kind = 0x49, HAND(0x800)},
    {.kind = 0x4A, .hand = 11, .hand_mesh = 0x17, .hand_type = 0x800},          /* Spl_in4a: Marvin */
    SHERRY(0x4F),
    CLAIRE(0x51), CLAIRE(0x53), CLAIRE(0x55), CLAIRE(0x57), CLAIRE(0x59), CLAIRE(0x5B)};
