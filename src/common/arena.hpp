#ifndef ITO_COMMON_ARENA_HPP
#define ITO_COMMON_ARENA_HPP

#include "common/alloc.hpp"
#include "common/compiler.hpp"
#include "common/slice.hpp"
#include "common/strview.hpp"
#include "common/types.hpp"

#include <stdarg.h>

namespace ito
{

inline constexpr usize ARENA_DEFAULT_BLOCK_SIZE = 64ULL * 1024ULL;

struct alignas(max_align_t) ArenaBlock {
    ArenaBlock* next = nullptr;
    u8* data = nullptr;
    usize capacity = 0;
    usize used = 0;
};

struct Arena {
    Allocator allocator = {};
    usize block_size = 0;
    ArenaBlock* head = nullptr;

    void* alloc_raw(usize size, usize align = alignof(max_align_t));
    void* calloc_raw(usize count, usize elem_size, usize align = alignof(max_align_t));

    template <typename T>
    T* alloc()
    {
        static_assert(alignof(T) <= alignof(max_align_t));
        return static_cast<T*>(alloc_raw(sizeof(T), alignof(T)));
    }

    template <typename T>
    T* zalloc()
    {
        static_assert(alignof(T) <= alignof(max_align_t));
        return static_cast<T*>(calloc_raw(1, sizeof(T), alignof(T)));
    }

    template <typename T>
    Slice<T> alloc_slice(usize len)
    {
        static_assert(alignof(T) <= alignof(max_align_t));
        T* ptr = static_cast<T*>(calloc_raw(len, sizeof(T), alignof(T)));
        if (ptr == nullptr) {
            return Slice<T>{};
        }
        return Slice<T>{.data = ptr, .len = len};
    }

    static Arena create(Allocator allocator, usize block_size = 0);
    void destroy();
    void reset();

    StrView vfmt(const char* format, va_list args) ITO_PRINTF_ATTRIB(2, 0);
    StrView fmt(const char* format, ...) ITO_PRINTF_ATTRIB(2, 3);
};

} // namespace ito

#endif
