#ifndef ITO_COMMON_SLICE_HPP
#define ITO_COMMON_SLICE_HPP

#include "common/assert.hpp"
#include "common/types.hpp"

namespace ito
{

template <typename T>
struct Slice {
    T* data = nullptr;
    usize len = 0;

    template <usize N>
    static inline Slice<T> from_array(T (&arr)[N])
    {
        return Slice<T>{.data = arr, .len = N};
    }

    T& operator[](usize index) const
    {
        ITO_ASSERT(index < len);
        return data[index];
    }

    T* begin() const
    {
        return data;
    }

    T* end() const
    {
        return data != nullptr ? data + len : nullptr;
    }

    bool is_empty() const
    {
        return len == 0;
    }

    bool is_null() const
    {
        return data == nullptr;
    }

    Slice<T> subslice(usize start, usize sub_len) const
    {
        ITO_ASSERT(start <= len && sub_len <= len - start);
        return Slice<T>{
            .data = data != nullptr ? data + start : nullptr,
            .len = sub_len,
        };
    }

    Slice<const T> as_const() const
    {
        return Slice<const T>{
            .data = data,
            .len = len,
        };
    }
};

} // namespace ito

#endif
