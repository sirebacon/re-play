/* RE2's area weapons (pe_re_area_re2.h). The numbers are read from the RE2 decompilation and, for the
 * muzzle and the flame and acid rounds' flight, from the disc (PL01W09.PLW; CORE00.ESP's effect 2, type 4). */
#include "pe_re_area_re2.h"

enum { PELLETS = 5 };

/* RE2's Eff_at_r: how much wider than its hit body's centre a foe is to a weapon's box */
static double width_of(int kind) {
    static const struct { unsigned char kind; short width; } k_width[] = {
        {0x20, 600}, {0x21, 300}, {0x22, 700}, {0x23, 1100}, {0x24, 700}, {0x25, 800}, {0x26, 20},
        {0x27, 300}, {0x28, 800}, {0x29, 800}, {0x2A, 800}, {0x2B, 800}, {0x2D, 800}, {0x2E, 800},
        {0x2F, 1200}, {0x30, 500}, {0x31, 800}, {0x33, 900}, {0x34, 800}, {0x36, 5700}, {0x37, 800},
        {0x3A, 900}, {0x3B, 200},
    };
    for (unsigned i = 0; i < sizeof k_width / sizeof *k_width; i++)
        if (k_width[i].kind == kind) return k_width[i].width;
    return 500;   /* zombies */
}

typedef struct { double back, front, side; } Box;   /* around a point, along the shot and across it */

/* Pos_em_at_ck: each foe not hit yet, in slot order, with its centre in the box widened by its own width
 * (ahead and to both sides). RE2 leaves the box widened once a foe is in it, for the foes after it and
 * the caller's next check. `one`: it stops at the first. */
static int box_hits(Box *box, double ahead, double side, PeReAreaFoe *foes, int count, int hit, int one) {
    int hits = 0;
    for (int i = 0; i < count; i++) {
        if (foes[i].hit) continue;
        const double w = width_of(foes[i].kind), a = foes[i].ahead - ahead, s = foes[i].side - side;
        if (a < -box->back || a > box->front + w || s < -box->side - w || s > box->side + w) continue;
        foes[i].hit = hit, hits++;
        box->front += w, box->side += w;
        if (one) break;
    }
    return hits;
}

/* The burst where a round stops: RE2 checks its box twice. Esp_2f (explosive) takes all in it at the
 * tables' middle damage; Esp_30 (flame) and Esp_31 (acid) one foe a check, flame at the direct damage. */
static void burst(int shot, double ahead, double side, PeReAreaFoe *foes, int count) {
    Box box = shot == PE_RE_SHOT_EXPLOSIVE ? (Box){2000, 2000, 2000} : (Box){1200, 1200, 1200};
    for (int check = 0; check < 2; check++)
        box_hits(&box, ahead, side, foes, count, shot == PE_RE_SHOT_FLAME ? PE_RE_AREA_DIRECT : PE_RE_AREA_BLAST,
                 shot != PE_RE_SHOT_EXPLOSIVE);
}

void pe_re_area_shot(int shot, PeReAreaFoe *foes, int count, int aimed, double (*random)(void)) {
    for (int i = 0; i < count; i++) foes[i].hit = PE_RE_AREA_MISS;
    if (aimed < 0 || aimed >= count) return;
    if (shot == PE_RE_SHOT_SPARK) {
        /* pl_mv05_w3_t2 finds the one foe it strikes, Esp_0e takes those all but touching its centre */
        Box box = {200, 200, 200};
        box_hits(&box, foes[aimed].ahead, foes[aimed].side, foes, count, PE_RE_AREA_DIRECT, 0);
        foes[aimed].hit = PE_RE_AREA_DIRECT;
        return;
    }
    /* A round's flight a frame: ahead, across, and up with its change (pl_w09_t2_move's five pellets for
     * a level shot; a flame or acid round is one). In RE2's order: the last one fired moves first. */
    static const struct { double ahead, side, up, fall; } k_pellets[PELLETS] = {
        {250, -50, -240, -40}, {250, 50, -240, -40}, {400, -100, -120, -20}, {400, 100, -120, -20}, {600, 0, 0, -10},
    };
    /* The muzzle in Claire's level firing pose (PL01W09.PLW's clip 10, its first frame, on PL01.PLD's
     * skeleton): the round starts 120, 1200, 0 from her hand (part 11). */
    enum { MUZZLE_AHEAD = 1211, MUZZLE_SIDE = -245, MUZZLE_UP = 1899 };
    struct { double ahead, side, up, rise; int life; } p[PELLETS];
    const int first = shot == PE_RE_SHOT_EXPLOSIVE ? 0 : PELLETS - 1;
    for (int i = first; i < PELLETS; i++) {
        p[i].ahead = MUZZLE_AHEAD, p[i].side = MUZZLE_SIDE, p[i].up = MUZZLE_UP, p[i].rise = k_pellets[i].up;
        const int more = random ? (int)(random() * 3) : 0;
        p[i].life = shot == PE_RE_SHOT_EXPLOSIVE ? 10 + (more > 2 ? 2 : more) : 15;   /* Esp_11 */
    }
    for (int left = PELLETS - first, frame = 0; left && frame < 1000; frame++) {
        for (int i = first; i < PELLETS; i++) {
            if (p[i].life < 0) continue;
            const double speed = shot == PE_RE_SHOT_EXPLOSIVE ? k_pellets[i].ahead : 640;
            /* The game has already landed this shot on the aimed foe, however far off it is: the straight
             * round flies on to it. */
            const int reaches = i == PELLETS - 1 && p[i].ahead < foes[aimed].ahead;
            if (p[i].life > 1 || !reaches) p[i].life--;
            /* Esp_0f: two checks, 1000 above and below */
            Box box = {1400, 0, 1000};
            int hits = box_hits(&box, p[i].ahead, p[i].side, foes, count, PE_RE_AREA_DIRECT, 0);
            hits += box_hits(&box, p[i].ahead, p[i].side, foes, count, PE_RE_AREA_DIRECT, 0);
            const int landed = p[i].up < 0 && !reaches;
            if (!hits && p[i].life > 0 && !landed) {
                p[i].ahead += speed, p[i].side += k_pellets[i].side, p[i].up += p[i].rise, p[i].rise += k_pellets[i].fall;
                continue;
            }
            if (!hits && p[i].life > 0)   /* into the floor: it bursts a step and a third back */
                p[i].ahead -= speed * 4 / 3, p[i].side -= k_pellets[i].side * 4 / 3;
            burst(shot, p[i].ahead, p[i].side, foes, count);
            p[i].life = -1, left--;
        }
    }
}

int pe_re_area_damage(int shot, int kind, int hit, int direct) {
    if (hit != PE_RE_AREA_BLAST || (shot != PE_RE_SHOT_EXPLOSIVE && shot != PE_RE_SHOT_ACID)) return direct;
    /* the *_damage_tbl rows 8 and 10, direct and middle, where they differ */
    static const struct { unsigned char first, last, shot, direct2, blast2; } k_blast[] = {   /* halves */
        {0x15, 0x17, PE_RE_SHOT_EXPLOSIVE, 40, 25},  {0x15, 0x17, PE_RE_SHOT_ACID, 100, 25},
        {0x10, 0x1F, PE_RE_SHOT_EXPLOSIVE, 100, 25}, {0x10, 0x1F, PE_RE_SHOT_ACID, 100, 25},
        {0x20, 0x20, PE_RE_SHOT_EXPLOSIVE, 150, 25}, {0x20, 0x20, PE_RE_SHOT_ACID, 150, 25},
        {0x22, 0x22, PE_RE_SHOT_ACID, 65, 30},       {0x25, 0x26, PE_RE_SHOT_ACID, 45, 30},
    };
    for (unsigned i = 0; i < sizeof k_blast / sizeof *k_blast; i++)
        if (kind >= k_blast[i].first && kind <= k_blast[i].last && shot == k_blast[i].shot)
            return (direct * k_blast[i].blast2 + k_blast[i].direct2 - 1) / k_blast[i].direct2;
    return direct;
}
