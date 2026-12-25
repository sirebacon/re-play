/* Battle marks, Sparkshot electric bolts, and escape countdown clock overlays for the PE1 stage.
 * Split from pe_re_stage.c to isolate HUD/overlay drawing from room/model rendering. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_re_stage.h"
#include "pe_re_stage_internal.h"
#include "pe_re_card.h"
#include "pe_re_depth_pe1.h"
#include "pe_mod_host.h"
#include "pe1/render_prim.h"

#define PIC_W PE_STAGE_PIC_W
#define FIELD_H PE_STAGE_FIELD_H
#define PIC_TOP PE_STAGE_PIC_TOP
#define FIELD_UI_OT_LAST PE_RE_PE1_UI_LAST
#define BlackoutTile StageFlatTile
#define project_field_point pe_re_stage_project_point
#define link_field_triangle pe_re_stage_link_field_tri

static struct { int kind; double x, z; } s_marks[PE_RE_STAGE_MARKS];   /* draw_marks */
static RenderColorTrianglePacket s_mark_packets[2][PE_RE_STAGE_MARKS];
/* Electric bolts over the battle (the Sparkshot): host-unit ends, frames left, a jitter seed. */
enum { BOLTS = 4, BOLT_SEGMENTS = 10 };
static struct { double x0, z0, x1, z1; int left; unsigned seed; } s_bolts[BOLTS];
static RenderColorTrianglePacket s_bolt_packets[2][BOLTS][BOLT_SEGMENTS][4];
static unsigned s_bolt_frame;

void pe_re_stage_overlays_draw_marks(RenderNativeTag *ordering, int slot) {
    const double cx = PIC_W / 2.0, cy = FIELD_H / 2.0;
    const double cam_dist = pe_re_stage_camera_distance();
    /* Keep the off-screen target arrow above PE's bottom battle HUD (~32 px high). */
    const double hud_top = 10.0, hud_bottom = FIELD_H - 42.0;
    const double hud_cy = (hud_top + hud_bottom) * 0.5, hud_hy = (hud_bottom - hud_top) * 0.5;
    if (!cam_dist) return;
    for (int i = 0; i < PE_RE_STAGE_MARKS; i++) {
        if (!s_marks[i].kind) continue;
        const int danger = s_marks[i].kind == PE_RE_MARK_WINDUP;
        const int cue = danger || s_marks[i].kind == PE_RE_MARK_CUE;
        double x = 0, z = 0;
        if (pe_re_stage_battle_point(1, s_marks[i].x, s_marks[i].z, &x, &z)) continue;
        const double y = pe_re_stage_backdrop_room_y();
        if (!cue && pe_re_stage_in_view(x, y, z)) continue;
        /* Use head height for the arrow's bearing, above the battle HUD. */
        const double point[3] = {x, y - (cue ? 1800.0 : 3000.0), z};
        double view[3] = {0};
        pe_re_stage_camera_view_point(point, view);
        double dx = view[0], dy = view[1];
        if (view[2] > 1) dx = cam_dist * view[0] / view[2], dy = cam_dist * view[1] / view[2];
        const int on = view[2] > 1 && fabs(dx) < cx - 4 && fabs(dy) < cy - 4;
        double ex, ey, ux, uy;                          /* where, and which way the arrow points */
        if (cue && on) {
            ex = cx + dx, ey = fmin(hud_bottom, cy + dy - 8), ux = 0, uy = 1;
        } else {
            const double len = sqrt(dx * dx + dy * dy);
            if (len < 1e-6) continue;
            ux = dx / len, uy = dy / len;
            const double tx = fabs(ux) > 1e-6 ? (cx - 10) / fabs(ux) : 1e9;
            const double ty = fabs(uy) > 1e-6 ? hud_hy / fabs(uy) : 1e9;
            const double t = tx < ty ? tx : ty;
            ex = cx + ux * t, ey = hud_cy + uy * t;
        }
        /* A larger, longer point remains distinguishable without colour. */
        const double tip = danger ? 10 : 6, wing = danger ? 7 : 5;
        RenderColorTrianglePacket *p = &s_mark_packets[slot][i];
        *p = (RenderColorTrianglePacket){
            .color.bytes = {cue ? 255 : 250, danger ? 85 : cue ? 210 : 60, cue ? 40 : 60, 0x20},
            .x0 = (u16)lround(ex + ux * tip), .y0 = (u16)lround(ey + uy * tip),
            .x1 = (u16)lround(ex - ux * 4 - uy * wing), .y1 = (u16)lround(ey - uy * 4 + ux * wing),
            .x2 = (u16)lround(ex - ux * 4 + uy * wing), .y2 = (u16)lround(ey - uy * 4 - ux * wing),
        };
        link_field_triangle(&ordering[FIELD_UI_OT_LAST + 1], p);
    }
}

/* A jagged arc from Aya to a foe, chest high: a white core over a blue glow, its kinks re-rolled every
 * two frames and largest mid-way, as RE2's Sparkshot crackles. Drawn over the battle like the marks. */
void pe_re_stage_overlays_draw_bolts(RenderNativeTag *ordering, int slot) {
    const double room_y = pe_re_stage_backdrop_room_y();
    s_bolt_frame++;
    for (int b = 0; b < BOLTS; b++) {
        if (s_bolts[b].left <= 0) continue;
        s_bolts[b].left--;
        double end[2][3];
        const double hx[2] = {s_bolts[b].x0, s_bolts[b].x1}, hz[2] = {s_bolts[b].z0, s_bolts[b].z1};
        int ok = 1;
        for (int e = 0; e < 2 && ok; e++) {
            double rx = 0, rz = 0;
            ok = !pe_re_stage_battle_point(1, hx[e], hz[e], &rx, &rz) &&
                 project_field_point(rx, room_y - 1500.0, rz, end[e]);
        }
        if (!ok) continue;
        const double dx = end[1][0] - end[0][0], dy = end[1][1] - end[0][1];
        const double len = sqrt(dx * dx + dy * dy);
        if (len < 2) continue;
        const double px = -dy / len, py = dx / len;            /* across the bolt, on screen */
        unsigned rng = s_bolts[b].seed * 2654435761u + (s_bolt_frame / 2) * 40503u;
        double pts[BOLT_SEGMENTS + 1][2];
        for (int s = 0; s <= BOLT_SEGMENTS; s++) {
            const double t = (double)s / BOLT_SEGMENTS;
            rng = rng * 1664525u + 1013904223u;
            const double jitter = (s == 0 || s == BOLT_SEGMENTS) ? 0 : ((rng >> 8) % 1000 / 500.0 - 1.0) * 9.0 * sin(t * 3.14159265);
            pts[s][0] = end[0][0] + dx * t + px * jitter;
            pts[s][1] = end[0][1] + dy * t + py * jitter;
        }
        for (int s = 0; s < BOLT_SEGMENTS; s++) {
            for (int layer = 0; layer < 2; layer++) {             /* 0 the core, 1 the glow */
                const double w = layer ? 3.5 : 1.2;
                RenderColorTrianglePacket *q = s_bolt_packets[slot][b][s] + layer * 2;
                const double ax = pts[s][0], ay = pts[s][1], bx = pts[s + 1][0], by = pts[s + 1][1];
                for (int h = 0; h < 2; h++) {
                    q[h] = (RenderColorTrianglePacket){0};
                    q[h].color.bytes.r = layer ? 90 : 230;
                    q[h].color.bytes.g = layer ? 150 : 240;
                    q[h].color.bytes.b = 255;
                    q[h].color.bytes.code = layer ? 0x22 : 0x20;   /* the glow semi-transparent */
                }
                q[0].x0 = (u16)lround(ax + px * w), q[0].y0 = (u16)lround(ay + py * w);
                q[0].x1 = (u16)lround(ax - px * w), q[0].y1 = (u16)lround(ay - py * w);
                q[0].x2 = (u16)lround(bx + px * w), q[0].y2 = (u16)lround(by + py * w);
                q[1].x0 = (u16)lround(ax - px * w), q[1].y0 = (u16)lround(ay - py * w);
                q[1].x1 = (u16)lround(bx + px * w), q[1].y1 = (u16)lround(by + py * w);
                q[1].x2 = (u16)lround(bx - px * w), q[1].y2 = (u16)lround(by - py * w);
            }
            /* linked core first: the list draws from its head, so the glow lands under the core */
            for (int h = 0; h < 2; h++) link_field_triangle(&ordering[FIELD_UI_OT_LAST + 1], &s_bolt_packets[slot][b][s][h]);
            for (int h = 2; h < 4; h++) link_field_triangle(&ordering[FIELD_UI_OT_LAST + 1], &s_bolt_packets[slot][b][s][h]);
        }
    }
}

void pe_re_stage_battle_bolt(double x0, double z0, double x1, double z1, int frames) {
    static unsigned seed;
    if (!pe_re_stage_is_backdrop_on()) return;
    int at = 0;
    for (int b = 1; b < BOLTS; b++)
        if (s_bolts[b].left < s_bolts[at].left) at = b;          /* a free one, or the oldest */
    s_bolts[at].x0 = x0, s_bolts[at].z0 = z0, s_bolts[at].x1 = x1, s_bolts[at].z1 = z1;
    s_bolts[at].left = frames > 0 ? frames : 1;
    s_bolts[at].seed = ++seed;
}

/* RE2's escape clock (pe_re_clock.h) as GAME.C prints it: Print14 at 0x68, 0x20 in the message font, 14
 * dots a character. The font is read from the disc the first time and drawn as runs of one colour, so it
 * needs no room in texture memory. */
enum { CLOCK_X = 0x68, CLOCK_Y = 0x20 - PIC_TOP, CLOCK_CELL = 14, CLOCK_CHARS = 8, CLOCK_COLOURS = 3 };
static struct { char text[16]; int colour; } s_clock;
static struct { uint8_t *rgba; unsigned h; int tried; } s_clock_font[CLOCK_COLOURS];
static BlackoutTile s_clock_tiles[2][CLOCK_CHARS * CLOCK_CELL * CLOCK_CELL];

void pe_re_stage_show_clock(const char *text, int colour) {
    snprintf(s_clock.text, sizeof s_clock.text, "%s", text ? text : "");
    s_clock.colour = colour >= 0 && colour < CLOCK_COLOURS ? colour : 0;
    for (int i = 0; text && i < CLOCK_COLOURS; i++) {      /* all of them now: none is read mid-escape */
        unsigned w = 0;
        if (s_clock_font[i].tried) continue;
        s_clock_font[i].tried = 1;
        if (!pe_re_stage_card_font(i, &s_clock_font[i].rgba, &w, &s_clock_font[i].h))
            pe_mod_log(NULL, "re play: the escape clock's font (colour %d) isn't in the import", i);
    }
}

/* Aya's menu, in a room or a fight, has its title bar where the clock is: no clock while it's printed. The bar is
 * printed after the picture is drawn, so what one frame hears holds for the next. */
static int s_menu_bar;
int pe_re_stage_overlays_on_menu_bar(void *ctx, void *user) {
    (void)ctx, (void)user;
    s_menu_bar = 2;
    return 0;
}

void pe_re_stage_overlays_draw_clock(RenderNativeTag *ordering, int slot) {
    const uint8_t *font = s_clock_font[s_clock.colour].rgba;
    if (s_menu_bar > 0) { s_menu_bar--; return; }
    if (!s_clock.text[0] || !font) return;
    int used = 0;
    for (int i = 0; i < CLOCK_CHARS && s_clock.text[i]; i++) {
        const unsigned code = pe_re_card_code(s_clock.text[i]);
        const unsigned u = code % 18 * CLOCK_CELL, v = code / 18 * CLOCK_CELL + 0x1C;
        if (!code || v + CLOCK_CELL > s_clock_font[s_clock.colour].h) continue;
        for (int y = 0; y < CLOCK_CELL; y++) {
            const uint8_t *row = font + 4 * ((size_t)(v + y) * 256 + u);
            for (int x = 0, end; x < CLOCK_CELL; x = end) {
                for (end = x + 1; end < CLOCK_CELL && !memcmp(row + 4 * x, row + 4 * end, 4);) end++;
                if (!row[4 * x + 3]) continue;
                BlackoutTile *t = &s_clock_tiles[slot][used++];
                t->tag.length = 3;
                t->r = row[4 * x], t->g = row[4 * x + 1], t->b = row[4 * x + 2], t->code = 0x60;
                t->x0 = (s16)(CLOCK_X + i * CLOCK_CELL + x), t->y0 = (s16)(CLOCK_Y + y);
                t->w = (s16)(end - x), t->h = 1;
                t->tag.address = ordering[FIELD_UI_OT_LAST + 1].address;
                ordering[FIELD_UI_OT_LAST + 1].address = (uintptr_t)t;
            }
        }
    }
}

void pe_re_stage_battle_mark(int id, int kind, double x, double z) {
    if (id < 0 || id >= PE_RE_STAGE_MARKS) return;
    s_marks[id].kind = pe_re_stage_is_backdrop_on() ? kind : 0, s_marks[id].x = x, s_marks[id].z = z;
}

void pe_re_stage_overlays_clear_marks(void) { memset(s_marks, 0, sizeof s_marks); }

void pe_re_stage_overlays_shutdown(void) {
    for (int i = 0; i < CLOCK_COLOURS; i++) free(s_clock_font[i].rgba);
    memset(s_clock_font, 0, sizeof s_clock_font);
    s_clock.text[0] = 0;
}
