#include <ito/ito.h>

#include "common/alloc.hpp"

extern "C" {

const char *ito_version(void)
{
    return ITO_VERSION;
}

ItoConfig ito_config_default(void)
{
    return ItoConfig{
        .allocator = ito::libc_allocator().raw,
    };
}

} // extern "C"
