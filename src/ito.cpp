#include <ito/ito.h>

#include "common/alloc.hpp"
#include "common/io.hpp"

extern "C" {

const char* ito_version(void)
{
    return ITO_VERSION;
}

ItoConfig ito_config_default(void)
{
    return ItoConfig{
        .allocator = ito::libc_allocator().raw,
        .io = ito::libc_io().raw,
        .max_source_file_bytes = 64 * 1024 * 1024,
        .max_errors = 100,
        .max_warnings = 100,
    };
}

} // extern "C"
