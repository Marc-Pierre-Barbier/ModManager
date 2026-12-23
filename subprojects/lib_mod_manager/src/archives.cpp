#include "archives.hpp"
#include <iostream>
#include <print>

#include <sys/wait.h>
#include <stdlib.h>
#include <unistd.h>
#include <archive.h>
#include <archive_entry.h>

#define BLOCK_SIZE 16384

class RAII_chdir {
	std::filesystem::path m_original_workdir;
public:
	RAII_chdir(const std::filesystem::path &new_cwd) {
		m_original_workdir = std::filesystem::current_path();
		std::filesystem::current_path(new_cwd);
	}

	~RAII_chdir() {
		std::filesystem::current_path(m_original_workdir);
	}
};


static int copy_data(struct archive *input, struct archive *output)
{
	int r;
	const void *buff;
	size_t size;
	la_int64_t offset;

	for (;;) {
		r = archive_read_data_block(input, &buff, &size, &offset);
		if (r == ARCHIVE_EOF)
			return (ARCHIVE_OK);
		if (r < ARCHIVE_OK)
			return (r);
		r = archive_write_data_block(output, buff, size, offset);
		if (r < ARCHIVE_OK) {
			std::println(std::cerr, "{}", archive_error_string(output));
			return (r);
		}
	}
}

archive_error_t archive_deflate(const std::filesystem::path &path, const std::filesystem::path &out_dir) {
	if(!std::filesystem::exists(out_dir)) {
		std::filesystem::create_directories(out_dir);
	}

	if(!std::filesystem::is_directory(out_dir)) {
		return AR_ERR_OUTPUT_IS_FILE;
	}

	//auto restore CWD during destruction
	RAII_chdir _chdir(out_dir);


	struct archive_entry *entry;
	int r;

	/* Select which attributes we want to restore. */
	int flags = ARCHIVE_EXTRACT_TIME
		| ARCHIVE_EXTRACT_PERM
		| ARCHIVE_EXTRACT_ACL
		| ARCHIVE_EXTRACT_FFLAGS;

	std::unique_ptr<archive, decltype(&archive_read_free)> input(archive_read_new(), archive_read_free);
	archive_read_support_format_all(input.get());
	archive_read_support_filter_all(input.get());
	std::unique_ptr<archive, decltype(&archive_read_free)> output(archive_write_disk_new(), archive_write_free);
	archive_write_disk_set_options(output.get(), flags);
	archive_write_disk_set_standard_lookup(output.get());

	if ((r = archive_read_open_filename(input.get(), path.c_str(), BLOCK_SIZE)))
		return AR_ERR_NOT_FOUND;

	for (;;) {
		r = archive_read_next_header(input.get(), &entry);
		if (r == ARCHIVE_EOF)
			break;
		if (r < ARCHIVE_OK)
			std::println(std::cerr, "{}", archive_error_string(input.get()));
		if (r < ARCHIVE_WARN)
			return AR_ERR_UNKNOWN;

		r = archive_write_header(output.get(), entry);
		if (r < ARCHIVE_OK)
			std::println(std::cerr, "{}", archive_error_string(output.get()));
		else if (archive_entry_size(entry) > 0) {
			r = copy_data(input.get(), output.get());
			if (r < ARCHIVE_OK)
				std::println(std::cerr, "{}", archive_error_string(output.get()));
			if (r < ARCHIVE_WARN)
				return AR_ERR_UNKNOWN;
		}

		r = archive_write_finish_entry(output.get());
		if (r < ARCHIVE_OK)
			std::println(std::cerr, "{}", archive_error_string(output.get()));
		if (r < ARCHIVE_WARN)
			return AR_ERR_UNKNOWN;
	}

	return AR_ERR_OK;
}
