#pragma once

#include "nyfs/core/backend.h"

#include <memory>
#include <shared_mutex>
#include <string>
#include <unordered_map>

namespace nyfs {

class MemoryBackend : public Backend {
public:
    MemoryBackend(uid_t uid, gid_t gid);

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

    size_t inode_count() const;

private:
    std::shared_ptr<Inode> find(const std::string& path) const;
    static std::string parent_path(const std::string& path);
    static std::string base_name(const std::string& path);

    mutable std::shared_mutex mutex_;
    std::unordered_map<std::string, std::shared_ptr<Inode>> tree_;
    uid_t uid_;
    gid_t gid_;
};

} // namespace nyfs
