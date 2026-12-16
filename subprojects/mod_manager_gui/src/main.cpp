#include <peel/Gtk/Gtk.h>
#include <peel/Gio/Gio.h>
#include <peel/Adw/Adw.h>

#include "game_tab.hpp"
#include "plugin_tab.hpp"
#include "mod_tab.hpp"
#include "src/settings_tab.hpp"
#include "src/tabs.hpp"
#include <constants.hpp>

using namespace peel;

static RefPtr<Gtk::Application> app;
Gtk::Window * window;
FloatPtr<Gtk::Button> start_button;

static void show_about(peel::Gio::SimpleAction*, peel::GLib::Variant*)
{
	const char *developers[] = {
		"Marc barbier <marc@marcbarbier.fr>",
		NULL
	};

	//i can't figure out the peel:: version
	adw_show_about_dialog(reinterpret_cast<GtkWidget *>(app->get_active_window()),
		"application-name", "Mod Manager",
		"application-icon", "insert-object-symbolic",
		"version", "GUI 0.0.2 - LIB " MODLIB_VERSION ,
		"copyright", "© 2023 Marc barbier",
		"issue-url", "https://gitlab.gnome.org/example/example/-/issues/new",
		"license-type", GTK_LICENSE_LGPL_3_0_ONLY,
		"developers", developers,
		NULL
	);
}


static void game_selector(peel::Gio::Application*) {
	window = Adw::Window::create();
	app->add_window(window);
	window->set_icon_name("insert-object-symbolic");
	#ifndef NDEBUG
	window->add_css_class("devel");
	#endif

	window->set_title("Mod manager - Pick your game");
	window->set_default_size(800, 400);
	window->set_size_request(800, 400);

	// Create a new window
	auto root = Gtk::Box::create(Gtk::Orientation::VERTICAL, 10);
	auto header = Adw::HeaderBar::create();
	root->append(header->cast<Gtk::Widget>());

	auto viewswitcher = Adw::ViewSwitcherTitle::create();
	auto content = Adw::ViewStack::create();
	root->append(content->cast<Gtk::Widget>());

	auto game_tab_widget = game_tab_generate_ui(window);
	reload_tabs();

	auto game_page = content->add(game_tab_widget);
	game_page->set_title("Game");
	game_page->set_icon_name("applications-games-symbolic");

	auto mod_page = content->add(mod_tab_widget);
	mod_page->set_title("Mods");
	mod_page->set_icon_name("applications-engineering-symbolic");

	auto plugin_page = content->add(plugin_tab_widget);
	plugin_page->set_title("Plugins");
	mod_page->set_icon_name("preferences-other-symbolic");

	auto exectuable_page = content->add(settings_tab_widget->cast<Gtk::Widget>());
	exectuable_page->set_title("Settings");
	exectuable_page->set_icon_name("applications-system-symbolic");

	viewswitcher->set_stack(content);
	header->set_title_widget(viewswitcher->cast<Gtk::Widget>());

	start_button = Gtk::Button::create();
	start_button->set_icon_name("media-playback-start-symbolic");
	header->pack_start(start_button->cast<Gtk::Widget>());
	start_button->set_sensitive(false);

	auto burger_menu = Gtk::MenuButton::create();
	burger_menu->set_icon_name("open-menu-symbolic");
	header->pack_end(burger_menu->cast<Gtk::Widget>());

	auto menu = Gio::Menu::create();
	auto action_about = Gio::SimpleAction::create("about", NULL);
	app->cast<Gio::ActionMap>()->add_action(action_about); //Ewww
	action_about->connect_activate(show_about);

	auto about_menu_item = Gio::MenuItem::create("About", "app.about");
	menu->append_item(about_menu_item);
	auto popover_menu = Gtk::PopoverMenu::create_from_model(menu);
	popover_menu->set_autohide(true);
	popover_menu->popdown();
	burger_menu->set_popover(popover_menu->cast<Gtk::Popover>());

	//Gotta love ADW for line like these
	window->cast<Adw::Window>()->set_content(root->cast<Gtk::Widget>());
	window->present();
}

int main (int argc, char *argv[]) {
	// Create a new application
	app = Adw::Application::create("fr.marcbarbier.modmanager", Gio::Application::Flags::DEFAULT_FLAGS);
	app->connect_activate(game_selector);
	return app->run(argc, argv);
}
