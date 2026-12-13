#ifndef ITO_DIAG_DIAG_HPP
#define ITO_DIAG_DIAG_HPP

#include "common/arena.hpp"
#include "common/dynarray.hpp"
#include "common/strview.hpp"
#include "compiler/state.hpp"
#include "diag/source.hpp"

namespace ito
{

enum class DiagSeverity : u8 {
    Warning,
    Error,
};

struct DiagInfo {
    DiagSeverity severity = DiagSeverity::Error;
    StrView msg = {};
    StrView primary_label = {};
    SourceSpan primary_span = SourceSpan::none();
    StrView secondary_label = {};
    SourceSpan secondary_span = SourceSpan::none();
    Slice<StrView> notes = {};
};

struct DiagEngine;

// should never be manually constructed
struct DiagBuilder {
    DiagEngine* engine = nullptr;
    DiagInfo info = {};

    DiagBuilder& primary(const char* format, ...) ITO_PRINTF_ATTRIB(2, 3);
    DiagBuilder& primary_span(SourceSpan span, const char* format, ...) ITO_PRINTF_ATTRIB(3, 4);
    DiagBuilder& secondary(const char* format, ...) ITO_PRINTF_ATTRIB(2, 3);
    DiagBuilder& secondary_span(SourceSpan span, const char* format, ...) ITO_PRINTF_ATTRIB(3, 4);
    DiagBuilder& note(const char* format, ...) ITO_PRINTF_ATTRIB(2, 3);

    // cleans up scratch and sends diagnostic to engine
    void emit();
};

// use is kind of like this, assuming DiagEngine diag;
//
// diag.error("unexpected thing %s", thing)
//     .primary_span(span, "look here's the issue!")
//     .secondary("can do it without span too")
//     .note("bottom of error message")
//     .emit();
//
// should also be noted that this is NOT thread safe

struct DiagEngine {
    CompileState* state = nullptr;
    u32 error_count = 0;
    u32 warning_count = 0;
    u32 error_limit = 0;
    u32 warning_limit = 0;
    Allocator alloc = {};
    Arena arena;
    DynArray<DiagInfo> diags;

    // used by builder
    DynArray<StrView> note_scratch;

    static DiagEngine create(CompileState& state, const ItoConfig& config = ito_config_default());
    void destroy();

    DiagBuilder warning(const char* format, ...) ITO_PRINTF_ATTRIB(2, 3);
    DiagBuilder error(const char* format, ...) ITO_PRINTF_ATTRIB(2, 3);

    StrView format_message(const char* format, va_list args) ITO_PRINTF_ATTRIB(2, 0);
    bool has_error() const;
    bool suppressed(DiagSeverity severity) const;
};

} // namespace ito

#endif
