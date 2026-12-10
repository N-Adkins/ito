#ifndef ITO_COMMON_STRVIEW_HPP
#define ITO_COMMON_STRVIEW_HPP

#include "common/slice.hpp"
#include "common/types.hpp"

namespace ito
{

// helpers to help use string views in format functions
// use like: printf("String view: " ITO_SV_FMT "\n", ITO_SV_ARG(string_view));
#define ITO_SV_FMT "%.*s"
#define ITO_SV_ARG(sv) static_cast<int>((sv).len), ((sv).raw != nullptr ? (sv).raw : "")

struct StrView {
    const char* raw = nullptr;
    usize len = 0;

    template <usize N>
    static constexpr StrView from_literal(const char (&s)[N])
    {
        return StrView{.raw = s, .len = N - 1};
    }

    // specialized for Slice<const char>, Slice<char>, Slice<const u8>, and Slice<u8>
    template <typename T>
    static StrView from_slice(Slice<T> slice);

    Slice<const char> chars() const;
    Slice<const u8> bytes() const;

    char operator[](usize index) const;
    bool get(usize index, char* out) const;

    const char* begin() const;
    const char* end() const;
    bool is_empty() const;
    bool is_null() const;

    StrView subview(usize start, usize sub_len) const;
    StrView subview(usize start) const;

    bool operator==(StrView other) const;
    bool operator!=(StrView other) const;

    bool starts_with(StrView prefix) const;
    bool ends_with(StrView suffix) const;
    bool find(char c, usize* out_index) const;
    u64 hash() const;
};

} // namespace ito

#endif
