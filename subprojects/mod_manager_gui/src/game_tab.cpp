#include <peel/Gtk/Gtk.h>
#include <peel/Adw/Adw.h>

#include <steam.hpp>
#include <deploy.hpp>
#include "game_tab.hpp"
#include "tabs.hpp"

#include "window.hpp"

using namespace peel;

int current_game = -1;
static int appid = 0;
static std::unordered_map<int, std::filesystem::path> * gamePaths;

constexpr const char * ICON_NAME_STOP = "media-playback-stop-symbolic";
constexpr const char * ICON_NAME_START = "media-playback-start-symbolic";


static void on_undeploy(Gtk::Window * window);

static void on_deploy(Gtk::Window * window) {
	//OK, INVALID_APPID, GAME_NOT_FOUND, CANNOT_MOUNT, MODFS_NOT_INSTALLED, BUG, CANNOT_SYM_COPY
	auto error = deploy(appid);
	if(error == DeploymentErrors::OK) {
		start_button->set_icon_name(ICON_NAME_STOP);
	} else {
		std::string alert_content = "Failed to deploy, " + std::to_string(static_cast<int>(error));
		auto alert = Gtk::AlertDialog::create(alert_content.c_str());
		alert->show(window);
		window->present();
	}
}

static void on_undeploy(Gtk::Window * window) {
	if(undeploy(appid)) {
		start_button->set_icon_name(ICON_NAME_START);
	}
}

static void on_click(Gtk::Window * window) {
	if(strcmp(start_button->get_icon_name(), ICON_NAME_START) == 0) {
		on_deploy(window);
	} else {
		on_undeploy(window);
	}
}

static void row_selected (peel::Gtk::ListBox*, Gtk::ListBoxRow* row, Gtk::Window * window) {
	if(row == NULL) {
		current_game = -1;
		return;
	}

	const int index = row->get_index();
	auto entry = gamePaths->begin(index);
	current_game = entry->first;
	appid = GAMES_APPIDS[current_game];

	//enable the button
	auto status = is_deployed(appid);
	if(!status.has_value()) {
		g_error("No button");
		//TODO: error handling
		start_button->set_icon_name("edit-delete-symbolic");
		start_button->set_sensitive(false);
	} else {
		if(*status) {
			start_button->set_icon_name("media-playback-stop-symbolic");
		} else {
			start_button->set_icon_name("media-playback-start-symbolic");
		}
		start_button->set_sensitive(true);
	}
	g_signal_connect(start_button, "clicked", G_CALLBACK(on_click), window);

	//regenerate uis.
	reload_tabs();
}

FloatPtr<Gtk::Box> game_tab_generate_ui(Gtk::Window * window) {
	auto body = Gtk::Box::create(Gtk::Orientation::VERTICAL, 10);
	auto gamepath_opt = steam_search_games();
	if(!gamepath_opt.has_value()) {
		auto alert = Gtk::AlertDialog::create("Could not find your game library");
		alert->show(window);
		window->present();
		return nullptr;
	}
	gamePaths = *gamepath_opt;

	if(gamePaths->empty()) {
		auto alert = Gtk::AlertDialog::create("Could not find any compatible game");
		alert->show(window);
		window->present();
		return {};
	}

	auto title = Gtk::Label::create(NULL);
	title->set_markup("<big>Pick the game you want to mod</big>");
	title->set_width_chars(80);
	body->append(title->cast<Gtk::Widget>());

	auto list_box = Gtk::ListBox::create();
	body->append(list_box->cast<Gtk::Widget>());
	list_box->add_css_class("boxed-list");
	list_box->set_selection_mode(Gtk::SelectionMode::SINGLE);
	list_box->set_margin_start(12);
	list_box->set_margin_end(12);
	list_box->connect_row_selected([&](peel::Gtk::ListBox* box, Gtk::ListBoxRow* row) {
		row_selected(box, row, window);
	});

	for(auto game = gamePaths->begin(); game != gamePaths->end(); game++) {
		auto row = Adw::ActionRow::create();
		row->set_title(GAMES_NAMES[game->first].data());
		list_box->append(row->cast<Gtk::Widget>());
	}
	return body;
}
