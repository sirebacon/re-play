#include "pe_re_diedemo.h"

#include <math.h>
#include <string.h>

/* DIEDEMO.C Die_demo / Die_demo_move / Die_move_set_cut / Die_move_set_cut_usual state machine. */
void pe_re_diedemo_init(PeReDieDemo *d) {
    if (d) memset(d, 0, sizeof *d);
}

void pe_re_diedemo_start(PeReDieDemo *d, const PeReDieCut *cut, int blood, int alt_fx) {
    if (!d) return;
    memset(d, 0, sizeof *d);
    if (cut) d->cut = *cut;
    d->blood = blood != 0;
    d->fade_pos = 0x400;
    d->wait_left = (int)d->cut.delay_frames;
    d->state = (alt_fx && d->blood && d->wait_left > 0) ? PE_DIEDEMO_DELAY : PE_DIEDEMO_FADE;
}

void pe_re_diedemo_tick(PeReDieDemo *d, PeReDieStep *out) {
    PeReDieStep s = {0};
    if (!d) {
        if (out) *out = s;
        return;
    }
    switch (d->state) {
    case PE_DIEDEMO_IDLE:
        break;
    case PE_DIEDEMO_DELAY:
        d->wait_left--;
        if (d->wait_left < 0) d->state = PE_DIEDEMO_FADE;
        break;
    case PE_DIEDEMO_FADE:
        if (d->fade_pos < 0x7FFF) {
            d->fade_spd += d->fade_acc;
            d->fade_acc += d->blood ? 24 : 2;
            d->fade_pos += d->fade_spd;
            if (d->fade_pos > 0x7FFF) d->fade_pos = 0x7FFF;
            d->phase = (d->phase + 1) % 3;
        }
        if (d->fade_pos >= 0x7FFF) {
            if (!d->esp_cleared) {
                d->esp_cleared = 1;
                s.clear_esp = 1;
            }
            d->wait_left = (int)d->cut.hold_frames;
            d->state = d->wait_left > 0 ? PE_DIEDEMO_HOLD : PE_DIEDEMO_DONE;
        }
        break;
    case PE_DIEDEMO_HOLD:
        d->wait_left--;
        if (d->wait_left <= 0) d->state = PE_DIEDEMO_DONE;
        break;
    case PE_DIEDEMO_DONE:
        break;
    }
    s.state = d->state;
    if (d->state == PE_DIEDEMO_FADE || d->state == PE_DIEDEMO_HOLD || d->state == PE_DIEDEMO_DONE) {
        int a = d->fade_pos >> 7;
        s.fade_alpha = a < 0 ? 0 : (a > 255 ? 255 : a);
    }
    s.done = d->state == PE_DIEDEMO_DONE;
    if (out) *out = s;
}

/* DIEDEMO.C Spiral_move: orbit the death-demo camera around `target` while easing look-at toward
 * (target.x, target.y - 300, target.z), shrinking radius by p_radius and raising eye.y by add_pos. */
void pe_re_diedemo_spiral_init(PeReDieCamera *c, const PeReDieCut *cut, const int32_t target[3], int mirror) {
    if (!c) return;
    memset(c, 0, sizeof *c);
    if (target) {
        c->look[0] = target[0], c->look[1] = target[1], c->look[2] = target[2];
        c->eye[0] = target[0], c->eye[1] = target[1], c->eye[2] = target[2];
    }
    if (!cut) return;
    c->radius = cut->radius;
    c->p_radius = cut->p_radius;
    c->add_pos = cut->add_pos;
    c->p_rad = mirror ? cut->m_rad : cut->p_rad;
    c->theta = (mirror ? cut->m_theta : cut->p_theta) & 0xFFF;
    c->eye[1] += cut->view_y;
}

void pe_re_diedemo_spiral_step(PeReDieCamera *c, const int32_t target[3]) {
    if (!c || !target) return;
    const double k_rad = 3.14159265358979323846 / 2048.0;
    c->radius -= c->p_radius;
    c->eye[1] -= c->add_pos;
    c->add_pos += c->d_add_pos;
    const double a = (double)(c->theta & 0xFFF) * k_rad;
    c->eye[0] = target[0] + (int32_t)lround((double)c->radius * cos(a));
    c->eye[2] = target[2] - (int32_t)lround((double)c->radius * sin(a));
    c->theta = (c->theta - c->p_rad) & 0xFFF;
    c->look[0] += (target[0] - c->look[0]) / 30;
    c->look[2] += (target[2] - c->look[2]) / 30;
    c->look[1] += (target[1] - (c->look[1] + 300)) / 5;
}
