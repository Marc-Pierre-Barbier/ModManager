#pragma once

#include <filesystem>
#include <optional>

enum class DeploymentErrors: int { OK, INVALID_APPID, GAME_NOT_FOUND, CANNOT_MOUNT, MODFS_NOT_INSTALLED, BUG, CANNOT_SYM_COPY };

[[nodiscard]] DeploymentErrors deploy(int appid);
[[nodiscard]] bool undeploy(int appid);
[[nodiscard]] std::optional<bool> is_deployed(int appid);
[[nodiscard]] std::filesystem::path get_deploy_target(int appid);
[[nodiscard]] std::filesystem::path get_upper_dir(int appid);