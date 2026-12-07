#ifndef ITO_COMMON_DYNARRAY_HPP
#define ITO_COMMON_DYNARRAY_HPP

#include "common/alloc.hpp"
#include "common/assert.hpp"
#include "common/slice.hpp"

#include <string.h>

namespace ito
{

template <typename T>
struct DynArray {
    Allocator alloc = {};
    T* items = nullptr;
    usize size = 0;
    usize capacity = 0;

    void destroy()
    {
        if (items != nullptr) {
            ITO_ASSERT(alloc.raw.realloc_pfn != nullptr);
            alloc.free_slice(Slice<T>{.data = items, .count = capacity});
            items = nullptr;
            size = 0;
            capacity = 0;
        }
    }

    void clear()
    {
        size = 0;
    }

    bool is_empty() const
    {
        return size == 0;
    }

    Slice<T> as_slice() const
    {
        return Slice<T>{.data = items, .count = size};
    }

    Slice<const T> as_const_slice() const
    {
        return Slice<const T>{.data = items, .count = size};
    }

    T& operator[](usize index) const
    {
        ITO_ASSERT(index < size);
        return items[index];
    }

    bool get(usize index, T* out) const
    {
        ITO_ASSERT(out != nullptr);
        if (index >= size) {
            return false;
        }
        *out = items[index];
        return true;
    }

    T& last() const
    {
        ITO_ASSERT(size > 0);
        return items[size - 1];
    }

    T pop()
    {
        ITO_ASSERT(size > 0);
        return items[--size];
    }

    T* begin() const
    {
        return items;
    }

    T* end() const
    {
        return items != nullptr ? items + size : nullptr;
    }

    bool reserve(usize min_capacity)
    {
        if (min_capacity <= capacity) {
            return true;
        }

        usize new_cap = capacity == 0 ? 16 : capacity;
        while (new_cap < min_capacity) {
            if (new_cap > SIZE_MAX / 2) {
                new_cap = min_capacity;
                break;
            }
            new_cap *= 2;
        }

        Slice<T> next = alloc.realloc_slice(Slice<T>{.data = items, .count = capacity}, new_cap);
        if (next.data == nullptr) {
            return false;
        }

        items = next.data;
        capacity = next.count;
        return true;
    }

    bool push(const T& item)
    {
        if (size == capacity) {
            if (size == SIZE_MAX) {
                return false;
            }
            // copy prevents a weird edgecase where if you pushed like, this->items[0]
            // then since it's a reference it would be a use after free on this path
            // for realloc. beats copying every time!
            T copy = item;
            if (!reserve(size + 1)) {
                return false;
            }
            items[size++] = copy;
            return true;
        }

        items[size++] = item;
        return true;
    }

    bool append(Slice<const T> other)
    {
        if (other.count == 0) {
            return true;
        }
        if (size > SIZE_MAX - other.count) {
            return false;
        }

        bool aliases_self = false;
        usize alias_offset = 0;
        if (items != nullptr && other.data != nullptr) {
            uptr base = reinterpret_cast<uptr>(items);
            uptr end_addr = base + capacity * sizeof(T);
            uptr src = reinterpret_cast<uptr>(other.data);
            if (src >= base && src < end_addr) {
                aliases_self = true;
                alias_offset = static_cast<usize>(other.data - items);
            }
        }

        if (!reserve(size + other.count)) {
            return false;
        }

        const T* src_ptr = aliases_self ? items + alias_offset : other.data;
        memcpy(items + size, src_ptr, other.count * sizeof(T));
        size += other.count;
        return true;
    }
};

} // namespace ito

#endif
