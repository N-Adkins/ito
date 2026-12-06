#ifndef ITO_COMMON_ALLOC_H
#define ITO_COMMON_ALLOC_H

#include <ito/ito.h>

void *ito_default_realloc(void *userdata, void *ptr, size_t old_size, size_t new_size);
ItoAllocator ito_libc_allocator(void);

void *ito_alloc_raw(ItoAllocator alloc, size_t size);
void *ito_realloc_raw(ItoAllocator alloc, void *ptr, size_t old_size, size_t new_size);
void ito_free_raw(ItoAllocator alloc, void *ptr, size_t old_size);

void *ito_alloc_array_raw(ItoAllocator alloc, size_t count, size_t elem_size);
void *ito_calloc_raw(ItoAllocator alloc, size_t count, size_t elem_size);
void *ito_realloc_array_raw(ItoAllocator alloc, void *ptr, size_t old_count, size_t new_count,
                            size_t elem_size);

#define ITO_ALLOC(alloc, T) ((T *)ito_alloc_raw((alloc), sizeof(T)))
#define ITO_ZALLOC(alloc, T) ((T *)ito_calloc_raw((alloc), 1, sizeof(T)))
#define ITO_ALLOC_ARRAY(alloc, T, count) ((T *)ito_alloc_array_raw((alloc), (count), sizeof(T)))
#define ITO_CALLOC_ARRAY(alloc, T, count) ((T *)ito_calloc_raw((alloc), (count), sizeof(T)))
#define ITO_REALLOC_ARRAY(alloc, ptr, T, old_count, new_count)                                     \
    ((T *)ito_realloc_array_raw((alloc), (ptr), (old_count), (new_count), sizeof(T)))
#define ITO_FREE(alloc, ptr) ito_free_raw((alloc), (ptr), sizeof(*(ptr)))
#define ITO_FREE_ARRAY(alloc, ptr, count) ito_free_raw((alloc), (ptr), (count) * sizeof(*(ptr)))

#endif
