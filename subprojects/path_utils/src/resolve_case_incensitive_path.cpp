#include "resolve_case_incensitive_path.hpp"

#include <vector>
#include <algorithm>

namespace fs = std::filesystem;

std::optional<std::filesystem::path> resolve_case_incensitive_path(std::filesystem::path case_insensitive_path, std::filesystem::path refrence_dir) {
	//improve performance vastly on case folded fs
	if(std::filesystem::exists(refrence_dir / case_insensitive_path)) {
		return refrence_dir / case_insensitive_path;
	}

	std::vector<std::string> path;
	fs::path badpath = case_insensitive_path;
	while(!badpath.empty() && badpath != "/" && badpath != ".") { //fail in precense of tailing sperators
		auto name = badpath.filename();
		if(!name.empty()) //handle tailing sperators
			path.push_back(name);
		badpath = badpath.parent_path();
	}

	while(!path.empty()) {
		std::string filename = *path.rbegin();
		transform(filename.begin(), filename.end(), filename.begin(), ::tolower);
		path.pop_back();

		bool found = false;
		for(auto entry : fs::directory_iterator(refrence_dir)) {
			const auto on_disk_name = entry.path().filename().string();
			std::string on_disk_name_lower = on_disk_name;
			transform(on_disk_name_lower.begin(), on_disk_name_lower.end(), on_disk_name_lower.begin(), ::tolower);

			if(filename == on_disk_name_lower) {
				refrence_dir /= on_disk_name;
				found = true;
				break;
			}
		}

		if(!found) {
			return std::nullopt;
		}
	}

	return refrence_dir;
}
