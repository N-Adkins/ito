#ifndef ITO_COMMON_UTF8_HPP
#define ITO_COMMON_UTF8_HPP

#include "common/strview.hpp"

namespace ito
{

bool advance_source_scalar(StrView src, usize& pos);

} // namespace ito

#endif
