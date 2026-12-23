#pragma once
#include <filesystem>

typedef enum archive_error
{
	AR_ERR_OK,
	AR_ERR_NOT_FOUND,
	AR_ERR_OUTPUT_IS_FILE,
	AR_ERR_UNKNOWN

} archive_error_t;

//all of these function will make every file into lowercase

/**
 * @brief decompress archive
 * @param path path to archive
 * @param outdir output director
 * @return //TODO:
 */
archive_error_t archive_deflate(const std::filesystem::path &file, const std::filesystem::path &g_out_dir);
