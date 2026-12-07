#ifndef ITO_COMMON_ASSERT_HPP
#define ITO_COMMON_ASSERT_HPP

// setup like this so it can be overwritten by users to hook into it if wanted
// this should ONLY be used for internal runtime invariants not relying on user
// input.

#ifndef ITO_ASSERT
    #include <assert.h>
    #define ITO_ASSERT(cond) assert(cond)
#endif

#endif
