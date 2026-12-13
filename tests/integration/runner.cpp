#include "common/defer.hpp"
#include "common/io.hpp"
#include "compiler/lexer.hpp"
#include "diag/render.hpp"

#include <stdio.h>
#include <string.h>

using namespace ito;

namespace
{

bool run_program(const SourceFile& file, DiagEngine& diag)
{
    Lexer lexer = Lexer::create(file, diag);
    defer { lexer.destroy(); };

    usize count = 0;
    u32 end = file.offset;
    for (;;) {
        const Token token = lexer.next();
        if (diag.state->failed()) {
            return false;
        }
        if (token.kind == TokenKind::Invalid) {
            end = token.span.end;
            continue;
        }
        if (!token.span.is_valid() || token.span.start < end ||
            token.span.end > file.offset + file.src.len) {
            fprintf(stderr, "Invalid token span at byte %u\n", end);
            return false;
        }
        if (token.kind == TokenKind::Eof) {
            if (token.span.start != file.offset + file.src.len ||
                (count == 0 && !diag.has_error())) {
                fprintf(stderr, "Empty program or premature EOF at byte %u\n", token.span.start);
                return false;
            }
            break;
        }
        if (!token.synthetic) {
            if (token.span.start == token.span.end) {
                fprintf(stderr, "Empty token at byte %u\n", token.span.start);
                return false;
            }
            ++count;
        }
        end = token.span.end;
    }
    return !diag.has_error();
}

} // namespace

int main(int argc, char** argv)
{
    if (argc != 2) {
        fprintf(stderr, "Usage: ito_test_integration <program.ito>\n");
        return 1;
    }

    const ItoConfig config = ito_config_default();
    const Allocator alloc = {.raw = config.allocator};
    const IO io = {.raw = config.io};
    DynArray<char> source = {.alloc = alloc};
    defer { source.destroy(); };

    SourceMap sources = SourceMap::create(alloc);
    defer { sources.destroy(); };
    const StrView path = {argv[1], strlen(argv[1])};
    u32 offset = 0;
    if (!sources.next_offset(&offset)) {
        fprintf(stderr, "%s: Source map full\n", argv[1]);
        return 1;
    }
    const u32 available = UINT32_MAX - offset;
    const u32 limit =
        available < config.max_source_file_bytes ? available : config.max_source_file_bytes;
    const ItoIOError error = io.read_file(argv[1], limit, source);
    if (error != ITO_IO_OK) {
        fprintf(stderr, "%s: %s\n", argv[1], io_error_message(error));
        return 1;
    }
    if (!sources.add_file(path, {source.items, source.size})) {
        fprintf(stderr, "%s: Out of memory adding source file\n", argv[1]);
        return 1;
    }

    CompileState state = {};
    DiagEngine diag = DiagEngine::create(state, config);
    defer { diag.destroy(); };
    const bool ok = run_program(sources.files.last(), diag);
    if (!render_diagnostics(stderr, diag, sources) || !ok) {
        fprintf(stderr, "Failed: %s\n", argv[1]);
        return 1;
    }
    return 0;
}
