#include "common/defer.hpp"
#include "common/io.hpp"
#include "compiler/lexer.hpp"
#include "support/mock_allocator.hpp"

#include <doctest/doctest.h>
#include <string.h>

using namespace ito;

namespace
{

struct MemoryFile {
    StrView contents;
    usize cursor = 0;
    ItoIOError result = ITO_IO_OK;
    usize closes = 0;
};

ItoIOError open_read(void* userdata, const char* path, void** file)
{
    if (strcmp(path, "game.ito") != 0) {
        return ITO_IO_NOT_FOUND;
    }
    *file = userdata;
    return ITO_IO_OK;
}

ItoIOError read_bytes(void*, void* handle, void* buffer, usize capacity, usize* count)
{
    MemoryFile* file = static_cast<MemoryFile*>(handle);
    if (file->cursor == file->contents.len) {
        *count = 0;
        return file->result;
    }
    CHECK(capacity > 0);
    static_cast<char*>(buffer)[0] = file->contents[file->cursor++];
    *count = 1;
    return ITO_IO_OK;
}

void close_file(void* userdata, void* handle)
{
    CHECK(userdata == handle);
    static_cast<MemoryFile*>(handle)->closes++;
}

} // namespace

TEST_CASE("host file reads")
{
    MemoryFile file = {.contents = StrView::from_literal("proc main() { return }")};
    test::MockAllocator mock = {};
    ItoConfig config = ito_config_default();
    config.allocator = mock.allocator().raw;
    config.io = {open_read, read_bytes, close_file, &file};

    const IO io = {.raw = config.io};
    DynArray<char> source = {.alloc = {.raw = config.allocator}};
    defer { source.destroy(); };

    SUBCASE("short reads produce a complete source buffer")
    {
        REQUIRE(io.read_file("game.ito", file.contents.len, source) == ITO_IO_OK);
        CHECK(StrView::from_slice(source.as_slice()) == file.contents);
        CompileState state = {};
        DiagEngine diag = DiagEngine::create(state, config);
        defer { diag.destroy(); };
        Lexer lexer = Lexer::create({.src = {source.items, source.size}}, diag);
        defer { lexer.destroy(); };
        CHECK(lexer.next().kind == TokenKind::KwProc);
    }

    SUBCASE("empty file")
    {
        file.contents = {};
        CHECK(io.read_file("game.ito", 0, source) == ITO_IO_OK);
        CHECK(source.is_empty());
    }

    SUBCASE("oversized input stops at the first excess byte")
    {
        REQUIRE(source.push('x'));
        CHECK(io.read_file("game.ito", 3, source) == ITO_IO_TOO_LARGE);
        CHECK(file.cursor == 4);
        REQUIRE(source.size == 1);
        CHECK(source[0] == 'x');
        CHECK(mock.live_bytes == source.capacity);
    }

    SUBCASE("zero limit rejects nonempty input")
    {
        CHECK(io.read_file("game.ito", 0, source) == ITO_IO_TOO_LARGE);
        CHECK(file.cursor == 1);
        CHECK(mock.alloc_count == 0);
    }

    SUBCASE("open failed")
    {
        CHECK(io.read_file("missing.ito", config.max_source_file_bytes, source) ==
              ITO_IO_NOT_FOUND);
        CHECK(file.closes == 0);
        return;
    }

    SUBCASE("read failed after delivering bytes")
    {
        file.result = ITO_IO_READ_FAILED;
        CHECK(io.read_file("game.ito", config.max_source_file_bytes, source) == ITO_IO_READ_FAILED);
        CHECK(source.is_empty());
    }

    SUBCASE("allocation failed")
    {
        mock.fail_after = 1;
        CHECK(io.read_file("game.ito", config.max_source_file_bytes, source) ==
              ITO_IO_OUT_OF_MEMORY);
        CHECK(source.is_empty());
    }

    CHECK(file.closes == 1);
}
