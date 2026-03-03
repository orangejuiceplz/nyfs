#pragma once

#include <ctime>
#include <string>
#include <sys/stat.h>
#include <unordered_map>
#include <vector>

namespace nyfs {

enum class InodeType { File, Directory, Symlink };

struct Inode {
    InodeType type = InodeType::File;
    mode_t mode = 0644;
    uid_t uid = 0;
    gid_t gid = 0;
    nlink_t nlink = 1;
    std::vector<char> data;
    std::vector<std::string> children;
    std::unordered_map<std::string, std::vector<char>> xattrs;

    struct timespec atime{};
    struct timespec mtime{};
    struct timespec ctime{};

    Inode() { touch_all(); }

    size_t size() const { return data.size(); }

    void touch_all() {
        clock_gettime(CLOCK_REALTIME, &atime);
        mtime = atime;
        ctime = atime;
    }

    void touch_modify() {
        clock_gettime(CLOCK_REALTIME, &mtime);
        ctime = mtime;
    }

    void touch_access() {
        clock_gettime(CLOCK_REALTIME, &atime);
    }

    void fill_stat(struct stat* stbuf) const {
        stbuf->st_mode = mode;
        stbuf->st_nlink = nlink;
        stbuf->st_uid = uid;
        stbuf->st_gid = gid;
        stbuf->st_size = static_cast<off_t>(data.size());
        stbuf->st_atim = atime;
        stbuf->st_mtim = mtime;
        stbuf->st_ctim = ctime;
        stbuf->st_blksize = 4096;
        stbuf->st_blocks = (stbuf->st_size + 511) / 512;
    }
};

} // namespace nyfs
