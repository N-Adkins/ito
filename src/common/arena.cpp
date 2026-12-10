#include "common/arena.hpp"
#include "common/alloc.hpp"
#include "common/assert.hpp"

#include <stdio.h>
#include <string.h>

namespace ito
{

namespace
{

usize align_up(usize value, usize align)
{
    usize rem = value & (align - 1);
    if (rem == 0) {
        return value;
    }

    usize pad = align - rem;
    if (value > SIZE_MAX - pad) {
        return SIZE_MAX;
    }

    return value + pad;
}

void free_block_list(Allocator allocator, ArenaBlock* head)
{
    ITO_ASSERT(allocator.raw.realloc_pfn != nullptr);

    ArenaBlock* iter = head;
    while (iter != nullptr) {
        ArenaBlock* next = iter->next;
        allocator.free_raw(iter, sizeof(ArenaBlock) + iter->capacity);
        iter = next;
    }
}

} // namespace

Arena Arena::create(Allocator allocator, usize block_size)
{
    if (block_size == 0) {
        block_size = ARENA_DEFAULT_BLOCK_SIZE;
    }

    return Arena{
        .allocator = allocator,
        .block_size = block_size,
        .head = nullptr,
    };
}

void Arena::destroy()
{
    free_block_list(allocator, head);
    head = nullptr;
}

void Arena::reset()
{
    if (head == nullptr) {
        return;
    }

    free_block_list(allocator, head->next);
    head->next = nullptr;
    head->used = 0;
}

void* Arena::alloc_raw(usize size, usize align)
{
    if (size == 0) {
        return nullptr;
    }

    if (align == 0) {
        align = alignof(max_align_t);
    }

    ITO_ASSERT((align & (align - 1)) == 0);
    ITO_ASSERT(align <= alignof(max_align_t));

    if (head != nullptr) {
        usize aligned = align_up(head->used, align);
        if (aligned <= head->capacity && size <= head->capacity - aligned) {
            void* ptr = head->data + aligned;
            head->used = aligned + size;
            return ptr;
        }
    }

    usize capacity = size > block_size ? size : block_size;
    if (capacity > SIZE_MAX - sizeof(ArenaBlock)) {
        return nullptr;
    }

    u8* raw = static_cast<u8*>(allocator.alloc_raw(sizeof(ArenaBlock) + capacity));
    if (raw == nullptr) {
        return nullptr;
    }

    ArenaBlock* block = reinterpret_cast<ArenaBlock*>(raw);
    block->data = raw + sizeof(ArenaBlock);
    block->capacity = capacity;
    block->used = size;

    if (size > block_size && head != nullptr) {
        block->next = head->next;
        head->next = block;
    } else {
        block->next = head;
        head = block;
    }

    return block->data;
}

void* Arena::calloc_raw(usize count, usize elem_size, usize align)
{
    if (count == 0 || elem_size == 0) {
        return nullptr;
    }

    if (count > SIZE_MAX / elem_size) {
        return nullptr;
    }

    usize total = count * elem_size;
    void* ptr = alloc_raw(total, align);
    if (ptr != nullptr) {
        memset(ptr, 0, total);
    }

    return ptr;
}

StrView Arena::dupe_str(StrView str)
{
    ITO_ASSERT(!str.is_null());

    char* raw = static_cast<char*>(alloc_raw(str.len));
    if (!raw) {
        return {};
    }

    memcpy(raw, str.raw, str.len);

    return {.raw = raw, .len = str.len};
}

StrView Arena::vfmt(const char* format, va_list args)
{
    ITO_ASSERT(format != nullptr);

    va_list copy;
    va_copy(copy, args);
    int needed = vsnprintf(nullptr, 0, format, copy);
    va_end(copy);

    if (needed < 0) {
        return StrView{};
    }

    usize len = static_cast<usize>(needed);
    char* buf = static_cast<char*>(alloc_raw(len + 1, alignof(char)));
    if (buf == nullptr) {
        return StrView{};
    }

    int written = vsnprintf(buf, len + 1, format, args);
    if (written < 0) {
        return StrView{};
    }

    return StrView{.raw = buf, .len = len};
}

StrView Arena::fmt(const char* format, ...)
{
    va_list args;
    va_start(args, format);
    StrView res = vfmt(format, args);
    va_end(args);
    return res;
}

} // namespace ito
