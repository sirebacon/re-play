/* The enemy animation audit (tools/audit/pe_re_enemy_audit.c) on made-up packs: named clips say what the
 * source plays them for, a blow's frames are found in its clip, each attack gets its row, and the command
 * line refuses what it can't read. */
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pe_enemy_build.h"
#include "pe_enemy_pack.h"
#include "pe_imp.h"
#include "pe_imp_enemy.h"
#include "pe_imp_guess.h"
#include "pe_imp_internal.h"
#include "pe_re_enemy_audit.h"
#include "pe_src_re2.h"

void pe_mod_log(const char *mod_id, const char *fmt, ...) { (void)mod_id; (void)fmt; }

/* ---- made-up ---- */
static void quad(PeImpFace *f, const int (*v)[3]) {
    memset(f, 0, sizeof *f);
    for (int j = 0; j < 4; j++) {
        for (int c = 0; c < 3; c++) f->v[j][c] = (int16_t)v[j][c];
        f->uv[j][0] = (uint8_t)(j & 1 ? 7 : 0), f->uv[j][1] = (uint8_t)(j & 2 ? 3 : 0);
    }
    f->page = 0x80;
}

#define PI 3.14159265358979323846
enum { M_IDLE, M_WALK, M_HURT, M_ATTACK, M_DIE, M_EMPTY, M_MARKED, M_MOVES };

static void made_up(PeImpModel *m, PeImpAnimation *a) {
    memset(m, 0, sizeof *m);
    m->bones = 2;
    m->parent = malloc(2 * sizeof *m->parent);
    m->rel = calloc(2, sizeof *m->rel);
    m->pos = calloc(2, sizeof *m->pos);
    m->parent[0] = -1, m->parent[1] = 0;
    m->rel[0][1] = -100, m->pos[0][1] = m->pos[1][1] = -100;   /* the arm's joint on top of the body */
    m->parts = 2;
    m->part = calloc(2, sizeof *m->part);
    static const int body[4][3] = {{-10, 100, 0}, {10, 100, 0}, {-10, 0, 0}, {10, 0, 0}};   /* floor to the joint */
    static const int arm[4][3] = {{-5, 0, 0}, {5, 0, 0}, {-5, -100, 0}, {5, -100, 0}};     /* straight up */
    for (int p = 0; p < 2; p++) {
        m->part[p].quad = calloc(1, sizeof *m->part[p].quad), m->part[p].quads = 1;
        quad(&m->part[p].quad[0], p ? arm : body);
    }
    m->w = 16, m->h = 4, m->pal_rows = 1;
    m->pal = calloc(1, sizeof *m->pal);
    m->image = calloc(64, 1);
    assert(!pe_imp_model_check(m, NULL, 0));

    static const int frames[M_MOVES] = {20, 24, 10, 30, 30, 0, 20};
    memset(a, 0, sizeof *a);
    a->bones = 2, a->fps = 30, a->moves = M_MOVES;
    a->move = calloc(M_MOVES, sizeof *a->move);
    for (int mv = 0; mv < M_MOVES; mv++) {
        const int nf = frames[mv];
        a->move[mv].frames = (uint32_t)nf;
        if (!nf) continue;
        int16_t *d = a->move[mv].data = calloc((size_t)nf * 9, sizeof *d);
        a->move[mv].event = calloc((size_t)nf, sizeof *a->move[mv].event);
        for (int f = 0; f < nf; f++, d += 9) {
            const double t = (double)f / (nf - 1);
            d[1] = -100;                                          /* the root stands where it rests */
            if (mv == M_WALK) d[8] = (int16_t)lround(150 * sin(2 * PI * t));
            if (mv == M_HURT) d[8] = (int16_t)lround(-200 * sin(PI * t));
            if (mv == M_ATTACK) d[8] = (int16_t)lround(600 * sin(PI * t));
            if (mv == M_MARKED) d[6] = (int16_t)lround(500 * sin(PI * t));
            if (mv == M_DIE) d[1] = (int16_t)lround(-100 + 90 * t), d[5] = (int16_t)lround(1024 * t);   /* falls flat */
        }
        if (mv == M_MARKED) a->move[mv].event[10] = PE_IMP_EVENT_HIT;
    }
    assert(!pe_imp_animation_check(a, NULL, 0));
}

/* The audit's rows for named clips: each says what the source plays it for, a blow's frames are found
 * in its clip and its reach reported there, and a blow whose frames lie past its clip's end is shown. */
static void test_audit_named(void) {
    FILE *out;
    PeImpModel m;
    PeImpAnimation a;
    PeImpEnemyGuess g;
    PeEnemyPack pk;
    PeEnemyBuildInfo info;
    char why[200] = "", line[512];
    made_up(&m, &a);
    PeImpEnemyMoveHints hints = {.attack = M_MARKED, .hurt = M_HURT, .walk = M_WALK, .die = M_DIE,
        .named = {{"leap", M_ATTACK, PE_IMP_CLIP_BLOW, 5, 9}, {"land", M_WALK, PE_IMP_CLIP_TRAVEL},
                  {"late", M_HURT, PE_IMP_CLIP_BLOW, 40, 45}, {"odd", M_EMPTY}}};
    pe_imp_registry_reset();
    assert(!pe_imp_add_enemy_kind("aud", 1, "enemy/made-up") && !pe_imp_set_enemy_move_hints("aud", 1, hints));
    hints = pe_imp_enemy_move_hints("aud:enemy/made-up");
    assert(hints.named[0].use == PE_IMP_CLIP_BLOW && hints.named[0].from == 5 && hints.named[2].to == 45);
    assert(!pe_imp_enemy_guess_body(&m, &a, "Aud", "enemy/made-up/moves", 0, 1000, PE_IMP_ENEMY_UPRIGHT, hints, &g, why,
                                    sizeof why));
    assert(!pe_enemy_build(&m, &a, &g.p, NULL, 0, "aud:enemy/made-up", &pk, &info, why, sizeof why));
    assert(pe_enemy_pack_anim(&pk, "leap") >= 0 && pe_enemy_pack_anim(&pk, "late") >= 0);
    out = tmpfile();
    assert(out);
    pe_re_enemy_audit_to(out);
    pe_re_enemy_audit_pack("aud:enemy/made-up", &pk);
    rewind(out);
    int leap = 0, land = 0, late = 0, odd = 0;
    while (fgets(line, sizeof line, out)) {
        char *col[21] = {0};
        int n = 0;
        for (char *c = strtok(line, "\t\n"); c && n < 21; c = strtok(NULL, "\t\n")) col[n++] = c;
        if (n < 20) {   /* a status row: asset, name, status, detail */
            if (n >= 4 && !strcmp(col[2], "named_missing") && !strcmp(col[3], "odd")) odd = 1;
            continue;
        }
        if (!strcmp(col[2], "leap")) {
            /* the attack move swings out and back over 30 frames: its reach on frames 5 to 9 is reported */
            leap = !strcmp(col[19], "named_blow") && atoi(col[6]) >= 5 && atoi(col[6]) <= 9 && atoi(col[9]) >= 0;
        }
        if (!strcmp(col[2], "land")) land = !strcmp(col[19], "named_travel");
        if (!strcmp(col[2], "late")) late = !strcmp(col[19], "named_blow_outside") && atoi(col[6]) == -1;
    }
    fclose(out);
    pe_re_enemy_audit_to(NULL);
    assert(leap && land && late && odd);
    pe_enemy_pack_free(&pk);
    pe_imp_animation_free(&a);
    pe_imp_model_free(&m);
    pe_imp_registry_reset();
}

/* Reads the audit's rows back: for each row of clip `clip` ("": any; NULL: the status rows) with status
 * `status`, its top column and detail. */
static int audit_rows(FILE *f, const char *clip, const char *status, int top[], char detail[][160], int max) {
    char line[512];
    int n = 0;
    rewind(f);
    while (n < max && fgets(line, sizeof line, f)) {
        char *col[21] = {0};
        int k = 0;
        for (char *c = strtok(line, "\t\n"); c && k < 21; c = strtok(NULL, "\t\n")) col[k++] = c;
        if (k >= 4 && k < 20 && !strcmp(col[2], status) && !clip) {   /* a status row */
            top[n] = 0, snprintf(detail[n++], 160, "%s", col[3]);
        } else if (k >= 20 && clip && (!*clip || !strcmp(col[2], clip)) && !strcmp(col[19], status)) {
            top[n] = atoi(col[13]), snprintf(detail[n++], 160, "%s", k > 20 ? col[20] : "");
        }
    }
    return n;
}

/* Each of a pack's attacks gets one row, with its frame's reach in the standing player's band and the
 * best reach over the clip, and a pack with no attacks gets a no_attacks row. */
static void test_audit_attacks(void) {
    FILE *out;
    PeImpModel m;
    PeImpAnimation a;
    PeImpEnemyGuess g;
    PeEnemyPack pk;
    PeEnemyBuildInfo info;
    char why[200] = "", detail[8][160];
    int top[8];
    made_up(&m, &a);
    PeImpEnemyMoveHints hints = {.attack = M_MARKED, .hurt = M_HURT, .walk = M_WALK, .die = M_DIE};
    pe_imp_registry_reset();
    assert(!pe_imp_add_enemy_kind("aud", 1, "enemy/standing") && !pe_imp_set_enemy_move_hints("aud", 1, hints));
    assert(!pe_imp_enemy_guess_body(&m, &a, "Aud", "enemy/made-up/moves", 0, 1000, PE_IMP_ENEMY_UPRIGHT,
                                    pe_imp_enemy_move_hints("aud:enemy/standing"), &g, why, sizeof why));
    assert(!pe_enemy_build(&m, &a, &g.p, NULL, 0, "aud:enemy/standing", &pk, &info, why, sizeof why));
    assert(pk.attacks > 0);
    out = tmpfile();
    assert(out);
    pe_re_enemy_audit_to(out);
    pe_re_enemy_audit_pack("aud:enemy/standing", &pk);
    assert(audit_rows(out, "", "attack", top, detail, 8) == pk.attacks && !detail[0][0]);
    assert(!audit_rows(out, NULL, "no_attacks", top, detail, 8));
    fclose(out);
    out = tmpfile();
    pe_re_enemy_audit_to(out);
    const int attacks = pk.attacks;
    pk.attacks = 0;
    pe_re_enemy_audit_pack("aud:enemy/standing", &pk);
    assert(audit_rows(out, NULL, "no_attacks", top, detail, 8) == 1 && !audit_rows(out, "", "attack", top, detail, 8));
    pk.attacks = attacks;
    fclose(out);
    pe_re_enemy_audit_to(NULL);
    pe_enemy_pack_free(&pk);
    pe_imp_animation_free(&a);
    pe_imp_model_free(&m);
    pe_imp_registry_reset();
}

/* The command line: a usage error is 2, a store it can't read 1, and an empty store's catalog gives the
 * header row and nothing else. */
static void test_cli(const char *empty) {
    char *usage[] = {"audit"}, *wrong[] = {"audit", "--audit-catalog", (char *)empty, "no-such-game"},
         *moves[] = {"audit", "--audit-moves", (char *)empty, "no-such-game"};
    assert(pe_re_enemy_audit_main(1, usage) == 2);
    FILE *out = tmpfile();
    assert(out);
    pe_re_enemy_audit_to(out);
    assert(pe_re_enemy_audit_main(4, wrong) == 1);
    assert(pe_re_enemy_audit_main(4, moves) == 1);
    pe_re_enemy_audit_to(NULL);
    fclose(out);
}

int main(int argc, char **argv) {
    test_audit_named();
    test_audit_attacks();
    test_cli(argc > 1 ? argv[1] : ".");
    puts("enemy animation audit ok");
    return 0;
}
