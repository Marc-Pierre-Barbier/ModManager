#pragma once
#include <filesystem>
#include <stddef.h>
#include <vector>
#include <sys/types.h>
#include <unistd.h>
#include <string_view>
#include <unordered_map>
#include <optional>
#include <array>

struct SteamApp {
	unsigned int appid;
	unsigned int update;
};

struct SteamLibrary {
	std::string path;
	std::string label;
	std::string contentId;
	unsigned long totalSize;
	std::string update_clean_bytes_tally;
	std::string time_last_update_corruption;
	std::vector<SteamApp> apps;
	bool enabled;
};

//This variable allows me to sync all tables sizes
constexpr uint8_t GAME_SUPPORTED_COUNT = 7;

//sorted by appid, most of this data was aquired through old youtube modding tutorial and steamdb.info
static constexpr std::array<u_int32_t, GAME_SUPPORTED_COUNT> GAMES_APPIDS = {
	489830,
	377160,
	72850,
	22380,
	22370,
	22330,
//	22320,
	22300
};

//the name of the game in the steamapps/common folder
static constexpr std::array<std::string_view, GAME_SUPPORTED_COUNT> GAMES_NAMES = {
	"Skyrim Special Edition",
	"Fallout 4",
	"skyrim",
	"Fallout New Vegas",
	"Fallout 3 goty",
	"Oblivion",
//	"Morrowind",
	"Fallout 3"
};

//should probably be done programically
static constexpr std::array<std::string_view, GAME_SUPPORTED_COUNT> GAMES_PREFIX_DIR = {
	"steamapps/compatdata/489830/pfx/",
	"steamapps/compatdata/377160/pfx/",
	"steamapps/compatdata/72850/pfx/",
	"steamapps/compatdata/22380/pfx/",
	"steamapps/compatdata/22370/pfx/",
	"steamapps/compatdata/22330/pfx/",
	"steamapps/compatdata/22300/pfx/"
};

static constexpr std::array<std::string_view, GAME_SUPPORTED_COUNT> GAMES_PLUGINS_FILE = {
	"drive_c/users/steamuser/AppData/Local/Skyrim Special Edition/Plugins.txt",
	"drive_c/users/steamuser/AppData/Local/Fallout 4/Plugins.txt", //Filled in assuming game name is identical and plugins is Plugins.txt
	"drive_c/users/steamuser/AppData/Local/skyrim/Plugins.txt", //Filled in assuming game name is identical and plugins is Plugins.txt
	"drive_c/users/steamuser/AppData/Local/FalloutNV/plugins.txt",
	"drive_c/users/steamuser/AppData/Local/Fallout 3/Plugins.txt", //Filled in assuming game name is identical and plugins is Plugins.txt
	"drive_c/users/steamuser/AppData/Local/Oblivion/Plugins.txt",
	//"steamapps/common/Morrowind/Morrowind.ini" Morrowind doesn't use Plugins.txt but Morrowind.ini the format is completely different. and is located within the game folder
	"drive_c/users/steamuser/AppData/Local/Fallout 3/Plugins.txt" //Filled in assuming game name is identical and plugins is Plugins.txt
};

//the directory in which mods will be installed.
//TODO: allow to override this so we can install skse/obse through the manager
static constexpr std::array<std::string_view, GAME_SUPPORTED_COUNT> GAMES_MOD_TARGET = {
	"Data",
	"Data",
	"Data",
	"Data",
	"Data",
	"Data",
//	"Data Files",
	"Data"
};

/*
static constexpr std::array<std::string_view, GAME_SUPPORTED_COUNT> GAMES_SCRIPT_EXTENDER_EXECUTABLE = {
	"skse64_loader.exe",
	"f4se_loader.exe",
	"skse_loader.exe",
	"nvse_loader.exe", //while it does have a steam_loader if the game has the 4gb patch it is required to use the exe.
	"fose_loader.exe",
	"obse_loader.exe", //the executable is not required for steam as obse_steam_loader.dll can load it dynamically but using it allows us to not have to fiddle with WINE_DLL_OVERRIDES.
	NULL, //TODO
	"fose_loader.exe"
};
*/

//Set the default executable to launch if the player didn't set another.
static constexpr std::array<std::string_view, GAME_SUPPORTED_COUNT> GAMES_EXECUTABLE = {
	"SkyrimSE.exe",
	"Fallout4.exe",
	"TESV.exe",
	"FalloutNV.exe",
	"Fallout3.exe",
	"Oblivion.exe",
//	"Morrowind.exe",
	"Fallout3.exe"
};


static constexpr std::array<std::string_view, GAME_SUPPORTED_COUNT> GAMES_DEFAULT_ESM = {
	"Skyrim.esm",
	"",
	"",
	"",
	"",
	"",
//	"",
	""
};

/**
 * @brief list all installed games and the paths to the game's files
 * This method has a singleton so after the first execution it will not rescan for new games.
 */
std::optional<std::unordered_map<int, std::filesystem::path> *> steam_search_games();

/**
 * @brief search the index of the game inside GAMES_NAMES or GAMES_APPIDS
 *
 * @param appid
 * @return -1 in case of failure or the index of the game.
 */
int steam_game_id_from_app_id(u_int32_t appid);

/**
 * @brief Parse the steamId string
 *
 * @param appIdStr steamId string
 * @return int -1 if failures or an int containing the steamId
 */
int steam_parseAppId(const std::string_view &app_id_str);


/**
 * @brief Find the game folder
 */
std::optional<std::filesystem::path> steam_get_game_folder_path(int appid);
