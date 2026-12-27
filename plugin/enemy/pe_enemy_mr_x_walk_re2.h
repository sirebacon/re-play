#ifndef PE_ENEMY_MR_X_WALK_RE2_H
#define PE_ENEMY_MR_X_WALK_RE2_H
typedef struct {
    int move, frame, contact;
} PeRe2MrXWalk;
int pe_re2_mr_x_walk_step(PeRe2MrXWalk *walk, int type, int distance);
int pe_re2_mr_x_escape(PeRe2MrXWalk *walk, int touching, int side, int facing, int centre);
#endif
