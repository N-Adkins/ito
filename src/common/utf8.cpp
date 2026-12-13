#include "common/utf8.hpp"

namespace ito
{

bool advance_source_scalar(StrView src, usize& pos)
{
    if (pos >= src.len) {
        return false;
    }
    const auto first = static_cast<u8>(src.raw[pos++]);
    if (first < 0x80) {
        return first != 0;
    }
    if (first < 0xc2 || first > 0xf4) {
        return false;
    }
    unsigned count = first < 0xe0 ? 1 : (first < 0xf0 ? 2 : 3);
    u32 value = first & (0x3fu >> count);
    for (unsigned i = 0; i < count; ++i) {
        if (pos == src.len || (src.raw[pos] & 0xc0) != 0x80) {
            return false;
        }
        value = (value << 6) | (static_cast<u8>(src.raw[pos++]) & 0x3fu);
    }
    return (count != 2 || value >= 0x800) && (count != 3 || value >= 0x10000) &&
           value <= 0x10ffff && (value < 0xd800 || value > 0xdfff);
}

} // namespace ito
