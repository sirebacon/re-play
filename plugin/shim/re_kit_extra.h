#ifndef RE_KIT_EXTRA_H
#define RE_KIT_EXTRA_H
/* Names RE-Play's adapter uses that the kit gives another way (after kit_names.h). */
#include "pe_kit_host.h"
extern const PeDrawKit *re_draw;
#undef pe_ui_panel
#define pe_ui_panel (*re_draw->panel)
#define pe_ui_border (*re_draw->border)
#define pe_ui_accent (*re_draw->accent)
#define pe_ui_text (*re_draw->text)
#define pe_ui_muted (*re_draw->muted)
#define Inv_EquippedWeaponRecord() (pe1_inventory->equipped_weapon())
#endif
