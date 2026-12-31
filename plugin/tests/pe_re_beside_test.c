/* What is saved beside the progress in one section (pe_re_beside.h): all three parts there and back, inside the
 * host's largest section, and a save from when the run had the section to itself. */
#include <assert.h>
#include <string.h>

#include "pe_re_beside.h"

int main(void) {
    static PeReProgress p, q;
    static PeReBeside now, up;
    assert(sizeof now <= 2048);

    p.run.known = 1, p.run.time = 4321;
    p.weapons[0].item = 0x02, p.weapons[0].plus[0] = 12;
    p.aside.on = 1, p.aside.life = 77, p.aside.slots = 10;
    p.aside.pocket[0].item = 0x20, p.aside.pocket[0].count = 3, p.aside.held = 1;
    p.aside.weapons[0].item = 0x07, p.aside.weapons[0].plus[0] = 9;
    pe_re_beside_encode(&p, &now);

    /* all of it */
    q.weapons[0].item = 0x02;
    pe_re_beside_decode(&now, &q);
    assert(q.run.time == 4321 && q.weapons[0].plus[0] == 12);
    assert(q.aside.on && q.aside.life == 77 && q.aside.held == 1 && q.aside.pocket[0].item == 0x20 && q.aside.pocket[0].count == 3);
    assert(q.aside.weapons[0].item == 0x07 && q.aside.weapons[0].plus[0] == 9);

    /* version 1: the run's bytes alone, no points and nothing aside until the host has looked for them */
    assert(!pe_re_beside_upgrade(&up, now.run, PE_RE_RUN_SIZE, 1) && !up.whole);
    memset(&q, 0, sizeof q), q.weapons[0].item = 0x02;
    pe_re_beside_decode(&up, &q);
    assert(q.run.time == 4321 && !q.weapons[0].plus[0] && !q.aside.on);
    /* another size or version isn't guessed at */
    assert(pe_re_beside_upgrade(&up, now.run, PE_RE_RUN_SIZE - 1, 1) < 0 && pe_re_beside_upgrade(&up, &now, sizeof now, 2) < 0);
    return 0;
}
