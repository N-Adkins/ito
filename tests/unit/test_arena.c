#include "common/alloc.h"
#include "common/arena.h"

#include <stdint.h>
#include <string.h>
#include <unity.h>

typedef struct {
    size_t alloc_count;
    size_t free_count;
    size_t live_bytes;
    size_t fail_after;
} MockAllocState;

static void *mock_realloc(void *userdata, void *ptr, size_t old_size, size_t new_size)
{
    MockAllocState *state = (MockAllocState *)userdata;

    if (new_size == 0) {
        if (ptr != NULL) {
            TEST_ASSERT_GREATER_OR_EQUAL_UINT64(old_size, state->live_bytes);
            state->live_bytes -= old_size;
            state->free_count++;
        }
        return ito_default_realloc(NULL, ptr, old_size, 0);
    }

    if (state->fail_after > 0 && state->alloc_count >= state->fail_after) {
        return NULL;
    }

    void *res = ito_default_realloc(NULL, ptr, old_size, new_size);
    if (res != NULL) {
        if (ptr == NULL) {
            state->alloc_count++;
        } else {
            state->live_bytes -= old_size;
        }
        state->live_bytes += new_size;
    }
    return res;
}

static ItoAllocator make_mock_allocator(MockAllocState *state)
{
    return (ItoAllocator){
        .realloc_pfn = mock_realloc,
        .userdata = state,
    };
}

void setUp(void) {}
void tearDown(void) {}

static void test_create_and_destroy_empty(void)
{
    MockAllocState state = {0};
    ItoArena arena = ito_arena_create(make_mock_allocator(&state), 0);

    TEST_ASSERT_EQUAL_UINT64(ITO_ARENA_DEFAULT_BLOCK_SIZE, arena.block_size);
    TEST_ASSERT_NULL(arena.head);
    TEST_ASSERT_EQUAL_UINT64(0, state.alloc_count);

    ito_arena_destroy(&arena);
    ito_arena_destroy(&arena);

    TEST_ASSERT_EQUAL_UINT64(0, state.live_bytes);
    TEST_ASSERT_EQUAL_UINT64(0, state.free_count);
}

static void test_basic_alloc_and_zalloc(void)
{
    MockAllocState state = {0};
    ItoArena arena = ito_arena_create(make_mock_allocator(&state), 256);

    TEST_ASSERT_NULL(ito_arena_alloc(&arena, 0, 1));
    TEST_ASSERT_NULL(ito_arena_calloc(&arena, 0, sizeof(int), _Alignof(int)));
    TEST_ASSERT_NULL(ito_arena_calloc(&arena, 4, 0, _Alignof(int)));
    TEST_ASSERT_EQUAL_UINT64(0, state.alloc_count);

    int32_t *a = ITO_ARENA_ALLOC(&arena, int32_t);
    int32_t *b = ITO_ARENA_ZALLOC(&arena, int32_t);
    TEST_ASSERT_NOT_NULL(a);
    TEST_ASSERT_NOT_NULL(b);
    TEST_ASSERT_NOT_EQUAL(a, b);
    TEST_ASSERT_EQUAL_INT32(0, *b);

    *a = 12345;
    *b = -99;
    TEST_ASSERT_EQUAL_INT32(12345, *a);
    TEST_ASSERT_EQUAL_INT32(-99, *b);

    uint64_t *arr = ITO_ARENA_ARRAY(&arena, uint64_t, 8);
    TEST_ASSERT_NOT_NULL(arr);
    for (size_t i = 0; i < 8; i++) {
        TEST_ASSERT_EQUAL_UINT64(0, arr[i]);
        arr[i] = (uint64_t)(i + 1) * 100ULL;
    }
    for (size_t i = 0; i < 8; i++) {
        TEST_ASSERT_EQUAL_UINT64((uint64_t)(i + 1) * 100ULL, arr[i]);
    }

    ito_arena_destroy(&arena);
    TEST_ASSERT_EQUAL_UINT64(0, state.live_bytes);
    TEST_ASSERT_EQUAL_UINT64(state.alloc_count, state.free_count);
}

static void test_alignment(void)
{
    MockAllocState state = {0};
    ItoArena arena = ito_arena_create(make_mock_allocator(&state), 512);

    uint8_t *b1 = ITO_ARENA_ALLOC(&arena, uint8_t);
    uint32_t *u32 = ITO_ARENA_ALLOC(&arena, uint32_t);
    uint8_t *b2 = ITO_ARENA_ALLOC(&arena, uint8_t);
    uint64_t *u64 = ITO_ARENA_ALLOC(&arena, uint64_t);
    uint8_t *b3 = ITO_ARENA_ALLOC(&arena, uint8_t);
    max_align_t *ma = ITO_ARENA_ALLOC(&arena, max_align_t);

    TEST_ASSERT_NOT_NULL(b1);
    TEST_ASSERT_NOT_NULL(u32);
    TEST_ASSERT_NOT_NULL(b2);
    TEST_ASSERT_NOT_NULL(u64);
    TEST_ASSERT_NOT_NULL(b3);
    TEST_ASSERT_NOT_NULL(ma);

    TEST_ASSERT_EQUAL_UINT64(0, (uintptr_t)u32 % _Alignof(uint32_t));
    TEST_ASSERT_EQUAL_UINT64(0, (uintptr_t)u64 % _Alignof(uint64_t));
    TEST_ASSERT_EQUAL_UINT64(0, (uintptr_t)ma % _Alignof(max_align_t));

    *b1 = 0xAA;
    *u32 = 0xDEADBEEFu;
    *b2 = 0xBB;
    *u64 = 0x1122334455667788ULL;
    *b3 = 0xCC;

    TEST_ASSERT_EQUAL_HEX8(0xAA, *b1);
    TEST_ASSERT_EQUAL_HEX32(0xDEADBEEFu, *u32);
    TEST_ASSERT_EQUAL_HEX8(0xBB, *b2);
    TEST_ASSERT_EQUAL_HEX64(0x1122334455667788ULL, *u64);
    TEST_ASSERT_EQUAL_HEX8(0xCC, *b3);

    ito_arena_destroy(&arena);
    TEST_ASSERT_EQUAL_UINT64(0, state.live_bytes);
}

static void test_multiple_blocks(void)
{
    MockAllocState state = {0};
    ItoArena arena = ito_arena_create(make_mock_allocator(&state), 64);

    uint64_t *ptrs[32];
    for (size_t i = 0; i < 32; i++) {
        ptrs[i] = ITO_ARENA_ALLOC(&arena, uint64_t);
        TEST_ASSERT_NOT_NULL(ptrs[i]);
        *ptrs[i] = (uint64_t)i * 7ULL + 1ULL;
    }

    TEST_ASSERT_GREATER_THAN_UINT64(1, state.alloc_count);

    for (size_t i = 0; i < 32; i++) {
        TEST_ASSERT_EQUAL_UINT64((uint64_t)i * 7ULL + 1ULL, *ptrs[i]);
    }

    ito_arena_destroy(&arena);
    TEST_ASSERT_EQUAL_UINT64(0, state.live_bytes);
    TEST_ASSERT_EQUAL_UINT64(state.alloc_count, state.free_count);
}

static void test_oversized_allocation(void)
{
    MockAllocState state = {0};
    ItoArena arena = ito_arena_create(make_mock_allocator(&state), 64);

    uint32_t *small_before = ITO_ARENA_ALLOC(&arena, uint32_t);
    TEST_ASSERT_NOT_NULL(small_before);
    *small_before = 0x12345678u;

    uint8_t *big = (uint8_t *)ito_arena_alloc(&arena, 256, _Alignof(max_align_t));
    TEST_ASSERT_NOT_NULL(big);
    TEST_ASSERT_EQUAL_UINT64(0, (uintptr_t)big % _Alignof(max_align_t));
    memset(big, 0x5A, 256);

    size_t allocs_after_big = state.alloc_count;
    uint32_t *small_after = ITO_ARENA_ALLOC(&arena, uint32_t);
    TEST_ASSERT_NOT_NULL(small_after);
    *small_after = 0x87654321u;

    TEST_ASSERT_EQUAL_UINT64(allocs_after_big, state.alloc_count);
    TEST_ASSERT_EQUAL_HEX32(0x12345678u, *small_before);
    TEST_ASSERT_EQUAL_HEX32(0x87654321u, *small_after);
    for (size_t i = 0; i < 256; i++) {
        TEST_ASSERT_EQUAL_HEX8(0x5A, big[i]);
    }

    ito_arena_destroy(&arena);
    TEST_ASSERT_EQUAL_UINT64(0, state.live_bytes);
    TEST_ASSERT_EQUAL_UINT64(state.alloc_count, state.free_count);
}

static void test_oom_returns_null(void)
{
    MockAllocState state = {.fail_after = 1};
    ItoArena arena = ito_arena_create(make_mock_allocator(&state), 64);

    uint64_t *first = ITO_ARENA_ALLOC(&arena, uint64_t);
    TEST_ASSERT_NOT_NULL(first);
    *first = 0xCAFEBABEULL;

    void *failed = ito_arena_alloc(&arena, 128, _Alignof(max_align_t));
    TEST_ASSERT_NULL(failed);
    TEST_ASSERT_EQUAL_HEX64(0xCAFEBABEULL, *first);

    ito_arena_destroy(&arena);
    TEST_ASSERT_EQUAL_UINT64(0, state.live_bytes);
    TEST_ASSERT_EQUAL_UINT64(state.alloc_count, state.free_count);
}

static void test_reset(void)
{
    MockAllocState state = {0};
    ItoArena arena = ito_arena_create(make_mock_allocator(&state), 64);

    ito_arena_reset(&arena);

    for (size_t i = 0; i < 16; i++) {
        TEST_ASSERT_NOT_NULL(ITO_ARENA_ALLOC(&arena, uint64_t));
    }
    TEST_ASSERT_GREATER_THAN_UINT64(1, state.alloc_count);

    ito_arena_reset(&arena);
    TEST_ASSERT_NOT_NULL(arena.head);
    TEST_ASSERT_NULL(arena.head->next);
    TEST_ASSERT_EQUAL_UINT64(0, arena.head->used);

    size_t allocs_before = state.alloc_count;
    uint64_t *reused = ITO_ARENA_ZALLOC(&arena, uint64_t);
    TEST_ASSERT_NOT_NULL(reused);
    TEST_ASSERT_EQUAL_UINT64(0, *reused);
    TEST_ASSERT_EQUAL_UINT64(allocs_before, state.alloc_count);

    ito_arena_destroy(&arena);
    TEST_ASSERT_EQUAL_UINT64(0, state.live_bytes);
    TEST_ASSERT_EQUAL_UINT64(state.alloc_count, state.free_count);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_create_and_destroy_empty);
    RUN_TEST(test_basic_alloc_and_zalloc);
    RUN_TEST(test_alignment);
    RUN_TEST(test_multiple_blocks);
    RUN_TEST(test_oversized_allocation);
    RUN_TEST(test_oom_returns_null);
    RUN_TEST(test_reset);
    return UNITY_END();
}
