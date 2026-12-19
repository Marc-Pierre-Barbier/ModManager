#define FUSE_USE_VERSION FUSE_MAKE_VERSION(3, 18)

//just support 64bit file sizes
#define _GNU_SOURCE 1
#define _FILE_OFFSET_BITS 64
#define _LARGEFILE_SOURCE 1
#define _LARGEFILE64_SOURCE 1

#include <fuse3/fuse.h>
#include <resolve_case_incensitive_path.hpp>

#include <filesystem>
#include <algorithm>
#include <unordered_set>
#include <optional>
#include <cassert>

#include <dirent.h>
#include <unistd.h>
#include <sys/xattr.h>

namespace fs = std::filesystem;

constexpr char delimiter = ':';
constexpr std::string_view XATTR_DELETED = "user.modfs.whiteout";

char * mountpoint;

static struct options {
	const char *upperdir;
	const char *lowerdirs;
	const char *workdir;
	const char *contents;
	int show_help;
} options;

#define OPTION(t, p)                           \
{ t, offsetof(struct options, p), 1 }

static const struct fuse_opt option_spec[] = {
	OPTION("--upperdir=%s", upperdir),
	OPTION("--workdir=%s", workdir),
	OPTION("--lowerdirs=%s", lowerdirs),
	OPTION("-h", show_help),
	OPTION("--help", show_help),
	FUSE_OPT_END
};

static int modfs_readdir(const char *path, void *buf, fuse_fill_dir_t filler, off_t offset, struct fuse_file_info *fi, enum fuse_readdir_flags flags);
static void whiteout(const std::filesystem::path &relative_path);
static bool is_whiteout(const std::filesystem::path &relative_path);
static int recurse_mkdir(fs::path fspath, fs::path reference_path, mode_t mode) ;

static void usage(const char *progname)
{
	printf("usage: %s [options] <mountpoint>\n\n", progname);
	printf("File-system required options:\n"
		   "    --upperdir=<s>          Output folder for new files\n"
		   "    --workdir=<s>           Temp Directory used to move files in upperdir, should be put on the same drive as upperdir\n"
		   "    --lowerdirs=<s>          Comma sperated list of directories to fallback to\n"
		   "\n");
}

static void *modfs_init(struct fuse_conn_info *conn, struct fuse_config *cfg) {
	//no caching we are using the underlying fs'
	cfg->entry_timeout = 0;
	cfg->attr_timeout = 0;
	cfg->negative_timeout = 0;

	return NULL;
}

static int modfs_create(const char *path, mode_t mode, struct fuse_file_info *fi);
static int modfs_open(const char *path, struct fuse_file_info *fi);
static int modfs_read(const char *path, char *buf, size_t size, off_t offset, struct fuse_file_info *fi);
static int modfs_write(const char *path, const char *buf, size_t size, off_t offset, struct fuse_file_info *fi);
static int modfs_mkdir(const char *path, mode_t mode);
static int modfs_unlink(const char *path);
static int modfs_rmdir(const char *path);
static int modfs_getattr(const char *path, struct stat *stbuf, struct fuse_file_info *fi);
static int modfs_release(const char *path, struct fuse_file_info *fi);
static int modfs_rename(const char *, const char *, unsigned int flags);


static const struct fuse_operations mod_operations = {
	.getattr = modfs_getattr,
	.mkdir = modfs_mkdir,
	.unlink = modfs_unlink,
	.rmdir = modfs_rmdir,
	.rename = modfs_rename,
	.open = modfs_open,
	.read = modfs_read,
	.write = modfs_write,
	.release = modfs_release,
	.readdir = modfs_readdir,
	.init = modfs_init,
	.create = modfs_create,
};

int main(int argc, char *argv[])
{
	struct fuse_args args = FUSE_ARGS_INIT(argc, argv);

	options.lowerdirs = NULL;
	options.upperdir = NULL;

	if (fuse_opt_parse(&args, &options, option_spec, NULL) == -1)
		return 1;

	if(options.lowerdirs == nullptr || options.upperdir == nullptr || options.workdir == nullptr) {
		printf("Missing lowerdirs and/or upperdir and/or workdir options\n");
		options.show_help = 1;
	}

	if(options.upperdir != nullptr && !fs::exists(options.upperdir)) {
		printf("Upperdir doesn't exist");
	}

	//TODO: test lowerdir and workdir

	if (options.show_help) {
		usage(argv[0]);
		//make fuse show the help message
		assert(fuse_opt_add_arg(&args, "--help") == 0);
		//remove the first line from fuse's help
		args.argv[0][0] = '\0';
	}

	mountpoint = args.argv[args.argc - 1];

	int ret = fuse_main(args.argc, args.argv, &mod_operations, NULL);
	fuse_opt_free_args(&args);
	return ret;
}

template<class F>
static inline void dirent_iterator(fs::path path, F callback) {
	DIR * dp = opendir(path.c_str());
	if (dp == NULL)
		return;

	struct dirent * de;
	while ((de = readdir(dp)) != NULL) {
		callback(dp, de);
	}
	closedir(dp);
}

static int modfs_readdir(fs::path path, void *buf, fuse_fill_dir_t filler, off_t offset, struct fuse_file_info *fi, enum fuse_readdir_flags flags) {
	std::stringstream ss(options.lowerdirs);
	std::unordered_set<std::string> entries{};
	std::string lowerdir;

	auto process_path = [&](fs::path target) {
		dirent_iterator(target, [&](DIR * dp, struct dirent * de){
			struct stat st;
			std::string name = de->d_name;
			std::string lower_name = name;
			transform(lower_name.begin(), lower_name.end(), lower_name.begin(), ::tolower);

			if(is_whiteout(target / de->d_name)) {
				entries.emplace(lower_name); //hide it, it's a removed file
				return;
			}

			if(entries.contains(lower_name)) {
				//already found need to hide
				return;
			}

			fstatat(dirfd(dp), de->d_name, &st,	AT_SYMLINK_NOFOLLOW);
			filler(buf, de->d_name, &st, 0, FUSE_FILL_DIR_PLUS);
			entries.emplace(lower_name);
		});
	};

	auto adapted_path = resolve_case_incensitive_path(path, options.upperdir);
	if(adapted_path)
		process_path(*adapted_path);

	while (getline(ss, lowerdir, delimiter)) {
		auto adapted_path = resolve_case_incensitive_path(path, lowerdir);
		if(adapted_path)
			process_path(*adapted_path);
	}

	return 0;
}
static int modfs_readdir(const char *path, void *buf, fuse_fill_dir_t filler, off_t offset, struct fuse_file_info *fi, enum fuse_readdir_flags flags) {
	return modfs_readdir(fs::path("." + std::string(path)), buf, filler, offset, fi, flags);
}

static std::optional<fs::path> search(fs::path path) {
	//This will improve greatly performance on ext4+casefold filesystems
	if(std::filesystem::exists(path)) {
		return path;
	}
	auto guessed_path = resolve_case_incensitive_path(path, options.upperdir);
	if(guessed_path) {
		return guessed_path;
	}

	std::stringstream ss(options.lowerdirs);
	std::string lowerdir;
	while (getline(ss, lowerdir, delimiter)) {
		auto guessed_path = resolve_case_incensitive_path(path, lowerdir);
		if(guessed_path) {
			return guessed_path;
		}
	}
	return std::nullopt;
}

static int modfs_getattr(fs::path path, struct stat *stbuf, struct fuse_file_info *fi) {
	auto found_path = search(path);

	if(!found_path && path == "./") {
		found_path = options.upperdir;
	}

	if(!found_path || is_whiteout(path))
		return -ENOENT;

	int res = lstat(found_path->c_str(), stbuf);
	if (res == -1)
		return -errno;

	return 0;
}
static int modfs_getattr(const char *path, struct stat *stbuf, struct fuse_file_info *fi) {
	return modfs_getattr("." + std::string(path), stbuf, fi);
}

static int modfs_rmdir(fs::path path) {
	try {
		whiteout(path);
	} catch(std::exception &) {
		return -EIO;
	}
	return 0;
}
static int modfs_rmdir(const char *path) {
	return modfs_rmdir("." + std::string(path));
}

static int modfs_unlink(fs::path path) {
	try {
		whiteout(path);
	} catch(std::exception &) {
		return -EIO;
	}
	return 0;
}
static int modfs_unlink(const char *path) {
	return modfs_unlink("." + std::string(path));
}

//for use in the upper dir only
static int recurse_mkdir(fs::path fspath, fs::path reference_path, mode_t mode) {
	int ret = 0;

	auto path = resolve_case_incensitive_path(fspath.parent_path(), reference_path);
	if(!path) //if there is no parent make it
		ret = recurse_mkdir(fspath.parent_path(), reference_path, mode);

	if(ret != 0)
		return ret;

	path = resolve_case_incensitive_path(fspath.parent_path(), reference_path);
	//make the thing
	return mkdir((*path / fspath.filename()).c_str(), mode);
}

static int modfs_mkdir(fs::path path, mode_t mode) {
	std::optional<fs::path> found_path = search(path);
	if(found_path && !is_whiteout(*found_path)) {
		//path already exists let mkdir handle it and manages errors
		return mkdir(found_path->c_str(), mode);
	}

	if(found_path.has_value() && is_whiteout(*found_path)) {
		std::filesystem::remove(options.upperdir / *found_path);
	}

	std::optional<fs::path> found_parent_dir = search(path.parent_path());
	if(!found_parent_dir) {
		return -ENOENT;
	}

	auto newpath = (*found_parent_dir) /  path.filename();

	//absolutely awful to make
	return recurse_mkdir(path, options.upperdir, mode);
}
static int modfs_mkdir(const char *path, mode_t mode) {
	return modfs_mkdir("." + std::string(path), mode);
}

static int modfs_write(fs::path path, const char *buf, size_t size, off_t offset, struct fuse_file_info *fi) {
	int fd = 0;
	if(fi == NULL) {
		auto file = search(path);
		if(!file || is_whiteout(*file))
			return -ENOENT;

		fd = open(file->c_str(), O_WRONLY);
	} else {
		fd = fi->fh;
	}

	if(fd == -1)
		return -errno;

	int res = pwrite(fd, buf, size, offset);

	if(fi == NULL)
		close(fd);

	if (res == -1)
		res = -errno;

	return res;
}
static int modfs_write(const char *path, const char *buf, size_t size, off_t offset, struct fuse_file_info *fi) {
	return modfs_write("." + std::string(path), buf, size, offset, fi);
}

static int modfs_read(fs::path path, char *buf, size_t size, off_t offset, struct fuse_file_info *fi) {
	int fd = 0;
	if(fi == NULL) {
		auto file = search(path);
		if(!file || is_whiteout(*file))
			return -ENOENT;

		fd = open(file->c_str(), O_RDONLY);
	} else {
		fd = fi->fh;
	}

	if(fd == -1)
		return -errno;

	int res = pread(fd, buf, size, offset);

	if(fi == NULL)
		close(fd);

	if (res == -1)
		res = -errno;

	return res;
}
static int modfs_read(const char *path, char *buf, size_t size, off_t offset, struct fuse_file_info *fi) {
	return modfs_read("." + std::string(path), buf, size, offset, fi);
}

static int modfs_open(fs::path path, struct fuse_file_info *fi){
	auto path_to_open = search(path);
	if(path_to_open && is_whiteout(*path_to_open)) {
		return -ENOENT; // whiteout == nofile
	}

	if(!path_to_open) { //doesn't exists
		path_to_open = search(path.parent_path());
		if(!path_to_open) //parent dir doesn't exists => can't create
			return -ENOENT;

		//ensure the path exists inside the upperdir, it might only have exister in one of the lowers
		recurse_mkdir(path.parent_path(), options.upperdir, 0700);

		auto adapted_path = resolve_case_incensitive_path(path.parent_path(), options.upperdir);
		if(!adapted_path) {
			return -EIO; // io error, this wouldn'y make sens
		}

		path_to_open = *adapted_path / path.filename();
	}

	if(fi->flags & O_WRONLY || fi->flags & O_RDWR) { //if we want to write to a file we prefer to move them to the upper dir first, to keep the layers read only
		//skip if already in upper dir
		std::filesystem::path upper_dir(options.upperdir);
		if(!path_to_open->string().contains(upper_dir.string())) {
			auto destination = upper_dir / path;
			std::filesystem::create_directories(destination.parent_path());
			std::filesystem::copy_file(*path_to_open, destination);
			path_to_open = destination;
		}
	}

	int res = open(path_to_open->c_str(), fi->flags);
	if (res == -1)
		return -errno;

	if (fi->flags & O_DIRECT) {
		fi->direct_io = 1;
	}

	fi->fh = res;
	return 0;
}
static int modfs_open(const char *path, struct fuse_file_info *fi){
	return modfs_open("." + std::string(path), fi);
}


static int modfs_create(fs::path path, mode_t mode, struct fuse_file_info *fi) {
	auto searched_path = search(path);
	//already exists
	if(searched_path) {
		if(is_whiteout(*searched_path)) {
			std::filesystem::remove(*searched_path);
			int res = open(searched_path->c_str(), fi->flags, mode);
			if(res == -1)
				return -errno;
			fi->fh = res;
		}
		return 0;
	}

	searched_path = search(path.parent_path());
	if(!searched_path) //parent dir doesn't exists => can't create
		return -ENOENT;

	//ensure the path exists inside the upperdir, it might only have exister in one of the lowers
	recurse_mkdir(path.parent_path(), options.upperdir, 0700);

	auto adapted_path = resolve_case_incensitive_path(path.parent_path(), options.upperdir);
	if(!adapted_path) {
		return -EIO; // io error, this wouldn'y make sens
	}

	auto full_path = *adapted_path / path.filename();
	int res = open(full_path.c_str(), fi->flags, mode);
	if (res == -1)
		return -errno;

	fi->fh = res;
	return 0;
}
static int modfs_create(const char * path, mode_t mode, struct fuse_file_info *fi) {
	return modfs_create("." + std::string(path), mode, fi);
}

static int modfs_release(const char *path, struct fuse_file_info *fi) {
	close(fi->fh);
	return 0;
}

static bool is_path_in_upper(const std::filesystem::path &path) {
	return std::filesystem::absolute(path).string().contains(std::filesystem::absolute(options.upperdir).string());
}

static int modfs_rename(const std::filesystem::path &from, const std::filesystem::path &to, unsigned int flags) {
	//This is not going to be clean
	//*flags* may be `RENAME_EXCHANGE` or `RENAME_NOREPLACE`

	auto searched_from = search(from);
	auto searched_to = search(to);

	if(!searched_from) {
		return -ENOENT;
	}

	auto absolute_from = std::filesystem::path(options.upperdir) / from;
	auto absolute_to = std::filesystem::path(options.upperdir) / to;
	auto tmp = std::filesystem::path(options.workdir) / absolute_from.filename();

	switch (flags) {
	case RENAME_EXCHANGE:
		if(searched_to.has_value())
			return -ENOENT;

		if(is_path_in_upper(*searched_to) && is_path_in_upper(*searched_from)) {
			std::filesystem::rename(absolute_to, tmp / to);
			std::filesystem::rename(absolute_from, absolute_to);
			std::filesystem::rename(tmp / to, absolute_from);
		} else if(is_path_in_upper(*searched_to)) {
			std::filesystem::rename(absolute_to, tmp / to);
			std::filesystem::copy_file(*searched_from, absolute_to);
			std::filesystem::rename(tmp / to, absolute_from);
		} else if(is_path_in_upper(*searched_from)) {
			std::filesystem::rename(absolute_from, tmp / to);
			std::filesystem::copy_file(*searched_to, absolute_from);
			std::filesystem::rename(tmp / to, absolute_to);
		} else {
			std::filesystem::copy_file(*searched_from, absolute_to);
			std::filesystem::copy_file(*searched_to, absolute_from);
		}
		return -1;
	case RENAME_NOREPLACE:
		if(searched_to.has_value())
			return -1;
		[[fallthrough]];
	case 0:
		if(is_path_in_upper(*searched_from)) {
			std::filesystem::rename(*searched_from, absolute_to);
		} else {
			//whiteout to delete the from file in the upper dir
			whiteout(absolute_from);
			std::filesystem::copy_file(*searched_from, absolute_to);
		}
	default:
		return -1;
	}
}

static int modfs_rename(const char * from, const char * to, unsigned int flags) {
	return modfs_rename("." + std::string(from), "." + std::string(to), flags);
}

//TODO: handle whiteout

//from my understanding whiteout is not supported by linux (but free/open bsd seems to support it), so lets instead use a file with a Xattr indicating it should be deleted
static bool is_whiteout(const std::filesystem::path &path) {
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

static void whiteout(const std::filesystem::path &relative_path) {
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