#include <ito/ito.h>

#include "common/alloc.h"

const char *ito_version(void)
{
    return ITO_VERSION;
}

ItoConfig ito_config_default(void)
{
    return (ItoConfig){
        .allocator = ito_libc_allocator(),
    };
}
