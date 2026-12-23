#ifndef RE_HD_EXPORTER_H
#define RE_HD_EXPORTER_H
/* One kind of asset written out for matching. To add a kind: a new export_<kind>.c with one of these, and its
 * line in main.c's table. Files go to <out>/<kind>/<key>.<ext>; the key is what an HD map uses. */
#include <stddef.h>
#include <stdint.h>

typedef struct {
    const char *kind;           /* the map's kind: "background" */
    const char *prefix;         /* the catalog assets it takes, after "<game>:": "room/" */
    /* One asset ("re2:room/100"): the number of files written, or -1 and why. */
    int (*write)(const char *store, const char *asset, const char *local, const char *out, char *why, size_t n);
} HdExporter;

extern const HdExporter g_export_background;

/* Creates the folders of `<out>/<kind>/<key>.<ext>` and gives the path. 0, or -1. */
int hd_out_path(char *path, size_t n, const char *out, const char *kind, const char *key, const char *ext);
/* A picture, 24-bit RGB, as a PPM. 0, or -1. */
int hd_write_rgb(const char *path, const uint8_t *rgb, unsigned w, unsigned h);
#endif
