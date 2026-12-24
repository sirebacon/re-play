/* RE2's menu skin (pe_re_skin.h), in its pack (pe_re_game_re2.c). So far only how a file's page lies; the rest
 * is the plain skin's. */
#include "pe_re_game_re2.h"
#include "pe_re_skin.h"

/* ST_SUB04.C St_disp_file, 320 x 240: the text at (25, 30), 256 wide, the cover at (100, 60) */
static const PeReSkinPage k_page = {.wide = 256, .tall = 176, .cover_x = 100 - 25, .cover_y = 60 - 30};

const PeReSkin pe_re_skin_re2 = {.page = &k_page};
