#include "common/defer.hpp"
#include "compiler/lexer.hpp"
#include "diag/render.hpp"
#include "support/mock_allocator.hpp"

#include <doctest/doctest.h>

using namespace ito;

namespace
{
void check_output(const DiagEngine& diag, const SourceMap& map, StrView expected)
{
    FILE* stream = tmpfile();
    REQUIRE(stream != nullptr);
    defer { fclose(stream); };
    REQUIRE(render_diagnostics(stream, diag, map));
    REQUIRE(fseek(stream, 0, SEEK_SET) == 0);
    char buf[1024] = {};
    const usize size = fread(buf, 1, sizeof(buf), stream);
    REQUIRE(size < sizeof(buf));
    CAPTURE(buf);
    const StrView actual = {.raw = buf, .len = size};
    CHECK(actual == expected);
}
} // namespace

TEST_CASE("lexer diagnostic at EOF keeps both labels without notes")
{
    SourceMap map = SourceMap::create(libc_allocator());
    defer { map.destroy(); };
    REQUIRE(map.add_file(StrView::from_literal("test.ito"), StrView::from_literal("\"${x")));
    CompileState state = {};
    DiagEngine diag = DiagEngine::create(state);
    defer { diag.destroy(); };
    Lexer lexer = Lexer::create(map.files.last(), diag);
    defer { lexer.destroy(); };
    CHECK(lexer.next().kind == TokenKind::StringHead);
    CHECK(lexer.next().kind == TokenKind::Ident);
    CHECK(lexer.next().kind == TokenKind::Invalid);
    CHECK(lexer.next().kind == TokenKind::Eof);
    REQUIRE(diag.has_error());
    check_output(diag, map,
                 StrView::from_literal("error: unterminated interpolation\n"
                                       "  ╭─ test.ito:1:5\n"
                                       "  │\n"
                                       "1 │ \"${x\n"
                                       "  │  ── ━ expected }\n"
                                       "  │  ╰─ interpolation starts here\n"));
}

TEST_CASE("diagnostic gutter, cross-file labels, Unicode, tabs and notes")
{
    SourceMap map = SourceMap::create(libc_allocator());
    defer { map.destroy(); };
    REQUIRE(map.add_file(StrView::from_literal("a.ito"), StrView::from_literal("x")));
    u32 off = 0;
    REQUIRE(map.add_file(StrView::from_literal("b.ito"),
                         StrView::from_literal("\n\n\n\n\n\n\n\n\r\n\té x\r\n"), &off));
    CompileState state = {};
    DiagEngine diag = DiagEngine::create(state);
    defer { diag.destroy(); };
    diag.warning("duplicate %s", "x")
        .primary_span({off + 14, off + 15}, "here")
        .secondary_span({0, 1}, "previous")
        .note("one")
        .note("two")
        .emit();
    CHECK_FALSE(diag.has_error());
    diag.error("another").primary("no source").emit();
    REQUIRE(diag.has_error());
    check_output(diag, map,
                 StrView::from_literal("warning: duplicate x\n"
                                       "   ╭─ b.ito:10:7\n"
                                       "   │\n"
                                       "10 │     é x\n"
                                       "   │       ━ here\n"
                                       "   ├─ a.ito:1:1\n"
                                       "   │\n"
                                       " 1 │ x\n"
                                       "   │ ─ previous\n"
                                       "   ├─ note: one\n"
                                       "   ╰─ note: two\n"
                                       "\n"
                                       "error: another\n"
                                       "  │ no source\n"));
}

TEST_CASE("earlier secondary lines appear first with the header at the primary location")
{
    SourceMap map = SourceMap::create(libc_allocator());
    defer { map.destroy(); };
    REQUIRE(map.add_file(StrView::from_literal("test.ito"), StrView::from_literal("a\nb\nc\n")));
    CompileState state = {};
    DiagEngine diag = DiagEngine::create(state);
    defer { diag.destroy(); };
    diag.error("missing brace")
        .primary_span({6, 6}, "expected }")
        .secondary_span({0, 3}, "opened here")
        .emit();
    check_output(diag, map,
                 StrView::from_literal("error: missing brace\n"
                                       "  ╭─ test.ito:4:1\n"
                                       "  │\n"
                                       "1 │ a\n"
                                       "  │ ─ opened here\n"
                                       "  ⋮\n"
                                       "4 │ \n"
                                       "  │ ━ expected }\n"));
}

TEST_CASE("malformed source bytes use one replacement column")
{
    SourceMap map = SourceMap::create(libc_allocator());
    defer { map.destroy(); };
    REQUIRE(map.add_file(StrView::from_literal("test.ito"), StrView::from_literal("/*\x80*/ @")));
    CompileState state = {};
    DiagEngine diag = DiagEngine::create(state);
    defer { diag.destroy(); };
    diag.error("unexpected character").primary_span({6, 7}, "here").emit();
    check_output(diag, map,
                 StrView::from_literal("error: unexpected character\n"
                                       "  ╭─ test.ito:1:7\n"
                                       "  │\n"
                                       "1 │ /*�*/ @\n"
                                       "  │       ━ here\n"));
}

TEST_CASE("diagnostic limits keep the first messages and stop on errors only")
{
    ItoConfig config = ito_config_default();
    config.max_errors = 2;
    config.max_warnings = 1;
    CompileState state = {};
    DiagEngine diag = DiagEngine::create(state, config);
    defer { diag.destroy(); };

    diag.warning("first").emit();
    REQUIRE(diag.arena.head != nullptr);
    const usize used = diag.arena.head->used;
    diag.warning("suppressed").primary("label").secondary("another").note("note").emit();
    CHECK(diag.arena.head->used == used);
    CHECK_FALSE(diag.has_error());
    CHECK(diag.warning_count == 1);

    diag.error("second").emit();
    CHECK(diag.has_error());
    CHECK_FALSE(state.failed());
    diag.error("third").emit();
    CHECK(state.status == CompileStatus::TooManyErrors);
    const usize final_size = diag.arena.head->used;
    diag.error("ignored").note("ignored").emit();
    CHECK(diag.arena.head->used == final_size);
    CHECK(diag.error_count == 2);
    CHECK(diag.diags.size == 3);
    check_output(diag, {},
                 StrView::from_literal("warning: first\n\nerror: second\n\nerror: third\n"
                                       "error: too many errors, stopping compilation (2)\n"));
}

TEST_CASE("diagnostic allocation failures survive without a stored diagnostic")
{
    test::MockAllocator mock = {.fail_after = 1};
    ItoConfig config = ito_config_default();
    config.allocator = mock.allocator().raw;
    CompileState state = {};
    DiagEngine diag = DiagEngine::create(state, config);
    defer { diag.destroy(); };

    SUBCASE("diagnostic array")
    {
        diag.error("bad token").emit();
    }
    SUBCASE("note storage")
    {
        diag.error("bad token").note("reason").emit();
    }
    SUBCASE("label formatting")
    {
        diag.arena.block_size = 8;
        diag.error("error").primary("a longer label").emit();
    }
    SUBCASE("copying notes")
    {
        diag.arena.block_size = 8;
        mock.fail_after = 2;
        diag.error("a").note("b").emit();
    }
    CHECK(state.status == CompileStatus::OutOfMemory);
    CHECK(diag.has_error());
    CHECK(diag.diags.is_empty());
    check_output(diag, {}, StrView::from_literal("error: out of memory, stopping compilation\n"));
}
