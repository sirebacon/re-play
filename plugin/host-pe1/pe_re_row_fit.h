/* A name kept inside its column of PE's bag. PE's letters have widths of their own, so "Shotgun Parts" fits where
 * "First Aid Spray" runs on into the next column: a name is measured as PE's menus draw it, not counted. */
#ifndef PE_RE_ROW_FIT_H
#define PE_RE_ROW_FIT_H

/* The room beside a row's icon, in PE's pixels: an item's, and a gun's, whose rounds stand at the row's end. */
enum { PE_RE_ROW_ITEM = 104, PE_RE_ROW_GUN = 87 };

int pe_re_row_width(const char *text);
/* What doesn't fit goes, and a full stop says so. */
void pe_re_row_cut(char *text, int room);

#endif
