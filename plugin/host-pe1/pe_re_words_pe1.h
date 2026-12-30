#ifndef PE_RE_WORDS_PE1_H
#define PE_RE_WORDS_PE1_H
/* What a game tells the player, in its own letters (pe_re_skin.h pages, tell, notice): a room's message at the bottom
 * of the picture, and a line along the top edge for a few seconds. Where the game's look has neither, or its pictures
 * aren't imported, each says so and PE's own box or pop-up does it. */

void pe_re_words_init(const char *mod_id);
void pe_re_words_shutdown(void);

/* A message from here on (text as pe_re_told.h): 1 when it is up. The caller holds the field and the pad, steps it
 * 30 times a second and ends it. */
int pe_re_words_tell(const char *text);
/* The same over a host's menu, on nearly black, and from which line of the window down in *top. */
int pe_re_words_tell_over(const char *text, int *top);
int pe_re_words_top(void);
int pe_re_words_telling(void);
/* The pad's say, as pe_re_told_step's: 0 when it has been read to its end. */
int pe_re_words_step(int confirm, int cancel, int held);
void pe_re_words_end(void);

/* A line along the top, in the last one's place. 0: none here, the host's own pop-up. */
int pe_re_words_notice(const char *text);
/* What somebody says, along the bottom: 1 when it is up there; 0 when it can't be written so. */
int pe_re_words_caption(const char *text);

#endif
