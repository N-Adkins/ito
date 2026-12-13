#include "diag.hpp"
#include <cstdarg>

namespace ito
{

DiagBuilder& DiagBuilder::primary(const char* format, ...)
{
    if (!engine || engine->state->failed()) {
        return *this;
    }
    va_list args;
    va_start(args, format);
    info.primary_label = engine->format_message(format, args);
    va_end(args);
    return *this;
}

DiagBuilder& DiagBuilder::primary_span(SourceSpan span, const char* format, ...)
{
    if (!engine || engine->state->failed()) {
        return *this;
    }
    va_list args;
    va_start(args, format);
    info.primary_label = engine->format_message(format, args);
    info.primary_span = span;
    va_end(args);
    return *this;
}

DiagBuilder& DiagBuilder::secondary(const char* format, ...)
{
    if (!engine || engine->state->failed()) {
        return *this;
    }
    va_list args;
    va_start(args, format);
    info.secondary_label = engine->format_message(format, args);
    va_end(args);
    return *this;
}

DiagBuilder& DiagBuilder::secondary_span(SourceSpan span, const char* format, ...)
{
    if (!engine || engine->state->failed()) {
        return *this;
    }
    va_list args;
    va_start(args, format);
    info.secondary_label = engine->format_message(format, args);
    info.secondary_span = span;
    va_end(args);
    return *this;
}

DiagBuilder& DiagBuilder::note(const char* format, ...)
{
    if (!engine || engine->state->failed()) {
        return *this;
    }
    va_list args;
    va_start(args, format);
    StrView note = engine->format_message(format, args);
    if (!note.is_null() && !engine->note_scratch.push(note)) {
        engine->state->fail(CompileStatus::OutOfMemory);
    }
    va_end(args);
    return *this;
}

void DiagBuilder::emit()
{
    if (!engine || engine->suppressed(info.severity)) {
        return;
    }
    if (!engine->note_scratch.is_empty()) {
        info.notes = engine->arena.dupe_slice(engine->note_scratch.as_slice());
        engine->note_scratch.clear();
        if (info.notes.is_null()) {
            engine->state->fail(CompileStatus::OutOfMemory);
            return;
        }
    }
    if (!engine->diags.push(info)) {
        engine->state->fail(CompileStatus::OutOfMemory);
        return;
    }
    if (info.severity == DiagSeverity::Warning) {
        ++engine->warning_count;
    } else if (++engine->error_count >= engine->error_limit) {
        engine->state->fail(CompileStatus::TooManyErrors);
    }
}

bool DiagEngine::has_error() const
{
    return error_count != 0 || state->failed();
}

bool DiagEngine::suppressed(DiagSeverity severity) const
{
    return state->failed() || (severity == DiagSeverity::Warning && warning_count >= warning_limit);
}

StrView DiagEngine::format_message(const char* format, va_list args)
{
    StrView message = arena.vfmt(format, args);
    if (message.is_null()) {
        state->fail(CompileStatus::OutOfMemory);
    }
    return message;
}

DiagEngine DiagEngine::create(CompileState& state, const ItoConfig& config)
{
    const Allocator alloc = {.raw = config.allocator};
    return {
        .state = &state,
        .error_limit = config.max_errors == 0 ? 1 : config.max_errors,
        .warning_limit = config.max_warnings,
        .alloc = alloc,
        .arena = Arena::create(alloc),
        .diags = {.alloc = alloc},
        .note_scratch = {.alloc = alloc},
    };
}

void DiagEngine::destroy()
{
    diags.destroy();
    note_scratch.destroy();
    arena.destroy();
}

DiagBuilder DiagEngine::warning(const char* format, ...)
{
    if (suppressed(DiagSeverity::Warning)) {
        return {};
    }
    va_list args;
    va_start(args, format);
    StrView msg = format_message(format, args);
    va_end(args);

    return {
        .engine = this,
        .info = {.severity = DiagSeverity::Warning, .msg = msg},
    };
}

DiagBuilder DiagEngine::error(const char* format, ...)
{
    if (suppressed(DiagSeverity::Error)) {
        return {};
    }
    va_list args;
    va_start(args, format);
    StrView msg = format_message(format, args);
    va_end(args);

    return {
        .engine = this,
        .info = {.severity = DiagSeverity::Error, .msg = msg},
    };
}

} // namespace ito
