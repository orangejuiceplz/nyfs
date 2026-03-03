#include <catch2/catch_test_macros.hpp>
#include "nyfs/util/trash.h"
#include "nyfs/backend/memory_backend.h"

#include <unistd.h>

static std::unique_ptr<nyfs::MemoryBackend> make_backend() {
    return std::make_unique<nyfs::MemoryBackend>(getuid(), getgid());
}

TEST_CASE("is_trash_path detects trash") {
    REQUIRE(nyfs::Trash::is_trash_path("/.Trash"));
    REQUIRE(nyfs::Trash::is_trash_path("/.Trash/file.txt"));
    REQUIRE(nyfs::Trash::is_trash_path("/.Trash/sub/deep"));
    REQUIRE_FALSE(nyfs::Trash::is_trash_path("/"));
    REQUIRE_FALSE(nyfs::Trash::is_trash_path("/regular/file"));
    REQUIRE_FALSE(nyfs::Trash::is_trash_path("/.Trashmore"));
}

TEST_CASE("move_to_trash creates .Trash and moves file") {
    auto be = make_backend();
    be->create("/victim.txt", 0644);
    be->write("/victim.txt", "data", 4, 0);

    REQUIRE(nyfs::Trash::move_to_trash(be.get(), "/victim.txt") == 0);
    REQUIRE_FALSE(be->lookup("/victim.txt").has_value());

    auto trash = be->lookup("/.Trash");
    REQUIRE(trash.has_value());
    REQUIRE(trash->type == nyfs::InodeType::Directory);

    auto entries = be->list("/.Trash");
    REQUIRE(entries.size() == 1);
    REQUIRE(entries[0].starts_with("victim.txt."));
}

TEST_CASE("permanent_delete removes file") {
    auto be = make_backend();
    be->create("/kill.txt", 0644);

    REQUIRE(nyfs::Trash::permanent_delete(be.get(), "/kill.txt") == 0);
    REQUIRE_FALSE(be->lookup("/kill.txt").has_value());
}

TEST_CASE("permanent_delete removes directory") {
    auto be = make_backend();
    be->mkdir("/killdir", 0755);

    REQUIRE(nyfs::Trash::permanent_delete(be.get(), "/killdir") == 0);
    REQUIRE_FALSE(be->lookup("/killdir").has_value());
}

TEST_CASE("permanent_delete nonexistent returns ENOENT") {
    auto be = make_backend();
    REQUIRE(nyfs::Trash::permanent_delete(be.get(), "/nope") == -ENOENT);
}

TEST_CASE("trash entry name format") {
    auto name = nyfs::Trash::trash_entry_name("", "file.txt");
    REQUIRE(name.starts_with("file.txt."));
    REQUIRE(name.size() > strlen("file.txt."));
}
