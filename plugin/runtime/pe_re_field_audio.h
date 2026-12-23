#ifndef PE_RE_FIELD_AUDIO_H
#define PE_RE_FIELD_AUDIO_H
/* The clips and songs RE-Play plays (host-pe1/pe_re_field_audio.c): a PeAssetsApi of the plugin's own,
 * without the lists and records. Its handles are the ones "re_field_audio" takes. */
#define RE_ASSETS_SERVICE "re_play_assets"
int pe_re_field_audio_install(void);   /* 0, or -1: no RE2 music, dialogue or door sounds */
void pe_re_field_audio_shutdown(void);
#endif
