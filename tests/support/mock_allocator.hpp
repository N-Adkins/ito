#ifndef ITO_TESTS_SUPPORT_MOCK_ALLOCATOR_HPP
#define ITO_TESTS_SUPPORT_MOCK_ALLOCATOR_HPP

#include "common/alloc.hpp"
#include "common/types.hpp"

#include <doctest/doctest.h>

namespace ito::test
{

struct MockAllocator {
    usize alloc_count = 0;
    usize realloc_count = 0;
    usize free_count = 0;
    usize live_bytes = 0;
    usize fail_after = 0;

    Allocator allocator();
};

extern "C" {

static void* ito_mock_realloc(void* userdata, void* ptr, usize old_size, usize new_size)
{
    MockAllocator* state = static_cast<MockAllocator*>(userdata);

    if (new_size == 0) {
        if (ptr != nullptr) {
            CHECK(state->live_bytes >= old_size);
            state->live_bytes -= old_size;
            state->free_count++;
        }
        return ito_default_realloc(nullptr, ptr, old_size, 0);
    }

    if (state->fail_after > 0 && state->alloc_count + state->realloc_count >= state->fail_after) {
        return nullptr;
    }

    void* res = ito_default_realloc(nullptr, ptr, old_size, new_size);
    if (res != nullptr) {
        if (ptr == nullptr) {
            state->alloc_count++;
        } else {
            state->realloc_count++;
            state->live_bytes -= old_size;
        }
        state->live_bytes += new_size;
    }
    return res;
}

} // extern "C"

inline Allocator MockAllocator::allocator()
{
    return Allocator{
        .raw =
            ItoAllocator{
                .realloc_pfn = ito_mock_realloc,
                .userdata = this,
            },
    };
}

} // namespace ito::test

#endif
