/* The enemy animation audit: every attack and named clip of an enemy pack, posed with the same loader and
 * skinning as a fight, against the standing player's contact band. It rebuilds packs in memory from an
 * import store (as the importer would) or reads an installed pack, and writes one tab-separated row per
 * clip. Read-only; it installs nothing. Flags are review candidates: a source's hit windows, projectiles,
 * grabs and boss scripts can differ for good reason from a standing melee contact. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pe_enemy_build.h"
#include "pe_enemy_pack.h"
#include "pe_imp.h"
#include "pe_imp_enemy.h"
#include "pe_imp_fit.h"
#include "pe_imp_guess.h"
#include "pe_imp_internal.h"
#include "pe_re_enemy_audit.h"
#include "pe_src_re2.h"

static FILE *s_audit_out;   /* where the rows go (NULL: stdout); a test reads them back */
#define AUDIT_OUT (s_audit_out ? s_audit_out : stdout)
static void fputc_audit(int c) { fputc(c, AUDIT_OUT); }
static void audit_text(const char *text) {
    for (; *text; ++text) fputc_audit(*text == '\t' || *text == '\r' || *text == '\n' ? ' ' : *text);
}

static void audit_header(void) {
    fputs("asset\tname\tclip\tmove\tframes\tfps\thit\tmarked\tmarks\tcontact\tfront\tbest_frame\tbest_contact\t"
         "top\tbottom\trange\tradius\tadvance\trole_overlap\tstatus\tdetail\n", AUDIT_OUT);
}

static void audit_status(const char *asset, const char *name, const char *status, const char *detail) {
    audit_text(asset); fputc_audit('\t'); audit_text(name);
    for (int i = 0; i < 18; ++i) fputc_audit('\t');
    audit_text(status); fputc_audit('\t'); audit_text(detail); fputc_audit('\n');
}

/* How far the clip has carried the body forward by the blow's frame (the pack's travel, version 3). */
static double attack_advance(const PeEnemyPack *pack, int attack) {
    const PeEnemyAttack *strike = &pack->attack[attack];
    if (strike->anim < 0 || strike->anim >= pack->anims) return 0;
    const PeEnemyAnim *anim = &pack->anim[strike->anim];
    if (!anim->travel || strike->hit < 0 || strike->hit >= anim->frames) return 0;
    const double yaw = pack->yaw * 2 * acos(-1.0) / 4096.0;
    const int16_t *travel = &anim->travel[3 * strike->hit];
    return -sin(yaw) * travel[0] + cos(yaw) * travel[2];
}

/* The pack's attack rows: each blow's reach on its frames, within the standing player's contact band. */
static void audit_attacks(const char *asset, const PeEnemyPack *pack, int16_t (*pose)[3]) {
    const double angle = pack->yaw * 2 * acos(-1.0) / 4096.0;
    const double fx = -sin(angle), fz = cos(angle);
    const PeImpEnemyMoveHints hints = pe_imp_enemy_move_hints(pack->source);
    for (int attack = 0; attack < pack->attacks; ++attack) {
        const PeEnemyAttack *strike = &pack->attack[attack];
        /* a blow the source lands by touch on any frame (PeImpEnemyMoveHints.touch) has no contact pose */
        int touch = 0;
        for (int k = 0; strike->move > 0 && k < PE_IMP_ENEMY_ATTACKS && hints.touch[k]; k++) touch |= hints.touch[k] == strike->move;
        const PeEnemyAnim *clip = &pack->anim[strike->anim];
        double best = -1, contact = -1, front = -1;
        int best_frame = -1, top = 0, bottom = 0, marks = 0, overlap = 0;
        for (int role = 0; role < PE_ANIM_ROLES; ++role) {
            if (pack->role[role] < 0) continue;
            const PeEnemyAnim *other = &pack->anim[pack->role[role]];
            if (other->frames == clip->frames && !memcmp(other->data, clip->data,
                (size_t)clip->frames * (3 + 3 * pack->bones) * sizeof *clip->data)) overlap |= 1 << role;
        }
        for (int frame = 0; frame < clip->frames; ++frame) {
            if (clip->event && (clip->event[frame] & PE_ENEMY_EVENT_HIT)) ++marks;
            if (pe_enemy_pose(pack, strike->anim, frame, pose)) continue;
            double reach = -1, extent = 0;
            int ymin = 32767, ymax = -32768;
            for (int v = 0; v < pack->vertices; ++v) {
                const double forward = fmax(0, pose[v][0] * fx + pose[v][2] * fz);
                const int y = pose[v][1];                     /* from the floor */
                if (forward > extent) extent = forward;
                if (y >= -PE1_PERSON && y <= 0 && forward > reach) reach = forward;
                if (y < ymin) ymin = y;
                if (y > ymax) ymax = y;
            }
            if (reach > best) best = reach, best_frame = frame;
            if (frame == strike->hit) contact = reach, front = extent, top = ymin, bottom = ymax;
        }
        audit_text(asset); fputc_audit('\t'); audit_text(pack->name); fputc_audit('\t'); audit_text(clip->name);
        fprintf(AUDIT_OUT, "\t%d\t%d\t%d\t%d\t%d\t%d\t%.0f\t%.0f\t%d\t%.0f\t%d\t%d\t%d\t%d\t%.0f\t%d\t%s\t%s\n",
               strike->move, clip->frames, pack->fps, strike->hit,
               !!(clip->event && (clip->event[strike->hit] & PE_ENEMY_EVENT_HIT)), marks,
               contact, front, best_frame, best, top, bottom, strike->range, pack->radius,
               attack_advance(pack, attack), overlap, touch ? "body_touch" : "attack",
               touch ? "The source lands it when the body touches the player, on any frame" : "");
    }
}

/* Every row for `pack`: its attacks, the named clips its source plays, and clips a host adds by name. */
void pe_re_enemy_audit_pack(const char *asset, const PeEnemyPack *pack) {
    int16_t (*pose)[3] = malloc((size_t)pack->vertices * sizeof *pose);
    if (!pose) { audit_status(asset, pack->name, "error", "Unable to allocate posed vertices"); return; }
    if (!pack->attacks) audit_status(asset, pack->name, "no_attacks", "No pack attack clips; check source rules or profile");
    const double angle = pack->yaw * 2 * acos(-1.0) / 4096.0;
    const double fx = -sin(angle), fz = cos(angle);
    const PeImpEnemyMoveHints hints = pe_imp_enemy_move_hints(pack->source);
    audit_attacks(asset, pack, pose);
    /* Each named clip the source's own code plays (PeImpEnemyMoveHints.named) gets a row saying what it
     * is for. A blow's frames (source frames, the pack's own here) must lie in its clip; the pose's best
     * reach on them is reported, though the source may test the body's distance (a leap) and not a pose. */
    for (int i = 0; i < PE_IMP_ENEMY_NAMED && hints.named[i].name; i++) {
        const char *name = hints.named[i].name;
        const int anim = pe_enemy_pack_anim(pack, name), use = hints.named[i].use;
        if (anim < 0) { audit_status(asset, pack->name, "named_missing", name); continue; }
        const PeEnemyAnim *clip = &pack->anim[anim];
        static const char *const kinds[] = {"named_unsaid", "named_travel", "named_blow", "named_after_kill", "named_death"};
        const char *status = use >= 0 && use < (int)(sizeof kinds / sizeof *kinds) ? kinds[use] : "named_unsaid";
        int lo = 0, hi = clip->frames - 1, outside = 0;
        char detail[160] = "";
        if (use == PE_IMP_CLIP_BLOW && hints.named[i].to >= hints.named[i].from) {
            lo = (int)floor(hints.named[i].from * pack->fps / 30.0);
            hi = (int)floor(hints.named[i].to * pack->fps / 30.0);
            outside = lo >= clip->frames;
            if (hi >= clip->frames) hi = clip->frames - 1;
            snprintf(detail, sizeof detail, "Source lands it on its frames %d to %d", hints.named[i].from, hints.named[i].to);
        } else if (use == PE_IMP_CLIP_BLOW) {
            snprintf(detail, sizeof detail, "Source lands it on any frame, by its own test");
        }
        double best = -1, contact = -1, front = -1;
        int best_frame = -1, hit = -1, top = 0, bottom = 0, marks = 0;
        for (int frame = 0; frame < clip->frames; ++frame) {
            if (clip->event && (clip->event[frame] & PE_ENEMY_EVENT_HIT)) ++marks;
            if (pe_enemy_pose(pack, anim, frame, pose)) continue;
            double reach = -1, extent = 0;
            int ymin = 32767, ymax = -32768;
            for (int v = 0; v < pack->vertices; ++v) {
                const double forward = fmax(0, pose[v][0] * fx + pose[v][2] * fz);
                const int y = pose[v][1];
                if (forward > extent) extent = forward;
                if (y >= -PE1_PERSON && y <= 0 && forward > reach) reach = forward;
                if (y < ymin) ymin = y;
                if (y > ymax) ymax = y;
            }
            if (reach > best) best = reach, best_frame = frame;
            if (use == PE_IMP_CLIP_BLOW && !outside && frame >= lo && frame <= hi && reach > contact)
                contact = reach, front = extent, hit = frame, top = ymin, bottom = ymax;
        }
        if (outside) status = "named_blow_outside";
        audit_text(asset); fputc_audit('\t'); audit_text(pack->name); fputc_audit('\t'); audit_text(name);
        fprintf(AUDIT_OUT, "\t%d\t%d\t%d\t%d\t0\t%d\t%.0f\t%.0f\t%d\t%.0f\t%d\t%d\t0\t%d\t0\t0\t%s\t%s\n",
               hints.named[i].move, clip->frames, pack->fps, hit, marks, contact, front, best_frame, best, top, bottom,
               pack->radius, status, detail);
    }
    /* clips a host adds or looks up by name that no source list covers: a summon is the room's own
     * move (pe_enemy_add_room_move); any other is shown for review */
    static const char *const special[] = {"leap", "leap_fall", "grab", "finish", "canister", "summon"};
    for (unsigned i = 0; i < sizeof special / sizeof *special; ++i) {
        const int anim = pe_enemy_pack_anim(pack, special[i]);
        if (anim < 0) continue;
        int listed = 0;
        for (int a = 0; a < pack->attacks; ++a) listed |= pack->attack[a].anim == anim;
        for (int k = 0; k < PE_IMP_ENEMY_NAMED && hints.named[k].name; k++) listed |= !strcmp(hints.named[k].name, special[i]);
        if (!listed) audit_status(asset, pack->name, strcmp(special[i], "summon") ? "runtime_clip" : "runtime_spawn", special[i]);
    }
    free(pose);
}

void pe_re_enemy_audit_to(FILE *out) { s_audit_out = out; }

/* The readers, names and enemy kinds each game's packs are built from: one row per game. */
static int re2_enemies(void) {
    return pe_imp_add_reader(&g_re2_emd_ps1) || pe_imp_set_naming("re2", g_re2_naming) || pe_re2_enemies_register();
}
static const struct { const char *game; int (*enemies)(void); } k_games[] = {{"re2", re2_enemies}};

static int audit_register(const char *game) {
    pe_imp_registry_reset();
    if (pe_imp_add_game(game, game, "Resident Evil") || pe_imp_set_enemy_frame(game, PE_RE_ENEMY_YAW, PE_RE_PERSON)) return -1;
    for (size_t i = 0; i < sizeof k_games / sizeof *k_games; i++)
        if (!strcmp(k_games[i].game, game)) return k_games[i].enemies();
    return -1;
}

/* Builds the asset's pack as the importer would, from the store: 0, or -1 with `why`. */
static int audit_build(const char *store, const char *id, const char *name, const char *game, PeEnemyPack *pack,
                       char *why, size_t n) {
    char moves[PE_IMP_ID_MAX];
    PeImpModel model = {0}; PeImpAnimation anim = {0};
    PeImpEnemyGuess guess;
    PeEnemyBuildInfo info;
    int rc = -1;
    const PeImpEnemyProfile *profile = pe_imp_enemy_for(id);
    if (profile) snprintf(moves, sizeof moves, "%s:%s", game, profile->moves);
    else if (pe_imp_enemy_moves_id(id, moves, sizeof moves)) { snprintf(why, n, "Enemy animation ID is too long"); return -1; }
    if (pe_imp_fit(store, id, PE_IMP_USE_ENEMY, &model, NULL, why, n) ||
        pe_imp_catalog_animation(store, moves, &anim, why, n)) goto done;
    if (!profile) {
        int yaw = 0, scale = 0;
        pe_imp_enemy_defaults(game, PE1_PERSON, &yaw, &scale);
        if (pe_imp_enemy_guess_body(&model, &anim, name, moves + strlen(game) + 1, yaw, scale,
                                     pe_imp_enemy_body(id), pe_imp_enemy_move_hints(id), &guess, why, n)) goto done;
        pe_imp_enemy_known_strength(id, &guess.p);
        profile = &guess.p;
    }
    rc = pe_enemy_build(&model, &anim, profile, NULL, 0, id, pack, &info, why, n) ? -1 : 0;
done:
    pe_imp_animation_free(&anim); pe_imp_model_free(&model);
    return rc;
}

static void audit_source(const char *store, const PeImpAsset *asset, const char *game) {
    const char *id = asset->id;
    char why[200] = "";
    if (!pe_imp_enemy_model_allowed(id) || pe_imp_enemy_body(id) == PE_IMP_ENEMY_SCENE) {
        audit_status(id, asset->name, "scene", "Excluded from ordinary combat by source registry"); return;
    }
    PeEnemyPack pack;
    if (audit_build(store, id, asset->name, game, &pack, why, sizeof why)) { audit_status(id, asset->name, "error", why); return; }
    pe_re_enemy_audit_pack(id, &pack);
    pe_enemy_pack_free(&pack);
}

/* Which of the source's own banks a move of the profile's list is in, and its number there: "<id>/moves" is
 * "own", "sub0" and "sub1" end to end (a reader that numbers a bank apart names it in its hints). */
static int source_move(const char *store, const char *id, const char *moves, int move, const char **bank) {
    static const char *const k_bank[] = {"own", "sub0", "sub1"};
    const char *last = strrchr(moves, '/');
    for (size_t b = 0; last && b < sizeof k_bank / sizeof *k_bank; b++) {
        if (!strcmp(last + 1, k_bank[b])) { *bank = k_bank[b]; return move; }
    }
    for (size_t b = 0; b < sizeof k_bank / sizeof *k_bank; b++) {
        char set[PE_IMP_ID_MAX], why[200];
        PeImpAnimation a = {0};
        if (snprintf(set, sizeof set, "%s/%s", id, k_bank[b]) >= (int)sizeof set) return -1;
        if (pe_imp_catalog_animation(store, set, &a, why, sizeof why)) continue;
        const int count = (int)a.moves;
        pe_imp_animation_free(&a);
        if (move < count) { *bank = k_bank[b]; return move; }
        move -= count;
    }
    return -1;
}

/* One row per role of the enemy's profile: the asset, the role, and the source's bank and move it plays. */
static void audit_moves(const char *store, const PeImpAsset *asset, const char *game) {
    char moves[PE_IMP_ID_MAX], why[200] = "";
    PeImpEnemyGuess guess;
    PeImpModel model = {0}; PeImpAnimation anim = {0};
    const char *id = asset->id;
    const PeImpEnemyProfile *profile = pe_imp_enemy_for(id);
    if (!pe_imp_enemy_model_allowed(id)) return;
    if (profile) snprintf(moves, sizeof moves, "%s:%s", game, profile->moves);
    else if (pe_imp_enemy_moves_id(id, moves, sizeof moves)) return;
    if (!profile && !pe_imp_fit(store, id, PE_IMP_USE_ENEMY, &model, NULL, why, sizeof why) &&
        !pe_imp_catalog_animation(store, moves, &anim, why, sizeof why)) {
        int yaw = 0, scale = 0;
        pe_imp_enemy_defaults(game, PE1_PERSON, &yaw, &scale);
        if (!pe_imp_enemy_guess_body(&model, &anim, asset->name, moves + strlen(game) + 1, yaw, scale,
                                     pe_imp_enemy_body(id), pe_imp_enemy_move_hints(id), &guess, why, sizeof why))
            profile = &guess.p;
    }
    for (int i = 0; profile && i < PE_IMP_ENEMY_ANIMS && profile->anim[i].name; i++) {
        const char *bank = "?";
        const int move = source_move(store, id, moves, profile->anim[i].move, &bank);
        fprintf(AUDIT_OUT, "%s\t%s\t%s\t%d\n", id, profile->anim[i].name, bank, move);
    }
    if (!profile) fprintf(stderr, "%s: %s\n", id, why);
    pe_imp_animation_free(&anim); pe_imp_model_free(&model);
}

/* Installed profiles may predate a source-specific bank correction. Check
 * the profile against the registry, which owns the native move numbering. */
static void audit_installed_bank(const char *folder, const PeEnemyPack *pack, const char *game) {
    if (!game[0] || audit_register(game)) return;
    const PeImpEnemyMoveHints hints = pe_imp_enemy_move_hints(pack->source);
    if (!hints.bank) return;
    char expected[PE_IMP_ID_MAX], path[1200], why[200] = "", detail[400];
    if (pe_imp_enemy_moves_id(pack->source, expected, sizeof expected)) return;
    const int written = snprintf(path, sizeof path, "%s/profile.json", folder);
    PeImpEnemyGuess profile;
    if (written < 0 || (size_t)written >= sizeof path || pe_imp_enemy_profile_load(path, &profile, why, sizeof why)) {
        snprintf(detail, sizeof detail, "Expected combat bank %s; installed profile unavailable", expected);
        audit_status(pack->source, pack->name, "bank_unverified", detail);
        return;
    }
    if (strcmp(profile.p.moves, expected + 4)) {
        snprintf(detail, sizeof detail, "Profile uses %s; source combat bank is %s", profile.p.moves, expected);
        audit_status(pack->source, pack->name, "wrong_bank", detail);
    }
}

int pe_re_enemy_audit_main(int argc, char **argv) {
    const int installed = argc == 3 && !strcmp(argv[1], "--audit-pack"), catalog = argc == 4 && !strcmp(argv[1], "--audit-catalog"),
              only_moves = argc == 4 && !strcmp(argv[1], "--audit-moves");
    if (!installed && !catalog && !only_moves) {
        fprintf(stderr, "usage: %s --audit-pack DIRECTORY | --audit-catalog STORE GAME | --audit-moves STORE GAME\n", argc ? argv[0] : "pe-re-enemy-audit");
        return 2;
    }
    if (!only_moves) audit_header();
    if (installed) {
        PeEnemyPack pack; char why[200] = "";
        if (pe_enemy_pack_load(&pack, argv[2], why, sizeof why)) {
            audit_status(argv[2], "", "error", why); return 0;
        }
        const char *colon = strchr(pack.source, ':');   /* its game's hints, as the battle reads them */
        char game[16] = "";
        if (colon) {
            if ((size_t)(colon - pack.source) < sizeof game) {
                memcpy(game, pack.source, (size_t)(colon - pack.source));
                game[colon - pack.source] = 0;
                audit_register(game);
            }
        }
        pe_re_enemy_audit_pack(pack.source[0] ? pack.source : argv[2], &pack);
        audit_installed_bank(argv[2], &pack, game);
        pe_enemy_pack_free(&pack); return 0;
    }
    {
        if (audit_register(argv[3])) { fprintf(stderr, "Cannot register source %s\n", argv[3]); return 1; }
        PeImpAsset *assets = NULL;
        const int count = pe_imp_catalog_assets(argv[2], argv[3], &assets);
        if (count < 0) { fprintf(stderr, "Cannot read %s catalog\n", argv[3]); return 1; }
        for (int i = 0; i < count; ++i)
            if (!strcmp(assets[i].type, pe_imp_type_name(PE_IMP_MODEL)) && strstr(assets[i].id, ":enemy/"))
                (only_moves ? audit_moves : audit_source)(argv[2], &assets[i], argv[3]);
        free(assets); return 0;
    }
}
