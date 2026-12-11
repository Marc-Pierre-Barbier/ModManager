#include <algorithm>
#include <filesystem>
#include <iostream>
#include <ranges>
#include <steam.h>
#include <deploy.hpp>
#include <vector>
#include <cstdlib>
extern "C" {
	#include <game_executables.h>
}

//This is ugly i dont like it
//TODO: clean

std::filesystem::path replace_path_at_common(const std::filesystem::path &path, const std::filesystem::path &new_root) {
	auto common_loc = std::ranges::find_if(path, [](std::filesystem::path entry) {
		return entry.string() == "common";
	});

	//i hate this but it works so i won't touch it
	common_loc++;
	common_loc++;

	std::filesystem::path new_path = new_root;
	for(auto it = common_loc; it != path.end(); it++) {
		new_path /= *it;
	}
	return new_path;
}

int main(int argc, char **argv) {
	std::vector<std::string> args(argv, argv+argc);
	auto appid_string = std::ranges::find_if(args, [](std::string arg) {
		return arg.contains("AppId=");
	});

	if(appid_string == args.end()) {
		std::println(std::cerr, "[MOD_MANAGER] This is not steam, We are expecting to see AppId=VALUE in the args");
		return EXIT_FAILURE;
	}

	//we know it's there no need to check
	auto index = appid_string->find('=');
	auto appid = std::strtoul(appid_string->c_str() + index, nullptr, 10);

	auto arg_it = std::ranges::find_if(args, [](std::string arg) {
		return arg == "waitforexitandrun";
	})++; //take the very next one

	if(arg_it == args.end()) {
		//TODO: error
		return EXIT_FAILURE;
	}

	if(*arg_it == std::string_view("--")) {
		//TODO: error
		//native game
		return EXIT_FAILURE;
	}

	const auto bis_deployed = is_deployed(appid);
	if(!bis_deployed) {
		//TOOD: error message
		return EXIT_FAILURE;
	}

	std::filesystem::path steam_game_path = arg_it->data();
	auto target = get_deploy_target(appid);

	//no auto memory management
	auto game_executable_c = get_game_executable(appid);
	std::string game_executable = game_executable_c;
	free(game_executable_c);

	auto new_path = replace_path_at_common(steam_game_path, target);
	new_path.replace_filename(game_executable);

	std::vector<const char *> child_args;
	child_args.reserve(args.size() + 1); //add 1 for the nullptr terminator
	//fill it with c_str pointers, memory is still owned by args
	std::ranges::for_each(args, [&](auto e){child_args.push_back(e.c_str());});

	std::println(std::cout, "[MOD_MANAGER] Edited game args: {}", child_args);
	std::println(std::cout, "[MOD_MANAGER] Current deployment status: {}", *bis_deployed);

	if(!bis_deployed) {
		std::print(std::cout, "[MOD_MANAGER] Requesting deployment");
		const auto error = deploy(appid);
		switch (error) {
			case DeploymentErrors::BUG:
				std::println(std::cerr, "[MOD_MANAGER] An unknown error occured, please report the issue");
				break;
			case DeploymentErrors::CANNOT_MOUNT:
				std::println(std::cerr, "[MOD_MANAGER] Failed to mount the overlay filesystem");
				break;
			case DeploymentErrors::CANNOT_SYM_COPY:
				std::println(std::cerr, "[MOD_MANAGER] Failed to crate the virtual game folder");
				break;
			case DeploymentErrors::MODFS_NOT_INSTALLED:
				std::println(std::cerr, "[MOD_MANAGER] ModFS is not installed");
				break;
			case DeploymentErrors::GAME_NOT_FOUND:
				std::println(std::cerr, "[MOD_MANAGER] Failed to find the game, please report this issue");
				break;
			case DeploymentErrors::INVALID_APPID:
				std::println(std::cerr, "[MOD_MANAGER] The game is not supported");
				break;
			case DeploymentErrors::OK:
				std::println(std::cerr, "[MOD_MANAGER] Starting game");
				break;
		}
		if(error != DeploymentErrors::OK) {
			return EXIT_FAILURE;
		}
	}
	auto prog = child_args.erase(child_args.begin());
	child_args.push_back(nullptr); //delimited for execv*
	// yes this cast discard const, but this is the last call of the program
	return execv(*prog, const_cast<char * const*>(child_args.data()));
}
