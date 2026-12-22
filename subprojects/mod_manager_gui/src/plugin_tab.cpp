#include <peel/Gtk/Gtk.h>
#include <peel/Adw/Adw.h>

#include <steam.hpp>
#include <loadOrder.hpp>
#include "game_tab.hpp"
#include "plugin_tab.hpp"

using namespace peel;

FloatPtr<Adw::Bin> plugin_tab_widget;
std::vector<order_plugin_entry> plugins;
double plugin_scrollable_vajust = 0.0;

static gboolean on_mod_toggled(gboolean state, order_plugin_entry &plugin) {
	plugin.activated = state;

	return !order_set_load_order(GAMES_APPIDS[current_game], plugins);
}

static void on_plugin_up(size_t index) {
	if(index == 0)
		return;

	auto tmp = plugins[index];
	plugins[index] = plugins[index-1];
	plugins[index-1] = tmp;

	if(!order_set_load_order(GAMES_APPIDS[current_game], plugins)) {
		//TODO: error
	}
	plugin_tab_generate_ui();
}

static void on_plugin_down(size_t index) {
	if(index == 0)
		return;

	auto tmp = plugins[index];
	plugins[index] = plugins[index+1];
	plugins[index+1] = tmp;
	if(!order_set_load_order(GAMES_APPIDS[current_game], plugins)) {
		//TODO: error
	}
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

	auto plugins_opt = order_get_load_order(GAMES_APPIDS[current_game]);
	if(plugins_opt->empty()) {
		auto status_page = Adw::StatusPage::create();
		status_page->set_description("No load order found. you need to start your game at least once");
		status_page->set_icon_name("help-about-symbolic");
		body->set_baseline_position(Gtk::BaselinePosition::CENTER);
		body->append(status_page->cast<Gtk::Widget>());
		return;
	}
	plugins = *plugins_opt;

	auto title = Gtk::Label::create(nullptr);
	title->set_markup("<big>Plugins</big>");
	body->prepend(title->cast<Gtk::Widget>());

	RefPtr<Gtk::ScrolledWindow> plugin_scrollable = Gtk::ScrolledWindow::create();
	plugin_scrollable->set_vexpand(true);
	plugin_scrollable->get_vadjustment()->connect_value_changed([&](peel::Gtk::Adjustment* val) {
		plugin_scrollable_vajust = val->get_value();
	});
	plugin_scrollable->connect_realize([plugin_scrollable](auto&){
		//not initialized to actual size yet, so set the upper and let it grow from there
		plugin_scrollable->get_vadjustment()->set_upper(plugin_scrollable_vajust);
		plugin_scrollable->get_vadjustment()->set_value(plugin_scrollable_vajust);
	});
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

	for(size_t i = 0; i < plugins.size(); i++) {
		auto &plugin = plugins[i];

		auto plugin_row = Adw::ActionRow::create();
		plugin_row->set_title(plugin.filename.c_str());
		plugin_row->set_title_lines(2);
		plugin_box->append(plugin_row->cast<Gtk::Widget>());

		auto button_box = Gtk::Box::create(Gtk::Orientation::HORIZONTAL, 12);
		plugin_row->add_suffix(button_box);

		auto enable_switch = Gtk::Switch::create();
		enable_switch->set_active(plugin.activated);
		enable_switch->set_state(plugin.activated);
		enable_switch->set_valign(Gtk::Align::CENTER);
		enable_switch->connect_state_set([&](Gtk::Switch*, bool state){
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
			on_plugin_up(i);
		});

		if(i == 0) {
			up_button->set_sensitive(false);
		}

		auto down_button = Gtk::Button::create();
		down_button->set_icon_name("go-down-symbolic");
		up_down_button_box->append(down_button->cast<Gtk::Widget>());
		down_button->set_valign(Gtk::Align::CENTER);
		down_button->connect_clicked([=](peel::Gtk::Button*){on_plugin_down(i);});
		if(i == plugins.size() - 1) {
			down_button->set_sensitive(false);
		}
	}
}
