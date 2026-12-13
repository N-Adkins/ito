#include "compiler/token.hpp"

namespace ito
{

static constexpr StrView TOKEN_KIND_NAMES[] = {
#define ITO_TOKEN(name, str) StrView::from_literal(str),
#include "token_kinds.def"
};

StrView Token::text(const SourceMap& sources) const
{
    switch (kind) {
    case TokenKind::Ident:
    case TokenKind::Int:
    case TokenKind::Float:
    case TokenKind::String:
    case TokenKind::Char:
    case TokenKind::StringHead:
    case TokenKind::StringMid:
    case TokenKind::StringTail:
        if (span.is_valid()) {
            return sources.read_span(span);
        }
        break;
    case TokenKind::Invalid:
        if (span.is_valid() && span.start < span.end) {
            return sources.read_span(span);
        }
        break;
    case TokenKind::Semicolon:
        if (synthetic) {
            return StrView::from_literal("<newline>");
        }
        break;
    default:
        break;
    }

    return token_kind_name(kind);
}

StrView token_kind_name(TokenKind kind)
{
    usize idx = static_cast<usize>(kind);
    if (idx >= sizeof(TOKEN_KIND_NAMES) / sizeof(TOKEN_KIND_NAMES[0])) {
        return StrView::from_literal("<unknown>");
    }
    return TOKEN_KIND_NAMES[idx];
}

} // namespace ito
