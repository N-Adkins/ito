#include "common/strview.hpp"
#include "common/types.hpp"

#include <doctest/doctest.h>

using namespace ito;

TEST_CASE("strview empty, literal, indexing, and views")
{
    StrView empty = {};
    CHECK(empty.is_empty());
    CHECK(empty == StrView::from_literal(""));
    CHECK(!(empty != StrView::from_literal("")));

    i32 visited = 0;
    for (char c : empty) {
        (void)c;
        visited++;
    }
    CHECK(visited == 0);

    char ch = 'x';
    CHECK(!empty.get(0, &ch));
    CHECK(ch == 'x');

    constexpr StrView s = StrView::from_literal("thread");
    CHECK(s.len == 6);
    CHECK(!s.is_empty());
    CHECK(s[0] == 't');
    CHECK(s[5] == 'd');

    CHECK(s.get(2, &ch));
    CHECK(ch == 'r');
    CHECK(!s.get(6, &ch));
    CHECK(ch == 'r');

    Slice<const char> chars = s.chars();
    Slice<const u8> bytes = s.bytes();
    CHECK(chars.count == 6);
    CHECK(bytes.count == 6);
    CHECK(chars[0] == 't');
    CHECK(bytes[0] == static_cast<u8>('t'));

    usize iter_count = 0;
    for (char c : s) {
        CHECK(c == s[iter_count]);
        iter_count++;
    }
    CHECK(iter_count == 6);
}

TEST_CASE("strview subview, equality, prefix, suffix, and find")
{
    StrView s = StrView::from_literal("proc foo(x: f32)");

    CHECK(s.subview(0, 4) == StrView::from_literal("proc"));
    CHECK(s.subview(5, 3) == StrView::from_literal("foo"));
    CHECK(s.subview(8) == StrView::from_literal("(x: f32)"));
    CHECK(s.subview(s.len).is_empty());
    CHECK(s.subview(5, 0).is_empty());

    CHECK(s != StrView::from_literal("proc"));
    CHECK(s.starts_with(StrView::from_literal("proc")));
    CHECK(s.starts_with(StrView{}));
    CHECK(!s.starts_with(StrView::from_literal("thread")));

    CHECK(s.ends_with(StrView::from_literal("f32)")));
    CHECK(s.ends_with(StrView{}));
    CHECK(!s.ends_with(StrView::from_literal("i32)")));

    usize idx = 999;
    CHECK(s.find('(', &idx));
    CHECK(idx == 8);
    CHECK(!s.find('?', &idx));
    CHECK(idx == 8);
    CHECK(!StrView{}.find('a', &idx));
}

TEST_CASE("strview hash consistency")
{
    char buf[5] = {'y', 'i', 'e', 'l', 'd'};
    StrView a = StrView::from_literal("yield");
    StrView b = StrView{.raw = buf, .len = 5};
    StrView c = StrView::from_literal("race");

    CHECK(a == b);
    CHECK(a.hash() == b.hash());
    CHECK(a.hash() != c.hash());
    CHECK(StrView{}.hash() == StrView::from_literal("").hash());
}
