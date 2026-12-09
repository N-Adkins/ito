#include "common/arena.hpp"
#include "common/defer.hpp"
#include "common/types.hpp"
#include "support/mock_allocator.hpp"

#include <doctest/doctest.h>

#include <string.h>

using namespace ito;
using ito::test::MockAllocator;

TEST_CASE("arena create and destroy empty")
{
    MockAllocator mock = {};
    Arena arena = Arena::create(mock.allocator(), 0);

    CHECK(arena.block_size == ARENA_DEFAULT_BLOCK_SIZE);
    CHECK(arena.head == nullptr);
    CHECK(mock.alloc_count == 0);

    arena.destroy();
    arena.destroy();

    CHECK(mock.live_bytes == 0);
    CHECK(mock.free_count == 0);
}

TEST_CASE("arena basic alloc, zalloc, and array")
{
    MockAllocator mock = {};
    {
        Arena arena = Arena::create(mock.allocator(), 256);
        defer { arena.destroy(); };

        CHECK(arena.alloc_raw(0, 1) == nullptr);
        CHECK(arena.calloc_raw(0, sizeof(i32), alignof(i32)) == nullptr);
        CHECK(arena.calloc_raw(4, 0, alignof(i32)) == nullptr);
        CHECK(mock.alloc_count == 0);

        i32* a = arena.alloc<i32>();
        i32* b = arena.zalloc<i32>();
        REQUIRE(a != nullptr);
        REQUIRE(b != nullptr);
        CHECK(a != b);
        CHECK(*b == 0);

        *a = 12345;
        *b = -99;
        CHECK(*a == 12345);
        CHECK(*b == -99);

        Slice<u64> arr = arena.alloc_slice<u64>(8);
        REQUIRE(arr.data != nullptr);
        CHECK(arr.len == 8);
        for (usize i = 0; i < arr.len; i++) {
            CHECK(arr[i] == 0);
            arr[i] = (i + 1) * 100ULL;
        }
        for (usize i = 0; i < arr.len; i++) {
            CHECK(arr[i] == (i + 1) * 100ULL);
        }

        Slice<u64> empty = arena.alloc_slice<u64>(0);
        CHECK(empty.data == nullptr);
        CHECK(empty.is_empty());
    }

    CHECK(mock.live_bytes == 0);
    CHECK(mock.alloc_count == mock.free_count);
}

TEST_CASE("arena alignment")
{
    MockAllocator mock = {};
    {
        Arena arena = Arena::create(mock.allocator(), 512);
        defer { arena.destroy(); };

        u8* b1 = arena.alloc<u8>();
        u32* val32 = arena.alloc<u32>();
        u8* b2 = arena.alloc<u8>();
        u64* val64 = arena.alloc<u64>();
        u8* b3 = arena.alloc<u8>();
        max_align_t* ma = arena.alloc<max_align_t>();

        REQUIRE(b1 != nullptr);
        REQUIRE(val32 != nullptr);
        REQUIRE(b2 != nullptr);
        REQUIRE(val64 != nullptr);
        REQUIRE(b3 != nullptr);
        REQUIRE(ma != nullptr);

        CHECK(reinterpret_cast<uptr>(val32) % alignof(u32) == 0);
        CHECK(reinterpret_cast<uptr>(val64) % alignof(u64) == 0);
        CHECK(reinterpret_cast<uptr>(ma) % alignof(max_align_t) == 0);

        *b1 = 0xAA;
        *val32 = 0xDEADBEEFu;
        *b2 = 0xBB;
        *val64 = 0x1122334455667788ULL;
        *b3 = 0xCC;

        CHECK(*b1 == 0xAA);
        CHECK(*val32 == 0xDEADBEEFu);
        CHECK(*b2 == 0xBB);
        CHECK(*val64 == 0x1122334455667788ULL);
        CHECK(*b3 == 0xCC);
    }

    CHECK(mock.live_bytes == 0);
}

TEST_CASE("arena multiple blocks")
{
    MockAllocator mock = {};
    {
        Arena arena = Arena::create(mock.allocator(), 64);
        defer { arena.destroy(); };

        u64* ptrs[32];
        for (usize i = 0; i < 32; i++) {
            ptrs[i] = arena.alloc<u64>();
            REQUIRE(ptrs[i] != nullptr);
            *ptrs[i] = i * 7ULL + 1ULL;
        }

        CHECK(mock.alloc_count > 1);

        for (usize i = 0; i < 32; i++) {
            CHECK(*ptrs[i] == i * 7ULL + 1ULL);
        }
    }

    CHECK(mock.live_bytes == 0);
    CHECK(mock.alloc_count == mock.free_count);
}

TEST_CASE("arena oversized allocation")
{
    MockAllocator mock = {};
    {
        Arena arena = Arena::create(mock.allocator(), 64);
        defer { arena.destroy(); };

        u32* small_before = arena.alloc<u32>();
        REQUIRE(small_before != nullptr);
        *small_before = 0x12345678u;

        u8* big = static_cast<u8*>(arena.alloc_raw(256, alignof(max_align_t)));
        REQUIRE(big != nullptr);
        CHECK(reinterpret_cast<uptr>(big) % alignof(max_align_t) == 0);
        memset(big, 0x5A, 256);

        usize allocs_after_big = mock.alloc_count;
        u32* small_after = arena.alloc<u32>();
        REQUIRE(small_after != nullptr);
        *small_after = 0x87654321u;

        CHECK(mock.alloc_count == allocs_after_big);
        CHECK(*small_before == 0x12345678u);
        CHECK(*small_after == 0x87654321u);
        for (usize i = 0; i < 256; i++) {
            CHECK(big[i] == 0x5A);
        }
    }

    CHECK(mock.live_bytes == 0);
    CHECK(mock.alloc_count == mock.free_count);
}

TEST_CASE("arena OOM returns null")
{
    MockAllocator mock = {.fail_after = 1};
    {
        Arena arena = Arena::create(mock.allocator(), 64);
        defer { arena.destroy(); };

        u64* first = arena.alloc<u64>();
        REQUIRE(first != nullptr);
        *first = 0xCAFEBABEULL;

        void* failed = arena.alloc_raw(128, alignof(max_align_t));
        CHECK(failed == nullptr);
        CHECK(*first == 0xCAFEBABEULL);
    }

    CHECK(mock.live_bytes == 0);
    CHECK(mock.alloc_count == mock.free_count);
}

TEST_CASE("arena reset")
{
    MockAllocator mock = {};
    {
        Arena arena = Arena::create(mock.allocator(), 64);
        defer { arena.destroy(); };

        arena.reset();

        for (usize i = 0; i < 16; i++) {
            REQUIRE(arena.alloc<u64>() != nullptr);
        }
        CHECK(mock.alloc_count > 1);

        arena.reset();
        REQUIRE(arena.head != nullptr);
        CHECK(arena.head->next == nullptr);
        CHECK(arena.head->used == 0);

        usize allocs_before = mock.alloc_count;
        u64* reused = arena.zalloc<u64>();
        REQUIRE(reused != nullptr);
        CHECK(*reused == 0);
        CHECK(mock.alloc_count == allocs_before);
    }

    CHECK(mock.live_bytes == 0);
    CHECK(mock.alloc_count == mock.free_count);
}

TEST_CASE("arena fmt")
{
    MockAllocator mock = {};
    {
        Arena arena = Arena::create(mock.allocator(), 64);
        defer { arena.destroy(); };

        StrView name = StrView::from_literal("thing");
        StrView msg = arena.fmt("transient '" ITO_SV_FMT "' used after yield on line %d",
                                ITO_SV_ARG(name), 42);
        CHECK(msg == StrView::from_literal("transient 'thing' used after yield on line 42"));
        CHECK(msg.raw[msg.len] == '\0');

        StrView empty_sv = {};
        StrView empty_msg = arena.fmt("[" ITO_SV_FMT "]", ITO_SV_ARG(empty_sv));
        CHECK(empty_msg == StrView::from_literal("[]"));

        StrView blank = arena.fmt("%s", "");
        CHECK(blank.is_empty());
        CHECK(blank.raw != nullptr);
    }

    CHECK(mock.live_bytes == 0);
    CHECK(mock.alloc_count == mock.free_count);
}
