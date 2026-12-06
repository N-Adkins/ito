#include "alloc.h"
#include "assert.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

void *ito_default_realloc(void *userdata, void *ptr, size_t old_size, size_t new_size)
{
    (void)userdata;
    (void)old_size;

    if (new_size == 0) {
        free(ptr);
        return NULL;
    }

    return realloc(ptr, new_size);
}

ItoAllocator ito_libc_allocator(void)
{
    return (ItoAllocator){
        .realloc_pfn = ito_default_realloc,
        .userdata = NULL,
    };
}

void *ito_alloc_raw(ItoAllocator alloc, size_t size)
{
    ITO_ASSERT(alloc.realloc_pfn != NULL);

    if (size == 0) {
        return NULL;
    }

    return alloc.realloc_pfn(alloc.userdata, NULL, 0, size);
}

void *ito_realloc_raw(ItoAllocator alloc, void *ptr, size_t old_size, size_t new_size)
{
    ITO_ASSERT(alloc.realloc_pfn != NULL);

    if (ptr == NULL && new_size == 0) {
        return NULL;
    }

    return alloc.realloc_pfn(alloc.userdata, ptr, old_size, new_size);
}

void ito_free_raw(ItoAllocator alloc, void *ptr, size_t old_size)
{
    ITO_ASSERT(alloc.realloc_pfn != NULL);

    if (ptr != NULL) {
        (void)alloc.realloc_pfn(alloc.userdata, ptr, old_size, 0);
    }
}

void *ito_alloc_array_raw(ItoAllocator alloc, size_t count, size_t elem_size)
{
    if (count == 0 || elem_size == 0) {
        return NULL;
    }

    if (count > SIZE_MAX / elem_size) {
        return NULL;
    }

    return ito_alloc_raw(alloc, count * elem_size);
}

void *ito_calloc_raw(ItoAllocator alloc, size_t count, size_t elem_size)
{
    void *ptr = ito_alloc_array_raw(alloc, count, elem_size);
    if (ptr != NULL) {
        memset(ptr, 0, count * elem_size);
    }
    return ptr;
}

void *ito_realloc_array_raw(ItoAllocator alloc, void *ptr, size_t old_count, size_t new_count,
                            size_t elem_size)
{
    if (elem_size == 0) {
        return NULL;
    }

    if (old_count > SIZE_MAX / elem_size || new_count > SIZE_MAX / elem_size) {
        return NULL;
    }

    return ito_realloc_raw(alloc, ptr, old_count * elem_size, new_count * elem_size);
}
