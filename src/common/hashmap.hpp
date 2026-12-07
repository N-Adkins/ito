#ifndef ITO_COMMON_HASHMAP_HPP
#define ITO_COMMON_HASHMAP_HPP

#include "common/alloc.hpp"
#include "common/assert.hpp"
#include "common/slice.hpp"
#include "common/strview.hpp"
#include "common/types.hpp"

#include <string.h>

namespace ito
{

// bunch of default hash implementations for later since I'll forget

inline u64 hash_key(StrView s)
{
    return s.hash();
}

// splitmix64 finalizer
inline u64 hash_key(u64 x)
{
    x ^= x >> 30;
    x *= 0xbf58476d1ce4e5b9ULL;
    x ^= x >> 27;
    x *= 0x94d049bb133111ebULL;
    x ^= x >> 31;
    return x;
}

inline u64 hash_key(u32 x)
{
    return hash_key(static_cast<u64>(x));
}

inline u64 hash_key(i32 x)
{
    return hash_key(static_cast<u32>(x));
}

inline u64 hash_key(i64 x)
{
    return hash_key(static_cast<u64>(x));
}

inline u64 hash_key(const void* ptr)
{
    return hash_key(static_cast<u64>(reinterpret_cast<uptr>(ptr)));
}

template <typename K>
concept Hashable = requires(const K& a, const K& b) {
    hash_key(a);
    a == b;
};

template <Hashable K, typename V>
struct HashMap {
    struct Bucket {
        K key = {};
        V value = {};
        u64 hash = 0;
    };

    struct Iterator {
        Bucket* ptr = nullptr;
        Bucket* end = nullptr;

        void skip_empty()
        {
            while (ptr < end && ptr->hash == 0) {
                ptr++;
            }
        }

        Bucket& operator*() const
        {
            return *ptr;
        }

        Iterator& operator++()
        {
            ptr++;
            skip_empty();
            return *this;
        }

        bool operator!=(const Iterator& other) const
        {
            return ptr != other.ptr;
        }
    };

    Allocator alloc = {};
    Slice<Bucket> buckets = {};
    usize size = 0;

    static HashMap<K, V> create(Allocator allocator)
    {
        return HashMap<K, V>{.alloc = allocator};
    }

    void destroy()
    {
        if (buckets.data != nullptr) {
            alloc.free_slice(buckets);
            buckets = {};
            size = 0;
        }
    }

    void clear()
    {
        if (buckets.data != nullptr) {
            memset(buckets.data, 0, buckets.count * sizeof(Bucket));
        }
        size = 0;
    }

    bool is_empty() const
    {
        return size == 0;
    }

    Iterator begin() const
    {
        Bucket* start = buckets.data;
        Bucket* stop = buckets.data != nullptr ? buckets.data + buckets.count : nullptr;
        Iterator it = {.ptr = start, .end = stop};
        it.skip_empty();
        return it;
    }

    Iterator end() const
    {
        Bucket* stop = buckets.data != nullptr ? buckets.data + buckets.count : nullptr;
        return Iterator{.ptr = stop, .end = stop};
    }

    bool reserve(usize min_entries)
    {
        if (min_entries == 0) {
            return true;
        }

        usize new_cap = buckets.count == 0 ? 16 : buckets.count;
        while (min_entries > max_load(new_cap)) {
            if (new_cap > SIZE_MAX / 2) {
                return false;
            }
            new_cap *= 2;
        }

        if (new_cap <= buckets.count) {
            return true;
        }

        return rehash(new_cap);
    }

    bool insert(const K& key, const V& value)
    {
        if (buckets.count == 0 || size >= max_load(buckets.count)) {
            if (buckets.count > SIZE_MAX / 2) {
                return false;
            }
            K key_copy = key;
            V val_copy = value;
            usize new_cap = buckets.count == 0 ? 16 : buckets.count * 2;
            if (!rehash(new_cap)) {
                return false;
            }
            insert_no_grow(key_copy, val_copy);
            return true;
        }

        insert_no_grow(key, value);
        return true;
    }

    V* find(const K& key) const
    {
        if (size == 0) {
            return nullptr;
        }

        u64 h = compute_hash(key);
        usize mask = buckets.count - 1;
        usize idx = h & mask;
        for (usize probed = 0; probed < buckets.count && buckets[idx].hash != 0; probed++) {
            if (buckets[idx].hash == h && buckets[idx].key == key) {
                return &buckets[idx].value;
            }
            idx = (idx + 1) & mask;
        }

        return nullptr;
    }

    bool get(const K& key, V* out) const
    {
        ITO_ASSERT(out != nullptr);
        V* ptr = find(key);
        if (ptr == nullptr) {
            return false;
        }
        *out = *ptr;
        return true;
    }

    bool contains(const K& key) const
    {
        return find(key) != nullptr;
    }

    bool remove(const K& key)
    {
        if (size == 0) {
            return false;
        }

        // we backfill the whole probe chain after a removal
        // so there's no tombstone buckets

        u64 h = compute_hash(key);
        usize mask = buckets.count - 1;
        usize idx = h & mask;
        for (usize probed = 0; probed < buckets.count && buckets[idx].hash != 0; probed++) {
            if (buckets[idx].hash == h && buckets[idx].key == key) {
                usize hole = idx;
                usize next = (hole + 1) & mask;
                while (next != idx && buckets[next].hash != 0) {
                    usize ideal = buckets[next].hash & mask;
                    usize dist_next = (next - ideal) & mask;
                    usize dist_hole = (hole - ideal) & mask;
                    if (dist_hole < dist_next) {
                        buckets[hole] = buckets[next];
                        hole = next;
                    }
                    next = (next + 1) & mask;
                }
                buckets[hole] = Bucket{};
                size--;
                return true;
            }
            idx = (idx + 1) & mask;
        }

        return false;
    }

  private:
    static constexpr usize max_load(usize cap)
    {
        return (cap / 10) * 7 + ((cap % 10) * 7) / 10;
    }

    // zero is reserved as a sentinel to check if a bucket
    // is empty or not so we just completely disallow it
    // (almost impossible to get it realistically but still)
    static u64 compute_hash(const K& key)
    {
        u64 h = hash_key(key);
        return h == 0 ? 1 : h;
    }

    bool rehash(usize new_cap)
    {
        ITO_ASSERT(new_cap >= 16 && (new_cap & (new_cap - 1)) == 0 && new_cap > size);

        Slice<Bucket> new_buckets = alloc.calloc_slice<Bucket>(new_cap);
        if (new_buckets.data == nullptr) {
            return false;
        }

        usize mask = new_cap - 1;
        for (const Bucket& bucket : buckets) {
            if (bucket.hash == 0) {
                continue;
            }
            usize idx = bucket.hash & mask;
            while (new_buckets[idx].hash != 0) {
                idx = (idx + 1) & mask;
            }
            new_buckets[idx] = bucket;
        }

        alloc.free_slice(buckets);
        buckets = new_buckets;
        return true;
    }

    void insert_no_grow(const K& key, const V& value)
    {
        ITO_ASSERT(size < buckets.count);

        u64 h = compute_hash(key);
        usize mask = buckets.count - 1;
        usize idx = h & mask;
        while (buckets[idx].hash != 0) {
            if (buckets[idx].hash == h && buckets[idx].key == key) {
                buckets[idx].value = value;
                return;
            }
            idx = (idx + 1) & mask;
        }

        buckets[idx] = Bucket{.key = key, .value = value, .hash = h};
        size++;
    }
};

} // namespace ito

#endif
