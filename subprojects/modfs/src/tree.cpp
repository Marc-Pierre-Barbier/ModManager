#include <cassert>
#include <filesystem>
#include <ranges>
#include <string>
#include <algorithm>
#include <unordered_map>
#include <unordered_set>
#include <resolve_case_incensitive_path.hpp>
#include "main.h"
#include "whiteout.hpp"

struct node {
	std::filesystem::path on_disk_path; //empty for folders
	bool is_file;
	int inode = -1;
	std::optional<std::unordered_map<std::string, node>> childs = std::nullopt;
} cache_tree;

static constexpr inline std::string to_lower(const std::string& string) {
	auto output = string;
	std::ranges::transform(output, output.begin(), ::tolower);
	return output;
}

static inline void fill_node(node &tree, const std::filesystem::path &path) {
	if(tree.is_file || tree.childs.has_value()) { //already filled, lets not waste time
		return;
	}
	tree.childs.emplace();

	std::unordered_set<std::string> already_seen; //Todo: optimise, we don't need to store the strings only the hashes

	//TODO check upper and whiteout
	auto guess_upperdir = resolve_case_incensitive_path(path, options.upperdir);
	if(guess_upperdir) {
		for(auto entry : std::filesystem::directory_iterator(*guess_upperdir)) {
			auto key = to_lower(entry.path().filename().string());
			already_seen.emplace(key);
			if(is_whiteout(entry.path())) {
				continue;
			}
			node new_enty = {
				.on_disk_path = entry.path(),
				.is_file = !entry.is_directory()
			};
			tree.childs->emplace(key, new_enty);
		}
	}



	std::stringstream ss(options.lowerdirs);
	std::string lowerdir;
	while (getline(ss, lowerdir, delimiter)) {
		auto guessed_path = resolve_case_incensitive_path(path, lowerdir);
		if(!guessed_path || !std::filesystem::is_directory(*guessed_path))
			continue;

		if(is_whiteout(*guessed_path)) {
			continue;
		}

		for(auto entry : std::filesystem::directory_iterator(*guessed_path)) {
			auto key = to_lower(entry.path().filename().string());
			if(already_seen.contains(key)) {
				continue;
			}
			already_seen.emplace(key);
			node new_enty = {
				.on_disk_path = entry.path(),
				.is_file = !entry.is_directory()
			};
			tree.childs->emplace(key, new_enty);
		}
	}
}

static inline std::optional<const node * const> fill_nodes(const std::filesystem::path& path) {
	auto it = path.begin();
	if(it == path.end()) {
		if(!cache_tree.childs.has_value()) {
			fill_node(cache_tree, path);
		}
		return &cache_tree;
	}

	auto parent_path = std::filesystem::path();
	auto tree = &cache_tree;
	while(it != path.end()) {
		std::string filename = it->filename().string();
		if(filename.empty()) {
			it++;
			continue;//root node
		}

		auto key = to_lower(filename);
		if(!tree->childs.has_value()) {
			break;
		}
		if(!tree->childs->contains(key)) {
			return std::nullopt; //the file doesn't exists
		}

		tree = &tree->childs->at(key);
		if(parent_path.empty())
			parent_path = filename;
		else
			parent_path /= filename;
		it++;
	}

	fill_node(*tree, parent_path);
	if(it == path.end())
		return tree;

	if(tree->childs.has_value()) {
		//we already scanned this directory, we know what's inside
		return std::nullopt;
	}

	while(it != path.end()) {
		auto filename = it->filename().string();
		parent_path /= filename;
		auto key = to_lower(filename);
		if(!tree->childs->contains(key)) {
			return std::nullopt;
		}
		tree = &tree->childs->at(key);
		fill_node(*tree, parent_path);
		it++;
	}
	return tree;
}

static std::optional<const node *> fetch_node(const std::filesystem::path& relative) {
	return fill_nodes(relative);
};

std::optional<std::filesystem::path> fetch(const std::filesystem::path& relative) {
	const auto node = fetch_node(relative);
	if(!node.has_value()) {
		return std::nullopt;
	} else {
		return node.value()->on_disk_path;
	}
}

std::optional<std::unordered_set<std::string>> list_dir(const std::filesystem::path &relative) {
	const auto node = fill_nodes(relative);
	if(!node) {
		return std::nullopt;
	}

	if(node.value()->is_file) {
		return std::nullopt; //TODO: differentiate between EIO and ENOENT
	}

	auto &child_nodes = node.value()->childs;
	assert(child_nodes.has_value());

	auto values = std::ranges::views::values(*child_nodes);
	std::unordered_set<std::string> output(values.size());

	//the keys are lowercase we need the actual string (yes some mods check for the filename in a case sensitive way on a non sensitive fs)
	for(const auto & val : values) {
		output.insert(val.on_disk_path.filename().string());
	}
	return output;
}