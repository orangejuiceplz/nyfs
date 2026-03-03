#pragma once

#include <atomic>
#include <cstdint>
#include <shared_mutex>
#include <string>
#include <unordered_map>

namespace nyfs {

struct HandleInfo {
    std::string path;
    int flags;
    int real_fd = -1;
};

class HandleTable {
public:
    uint64_t open(const std::string& path, int flags);
    HandleInfo* get(uint64_t fh);
    void close(uint64_t fh);
    size_t count() const;

private:
    mutable std::shared_mutex mutex_;
    std::unordered_map<uint64_t, HandleInfo> handles_;
    std::atomic<uint64_t> next_handle_{1};
};

} // namespace nyfs
