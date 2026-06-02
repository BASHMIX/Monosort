#pragma once

#include <windows.h>
#include <objbase.h>

#include "com/HrCheck.h"

namespace monosort {

// RAII wrapper for COM apartment lifetime. The shell automation objects
// (IShellWindows et al.) require a single-threaded apartment.
class ComInit {
public:
    ComInit() { HR(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)); }
    ~ComInit() { CoUninitialize(); }

    ComInit(const ComInit&) = delete;
    ComInit& operator=(const ComInit&) = delete;
};

} // namespace monosort
