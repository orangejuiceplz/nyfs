#include <catch2/catch_test_macros.hpp>
#include "nyfs/util/handle_table.h"

#include <fcntl.h>

TEST_CASE("open returns unique handles") {
    nyfs::HandleTable table;

    uint64_t h1 = table.open("/a.txt", 0);
    uint64_t h2 = table.open("/b.txt", 0);
    REQUIRE(h1 != h2);
    REQUIRE(h1 > 0);
    REQUIRE(h2 > 0);
}

TEST_CASE("get returns correct info") {
    nyfs::HandleTable table;
    uint64_t h = table.open("/file.txt", O_RDONLY);

    auto* info = table.get(h);
    REQUIRE(info != nullptr);
    REQUIRE(info->path == "/file.txt");
    REQUIRE(info->flags == O_RDONLY);
}

TEST_CASE("get invalid handle returns nullptr") {
    nyfs::HandleTable table;
    REQUIRE(table.get(999) == nullptr);
}

TEST_CASE("close removes handle") {
    nyfs::HandleTable table;
    uint64_t h = table.open("/file.txt", 0);
    REQUIRE(table.count() == 1);

    table.close(h);
    REQUIRE(table.count() == 0);
    REQUIRE(table.get(h) == nullptr);
}

TEST_CASE("count tracks open handles") {
    nyfs::HandleTable table;
    REQUIRE(table.count() == 0);

    uint64_t h1 = table.open("/a", 0);
    uint64_t h2 = table.open("/b", 0);
    REQUIRE(table.count() == 2);

    table.close(h1);
    REQUIRE(table.count() == 1);

    table.close(h2);
    REQUIRE(table.count() == 0);
}

TEST_CASE("handles are monotonically increasing") {
    nyfs::HandleTable table;
    uint64_t h1 = table.open("/a", 0);
    uint64_t h2 = table.open("/b", 0);
    uint64_t h3 = table.open("/c", 0);

    REQUIRE(h2 > h1);
    REQUIRE(h3 > h2);
}
