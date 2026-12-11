#pragma once
#include <peel/Gtk/Gtk.h>

extern int current_game; // -1 mean no game selected

peel::FloatPtr<peel::Gtk::Box> game_tab_generate_ui(peel::Gtk::Window * window);
