#include "whiteout.hpp"
#include <cassert>
#include <fcntl.h>
#include <sys/xattr.h>
#include <unistd.h>
#include "main.h"

constexpr std::string_view XATTR_DELETED = "user.modfs.whiteout";

//from my understanding whiteout is not supported by linux (but free/open bsd seems to support it), so lets instead use a file with a Xattr indicating it should be deleted
bool is_whiteout(const std::filesystem::path &path) {
	std::filesystem::path absolute_upper_path;
	if(is_path_in_upper(path)) {
		absolute_upper_path = path;
	} else {
		if(path.is_absolute())
			return false;
		absolute_upper_path = std::filesystem::path(options.upperdir) / path;
	}

	if(!std::filesystem::exists(absolute_upper_path)) {
		return false;
	}

	//logic in upper
	std::array<char, 1> buffer; //we don't currenlty care about the content
	auto status = lgetxattr(absolute_upper_path.c_str(), XATTR_DELETED.data(), buffer.data(), buffer.size());
	if(status == -1) {
		return false;
	}
	return true;
}

void whiteout(const std::filesystem::path &relative_path) {
	if(is_whiteout(relative_path)) {
		return;
	}

	auto absolute_upper_path = std::filesystem::absolute(options.upperdir / relative_path);
	if(std::filesystem::exists(absolute_upper_path)) {
		std::filesystem::remove_all(absolute_upper_path);
	}

	auto parent = relative_path.parent_path();
	recurse_mkdir(parent, options.upperdir, 0777);

	//create file and set attr
	auto fd = creat(absolute_upper_path.c_str(), 0777);
	assert(fsetxattr(fd, XATTR_DELETED.data(), "1", 1, 0) == 0);
	close(fd);
}