#ifndef PE_RE_HD_MODELS_H
#define PE_RE_HD_MODELS_H
/* The HD packs' model textures (plugin/docs/HD_PACKS.md), offered to whatever draws an imported model: the
 * stage here, and the game's Enemy import and Wardrobe ("model_pictures", pe_model_hd.h). */

/* Once, as the mod starts. */
void pe_re_hd_models_start(void);
/* The packs or their switch changed: every model drawn asks again. */
void pe_re_hd_models_again(void);

#endif
