#pragma once
#include <filesystem>
#include <vector>

[[nodiscard]]std::optional<std::vector<std::filesystem::path>> list_game_executables(int appid);
[[nodiscard]]bool set_game_executable(int appid, const std::filesystem::path &executable);
[[nodiscard]]std::optional<std::string> get_game_executable(int appid);
[[nodiscard]]std::optional<std::string> get_default_game_executable(int appid);
