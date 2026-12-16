#pragma  once
#include <cstdlib>
#include <filesystem>
#include <unistd.h>
#include <sys/types.h>
#include <pwd.h>

inline std::filesystem::path get_home() {
	const char *homedir = std::getenv("HOME");
	if (homedir == nullptr) {
		homedir = getpwuid(getuid())->pw_dir;
	}
	return homedir;
}
