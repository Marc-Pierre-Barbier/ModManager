#include <game_executables.hpp>
#include <steam.hpp>
#include "settings_tab.hpp"
#include "deploy.hpp"
#include "game_tab.hpp"
#include <iostream>
#include <print>

#include <mods.hpp>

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

static void open_mygames_handler(peel::Gtk::Button*) {
	//TODO: optimize this i hate it or at least wrap it in the lib
	auto library_paths = steam_search_games();
	if(!library_paths.has_value()) {
		return;
	}

	auto steam_library = library_paths.value()->at(current_game);
	auto load_order_path = steam_library / GAMES_PREFIX_DIR[current_game] / "drive_c" / "users" / "steamuser" / "Documents" / "My Games";
	auto command = "xdg-open '" + load_order_path.string() + "'";
	if(fork() == 0) {
		system(command.c_str());
		exit(EXIT_FAILURE);
	}
}

static void open_mods_handler(peel::Gtk::Button*) {
	auto dir = mods_get_mods_folder(GAMES_APPIDS[current_game]);
	auto command = "xdg-open '" + dir.string() + "'";
	if(fork() == 0) {
		system(command.c_str());
		exit(EXIT_FAILURE);
	}
}

static void open_upperdir_handler(peel::Gtk::Button*) {
	auto dir = get_upper_dir(GAMES_APPIDS[current_game]);
	auto command = "xdg-open '" + dir.string() + "'";
	if(fork() == 0) {
		system(command.c_str());
		exit(EXIT_FAILURE);
	}
}

static void executable_dropdown_handler(peel::GObject::Object * dropdown, peel::GObject::ParamSpec* spec) {
	if(spec->get_name() != std::string_view("selected"))
		return;
	const auto index = dropdown->cast<Gtk::DropDown>()->get_selected();
	auto executables = list_game_executables(GAMES_APPIDS[current_game]);
	if(!executables) {
		std::println(std::cerr, "[error]Failed to fetch executables");
		return;
	}

	auto current_executable = executables.value()[index];
	if(!set_game_executable(GAMES_APPIDS[current_game], current_executable))
		std::println(std::cerr, "Failed to set executables");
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

	auto executables = list_game_executables(appid);
	auto current_executable = get_game_executable(appid);

	if(!executables.has_value()) {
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

	auto list_entries_builder = GLib::StrvBuilder::create();
	int current_executable_index = 0;
	for(size_t i = 0; i < executables->size(); i++) {
		auto executable = executables.value()[i].filename().string();
		list_entries_builder->add(executable.c_str());;
		if(current_executable == executable)
			current_executable_index = i;
	}

	//store this so that the ref actually point somewhere
	auto list_entries = list_entries_builder->end();
	auto ref = StrvRef::adopt(reinterpret_cast<const char * const *>(list_entries.data()));

	auto executables_dropdown = Gtk::DropDown::create_from_strings(ref);
	executables_dropdown->set_selected(current_executable_index);
	auto executables_dropdown_label = Gtk::Label::create("Default executable:");
	settingss_box_wrap->append(executables_dropdown_label->cast<Gtk::Widget>());
	settingss_box_wrap->append(executables_dropdown->cast<Gtk::Widget>());
	executables_dropdown->connect_notify(executable_dropdown_handler, true);

	auto mygames_button = Gtk::Button::create_with_label("Open MyGames");
	settingss_box_wrap->append(mygames_button->cast<Gtk::Widget>());
	mygames_button->connect_clicked(open_mygames_handler);

	auto upper_button = Gtk::Button::create_with_label("Open Upperdir");
	settingss_box_wrap->append(upper_button->cast<Gtk::Widget>());
	upper_button->connect_clicked(open_upperdir_handler);

	auto modsdir_button = Gtk::Button::create_with_label("Open Mods");
	settingss_box_wrap->append(modsdir_button->cast<Gtk::Widget>());
	modsdir_button->connect_clicked(open_mods_handler);
}
