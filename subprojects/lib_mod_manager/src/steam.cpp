#include "public/steam.hpp"
#include "public/file.hpp"

#include <fstream>
#include <print>
#include <iostream>

constexpr int UNKNOWN_FIELD = std::numeric_limits<int>::max();

enum FieldIds { FIELD_PATH, FIELD_LABEL, FIELD_CONTENT_ID, FIELD_TOTAL_SIZE, FIELD_CLEAN_BYTES, FIELD_CORRUPTION, FIELD_APPS, FIELD_TIME_LAST_UPD };

// relative to the home directory unless it starts with a /
static constexpr std::array<std::string_view, 4> steamLibraries = {
	".local/share/Steam",
	".steam/root/",
	".steam/steam/",
	//flatpack steam.
	".var/app/com.valvesoftware.Steam/.local/share/Steam"
};

static constexpr int get_filed_id(const std::string_view &field) {
	if(field == "path") {
		return FIELD_PATH;
	} else if(field == "label") {
		return FIELD_LABEL;
	} else if(field == "contentid") {
		return FIELD_CONTENT_ID;
	} else if(field == "totalsize") {
		return FIELD_TOTAL_SIZE;
	} else if(field == "update_clean_bytes_tally") {
		return FIELD_CLEAN_BYTES;
	} else if(field == "time_last_update_corruption") {
		return FIELD_CORRUPTION;
	} else if(field == "apps") {
		return FIELD_APPS;
	} else if(field == "time_last_update_verified") {
		return FIELD_TIME_LAST_UPD;
	} else {
		std::println(std::cerr, "Unknown field in VDF: {}", field.data());
		return UNKNOWN_FIELD;
	}
}

static std::unique_ptr<std::vector<SteamLibrary>> parse_vdf(const std::filesystem::path &file_path) {
	auto libraries = std::make_unique<std::vector<SteamLibrary>>();
	std::string line;
	std::ifstream stream(file_path);

	bool in_quotes = false;

	//skip the "libraryfolders" label & the first opening brace
	getline(stream, line);
	getline(stream, line);


	//can support up to 1024 char in quotes;
	int brace_depth = 0;
	bool is_app_id = true;
	std::stringstream buffer;
	int next_field_to_fill = -1;

	while (getline(stream, line)) {
		for(char c : line) {
			switch (c) {
			case '"':
				if(brace_depth == 0) {
					//this is a library id so we don't care.
					buffer.str("");
					break;
				}
				//actual data
				if(in_quotes) {
					in_quotes = false;
					std::string value = buffer.str();
					if(next_field_to_fill == -1) {
						next_field_to_fill = get_filed_id(value.c_str());
					} else {
						SteamLibrary &library = libraries->back();
						switch (next_field_to_fill) {
						case FIELD_PATH:
							library.enabled = std::filesystem::exists(value);
							library.path = value;
							break;
						case FIELD_LABEL:
							library.label = value;
							break;
						case FIELD_CONTENT_ID:
							library.contentId = value;
							break;
						case FIELD_TOTAL_SIZE:
							library.totalSize = std::strtoul(value.c_str(), NULL, 0);
							break;
						case FIELD_CLEAN_BYTES:
							library.update_clean_bytes_tally = value;
							break;
						case FIELD_CORRUPTION:
							library.time_last_update_corruption = value;
							break;
						case FIELD_APPS:
							if(is_app_id) {
								unsigned int appid = std::strtoul(value.c_str(), NULL, 10);
								library.apps.emplace_back().appid = appid;
							} else {
								library.apps.back().update = std::strtoul(value.c_str(), NULL, 10);
							}
							is_app_id = !is_app_id;
							break;
						case FIELD_TIME_LAST_UPD:
							//we don't use it
							break;
						default:
							print(std::cerr, "[warning]Discarding value from unknown field");
						}
						//field apps is using braces so the syntax is different
						if(next_field_to_fill != FIELD_APPS)next_field_to_fill = -1;
					}
				} else {
					in_quotes = true;
				}
				buffer.str("");
				break;
			case '{':
				brace_depth++;
				if(brace_depth == 1)
					libraries->emplace_back();
				break;
			case '}':
				if(in_quotes) {
					print(std::cerr, "[warning]Syntax error in VDF\n");
					return nullptr;
				}
				if(next_field_to_fill == FIELD_APPS) {
					next_field_to_fill = -1;
				}
				brace_depth--;
				break;

			default:
				if(in_quotes) {
					buffer << c;
				}
			}
		}
	}

	return libraries;
}

std::optional<std::unordered_map<int, std::filesystem::path> *>  steam_search_games() {
	static std::unordered_map<int, std::filesystem::path> table;
	if(!table.empty()) {
		return &table;
	}

	std::unique_ptr<std::vector<SteamLibrary>> libraries = NULL;

	std::filesystem::path path = get_home();
	for(unsigned long i = 0; i < steamLibraries.size(); i++) {
		auto game_path = path / steamLibraries[i] / "steamapps/libraryfolders.vdf";
		if (std::filesystem::exists(game_path)) {
			libraries = parse_vdf(game_path);
			if(libraries && !libraries->empty()) {
				break;
			}
		}
	}

	if(!libraries) {
		return std::nullopt;
	}

	//fill the table
	for(auto &library : *libraries) {
		if(!library.enabled)
			continue;
		for(auto &app : library.apps) {
			const int game_id = steam_game_id_from_app_id(app.appid);
			if(game_id >= 0) {
				table.emplace(game_id, library.path);
			}
		}
	}
	return &table;
}


int steam_game_id_from_app_id(u_int32_t appid) {
	for(unsigned long k = 0; k < GAMES_APPIDS.size(); k++) {
		if(appid == GAMES_APPIDS[k]) {
			return k;
		}
	}
	return -1;
}

int steam_parseAppId(const std::string_view &app_id_str) {
	auto gamepath = steam_search_games();
	if(!gamepath.has_value()) {
		return -1;
	}

	char * strtoulSentinel;
	//strtoul set EINVAL(after C99) if the string is invalid
	unsigned long appid = std::strtoul(app_id_str.data(), &strtoulSentinel, 10);
	if(errno == EINVAL || strtoulSentinel == app_id_str) {
		print(std::cerr, "[warning]Appid has to be a valid number\n");
		return -1;
	}

	int gameId = steam_game_id_from_app_id((int)appid);
	if(gameId < 0) {
		print(std::cerr, "[warning]Game is not compatible\n");
		return -1;
	}

	if(!gamepath.value()->contains(gameId)) {
		print(std::cerr, "[warning]Game not found\n");
		return -1;
	}

	//no valid appid goes far enough to justify long
	return static_cast<int>(appid);
}

std::optional<std::filesystem::path> steam_get_game_folder_path(int appid) {
	auto gamePaths = steam_search_games();
	if(!gamePaths.has_value()) {
		print(std::cerr, "[warning]Steam not found");
		return std::nullopt;
	}

	int gameId = steam_game_id_from_app_id(appid);
	if(gameId < 0 ) {
		print(std::cerr, "[warning]invalid appid");
		return std::nullopt;
	}

	std::filesystem::path path;
	try {
		path = gamePaths.value()->at(gameId);
	} catch(std::out_of_range &) {
		print(std::cerr, "[warning]game not found\n");
		return std::nullopt;
	}

	if(!std::filesystem::exists(path)) {
		print(std::cerr, "[warning]game folder doesn't exists anymore");
		return std::nullopt;
	}

	auto game_folder = path / "steamapps/common" / GAMES_NAMES[gameId];

	if(!std::filesystem::exists(game_folder)) {
		return std::nullopt;
	}

	return game_folder;
}
