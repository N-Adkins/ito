#ifndef ITO_COMPILER_TOKEN_HPP
#define ITO_COMPILER_TOKEN_HPP

#include "common/strview.hpp"
#include "common/types.hpp"
#include "diag/source.hpp"

namespace ito
{

enum class TokenKind : u8 {
#define ITO_TOKEN(name, str) name,
#include "token_kinds.def"
};

struct Token {
    SourceSpan span = SourceSpan::none();
    TokenKind kind = TokenKind::Invalid;
    bool synthetic = false; // for inserted semicolons on newlines like go

    StrView text(const SourceMap& sources) const;
};

StrView token_kind_name(TokenKind kind);

} // namespace ito

#endif
