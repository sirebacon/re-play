#ifndef PE_RE_TOLD_H
#define PE_RE_TOLD_H
/* A message told a letter at a time and a page at a time, as RE2 does (MOJIDISP.C Mess_disp). Only what is told
 * and when: a skin breaks the text and draws it (pe_re_skin.h tell). Host-free.
 *
 * The text: '\n' ends a line, PE_RE_TOLD_PAGE a page, and what is between '{' and '}' is in the game's second colour. */
#include <stddef.h>

enum { PE_RE_TOLD_PAGE = '\f', PE_RE_TOLD_MAX = 512 };

typedef struct {
    char text[PE_RE_TOLD_MAX];
    int page;                         /* where the page up starts in it */
    int letters, all;                 /* how many of its letters are up, and how many it has (spaces aren't) */
    int beat;                         /* steps since the whole page was up */
} PeReTold;

/* `text` in pages already. Pages with nothing on them go. 0 when nothing is left. */
int pe_re_told_open(PeReTold *t, const char *text);
enum { PE_RE_TOLD_SAME, PE_RE_TOLD_DRAW, PE_RE_TOLD_OVER };
/* A 30th of a second. confirm and cancel: pressed now; held: either is down, which tells it faster. */
int pe_re_told_step(PeReTold *t, int confirm, int cancel, int held);
/* 1 while the mark that there is another page shows. */
int pe_re_told_mark(const PeReTold *t);
/* The text on one line, breaks as single spaces and no colours, into out: how a host without pages says it. */
void pe_re_told_plain(const char *text, char *out, size_t n);

#endif
