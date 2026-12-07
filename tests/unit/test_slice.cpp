#include "common/alloc.hpp"
#include "common/defer.hpp"
#include "common/slice.hpp"
#include "common/types.hpp"

#include <doctest/doctest.h>

using namespace ito;

TEST_CASE("slice basics, range-for, and subslice")
{
    Slice<i32> empty = {};
    CHECK(empty.is_empty());
    CHECK(empty.data == nullptr);
    i32 visited = 0;
    for (i32 v : empty) {
        (void)v;
        visited++;
    }
    CHECK(visited == 0);

    i32 raw[5] = {10, 20, 30, 40, 50};
    Slice<i32> s = slice_from_array(raw);
    CHECK(s.count == 5);
    CHECK(!s.is_empty());
    CHECK(s[0] == 10);
    CHECK(s[4] == 50);

    i32 sum = 0;
    for (i32 v : s) {
        sum += v;
    }
    CHECK(sum == 150);

    Slice<i32> mid = s.subslice(1, 3);
    CHECK(mid.count == 3);
    CHECK(mid[0] == 20);
    CHECK(mid[2] == 40);

    mid[1] = 99;
    CHECK(s[2] == 99);

    Slice<const i32> cs = mid.as_const();
    CHECK(cs.count == 3);
    CHECK(cs[1] == 99);
}

TEST_CASE("allocator slice functions return and take slices")
{
    Allocator alloc = libc_allocator();

    Slice<u32> s = alloc.calloc_slice<u32>(4);
    REQUIRE(s.data != nullptr);
    CHECK(s.count == 4);
    defer { alloc.free_slice(s); };

    for (usize i = 0; i < s.count; i++) {
        CHECK(s[i] == 0);
        s[i] = static_cast<u32>(i + 1);
    }

    Slice<u32> grown = alloc.realloc_slice(s, 8);
    REQUIRE(grown.data != nullptr);
    s = grown;
    CHECK(s.count == 8);
    CHECK(s[0] == 1);
    CHECK(s[3] == 4);

    Slice<u32> empty = alloc.alloc_slice<u32>(0);
    CHECK(empty.data == nullptr);
    CHECK(empty.is_empty());
    alloc.free_slice(empty);
}
