#pragma once
#include <filesystem>

bool is_whiteout(const std::filesystem::path &path);
void whiteout(const std::filesystem::path &relative_path);