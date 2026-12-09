#ifndef ITO_COMMON_COMPILER_HPP
#define ITO_COMMON_COMPILER_HPP

#if defined(__clang__) || defined(__GNUC__)
    #define ITO_PRINTF_ATTRIB(fmt_idx, arg_idx) __attribute__((format(printf, fmt_idx, arg_idx)))
#else
    #define ITO_PRINTF_ATTRIB(fmt_idx, arg_idx)
#endif

#endif
