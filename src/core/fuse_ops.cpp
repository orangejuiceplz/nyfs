#include "nyfs/core/fuse_ops.h"
#include "nyfs/backend/cache.h"
#include "nyfs/core/fs_context.h"
#include "nyfs/backend/local_backend.h"
#include "nyfs/backend/memory_backend.h"
#include "nyfs/util/trash.h"

#include "nyfs_constants.h"
#include "nyfs_trash.h"

#include <spdlog/spdlog.h>

#include <cerrno>
#include <chrono>
#include <cstring>
#include <format>
#include <string>
#include <string_view>
#include <sys/statvfs.h>
#include <unistd.h>

static constexpr std::string_view STATUS_PATH = "/" NYFS_STATUS_FILE;

static bool is_virtual(const char* path) {
    return path == STATUS_PATH;
}

static bool is_protected(const char* path) {
    return is_virtual(path);
}

static std::string generate_status() {
    auto* ctx = nyfs::FsContext::get();
    auto uptime = std::chrono::steady_clock::now() - ctx->start_time();
    auto secs = std::chrono::duration_cast<std::chrono::seconds>(uptime).count();

    size_t inode_count = 0;
    auto* raw = ctx->raw_backend();
    if (auto* mem = dynamic_cast<nyfs::MemoryBackend*>(raw))
        inode_count = mem->inode_count();

    std::string status = std::format(
        "backend: {}\n"
        "uptime: {}s\n"
        "open_handles: {}\n"
        "inodes: {}\n"
        "read_only: {}\n"
        "trash: {}\n",
        ctx->backend_name(), secs, ctx->handles().count(), inode_count,
        ctx->read_only(), !ctx->no_trash());

    if (auto* cache = dynamic_cast<nyfs::CachingBackend*>(ctx->backend())) {
        auto s = cache->stats();
        uint64_t total = s.hits + s.misses;
        double ratio = total > 0 ? static_cast<double>(s.hits) / total * 100.0 : 0.0;
        status += std::format(
            "cache_entries: {}\n"
            "cache_capacity: {}\n"
            "cache_hits: {}\n"
            "cache_misses: {}\n"
            "cache_hit_ratio: {:.1f}%\n",
            s.entries, s.capacity, s.hits, s.misses, ratio);
    }

    return status;
}

int nyfs_getattr(const char* path, struct stat* stbuf, struct fuse_file_info*) {
    memset(stbuf, 0, sizeof(struct stat));

    if (is_virtual(path)) {
        auto content = generate_status();
        stbuf->st_mode = S_IFREG | 0444;
        stbuf->st_nlink = 1;
        stbuf->st_size = static_cast<off_t>(content.size());
        stbuf->st_uid = fuse_get_context()->uid;
        stbuf->st_gid = fuse_get_context()->gid;
        clock_gettime(CLOCK_REALTIME, &stbuf->st_atim);
        stbuf->st_mtim = stbuf->st_atim;
        stbuf->st_ctim = stbuf->st_atim;
        return 0;
    }

    auto* ctx = nyfs::FsContext::get();
    auto node = ctx->backend()->lookup(path);
    if (!node) return -ENOENT;

    node->fill_stat(stbuf);
    return 0;
}

int nyfs_readdir(const char* path, void* buf, fuse_fill_dir_t filler,
                 off_t, struct fuse_file_info*, enum fuse_readdir_flags) {
    auto* ctx = nyfs::FsContext::get();
    auto node = ctx->backend()->lookup(path);
    if (!node) return -ENOENT;
    if (node->type != nyfs::InodeType::Directory) return -ENOTDIR;

    filler(buf, ".", nullptr, 0, static_cast<fuse_fill_dir_flags>(0));
    filler(buf, "..", nullptr, 0, static_cast<fuse_fill_dir_flags>(0));

    if (std::string(path) == "/")
        filler(buf, ".nyfs_status", nullptr, 0, static_cast<fuse_fill_dir_flags>(0));

    auto entries = ctx->backend()->list(path);
    for (auto& name : entries)
        filler(buf, name.c_str(), nullptr, 0, static_cast<fuse_fill_dir_flags>(0));

    return 0;
}

int nyfs_open(const char* path, struct fuse_file_info* fi) {
    if (is_virtual(path)) {
        fi->fh = 0;
        return 0;
    }

    auto* ctx = nyfs::FsContext::get();

    if (ctx->read_only() && (fi->flags & (O_WRONLY | O_RDWR)))
        return -EROFS;

    auto node = ctx->backend()->lookup(path);
    if (!node) return -ENOENT;

    fi->fh = ctx->handles().open(path, fi->flags);
    return 0;
}

int nyfs_read(const char* path, char* buf, size_t size, off_t offset,
              struct fuse_file_info* fi) {
    if (is_virtual(path)) {
        auto content = generate_status();
        auto len = static_cast<off_t>(content.size());
        if (offset >= len) return 0;
        size_t avail = static_cast<size_t>(len - offset);
        size_t to_read = std::min(size, avail);
        memcpy(buf, content.data() + offset, to_read);
        return static_cast<int>(to_read);
    }

    auto* ctx = nyfs::FsContext::get();
    std::string resolved(path);
    auto* handle = ctx->handles().get(fi->fh);
    if (handle) resolved = handle->path;

    return ctx->backend()->read(resolved, buf, size, offset);
}

int nyfs_write(const char* path, const char* buf, size_t size, off_t offset,
               struct fuse_file_info* fi) {
    if (is_protected(path)) return -EACCES;

    auto* ctx = nyfs::FsContext::get();
    if (ctx->read_only()) return -EROFS;

    std::string resolved(path);
    auto* handle = ctx->handles().get(fi->fh);
    if (handle) resolved = handle->path;

    return ctx->backend()->write(resolved, buf, size, offset);
}

int nyfs_release(const char*, struct fuse_file_info* fi) {
    if (fi->fh == 0) return 0;
    nyfs::FsContext::get()->handles().close(fi->fh);
    return 0;
}

int nyfs_create(const char* path, mode_t mode, struct fuse_file_info* fi) {
    if (is_protected(path)) return -EACCES;

    auto* ctx = nyfs::FsContext::get();
    if (ctx->read_only()) return -EROFS;

    int rc = ctx->backend()->create(path, mode);
    if (rc != 0) return rc;

    fi->fh = ctx->handles().open(path, fi->flags);
    return 0;
}

int nyfs_truncate(const char* path, off_t size, struct fuse_file_info*) {
    if (is_protected(path)) return -EACCES;

    auto* ctx = nyfs::FsContext::get();
    if (ctx->read_only()) return -EROFS;

    return ctx->backend()->truncate(path, size);
}

int nyfs_mkdir(const char* path, mode_t mode) {
    if (is_protected(path)) return -EACCES;

    auto* ctx = nyfs::FsContext::get();
    if (ctx->read_only()) return -EROFS;

    return ctx->backend()->mkdir(path, mode);
}

int nyfs_unlink(const char* path) {
    if (is_protected(path)) return -EACCES;

    auto* ctx = nyfs::FsContext::get();
    if (ctx->read_only()) return -EROFS;

    if (!ctx->no_trash() && !nyfs::Trash::is_trash_path(path))
        return nyfs::Trash::move_to_trash(ctx->backend(), path);

    if (nyfs::Trash::is_trash_path(path))
        return nyfs::Trash::permanent_delete(ctx->backend(), path);

    return ctx->backend()->unlink(path);
}

int nyfs_rmdir(const char* path) {
    if (is_protected(path)) return -EACCES;

    auto* ctx = nyfs::FsContext::get();
    if (ctx->read_only()) return -EROFS;

    return ctx->backend()->rmdir(path);
}

int nyfs_rename(const char* from, const char* to, unsigned int flags) {
    if (is_protected(from) || is_protected(to)) return -EACCES;

    auto* ctx = nyfs::FsContext::get();
    if (ctx->read_only()) return -EROFS;

    return ctx->backend()->rename(from, to, flags);
}

int nyfs_chmod(const char* path, mode_t mode, struct fuse_file_info*) {
    if (is_protected(path)) return -EACCES;

    auto* ctx = nyfs::FsContext::get();
    if (ctx->read_only()) return -EROFS;

    return ctx->backend()->chmod(path, mode);
}

int nyfs_utimens(const char* path, const struct timespec tv[2], struct fuse_file_info*) {
    if (is_protected(path)) return -EACCES;

    auto* ctx = nyfs::FsContext::get();
    if (ctx->read_only()) return -EROFS;

    return ctx->backend()->utimens(path, tv);
}

int nyfs_symlink(const char* target, const char* linkpath) {
    if (is_protected(linkpath)) return -EACCES;

    auto* ctx = nyfs::FsContext::get();
    if (ctx->read_only()) return -EROFS;

    return ctx->backend()->symlink(target, linkpath);
}

int nyfs_readlink(const char* path, char* buf, size_t size) {
    return nyfs::FsContext::get()->backend()->readlink(path, buf, size);
}

int nyfs_link(const char* oldpath, const char* newpath) {
    if (is_protected(newpath)) return -EACCES;

    auto* ctx = nyfs::FsContext::get();
    if (ctx->read_only()) return -EROFS;

    return ctx->backend()->link(oldpath, newpath);
}

int nyfs_fsync(const char*, int datasync, struct fuse_file_info* fi) {
    auto* ctx = nyfs::FsContext::get();
    auto* local = dynamic_cast<nyfs::LocalBackend*>(ctx->raw_backend());
    if (!local) return 0;

    auto* handle = ctx->handles().get(fi->fh);
    if (!handle || handle->real_fd < 0) return 0;

    return local->fsync(handle->real_fd, datasync);
}

int nyfs_flush(const char*, struct fuse_file_info*) {
    return 0;
}

int nyfs_statfs(const char*, struct statvfs* stbuf) {
    auto* ctx = nyfs::FsContext::get();
    auto* local = dynamic_cast<nyfs::LocalBackend*>(ctx->raw_backend());
    if (local)
        return local->statfs(stbuf);

    memset(stbuf, 0, sizeof(struct statvfs));

    constexpr unsigned long BLOCK_SIZE = 4096;
    constexpr unsigned long TOTAL_BYTES = 1UL << 30; // 1 GB

    stbuf->f_bsize = BLOCK_SIZE;
    stbuf->f_frsize = BLOCK_SIZE;
    stbuf->f_blocks = TOTAL_BYTES / BLOCK_SIZE;
    stbuf->f_bfree = TOTAL_BYTES / BLOCK_SIZE;
    stbuf->f_bavail = TOTAL_BYTES / BLOCK_SIZE;
    stbuf->f_files = 1000000;
    stbuf->f_ffree = 999998;
    stbuf->f_namemax = 255;

    return 0;
}

int nyfs_setxattr(const char* path, const char* name, const char* value,
                  size_t size, int flags) {
    if (is_protected(path)) return -EACCES;

    auto* ctx = nyfs::FsContext::get();
    if (ctx->read_only()) return -EROFS;

    return ctx->backend()->setxattr(path, name, value, size, flags);
}

int nyfs_getxattr(const char* path, const char* name, char* value, size_t size) {
    return nyfs::FsContext::get()->backend()->getxattr(path, name, value, size);
}

int nyfs_listxattr(const char* path, char* list, size_t size) {
    return nyfs::FsContext::get()->backend()->listxattr(path, list, size);
}

int nyfs_removexattr(const char* path, const char* name) {
    if (is_protected(path)) return -EACCES;

    auto* ctx = nyfs::FsContext::get();
    if (ctx->read_only()) return -EROFS;

    return ctx->backend()->removexattr(path, name);
}

int nyfs_access(const char* path, int mask) {
    auto* ctx = nyfs::FsContext::get();
    if (ctx->no_access_check()) return 0;

    if (is_virtual(path)) {
        if (mask & W_OK) return -EACCES;
        return 0;
    }

    auto node = ctx->backend()->lookup(path);
    if (!node) return -ENOENT;

    if (mask == F_OK) return 0;

    auto* fctx = fuse_get_context();
    if (fctx->uid == 0) return 0;

    int shift = (fctx->uid == node->uid) ? 6
              : (fctx->gid == node->gid) ? 3
              : 0;
    int bits = (node->mode >> shift) & 7;

    if ((mask & R_OK) && !(bits & 4)) return -EACCES;
    if ((mask & W_OK) && !(bits & 2)) return -EACCES;
    if ((mask & X_OK) && !(bits & 1)) return -EACCES;

    return 0;
}

static fuse_operations make_nyfs_oper() {
    fuse_operations ops{};
    ops.getattr = nyfs_getattr;
    ops.readdir = nyfs_readdir;
    ops.open = nyfs_open;
    ops.read = nyfs_read;
    ops.write = nyfs_write;
    ops.release = nyfs_release;
    ops.create = nyfs_create;
    ops.truncate = nyfs_truncate;
    ops.mkdir = nyfs_mkdir;
    ops.unlink = nyfs_unlink;
    ops.rmdir = nyfs_rmdir;
    ops.rename = nyfs_rename;
    ops.chmod = nyfs_chmod;
    ops.utimens = nyfs_utimens;
    ops.symlink = nyfs_symlink;
    ops.readlink = nyfs_readlink;
    ops.link = nyfs_link;
    ops.fsync = nyfs_fsync;
    ops.flush = nyfs_flush;
    ops.statfs = nyfs_statfs;
    ops.setxattr = nyfs_setxattr;
    ops.getxattr = nyfs_getxattr;
    ops.listxattr = nyfs_listxattr;
    ops.removexattr = nyfs_removexattr;
    ops.access = nyfs_access;
    return ops;
}

const fuse_operations nyfs_oper = make_nyfs_oper();
