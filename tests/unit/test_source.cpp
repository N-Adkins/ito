#include "common/defer.hpp"
#include "diag/source.hpp"
#include "support/mock_allocator.hpp"

#include <doctest/doctest.h>

using namespace ito;
using ito::test::MockAllocator;

TEST_CASE("source map single and multiple files")
{
    MockAllocator mock = {};
    {
        SourceMap map = SourceMap::create(mock.allocator());
        defer { map.destroy(); };

        StrView src0 = StrView::from_literal("proc a() {}");
        StrView src1 = StrView::from_literal("thread b() { yield }");

        u32 off0 = 999;
        u32 off1 = 999;
        REQUIRE(map.add_file(StrView::from_literal("a.ito"), src0, &off0));
        REQUIRE(map.add_file(StrView::from_literal("b.ito"), src1, &off1));

        CHECK(off0 == 0);
        // 1-byte gap for the null terminator
        CHECK(off1 == static_cast<u32>(src0.len) + 1);

        CHECK(map.read_span({off0, off0 + static_cast<u32>(src0.len)}) == src0);
        CHECK(map.read_span({off0 + static_cast<u32>(src0.len) - 1,
                             off0 + static_cast<u32>(src0.len)}) == StrView::from_literal("}"));
        CHECK(map.read_span({off0 + static_cast<u32>(src0.len), off0 + static_cast<u32>(src0.len)})
                  .is_empty());

        CHECK(map.read_span({off1, off1 + 6}) == StrView::from_literal("thread"));
        CHECK(map.read_span({off1 + 13, off1 + 18}) == StrView::from_literal("yield"));
        CHECK(map.read_span({off1 + static_cast<u32>(src1.len), off1 + static_cast<u32>(src1.len)})
                  .is_empty());

        const SourceFile* f0_eof = map.find_file(off0 + static_cast<u32>(src0.len));
        const SourceFile* f1_start = map.find_file(off1);
        REQUIRE(f0_eof != nullptr);
        REQUIRE(f1_start != nullptr);
        CHECK(f0_eof->path == StrView::from_literal("a.ito"));
        CHECK(f1_start->path == StrView::from_literal("b.ito"));
    }

    CHECK(mock.live_bytes == 0);
    CHECK(mock.alloc_count == mock.free_count);
}

TEST_CASE("source map empty file and OOM")
{
    MockAllocator mock = {};
    {
        SourceMap map = SourceMap::create(mock.allocator());
        defer { map.destroy(); };

        u32 off0 = 0;
        u32 off1 = 0;
        REQUIRE(map.add_file(StrView::from_literal("empty.ito"), StrView{}, &off0));
        REQUIRE(map.add_file(StrView::from_literal("next.ito"), StrView::from_literal("x"), &off1));
        CHECK(off0 == 0);
        CHECK(off1 == 1);
        CHECK(map.read_span({off0, off0}).is_empty());
        CHECK(map.read_span({off1, off1 + 1}) == StrView::from_literal("x"));

        CHECK(!SourceSpan::none().is_valid());
        CHECK(SourceSpan{0, 0}.is_valid());
        CHECK(SourceSpan{3, 7}.is_valid());
    }

    CHECK(mock.live_bytes == 0);
    CHECK(mock.alloc_count == mock.free_count);
}

TEST_CASE("source map find file")
{
    MockAllocator mock = {};
    {
        SourceMap map = SourceMap::create(mock.allocator());
        defer { map.destroy(); };

        CHECK(map.find_file(0) == nullptr);

        u32 offsets[5] = {};
        StrView texts[5] = {
            StrView::from_literal("zero"), StrView::from_literal("one"),
            StrView::from_literal("two"),  StrView::from_literal("three"),
            StrView::from_literal("four"),
        };
        for (usize i = 0; i < 5; i++) {
            REQUIRE(map.add_file(texts[i], texts[i], &offsets[i]));
        }

        for (usize i = 0; i < 5; i++) {
            u32 len = static_cast<u32>(texts[i].len);
            const SourceFile* at_start = map.find_file(offsets[i]);
            const SourceFile* at_end = map.find_file(offsets[i] + len);
            REQUIRE(at_start != nullptr);
            REQUIRE(at_end != nullptr);
            CHECK(at_start->path == texts[i]);
            CHECK(at_end->path == texts[i]);
            CHECK(map.read_span({offsets[i], offsets[i] + len}) == texts[i]);
        }

        u32 past_end = offsets[4] + static_cast<u32>(texts[4].len) + 1;
        CHECK(map.find_file(past_end) == nullptr);
    }

    CHECK(mock.live_bytes == 0);
    CHECK(mock.alloc_count == mock.free_count);
}

TEST_CASE("source map reserves the last offset for EOF")
{
    SourceMap map = SourceMap::create(libc_allocator());
    defer { map.destroy(); };

    u32 offset = 0;
    REQUIRE(map.add_file({}, {.raw = nullptr, .len = UINT32_MAX - 1}));
    REQUIRE(map.next_offset(&offset));
    CHECK(offset == UINT32_MAX);
    CHECK_FALSE(map.add_file({}, StrView::from_literal("x")));
    REQUIRE(map.add_file({}, {}));
    CHECK_FALSE(map.next_offset(&offset));
    CHECK_FALSE(map.add_file({}, {}));
}
