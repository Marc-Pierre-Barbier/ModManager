#include <peel/Gtk/Gtk.h>
#include <peel/Adw/Adw.h>

extern "C" {
	#include <steam.h>
	#include <loadOrder.h>
}
#include "game_tab.hpp"
#include "plugin_tab.hpp"

using namespace peel;

FloatPtr<Adw::Bin> plugin_tab_widget;
GList * plugins = NULL;

static gboolean on_mod_toggled(gboolean state, order_plugin_entry_t * plugin) {
	plugin->activated = state;

	error_t err = order_set_load_order(GAMES_APPIDS[current_game], plugins);
	return err == ERR_FAILURE;
}

static void on_plugin_up(GList * user_data) {
	GList * list_node = user_data;
	GList * next_node = g_list_previous(list_node);

	if(next_node == NULL)
		return;

	auto tmp = list_node->data;
	list_node->data = next_node->data;
	next_node->data = tmp;
	order_set_load_order(GAMES_APPIDS[current_game], plugins);
	plugin_tab_generate_ui();
}

static void on_plugin_down(GList * user_data) {
	GList * list_node = user_data;
	GList * prev_node = g_list_next(list_node);

	if(prev_node == NULL)
		return;

	auto tmp = list_node->data;
	list_node->data = prev_node->data;
	prev_node->data = tmp;
	order_set_load_order(GAMES_APPIDS[current_game], plugins);
	plugin_tab_generate_ui();
}



void plugin_tab_generate_ui(void) {
	if(plugin_tab_widget == NULL) {
		plugin_tab_widget = Adw::Bin::create();
	}
	auto body = Gtk::Box::create(Gtk::Orientation::VERTICAL, 12);
	body->set_margin_start(12);
	body->set_margin_end(12);
	plugin_tab_widget->set_child(body->cast<Gtk::Widget>());

	if(current_game == -1) {
		auto status_page = Adw::StatusPage::create();
		status_page->set_description("No game selected");
		status_page->set_icon_name("dialog-error-symbolic");
		body->set_baseline_position(Gtk::BaselinePosition::CENTER);
		body->append(status_page->cast<Gtk::Widget>());
		return;
	}

	error_t err = order_get_load_order(GAMES_APPIDS[current_game], &plugins);

	if(err != ERR_SUCCESS) {
		return;
	}

	if(plugins == NULL) {
		auto status_page = Adw::StatusPage::create();
		status_page->set_description("No load order found. you need to start your game at least once");
		status_page->set_icon_name("help-about-symbolic");
		body->set_baseline_position(Gtk::BaselinePosition::CENTER);
		body->append(status_page->cast<Gtk::Widget>());
		return;
	}

	auto title = Gtk::Label::create(nullptr);
	title->set_markup("<big>Plugins</big>");
	body->prepend(title->cast<Gtk::Widget>());

	auto plugin_scrollable = Gtk::ScrolledWindow::create();
	plugin_scrollable->set_vexpand(true);
	body->append(plugin_scrollable->cast<Gtk::Widget>());

	auto plugin_box_wrap = Gtk::Box::create(Gtk::Orientation::VERTICAL, 12);
	plugin_box_wrap->set_margin_start(12);
	plugin_box_wrap->set_margin_end(12);
	plugin_box_wrap->set_margin_bottom(12);
	plugin_scrollable->set_child(plugin_box_wrap->cast<Gtk::Widget>());

	auto plugin_box = Gtk::ListBox::create();
	plugin_box->set_selection_mode(Gtk::SelectionMode::NONE);
	plugin_box->add_css_class("boxed-list");
	plugin_box_wrap->append(plugin_box->cast<Gtk::Widget>());

	GList * plugins_iterator = plugins;
	GList * prev_it = NULL;
	while(plugins_iterator != NULL) {
		GList * next_it = g_list_next(plugins_iterator);
		order_plugin_entry_t * plugin = (order_plugin_entry_t *)plugins_iterator->data;

		auto plugin_row = Adw::ActionRow::create();
		plugin_row->set_title(plugin->filename);
		plugin_row->set_title_lines(2);
		plugin_box->append(plugin_row->cast<Gtk::Widget>());

		auto button_box = Gtk::Box::create(Gtk::Orientation::HORIZONTAL, 12);
		plugin_row->add_suffix(button_box);

		auto enable_switch = Gtk::Switch::create();
		enable_switch->set_active(plugin->activated);
		enable_switch->set_state(plugin->activated);
		enable_switch->set_valign(Gtk::Align::CENTER);
		enable_switch->connect_state_set([=](Gtk::Switch*, gboolean state){
			return on_mod_toggled(state, plugin);
		});
		button_box->append(enable_switch->cast<Gtk::Widget>());

		auto up_down_button_box = Gtk::Box::create(Gtk::Orientation::HORIZONTAL, 0);
		up_down_button_box->add_css_class("linked");
		button_box->append(up_down_button_box->cast<Gtk::Widget>());

		auto up_button = Gtk::Button::create();
		up_button->set_icon_name("go-up-symbolic");
		up_down_button_box->append(up_button->cast<Gtk::Widget>());
		up_button->set_valign(Gtk::Align::CENTER);
		up_button->connect_clicked([=](peel::Gtk::Button*){
			on_plugin_up(plugins_iterator);
		});

		if(prev_it == NULL) {
			up_button->set_sensitive(false);
		}

		auto down_button = Gtk::Button::create();
		down_button->set_icon_name("go-down-symbolic");
		up_down_button_box->append(down_button->cast<Gtk::Widget>());
		down_button->set_valign(Gtk::Align::CENTER);
		down_button->connect_clicked([=](peel::Gtk::Button*){on_plugin_down(plugins_iterator);});
		if(next_it == NULL) {
			down_button->set_sensitive(false);
		}

		prev_it = plugins_iterator;
		plugins_iterator = next_it;
	}
	//TODO:
	//g_list_free_full(plugins, free);

	return;
}
