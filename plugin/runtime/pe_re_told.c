/* See pe_re_told.h. The pace is what RE2's messages set themselves (FA 02: a letter each step), 4 a step while a
 * button is held; confirm turns the page, confirm or cancel ends the last (Mess_disp's steps 1, 2 and 5). */
#include <string.h>

#include "pe_re_told.h"

enum { FAST = 4 };

static int is_letter(char c) { return c != ' ' && c != '\n' && c != '{' && c != '}' && c != PE_RE_TOLD_PAGE; }

/* The letters from `s` to its page's end; *end is that. */
static int letters_of(const char *s, const char **end) {
    int n = 0;
    for (; *s && *s != PE_RE_TOLD_PAGE; s++) n += is_letter(*s);
    *end = s;
    return n;
}

static void turn_to(PeReTold *t, int page) {
    const char *end;
    t->page = page, t->letters = t->beat = 0;
    t->all = letters_of(t->text + page, &end);
}

static int next_page(const PeReTold *t) {
    const char *end;
    letters_of(t->text + t->page, &end);
    return *end ? (int)(end + 1 - t->text) : -1;
}

int pe_re_told_open(PeReTold *t, const char *text) {
    size_t n = 0;
    memset(t, 0, sizeof *t);
    while (text && *text) {
        const char *end;
        const int any = letters_of(text, &end);
        const size_t more = n ? 1 : 0;
        size_t size = (size_t)(end - text);
        if (any && n + more < sizeof t->text - 1) {
            if (more) t->text[n++] = PE_RE_TOLD_PAGE;
            if (size > sizeof t->text - 1 - n) size = sizeof t->text - 1 - n;
            memcpy(t->text + n, text, size), n += size;
        }
        text = end + (*end != 0);
    }
    t->text[n] = 0;
    turn_to(t, 0);
    return t->all > 0;
}

int pe_re_told_step(PeReTold *t, int confirm, int cancel, int held) {
    if (t->letters < t->all) {
        t->letters += held ? FAST : 1;
        if (t->letters > t->all) t->letters = t->all;
        return PE_RE_TOLD_DRAW;
    }
    const int next = next_page(t);
    if (next < 0) return confirm || cancel ? PE_RE_TOLD_OVER : PE_RE_TOLD_SAME;
    if (confirm) {
        turn_to(t, next);
        return PE_RE_TOLD_DRAW;
    }
    const int before = pe_re_told_mark(t);
    t->beat++;
    return pe_re_told_mark(t) != before ? PE_RE_TOLD_DRAW : PE_RE_TOLD_SAME;
}

/* Mess_time counts down from 0 and the mark is up where it has a bit of 0x18 */
int pe_re_told_mark(const PeReTold *t) {
    return t->letters >= t->all && next_page(t) >= 0 && t->beat && ((unsigned)-t->beat & 0x18) != 0;
}

void pe_re_told_plain(const char *text, char *out, size_t n) {
    size_t w = 0;
    int space = 1;
    if (!n) return;
    for (; *text && w + 1 < n; text++) {
        if (*text == '{' || *text == '}') continue;
        if (is_letter(*text)) out[w++] = *text, space = 0;
        else if (!space) out[w++] = ' ', space = 1;
    }
    while (w && out[w - 1] == ' ') w--;
    out[w] = 0;
}
