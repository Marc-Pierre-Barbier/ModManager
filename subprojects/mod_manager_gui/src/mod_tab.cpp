#include <peel/Gtk/Gtk.h>
#include <peel/GObject/GObject.h>
#include <peel/Adw/Adw.h>

#include <iostream>
#include <print>
#include <steam.hpp>
#include <mods.hpp>
#include "fomod_install.hpp"
#include "game_tab.hpp"
#include "tabs.hpp"
#include "window.hpp"

using namespace peel;

FloatPtr<Adw::Bin> mod_tab_widget;
static std::vector<std::filesystem::path> mods;

static bool on_mod_toggled(bool state, const char * mod_name) {
	auto index = std::ranges::find(mods, mod_name);
	if(index == mods.end()) {
		return state;
	}

	auto mod_id = static_cast<int>(index - mods.begin());
	if(state)
		state = !mods_enable_mod(GAMES_APPIDS[current_game], mod_id);
	else
		state = !mods_disable_mod(GAMES_APPIDS[current_game], mod_id);

	//refresh the plugin list with the added / remove plugins
	plugin_tab_generate_ui();
	settings_tab_generate_ui();
	return state;
}

static void on_fomod_install(const char * mod_name) {
	auto index = std::ranges::find(mods, mod_name);
	if(index == mods.end()) {
		return;
	}

	auto mod_id = static_cast<int>(index - mods.begin());
	if(!gui_fomod_installer(mod_id)) {
		//TODO: error popup
		std::println(std::cerr, "[error]Error while starting install fomod {}", mod_id);
	}
}

static void on_mod_deleted(const char * mod_name) {
	auto index = std::ranges::find(mods, mod_name);
	if(index == mods.end()) {
		return;
	}

	auto mod_id = static_cast<int>(index - mods.begin());
	if(!mods_remove_mod(GAMES_APPIDS[current_game], mod_id)) {
		//TODO: error popup
		std::println(std::cerr, "error during mod removed modid: {}", mod_id);
	} else {
		reload_tabs();
	}
}

static void on_mod_up(const char * mod_name) {
	auto index = std::ranges::find(mods, mod_name);
	if(index == mods.end()) {
		return;
	}

	auto mod_id = static_cast<int>(index - mods.begin());
	if(!mods_swap_place(GAMES_APPIDS[current_game], mod_id, mod_id - 1)) {
		//TODO: error popup
	} else {
		mod_tab_generate_ui();
	}
}

static void on_mod_down(const char * mod_name) {
	auto index = std::ranges::find(mods, mod_name);
	if(index == mods.end()) {
		return;
	}

	auto mod_id = static_cast<int>(index - mods.begin());
	if(!mods_swap_place(GAMES_APPIDS[current_game], mod_id, mod_id + 1)) {
		//TODO: error popup
		printf("err %d\n", mod_id);
	} else {
		mod_tab_generate_ui();
	}
}

static FloatPtr<Adw::ActionRow> create_mod_row(int mod_id, std::string mod_name, bool first, bool last) {
	mods_mod_detail details = mods_mod_details(GAMES_APPIDS[current_game], mod_id);

	if(details.has_fomod_sibling)
		return {};

	auto mod_row = Adw::ActionRow::create();

	mod_row->set_title_lines(2);
	if(details.is_fomod) {
		mod_row->set_subtitle("This is a fomod mod");
		//todo: replace with smart pointer
		g_autofree char * cut_name = strdup(mod_name.c_str());
		//cut the string before the __FOMOD
		cut_name[strlen(cut_name) - 7] = '\0';
		mod_row->set_title(cut_name);
	} else {
		mod_row->set_title(mod_name.c_str());
	}

	auto enable_switch = Gtk::Switch::create();
	enable_switch->set_valign(Gtk::Align::CENTER);
	enable_switch->set_active(details.is_activated);
	enable_switch->set_state(details.is_activated);
	enable_switch->connect_state_set([=](Gtk::Switch*, gboolean state){
		return on_mod_toggled(state, mod_name.c_str());
	});

	auto remove_button = Gtk::Button::create();
	if(details.is_fomod) {
		remove_button->set_icon_name("edit-undo");
	} else {
		remove_button->set_icon_name("user-trash-symbolic");
	}
	remove_button->set_valign(Gtk::Align::CENTER);
	remove_button->connect_clicked([=](peel::Gtk::Button*){
		on_mod_deleted(mod_name.c_str());
	});

	auto button_box = Gtk::Box::create(Gtk::Orientation::HORIZONTAL, 12);
	button_box->append(remove_button->cast<Gtk::Widget>());
	button_box->append(enable_switch->cast<Gtk::Widget>());

	auto up_down_button_box = Gtk::Box::create(Gtk::Orientation::HORIZONTAL, 0);
	up_down_button_box->add_css_class("linked");

	auto up_button = Gtk::Button::create();
	up_button->set_icon_name("go-up-symbolic");
	up_down_button_box->append(up_button->cast<Gtk::Widget>());
	up_button->set_valign(Gtk::Align::CENTER);
	up_button->connect_clicked([=](peel::Gtk::Button*){
		on_mod_up(mod_name.c_str());
	});
	if(first) {
		up_button->set_sensitive(false);
	}

	auto down_button = Gtk::Button::create();
	down_button->set_icon_name("go-down-symbolic");
	up_down_button_box->append(down_button->cast<Gtk::Widget>());
	down_button->set_valign(Gtk::Align::CENTER);
	down_button->connect_clicked([=](peel::Gtk::Button*){
		on_mod_down(mod_name.c_str());
	});
	if(last) {
		down_button->set_sensitive(false);
	}

	button_box->append(up_down_button_box->cast<Gtk::Widget>());

	if(details.fomod_file.has_value()) {
		auto fomod_button = Gtk::Button::create();
		fomod_button->set_icon_name("document-properties-symbolic");
		button_box->prepend(fomod_button->cast<Gtk::Widget>());
		fomod_button->set_valign(Gtk::Align::CENTER);
		fomod_button->connect_clicked([=](peel::Gtk::Button*){
			on_fomod_install(mod_name.c_str());
		});
	}
	mod_row->add_suffix(button_box);
	return mod_row;
}

void on_file_chooser_open_add_mod(peel::GObject::Object * source_object, Gio::AsyncResult *res) {
	auto file = source_object->cast<Gtk::FileDialog>()->open_finish(res, nullptr);
	if(file == NULL)
		return;

	//TODO: add popup while it is loading, as the waitpid causes freezes
	if(!mods_add_mod(file->get_path().c_str(), GAMES_APPIDS[current_game])) {
		//TODO: error popup
		printf("err could not add file\n");
	} else {
		mod_tab_generate_ui();
	}
}

static void open_add_mod_file_choser(peel::Gtk::Button *) {
	auto dialog = Gtk::FileDialog::create();
	dialog->open(window, nullptr, [](peel::GObject::Object * source_object, Gio::AsyncResult *res){on_file_chooser_open_add_mod(source_object, res);});
}

void mod_tab_generate_ui() {
	if(mod_tab_widget == NULL) {
		mod_tab_widget = Adw::Bin::create();
	}

	if(current_game == -1) {
		auto status_page = Adw::StatusPage::create();
		status_page->set_description("No game selected");
		status_page->set_icon_name("dialog-error-symbolic");
		mod_tab_widget->set_child(status_page->cast<Gtk::Widget>());
		return;
	}

	mods = mods_list(GAMES_APPIDS[current_game]);

	auto body = Gtk::Box::create(Gtk::Orientation::VERTICAL, 12);
	body->set_margin_start(12);
	body->set_margin_bottom(12);
	mod_tab_widget->set_child(body->cast<Gtk::Widget>());

	auto header = Gtk::Box::create(Gtk::Orientation::HORIZONTAL, 12);
	body->append(header->cast<Gtk::Widget>());

	auto title = Gtk::Label::create(NULL);
	title->set_markup("<big>Mods</big>");
	header->prepend(title->cast<Gtk::Widget>());

	auto add_mod_button = Gtk::Button::create();
	header->append(add_mod_button->cast<Gtk::Widget>());
	add_mod_button->set_icon_name("document-new-symbolic");
	add_mod_button->connect_clicked(open_add_mod_file_choser);

	auto mod_scrollable = Gtk::ScrolledWindow::create();
	mod_scrollable->set_vexpand(true);
	body->append(mod_scrollable->cast<Gtk::Widget>());

	auto mod_box_wrap = Gtk::Box::create(Gtk::Orientation::VERTICAL, 12);
	mod_box_wrap->set_margin_start(12);
	mod_box_wrap->set_margin_end(12);
	mod_box_wrap->set_margin_bottom(12);
	mod_scrollable->set_child(mod_box_wrap->cast<Gtk::Widget>());

	auto mod_box = Gtk::ListBox::create();
	mod_box->set_selection_mode(Gtk::SelectionMode::NONE);
	mod_box->add_css_class("boxed-list");
	mod_box->set_margin_bottom(12);
	mod_box_wrap->append(mod_box->cast<Gtk::Widget>());

	mods = mods_list(GAMES_APPIDS[current_game]);
	for(size_t i = 0; i < mods.size(); i++) {
		auto mod_row = create_mod_row(i, mods[i].string(), i == 0, i == mods.size() - 1);
		if(mod_row != NULL) {
			mod_box->append(mod_row);
		} else {
			std::println(std::cout, "[info]ignoring mod {} since it has a fomod sibling\n", mods[i].string());
		}
	}
}
