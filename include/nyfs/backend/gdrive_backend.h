#pragma once

#include "nyfs/core/backend.h"

namespace nyfs {

class GDriveBackend : public Backend {
public:
    std::optional<Inode> lookup(const std::string&) override { return std::nullopt; }
    std::vector<std::string> list(const std::string&) override { return {}; }
    int read(const std::string&, char*, size_t, off_t) override { return -ENOSYS; }

    int create(const std::string&, mode_t) override { return -ENOSYS; }
    int write(const std::string&, const char*, size_t, off_t) override { return -ENOSYS; }
    int truncate(const std::string&, off_t) override { return -ENOSYS; }
    int mkdir(const std::string&, mode_t) override { return -ENOSYS; }
    int unlink(const std::string&) override { return -ENOSYS; }
    int rmdir(const std::string&) override { return -ENOSYS; }
    int rename(const std::string&, const std::string&, unsigned int) override { return -ENOSYS; }
    int chmod(const std::string&, mode_t) override { return -ENOSYS; }
    int utimens(const std::string&, const struct timespec[2]) override { return -ENOSYS; }
    int symlink(const std::string&, const std::string&) override { return -ENOSYS; }
    int readlink(const std::string&, char*, size_t) override { return -ENOSYS; }
    int link(const std::string&, const std::string&) override { return -ENOSYS; }

    int setxattr(const std::string&, const std::string&, const char*, size_t, int) override { return -ENOSYS; }
    int getxattr(const std::string&, const std::string&, char*, size_t) override { return -ENOSYS; }
    int listxattr(const std::string&, char*, size_t) override { return -ENOSYS; }
    int removexattr(const std::string&, const std::string&) override { return -ENOSYS; }
};

} // namespace nyfs
