#include <catch2/catch_test_macros.hpp>
#include "nyfs/backend/memory_backend.h"

#include <cerrno>
#include <cstring>
#include <unistd.h>

static std::unique_ptr<nyfs::MemoryBackend> make_backend() {
    return std::make_unique<nyfs::MemoryBackend>(getuid(), getgid());
}

TEST_CASE("root exists") {
    auto be = make_backend();
    auto root = be->lookup("/");
    REQUIRE(root.has_value());
    REQUIRE(root->type == nyfs::InodeType::Directory);
}

TEST_CASE("create and lookup file") {
    auto be = make_backend();
    REQUIRE(be->create("/newfile.txt", 0644) == 0);

    auto node = be->lookup("/newfile.txt");
    REQUIRE(node.has_value());
    REQUIRE(node->type == nyfs::InodeType::File);
}

TEST_CASE("create duplicate fails") {
    auto be = make_backend();
    REQUIRE(be->create("/dup", 0644) == 0);
    REQUIRE(be->create("/dup", 0644) == -EEXIST);
}

TEST_CASE("write and read") {
    auto be = make_backend();
    be->create("/data.txt", 0644);

    const char* msg = "hello world";
    int written = be->write("/data.txt", msg, strlen(msg), 0);
    REQUIRE(written == static_cast<int>(strlen(msg)));

    char buf[64]{};
    int read = be->read("/data.txt", buf, sizeof(buf), 0);
    REQUIRE(read == static_cast<int>(strlen(msg)));
    REQUIRE(std::string(buf, read) == "hello world");
}

TEST_CASE("read at offset") {
    auto be = make_backend();
    be->create("/off.txt", 0644);
    be->write("/off.txt", "abcdef", 6, 0);

    char buf[16]{};
    int n = be->read("/off.txt", buf, 3, 2);
    REQUIRE(n == 3);
    REQUIRE(std::string(buf, n) == "cde");
}

TEST_CASE("truncate") {
    auto be = make_backend();
    be->create("/trunc.txt", 0644);
    be->write("/trunc.txt", "abcdef", 6, 0);
    REQUIRE(be->truncate("/trunc.txt", 3) == 0);

    auto node = be->lookup("/trunc.txt");
    REQUIRE(node->size() == 3);
}

TEST_CASE("mkdir and list") {
    auto be = make_backend();
    REQUIRE(be->mkdir("/subdir", 0755) == 0);

    auto entries = be->list("/");
    bool found = false;
    for (auto& e : entries)
        if (e == "subdir") found = true;
    REQUIRE(found);
}

TEST_CASE("unlink removes file") {
    auto be = make_backend();
    be->create("/gone.txt", 0644);
    REQUIRE(be->unlink("/gone.txt") == 0);
    REQUIRE_FALSE(be->lookup("/gone.txt").has_value());
}

TEST_CASE("rmdir removes directory") {
    auto be = make_backend();
    be->mkdir("/emptydir", 0755);
    REQUIRE(be->rmdir("/emptydir") == 0);
    REQUIRE_FALSE(be->lookup("/emptydir").has_value());
}

TEST_CASE("rmdir non-empty fails") {
    auto be = make_backend();
    be->mkdir("/full", 0755);
    be->create("/full/file", 0644);
    REQUIRE(be->rmdir("/full") == -ENOTEMPTY);
}

TEST_CASE("rename") {
    auto be = make_backend();
    be->create("/old.txt", 0644);
    be->write("/old.txt", "data", 4, 0);

    REQUIRE(be->rename("/old.txt", "/new.txt", 0) == 0);
    REQUIRE_FALSE(be->lookup("/old.txt").has_value());

    auto node = be->lookup("/new.txt");
    REQUIRE(node.has_value());
}

TEST_CASE("symlink and readlink") {
    auto be = make_backend();
    be->create("/target.txt", 0644);
    REQUIRE(be->symlink("/target.txt", "/link.txt") == 0);

    auto node = be->lookup("/link.txt");
    REQUIRE(node.has_value());
    REQUIRE(node->type == nyfs::InodeType::Symlink);

    char buf[256]{};
    int n = be->readlink("/link.txt", buf, sizeof(buf));
    REQUIRE(n == 0);
    REQUIRE(std::string(buf) == "/target.txt");
}

TEST_CASE("hard link increments nlink") {
    auto be = make_backend();
    be->create("/orig.txt", 0644);
    be->write("/orig.txt", "shared", 6, 0);

    REQUIRE(be->link("/orig.txt", "/hard.txt") == 0);

    auto orig = be->lookup("/orig.txt");
    REQUIRE(orig->nlink == 2);

    char buf[16]{};
    int n = be->read("/hard.txt", buf, sizeof(buf), 0);
    REQUIRE(std::string(buf, n) == "shared");
}

TEST_CASE("chmod") {
    auto be = make_backend();
    be->create("/perm.txt", 0644);
    REQUIRE(be->chmod("/perm.txt", 0600) == 0);

    auto node = be->lookup("/perm.txt");
    REQUIRE((node->mode & 0777) == 0600);
}

TEST_CASE("xattr operations") {
    auto be = make_backend();
    be->create("/xa.txt", 0644);

    REQUIRE(be->setxattr("/xa.txt", "user.test", "val", 3, 0) == 0);

    char buf[64]{};
    int n = be->getxattr("/xa.txt", "user.test", buf, sizeof(buf));
    REQUIRE(n == 3);
    REQUIRE(std::string(buf, 3) == "val");

    char list_buf[256]{};
    int ln = be->listxattr("/xa.txt", list_buf, sizeof(list_buf));
    REQUIRE(ln > 0);

    REQUIRE(be->removexattr("/xa.txt", "user.test") == 0);
    REQUIRE(be->getxattr("/xa.txt", "user.test", buf, sizeof(buf)) == -ENODATA);
}

TEST_CASE("lookup nonexistent returns nullopt") {
    auto be = make_backend();
    REQUIRE_FALSE(be->lookup("/nope").has_value());
}

TEST_CASE("inode count") {
    auto be = make_backend();
    size_t initial = be->inode_count();
    be->create("/a.txt", 0644);
    be->create("/b.txt", 0644);
    REQUIRE(be->inode_count() == initial + 2);
}
