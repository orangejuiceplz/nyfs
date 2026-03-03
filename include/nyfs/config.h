#pragma once

#include <filesystem>
#include <string>

namespace nyfs {

struct Config {
    std::string backend = "local";
    std::string mount_point;
    std::string data_dir;
    std::string log_level = "info";
    bool read_only = false;
    bool no_trash = false;

    static Config load(const std::filesystem::path& path);
    static std::filesystem::path default_path();
};

} // namespace nyfs
