/* A question with every answer in view (pe_re_choice.h). */
#include "pe_re_choice.h"

#include <stdio.h>
#include <string.h>

/* more answers than this, each at most GRID_LETTERS long, stand in a grid GRID_COLUMNS wide */
enum { LIST_MOST = 12, GRID_LETTERS = 6, GRID_COLUMNS = 8 };

int pe_re_choice_open(PeReChoice *c, const char *question, const char *const labels[], int count, int at) {
    memset(c, 0, sizeof *c);
    if (count <= 0 || !labels) return 0;
    c->count = count > PE_RE_MENU_ROWS_MAX ? PE_RE_MENU_ROWS_MAX : count;
    c->cursor = at >= 0 && at < c->count ? at : 0;
    c->columns = c->count > LIST_MOST ? GRID_COLUMNS : 1;
    snprintf(c->question, sizeof c->question, "%s", question ? question : "");
    for (int i = 0; i < c->count; i++) {
        snprintf(c->label[i], sizeof c->label[i], "%s", labels[i] ? labels[i] : "");
        if (strlen(c->label[i]) > GRID_LETTERS) c->columns = 1;
    }
    return 1;
}

static int clamp(int v, int most) { return v < 0 ? 0 : v > most ? most : v; }

int pe_re_choice_input(PeReChoice *c, PeReUiInput input, int delta, int pane) {
    if (c->count <= 0) return -1;
    const int last = c->count - 1;
    if (input == PE_RE_UI_IN_CONFIRM) return c->cursor;
    if (input == PE_RE_UI_IN_CANCEL) return -2;
    if (input == PE_RE_UI_IN_PANE) {                       /* a list has always gone by Left and Right too */
        delta = pane ? 1 : -1;
    } else if (input != PE_RE_UI_IN_MOVE || !delta) {
        return -1;
    } else if (c->columns > 1) {                           /* a line up or down, round to the other end's */
        const int column = c->cursor % c->columns, lines = (last + c->columns) / c->columns;
        const int line = (c->cursor / c->columns + (delta > 0 ? 1 : lines - 1)) % lines;
        c->cursor = clamp(line * c->columns + column, last);
        return -1;
    }
    if (delta == 1 || delta == -1) c->cursor = (c->cursor + delta + c->count) % c->count;
    else c->cursor = clamp(c->cursor + delta, last);       /* a page: to the end and no further */
    return -1;
}

void pe_re_choice_frame(const PeReChoice *c, const struct PeReSkin *skin, PeReUiFrame *out) {
    memset(out, 0, sizeof *out);
    out->screen = PE_RE_SCREEN_CHOICE;
    out->skin = skin;
    out->cursor = c->cursor;
    out->columns = c->columns;
    out->row_count = c->count;
    snprintf(out->question, sizeof out->question, "%s", c->question);
    for (int i = 0; i < c->count; i++) {
        PeReUiRow *r = &out->rows[i];
        r->enabled = 1;
        r->icon[0] = r->icon[1] = -1;
        snprintf(r->label, sizeof r->label, "%s", c->label[i]);
    }
}
