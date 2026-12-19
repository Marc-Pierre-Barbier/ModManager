#include "fomod_install.hpp"
#include "mod_tab.hpp"
#include "game_tab.hpp"
#include <mods.hpp>
#include <steam.hpp>

#include <algorithm>
#include <filesystem>
#include <vector>
#include <print>
#include <iostream>

#include <resolve_case_incensitive_path.hpp>

#include <fomodTypes.hpp>
#include <fomod.hpp>

static void on_next();

using namespace peel;

peel::RefPtr<Gtk::Image> popover_image;
peel::RefPtr<Gtk::Label> popover_description;

// fomod specific globs
std::vector<FOModFlag> flagList;
std::vector<FOModFile> pendingFileOperations;
std::vector<peel::RefPtr<Gtk::CheckButton>> buttons;
Adw::Window * dialog_window;

bool install_in_progress = FALSE;
std::shared_ptr<FOMod> current_fomod;
unsigned int fomod_step_id;
unsigned int current_group_id;
unsigned int mod_id;
std::filesystem::path mod_folder;

//used for most one
RefPtr<Gtk::CheckButton> last_selected;
//used for least_one
int selection_count;

static void popover_on_enter(const FOModPlugin &plugin) {
	//i have my doubts with the c_str
	if(plugin.image) {
		popover_image->set_from_file(plugin.image->c_str());
		popover_image->show();
	} else {
		popover_image->hide();
	}
	popover_description->set_text(plugin.description.c_str());
}

static void on_button_toggeled_least_one(Gtk::CheckButton* self) {
	if(self->get_active()) {
		selection_count++;
	} else {
		if(selection_count == 1) {
			self->set_active(true);
		} else {
			selection_count++;
		}
	}
}

static void on_button_toggeled_most_one(Gtk::CheckButton* self) {
	/*
		gtk_check_button_set_active will trigger this event,
		keep that in mind while editing.
	*/
	if(last_selected != NULL) {
		last_selected->set_active(false);
		if(last_selected == self) {
			last_selected = NULL;
			return;
		}
	}
	last_selected = self;
}

static std::vector<peel::RefPtr<Gtk::CheckButton>> popover_checked(FOModGroup &group) {
	std::vector<peel::RefPtr<Gtk::CheckButton>> buttons;
	last_selected = NULL;
	RefPtr<Gtk::CheckButton> first_button;
	selection_count = 1;
	for(auto &plugin : group.plugins) {
		RefPtr<Gtk::CheckButton> button = Gtk::CheckButton::create();
		buttons.push_back(button);

		if(first_button == NULL)
			first_button = button;

		switch(group.type) {
		case GroupType::ONE_ONLY:
			if(first_button == button)
				button->set_active(true);
			else
				button->set_group(first_button);
			break;
		case GroupType::AT_LEAST_ONE:
			if(first_button == button)
				button->set_active(true);
			button->connect_toggled(on_button_toggeled_least_one);
			break;
		case GroupType::ALL:
			button->set_sensitive(false);
			button->set_active(true);
			break;
		case GroupType::AT_MOST_ONE:
			button->connect_toggled(on_button_toggeled_most_one);
			break;
		case GroupType::ANY:
			break;
		default:
			std::println(std::cerr, "[warning]Fomod - unknown group");
			break;
		}

		auto controller = Gtk::EventControllerMotion::create();
		controller->connect_enter([&](auto a, auto b, auto c){
			popover_on_enter(plugin);
		});
		button->add_controller(controller);
		button->set_label(plugin.name.c_str());
	}

	return buttons;
}

static void popover_fomod_container(FOModGroup &group) {
	//TODO: handle force closure
	dialog_window = Adw::Window::create();
	dialog_window->set_title(group.name.c_str());

	auto root = Adw::ToolbarView::create();
	auto header = Adw::HeaderBar::create();
	root->add_top_bar(header->cast<Gtk::Widget>());

	const int WIDTH = 600;
	dialog_window->set_default_size(WIDTH, WIDTH);

	auto left_box = Gtk::Box::create(Gtk::Orientation::VERTICAL, 12);
	left_box->set_size_request(WIDTH*0.2, -1);

	auto right_box = Gtk::Box::create(Gtk::Orientation::VERTICAL, 12);
	right_box->set_size_request(WIDTH*0.8, -1);
	right_box->set_hexpand(false);

	auto paned = Gtk::Paned::create(Gtk::Orientation::HORIZONTAL);
	paned->set_resize_start_child(false);
	paned->set_shrink_start_child(false);
	paned->set_resize_end_child(false);
	paned->set_shrink_end_child(false);

	paned->set_start_child(left_box);
	paned->set_end_child(right_box);

	root->set_content(paned->cast<Gtk::Widget>());

	auto next_button = Gtk::Button::create();
	next_button->set_label("Next");

	next_button->set_valign(Gtk::Align::END);
	next_button->connect_clicked([](peel::Gtk::Button*){on_next();});

	root->add_bottom_bar(next_button->cast<Gtk::Widget>());

	popover_image = Gtk::Image::create();
	popover_image->set_pixel_size(WIDTH * 0.5);

	right_box->append(popover_image->cast<Gtk::Widget>());
	popover_description = Gtk::Label::create(nullptr);
	popover_description->set_wrap(true);
	popover_description->set_justify(Gtk::Justification::CENTER);
	right_box->append(popover_description->cast<Gtk::Widget>());

	buttons = popover_checked(group);
	for(auto &button : buttons) {
		left_box->append(button->cast<Gtk::Widget>());
	}
	popover_on_enter(group.plugins[0]);

	dialog_window->set_content(root->cast<Gtk::Widget>());
	dialog_window->connect_destroy([&](Gtk::Widget*){install_in_progress = false;});
	dialog_window->present();
}

static bool are_requirements_fulfilled(const std::vector<FOModFlag> &required, const std::vector<FOModFlag> &owned) {
	for(auto &required_flag : required) {
		auto flagLink = std::find_if(owned.begin(), owned.end(), [required_flag](const FOModFlag &item) {
			return item.name == required_flag.name && item.value == required_flag.value;
		});

		if(flagLink == flagList.end()) {
			return false;
		}
	}
	return true;
}

static void next_install_step() {
	FOModStep &step = current_fomod->steps[fomod_step_id];

	//checking if we collected all required flags for this step
	bool validFlags = are_requirements_fulfilled(step.required_flags, flagList);
	if(!validFlags) {
		return on_next();
	}

	popover_fomod_container(step.groups[current_group_id]);
}

static void last_install_step() {
	//triggerd when there is no next step
	fomod_process_cond_files(*current_fomod, flagList, pendingFileOperations);

	pendingFileOperations.reserve(current_fomod->required_install_files.size());
	for(auto &file : current_fomod->required_install_files) {
		pendingFileOperations.push_back(file);
	}

	fomod_execute_file_operations(pendingFileOperations, mod_id, GAMES_APPIDS[current_game]);

	printf("FOMod successfully installed!\n");

	//cleanup
	pendingFileOperations = {};
	flagList = {};
	mod_folder = "";
	install_in_progress = FALSE;
	last_selected = NULL;
	fomod_step_id = 0;
	current_group_id = 0;
	mod_id = 0;

	mod_tab_generate_ui();
}


static void on_next() {
	dialog_window->close();
	//extract user choices
	FOModStep &step = current_fomod->steps[fomod_step_id];
	FOModGroup &group = step.groups[current_group_id];

	std::vector<unsigned int> choices;
	unsigned int index = 0;
	for(auto &button : buttons) {
		if(button->get_active()) {
			choices.push_back(index);
		}
		index++;
	}

	//process them
	for(auto choice : choices) {
		FOModPlugin &plugin = group.plugins[choice];
		flagList.reserve(plugin.flags.size());
		for(auto &flag : plugin.flags) {
			flagList.push_back(flag);
		}

		//do the install
		for(auto &file : plugin.files) {
			//copy the file implies that we need to also clone the strings in it
			pendingFileOperations.push_back(file);
		}
	}

	current_group_id += 1;
	if(step.groups.size() == current_group_id) {
		fomod_step_id += 1;
		current_group_id = 0;
	}

	//if buttons remain between checks bad things will happend
	buttons.clear();
	if(current_fomod->steps.size() <= fomod_step_id) {
		last_install_step();
	} else {
		next_install_step();
	}
}



bool gui_fomod_installer(int modid) {
	//in theory this could trigger a concurency issue,
	//in practice no
	if(install_in_progress) {
		return false;
	}
	install_in_progress = true;
	mod_id = modid;

	int appid = GAMES_APPIDS[current_game];

	//might crash if no mods were installed
	auto mods_folder = mods_get_mods_folder(appid);
	auto mod = mods_get_mod_folder(appid, modid);
	if(!mod.has_value()) {
		install_in_progress = false;
		return false;
	}
	auto destination = *mod;

	destination.replace_filename(mod->filename().string() + "__FOMOD");

	if(std::filesystem::exists(destination)) {
		std::filesystem::remove_all(destination);
	}

	auto details = mods_mod_details(appid, modid);
	if(!details.fomod_file.has_value()) {
		install_in_progress = false;
		return false;
	}

	if(!std::filesystem::exists(*details.fomod_file)) {
		g_warning( "FOMod file not found, are you sure this is a fomod mod ?\n");
		return false;
	}

	fomod_step_id = 0;
	auto fomod = fomod_parse(*details.fomod_file);
	if(!fomod)
		return false;

	current_fomod = *fomod;

	next_install_step();
	return true;
}
