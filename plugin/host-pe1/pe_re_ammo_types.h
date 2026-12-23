#ifndef PE_RE_AMMO_TYPES_H
#define PE_RE_AMMO_TYPES_H
/* Publishes "ammo_types" (compat/ammo_types_api.h) and its hooks and save record. Before RE-Play's
 * runtime starts: it registers its games' ammo with the service. */
void pe_re_ammo_types_install(void);
/* Its rows, on `page` of the current F1 page. */
void pe_re_ammo_types_menu(const char *page);
#endif
