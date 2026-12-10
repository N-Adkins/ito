#include "common/strview.hpp"
#include "common/assert.hpp"

#include <string.h>

namespace ito
{

template <>
StrView StrView ::from_slice(Slice<const u8> slice)
{
    return StrView{
        .raw = reinterpret_cast<const char*>(slice.data),
        .len = slice.len,
    };
}

template <>
StrView StrView ::from_slice(Slice<u8> slice)
{
    return StrView{
        .raw = reinterpret_cast<const char*>(slice.data),
        .len = slice.len,
    };
}

template <>
StrView StrView ::from_slice(Slice<const char> slice)
{
    return StrView{
        .raw = slice.data,
        .len = slice.len,
    };
}

template <>
StrView StrView ::from_slice(Slice<char> slice)
{
    return StrView{
        .raw = slice.data,
        .len = slice.len,
    };
}

Slice<const char> StrView::chars() const
{
    return Slice<const char>{.data = raw, .len = len};
}

Slice<const u8> StrView::bytes() const
{
    return Slice<const u8>{
        .data = reinterpret_cast<const u8*>(raw),
        .len = len,
    };
}

char StrView::operator[](usize index) const
{
    ITO_ASSERT(index < len);
    return raw[index];
}

bool StrView::get(usize index, char* out) const
{
    ITO_ASSERT(out != nullptr);
    if (index >= len) {
        return false;
    }
    *out = raw[index];
    return true;
}

const char* StrView::begin() const
{
    return raw;
}

const char* StrView::end() const
{
    return raw != nullptr ? raw + len : nullptr;
}

bool StrView::is_empty() const
{
    return len == 0;
}

bool StrView::is_null() const
{
    return raw == nullptr;
}

StrView StrView::subview(usize start, usize sub_len) const
{
    ITO_ASSERT(start <= len && sub_len <= len - start);
    return StrView{
        .raw = raw != nullptr ? raw + start : nullptr,
        .len = sub_len,
    };
}

StrView StrView::subview(usize start) const
{
    ITO_ASSERT(start <= len);
    return StrView{
        .raw = raw != nullptr ? raw + start : nullptr,
        .len = len - start,
    };
}

bool StrView::operator==(StrView other) const
{
    if (len != other.len) {
        return false;
    }
    if (len == 0) {
        return true;
    }
    return memcmp(raw, other.raw, len) == 0;
}

bool StrView::operator!=(StrView other) const
{
    return !(*this == other);
}

bool StrView::starts_with(StrView prefix) const
{
    if (prefix.len > len) {
        return false;
    }
    if (prefix.len == 0) {
        return true;
    }
    return memcmp(raw, prefix.raw, prefix.len) == 0;
}

bool StrView::ends_with(StrView suffix) const
{
    if (suffix.len > len) {
        return false;
    }
    if (suffix.len == 0) {
        return true;
    }
    return memcmp(raw + (len - suffix.len), suffix.raw, suffix.len) == 0;
}

bool StrView::find(char c, usize* out_index) const
{
    ITO_ASSERT(out_index != nullptr);
    if (len == 0) {
        return false;
    }
    const void* ptr = memchr(raw, static_cast<unsigned char>(c), len);
    if (ptr == nullptr) {
        return false;
    }
    *out_index = static_cast<usize>(static_cast<const char*>(ptr) - raw);
    return true;
}

// 64-bit FNV-1a
u64 StrView::hash() const
{
    u64 h = 14695981039346656037ULL;
    for (usize i = 0; i < len; i++) {
        h ^= static_cast<u8>(raw[i]);
        h *= 1099511628211ULL;
    }
    return h;
}

} // namespace ito
