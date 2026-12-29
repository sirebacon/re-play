/* Names kept inside their column of PE's bag (pe_re_row_fit.h). */
#include "pe_re_row_fit.h"

#include "pe_game.h"
#include "pe_gametext.h"
#include "pe1/textbox.h"

#include <string.h>

/* The menus draw the text boxes' letters at the text boxes' widths, but for a tighter space and wider digits (1 pixel
 * out at most: a full stop, an apostrophe and an I are a pixel narrower than this says). */
static int letter(char c) {
    const unsigned char g = pe_glyph(c);
    if (!g_TextboxGlyphWidths || g >= g_TextboxGlyphCount) return 12;
    const int box = g_TextboxGlyphWidths[g].right - g_TextboxGlyphWidths[g].left;
    return c == ' ' ? box - 6 : c >= '0' && c <= '9' ? box + 1 : box;
}

int pe_re_row_width(const char *text) {
    int width = 0;
    while (*text) width += letter(*text++);
    return width;
}

void pe_re_row_cut(char *text, int room) {
    size_t n = strlen(text);
    if (pe_re_row_width(text) <= room) return;
    while (n > 1) {
        text[--n] = 0;
        if (text[n - 1] == ' ') continue;
        text[n] = '.', text[n + 1] = 0;                      /* where the letters after it were */
        if (pe_re_row_width(text) <= room) return;
        text[n] = 0;
    }
}
