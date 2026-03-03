#include "nyfs/fuse_ops.h"
#include "nyfs/fs_context.h"
#include "nyfs/memory_backend.h"

#include <spdlog/spdlog.h>

#include <cerrno>
#include <chrono>
#include <cstring>
#include <format>
#include <string>
#include <string_view>
#include <sys/statvfs.h>

static constexpr std::string_view STATUS_PATH = "/.nyfs_status";

static std::string generate_status() {
    auto* ctx = nyfs::FsContext::get();
    auto uptime = std::chrono::steady_clock::now() - ctx->start_time();
    auto secs = std::chrono::duration_cast<std::chrono::seconds>(uptime).count();

    auto* mem = dynamic_cast<nyfs::MemoryBackend*>(ctx->backend());
    size_t inode_count = mem ? mem->inode_count() : 0;

    return std::format(
        "backend: memory\n"
        "uptime: {}s\n"
        "open_handles: {}\n"
        "inodes: {}\n"
        "read_only: {}\n",
        secs, ctx->handles().count(), inode_count, ctx->read_only());
}

int nyfs_getattr(const char* path, struct stat* stbuf, struct fuse_file_info*) {
    memset(stbuf, 0, sizeof(struct stat));

    if (path == STATUS_PATH) {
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
    if (path == STATUS_PATH) {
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
    if (path == STATUS_PATH) {
        auto content = generate_status();
        auto len = static_cast<off_t>(content.size());
        if (offset >= len) return 0;
        size_t avail = static_cast<size_t>(len - offset);
        size_t to_read = std::min(size, avail);
        memcpy(buf, content.data() + offset, to_read);
        return static_cast<int>(to_read);
    }

    auto* ctx = nyfs::FsContext::get();
    auto* handle = ctx->handles().get(fi->fh);
    auto& target = handle ? handle->path : *new std::string(path);

    int result = ctx->backend()->read(target, buf, size, offset);
    if (!handle) delete &target;
    return result;
}

int nyfs_release(const char*, struct fuse_file_info* fi) {
    if (fi->fh == 0) return 0;
    nyfs::FsContext::get()->handles().close(fi->fh);
    return 0;
}

int nyfs_statfs(const char*, struct statvfs* stbuf) {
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

int nyfs_readlink(const char* path, char* buf, size_t size) {
    return nyfs::FsContext::get()->backend()->readlink(path, buf, size);
}

static fuse_operations make_nyfs_oper() {
    fuse_operations ops{};
    ops.getattr = nyfs_getattr;
    ops.readdir = nyfs_readdir;
    ops.open = nyfs_open;
    ops.read = nyfs_read;
    ops.release = nyfs_release;
    ops.statfs = nyfs_statfs;
    ops.readlink = nyfs_readlink;
    return ops;
}

const fuse_operations nyfs_oper = make_nyfs_oper();
