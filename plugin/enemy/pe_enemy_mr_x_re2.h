#ifndef PE_ENEMY_MR_X_RE2_H
#define PE_ENEMY_MR_X_RE2_H

typedef struct {
    unsigned remaining, selected;
    int move, frame, at_reserve;
} PeRe2MrX;

/* Life above the 20000 reserve. Zero means the hit reached the reserve exactly. */
int pe_re2_mr_x_hit(PeRe2MrX *x, int life, int front, unsigned choice, unsigned variant);
enum { PE_X_WAIT = 2, PE_X_FIRST = 3, PE_X_PLAY = 4, PE_X_DOWN = 5 };
int pe_enemy_mr_x_down(int step, int signal, int ended);
#endif
