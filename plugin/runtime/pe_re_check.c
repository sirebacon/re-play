/* See pe_re_check.h. */
#include "pe_re_check.h"

#include "pe_re_item_rules.h"
#include "pe_re_told.h"

static int flag_of(const PeReSession *s, uint16_t item) {
    const PeReItemRules *rules = s->game ? pe_re_item_rules(s->game->game) : NULL;
    const int flag = rules && rules->checked_flag ? rules->checked_flag(item) : 0;
    return flag > 0 && flag < PE_RE_CHECKED_MOST ? PE_RE_CHECKED_AT + flag : 0;
}

int pe_re_check_words(const PeReSession *s, uint16_t item, char *out, size_t n) {
    if (!s || !item || item >= PE_IMP_ITEM_WORDS || !n || pe_re_message_told(s->item_words, item, out, n)) return -1;
    for (const char *c = out; *c; c++) if (*c != ' ' && *c != '\n' && *c != PE_RE_TOLD_PAGE) return 0;
    return -1;
}

void pe_re_check_done(PeReSession *s, uint16_t item) {
    const int flag = s ? flag_of(s, item) : 0;
    if (flag) pe_re_flag_set(&s->progress.flags, PE_RE_FG_CHECKED, (unsigned)flag, 1);
}

int pe_re_check_name(const PeReSession *s, uint16_t item, char *out, size_t n) {
    const int flag = s && item < PE_IMP_ITEM_WORDS ? flag_of(s, item) : 0;
    if (!flag || pe_re_flag(&s->progress.flags, PE_RE_FG_CHECKED, (unsigned)flag)) return -1;
    return pe_re_message(s->item_words, PE_IMP_ITEM_WORDS + item, out, n);
}
