#pragma once
#include <filesystem>
#include <vector>
#include <optional>

//This file manager the load order of mods.
// the current solution is using ORDER_FILE to store a number corresponding to the mod
// this might be sub-optimal but at least it will work just fine

//TODO: maybe return an std::expected in the future to manage errors

struct mods_mod_detail {
    bool is_present; //set to false if mod_name or appid is invalid
    bool is_fomod;
    std::optional<std::filesystem::path> fomod_file;
    bool is_activated;
    std::optional<std::filesystem::path> fomod_sibling;
	std::filesystem::path directory;
	int id;
	int appid;
};

[[nodiscard]] std::vector<mods_mod_detail> mods_list(int appid);
[[nodiscard]] bool mods_mod_up(const mods_mod_detail &mod);
[[nodiscard]] bool mods_mod_down(const mods_mod_detail &mod);
[[nodiscard]] bool mods_swap_place(const mods_mod_detail &modA, const mods_mod_detail &modB);
[[nodiscard]] bool mods_add_mod(std::filesystem::path filePath, int appId);
[[nodiscard]] bool mods_enable_mod(const mods_mod_detail &mod);
[[nodiscard]] bool mods_disable_mod(const mods_mod_detail &mod);
[[nodiscard]] bool mods_remove_mod(const mods_mod_detail &mod);
[[nodiscard]] std::filesystem::path mods_get_mods_folder(int appid);

