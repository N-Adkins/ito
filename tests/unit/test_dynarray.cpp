#include "common/defer.hpp"
#include "common/dynarray.hpp"
#include "common/types.hpp"
#include "support/mock_allocator.hpp"

#include <doctest/doctest.h>

using namespace ito;
using ito::test::MockAllocator;

TEST_CASE("dynarray empty, destroy, and get bounds")
{
    MockAllocator mock = {};
    DynArray<i32> arr = {mock.allocator()};

    CHECK(arr.is_empty());
    CHECK(arr.items == nullptr);
    CHECK(arr.capacity == 0);
    CHECK(arr.as_slice().is_empty());

    i32 visited = 0;
    for (i32 v : arr) {
        (void)v;
        visited++;
    }
    CHECK(visited == 0);

    i32 out = 777;
    CHECK(!arr.get(0, &out));
    CHECK(out == 777);

    arr.destroy();
    arr.destroy();
    CHECK(mock.alloc_count == 0);
    CHECK(mock.live_bytes == 0);
}

TEST_CASE("dynarray push, growth, get, pop, last, clear, and iteration")
{
    MockAllocator mock = {};
    {
        DynArray<u64> arr = {mock.allocator()};
        defer { arr.destroy(); };

        for (usize i = 0; i < 40; i++) {
            REQUIRE(arr.push(i * 10ULL));
        }

        CHECK(arr.size == 40);
        CHECK(arr.capacity == 64);
        CHECK(!arr.is_empty());
        CHECK(arr[0] == 0);
        CHECK(arr[39] == 390);
        CHECK(arr.last() == 390);

        u64 val = 0;
        CHECK(arr.get(15, &val));
        CHECK(val == 150);
        CHECK(!arr.get(40, &val));
        CHECK(val == 150);

        u64 sum = 0;
        for (u64 x : arr) {
            sum += x;
        }
        CHECK(sum == 7800);

        CHECK(arr.pop() == 390);
        CHECK(arr.size == 39);
        CHECK(arr.last() == 380);

        Slice<const u64> s = arr.as_const_slice();
        CHECK(s.len == 39);
        CHECK(s[38] == 380);

        usize cap_before_clear = arr.capacity;
        arr.clear();
        CHECK(arr.is_empty());
        CHECK(arr.capacity == cap_before_clear);
    }

    CHECK(mock.live_bytes == 0);
    CHECK(mock.alloc_count == mock.free_count);
}

TEST_CASE("dynarray reserve, append, and self-aliasing")
{
    MockAllocator mock = {};
    {
        DynArray<i32> arr = {mock.allocator()};
        defer { arr.destroy(); };

        REQUIRE(arr.reserve(16));
        CHECK(arr.capacity == 16);
        for (i32 i = 0; i < 16; i++) {
            REQUIRE(arr.push(i + 1));
        }

        // Push aliased element right when realloc triggers (16 -> 32)
        REQUIRE(arr.push(arr[0]));
        CHECK(arr.size == 17);
        CHECK(arr[16] == 1);

        i32 extra[3] = {100, 200, 300};
        REQUIRE(arr.append(Slice<i32>::from_array(extra).as_const()));
        CHECK(arr.size == 20);
        CHECK(arr[17] == 100);
        CHECK(arr[19] == 300);

        // Append empty slice is a no-op
        REQUIRE(arr.append(Slice<const i32>{}));
        CHECK(arr.size == 20);

        // Self-append across realloc (20 + 20 = 40 > 32)
        REQUIRE(arr.append(arr.as_const_slice()));
        CHECK(arr.size == 40);
        CHECK(arr[20] == 1);
        CHECK(arr[36] == 1);
        CHECK(arr[39] == 300);
    }

    CHECK(mock.live_bytes == 0);
    CHECK(mock.alloc_count == mock.free_count);
}

TEST_CASE("dynarray OOM preserves existing data")
{
    MockAllocator mock = {.fail_after = 1};
    {
        DynArray<u32> arr = {mock.allocator()};
        defer { arr.destroy(); };

        for (u32 i = 0; i < 16; i++) {
            REQUIRE(arr.push(i + 1));
        }
        CHECK(arr.capacity == 16);

        // Next growth (16 -> 32) fails
        CHECK(!arr.push(999));
        CHECK(!arr.reserve(64));
        CHECK(arr.size == 16);
        CHECK(arr.capacity == 16);
        CHECK(arr[0] == 1);
        CHECK(arr[15] == 16);
    }

    CHECK(mock.live_bytes == 0);
    CHECK(mock.alloc_count == mock.free_count);
}
