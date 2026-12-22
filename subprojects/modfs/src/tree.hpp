#include <optional>
#include <filesystem>
#include <unordered_set>

std::optional<std::filesystem::path> fetch(const std::filesystem::path& relative);
std::optional<std::unordered_set<std::string>> list_dir(const std::filesystem::path &relative);
