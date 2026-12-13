#ifndef ITO_DIAG_RENDER_HPP
#define ITO_DIAG_RENDER_HPP

#include "diag/diag.hpp"

#include <stdio.h>

namespace ito
{

bool render_diagnostic(FILE* out, const DiagInfo& info, const SourceMap& sources,
                       bool color = false);
bool render_diagnostics(FILE* out, const DiagEngine& engine, const SourceMap& sources,
                        bool color = false);

} // namespace ito

#endif
