extern "C" {
	#include <game_executables.h>
	#include <steam.h>
}

#include "settings_tab.hpp"
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "errorType.h"
#include "game_tab.hpp"

#include <peel/Gtk/Gtk.h>
#include <peel/Gio/Gio.h>
#include <peel/Adw/Adw.h>
#include <peel/GLib/GLib.h>

using namespace peel;

/*

Transform this in to a dropdown swith a launch button wich allows user to run executables like fnis without goind through steam.

Maybe also rethink the "launch" button to also launch steam steam://rungameid/APPID
hook detection should not be useful as it can skip deployment.

*/
FloatPtr<Adw::Bin> settings_tab_widget;

static void open_mygames_handler(peel::Gtk::Button* dropdown) {
	//TODO: optimize this i hate it or at least wrap it in the lib
	GHashTable * library_paths;
	error_t status = steam_search_games(&library_paths);
	if(status == ERR_FAILURE) {
		return;
	}

	const char * steam_library = reinterpret_cast<char *>(g_hash_table_lookup(library_paths, &current_game));
	g_autofree char * load_order_path = g_build_filename(steam_library, GAMES_PREFIX_DIR[current_game], "drive_c", "users", "steamuser", "Documents", "My Games", NULL);
	g_autofree char * command = g_strjoin("", "xdg-open '", load_order_path, "'", NULL);
	if(fork() == 0) {
		system(command);
		exit(EXIT_FAILURE);
	}
}

static void executable_dropdown_handler(GtkWidget * dropdown) {
	const int index = gtk_drop_down_get_selected(GTK_DROP_DOWN(dropdown));
	GList * executables = NULL;
	error_t err = list_game_executables(GAMES_APPIDS[current_game], &executables);
	if(err == ERR_FAILURE) {
		g_error("Failed to fetch executables\n");
		return;
	}

	const char * current_executable = reinterpret_cast<char *>(g_list_nth(executables, index)->data);
	err = set_game_executable(GAMES_APPIDS[current_game], current_executable);
	if(err == ERR_FAILURE)
		g_error("Failed to set executables\n");

	g_list_free_full(executables, free);

}

void settings_tab_generate_ui() {
	if(settings_tab_widget == NULL) {
		settings_tab_widget = Adw::Bin::create();
	}

	auto body = Gtk::Box::create(Gtk::Orientation::VERTICAL, 12);
	body->set_margin_start(12);
	body->set_margin_end(12);
	settings_tab_widget->set_child(body->cast<Gtk::Widget>());

	if(current_game == -1) {
		auto status_page = Adw::StatusPage::create();
		status_page->set_description("No game selected");
		status_page->set_icon_name("dialog-error-symbolic");
		body->set_baseline_position(Gtk::BaselinePosition::CENTER);
		body->append(status_page->cast<Gtk::Widget>());
		return;
	}

	const int appid = GAMES_APPIDS[current_game];
	GList * executables = NULL;
	error_t err = list_game_executables(appid, &executables);
	g_autofree const char * current_executable = get_game_executable(appid);

	if(err != ERR_SUCCESS) {
		auto status_page = Adw::StatusPage::create();
		status_page->set_description("Failed to load executables");
		status_page->set_icon_name("help-about-symbolic");
		body->set_baseline_position(Gtk::BaselinePosition::CENTER);
		body->append(status_page->cast<Gtk::Widget>());
		return;
	}

	auto title = Gtk::Label::create(nullptr);
	title->set_markup("<big>Settings</big>");
	body->prepend(title->cast<Gtk::Widget>());

	auto settingss_scrollable = Gtk::ScrolledWindow::create();
	settingss_scrollable->set_vexpand(true);
	body->append(settingss_scrollable->cast<Gtk::Widget>());

	auto settingss_box_wrap = Gtk::Box::create(Gtk::Orientation::VERTICAL, 12);
	settingss_box_wrap->set_margin_start(12);
	settingss_box_wrap->set_margin_end(12);
	settingss_box_wrap->set_margin_bottom(12);
	settingss_scrollable->set_child(settingss_box_wrap->cast<Gtk::Widget>());

	const int executables_length = g_list_length(executables);
	auto drop_down_list = new const char *[executables_length + 1];

	GList * executables_iterator = executables;
	int current_executable_index = 0;
	for(int i = 0; i < executables_length; i++) {
		//g_autofree const char * filename = g_path_get_basename(executables_iterator->data);
		//drop_down_list[i] = strdup(executables_iterator->data);
		//if(strcmp(current_executable, filename) == 0)
		//	current_executable_index = i;
		//TODO: fix
		drop_down_list[i] = strdup("");
		executables_iterator = g_list_next(executables_iterator);
	}
	drop_down_list[executables_length] = NULL;

	auto executables_dropdown_label = Gtk::Label::create("Default executable:");

	StrvRef drop_down_list_string;
	drop_down_list_string.adopt(drop_down_list);
	auto executables_dropdown = Gtk::DropDown::create_from_strings(drop_down_list_string);
	executables_dropdown->set_selected(current_executable_index);
	settingss_box_wrap->append(executables_dropdown_label->cast<Gtk::Widget>());
	settingss_box_wrap->append(executables_dropdown->cast<Gtk::Widget>());

	g_signal_connect_after(executables_dropdown, "notify::selected", G_CALLBACK(executable_dropdown_handler), NULL);

	auto mygames_button = Gtk::Button::create_with_label("Open MyGames");
	settingss_box_wrap->append(mygames_button->cast<Gtk::Widget>());
	mygames_button->connect_clicked(open_mygames_handler);

	g_list_free_full(executables, free);
}
