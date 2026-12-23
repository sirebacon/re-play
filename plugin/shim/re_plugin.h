#ifndef RE_PLUGIN_H
#define RE_PLUGIN_H
/* The game's tables, for the shim's forwarders (re_plugin_host.c). */
#include "pe_plugin.h"
#include "pe_kit_host.h"
extern const PeHostApi *re_pe_host;
extern const PeDrawKit *re_draw;
extern const PeGameKit *re_game;
extern const PeModelKit *re_model;
extern const PeExtensionKit *re_extension;
extern const PeMenuKit *re_menu;
#endif
