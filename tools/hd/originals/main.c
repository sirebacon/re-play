/* re-hd-originals <import store> <game> <out> [kind...]: see tools/hd/README.md. Reads the store's catalog and
 * the discs it names; writes only under <out>, which should be a folder outside any repository. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "exporter.h"
#include "pe_imp.h"
#include "pe_imp_internal.h"
#include "pe_imp_mdec.h"
#include "pe_mod_api.h"

extern const PeMod pe_mod_pe_src_re2;
void MdecDiag_ExpandDecoderTable(void *buffer);       /* the game's */

static const HdExporter *const k_exporters[] = {&g_export_background, &g_export_model_texture};
static FILE *s_names;
static const PeMod *const k_games[] = {&pe_mod_pe_src_re2};

void pe_mod_log(const char *id, const char *fmt, ...) {
    va_list a;
    va_start(a, fmt);
    fprintf(stderr, "%s: ", id ? id : "");
    vfprintf(stderr, fmt, a);
    fputc('\n', stderr);
    va_end(a);
}

int hd_out_path(char *path, size_t n, const char *out, const char *kind, const char *key, const char *ext) {
    int len = snprintf(path, n, "%s/%s/%s", out, kind, key);
    if (len < 0 || (size_t)len + strlen(ext) + 2 > n) return -1;
    char *slash = strrchr(path, '/');
    *slash = 0;
    if (pe_imp_mkdirs(path)) return -1;
    *slash = '/';
    snprintf(path + len, n - (size_t)len, ".%s", ext);
    return 0;
}

int hd_write_rgb(const char *path, const uint8_t *rgb, unsigned w, unsigned h) {
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    fprintf(f, "P6\n%u %u\n255\n", w, h);
    const size_t bytes = (size_t)w * h * 3;
    const int bad = fwrite(rgb, 1, bytes, f) != bytes;
    return fclose(f) || bad ? -1 : 0;
}

void hd_out_name(const char *kind, const char *key, const char *name) {
    if (s_names) fprintf(s_names, "%s\t%s\t%s\n", kind, key, name);
}

static int takes(const HdExporter *x, const PeImpAsset *a, const char *local) {
    if (strcmp(a->type, x->type)) return 0;
    for (size_t i = 0; i < sizeof x->prefix / sizeof *x->prefix && x->prefix[i]; i++)
        if (!strncmp(local, x->prefix[i], strlen(x->prefix[i]))) return 1;
    return 0;
}

static int wanted(const char *kind, int argc, char **argv) {
    if (argc <= 4) return 1;
    for (int i = 4; i < argc; i++) if (!strcmp(argv[i], kind)) return 1;
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 4) return fprintf(stderr, "usage: re-hd-originals <import store> <game> <out> [kind...]\n"), 2;
    pe_imp_mdec_set_table(MdecDiag_ExpandDecoderTable);
    for (size_t i = 0; i < sizeof k_games / sizeof *k_games; i++)
        if (k_games[i]->init()) return fprintf(stderr, "a game's readers were refused\n"), 1;
    PeImpAsset *assets = NULL;
    const int count = pe_imp_catalog_assets(argv[1], argv[2], &assets);
    if (count <= 0) return fprintf(stderr, "nothing imported for %s in %s\n", argv[2], argv[1]), 1;
    int failed = 0;
    for (size_t e = 0; e < sizeof k_exporters / sizeof *k_exporters; e++) {
        const HdExporter *x = k_exporters[e];
        int files = 0, seen = 0;
        if (!wanted(x->kind, argc, argv)) continue;
        char list[1024];
        if (x->names && (hd_out_path(list, sizeof list, argv[3], ".", x->kind, "names.tsv") || !(s_names = fopen(list, "w"))))
            return fprintf(stderr, "can't write %s\n", list), 1;
        for (int i = 0; i < count; i++) {
            const char *colon = strchr(assets[i].id, ':');
            const char *local = colon ? colon + 1 : assets[i].id;
            char why[256] = "";
            if (!takes(x, &assets[i], local)) continue;
            const int got = x->write(argv[1], assets[i].id, local, argv[3], why, sizeof why);
            seen++;
            if (got < 0) fprintf(stderr, "%s: %s\n", assets[i].id, why), failed++;
            else files += got;
        }
        if (s_names && fclose(s_names)) failed++;
        s_names = NULL;
        printf("%s: %d files from %d assets\n", x->kind, files, seen);
    }
    free(assets);
    return failed ? 1 : 0;
}
