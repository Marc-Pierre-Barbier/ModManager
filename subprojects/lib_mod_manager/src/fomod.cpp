#include <cassert>
#include <resolve_case_incensitive_path.hpp>
#include "mods.hpp"
#include "steam.hpp"

#include <algorithm>
#include <vector>
#include <sys/stat.h>

#include <fomod.hpp>
#include "fomodTypes.hpp"


static bool priority_cmp(const FOModFile &a, const FOModFile &b) {
	return a.priority < b.priority;
}

void fomod_execute_file_operations(std::vector<FOModFile> &pending_file_operations, const int mod_id, const int appid) {
	const int gameId = steam_game_id_from_app_id(appid);
	auto mods = mods_list(appid);

	auto mods_folder = mods_get_mods_folder(appid);
	auto source_mod_folder = mods_get_mod_folder(appid, mod_id);
	auto destination_folder = mods_folder / (mods[mod_id].string() + "__FOMOD") / GAMES_MOD_TARGET[gameId];

	std::filesystem::create_directories(destination_folder);
	//priority higher a less important and should be processed first.
	//table sort to keep the original order if priority match
	std::stable_sort(pending_file_operations.begin(), pending_file_operations.end(), priority_cmp);

	for(auto &file : pending_file_operations) {
		//TODO: support destination
		//not using link since priority is made to override files and link is annoying to deal with when overriding files.

		auto source = resolve_case_incensitive_path(file.source, source_mod_folder.value());
		auto destination = destination_folder / file.destination;
		std::filesystem::create_directories(destination.parent_path());
		assert(std::filesystem::exists(*source));
		if(file.isFolder) {
			std::filesystem::create_directories(destination);
			std::filesystem::copy(*source, destination, std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing);
		} else {
			std::filesystem::copy_file(*source, destination, std::filesystem::copy_options::overwrite_existing);
		}
	}
}

void fomod_process_cond_files(const FOMod &fomod, const std::vector<FOModFlag> &flag_list, std::vector<FOModFile> &pending_file_operations) {
	for(const auto &cond_file : fomod.cond_files) {
		bool are_all_flags_valid = true;

		//checking if all flags are valid
		for(auto &flag : cond_file.required_flags) {
			//not sure of this implementation
			auto it = std::ranges::find_if(flag_list.begin(), flag_list.end(), [flag](const FOModFlag &a){
				return a.name == flag.name && a.name == flag.name;
			});

			if(it == flag_list.end()) {
				are_all_flags_valid = false;
				break;
			}
		}

		if(are_all_flags_valid) {
			for(auto &file : cond_file.files) {
				pending_file_operations.push_back(file);
			}
		}
	}
}
