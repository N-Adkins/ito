#ifndef ITO_COMPILER_LEXER_HPP
#define ITO_COMPILER_LEXER_HPP

#include "compiler/token.hpp"
#include "diag/diag.hpp"

namespace ito
{

struct LexerInterpolation {
    SourceSpan opening = SourceSpan::none();
    u32 brace_depth = 0;
};

struct Lexer {
    SourceFile file = {};
    DiagEngine* diag = nullptr;
    usize pos = 0;
    bool insert_semicolon = false;
    DynArray<LexerInterpolation> interpolations = {};

    static Lexer create(SourceFile file, DiagEngine& diagnostics);
    void destroy();
    Token next();

    char peek(usize ahead = 0) const;
    bool take(char c);
    SourceSpan span(usize begin, usize end) const;
    Token token(TokenKind kind, usize start);
    Token invalid(usize start, const char* message, const char* label);

    bool skip_comment(Token* result, usize* newline);
    bool skip_trivia(Token* result);
    Token scan_identifier();
    Token scan_number();
    bool scan_digits(unsigned base);
    bool scan_escape();
    Token scan_literal();
    Token scan_punctuation();
};

} // namespace ito

#endif
