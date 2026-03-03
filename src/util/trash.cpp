#include "nyfs/util/trash.h"
#include "nyfs_trash.h"

#include <chrono>
#include <format>
#include <string>

namespace nyfs {

bool Trash::is_trash_path(const std::string& path) {
    return nyfs_is_trash_path(path.c_str());
}

std::string Trash::trash_entry_name(const std::string&, const std::string& basename) {
    auto now = std::chrono::system_clock::now();
    auto epoch = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()).count();
    return std::format("{}.{}", basename, epoch);
}

int Trash::move_to_trash(Backend* backend, const std::string& path) {
    auto node = backend->lookup("/.Trash");
    if (!node)
        backend->mkdir("/.Trash", 0755);

    auto pos = path.rfind('/');
    auto basename = (pos == std::string::npos) ? path : path.substr(pos + 1);
    auto trash_name = trash_entry_name(path, basename);
    auto trash_path = std::string("/.Trash/") + trash_name;

    return backend->rename(path, trash_path, 0);
}

int Trash::permanent_delete(Backend* backend, const std::string& path) {
    auto node = backend->lookup(path);
    if (!node) return -ENOENT;

    if (node->type == InodeType::Directory)
        return backend->rmdir(path);
    return backend->unlink(path);
}

} // namespace nyfs
