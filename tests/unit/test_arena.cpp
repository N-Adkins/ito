#include "common/alloc.hpp"
#include "common/arena.hpp"
#include "common/defer.hpp"
#include "common/types.hpp"

#include <doctest/doctest.h>

#include <string.h>

using namespace ito;

namespace
{

struct MockAllocState {
    usize alloc_count = 0;
    usize free_count = 0;
    usize live_bytes = 0;
    usize fail_after = 0;
};

extern "C" {

static void *mock_realloc(void *userdata, void *ptr, usize old_size, usize new_size)
{
    MockAllocState *state = static_cast<MockAllocState *>(userdata);

    if (new_size == 0) {
        if (ptr != nullptr) {
            CHECK(state->live_bytes >= old_size);
            state->live_bytes -= old_size;
            state->free_count++;
        }
        return ito_default_realloc(nullptr, ptr, old_size, 0);
    }

    if (state->fail_after > 0 && state->alloc_count >= state->fail_after) {
        return nullptr;
    }

    void *res = ito_default_realloc(nullptr, ptr, old_size, new_size);
    if (res != nullptr) {
        if (ptr == nullptr) {
            state->alloc_count++;
        } else {
            state->live_bytes -= old_size;
        }
        state->live_bytes += new_size;
    }
    return res;
}
} // extern "C"

Allocator make_mock_allocator(MockAllocState *state)
{
    return Allocator{
        .raw =
            ItoAllocator{
                .realloc_pfn = mock_realloc,
                .userdata = state,
            },
    };
}

} // namespace

TEST_CASE("arena create and destroy empty")
{
    MockAllocState state = {};
    Arena arena = Arena::create(make_mock_allocator(&state), 0);

    CHECK(arena.block_size == ARENA_DEFAULT_BLOCK_SIZE);
    CHECK(arena.head == nullptr);
    CHECK(state.alloc_count == 0);

    arena.destroy();
    arena.destroy();

    CHECK(state.live_bytes == 0);
    CHECK(state.free_count == 0);
}

TEST_CASE("arena basic alloc, zalloc, and array")
{
    MockAllocState state = {};
    {
        Arena arena = Arena::create(make_mock_allocator(&state), 256);
        defer { arena.destroy(); };

        CHECK(arena.alloc_raw(0, 1) == nullptr);
        CHECK(arena.calloc_raw(0, sizeof(i32), alignof(i32)) == nullptr);
        CHECK(arena.calloc_raw(4, 0, alignof(i32)) == nullptr);
        CHECK(state.alloc_count == 0);

        i32 *a = arena.alloc<i32>();
        i32 *b = arena.zalloc<i32>();
        REQUIRE(a != nullptr);
        REQUIRE(b != nullptr);
        CHECK(a != b);
        CHECK(*b == 0);

        *a = 12345;
        *b = -99;
        CHECK(*a == 12345);
        CHECK(*b == -99);

        Slice<u64> arr = arena.alloc_array<u64>(8);
        REQUIRE(arr.data != nullptr);
        CHECK(arr.count == 8);
        for (usize i = 0; i < arr.count; i++) {
            CHECK(arr[i] == 0);
            arr[i] = (i + 1) * 100ULL;
        }
        for (usize i = 0; i < arr.count; i++) {
            CHECK(arr[i] == (i + 1) * 100ULL);
        }

        Slice<u64> empty = arena.alloc_array<u64>(0);
        CHECK(empty.data == nullptr);
        CHECK(empty.is_empty());
    }

    CHECK(state.live_bytes == 0);
    CHECK(state.alloc_count == state.free_count);
}

TEST_CASE("arena alignment")
{
    MockAllocState state = {};
    {
        Arena arena = Arena::create(make_mock_allocator(&state), 512);
        defer { arena.destroy(); };

        u8 *b1 = arena.alloc<u8>();
        u32 *val32 = arena.alloc<u32>();
        u8 *b2 = arena.alloc<u8>();
        u64 *val64 = arena.alloc<u64>();
        u8 *b3 = arena.alloc<u8>();
        max_align_t *ma = arena.alloc<max_align_t>();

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

    CHECK(state.live_bytes == 0);
}

TEST_CASE("arena multiple blocks")
{
    MockAllocState state = {};
    {
        Arena arena = Arena::create(make_mock_allocator(&state), 64);
        defer { arena.destroy(); };

        u64 *ptrs[32];
        for (usize i = 0; i < 32; i++) {
            ptrs[i] = arena.alloc<u64>();
            REQUIRE(ptrs[i] != nullptr);
            *ptrs[i] = i * 7ULL + 1ULL;
        }

        CHECK(state.alloc_count > 1);

        for (usize i = 0; i < 32; i++) {
            CHECK(*ptrs[i] == i * 7ULL + 1ULL);
        }
    }

    CHECK(state.live_bytes == 0);
    CHECK(state.alloc_count == state.free_count);
}

TEST_CASE("arena oversized allocation")
{
    MockAllocState state = {};
    {
        Arena arena = Arena::create(make_mock_allocator(&state), 64);
        defer { arena.destroy(); };

        u32 *small_before = arena.alloc<u32>();
        REQUIRE(small_before != nullptr);
        *small_before = 0x12345678u;

        u8 *big = static_cast<u8 *>(arena.alloc_raw(256, alignof(max_align_t)));
        REQUIRE(big != nullptr);
        CHECK(reinterpret_cast<uptr>(big) % alignof(max_align_t) == 0);
        memset(big, 0x5A, 256);

        usize allocs_after_big = state.alloc_count;
        u32 *small_after = arena.alloc<u32>();
        REQUIRE(small_after != nullptr);
        *small_after = 0x87654321u;

        CHECK(state.alloc_count == allocs_after_big);
        CHECK(*small_before == 0x12345678u);
        CHECK(*small_after == 0x87654321u);
        for (usize i = 0; i < 256; i++) {
            CHECK(big[i] == 0x5A);
        }
    }

    CHECK(state.live_bytes == 0);
    CHECK(state.alloc_count == state.free_count);
}

TEST_CASE("arena OOM returns null")
{
    MockAllocState state = {.fail_after = 1};
    {
        Arena arena = Arena::create(make_mock_allocator(&state), 64);
        defer { arena.destroy(); };

        u64 *first = arena.alloc<u64>();
        REQUIRE(first != nullptr);
        *first = 0xCAFEBABEULL;

        void *failed = arena.alloc_raw(128, alignof(max_align_t));
        CHECK(failed == nullptr);
        CHECK(*first == 0xCAFEBABEULL);
    }

    CHECK(state.live_bytes == 0);
    CHECK(state.alloc_count == state.free_count);
}

TEST_CASE("arena reset")
{
    MockAllocState state = {};
    {
        Arena arena = Arena::create(make_mock_allocator(&state), 64);
        defer { arena.destroy(); };

        arena.reset();

        for (usize i = 0; i < 16; i++) {
            REQUIRE(arena.alloc<u64>() != nullptr);
        }
        CHECK(state.alloc_count > 1);

        arena.reset();
        REQUIRE(arena.head != nullptr);
        CHECK(arena.head->next == nullptr);
        CHECK(arena.head->used == 0);

        usize allocs_before = state.alloc_count;
        u64 *reused = arena.zalloc<u64>();
        REQUIRE(reused != nullptr);
        CHECK(*reused == 0);
        CHECK(state.alloc_count == allocs_before);
    }

    CHECK(state.live_bytes == 0);
    CHECK(state.alloc_count == state.free_count);
}
