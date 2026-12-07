#include "common/defer.hpp"
#include "common/hashmap.hpp"
#include "common/strview.hpp"
#include "common/types.hpp"
#include "support/mock_allocator.hpp"

#include <doctest/doctest.h>

using namespace ito;
using ito::test::MockAllocator;

namespace
{

struct CollidingKey {
    u32 id = 0;
    u64 forced_hash = 0;

    bool operator==(const CollidingKey& other) const
    {
        return id == other.id;
    }
};

u64 hash_key(const CollidingKey& k)
{
    return k.forced_hash;
}

} // namespace

TEST_CASE("hashmap empty, insert, overwrite, get, find, and iteration")
{
    MockAllocator mock = {};
    {
        HashMap<StrView, i32> map = HashMap<StrView, i32>::create(mock.allocator());
        defer { map.destroy(); };

        CHECK(map.is_empty());
        CHECK(map.find(StrView::from_literal("proc")) == nullptr);
        CHECK(!map.contains(StrView::from_literal("proc")));
        CHECK(!map.remove(StrView::from_literal("proc")));

        usize empty_iter = 0;
        for (const auto& b : map) {
            (void)b;
            empty_iter++;
        }
        CHECK(empty_iter == 0);

        StrView k_proc = StrView::from_literal("proc");
        StrView k_thread = StrView::from_literal("thread");
        StrView k_yield = StrView::from_literal("yield");

        REQUIRE(map.insert(k_proc, 1));
        REQUIRE(map.insert(k_thread, 2));
        REQUIRE(map.insert(k_yield, 3));
        CHECK(map.size == 3);

        // overwriting existing key does not change size
        REQUIRE(map.insert(k_thread, 20));
        CHECK(map.size == 3);

        i32 val = 0;
        CHECK(map.get(k_proc, &val));
        CHECK(val == 1);
        CHECK(map.get(k_thread, &val));
        CHECK(val == 20);
        CHECK(!map.get(StrView::from_literal("race"), &val));
        CHECK(val == 20);

        i32* found = map.find(k_yield);
        REQUIRE(found != nullptr);
        *found = 30;
        CHECK(map.get(k_yield, &val));
        CHECK(val == 30);

        i32 sum = 0;
        usize count = 0;
        for (const auto& b : map) {
            sum += b.value;
            count++;
        }
        CHECK(count == 3);
        CHECK(sum == 51);

        usize cap = map.buckets.count;
        map.clear();
        CHECK(map.is_empty());
        CHECK(map.buckets.count == cap);
        CHECK(!map.contains(k_proc));
    }

    CHECK(mock.live_bytes == 0);
    CHECK(mock.alloc_count == mock.free_count);
}

TEST_CASE("hashmap growth and rehashing")
{
    MockAllocator mock = {};
    {
        HashMap<u32, u64> map = HashMap<u32, u64>::create(mock.allocator());
        defer { map.destroy(); };

        for (u32 i = 0; i < 100; i++) {
            REQUIRE(map.insert(i, static_cast<u64>(i) * 100ULL));
        }

        CHECK(map.size == 100);
        CHECK(map.buckets.count >= 128);

        for (u32 i = 0; i < 100; i++) {
            u64 val = 0;
            REQUIRE(map.get(i, &val));
            CHECK(val == static_cast<u64>(i) * 100ULL);
        }
    }

    CHECK(mock.live_bytes == 0);
    CHECK(mock.alloc_count == mock.free_count);
}

TEST_CASE("hashmap backward-shift deletion with collisions and wraparound")
{
    MockAllocator mock = {};
    {
        HashMap<CollidingKey, i32> map = HashMap<CollidingKey, i32>::create(mock.allocator());
        defer { map.destroy(); };

        // forced wraparound
        CollidingKey a = {.id = 1, .forced_hash = 15};
        CollidingKey b = {.id = 2, .forced_hash = 15};
        CollidingKey c = {.id = 3, .forced_hash = 15};
        CollidingKey d = {.id = 4, .forced_hash = 0}; // normalizes to hash 1

        REQUIRE(map.insert(a, 10));
        REQUIRE(map.insert(b, 20));
        REQUIRE(map.insert(c, 30));
        REQUIRE(map.insert(d, 40));
        CHECK(map.size == 4);

        // intentionally remove head of probe chain
        CHECK(map.remove(a));
        CHECK(!map.remove(a));
        CHECK(map.size == 3);
        CHECK(!map.contains(a));

        i32 val = 0;
        CHECK(map.get(b, &val));
        CHECK(val == 20);
        CHECK(map.get(c, &val));
        CHECK(val == 30);
        CHECK(map.get(d, &val));
        CHECK(val == 40);

        CHECK(map.remove(b));
        CHECK(map.remove(d));
        CHECK(map.size == 1);
        CHECK(map.get(c, &val));
        CHECK(val == 30);
    }

    CHECK(mock.live_bytes == 0);
    CHECK(mock.alloc_count == mock.free_count);
}

TEST_CASE("hashmap OOM preserves existing entries")
{
    MockAllocator mock = {.fail_after = 1};
    {
        HashMap<u32, u32> map = HashMap<u32, u32>::create(mock.allocator());
        defer { map.destroy(); };

        // 16 buckets * 70% = 11 entries fit before first grow
        for (u32 i = 0; i < 11; i++) {
            REQUIRE(map.insert(i, i + 100));
        }
        CHECK(map.buckets.count == 16);

        // 12th entry triggers OOM
        CHECK(!map.insert(11, 111));
        CHECK(map.size == 11);
        CHECK(map.buckets.count == 16);

        for (u32 i = 0; i < 11; i++) {
            u32 val = 0;
            REQUIRE(map.get(i, &val));
            CHECK(val == i + 100);
        }
    }

    CHECK(mock.live_bytes == 0);
    CHECK(mock.alloc_count == mock.free_count);
}
