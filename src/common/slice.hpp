#ifndef ITO_COMMON_SLICE_HPP
#define ITO_COMMON_SLICE_HPP

#include "common/assert.hpp"
#include "common/types.hpp"

namespace ito
{

template <typename T>
struct Slice {
    T *data = nullptr;
    usize count = 0;

    T &operator[](usize index) const
    {
        ITO_ASSERT(index < count);
        return data[index];
    }

    T *begin() const
    {
        return data;
    }

    T *end() const
    {
        return data != nullptr ? data + count : nullptr;
    }

    bool is_empty() const
    {
        return count == 0;
    }

    Slice<T> subslice(usize start, usize len) const
    {
        ITO_ASSERT(start <= count && len <= count - start);
        return Slice<T>{
            .data = data != nullptr ? data + start : nullptr,
            .count = len,
        };
    }

    Slice<const T> as_const() const
    {
        return Slice<const T>{
            .data = data,
            .count = count,
        };
    }
};

template <typename T, usize N>
inline Slice<T> slice_from_array(T (&arr)[N])
{
    return Slice<T>{.data = arr, .count = N};
}

} // namespace ito

#endif
