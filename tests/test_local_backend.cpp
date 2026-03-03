#include <catch2/catch_test_macros.hpp>
#include "nyfs/backend/local_backend.h"

#include <cerrno>
#include <cstring>
#include <filesystem>
#include <unistd.h>

static std::filesystem::path make_temp_dir() {
    auto base = std::filesystem::temp_directory_path() / "nyfs_test_local";
    std::filesystem::remove_all(base);
    std::filesystem::create_directories(base);
    return base;
}

static std::unique_ptr<nyfs::LocalBackend> make_backend() {
    return std::make_unique<nyfs::LocalBackend>(make_temp_dir());
}

TEST_CASE("local: root exists") {
    auto be = make_backend();
    auto root = be->lookup("/");
    REQUIRE(root.has_value());
    REQUIRE(root->type == nyfs::InodeType::Directory);
}

TEST_CASE("local: create and lookup file") {
    auto be = make_backend();
    REQUIRE(be->create("/test.txt", 0644) == 0);

    auto node = be->lookup("/test.txt");
    REQUIRE(node.has_value());
    REQUIRE(node->type == nyfs::InodeType::File);
}

TEST_CASE("local: write and read") {
    auto be = make_backend();
    be->create("/data.txt", 0644);

    const char* msg = "persistence";
    int w = be->write("/data.txt", msg, strlen(msg), 0);
    REQUIRE(w == static_cast<int>(strlen(msg)));

    char buf[64]{};
    int r = be->read("/data.txt", buf, sizeof(buf), 0);
    REQUIRE(r == static_cast<int>(strlen(msg)));
    REQUIRE(std::string(buf, r) == "persistence");
}

TEST_CASE("local: mkdir and list") {
    auto be = make_backend();
    REQUIRE(be->mkdir("/subdir", 0755) == 0);

    auto entries = be->list("/");
    bool found = false;
    for (auto& e : entries)
        if (e == "subdir") found = true;
    REQUIRE(found);
}

TEST_CASE("local: unlink") {
    auto be = make_backend();
    be->create("/rm.txt", 0644);
    REQUIRE(be->unlink("/rm.txt") == 0);
    REQUIRE_FALSE(be->lookup("/rm.txt").has_value());
}

TEST_CASE("local: rmdir") {
    auto be = make_backend();
    be->mkdir("/empty", 0755);
    REQUIRE(be->rmdir("/empty") == 0);
    REQUIRE_FALSE(be->lookup("/empty").has_value());
}

TEST_CASE("local: rename") {
    auto be = make_backend();
    be->create("/before.txt", 0644);
    be->write("/before.txt", "data", 4, 0);

    REQUIRE(be->rename("/before.txt", "/after.txt", 0) == 0);
    REQUIRE_FALSE(be->lookup("/before.txt").has_value());

    char buf[16]{};
    int n = be->read("/after.txt", buf, sizeof(buf), 0);
    REQUIRE(n == 4);
}

TEST_CASE("local: truncate") {
    auto be = make_backend();
    be->create("/tr.txt", 0644);
    be->write("/tr.txt", "abcdef", 6, 0);

    REQUIRE(be->truncate("/tr.txt", 2) == 0);

    auto node = be->lookup("/tr.txt");
    REQUIRE(node->size() == 2);
}

TEST_CASE("local: symlink and readlink") {
    auto be = make_backend();
    be->create("/real.txt", 0644);
    REQUIRE(be->symlink("real.txt", "/sym.txt") == 0);

    auto node = be->lookup("/sym.txt");
    REQUIRE(node.has_value());
    REQUIRE(node->type == nyfs::InodeType::Symlink);

    char buf[256]{};
    REQUIRE(be->readlink("/sym.txt", buf, sizeof(buf)) == 0);
    REQUIRE(std::string(buf) == "real.txt");
}

TEST_CASE("local: hard link") {
    auto be = make_backend();
    be->create("/original.txt", 0644);
    be->write("/original.txt", "shared", 6, 0);

    REQUIRE(be->link("/original.txt", "/linked.txt") == 0);

    char buf[16]{};
    int n = be->read("/linked.txt", buf, sizeof(buf), 0);
    REQUIRE(std::string(buf, n) == "shared");

    auto orig = be->lookup("/original.txt");
    REQUIRE(orig->nlink == 2);
}

TEST_CASE("local: chmod") {
    auto be = make_backend();
    be->create("/perm.txt", 0644);
    REQUIRE(be->chmod("/perm.txt", 0600) == 0);

    auto node = be->lookup("/perm.txt");
    REQUIRE((node->mode & 0777) == 0600);
}

TEST_CASE("local: statfs") {
    auto be = make_backend();
    struct statvfs st{};
    REQUIRE(be->statfs(&st) == 0);
    REQUIRE(st.f_bsize > 0);
}

TEST_CASE("local: lookup nonexistent") {
    auto be = make_backend();
    REQUIRE_FALSE(be->lookup("/nope").has_value());
}
