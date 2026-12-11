#include <peel/Gtk/Gtk.h>
#include <peel/Adw/Adw.h>

extern "C" {
	#include <steam.h>
}

#include <deploy.hpp>
#include "game_tab.hpp"
#include "tabs.hpp"

#include "window.hpp"

using namespace peel;

int current_game = -1;
static int appid = 0;
static GHashTable * gamePaths;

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
	if(_undeploy(appid) == ERR_SUCCESS) {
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

	GList * gamesIds = g_hash_table_get_keys(gamePaths);
	const int index = row->get_index();
	current_game = *(int *)g_list_nth_data(gamesIds, index);
	appid = GAMES_APPIDS[current_game];

	//enable the button
	bool status;
	error_t err = _is_deployed(appid, &status);
	if(err != ERR_SUCCESS) {
		g_error("No button");
		//TODO: error handling
		start_button->set_icon_name("edit-delete-symbolic");
		start_button->set_sensitive(false);
	} else {
		if(status) {
			start_button->set_icon_name("media-playback-stop-symbolic");
		} else {
			start_button->set_icon_name("media-playback-start-symbolic");
		}
		start_button->set_sensitive(true);
	}
	g_signal_connect(start_button, "clicked", G_CALLBACK(on_click), window);

	//regenerate uis.
	reload_tabs();
	g_list_free(gamesIds);
}

FloatPtr<Gtk::Box> game_tab_generate_ui(Gtk::Window * window) {
	auto body = Gtk::Box::create(Gtk::Orientation::VERTICAL, 10);
	error_t status = steam_search_games(&gamePaths);
	int table_size = g_hash_table_size(gamePaths);
	if(status == ERR_FAILURE) {
		auto alert = Gtk::AlertDialog::create("Could not find your game library");
		alert->show(window);
		window->present();
		return {};
	} else if(table_size == 0) {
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

	GList * gamesIds = g_hash_table_get_keys(gamePaths);
	GList * gameIdsIterator = gamesIds;
	while(gameIdsIterator != NULL) {
		const int gameIndex = *(int*)gameIdsIterator->data;

		auto row = Adw::ActionRow::create();
		row->set_title(GAMES_NAMES[gameIndex]);
		list_box->append(row->cast<Gtk::Widget>());
		gameIdsIterator = g_list_next(gameIdsIterator);
	}

	g_list_free(gamesIds);
	//TODO: memory deallocation
	//g_hash_table_destroy(gamePaths);

	return body;
}
