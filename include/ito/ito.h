#ifndef ITO_ITO_H
#define ITO_ITO_H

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

ITO_API const char *ito_version(void);

#ifdef __cplusplus
}
#endif

#endif // ITO_ITO_H
