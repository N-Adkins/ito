#ifndef ITO_DIAG_SOURCE_HPP
#define ITO_DIAG_SOURCE_HPP

#include "common/alloc.hpp"
#include "common/dynarray.hpp"
#include "common/strview.hpp"
#include "common/types.hpp"

namespace ito
{

struct SourceSpan {
    u32 start = 0;
    u32 end = 0;

    // sentinel value, currently mainly for diagnostic reasons
    static constexpr SourceSpan none()
    {
        return SourceSpan{.start = UINT32_MAX, .end = 0};
    }

    constexpr bool is_valid() const
    {
        return start <= end;
    }
};

struct SourceFile {
    StrView src = {};
    StrView path = {};
    u32 offset = 0; // global start offset
};

// doesn't own source file or path string memory
struct SourceMap {
    DynArray<SourceFile> files = {};

    static SourceMap create(Allocator alloc);
    void destroy();

    bool next_offset(u32* offset) const;

    // leaves a 1-byte null terminator gap between files
    bool add_file(StrView path, StrView src, u32* out_offset = nullptr);

    // binary search, should be fast
    const SourceFile* find_file(u32 pos) const;
    StrView read_span(SourceSpan span) const;
};

} // namespace ito

#endif
