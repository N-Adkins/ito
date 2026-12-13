#include "state.hpp"

namespace ito
{

bool CompileState::failed() const
{
    return status != CompileStatus::Ok;
}

void CompileState::fail(CompileStatus reason)
{
    if (!failed()) {
        status = reason;
    }
}

} // namespace ito
