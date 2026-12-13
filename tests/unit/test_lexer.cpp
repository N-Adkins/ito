#include "common/defer.hpp"
#include "compiler/lexer.hpp"
#include "support/mock_allocator.hpp"

#include <doctest/doctest.h>
#include <initializer_list>

using namespace ito;
using K = TokenKind;

namespace
{
void check_tokens(StrView source, std::initializer_list<K> expected)
{
    test::MockAllocator mock = {};
    {
        ItoConfig config = ito_config_default();
        config.allocator = mock.allocator().raw;
        CompileState state = {};
        DiagEngine diag = DiagEngine::create(state, config);
        defer { diag.destroy(); };
        Lexer lexer = Lexer::create({.src = source, .offset = 7}, diag);
        defer { lexer.destroy(); };
        u32 previous = 7;
        usize errors = 0;
        for (K kind : expected) {
            const Token t = lexer.next();
            CAPTURE(previous);
            REQUIRE(t.kind == kind);
            CHECK(t.span.start >= previous);
            CHECK(t.span.end >= t.span.start);
            CHECK(t.span.end <= source.len + 7);
            CHECK(t.synthetic == (kind == K::Semicolon && t.span.start == t.span.end));
            previous = t.span.end;
            if (kind == K::Invalid) {
                ++errors;
            }
        }
        for (int i = 0; i < 2; ++i) {
            const Token eof = lexer.next();
            CHECK(eof.kind == K::Eof);
            CHECK(eof.span.start == source.len + 7);
            CHECK(eof.span.end == eof.span.start);
        }
        CHECK(diag.has_error() == (errors != 0));
        CHECK(diag.diags.size == errors);
    }
    CHECK(mock.live_bytes == 0);
}
} // namespace

TEST_CASE("all keyword and punctuation spellings")
{
    CompileState state = {};
    DiagEngine diag = DiagEngine::create(state);
    defer { diag.destroy(); };
    for (unsigned i = static_cast<unsigned>(K::KwOperator); i <= static_cast<unsigned>(K::OrOr);
         ++i) {
        const auto kind = static_cast<K>(i);
        const StrView text = token_kind_name(kind);
        Lexer lexer = Lexer::create({.src = text}, diag);
        defer { lexer.destroy(); };
        CAPTURE(i);
        const Token token = lexer.next();
        CHECK(token.kind == kind);
        CHECK(token.span.end == text.len);
        CHECK_FALSE(token.synthetic);
    }
    CHECK_FALSE(diag.has_error());
    check_tokens(StrView::from_literal("mut spawn Thread"),
                 {K::Ident, K::Ident, K::Ident, K::Semicolon});
    check_tokens(StrView::from_literal("_123 true2 thread_name Thread =>==!=<=&&||"),
                 {K::Ident, K::Ident, K::Ident, K::Ident, K::Arrow, K::EqEq, K::BangEq, K::LtEq,
                  K::AndAnd, K::OrOr});
}

TEST_CASE("comments and statement boundaries")
{
    check_tokens({}, {});
    check_tokens(StrView::from_literal(" \n\n// hi\r\n/* x */"), {});
    check_tokens(
        StrView::from_literal("proc f() {\r\n x := 2 + // hi\n\n 3/*\n*/return x; // ok\n}"),
        {K::KwProc, K::Ident, K::LParen, K::RParen, K::LBrace, K::Ident, K::ColonEq, K::Int,
         K::Plus, K::Int, K::Semicolon, K::KwReturn, K::Ident, K::Semicolon, K::RBrace,
         K::Semicolon});
    check_tokens(StrView::from_literal(
                     "true\nfalse\nnull\n)\n]\n?\nreturn\nfail\nyield\nbreak\ncontinue//end"),
                 {K::KwTrue,   K::Semicolon, K::KwFalse,    K::Semicolon, K::KwNull,   K::Semicolon,
                  K::RParen,   K::Semicolon, K::RBracket,   K::Semicolon, K::Question, K::Semicolon,
                  K::KwReturn, K::Semicolon, K::KwFail,     K::Semicolon, K::KwYield,  K::Semicolon,
                  K::KwBreak,  K::Semicolon, K::KwContinue, K::Semicolon});
}

TEST_CASE("numbers, separators and member access")
{
    check_tokens(StrView::from_literal("1_000 0xAB_12 0b10_01 1.0e-5 1e+2 2.34_56 1.foo"),
                 {K::Int, K::Int, K::Int, K::Float, K::Float, K::Float, K::Int, K::Dot, K::Ident,
                  K::Semicolon});
    check_tokens(StrView::from_literal("0x 0b12 3__4 5_ 7e- 1abc 0x_a 1.0_ 42"),
                 {K::Invalid, K::Invalid, K::Invalid, K::Invalid, K::Invalid, K::Invalid,
                  K::Invalid, K::Invalid, K::Int, K::Semicolon});
}

TEST_CASE("literals and recovery")
{
    check_tokens(StrView::from_literal(R"ito('a' 'é' '😀' '\n' '\u{10ffff}' "hi\t\"\\")ito"),
                 {K::Char, K::Char, K::Char, K::Char, K::Char, K::String, K::Semicolon});
    check_tokens(StrView::from_literal(R"ito('' 'ab' '\u{d800}' '\u{110000}' "\q")ito"),
                 {K::Invalid, K::Invalid, K::Invalid, K::Invalid, K::Invalid});
    check_tokens(StrView::from_literal("\"\xc0\xaf\" '\xed\xa0\x80' @\0x"),
                 {K::Invalid, K::Invalid, K::Invalid, K::Invalid, K::Ident, K::Semicolon});
    check_tokens(StrView::from_literal("\"oops\nok\n/* unfinished"),
                 {K::Invalid, K::Ident, K::Semicolon, K::Invalid});
    check_tokens(StrView::from_literal("'oops"), {K::Invalid});
    check_tokens(StrView::from_literal("\"oops\\"), {K::Invalid});
}

TEST_CASE("nested interpolations track their own brace depth")
{
    check_tokens(StrView::from_literal(R"ito("a${f({x: "b${n}"})} c${'}'}")ito"),
                 {K::StringHead, K::Ident, K::LParen, K::LBrace, K::Ident, K::Colon, K::StringHead,
                  K::Ident, K::StringTail, K::RBrace, K::RParen, K::StringMid, K::Char,
                  K::StringTail, K::Semicolon});
    check_tokens(StrView::from_literal(R"ito("\${literal}")ito"), {K::String, K::Semicolon});
    check_tokens(StrView::from_literal(R"ito("a${x)ito"), {K::StringHead, K::Ident, K::Invalid});
}

TEST_CASE("tokens retain source spelling and global byte offsets")
{
    SourceMap map = SourceMap::create(libc_allocator());
    defer { map.destroy(); };
    REQUIRE(map.add_file({}, StrView::from_literal("123")));
    REQUIRE(map.add_file({}, StrView::from_literal("\"${x}${y}!\" // hi\r\n;")));
    CompileState state = {};
    DiagEngine diag = DiagEngine::create(state);
    defer { diag.destroy(); };
    Lexer lexer = Lexer::create(map.files.last(), diag);
    defer { lexer.destroy(); };
    const Token first = lexer.next();
    CHECK(first.span.start == 4);
    CHECK(first.text(map) == StrView::from_literal("\"${"));
    CHECK(lexer.next().text(map) == StrView::from_literal("x"));
    CHECK(lexer.next().text(map) == StrView::from_literal("}${"));
    CHECK(lexer.next().text(map) == StrView::from_literal("y"));
    CHECK(lexer.next().text(map) == StrView::from_literal("}!\""));
    const Token semi = lexer.next();
    CHECK(semi.span.start == 21);
    CHECK(semi.span.start == semi.span.end);
    CHECK(semi.text(map) == StrView::from_literal("<newline>"));
    CHECK(lexer.next().text(map) == StrView::from_literal(";"));
    CHECK(lexer.next().kind == K::Eof);
}

TEST_CASE("malformed comments recover at their end")
{
    check_tokens(StrView::from_literal("// \xff hidden\nok"), {K::Invalid, K::Ident, K::Semicolon});
    check_tokens(StrView::from_literal("/* \0 hidden */ok"), {K::Invalid, K::Ident, K::Semicolon});
}

TEST_CASE("unknown UTF-8 escapes consume one scalar")
{
    CompileState state = {};
    DiagEngine diag = DiagEngine::create(state);
    defer { diag.destroy(); };
    Lexer lexer = Lexer::create({.src = StrView::from_literal("\"\\é\"")}, diag);
    defer { lexer.destroy(); };
    REQUIRE(lexer.next().kind == K::Invalid);
    REQUIRE(diag.diags.size == 1);
    CHECK(diag.diags[0].primary_label == StrView::from_literal("invalid escape sequence"));
}

TEST_CASE("interpolation stack grows and reuses storage")
{
    test::MockAllocator mock = {};
    {
        ItoConfig config = ito_config_default();
        config.allocator = mock.allocator().raw;
        CompileState state = {};
        DiagEngine diag = DiagEngine::create(state, config);
        defer { diag.destroy(); };

        char text[1024];
        usize len = 0;
        for (int repeat = 0; repeat < 2; ++repeat) {
            for (int i = 0; i < 64; ++i) {
                text[len++] = '"';
                text[len++] = '$';
                text[len++] = '{';
            }
            text[len++] = 'x';
            for (int i = 0; i < 64; ++i) {
                text[len++] = '}';
                text[len++] = '"';
            }
            text[len++] = ';';
        }

        Lexer lexer = Lexer::create({.src = {text, len}}, diag);
        defer { lexer.destroy(); };
        usize allocations = 0;
        for (int repeat = 0; repeat < 2; ++repeat) {
            for (int i = 0; i < 64; ++i) {
                REQUIRE(lexer.next().kind == K::StringHead);
            }
            REQUIRE(lexer.next().kind == K::Ident);
            for (int i = 0; i < 64; ++i) {
                REQUIRE(lexer.next().kind == K::StringTail);
            }
            REQUIRE(lexer.next().kind == K::Semicolon);
            CHECK(lexer.interpolations.is_empty());
            if (repeat == 0) {
                allocations = mock.alloc_count + mock.realloc_count;
            }
            CHECK(mock.alloc_count + mock.realloc_count == allocations);
        }
        CHECK(lexer.next().kind == K::Eof);
        CHECK(diag.arena.head == nullptr);
        CHECK_FALSE(diag.has_error());
    }
    CHECK(mock.live_bytes == 0);
}

TEST_CASE("interpolation allocation failure stops the lexer")
{
    test::MockAllocator mock = {.fail_after = 2};
    ItoConfig config = ito_config_default();
    config.allocator = mock.allocator().raw;
    CompileState state = {};
    DiagEngine diag = DiagEngine::create(state, config);
    defer { diag.destroy(); };
    diag.warning("first").emit();
    REQUIRE_FALSE(state.failed());
    Lexer lexer = Lexer::create({.src = StrView::from_literal(R"ito("${x}")ito")}, diag);
    defer { lexer.destroy(); };
    CHECK(lexer.next().kind == K::Invalid);
    CHECK(state.status == CompileStatus::OutOfMemory);
    CHECK(diag.has_error());
    CHECK(lexer.next().kind == K::Eof);
}

TEST_CASE("the error limit stops all lexers in the compilation")
{
    CompileState state = {};
    DiagEngine diag = DiagEngine::create(state);
    defer { diag.destroy(); };
    char input[101];
    for (char& c : input) {
        c = '@';
    }
    Lexer lexer = Lexer::create({.src = {input, sizeof(input)}}, diag);
    defer { lexer.destroy(); };
    for (int i = 0; i < 100; ++i) {
        REQUIRE(lexer.next().kind == K::Invalid);
    }
    CHECK(state.status == CompileStatus::TooManyErrors);
    CHECK(lexer.next().kind == K::Eof);
    CHECK(lexer.pos == 100);
    Lexer other = Lexer::create({.src = StrView::from_literal("ok")}, diag);
    defer { other.destroy(); };
    CHECK(other.next().kind == K::Eof);
    CHECK(diag.diags.size == 100);
}
