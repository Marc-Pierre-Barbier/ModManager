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
    bool has_fomod_sibling;
};

mods_mod_detail mods_mod_details(const int appid, int modId) ;

/**
 * @brief update the mods ids and return the mods in order
 *
 * @return GList of char containing the name of the mod folder in order
 */
[[nodiscard]] std::vector<std::filesystem::path> mods_list(int appid);

/**
 * @brief Change the mod order by swaping two mod
 *
 * @param appid the game
 * index of the mod in the mod list.
 * @param modId
 * @param modId2
 */
[[nodiscard]] bool mods_swap_place(int appid, int modId, int modId2);

/**
 * @brief Add a mod to the folder defined in main.h
 *
 * @param filePath path to the mod file
 * @param appId game for which the mod is destined to be used with.
 */
[[nodiscard]] bool mods_add_mod(std::filesystem::path filePath, int appId);

[[nodiscard]] bool mods_enable_mod(int appid, int modId);
[[nodiscard]] bool mods_disable_mod(int appid, int modId);
[[nodiscard]] bool mods_remove_mod(int appid, int modId);
[[nodiscard]] std::filesystem::path mods_get_mods_folder(int appid);
[[nodiscard]] std::optional<std::filesystem::path> mods_get_mod_folder(int appid, int mod_id);
[[nodiscard]] bool mods_is_mod_installed(int appid, int mod_id);

