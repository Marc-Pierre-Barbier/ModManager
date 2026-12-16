#pragma once
#include <optional>
#include <vector>
#include <string>
#include <filesystem>

struct order_plugin_entry {
    bool activated;
    std::string filename;
};

/**
 * @brief find all plugins in the data folder of the game
 * @param appid the appid of the game
 * @param order a pointer to a null Glist *. in which there will be the list of esm files.
 */
[[nodiscard]] std::optional<std::vector<std::string>> list_mods_plugins(int appid);

/**
 * @brief fetch the load order of the game it might be null if setLoadOrder was never called.
 * @param appid the appid of the game
 * @param order a pointer to a null Glist *. in which there will be the list of order_mod_entry_t.
 */
[[nodiscard]] std::optional<std::vector<order_plugin_entry>> order_get_load_order(int appid);

/**
 * @brief change the plugin load order of the game
 * @param appid the appid of the game
 * @param loadOrder the load order a Glist of order_plugin_entry_t
 */
[[nodiscard]] bool order_set_load_order(int appid, const std::vector<order_plugin_entry>& loadOrder);

/**
 * @brief List all dependencies for a esm mod.
 * @param esmPath path to the esm file
 * @param dependencies a pointer to a null Glist *. in which there will be the list of esm files.
 * free it using g_list_free_full(dependencies, free);
 */
[[nodiscard]] std::optional<std::vector<std::string>> order_get_mod_dependencies(const std::filesystem::path &esm_path);
