/* See pe_re_diedemo.h. The steps and their order are DIEDEMO.C's: Die_move_fade_out, Die_move_wait, Die_move_set_cut,
 * Die_move_pause, Die_move_main, Die_move_out, Spiral_move and Die_light_set. (Its Die_move_delay runs only with a
 * system flag nothing in the game sets.) */
#include "pe_re_diedemo.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

int pe_re_die_sin(int angle) { return (int)lround(4096 * sin((angle & 0xFFF) * (3.14159265358979323846 / 2048.0))); }
int pe_re_die_cos(int angle) { return (int)lround(4096 * cos((angle & 0xFFF) * (3.14159265358979323846 / 2048.0))); }

void pe_re_diedemo_end(PeReDieDemo *d) {
    if (!d) return;
    free(d->card);
    memset(d, 0, sizeof *d);
}

void pe_re_diedemo_start(PeReDieDemo *d, const PeReDeathRules *rules, const PeReDieCut *cut, int blood, int delay) {
    if (!d) return;
    pe_re_diedemo_end(d);
    if (cut) d->cut = *cut;
    d->rules = rules;
    d->blood = blood != 0;
    d->fade_pos = 0x400;
    d->kido = -1;
    d->delay = delay;
    d->state = delay > 0 ? PE_DIEDEMO_DELAY : PE_DIEDEMO_FADE;
}

static void light(PeReRoomLightSource *l, int r, int g, int b, int kido) {
    l->rgb[0] = (uint8_t)r, l->rgb[1] = (uint8_t)g, l->rgb[2] = (uint8_t)b, l->kido = (uint16_t)kido;
}

/* Die_light_set: a light over the body and a weaker one in it; the room's second is out */
static void lights(PeReDieDemo *d, const PeReDieWorld *w) {
    d->light = w->room;
    d->light.active = 1;
    if (!d->light.mag) d->light.mag = 1;
    PeReRoomLightSource *l = d->light.light;
    l[2].pos[0] = (int16_t)(d->camera.look[0] + 500), l[2].pos[1] = (int16_t)(d->camera.look[1] + 3000);
    l[2].pos[2] = (int16_t)(d->camera.look[2] + 500);
    light(&l[2], 0x84, 0x84, 0x84, 8000);
    l[0].pos[0] = (int16_t)w->root[0], l[0].pos[1] = (int16_t)(w->root[1] - 300), l[0].pos[2] = (int16_t)w->root[2];
    l[0].type = 0;
    light(&l[0], 120, 120, 120, 4000);
    light(&l[1], 0, 0, 0, l[1].kido);
}

/* Die_move_main: the killer's death flashes red over the body as the blood lands, and turns back */
static void flash(PeReDieDemo *d) {
    PeReRoomLightSource *l = &d->light.light[2];
    if (!d->blood) return;
    if (d->ctr >= 6 && d->ctr < 10) light(l, 255, 0, 0, 20000);
    else if (d->ctr >= 10 && d->ctr < 21) light(l, l->rgb[0] - 12, l->rgb[1] + 13, l->rgb[2] + 13, l->kido - 0x4B0);
}

/* Die_move_out: the light in the body goes out */
static void fade_light(PeReRoomLightSource *l) {
    for (int c = 0; c < 3; c++) if (l->rgb[c]) l->rgb[c]--;
    if (l->kido > 100) l->kido -= 100;
}

static void words(PeReDieDemo *d) {
    if (d->card && d->rules->card_step) d->rules->card_step(d->card, &d->drawn);
}

void pe_re_diedemo_tick(PeReDieDemo *d, const PeReDieWorld *world, PeReDieStep *out) {
    static const PeReDieWorld nowhere;
    PeReDieStep s = {0};
    if (!d) {
        if (out) *out = s;
        return;
    }
    const PeReDieWorld *w = world ? world : &nowhere;
    const PeReDeathRules *rules = d->rules;
    switch (d->state) {
    case PE_DIEDEMO_DELAY:
        if (--d->delay <= 0) d->state = PE_DIEDEMO_FADE;
        break;
    case PE_DIEDEMO_FADE:                                       /* Die_move_wait */
        if (d->fade_pos < 0x7FFF) {
            d->fade_spd += d->fade_acc;
            d->fade_acc += d->blood ? 24 : 2;
            d->phase = (d->phase + 1) % 3;
            s.stands = d->phase != 0;                           /* (Stop_flg: two frames of three) */
            d->fade_pos += d->fade_spd;
            if (d->fade_pos > 0x7FFF) d->fade_pos = 0x7FFF;
            break;
        }
        s.clear_esp = 1;
        if (!rules) {
            d->state = PE_DIEDEMO_DONE;
            break;
        }
        d->phase = 0;
        pe_re_diedemo_spiral_init(&d->camera, &d->cut, w->target, w->facing, w->same_way);
        lights(d, w);
        pe_re_diedemo_spiral_step(&d->camera, w->target);
        d->state = PE_DIEDEMO_CUT;
        break;
    case PE_DIEDEMO_CUT:                                        /* (the frame the routine sleeps, then its fade back) */
        d->kido = 0x7444, d->kido_add = -0xBBC;                 /* Fade_set(0x100, 0xF444) */
        d->ctr = 0;
        d->state = d->blood ? PE_DIEDEMO_PAUSE : PE_DIEDEMO_MAIN;
        break;
    case PE_DIEDEMO_PAUSE:
        pe_re_diedemo_spiral_step(&d->camera, w->target);
        if (++d->ctr > d->cut.hold_frames) {
            d->camera.p_radius = d->camera.p_rad = d->camera.add_pos = 0;
            d->ctr = 0;
            d->state = PE_DIEDEMO_MAIN;
        }
        break;
    case PE_DIEDEMO_MAIN:
        flash(d);
        if (!d->ctr) {
            if (rules->card_new) d->card = rules->card_new(d->blood);
            s.sound = d->blood;                                 /* Die_blood_move_main's first frame */
        }
        words(d);
        pe_re_diedemo_spiral_step(&d->camera, w->target);
        if (++d->ctr == rules->main_frames) {
            d->camera.add_pos = 10, d->camera.d_add_pos = 2, d->camera.p_rad = 0x10;
            d->ctr = 0;
            d->state = PE_DIEDEMO_OUT;
        }
        light(&d->light.light[0], 60, 60, 60, d->light.light[0].kido);
        break;
    case PE_DIEDEMO_OUT:
        words(d);
        pe_re_diedemo_spiral_step(&d->camera, w->target);
        if (++d->ctr == rules->dark_from) d->kido = 0, d->kido_add = 0x200, d->kido_dark = 1;   /* Fade_set(0x200, 0x200) */
        if (d->ctr > rules->out_frames) d->state = PE_DIEDEMO_DONE;
        fade_light(&d->light.light[0]);
        break;
    default:
        break;
    }
    s.state = d->state;
    if (d->state == PE_DIEDEMO_FADE || d->state == PE_DIEDEMO_CUT || !rules) s.white = d->fade_pos >> 7;
    if (d->kido >= 0) {                                         /* System_trans: drawn, then stepped, until it passes 0 */
        *(d->kido_dark ? &s.dark : &s.white) = d->kido >> 7;
        d->kido += d->kido_add;
        if (d->kido > 0x7FFF) d->kido = 0x7FFF;
    }
    if (d->state >= PE_DIEDEMO_CUT && rules) {
        s.scene = 1;
        memcpy(s.eye, d->camera.eye, sizeof s.eye);
        memcpy(s.look, d->camera.look, sizeof s.look);
        s.light = d->light;
        s.card = d->card ? &d->drawn : NULL;
    }
    s.done = d->state == PE_DIEDEMO_DONE;
    if (out) *out = s;
}

/* Die_move_set_cut: from the way she faces, on the side the killer isn't */
void pe_re_diedemo_spiral_init(PeReDieCamera *c, const PeReDieCut *cut, const int32_t target[3], int facing, int same_way) {
    if (!c) return;
    memset(c, 0, sizeof *c);
    if (!cut || !target) return;
    c->eye[0] = target[0], c->eye[1] = target[1] + cut->view_y, c->eye[2] = target[2];
    c->look[0] = target[0], c->look[1] = target[1] - 300, c->look[2] = target[2];
    c->radius = cut->radius;
    c->p_radius = cut->p_radius;
    c->add_pos = cut->add_pos;
    c->d_add_pos = cut->d_add_pos;
    c->theta = (facing & 0xFFF) + (same_way ? cut->p_theta : cut->m_theta);
    c->p_rad = same_way ? cut->p_rad : cut->m_rad;
}

/* Spiral_move: closer, higher and round, while the look eases after what it follows */
void pe_re_diedemo_spiral_step(PeReDieCamera *c, const int32_t target[3]) {
    if (!c || !target) return;
    c->radius -= c->p_radius;
    c->eye[1] -= c->add_pos;
    c->add_pos += c->d_add_pos;
    c->eye[0] = target[0] + ((c->radius * pe_re_die_cos(c->theta)) >> 12);
    c->eye[2] = target[2] - ((c->radius * pe_re_die_sin(c->theta)) >> 12);
    c->theta = (c->theta - c->p_rad) & 0xFFF;
    c->look[0] += (target[0] - c->look[0]) / 30;
    c->look[2] += (target[2] - c->look[2]) / 30;
    c->look[1] += (target[1] - (c->look[1] + 300)) / 5;
}
