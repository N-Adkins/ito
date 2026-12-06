#include "arena.h"
#include "alloc.h"
#include "assert.h"

#include <stdint.h>
#include <string.h>

static size_t align_up(size_t value, size_t align)
{
    size_t rem = value & (align - 1);
    if (rem == 0) {
        return value;
    }

    size_t pad = align - rem;
    if (value > SIZE_MAX - pad) {
        return SIZE_MAX;
    }

    return value + pad;
}

static void free_block_list(ItoAllocator allocator, ItoArenaBlock *head)
{
    ITO_ASSERT(allocator.realloc_pfn != NULL);

    ItoArenaBlock *iter = head;
    while (iter != NULL) {
        ItoArenaBlock *next = iter->next;
        ito_free_raw(allocator, iter, sizeof(ItoArenaBlock) + iter->capacity);
        iter = next;
    }
}

ItoArena ito_arena_create(ItoAllocator allocator, size_t block_size)
{
    if (block_size == 0) {
        block_size = ITO_ARENA_DEFAULT_BLOCK_SIZE;
    }

    return (ItoArena){
        .allocator = allocator,
        .block_size = block_size,
        .head = NULL,
    };
}

void ito_arena_destroy(ItoArena *arena)
{
    ITO_ASSERT(arena != NULL);

    free_block_list(arena->allocator, arena->head);
    arena->head = NULL;
}

void ito_arena_reset(ItoArena *arena)
{
    ITO_ASSERT(arena != NULL);

    if (arena->head == NULL) {
        return;
    }

    free_block_list(arena->allocator, arena->head->next);
    arena->head->next = NULL;
    arena->head->used = 0;
}

void *ito_arena_alloc(ItoArena *arena, size_t size, size_t align)
{
    ITO_ASSERT(arena != NULL);

    if (size == 0) {
        return NULL;
    }

    if (align == 0) {
        align = _Alignof(max_align_t);
    }

    ITO_ASSERT((align & (align - 1)) == 0);
    ITO_ASSERT(align <= _Alignof(max_align_t));

    if (arena->head != NULL) {
        size_t aligned = align_up(arena->head->used, align);
        if (aligned <= arena->head->capacity && size <= arena->head->capacity - aligned) {
            void *ptr = arena->head->data + aligned;
            arena->head->used = aligned + size;
            return ptr;
        }
    }

    size_t capacity = size > arena->block_size ? size : arena->block_size;
    if (capacity > SIZE_MAX - sizeof(ItoArenaBlock)) {
        return NULL;
    }

    ItoArenaBlock *block =
        (ItoArenaBlock *)ito_alloc_raw(arena->allocator, sizeof(ItoArenaBlock) + capacity);
    if (block == NULL) {
        return NULL;
    }

    block->capacity = capacity;
    block->used = size;

    if (size > arena->block_size && arena->head != NULL) {
        block->next = arena->head->next;
        arena->head->next = block;
    } else {
        block->next = arena->head;
        arena->head = block;
    }

    return block->data;
}

void *ito_arena_calloc(ItoArena *arena, size_t count, size_t elem_size, size_t align)
{
    ITO_ASSERT(arena != NULL);

    if (count == 0 || elem_size == 0) {
        return NULL;
    }

    if (count > SIZE_MAX / elem_size) {
        return NULL;
    }

    size_t total = count * elem_size;
    void *ptr = ito_arena_alloc(arena, total, align);
    if (ptr != NULL) {
        memset(ptr, 0, total);
    }

    return ptr;
}
