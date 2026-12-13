#include "common/io.hpp"

#include "common/defer.hpp"

#include <errno.h>
#include <stdio.h>

namespace ito
{

namespace
{

ItoIOError open_read(void*, const char* path, void** file)
{
    *file = fopen(path, "rb");
    if (*file) {
        return ITO_IO_OK;
    }
    switch (errno) {
    case ENOENT:
        return ITO_IO_NOT_FOUND;
    case EACCES:
        return ITO_IO_PERMISSION_DENIED;
    case ENOMEM:
        return ITO_IO_OUT_OF_MEMORY;
    default:
        return ITO_IO_OPEN_FAILED;
    }
}

ItoIOError read_bytes(void*, void* file, void* buffer, usize capacity, usize* bytes_read)
{
    FILE* input = static_cast<FILE*>(file);
    *bytes_read = fread(buffer, 1, capacity, input);
    return ferror(input) ? ITO_IO_READ_FAILED : ITO_IO_OK;
}

void close_file(void*, void* file)
{
    fclose(static_cast<FILE*>(file));
}

} // namespace

IO libc_io()
{
    return IO{.raw = ItoIO{
                  .open_read_pfn = open_read,
                  .read_pfn = read_bytes,
                  .close_pfn = close_file,
                  .userdata = nullptr,
              }};
}

ItoIOError IO::read_file(const char* path, usize limit, DynArray<char>& out) const
{
    if (!raw.open_read_pfn || !raw.read_pfn || !raw.close_pfn) {
        return ITO_IO_INVALID_CALLBACK;
    }

    void* file = nullptr;
    ItoIOError error = raw.open_read_pfn(raw.userdata, path, &file);
    if (error != ITO_IO_OK) {
        return error;
    }
    if (!file) {
        return ITO_IO_INVALID_CALLBACK;
    }
    defer { raw.close_pfn(raw.userdata, file); };

    DynArray<char> bytes = {.alloc = out.alloc};
    char buffer[8192];
    for (;;) {
        const usize remaining = limit - bytes.size;
        const usize capacity = remaining < sizeof(buffer) ? remaining + 1 : sizeof(buffer);
        usize count = 0;
        error = raw.read_pfn(raw.userdata, file, buffer, capacity, &count);
        if (error != ITO_IO_OK) {
            break;
        }
        if (count > capacity) {
            error = ITO_IO_INVALID_CALLBACK;
            break;
        }
        if (count > remaining) {
            error = ITO_IO_TOO_LARGE;
            break;
        }
        if (count == 0) {
            out.destroy();
            out = bytes;
            return ITO_IO_OK;
        }
        if (!bytes.append({buffer, count})) {
            error = ITO_IO_OUT_OF_MEMORY;
            break;
        }
    }
    bytes.destroy();
    return error;
}

const char* io_error_message(ItoIOError error)
{
    switch (error) {
    case ITO_IO_OK:
        return "Success";
    case ITO_IO_NOT_FOUND:
        return "File not found";
    case ITO_IO_PERMISSION_DENIED:
        return "Permission denied";
    case ITO_IO_OPEN_FAILED:
        return "Cannot open file";
    case ITO_IO_READ_FAILED:
        return "Cannot read file";
    case ITO_IO_OUT_OF_MEMORY:
        return "Out of memory";
    case ITO_IO_TOO_LARGE:
        return "Source file exceeds byte limit";
    case ITO_IO_INVALID_CALLBACK:
        return "Invalid I/O callback";
    }
    return "Unknown I/O error";
}

} // namespace ito
