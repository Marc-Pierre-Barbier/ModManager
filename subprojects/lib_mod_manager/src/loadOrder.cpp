#include "constants.hpp"

#include "loadOrder.hpp"
#include "mods.hpp"
#include "resolve_case_incensitive_path.hpp"
#include "steam.hpp"

#include <dirent.h>
#include <stdio.h>
#include <sys/types.h>
#include <unistd.h>
#include <steam.hpp>
#include <sys/stat.h>
#include <fstream>
#include <iostream>
#include <print>

static std::array<std::string, 2> plugin_extensions = {
	".esp",
	".esm",
//	".esl" Do i want esl ?
};

static void directory_list_plugins(const std::filesystem::path &directory, std::vector<std::string> &output) {
	for(auto path : std::filesystem::directory_iterator(directory)) {
		auto filename = path.path().filename();
		auto extension = filename.extension().string();
		std::transform(extension.begin(), extension.end(), extension.begin(), ::tolower);

		auto it = std::ranges::find(plugin_extensions, extension);
		if(it != plugin_extensions.end()) {
			output.push_back(filename.string());
		}
	}
}

bool list_mods_plugins(int appid, std::vector<std::string> &plugins) {
	const int game_id = steam_game_id_from_app_id(appid);
	if(game_id == -1) {
		return false;
	}

	auto mod_folder = mods_get_mods_folder(appid);
	auto mods = mods_list(appid);

	for(auto mod : mods) {
		auto mod_flag = mod_folder / mod / INSTALLED_FLAG_FILE;
		auto mod_path = resolve_case_incensitive_path(GAMES_MOD_TARGET[game_id], mod_folder / mod);
		if(!std::filesystem::exists(mod_flag) || !mod_path.has_value()) {
			continue;
		}

		directory_list_plugins(*mod_path, plugins);
	}
	return true;
}

static bool list_game_plugins(int appid, std::vector<std::string> &plugins) {
	//save appid parsing
	//TODO: apply a similar mechanism everywhere

	const int game_id = steam_game_id_from_app_id(appid);
	if(game_id == -1) {
		return false;
	}

	auto game_folder = steam_get_game_folder_path(appid);
	if(!game_folder.has_value()) {
		return false;
	}

	auto data_folder = *game_folder / GAMES_MOD_TARGET[game_id];

	directory_list_plugins(data_folder, plugins);
	return true;
}

//TODO: detect if the game is running
static bool order_listPlugins(int appid, std::vector<std::string> &plugins) {
	if(!list_mods_plugins(appid, plugins)) {
		return false;
	}

	if(!list_game_plugins(appid, plugins)) {
		return false;
	}
	return true;
}

static void remove_line_ending(std::string &string) {
	string.erase(string.find_last_not_of("\t\n\v\f\r ") + 1); // right trim
}

std::optional<std::vector<order_plugin_entry>> order_get_load_order(int appid) {
	const int gameId = steam_game_id_from_app_id(appid);
	if(gameId < 0 ) {
		return std::nullopt;
	}

	auto library_paths = steam_search_games();
	if(!library_paths.has_value()) {
		return std::nullopt;
	}

	std::vector<std::string> plugins;
	if(!order_listPlugins(appid, plugins))
		return std::nullopt;

	const auto &steam_library = library_paths.value()->at(gameId);
	auto load_order_path = steam_library / GAMES_PREFIX_DIR[gameId] / GAMES_PLUGINS_FILE[gameId];

	std::vector<std::string> current_load_order;
	if(std::filesystem::exists(load_order_path)) {
		std::ifstream load_order(load_order_path);

		std::string line;
		while(getline(load_order, line)) {
			if(line[0] == '#' || line[0] == '\n')
				continue;

			remove_line_ending(line);
			current_load_order.push_back(line);
		}
	}

	std::vector<order_plugin_entry> complete_load_order;
	for(auto mod_name : current_load_order) {
		if(appid >= 377160) {
			//pointer arithmetic to skip the *
			mod_name = mod_name.substr(1);
		}

		auto mod = std::ranges::find(plugins, mod_name);
		if(mod != plugins.end()) {
			complete_load_order.push_back({
				.activated = true,
				.filename = *mod
			});
		}
	}

	for(auto filename : plugins) {
		auto mod = std::ranges::find_if(complete_load_order,[&](auto a) {
			return a.filename == filename;
		});

		if(mod == complete_load_order.end()) {
			complete_load_order.push_back({
				.activated = false,
				.filename = filename
			});
		}
	}
	return complete_load_order;
}

//TODO: https://loot.github.io/docs/help/Introduction-To-Load-Orders.html
//TODO: Check if the default LF format is compatible with windows' CRLF in skyrim
//TODO: add loadorder.txt along with plugins.txt
bool order_set_load_order(int appid, const std::vector<order_plugin_entry>& loadOrder) {
	int gameId = steam_game_id_from_app_id(appid);
	if(gameId < 0 ) {
		return false;
	}

	auto games = steam_search_games();
	if(!games.has_value()) {
		return false;
	}

	const auto &steam_library = games.value()->at(gameId);

	auto plugin_txt_path = steam_library / GAMES_PREFIX_DIR[gameId] / GAMES_PLUGINS_FILE[gameId];
	auto load_order_dir = plugin_txt_path.parent_path();

	std::filesystem::create_directories(load_order_dir);
	std::ofstream loadOrderStream(plugin_txt_path);

	if(!loadOrderStream.is_open()) {
		return false;
	}

	for(auto entry : loadOrder) {
		if(entry.activated) {
			//if(appid == 377160) { TODO: re-check
			//	loadOrderStream << "*";
			//}
			loadOrderStream << entry.filename << std::endl;
		}
	}
	return true;
}

//TODO: use this to remake a minimal LOOT
//TODO: support compression since it can change how we read the file
//https://en.uesp.net/wiki/Skyrim_Mod:Mod_File_Format#Records
//https://www.mwmythicmods.com/argent/tech/es_format.html
std::optional<std::vector<std::string>> order_get_mod_dependencies(const std::filesystem::path &esm_path) {
	std::ifstream file(esm_path, std::ios_base::binary);


	std::string section_name;
	section_name.resize(5);
	file.read(section_name.data(), 5);
	section_name[4] = '\0';

	size_t size_field_size = 0;
	u_int8_t record_header_to_ignore = 0;

	//the field "length" in the sub-record change between games.
	//TES4 => Fallout4 Oblivion Skyrim(+SE)
	//TES3 => Morrowind
	if(section_name == "TES3") {
		std::println(std::cout, "[info]Using tes3 file format\n");
		record_header_to_ignore = 8;
		size_field_size = 4;
	} else if(section_name == "TES4") {
		std::println(std::cout, "[info]Using tes4 file format\n");
		record_header_to_ignore = 16;
		size_field_size = 2;
	} else {
		std::println(std::cerr, "[warning]Unrecognized file format {}\n", section_name);
		return std::nullopt;
	}


	u_int32_t length_val = 0;
	file >> length_val;

	//ignore the rest of the data
	file.seekg(record_header_to_ignore, std::ios_base::cur);

	int64_t length = length_val;
	std::vector<std::string> dependencies;
	while(length > 0) {
		file.read(section_name.data(), 4);

		u_int32_t subsection_length = 0;
		file.read(reinterpret_cast<char *>(&subsection_length), size_field_size);

		length -= 8 + subsection_length;
		if(section_name == "MAST") {
			std::string &dependency = dependencies.emplace_back();
			dependency.reserve(subsection_length + 1);
			dependency[subsection_length] = '\0';
			file.read(dependency.data(), subsection_length);
		} else {
			file.seekg(subsection_length, std::ios_base::cur);
		}
	}
	return dependencies;
}
