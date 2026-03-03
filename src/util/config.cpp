#include "nyfs/util/config.h"

#include <toml++/toml.hpp>

#include <cstdlib>

namespace nyfs {

std::filesystem::path Config::default_path() {
    const char* home = ::getenv("HOME");
    if (!home) home = "/tmp";
    return std::filesystem::path(home) / ".nyfs" / "config.toml";
}

Config Config::load(const std::filesystem::path& path) {
    Config cfg;

    if (!std::filesystem::exists(path))
        return cfg;

    auto tbl = toml::parse_file(path.string());

    if (auto v = tbl["general"]["backend"].value<std::string>())
        cfg.backend = *v;
    if (auto v = tbl["general"]["mount_point"].value<std::string>())
        cfg.mount_point = *v;
    if (auto v = tbl["general"]["read_only"].value<bool>())
        cfg.read_only = *v;
    if (auto v = tbl["general"]["no_trash"].value<bool>())
        cfg.no_trash = *v;
    if (auto v = tbl["general"]["no_access_check"].value<bool>())
        cfg.no_access_check = *v;
    if (auto v = tbl["general"]["log_level"].value<std::string>())
        cfg.log_level = *v;
    if (auto v = tbl["local"]["data_dir"].value<std::string>())
        cfg.data_dir = *v;
    if (auto v = tbl["cache"]["enabled"].value<bool>())
        cfg.no_cache = !*v;
    if (auto v = tbl["cache"]["max_entries"].value<int64_t>())
        cfg.cache_max_entries = static_cast<int>(*v);
    if (auto v = tbl["cache"]["ttl"].value<int64_t>())
        cfg.cache_ttl = static_cast<int>(*v);
    if (auto v = tbl["socket"]["enabled"].value<bool>())
        cfg.no_socket = !*v;
    if (auto v = tbl["socket"]["path"].value<std::string>())
        cfg.socket_path = *v;

    return cfg;
}

} // namespace nyfs
