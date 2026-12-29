#ifndef PE_RE_CHECK_H
#define PE_RE_CHECK_H
/* Looking at a carried item (RE2's Check, ST_SUB00.C St_com_inspect): what the game says of it, and the other name some
 * items have until they have been looked at (STATUS.C St_disp_name). The words are the player's own disc's
 * (PE_IMP_ITEM_WORDS_ID); without them nothing is said and every item has its one name. Host-free. */
#include "pe_re_session.h"

/* What is said of `item`, as pe_re_told.h has it, into out: 0, or -1 for nothing. */
int pe_re_check_words(const PeReSession *s, uint16_t item, char *out, size_t n);
/* It has been looked at, and is called what it is from here on. */
void pe_re_check_done(PeReSession *s, uint16_t item);
/* Its name when it has another and hasn't been looked at: 0, or -1. */
int pe_re_check_name(const PeReSession *s, uint16_t item, char *out, size_t n);

#endif
