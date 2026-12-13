#ifndef ITO_COMPILER_STATE_HPP
#define ITO_COMPILER_STATE_HPP

#include "common/types.hpp"

namespace ito
{

enum class CompileStatus : u8 {
    Ok,
    OutOfMemory,
    TooManyErrors,
};

// Exists to track exceptional errors like OOM and stuff
struct CompileState {
    CompileStatus status = CompileStatus::Ok;

    bool failed() const;
    void fail(CompileStatus reason);
};

} // namespace ito

#endif
