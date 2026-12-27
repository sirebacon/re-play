#ifndef PE_ENEMY_PARTNER_RE2_H
#define PE_ENEMY_PARTNER_RE2_H
/* RE2's partner among enemies: whom she sees, when Ada shoots and what her shots do (SPL_AUTO.C, PL_WEP.C's
 * Weapon_at_ck), and which enemies go for her rather than the player (the EM files' Get_target_pl). Read for behaviour,
 * no RE2 code copied. Room units, y growing down, 4096 a turn, a step a frame. Plain data: no host, no game state. */

enum { PE_RE2_PARTNER_SEES = 3 };                /* Spl_enemy_ck keeps the three nearest */
/* Sca_ck_line's classes for what she sees, and for what stops her shot */
enum { PE_RE2_PARTNER_SIGHT_WALLS = 0x2080, PE_RE2_PARTNER_SHOT_WALLS = 0x80 };

typedef struct {
    int kind;
    double x, y, z;
    int out;        /* not there for her: gone, dead, or not to be touched yet (Type 0xC000) */
    int lies;       /* down, and passed over (Type 0x2000) */
    int floored;    /* one that lives on the floor (Type 1), down there now (Be_flg 0x4000000): she shoots low */
    int seen;       /* no PE_RE2_PARTNER_SIGHT_WALLS wall between her and it */
    int open;       /* no PE_RE2_PARTNER_SHOT_WALLS one */
    int players;    /* the player's own target */
    double width;   /* its body's half width (At_w) */
} PeRe2PartnerFoe;

typedef struct { double x, y, z; int dir; } PeRe2PartnerPlace;

enum { PE_RE2_AIM_NONE, PE_RE2_AIM_LOW, PE_RE2_AIM_STRAIGHT, PE_RE2_AIM_UP };
enum { PE_RE2_PARTNER_MOST_FOES = 32 };

typedef struct {
    int type;                                    /* how they stand about her and the player (Spl_em_pos_ck), 0 none near */
    int clock;                                   /* frames to the next look at that */
    int cool;                                    /* frames till she may shoot again */
    int near[PE_RE2_PARTNER_SEES];               /* the nearest she sees, or -1 */
    int dist[PE_RE2_PARTNER_SEES];
    /* Ada's shooting */
    int stage, at, blend, aim, target, hit;
    int safe[PE_RE2_PARTNER_MOST_FOES];          /* frames each can't be hit again for (Damage_cnt) */
} PeRe2Partner;

void pe_re2_partner_begin(PeRe2Partner *p);
/* A frame: whom she sees now, and every 16th how they stand. 1 when that has changed. */
int pe_re2_partner_look(PeRe2Partner *p, const PeRe2PartnerPlace *her, const PeRe2PartnerPlace *player,
                        const PeRe2PartnerFoe *foes, int count);
/* Whether the point she goes to is the one further behind the player, with them standing so (Aida_St_pos, Sherry_St_pos) */
int pe_re2_partner_hangs_back(int type, int sherry);
/* The enemies marked (L_spl's top bits): 1, 2 and 3 the nearest, 0 the others */
int pe_re2_partner_mark(const PeRe2Partner *p, int foe);

/* Whether Ada would begin to shoot now: standing (`walks` 0) or walking; `worn`, she is hurt (D_life_u); `fires`, the
 * player's gun goes off; `to_player`, how far the player is. 1 and it is begun (pe_re2_partner_shoots). */
int pe_re2_partner_aims(PeRe2Partner *p, const PeRe2PartnerPlace *her, const PeRe2PartnerFoe *foes, int count, int walks, int worn,
                        int fires, int to_player);

typedef struct {
    int clip, frame, back;      /* of her moves (sub bank 0); `back`: counted from its end */
    int turn;                   /* added to her facing */
    int fires;                  /* the frame her gun goes off */
    int foe, damage, column;    /* whom it hit (-1), what it takes, and how far off it was: 0 near to 2 far */
    int over;                   /* she has put it away */
} PeRe2PartnerShot;
PeRe2PartnerShot pe_re2_partner_shoots(PeRe2Partner *p, const PeRe2PartnerPlace *her, const PeRe2PartnerFoe *foes, int count,
                                       int (*frames)(int clip, void *ctx), void *ctx);
/* Of the enemy damage tables, her gun's row: life taken near, middling and far, and how long the hit keeps it safe */
int pe_re2_partner_damage(int kind, int column);
int pe_re2_partner_safe(int kind);

/* What an enemy knows of both when it picks whom to go for */
typedef struct {
    int mark;                   /* pe_re2_partner_mark; 0 also when she isn't there */
    int her_dist, player_dist;
    int her_life;               /* of 200 */
} PeRe2PreyView;
/* 1 when an enemy of `kind` goes for the partner. Zombies, lickers, crows, Mr. X and G never do. */
int pe_re2_partner_prey(int kind, const PeRe2PreyView *v);
#endif
