#include "compiler/token.hpp"

namespace ito
{

static constexpr StrView TOKEN_KIND_NAMES[] = {
#define ITO_TOKEN(name, str) StrView::from_literal(str),
#include "token_kinds.def"
};

StrView Token::text(const SourceMap& sources) const
{
    if (synthetic && kind == TokenKind::Semicolon) {
        // artificially inserted semicolon on newline,
        // cleaner to call it that
        return StrView::from_literal("newline");
    }
    return sources.read_span(span);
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
