#include "compiler/lexer.hpp"
#include "common/utf8.hpp"

#include <string.h>

namespace ito
{

namespace
{

struct Keyword {
    StrView text;
    TokenKind kind;
};

constexpr Keyword KEYWORDS[] = {
#define ITO_TOKEN(name, str)
#define ITO_KEYWORD(name, str) {StrView::from_literal(str), TokenKind::name},
#include "compiler/token_kinds.def"
};

bool is_newline(char c)
{
    return c == '\n' || c == '\r';
}

bool is_ident_start(char c)
{
    return c == '_' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

bool is_decimal(char c)
{
    return c >= '0' && c <= '9';
}

unsigned digit_value(char c)
{
    if (is_decimal(c)) {
        return static_cast<unsigned>(c - '0');
    }
    if (c >= 'a' && c <= 'f') {
        return static_cast<unsigned>(c - 'a') + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return static_cast<unsigned>(c - 'A') + 10;
    }
    return 16;
}

bool is_ident_char(char c)
{
    return is_ident_start(c) || is_decimal(c);
}

bool ends_statement(TokenKind kind)
{
    switch (kind) {
    case TokenKind::Ident:
    case TokenKind::Int:
    case TokenKind::Float:
    case TokenKind::Char:
    case TokenKind::String:
    case TokenKind::StringTail:
    case TokenKind::KwTrue:
    case TokenKind::KwFalse:
    case TokenKind::KwNull:
    case TokenKind::RParen:
    case TokenKind::RBracket:
    case TokenKind::RBrace:
    case TokenKind::Question:
    case TokenKind::KwReturn:
    case TokenKind::KwFail:
    case TokenKind::KwYield:
    case TokenKind::KwBreak:
    case TokenKind::KwContinue:
        return true;
    default:
        return false;
    }
}

} // namespace

Lexer Lexer::create(SourceFile file, DiagEngine& diagnostics)
{
    return Lexer{
        .file = file,
        .diag = &diagnostics,
        .interpolations = {.alloc = diagnostics.alloc},
    };
}

void Lexer::destroy()
{
    interpolations.destroy();
}

char Lexer::peek(usize ahead) const
{
    return ahead < file.src.len - pos ? file.src.raw[pos + ahead] : '\0';
}

bool Lexer::take(char c)
{
    if (peek() != c) {
        return false;
    }
    ++pos;
    return true;
}

SourceSpan Lexer::span(usize begin, usize end) const
{
    return {file.offset + static_cast<u32>(begin), file.offset + static_cast<u32>(end)};
}

Token Lexer::token(TokenKind kind, usize start)
{
    insert_semicolon = ends_statement(kind);
    return {.span = span(start, pos), .kind = kind};
}

Token Lexer::invalid(usize start, const char* message, const char* label)
{
    diag->error("%s", message).primary_span(span(start, pos), "%s", label).emit();
    return token(TokenKind::Invalid, start);
}

bool Lexer::skip_comment(Token* result, usize* newline)
{
    const usize start = pos;
    const bool block = peek(1) == '*';
    pos += 2;

    SourceSpan bad_byte = SourceSpan::none();
    while (pos < file.src.len) {
        if (block && peek() == '*' && peek(1) == '/') {
            break;
        }
        if (is_newline(peek())) {
            if (!block) {
                break;
            }
            if (*newline == file.src.len) {
                *newline = pos;
            }
        }

        const usize begin = pos;
        if (!advance_source_scalar(file.src, pos) && !bad_byte.is_valid()) {
            bad_byte = span(begin, pos);
        }
    }

    if (block) {
        if (pos == file.src.len) {
            *result = invalid(start, "unterminated comment", "missing */");
            return false;
        }
        pos += 2;
    }
    if (bad_byte.is_valid()) {
        diag->error("invalid source byte")
            .primary_span(bad_byte, "invalid UTF-8 or NUL byte")
            .emit();
        *result = token(TokenKind::Invalid, start);
        return false;
    }
    return true;
}

bool Lexer::skip_trivia(Token* result)
{
    usize newline = file.src.len;
    while (pos < file.src.len) {
        const char c = peek();
        if (c == ' ' || c == '\t' || c == '\v' || c == '\f') {
            ++pos;
            continue;
        }
        if (is_newline(c)) {
            newline = pos++;
            if (c == '\r') {
                take('\n');
            }
        } else if (c == '/' && (peek(1) == '/' || peek(1) == '*')) {
            if (!skip_comment(result, &newline)) {
                return false;
            }
        } else {
            break;
        }
        if (insert_semicolon && newline != file.src.len) {
            break;
        }
    }

    const bool eof = pos == file.src.len;
    if (eof && !interpolations.is_empty()) {
        diag->error("unterminated interpolation")
            .primary_span(span(pos, pos), "expected }")
            .secondary_span(interpolations.last().opening, "interpolation starts here")
            .emit();
        interpolations.clear();
        *result = token(TokenKind::Invalid, pos);
        return false;
    }
    if (insert_semicolon && (newline != file.src.len || eof)) {
        insert_semicolon = false;
        *result = {.span = span(newline, newline), .kind = TokenKind::Semicolon, .synthetic = true};
        return false;
    }
    if (eof) {
        *result = token(TokenKind::Eof, pos);
        return false;
    }
    return true;
}

Token Lexer::scan_identifier()
{
    const usize start = pos;
    while (is_ident_char(peek())) {
        ++pos;
    }
    const StrView name = file.src.subview(start, pos - start);
    for (const Keyword& keyword : KEYWORDS) {
        if (name == keyword.text) {
            return token(keyword.kind, start);
        }
    }
    return token(TokenKind::Ident, start);
}

bool Lexer::scan_digits(unsigned base)
{
    if (digit_value(peek()) >= base) {
        return false;
    }
    do {
        ++pos;
        if (take('_') && digit_value(peek()) >= base) {
            return false;
        }
    } while (digit_value(peek()) < base);
    return true;
}

Token Lexer::scan_number()
{
    const usize start = pos;
    unsigned base = 10;
    if (peek() == '0') {
        const char prefix = peek(1);
        if (prefix == 'x' || prefix == 'X') {
            base = 16;
        } else if (prefix == 'b' || prefix == 'B') {
            base = 2;
        }
    }
    if (base != 10) {
        pos += 2;
    }

    TokenKind kind = TokenKind::Int;
    bool valid = scan_digits(base);
    if (base == 10 && peek() == '.' && is_decimal(peek(1))) {
        ++pos;
        kind = TokenKind::Float;
        if (!scan_digits(10)) {
            valid = false;
        }
    }
    if (base == 10 && (take('e') || take('E'))) {
        kind = TokenKind::Float;
        if (peek() == '+' || peek() == '-') {
            ++pos;
        }
        if (!scan_digits(10)) {
            valid = false;
        }
    }

    if (!valid || is_ident_char(peek())) {
        while (is_ident_char(peek())) {
            ++pos;
        }
        return invalid(start, "invalid number", "expected digits with optional separators");
    }
    return token(kind, start);
}

bool Lexer::scan_escape()
{
    if (take('u')) {
        if (!take('{')) {
            return false;
        }
        const usize start = pos;
        u32 value = 0;
        while (digit_value(peek()) < 16 && pos - start < 6) {
            value = value * 16 + digit_value(peek());
            ++pos;
        }
        if (pos == start || !take('}')) {
            return false;
        }
        // checks if valid utf-8 scalar
        return value <= 0x10ffff && (value < 0xd800 || value > 0xdfff);
    }

    const char c = peek();
    if (c == '\0' || is_newline(c)) {
        return false;
    }
    advance_source_scalar(file.src, pos);

    // is \n \r \t \0 \\ \ \" \' \$
    return strchr("nrt0\\\"'$", c) != nullptr;
}

Token Lexer::scan_literal()
{
    const usize start = pos;
    const char delimiter = file.src.raw[pos++];
    const bool continuation = delimiter == '}';
    const char quote = continuation ? '"' : delimiter;
    const char* problem = nullptr;
    usize count = 0;

    while (pos < file.src.len && !is_newline(peek()) && peek() != quote) {
        if (quote == '"' && peek() == '$' && peek(1) == '{') {
            if (!interpolations.push({.opening = span(pos, pos + 2)})) {
                pos += 2;
                diag->state->fail(CompileStatus::OutOfMemory);
                return token(TokenKind::Invalid, start);
            }
            pos += 2;
            if (problem) {
                return invalid(start, "invalid literal", problem);
            }
            return token(continuation ? TokenKind::StringMid : TokenKind::StringHead, start);
        }

        if (take('\\')) {
            if (!scan_escape()) {
                problem = "invalid escape sequence";
            }
        } else if (!advance_source_scalar(file.src, pos)) {
            problem = "invalid UTF-8 or NUL byte";
        }
        ++count;
    }

    if (!take(quote)) {
        return invalid(start, "unterminated literal", "missing closing quote");
    }
    if (problem) {
        return invalid(start, "invalid literal", problem);
    }
    if (quote == '\'') {
        if (count != 1) {
            return invalid(start, "invalid character literal", "expected one Unicode scalar");
        }
        return token(TokenKind::Char, start);
    }
    return token(continuation ? TokenKind::StringTail : TokenKind::String, start);
}

Token Lexer::scan_punctuation()
{
    const usize start = pos;
    const char c = file.src.raw[pos++];
    switch (c) {
    case '{':
        return token(TokenKind::LBrace, start);
    case '}':
        return token(TokenKind::RBrace, start);
    case '(':
        return token(TokenKind::LParen, start);
    case ')':
        return token(TokenKind::RParen, start);
    case '[':
        return token(TokenKind::LBracket, start);
    case ']':
        return token(TokenKind::RBracket, start);
    case ',':
        return token(TokenKind::Comma, start);
    case '.':
        return token(TokenKind::Dot, start);
    case ';':
        return token(TokenKind::Semicolon, start);
    case '?':
        return token(TokenKind::Question, start);
    case '%':
        return token(TokenKind::Percent, start);
    case ':':
        return token(take('=') ? TokenKind::ColonEq : TokenKind::Colon, start);
    case '+':
        return token(take('=') ? TokenKind::PlusEq : TokenKind::Plus, start);
    case '-':
        return token(take('=') ? TokenKind::MinusEq : TokenKind::Minus, start);
    case '*':
        return token(take('=') ? TokenKind::StarEq : TokenKind::Star, start);
    case '/':
        return token(take('=') ? TokenKind::SlashEq : TokenKind::Slash, start);
    case '!':
        return token(take('=') ? TokenKind::BangEq : TokenKind::Bang, start);
    case '<':
        return token(take('=') ? TokenKind::LtEq : TokenKind::Lt, start);
    case '>':
        return token(take('=') ? TokenKind::GtEq : TokenKind::Gt, start);
    case '&':
        return token(take('&') ? TokenKind::AndAnd : TokenKind::Ampersand, start);
    case '|':
        return token(take('|') ? TokenKind::OrOr : TokenKind::Pipe, start);
    case '=':
        if (take('>')) {
            return token(TokenKind::Arrow, start);
        }
        return token(take('=') ? TokenKind::EqEq : TokenKind::Eq, start);
    default:
        pos = start;
        if (!advance_source_scalar(file.src, pos)) {
            return invalid(start, "invalid source byte", "invalid UTF-8 or NUL byte");
        }
        return invalid(start, "unexpected character", "not part of an Ito token");
    }
}

Token Lexer::next()
{
    if (diag->state->failed()) {
        return token(TokenKind::Eof, pos);
    }

    Token result;
    if (!skip_trivia(&result)) {
        return result;
    }

    const char c = peek();
    if (is_ident_start(c)) {
        return scan_identifier();
    }
    if (is_decimal(c)) {
        return scan_number();
    }
    if (c == '"' || c == '\'') {
        return scan_literal();
    }

    if (!interpolations.is_empty()) {
        LexerInterpolation& interpolation = interpolations.last();
        if (c == '{') {
            ++interpolation.brace_depth;
        } else if (c == '}') {
            if (interpolation.brace_depth == 0) {
                interpolations.pop();
                return scan_literal();
            }
            --interpolation.brace_depth;
        }
    }
    return scan_punctuation();
}

} // namespace ito
