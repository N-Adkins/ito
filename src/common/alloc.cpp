#include "common/alloc.hpp"
#include "common/assert.hpp"

#include <stdlib.h>
#include <string.h>

namespace ito
{

void *Allocator::alloc_raw(usize size) const
{
    ITO_ASSERT(raw.realloc_pfn != nullptr);

    if (size == 0) {
        return nullptr;
    }

    return raw.realloc_pfn(raw.userdata, nullptr, 0, size);
}

void *Allocator::realloc_raw(void *ptr, usize old_size, usize new_size) const
{
    ITO_ASSERT(raw.realloc_pfn != nullptr);

    if (ptr == nullptr && new_size == 0) {
        return nullptr;
    }

    return raw.realloc_pfn(raw.userdata, ptr, old_size, new_size);
}

void Allocator::free_raw(void *ptr, usize old_size) const
{
    ITO_ASSERT(raw.realloc_pfn != nullptr);

    if (ptr != nullptr) {
        (void)raw.realloc_pfn(raw.userdata, ptr, old_size, 0);
    }
}

void *Allocator::alloc_array_raw(usize count, usize elem_size) const
{
    ITO_ASSERT(raw.realloc_pfn != nullptr);

    if (count == 0 || elem_size == 0) {
        return nullptr;
    }

    if (count > SIZE_MAX / elem_size) {
        return nullptr;
    }

    return alloc_raw(count * elem_size);
}

void *Allocator::calloc_raw(usize count, usize elem_size) const
{
    ITO_ASSERT(raw.realloc_pfn != nullptr);

    void *ptr = alloc_array_raw(count, elem_size);
    if (ptr != nullptr) {
        memset(ptr, 0, count * elem_size);
    }
    return ptr;
}

void *Allocator::realloc_array_raw(void *ptr, usize old_count, usize new_count,
                                   usize elem_size) const
{
    ITO_ASSERT(raw.realloc_pfn != nullptr);

    if (elem_size == 0) {
        return nullptr;
    }

    if (old_count > SIZE_MAX / elem_size || new_count > SIZE_MAX / elem_size) {
        return nullptr;
    }

    return realloc_raw(ptr, old_count * elem_size, new_count * elem_size);
}

extern "C" void *ito_default_realloc(void *userdata, void *ptr, usize old_size, usize new_size)
{
    (void)userdata;
    (void)old_size;

    if (new_size == 0) {
        ::free(ptr);
        return nullptr;
    }

    return ::realloc(ptr, new_size);
}

Allocator libc_allocator()
{
    return Allocator{
        .raw =
            ItoAllocator{
                .realloc_pfn = ito_default_realloc,
                .userdata = nullptr,
            },
    };
}

} // namespace ito
