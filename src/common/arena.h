#ifndef ITO_COMMON_ARENA_H
#define ITO_COMMON_ARENA_H

#include <ito/ito.h>

#include <stddef.h>

#define ITO_ARENA_DEFAULT_BLOCK_SIZE ((size_t)(64ULL * 1024ULL))

typedef struct ItoArenaBlock_ ItoArenaBlock;
struct ItoArenaBlock_ {
    ItoArenaBlock *next;
    size_t capacity;
    size_t used;
    _Alignas(max_align_t) uint8_t data[];
};

typedef struct {
    ItoAllocator allocator;
    size_t block_size;
    ItoArenaBlock *head;
} ItoArena;

ItoArena ito_arena_create(ItoAllocator allocator, size_t block_size);
void ito_arena_destroy(ItoArena *arena);
void ito_arena_reset(ItoArena *arena);

void *ito_arena_alloc(ItoArena *arena, size_t size, size_t align);
void *ito_arena_calloc(ItoArena *arena, size_t count, size_t elem_size, size_t align);

#define ITO_ARENA_ALLOC(arena, T) ((T *)ito_arena_alloc((arena), sizeof(T), _Alignof(T)))
#define ITO_ARENA_ZALLOC(arena, T) ((T *)ito_arena_calloc((arena), 1, sizeof(T), _Alignof(T)))
#define ITO_ARENA_ARRAY(arena, T, count)                                                           \
    ((T *)ito_arena_calloc((arena), (count), sizeof(T), _Alignof(T)))

#endif
