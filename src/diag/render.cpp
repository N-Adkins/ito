#include "diag/render.hpp"
#include "common/utf8.hpp"

namespace ito
{
namespace
{

struct Label {
    const SourceFile* file = nullptr;
    StrView line = {};
    StrView message = {};
    usize number = 1;
    usize column = 0;
    usize width = 1;
    bool primary = false;
};

usize columns(StrView text, FILE* out = nullptr)
{
    usize width = 0;
    for (usize pos = 0; pos < text.len;) {
        const usize start = pos;
        const auto byte = static_cast<u8>(text.raw[start]);
        const bool valid = advance_source_scalar(text, pos);
        width += byte == '\t' ? 4 : 1;
        if (!out) {
            continue;
        }
        if (byte == '\t') {
            fputs("    ", out);
        } else if (!valid) {
            fputs("�", out);
        } else if (byte < 32 || byte == 127) {
            fputc('?', out);
        } else {
            fwrite(text.raw + start, 1, pos - start, out);
        }
    }
    return width;
}

Label resolve(const SourceMap& sources, SourceSpan span, StrView message, bool primary)
{
    Label label = {.message = message, .primary = primary};
    if (!span.is_valid()) {
        return label;
    }
    label.file = sources.find_file(span.start);
    if (!label.file) {
        return label;
    }
    const StrView src = label.file->src;
    const usize start = span.start - label.file->offset;
    const usize end = span.end - label.file->offset;
    usize first = 0;
    for (usize i = 0; i < start; ++i) {
        if (src.raw[i] == '\n' || src.raw[i] == '\r') {
            if (src.raw[i] == '\r' && i + 1 < start && src.raw[i + 1] == '\n') {
                ++i;
            }
            ++label.number;
            first = i + 1;
        }
    }
    usize last = start;
    while (last < src.len && src.raw[last] != '\n' && src.raw[last] != '\r') {
        ++last;
    }
    label.line = src.subview(first, last - first);
    label.column = columns(src.subview(first, start - first));
    const usize width = columns(src.subview(start, (end < last ? end : last) - start));
    label.width = width == 0 ? 1 : width;
    return label;
}

void repeat(FILE* out, const char* text, usize n)
{
    for (usize i = 0; i < n; ++i) {
        fputs(text, out);
    }
}

} // namespace

bool render_diagnostic(FILE* out, const DiagInfo& info, const SourceMap& sources, bool color)
{
    const bool error = info.severity == DiagSeverity::Error;
    const char* reset = color ? "\033[0m" : "";
    const char* blue = color ? "\033[1;34m" : "";
    const char* accent = color ? (error ? "\033[1;31m" : "\033[1;33m") : "";
    fprintf(out, "%s%s%s: " ITO_SV_FMT "\n", accent, error ? "error" : "warning", reset,
            ITO_SV_ARG(info.msg));

    Label labels[] = {resolve(sources, info.primary_span, info.primary_label, true),
                      resolve(sources, info.secondary_span, info.secondary_label, false)};
    const Label head = labels[0];
    if (labels[0].file == labels[1].file &&
        (labels[1].number < head.number ||
         (labels[1].number == head.number && labels[1].column < head.column))) {
        labels[0] = labels[1];
        labels[1] = head;
    }
    int gutter = 1;
    for (const Label& label : labels) {
        int digits = 1;
        for (usize n = label.number; n >= 10; n /= 10) {
            ++digits;
        }
        if (digits > gutter) {
            gutter = digits;
        }
    }

    auto branch = [&](const char* mark) {
        fprintf(out, "%*s %s%s%s", gutter, "", blue, mark, reset);
    };
    auto underline = [&](const Label& label, bool message) {
        fputs(label.primary ? accent : blue, out);
        repeat(out, label.primary ? "━" : "─", label.width);
        if (message && !label.message.is_empty()) {
            fprintf(out, " " ITO_SV_FMT, ITO_SV_ARG(label.message));
        }
        fputs(reset, out);
    };

    const Label* previous = nullptr;
    for (const Label& label : labels) {
        if (!label.file) {
            if (!label.message.is_empty()) {
                branch("│");
                fprintf(out, " " ITO_SV_FMT "\n", ITO_SV_ARG(label.message));
            }
            continue;
        }
        const bool new_file = !previous || previous->file != label.file;
        if (new_file) {
            branch(previous ? "├─" : "╭─");
            const Label& location = head.file == label.file ? head : label;
            fprintf(out, " " ITO_SV_FMT ":%zu:%zu\n", ITO_SV_ARG(label.file->path), location.number,
                    location.column + 1);
            branch("│");
            fputc('\n', out);
        } else if (label.number != previous->number && label.number != previous->number + 1) {
            branch("⋮");
            fputc('\n', out);
        }
        if (new_file || label.number != previous->number) {
            fprintf(out, "%s%*zu │%s ", blue, gutter, label.number, reset);
            columns(label.line, out);
            fputc('\n', out);
        }
        branch("│");
        repeat(out, " ", label.column + 1);
        const Label& right = labels[1];
        if (&label == &labels[0] && label.file == right.file && label.number == right.number &&
            label.column + label.width < right.column) {
            underline(label, false);
            repeat(out, " ", right.column - label.column - label.width);
            underline(right, true);
            fputc('\n', out);
            if (!label.message.is_empty()) {
                branch("│");
                repeat(out, " ", label.column + 1);
                fprintf(out, "%s╰─ " ITO_SV_FMT "%s\n", label.primary ? accent : blue,
                        ITO_SV_ARG(label.message), reset);
            }
            break;
        }
        underline(label, true);
        fputc('\n', out);
        previous = &label;
    }
    for (usize i = 0; i < info.notes.len; ++i) {
        branch(i + 1 == info.notes.len ? "╰─" : "├─");
        fprintf(out, " note: " ITO_SV_FMT "\n", ITO_SV_ARG(info.notes[i]));
    }
    return ferror(out) == 0;
}

bool render_diagnostics(FILE* out, const DiagEngine& engine, const SourceMap& sources, bool color)
{
    bool first = true;
    for (const DiagInfo& info : engine.diags) {
        if (!first) {
            fputc('\n', out);
        }
        if (!render_diagnostic(out, info, sources, color)) {
            return false;
        }
        first = false;
    }
    switch (engine.state->status) {
    case CompileStatus::TooManyErrors:
        fprintf(out, "error: too many errors, stopping compilation (%u)\n", engine.error_count);
        break;
    case CompileStatus::OutOfMemory:
        fputs("error: out of memory, stopping compilation\n", out);
        break;
    case CompileStatus::Ok:
        break;
    }
    return ferror(out) == 0;
}

} // namespace ito
