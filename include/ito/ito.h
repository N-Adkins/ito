#ifndef ITO_ITO_H
#define ITO_ITO_H

#include <stddef.h>
#include <stdint.h>

#if defined(ITO_SHARED)
    #if defined(_WIN32)
        #if defined(ITO_BUILDING)
            #define ITO_API __declspec(dllexport)
        #else
            #define ITO_API __declspec(dllimport)
        #endif
    #elif defined(__GNUC__) || defined(__clang__)
        #define ITO_API __attribute__((visibility("default")))
    #else
        #define ITO_API
    #endif
#else
    #define ITO_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

ITO_API const char* ito_version(void);

typedef void* (*ItoReallocPFN)(void* userdata, void* ptr, size_t old_size, size_t new_size);

typedef struct {
    ItoReallocPFN realloc_pfn;
    void* userdata;
} ItoAllocator;

typedef enum ItoIOError {
    ITO_IO_OK,
    ITO_IO_NOT_FOUND,
    ITO_IO_PERMISSION_DENIED,
    ITO_IO_OPEN_FAILED,
    ITO_IO_READ_FAILED,
    ITO_IO_OUT_OF_MEMORY,
    ITO_IO_TOO_LARGE,
    ITO_IO_INVALID_CALLBACK
} ItoIOError;

typedef ItoIOError (*ItoOpenReadPFN)(void* userdata, const char* path, void** file);
typedef ItoIOError (*ItoReadPFN)(void* userdata, void* file, void* buffer, size_t capacity,
                                 size_t* bytes_read);
typedef void (*ItoClosePFN)(void* userdata, void* file);

typedef struct {
    ItoOpenReadPFN open_read_pfn;
    ItoReadPFN read_pfn;
    ItoClosePFN close_pfn;
    void* userdata;
} ItoIO;

typedef struct {
    ItoAllocator allocator;
    ItoIO io;
    uint32_t max_source_file_bytes; // default 64MB
    uint32_t max_errors;
    uint32_t max_warnings;
} ItoConfig;

// Uses libc implementation for allocator and io
ITO_API ItoConfig ito_config_default(void);

#ifdef __cplusplus
}
#endif

#endif // ITO_ITO_H
