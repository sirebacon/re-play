#ifndef PE_ENEMY_MR_X_CRI_RE2_H
#define PE_ENEMY_MR_X_CRI_RE2_H
typedef struct {
    int move, frame;
} PeRe2MrXCri;
void pe_re2_mr_x_cri_step(PeRe2MrXCri *cri, int age, int ended);
/* Position in room units, with the player's height measured down from the floor. */
void pe_re2_mr_x_cri_position(int move, int facing, int player, const int origin[3], int at[3], int *height);
#endif
