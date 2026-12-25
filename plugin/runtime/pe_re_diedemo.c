#include "pe_re_diedemo.h"

#include <string.h>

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
