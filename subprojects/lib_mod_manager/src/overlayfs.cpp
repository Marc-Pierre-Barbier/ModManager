#include "overlayfs.hpp"
#include <print>
#include <iostream>

namespace fs = std::filesystem;

OverlayErrors overlay_mount(const std::vector<fs::path> &sources, const fs::path &dest, const fs::path &upperdir, const fs::path &workdir) {
	std::string lower_dirs;

	for(auto &source : sources) {
		lower_dirs += ":" + source.string();
	}

	if(!lower_dirs.empty()) { //remove the first :
		lower_dirs.erase(0, 1);
	}

	std::string mount_data = "--lowerdirs=\"" + lower_dirs + "\" --upperdir=\"" + upperdir.string() + "\" --workdir=\"" + workdir.string() + "\"";
	std::string full_command = "modfs " + mount_data + " " + dest.string();

	OverlayErrors result = OverlayErrors::SUCCESS;

	if(system("which modfs") == 0) {
		std::println(std::cout, "[info] mounting {}", full_command);
		int return_value = system(full_command.c_str());
		if(return_value != 0) {
			result = OverlayErrors::FAILURE;
		}
	} else {
		result = OverlayErrors::NOT_INSTALLED;
	}
	return result;
}
