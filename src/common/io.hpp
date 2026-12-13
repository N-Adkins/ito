#ifndef ITO_COMMON_IO_HPP
#define ITO_COMMON_IO_HPP

#include "common/dynarray.hpp"

#include <ito/ito.h>

namespace ito
{

struct IO {
    ItoIO raw = {};

    ItoIOError read_file(const char* path, usize limit, DynArray<char>& out) const;
};

IO libc_io();
const char* io_error_message(ItoIOError error);

} // namespace ito

#endif
