#include "diag/source.hpp"

#include "common/assert.hpp"

namespace ito
{

SourceMap SourceMap::create(Allocator alloc)
{
    return SourceMap{
        .files = DynArray<SourceFile>{.alloc = alloc},
    };
}

void SourceMap::destroy()
{
    files.destroy();
}

bool SourceMap::next_offset(u32* offset) const
{
    if (files.is_empty()) {
        *offset = 0;
        return true;
    }
    const SourceFile& last = files.last();
    const usize end = last.offset + last.src.len;
    if (end >= UINT32_MAX) {
        return false;
    }
    *offset = static_cast<u32>(end + 1);
    return true;
}

bool SourceMap::add_file(StrView path, StrView src, u32* out_offset)
{
    u32 offset = 0;
    if (!next_offset(&offset) || src.len > UINT32_MAX - offset) {
        return false;
    }

    SourceFile file = {
        .src = src,
        .path = path,
        .offset = offset,
    };
    if (!files.push(file)) {
        return false;
    }

    if (out_offset != nullptr) {
        *out_offset = file.offset;
    }
    return true;
}

const SourceFile* SourceMap::find_file(u32 pos) const
{
    usize left = 0;
    usize right = files.size;

    while (left < right) {
        usize mid = left + (right - left) / 2;
        const SourceFile& file = files[mid];
        u32 file_end = file.offset + static_cast<u32>(file.src.len);

        if (pos < file.offset) {
            right = mid;
        } else if (pos > file_end) {
            left = mid + 1;
        } else {
            return &file;
        }
    }

    return nullptr;
}

StrView SourceMap::read_span(SourceSpan span) const
{
    ITO_ASSERT(!files.is_empty());
    ITO_ASSERT(span.is_valid());

    const SourceFile& last = files.last();
    u32 end_pos = last.offset + static_cast<u32>(last.src.len);
    (void)end_pos;
    ITO_ASSERT(span.start <= end_pos);
    ITO_ASSERT(span.end <= end_pos);

    const SourceFile* file = find_file(span.start);
    ITO_ASSERT(file != nullptr);

    u32 file_end = file->offset + static_cast<u32>(file->src.len);
    (void)file_end;
    ITO_ASSERT(span.end <= file_end);

    return file->src.subview(span.start - file->offset, span.end - span.start);
}

} // namespace ito
