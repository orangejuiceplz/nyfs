#include "nyfs/backend/local_backend.h"

#include <cerrno>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/xattr.h>
#include <unistd.h>

namespace nyfs {

LocalBackend::LocalBackend(std::filesystem::path root) : root_(std::move(root)) {
    std::filesystem::create_directories(root_);
}

std::string LocalBackend::real_path(const std::string& path) const {
    if (path == "/") return root_.string();
    return (root_ / path.substr(1)).string();
}

std::optional<Inode> LocalBackend::lookup(const std::string& path) {
    struct stat st{};
    if (::lstat(real_path(path).c_str(), &st) != 0)
        return std::nullopt;

    Inode node;
    node.mode = st.st_mode;
    node.uid = st.st_uid;
    node.gid = st.st_gid;
    node.nlink = st.st_nlink;
    node.atime = st.st_atim;
    node.mtime = st.st_mtim;
    node.ctime = st.st_ctim;

    if (S_ISDIR(st.st_mode))
        node.type = InodeType::Directory;
    else if (S_ISLNK(st.st_mode))
        node.type = InodeType::Symlink;
    else
        node.type = InodeType::File;

    node.data.resize(static_cast<size_t>(st.st_size));
    return node;
}

std::vector<std::string> LocalBackend::list(const std::string& path) {
    std::vector<std::string> entries;
    DIR* dp = ::opendir(real_path(path).c_str());
    if (!dp) return entries;

    struct dirent* de;
    while ((de = ::readdir(dp)) != nullptr) {
        if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0)
            continue;
        entries.emplace_back(de->d_name);
    }
    ::closedir(dp);
    return entries;
}

int LocalBackend::read(const std::string& path, char* buf, size_t size, off_t offset) {
    int fd = ::open(real_path(path).c_str(), O_RDONLY);
    if (fd == -1) return -errno;

    ssize_t res = ::pread(fd, buf, size, offset);
    int err = errno;
    ::close(fd);

    return res == -1 ? -err : static_cast<int>(res);
}

int LocalBackend::create(const std::string& path, mode_t mode) {
    int fd = ::open(real_path(path).c_str(), O_CREAT | O_WRONLY | O_TRUNC, mode);
    if (fd == -1) return -errno;
    ::close(fd);
    return 0;
}

int LocalBackend::write(const std::string& path, const char* buf, size_t size, off_t offset) {
    int fd = ::open(real_path(path).c_str(), O_WRONLY);
    if (fd == -1) return -errno;

    ssize_t res = ::pwrite(fd, buf, size, offset);
    int err = errno;
    ::close(fd);

    return res == -1 ? -err : static_cast<int>(res);
}

int LocalBackend::truncate(const std::string& path, off_t size) {
    return ::truncate(real_path(path).c_str(), size) == -1 ? -errno : 0;
}

int LocalBackend::mkdir(const std::string& path, mode_t mode) {
    return ::mkdir(real_path(path).c_str(), mode) == -1 ? -errno : 0;
}

int LocalBackend::unlink(const std::string& path) {
    return ::unlink(real_path(path).c_str()) == -1 ? -errno : 0;
}

int LocalBackend::rmdir(const std::string& path) {
    return ::rmdir(real_path(path).c_str()) == -1 ? -errno : 0;
}

int LocalBackend::rename(const std::string& from, const std::string& to, unsigned int) {
    return ::rename(real_path(from).c_str(), real_path(to).c_str()) == -1 ? -errno : 0;
}

int LocalBackend::chmod(const std::string& path, mode_t mode) {
    return ::chmod(real_path(path).c_str(), mode) == -1 ? -errno : 0;
}

int LocalBackend::utimens(const std::string& path, const struct timespec tv[2]) {
    return ::utimensat(AT_FDCWD, real_path(path).c_str(), tv, AT_SYMLINK_NOFOLLOW) == -1
        ? -errno : 0;
}

int LocalBackend::symlink(const std::string& target, const std::string& linkpath) {
    return ::symlink(target.c_str(), real_path(linkpath).c_str()) == -1 ? -errno : 0;
}

int LocalBackend::readlink(const std::string& path, char* buf, size_t size) {
    ssize_t res = ::readlink(real_path(path).c_str(), buf, size - 1);
    if (res == -1) return -errno;
    buf[res] = '\0';
    return 0;
}

int LocalBackend::link(const std::string& oldpath, const std::string& newpath) {
    return ::link(real_path(oldpath).c_str(), real_path(newpath).c_str()) == -1
        ? -errno : 0;
}

int LocalBackend::fsync(int fd, int datasync) {
    int res = datasync ? ::fdatasync(fd) : ::fsync(fd);
    return res == -1 ? -errno : 0;
}

int LocalBackend::statfs(struct ::statvfs* stbuf) {
    return ::statvfs(root_.c_str(), stbuf) == -1 ? -errno : 0;
}

int LocalBackend::setxattr(const std::string& path, const std::string& name,
                           const char* value, size_t size, int flags) {
    return ::lsetxattr(real_path(path).c_str(), name.c_str(), value, size, flags) == -1
        ? -errno : 0;
}

int LocalBackend::getxattr(const std::string& path, const std::string& name,
                           char* value, size_t size) {
    ssize_t res = ::lgetxattr(real_path(path).c_str(), name.c_str(), value, size);
    return res == -1 ? -errno : static_cast<int>(res);
}

int LocalBackend::listxattr(const std::string& path, char* list, size_t size) {
    ssize_t res = ::llistxattr(real_path(path).c_str(), list, size);
    return res == -1 ? -errno : static_cast<int>(res);
}

int LocalBackend::removexattr(const std::string& path, const std::string& name) {
    return ::lremovexattr(real_path(path).c_str(), name.c_str()) == -1 ? -errno : 0;
}

} // namespace nyfs
