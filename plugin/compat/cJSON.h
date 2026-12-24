#ifndef cJSON__h
#define cJSON__h
/* Not cJSON: what the game's pe_enemy_pack.c needs of it to compile. The plugin takes the pack type and
 * its poses from that file, to build packs; the game reads them back. pe_enemy_pack_load fails here. */
#include <stddef.h>
typedef struct cJSON {
    struct cJSON *next, *child;
    char *string, *valuestring;
    double valuedouble;
} cJSON;
#define cJSON_ArrayForEach(e, a) for ((e) = (a) ? (a)->child : NULL; (e); (e) = (e)->next)
static inline cJSON *cJSON_ParseWithLength(const char *text, size_t n) { (void)text, (void)n; return NULL; }
static inline cJSON *cJSON_GetObjectItemCaseSensitive(const cJSON *j, const char *key) { (void)j, (void)key; return NULL; }
static inline int cJSON_IsNumber(const cJSON *j) { (void)j; return 0; }
static inline int cJSON_IsString(const cJSON *j) { (void)j; return 0; }
static inline int cJSON_IsObject(const cJSON *j) { (void)j; return 0; }
static inline void cJSON_Delete(cJSON *j) { (void)j; }
#endif
