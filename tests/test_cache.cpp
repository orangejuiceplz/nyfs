#include <catch2/catch_test_macros.hpp>
#include "nyfs/backend/cache.h"
#include "nyfs/backend/memory_backend.h"

#include <chrono>
#include <thread>
#include <unistd.h>

static std::unique_ptr<nyfs::CachingBackend> make_cached(
    size_t cap = 100, std::chrono::seconds ttl = std::chrono::seconds(60)) {
    auto inner = std::make_unique<nyfs::MemoryBackend>(getuid(), getgid());
    return std::make_unique<nyfs::CachingBackend>(std::move(inner), cap, ttl);
}

TEST_CASE("lookup caches result") {
    auto be = make_cached();
    be->create("/test.txt", 0644);

    be->lookup("/test.txt");
    be->lookup("/test.txt");

    auto s = be->stats();
    REQUIRE(s.misses == 1);
    REQUIRE(s.hits == 1);
}

TEST_CASE("write invalidates cache") {
    auto be = make_cached();
    be->create("/data.txt", 0644);

    be->lookup("/data.txt");
    auto s1 = be->stats();
    REQUIRE(s1.misses == 1);

    be->write("/data.txt", "hello", 5, 0);

    be->lookup("/data.txt");
    auto s2 = be->stats();
    REQUIRE(s2.misses == 2);
}

TEST_CASE("truncate invalidates cache") {
    auto be = make_cached();
    be->create("/t.txt", 0644);
    be->write("/t.txt", "abcdef", 6, 0);

    be->lookup("/t.txt");
    be->truncate("/t.txt", 2);
    be->lookup("/t.txt");

    auto s = be->stats();
    REQUIRE(s.misses == 2);
}

TEST_CASE("unlink invalidates cache") {
    auto be = make_cached();
    be->create("/gone.txt", 0644);
    be->lookup("/gone.txt");
    be->unlink("/gone.txt");

    auto result = be->lookup("/gone.txt");
    REQUIRE_FALSE(result.has_value());
}

TEST_CASE("rename invalidates both paths") {
    auto be = make_cached();
    be->create("/old.txt", 0644);

    be->lookup("/old.txt");
    be->rename("/old.txt", "/new.txt", 0);

    be->lookup("/new.txt");
    auto s = be->stats();
    REQUIRE(s.misses >= 2);
}

TEST_CASE("chmod invalidates cache") {
    auto be = make_cached();
    be->create("/ch.txt", 0644);

    be->lookup("/ch.txt");
    be->chmod("/ch.txt", 0600);
    be->lookup("/ch.txt");

    auto s = be->stats();
    REQUIRE(s.misses == 2);
}

TEST_CASE("TTL expiration") {
    auto be = make_cached(100, std::chrono::seconds(1));
    be->create("/ttl.txt", 0644);

    be->lookup("/ttl.txt");
    auto s1 = be->stats();
    REQUIRE(s1.hits == 0);
    REQUIRE(s1.misses == 1);

    be->lookup("/ttl.txt");
    auto s2 = be->stats();
    REQUIRE(s2.hits == 1);

    std::this_thread::sleep_for(std::chrono::milliseconds(1100));

    be->lookup("/ttl.txt");
    auto s3 = be->stats();
    REQUIRE(s3.misses == 2);
}

TEST_CASE("LRU eviction") {
    auto be = make_cached(2); // capacity 2

    be->create("/a.txt", 0644);
    be->create("/b.txt", 0644);
    be->create("/c.txt", 0644);

    be->lookup("/a.txt");
    be->lookup("/b.txt");
    be->lookup("/c.txt"); // evicts /a.txt

    auto s1 = be->stats();
    REQUIRE(s1.entries == 2);

    be->lookup("/a.txt"); // miss (was evicted)
    auto s2 = be->stats();
    REQUIRE(s2.misses == 4); // 3 initial + 1 re-lookup
}

TEST_CASE("flush clears cache") {
    auto be = make_cached();
    be->create("/f.txt", 0644);
    be->lookup("/f.txt");

    auto s1 = be->stats();
    REQUIRE(s1.entries == 1);

    be->flush();
    auto s2 = be->stats();
    REQUIRE(s2.entries == 0);
}

TEST_CASE("inner backend accessible") {
    auto be = make_cached();
    REQUIRE(be->inner() != nullptr);
}

TEST_CASE("list passes through") {
    auto be = make_cached();
    be->create("/listed.txt", 0644);

    auto entries = be->list("/");
    bool found = false;
    for (auto& e : entries)
        if (e == "listed.txt") found = true;
    REQUIRE(found);
}

TEST_CASE("read passes through") {
    auto be = make_cached();
    be->create("/rd.txt", 0644);
    be->write("/rd.txt", "abc", 3, 0);

    char buf[16]{};
    int n = be->read("/rd.txt", buf, sizeof(buf), 0);
    REQUIRE(n == 3);
    REQUIRE(std::string(buf, n) == "abc");
}
