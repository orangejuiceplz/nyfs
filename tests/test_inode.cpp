#include <catch2/catch_test_macros.hpp>
#include "nyfs/core/inode.h"

#include <cstring>

TEST_CASE("default inode") {
    nyfs::Inode node;

    REQUIRE(node.type == nyfs::InodeType::File);
    REQUIRE(node.mode == 0644);
    REQUIRE(node.nlink == 1);
    REQUIRE(node.uid == 0);
    REQUIRE(node.gid == 0);
    REQUIRE(node.size() == 0);
    REQUIRE(node.data.empty());
    REQUIRE(node.children.empty());
    REQUIRE(node.xattrs.empty());
}

TEST_CASE("fill_stat") {
    nyfs::Inode node;
    node.type = nyfs::InodeType::Directory;
    node.mode = S_IFDIR | 0755;
    node.uid = 1000;
    node.gid = 1000;
    node.nlink = 3;
    node.data.resize(4096);

    struct stat st{};
    node.fill_stat(&st);

    REQUIRE(st.st_mode == (S_IFDIR | 0755));
    REQUIRE(st.st_nlink == 3);
    REQUIRE(st.st_uid == 1000);
    REQUIRE(st.st_gid == 1000);
    REQUIRE(st.st_size == 4096);
    REQUIRE(st.st_blksize == 4096);
    REQUIRE(st.st_blocks == (4096 + 511) / 512);
}

TEST_CASE("touch methods update timestamps") {
    nyfs::Inode node;

    auto old_mtime = node.mtime;
    struct timespec delay = {0, 1000000}; // 1ms
    nanosleep(&delay, nullptr);

    node.touch_modify();
    REQUIRE((node.mtime.tv_sec > old_mtime.tv_sec ||
             (node.mtime.tv_sec == old_mtime.tv_sec &&
              node.mtime.tv_nsec > old_mtime.tv_nsec)));
    REQUIRE(node.ctime.tv_sec == node.mtime.tv_sec);

    auto old_atime = node.atime;
    nanosleep(&delay, nullptr);
    node.touch_access();
    REQUIRE((node.atime.tv_sec > old_atime.tv_sec ||
             (node.atime.tv_sec == old_atime.tv_sec &&
              node.atime.tv_nsec > old_atime.tv_nsec)));
}

TEST_CASE("size tracks data vector") {
    nyfs::Inode node;
    REQUIRE(node.size() == 0);

    node.data.assign({'h', 'e', 'l', 'l', 'o'});
    REQUIRE(node.size() == 5);

    node.data.clear();
    REQUIRE(node.size() == 0);
}
