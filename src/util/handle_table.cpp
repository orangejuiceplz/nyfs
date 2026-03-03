#include "nyfs/util/handle_table.h"

#include <mutex>

namespace nyfs {

uint64_t HandleTable::open(const std::string& path, int flags) {
    std::unique_lock lock(mutex_);
    auto fh = next_handle_.fetch_add(1);
    handles_[fh] = HandleInfo{path, flags, -1};
    return fh;
}

HandleInfo* HandleTable::get(uint64_t fh) {
    std::shared_lock lock(mutex_);
    auto it = handles_.find(fh);
    if (it == handles_.end()) return nullptr;
    return &it->second;
}

void HandleTable::close(uint64_t fh) {
    std::unique_lock lock(mutex_);
    handles_.erase(fh);
}

size_t HandleTable::count() const {
    std::shared_lock lock(mutex_);
    return handles_.size();
}

} // namespace nyfs
