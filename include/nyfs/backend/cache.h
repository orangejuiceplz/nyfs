#pragma once

#include "nyfs/core/backend.h"

#include <atomic>
#include <chrono>
#include <list>
#include <mutex>
#include <string>
#include <unordered_map>

namespace nyfs {

class CachingBackend : public Backend {
public:
    struct Stats {
        uint64_t hits;
        uint64_t misses;
        size_t entries;
        size_t capacity;
    };

    CachingBackend(std::unique_ptr<Backend> inner, size_t max_entries,
                   std::chrono::seconds ttl);

    std::optional<Inode> lookup(const std::string& path) override;
    std::vector<std::string> list(const std::string& path) override;
    int read(const std::string& path, char* buf, size_t size, off_t offset) override;

    int create(const std::string& path, mode_t mode) override;
    int write(const std::string& path, const char* buf, size_t size, off_t offset) override;
    int truncate(const std::string& path, off_t size) override;
    int mkdir(const std::string& path, mode_t mode) override;
    int unlink(const std::string& path) override;
    int rmdir(const std::string& path) override;
    int rename(const std::string& from, const std::string& to, unsigned int flags) override;
    int chmod(const std::string& path, mode_t mode) override;
    int utimens(const std::string& path, const struct timespec tv[2]) override;
    int symlink(const std::string& target, const std::string& linkpath) override;
    int readlink(const std::string& path, char* buf, size_t size) override;
    int link(const std::string& oldpath, const std::string& newpath) override;

    int setxattr(const std::string& path, const std::string& name,
                 const char* value, size_t size, int flags) override;
    int getxattr(const std::string& path, const std::string& name,
                 char* value, size_t size) override;
    int listxattr(const std::string& path, char* list, size_t size) override;
    int removexattr(const std::string& path, const std::string& name) override;

    Stats stats() const;
    void flush();
    Backend* inner() { return inner_.get(); }

private:
    struct Entry {
        std::string key;
        Inode inode;
        std::chrono::steady_clock::time_point ts;
    };

    std::optional<Inode> cache_get(const std::string& key);
    void cache_put(const std::string& key, const Inode& inode);
    void cache_evict(const std::string& key);

    std::unique_ptr<Backend> inner_;
    size_t max_entries_;
    std::chrono::seconds ttl_;

    mutable std::mutex mutex_;
    std::list<Entry> lru_;
    std::unordered_map<std::string, std::list<Entry>::iterator> map_;

    mutable std::atomic<uint64_t> hits_{0};
    mutable std::atomic<uint64_t> misses_{0};
};

} // namespace nyfs
