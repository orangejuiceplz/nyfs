#pragma once

#include "nyfs/core/backend.h"
#include "nyfs_constants.h"

#include <string>

namespace nyfs {

class Trash {
public:
    static constexpr const char* TRASH_DIR = NYFS_TRASH_DIR;

    static bool is_trash_path(const std::string& path);
    static std::string trash_entry_name(const std::string& original, const std::string& basename);

    static int move_to_trash(Backend* backend, const std::string& path);
    static int permanent_delete(Backend* backend, const std::string& path);
};

} // namespace nyfs
