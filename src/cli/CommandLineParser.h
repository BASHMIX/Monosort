#pragma once

#include "cli/Options.h"

namespace monosort {

// Parses argv into an Options struct. On malformed input, sets parseError and
// errorMessage rather than throwing.
Options ParseCommandLine(int argc, wchar_t** argv);

// Usage text printed for --help and on parse errors.
const wchar_t* UsageText();

} // namespace monosort
