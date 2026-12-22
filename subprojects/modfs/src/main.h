#pragma once
#include <filesystem>

struct filesystem_options {
	const char *upperdir;
	const char *lowerdirs;
	const char *workdir;
	const char *contents;
	int show_help;
};

extern filesystem_options options;

constexpr char delimiter = ':';

static constexpr bool is_path_in_upper(const std::filesystem::path &path) {
	return std::filesystem::absolute(std::filesystem::canonical(path)).string().contains(std::filesystem::absolute(std::filesystem::canonical(options.upperdir)).string());
}

int recurse_mkdir(const std::filesystem::path &fspath, const std::filesystem::path &reference_path, mode_t mode);