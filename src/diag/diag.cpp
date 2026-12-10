#include "diag.hpp"
#include <cstdarg>

namespace ito
{

DiagBuilder& DiagBuilder::primary(const char* format, ...)
{
    va_list args;
    va_start(args, format);
    info.primary_label = engine->arena.vfmt(format, args);
    va_end(args);
    return *this;
}

DiagBuilder& DiagBuilder::primary_span(SourceSpan span, const char* format, ...)
{
    va_list args;
    va_start(args, format);
    info.primary_label = engine->arena.vfmt(format, args);
    info.primary_span = span;
    va_end(args);
    return *this;
}

DiagBuilder& DiagBuilder::secondary(const char* format, ...)
{
    va_list args;
    va_start(args, format);
    info.secondary_label = engine->arena.vfmt(format, args);
    va_end(args);
    return *this;
}

DiagBuilder& DiagBuilder::secondary_span(SourceSpan span, const char* format, ...)
{
    va_list args;
    va_start(args, format);
    info.secondary_label = engine->arena.vfmt(format, args);
    info.secondary_span = span;
    va_end(args);
    return *this;
}

DiagBuilder& DiagBuilder::note(const char* format, ...)
{
    va_list args;
    va_start(args, format);
    StrView note = engine->arena.vfmt(format, args);
    (void)engine->note_scratch.push(note); // if it fails, whatever
    va_end(args);
    return *this;
}

void DiagBuilder::emit()
{
    info.notes = engine->arena.dupe_slice(engine->note_scratch.as_slice());

    if (info.notes.is_null()) {
        return;
    }

    for (usize i = 0; i < engine->note_scratch.size; i++) {
        info.notes[i] = engine->arena.dupe_str(engine->note_scratch[i]);
    }

    engine->note_scratch.clear();

    engine->diags.push(info);
}

DiagEngine DiagEngine::create(Allocator alloc)
{
    return {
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
    va_list args;
    va_start(args, format);
    StrView msg = arena.vfmt(format, args);
    va_end(args);

    return {
        .engine = this,
        .info = {.severity = DiagSeverity::Warning, .msg = msg},
    };
}

DiagBuilder DiagEngine::error(const char* format, ...)
{
    va_list args;
    va_start(args, format);
    StrView msg = arena.vfmt(format, args);
    va_end(args);

    return {
        .engine = this,
        .info = {.severity = DiagSeverity::Error, .msg = msg},
    };
}

} // namespace ito
