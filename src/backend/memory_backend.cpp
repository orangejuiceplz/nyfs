#include "nyfs/backend/memory_backend.h"

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <mutex>
#include <sys/xattr.h>

namespace nyfs {

MemoryBackend::MemoryBackend(uid_t uid, gid_t gid) : uid_(uid), gid_(gid) {
    auto root = std::make_shared<Inode>();
    root->type = InodeType::Directory;
    root->mode = S_IFDIR | 0755;
    root->uid = uid_;
    root->gid = gid_;
    root->nlink = 2;
    tree_["/"] = std::move(root);

    auto hello = std::make_shared<Inode>();
    hello->type = InodeType::File;
    hello->mode = S_IFREG | 0644;
    hello->uid = uid_;
    hello->gid = gid_;
    const char* msg = "Hello, NyFS!\n";
    hello->data.assign(msg, msg + strlen(msg));
    tree_["/hello.txt"] = std::move(hello);

    tree_["/"]->children.push_back("hello.txt");
}

std::shared_ptr<Inode> MemoryBackend::find(const std::string& path) const {
    auto it = tree_.find(path);
    if (it == tree_.end()) return nullptr;
    return it->second;
}

std::string MemoryBackend::parent_path(const std::string& path) {
    if (path == "/") return "/";
    auto pos = path.rfind('/');
    if (pos == 0) return "/";
    return path.substr(0, pos);
}

std::string MemoryBackend::base_name(const std::string& path) {
    auto pos = path.rfind('/');
    if (pos == std::string::npos) return path;
    return path.substr(pos + 1);
}

std::optional<Inode> MemoryBackend::lookup(const std::string& path) {
    std::shared_lock lock(mutex_);
    auto node = find(path);
    if (!node) return std::nullopt;
    return *node;
}

std::vector<std::string> MemoryBackend::list(const std::string& path) {
    std::shared_lock lock(mutex_);
    auto node = find(path);
    if (!node || node->type != InodeType::Directory) return {};
    return node->children;
}

int MemoryBackend::read(const std::string& path, char* buf, size_t size, off_t offset) {
    std::shared_lock lock(mutex_);
    auto node = find(path);
    if (!node) return -ENOENT;
    if (node->type != InodeType::File) return -EISDIR;

    auto data_size = static_cast<off_t>(node->data.size());
    if (offset >= data_size) return 0;

    size_t avail = static_cast<size_t>(data_size - offset);
    size_t to_read = std::min(size, avail);
    memcpy(buf, node->data.data() + offset, to_read);

    node->touch_access();
    return static_cast<int>(to_read);
}

int MemoryBackend::create(const std::string& path, mode_t mode) {
    std::unique_lock lock(mutex_);
    if (find(path)) return -EEXIST;

    auto parent = find(parent_path(path));
    if (!parent) return -ENOENT;

    auto node = std::make_shared<Inode>();
    node->type = InodeType::File;
    node->mode = S_IFREG | mode;
    node->uid = uid_;
    node->gid = gid_;
    tree_[path] = std::move(node);

    parent->children.push_back(base_name(path));
    parent->touch_modify();
    return 0;
}

int MemoryBackend::write(const std::string& path, const char* buf, size_t size, off_t offset) {
    std::unique_lock lock(mutex_);
    auto node = find(path);
    if (!node) return -ENOENT;
    if (node->type != InodeType::File) return -EISDIR;

    auto end = static_cast<size_t>(offset) + size;
    if (end > node->data.size())
        node->data.resize(end);

    memcpy(node->data.data() + offset, buf, size);
    node->touch_modify();
    return static_cast<int>(size);
}

int MemoryBackend::truncate(const std::string& path, off_t size) {
    std::unique_lock lock(mutex_);
    auto node = find(path);
    if (!node) return -ENOENT;
    if (node->type != InodeType::File) return -EISDIR;

    node->data.resize(static_cast<size_t>(size));
    node->touch_modify();
    return 0;
}

int MemoryBackend::mkdir(const std::string& path, mode_t mode) {
    std::unique_lock lock(mutex_);
    if (find(path)) return -EEXIST;

    auto parent = find(parent_path(path));
    if (!parent) return -ENOENT;

    auto node = std::make_shared<Inode>();
    node->type = InodeType::Directory;
    node->mode = S_IFDIR | mode;
    node->uid = uid_;
    node->gid = gid_;
    node->nlink = 2;
    tree_[path] = std::move(node);

    parent->children.push_back(base_name(path));
    parent->nlink++;
    parent->touch_modify();
    return 0;
}

int MemoryBackend::unlink(const std::string& path) {
    std::unique_lock lock(mutex_);
    auto node = find(path);
    if (!node) return -ENOENT;
    if (node->type == InodeType::Directory) return -EISDIR;

    node->nlink--;
    if (node->nlink == 0)
        tree_.erase(path);

    auto parent = find(parent_path(path));
    if (parent) {
        auto& ch = parent->children;
        auto name = base_name(path);
        ch.erase(std::remove(ch.begin(), ch.end(), name), ch.end());
        parent->touch_modify();
    }
    return 0;
}

int MemoryBackend::rmdir(const std::string& path) {
    std::unique_lock lock(mutex_);
    auto node = find(path);
    if (!node) return -ENOENT;
    if (node->type != InodeType::Directory) return -ENOTDIR;
    if (!node->children.empty()) return -ENOTEMPTY;

    tree_.erase(path);

    auto parent = find(parent_path(path));
    if (parent) {
        auto& ch = parent->children;
        auto name = base_name(path);
        ch.erase(std::remove(ch.begin(), ch.end(), name), ch.end());
        parent->nlink--;
        parent->touch_modify();
    }
    return 0;
}

int MemoryBackend::rename(const std::string& from, const std::string& to, unsigned int) {
    std::unique_lock lock(mutex_);
    auto node = find(from);
    if (!node) return -ENOENT;

    auto existing = find(to);
    if (existing) {
        if (existing->type == InodeType::Directory && !existing->children.empty())
            return -ENOTEMPTY;
        tree_.erase(to);
    }

    tree_[to] = node;
    tree_.erase(from);

    auto old_parent = find(parent_path(from));
    if (old_parent) {
        auto& ch = old_parent->children;
        auto name = base_name(from);
        ch.erase(std::remove(ch.begin(), ch.end(), name), ch.end());
        old_parent->touch_modify();
    }

    auto new_parent = find(parent_path(to));
    if (new_parent) {
        auto& dest_ch = new_parent->children;
        auto new_name = base_name(to);
        if (existing) {
            auto it = std::find(dest_ch.begin(), dest_ch.end(), new_name);
            if (it == dest_ch.end())
                dest_ch.push_back(new_name);
        } else {
            dest_ch.push_back(new_name);
        }
        new_parent->touch_modify();
    }
    return 0;
}

int MemoryBackend::chmod(const std::string& path, mode_t mode) {
    std::unique_lock lock(mutex_);
    auto node = find(path);
    if (!node) return -ENOENT;

    auto type_bits = node->mode & S_IFMT;
    node->mode = type_bits | (mode & ~S_IFMT);
    clock_gettime(CLOCK_REALTIME, &node->ctime);
    return 0;
}

int MemoryBackend::utimens(const std::string& path, const struct timespec tv[2]) {
    std::unique_lock lock(mutex_);
    auto node = find(path);
    if (!node) return -ENOENT;

    node->atime = tv[0];
    node->mtime = tv[1];
    clock_gettime(CLOCK_REALTIME, &node->ctime);
    return 0;
}

int MemoryBackend::symlink(const std::string& target, const std::string& linkpath) {
    std::unique_lock lock(mutex_);
    if (find(linkpath)) return -EEXIST;

    auto parent = find(parent_path(linkpath));
    if (!parent) return -ENOENT;

    auto node = std::make_shared<Inode>();
    node->type = InodeType::Symlink;
    node->mode = S_IFLNK | 0777;
    node->uid = uid_;
    node->gid = gid_;
    node->data.assign(target.begin(), target.end());
    tree_[linkpath] = std::move(node);

    parent->children.push_back(base_name(linkpath));
    parent->touch_modify();
    return 0;
}

int MemoryBackend::readlink(const std::string& path, char* buf, size_t size) {
    std::shared_lock lock(mutex_);
    auto node = find(path);
    if (!node) return -ENOENT;
    if (node->type != InodeType::Symlink) return -EINVAL;

    size_t to_copy = std::min(size - 1, node->data.size());
    memcpy(buf, node->data.data(), to_copy);
    buf[to_copy] = '\0';
    return 0;
}

int MemoryBackend::link(const std::string& oldpath, const std::string& newpath) {
    std::unique_lock lock(mutex_);
    auto node = find(oldpath);
    if (!node) return -ENOENT;
    if (node->type == InodeType::Directory) return -EPERM;
    if (find(newpath)) return -EEXIST;

    auto parent = find(parent_path(newpath));
    if (!parent) return -ENOENT;

    tree_[newpath] = node;
    node->nlink++;

    parent->children.push_back(base_name(newpath));
    parent->touch_modify();
    return 0;
}

int MemoryBackend::setxattr(const std::string& path, const std::string& name,
                            const char* value, size_t size, int flags) {
    std::unique_lock lock(mutex_);
    auto node = find(path);
    if (!node) return -ENOENT;

    bool exists = node->xattrs.contains(name);
    if ((flags & XATTR_CREATE) && exists) return -EEXIST;
    if ((flags & XATTR_REPLACE) && !exists) return -ENODATA;

    node->xattrs[name].assign(value, value + size);
    return 0;
}

int MemoryBackend::getxattr(const std::string& path, const std::string& name,
                            char* value, size_t size) {
    std::shared_lock lock(mutex_);
    auto node = find(path);
    if (!node) return -ENOENT;

    auto it = node->xattrs.find(name);
    if (it == node->xattrs.end()) return -ENODATA;

    if (size == 0) return static_cast<int>(it->second.size());
    if (size < it->second.size()) return -ERANGE;

    memcpy(value, it->second.data(), it->second.size());
    return static_cast<int>(it->second.size());
}

int MemoryBackend::listxattr(const std::string& path, char* list, size_t size) {
    std::shared_lock lock(mutex_);
    auto node = find(path);
    if (!node) return -ENOENT;

    size_t total = 0;
    for (auto& [name, _] : node->xattrs)
        total += name.size() + 1;

    if (size == 0) return static_cast<int>(total);
    if (size < total) return -ERANGE;

    char* p = list;
    for (auto& [name, _] : node->xattrs) {
        memcpy(p, name.c_str(), name.size() + 1);
        p += name.size() + 1;
    }
    return static_cast<int>(total);
}

int MemoryBackend::removexattr(const std::string& path, const std::string& name) {
    std::unique_lock lock(mutex_);
    auto node = find(path);
    if (!node) return -ENOENT;

    if (!node->xattrs.contains(name)) return -ENODATA;
    node->xattrs.erase(name);
    return 0;
}

size_t MemoryBackend::inode_count() const {
    std::shared_lock lock(mutex_);
    return tree_.size();
}

} // namespace nyfs
