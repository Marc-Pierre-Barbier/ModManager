#include <optional>

#include <stdio.h>
#include <stdlib.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "constants.hpp"
#include "file.hpp"
#include "mods.hpp"
#include <steam.hpp>
#include "overlayfs.hpp"
#include "deploy.hpp"

#include <string>
#include <vector>
#include <filesystem>
#include <iostream>

namespace fs = std::filesystem;

std::optional<bool> is_deployed(int appid) {
	auto path = get_deploy_target(appid);
	pid_t pid = fork();
	if(pid == -1) {
		std::println(std::cerr, "[error]Failed to fork");
	}

	if(pid == 0) {
		execl("/usr/bin/fuser", "fuser", "-M", path.c_str(), NULL);
		exit(EIO);
	} else {
		int value;
		waitpid(pid, &value, 0);
		if(value == EIO) {
			return std::nullopt;;
		} else if(value == 0) {
			return true;
		} else {
			return false;
		}
	}

	return std::nullopt;
}

bool undeploy(int appid) {
	auto appid_str = std::to_string(appid);
	fs::path path = fs::temp_directory_path() / MODLIB_NAME / appid_str;

	pid_t pid = fork();
	if(pid == -1) {
		std::println(std::cerr, "[error]Failed to fork");
		return false;
	}
	if(pid == 0) {
		//lazy unmount for more reliability
		execl("/usr/bin/fusermount", "fusermount", "-uz", path.c_str(), NULL);
		std::println(std::cerr, "[error]failed to run fusermount");
	}

	int value;
	waitpid(pid, &value, 0);
	if(value == 0)
		return true;
	return false;
}

static std::vector<std::filesystem::path> list_overlay_dirs(const int appid, fs::path game_folder) {
	fs::path mod_folder = mods_get_mods_folder(appid);

	auto mods = mods_list(appid);
	//probably over allocating but this doesn't matter that much
	// +2 since we add the game folder
	std::vector<std::filesystem::path> mods_to_install;
	mods_to_install.reserve(mods.size() + 1);

	auto iterator = mods;
	for(auto mod = mods.rbegin(); mod != mods.rend(); mod++) {
		//if the mod is not marked to be deployed then don't
		if(!fs::exists(mod->directory / INSTALLED_FLAG_FILE)) {
			continue;
		}

		//this is made to leave the first case empty so i can put lowerdir in it before feeding it to g_strjoinv
		mods_to_install.push_back(mod->directory);
	}

	//const char * data = "lowerdir=gameFolder,gameFolder2,gameFolder3..."
	mods_to_install.push_back(game_folder);

	return mods_to_install;
}

fs::path get_deploy_target(int appid) {
	return fs::temp_directory_path() / MODLIB_NAME / std::to_string(appid);
}

std::filesystem::path get_upper_dir(int appid) {
	return get_home() / MODLIB_WORKING_DIR / GAME_UPPER_DIR_NAME / std::to_string(appid);
}

static std::filesystem::path get_work_dir(int appid) {
	return get_home() / MODLIB_WORKING_DIR / GAME_WORK_DIR_NAME / std::to_string(appid);
}

DeploymentErrors deploy(int appid) {
	auto game_folder =  steam_get_game_folder_path(appid);
	if(!game_folder.has_value()) {
		return DeploymentErrors::GAME_NOT_FOUND;
	}

	auto overlay_dirs = list_overlay_dirs(appid, *game_folder);
	auto game_upper_dir = get_upper_dir(appid);
	auto work_dir = get_work_dir(appid);

	if(!fs::exists(game_upper_dir))
		fs::create_directories(game_upper_dir);

	if(!fs::exists(work_dir))
		fs::create_directories(work_dir);

	//discard the nodiscard as an unmounted fs will return an error, and in our case it's fine
	(void) undeploy(appid);
	auto mount = fs::temp_directory_path() / MODLIB_NAME / std::to_string(appid);
	fs::create_directories(mount);

	OverlayErrors status = overlay_mount(overlay_dirs, mount, game_upper_dir, work_dir);

	switch(status) {
	case OverlayErrors::SUCCESS:
		return DeploymentErrors::OK;
	case OverlayErrors::FAILURE:
		std::println(std::cerr, "[warning]Mount failure");
		return DeploymentErrors::CANNOT_MOUNT;
	case OverlayErrors::NOT_INSTALLED:
		std::println(std::cerr, "[warning]Modfs is missing");
		return DeploymentErrors::MODFS_NOT_INSTALLED;
	default:
		return DeploymentErrors::BUG;
	}
}
