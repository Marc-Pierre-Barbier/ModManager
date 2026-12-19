#include <cassert>
#include <fstream>
#include <algorithm>
#include <iostream>

#include <file.hpp>
#include "mods.hpp"
#include "archives.hpp"
#include <resolve_case_incensitive_path.hpp>
#include <utility>

#include "constants.hpp"

#include "steam.hpp"

//known directories that goes in the data subfolder
constexpr std::array<std::string_view, 6> KNOWN_DATA_DIRECTORIES = {
	"mesh", "textures", "scripts", "skse", "interface", "shader"
};

struct Mod {
	int modId;
	std::filesystem::path path;
	std::string name;
};

[[nodiscard]] inline static std::optional<std::filesystem::path> mods_get_mod_install_fag_file(int appid, int mod_id) {
	auto path = mods_get_mod_folder(appid, mod_id);
	if(!path)
		return std::nullopt;
	return *path / INSTALLED_FLAG_FILE;
}

std::vector<std::filesystem::path> mods_list(int appid) {
	const auto mod_folder = mods_get_mods_folder(appid);

	std::vector<Mod> mods;

	for(auto dir: std::filesystem::directory_iterator(mod_folder)) {
		int modId = -1;
		//TODO: remove order file
		const auto mod_path = mod_folder / dir;
		const auto mod_order = mod_path / ORDER_FILE;

		//get current oder
		if(std::filesystem::exists(mod_order)) {
			std::ifstream order(mod_order);
			std::string line;
			getline(order, line);
			modId = atoi(line.c_str());
		}

		mods.emplace_back(
			modId,
			mod_path,
			dir.path().filename().string()
		);
	}

	std::ranges::sort(mods, [](const auto &a, const auto &b) {
		if(a.modId == -1) return false;
		if(b.modId == -1) return true;
		return a.modId < b.modId;
	});

	std::vector<std::filesystem::path> mod_names;

	for(size_t i = 0; i < mods.size(); i++) {
		auto &mod = mods[i];
		auto mod_order = mod.path / ORDER_FILE;
		mod_names.push_back(mod.name);

		//Update order on disk
		std::ofstream file(mod_order, std::ios_base::trunc);
		file << std::to_string(i);
	}

	return mod_names;
}


bool mods_swap_place(int appid, int modIdA, int modIdB) {
	auto home = get_home();
	auto mod_folder = mods_get_mods_folder(appid);

	auto list = mods_list(appid);

	if(std::cmp_greater(std::max(modIdA, modIdB), list.size())) {
		std::println(std::cerr, "Out of range modId\n");
		return false;
	}

	auto pathA = mod_folder / list[modIdA] / ORDER_FILE;
	auto pathB = mod_folder / list[modIdB] / ORDER_FILE;


	std::ofstream streamA(pathA, std::ios_base::trunc);
	std::ofstream streamB(pathB, std::ios_base::trunc);

	if(!streamA.is_open() || !streamA.is_open()) {
		std::println(std::cerr, "Error could not open order file\n");
		return false;
	}

	//swap ids
	streamA << modIdB;
	streamB << modIdA;
	return true;
}

mods_mod_detail mods_mod_details(const int appid, int modId) {
	auto mods = mods_list(appid);
	assert(std::cmp_greater(mods.size(), modId)); //TODO: error handling
	const auto &mod = mods[modId];

	auto mod_folder = mods_get_mods_folder(appid);
	//TODO: safety
	auto current_mod_path = *mods_get_mod_folder(appid, modId);

	auto fomod_relative_path = std::filesystem::path("fomod") / "moduleconfig.xml";

	auto current_mod_fomod_file = resolve_case_incensitive_path(fomod_relative_path, current_mod_path);
	auto fomod_mod_folder = mod_folder / (mod.string() + "__FOMOD");

	return {
		.is_present = std::filesystem::exists(current_mod_path),
		.is_fomod = current_mod_path.string().contains("_FOMOD"),
		.fomod_file = current_mod_fomod_file,
		.is_activated = mods_is_mod_installed(appid, modId),
		.has_fomod_sibling = std::filesystem::exists(fomod_mod_folder)
	};
}


bool mods_enable_mod(int appid, int modId) {
	auto mods = mods_list(appid);

	auto mod_folder = mods_get_mods_folder(appid);
	auto modFlag = mods_get_mod_install_fag_file(appid, modId); // TODO: proper error handling
	assert(modFlag.has_value());

	if(!std::filesystem::exists(mod_folder)) {
		// Log error => the mod simply doesn't exists
		// maybe return an std::expected in the future
		return false;
	}

	if(std::filesystem::exists(*modFlag)) {
		//mod already enabled
		return true;
	}

	//Create activated file
	std::ofstream flag(*modFlag, std::ios_base::trunc);
	return flag.is_open();
}

bool mods_disable_mod(int appid, int modId) {
	auto mods = mods_list(appid);
	if(modId < 0 || std::cmp_less_equal(mods.size(), modId)) {
		return false;
	}
	auto mod_folder = mods_get_mods_folder(appid);
	auto mod_flag = mods_get_mod_install_fag_file(appid, modId);
	assert(mod_flag.has_value()); //TODO: proper error hadling

	if(!std::filesystem::exists(mod_folder)) {
		//mod not found
		return false;
	}

	if(!std::filesystem::exists(*mod_flag)) {
		//mod already disabled
		return true;
	}

	if(!std::filesystem::remove(*mod_flag)) {
		//could not disable the mod
		return false;
	}

	return true;
}

bool mods_remove_mod(int appid, int modId) {
	auto folder = mods_get_mod_folder(appid, modId);
	if(!folder)
		return false;


	//TODO: add system trash support ?
	std::error_code err;
	return std::filesystem::remove_all(*folder, err) != -1ul;
}

std::filesystem::path mods_get_mods_folder(int appid) {
	return get_home() / MODLIB_WORKING_DIR / MOD_FOLDER_NAME / std::to_string(appid);
}

std::optional<std::filesystem::path> mods_get_mod_folder(int appid, int mod_id) {

	auto mods_folder = mods_get_mods_folder(appid);
	auto mods = mods_list(appid);

	if(std::cmp_less_equal(mods.size(), mod_id) && mod_id > 0) {
		std::println(std::cerr, "[warning]Mod not found\n");
		return std::nullopt;
	}
	auto mod = mods[mod_id];

	return mods_folder / mod;
}

static bool check_for_wrap(std::filesystem::path path, int appid) {
	const int gameId = steam_game_id_from_app_id(appid);

	auto data_dir = resolve_case_incensitive_path(GAMES_MOD_TARGET[gameId], path);
	if(data_dir.has_value())
	{
		return false; //is already properly wrapped
	}
	//just checking if there is a fomod folder is not enough, as info.xml is useless for us but is provided by mods like bodyslide
	auto fomod_module = resolve_case_incensitive_path(std::filesystem::path(GAMES_MOD_TARGET[gameId]) / "fomod" / "ModuleConfig.xml", path);
	if(fomod_module.has_value()) {
		return false; //doesn't need to be wrapped
	}

	for(auto file_entry : std::filesystem::directory_iterator(path)) {
		auto filename = file_entry.path().filename().string();
		const auto extension = file_entry.path().extension().string();

		std::ranges::transform(filename, filename.begin(), ::tolower);

		//These files are allways near the .exe, if we see them we assume we dont need to wrap the mod in a Data dir
		if(extension == ".dll" ||
			extension == "exe"
		) {
			return false;
		}
	}

	//default to wrap as it's what most mods expect
	return true;
}

static bool check_for_unwrap(std::filesystem::path path_file, int appid) {
	/* Some mods come with a single folder inside their archive these mods need to be unwraped */
	const int gameId = steam_game_id_from_app_id(appid);
	std::string target(GAMES_MOD_TARGET[gameId]);
	std::ranges::transform(target, target.begin(), ::tolower);

	std::filesystem::path last_dir;
	for(auto file_entry : std::filesystem::directory_iterator(path_file)) {
		if(!std::filesystem::is_directory(file_entry)) {
			continue;
		}
		if(!last_dir.empty()) {
			return false; //multiple directories found => cannot determine what to unwrap
		}
		last_dir = file_entry.path();

		auto filename = file_entry.path().filename().string();
		std::ranges::transform(filename, filename.begin(), ::tolower);
		for(auto dir : KNOWN_DATA_DIRECTORIES) {
			if(filename == dir) {
				return false; //need to be wrapped do not unwrap
			}
		}
		if(filename == "fomod" || filename == target || filename == "data") {
			return false; // everything we need is already here
		}
	}

	//There is only a single directory, it's not a known file that should be placed in SKSE.
	//There are many many many mods that would break with only this little amount of checks
	//We need to look into the unique folder
	for(auto file: std::filesystem::directory_iterator(last_dir)) {
		auto filename = file.path().filename();
		auto ext = filename.extension();
		auto result = std::ranges::find(KNOWN_DATA_DIRECTORIES, filename.string());
		if(result != KNOWN_DATA_DIRECTORIES.end() || filename == "fomod" || filename == target || filename == "data" || ext == ".esm" || ext == ".bsa"
		) {
			return true;
		}
	}

	//there is nothing or only files
	return false;
}

bool mods_add_mod(std::filesystem::path filePath, int appId) {
	if(!std::filesystem::exists(filePath)) {
		std::println(std::cerr, "[warning]File not found");
		return false;
	}

	auto config_folder = get_home() / MODLIB_WORKING_DIR;
	if(!std::filesystem::exists(config_folder) && !std::filesystem::create_directories(config_folder)) {
		std::println(std::cerr, "[warning]Could not create mod folder");
		return false;
	}

	auto archive_name = filePath.filename().string();

	auto filename = filePath.stem();

	auto outdir = config_folder / MOD_FOLDER_NAME / std::to_string(appId) / filename;
	if(!std::filesystem::create_directories(outdir)) {
		std::println(std::cerr, "[warning]Could not create output dir");
		return false;
	}

	std::println(std::cout, "[info]Unzipping mod, this process can be slow depending on your hardware");
	int return_value = archive_deflate(filePath, outdir);
	if(return_value != AR_ERR_OK) { //TODO: add more errors
		std::println(std::cout, "Error occured during decompression");
		return false;
	}

	auto tmp_dir = config_folder / MOD_FOLDER_NAME / std::to_string(appId) / "TMP";

	try {
		if(check_for_unwrap(outdir, appId)) { //TODO: test
			std::filesystem::rename(outdir, tmp_dir);
			std::filesystem::directory_iterator iterator(tmp_dir);
			for(auto entry: iterator) {
				if(!entry.is_directory()) {
					continue;
				}
				auto wrapper_file = tmp_dir / entry.path().filename();
				std::filesystem::rename(wrapper_file, outdir);
				break;
			}
		}

		//if we have know data files/directories at the root then we need to wrap into a Data directory
		if(check_for_wrap(outdir, appId)) { //TODO: test
			auto wraped_outdir = outdir / "data";
			std::filesystem::rename(outdir, tmp_dir);
			std::filesystem::create_directories(outdir);
			std::filesystem::rename(tmp_dir, wraped_outdir);
		}
	} catch(std::exception&) {
		//cleanup after failure
		std::println(std::cerr, "[error]Error triggered during the wrap process");
		std::filesystem::remove_all(outdir);

		if(std::filesystem::exists(tmp_dir)) {
			if(!std::filesystem::remove_all(tmp_dir)) {
				std::println(std::cerr, "[error]Could not delete tmp dir");
			}
		}

		return false;
	}

	if(std::filesystem::exists(tmp_dir)) {
		if(!std::filesystem::remove_all(tmp_dir)) {
			std::println(std::cerr, "[warning]Could not delete tmp dir");
		}
	}

	std::println(std::cout, "[info] Mod added {}", filePath.stem().string());
	return true;
}

[[nodiscard]] bool mods_is_mod_installed(int appid, int mod_id) {
	auto flag = mods_get_mod_install_fag_file(appid, mod_id);
	if(!flag)
		return false;
	return std::filesystem::exists(*flag);
}
