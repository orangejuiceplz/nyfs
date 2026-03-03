#pragma once

#include "nyfs/core/inode.h"

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace nyfs {

class Backend {
public:
    virtual ~Backend() = default;

    virtual std::optional<Inode> lookup(const std::string& path) = 0;
    virtual std::vector<std::string> list(const std::string& path) = 0;
    virtual int read(const std::string& path, char* buf, size_t size, off_t offset) = 0;

    virtual int create(const std::string& path, mode_t mode) = 0;
    virtual int write(const std::string& path, const char* buf, size_t size, off_t offset) = 0;
    virtual int truncate(const std::string& path, off_t size) = 0;
    virtual int mkdir(const std::string& path, mode_t mode) = 0;
    virtual int unlink(const std::string& path) = 0;
    virtual int rmdir(const std::string& path) = 0;
    virtual int rename(const std::string& from, const std::string& to, unsigned int flags) = 0;
    virtual int chmod(const std::string& path, mode_t mode) = 0;
    virtual int utimens(const std::string& path, const struct timespec tv[2]) = 0;
    virtual int symlink(const std::string& target, const std::string& linkpath) = 0;
    virtual int readlink(const std::string& path, char* buf, size_t size) = 0;
    virtual int link(const std::string& oldpath, const std::string& newpath) = 0;

    virtual int setxattr(const std::string& path, const std::string& name,
                         const char* value, size_t size, int flags) = 0;
    virtual int getxattr(const std::string& path, const std::string& name,
                         char* value, size_t size) = 0;
    virtual int listxattr(const std::string& path, char* list, size_t size) = 0;
    virtual int removexattr(const std::string& path, const std::string& name) = 0;
};

} // namespace nyfs
