/* pe_re_gesture_re2.c - RE-Play's own movements for RE2's people. RE2 has none of these: no clip of hers throws anything. */
#include "pe_re_game_re2.h"
#include "pe_re_gesture.h"

/* Sherry throws overhand, right-handed: her elbow goes back, her other hand points where it's going, and her shoulders turn
 * into it. The parts are RE2's for a person: 0 chest, 1 hips, 8 head, 9 to 11 the right arm, 12 to 14 the left. */
static const PeReGesturePose k_throw[] = {
    {3, {{0, {0, 159, -34}}, {8, {5, -135, 24}}, {9, {-388, 411, 164}}, {10, {0, 0, -1285}}, {11, {0, 0, 114}}, {12, {300, 214, -325}}, {13, {0, 0, -451}}, {14, {0, 0, -91}}}},
    {7, {{0, {0, 364, -91}}, {8, {33, -308, 72}}, {9, {1647, 760, 1333}}, {10, {0, 0, -766}}, {11, {0, 0, 228}}, {12, {585, 132, -657}}, {13, {0, 0, -476}}, {14, {0, 0, -91}}}},
    {11, {{0, {0, 432, -114}}, {8, {50, -364, 94}}, {9, {1405, 623, 1469}}, {10, {0, 0, -629}}, {11, {0, 0, 341}}, {12, {571, 83, -729}}, {13, {0, 0, -445}}, {14, {0, 0, -91}}}},
    {14, {{0, {0, 57, 68}}, {8, {-4, -48, -48}}, {9, {282, 460, -1578}}, {10, {0, 0, -782}}, {11, {0, 0, 398}}, {12, {534, 364, -473}}, {13, {0, 0, -466}}, {14, {0, 0, -91}}}},
    {16, {{0, {0, -228, 171}}, {8, {36, 190, -125}}, {9, {-870, 238, -804}}, {10, {0, 0, -175}}, {11, {0, 0, -114}}, {12, {246, 400, -80}}, {13, {0, 0, -416}}, {14, {0, 0, -91}}}},
    {20, {{0, {0, -341, 250}}, {8, {82, 279, -193}}, {9, {-1299, -442, -1272}}, {10, {0, 0, -201}}, {11, {0, 0, -284}}, {12, {91, 340, 232}}, {13, {0, 0, -346}}, {14, {0, 0, -91}}}},
};
/* What she throws is RE2's: a small orange canister, room 2-09's object 1 */
const PeReGesture k_re2_sherry_throw = {
    .frames = 30, .poses = sizeof k_throw / sizeof *k_throw, .turns = 8, .pose = k_throw, .stays = 1u << 1,
    .thing = "object/209-1", .hand = 11, .grip = {15, 150, 0}, .leaves = 16, .ahead = 230, .up = 25, .gravity = 14};
