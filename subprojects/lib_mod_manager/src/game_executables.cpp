#include <sys/stat.h>

#include <game_executables.hpp>
#include <steam.hpp>
#include "constants.hpp"
#include "file.hpp"
#include <mods.hpp>
#include <fstream>

static bool find_all_executables(const std::filesystem::path &directory, std::vector<std::filesystem::path> &executables) {
	if(!std::filesystem::exists(directory)) {
		return false;
	}

	for(auto dir : std::filesystem::recursive_directory_iterator(directory)) {
		auto filepath = dir.path();
		if(dir.is_directory()){
			continue;
		}

		if(filepath.extension() == ".exe") {
			executables.push_back(std::filesystem::relative(filepath, directory));
		}
	}
	return true;
}

std::optional<std::vector<std::filesystem::path>> list_game_executables(int appid) {
	auto mod_folder = mods_get_mods_folder(appid);

	auto game_folder = steam_get_game_folder_path(appid);
	if(!game_folder.has_value())
		return std::nullopt;

	std::vector<std::filesystem::path> executables;
	if(!find_all_executables(*game_folder, executables)) {
		return std::nullopt;
	}

	auto mods = mods_list(appid);
	for(auto mod_name : mods) {
		auto mod_path = mod_folder / mod_name;
		auto mod_flag = mod_path / INSTALLED_FLAG_FILE;

		//if the mod is not marked to be deployed then skip
		if(!std::filesystem::exists(mod_flag)) {
			continue;
		}

		//find all executable
		if(!find_all_executables(mod_path, executables)) {
			continue;
		}
	}
	return executables;
}

bool set_game_executable(int appid, const std::filesystem::path &executable) {
	auto exec_flag = get_home() / MODLIB_WORKING_DIR / SETTINGS_FOLDER_NAME / std::to_string(appid) / GAME_EXECUTABLE_FLAG_FILE;
	std::filesystem::create_directories(exec_flag.parent_path());
	std::ofstream file(exec_flag, std::ios_base::trunc);
	file << executable.string();
	return true; // TODO: safety
}

std::optional<std::string> get_game_executable(int appid) {
	auto executable_flag_file = get_home() / MODLIB_WORKING_DIR / SETTINGS_FOLDER_NAME / std::to_string(appid) / GAME_EXECUTABLE_FLAG_FILE;

	if(!std::filesystem::exists(executable_flag_file)) {
		return get_default_game_executable(appid);
	}

	std::ifstream flag_file(executable_flag_file);
	std::string line;
	getline(flag_file, line);
	return line;
}

std::optional<std::string> get_default_game_executable(int appid) {
	const int game_id = steam_game_id_from_app_id(appid);
	//unknown game
	if(game_id == -1)
		return std::nullopt;
	return GAMES_EXECUTABLE[game_id].data();
}
