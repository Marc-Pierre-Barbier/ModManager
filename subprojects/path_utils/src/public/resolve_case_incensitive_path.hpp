#pragma once
#include <filesystem>
#include <optional>

std::optional<std::filesystem::path> resolve_case_incensitive_path(std::filesystem::path case_insensitive_path, std::filesystem::path refrence_dir = "/");