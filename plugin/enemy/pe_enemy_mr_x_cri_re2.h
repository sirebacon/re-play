#ifndef PE_ENEMY_MR_X_CRI_RE2_H
#define PE_ENEMY_MR_X_CRI_RE2_H
typedef struct {
    int move, frame;
} PeRe2MrXCri;
void pe_re2_mr_x_cri_step(PeRe2MrXCri *cri, int age, int ended);
#endif
