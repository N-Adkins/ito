#ifndef ITO_COMMON_ALLOC_HPP
#define ITO_COMMON_ALLOC_HPP

#include "common/slice.hpp"
#include "common/types.hpp"

#include <ito/ito.h>

namespace ito
{

struct Allocator {
    ItoAllocator raw = {};

    void *alloc_raw(usize size) const;
    void *realloc_raw(void *ptr, usize old_size, usize new_size) const;
    void free_raw(void *ptr, usize old_size) const;

    void *alloc_array_raw(usize count, usize elem_size) const;
    void *calloc_raw(usize count, usize elem_size) const;
    void *realloc_array_raw(void *ptr, usize old_count, usize new_count, usize elem_size) const;

    template <typename T>
    T *alloc() const
    {
        static_assert(alignof(T) <= alignof(max_align_t));
        return static_cast<T *>(alloc_raw(sizeof(T)));
    }

    template <typename T>
    T *zalloc() const
    {
        static_assert(alignof(T) <= alignof(max_align_t));
        return static_cast<T *>(calloc_raw(1, sizeof(T)));
    }

    template <typename T>
    Slice<T> alloc_slice(usize count) const
    {
        static_assert(alignof(T) <= alignof(max_align_t));
        T *ptr = static_cast<T *>(alloc_array_raw(count, sizeof(T)));
        if (ptr == nullptr) {
            return Slice<T>{};
        }
        return Slice<T>{.data = ptr, .count = count};
    }

    template <typename T>
    Slice<T> calloc_slice(usize count) const
    {
        static_assert(alignof(T) <= alignof(max_align_t));
        T *ptr = static_cast<T *>(calloc_raw(count, sizeof(T)));
        if (ptr == nullptr) {
            return Slice<T>{};
        }
        return Slice<T>{.data = ptr, .count = count};
    }

    template <typename T>
    Slice<T> realloc_slice(Slice<T> slice, usize new_count) const
    {
        static_assert(alignof(T) <= alignof(max_align_t));
        T *ptr = static_cast<T *>(realloc_array_raw(slice.data, slice.count, new_count, sizeof(T)));
        if (ptr == nullptr) {
            return Slice<T>{};
        }
        return Slice<T>{.data = ptr, .count = new_count};
    }

    template <typename T>
    void free(T *ptr) const
    {
        free_raw(ptr, sizeof(T));
    }

    template <typename T>
    void free_slice(Slice<T> slice) const
    {
        free_raw(slice.data, slice.count * sizeof(T));
    }
};

extern "C" void *ito_default_realloc(void *userdata, void *ptr, usize old_size, usize new_size);
Allocator libc_allocator();

} // namespace ito

#endif
