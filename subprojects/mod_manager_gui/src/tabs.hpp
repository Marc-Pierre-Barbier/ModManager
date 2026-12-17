#pragma once
#include "mod_tab.hpp"
#include "plugin_tab.hpp"
#include "src/settings_tab.hpp"

inline void reload_tabs() {
	mod_tab_generate_ui();
	plugin_tab_generate_ui();
	settings_tab_generate_ui();
}