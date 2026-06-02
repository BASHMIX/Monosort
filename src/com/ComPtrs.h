#pragma once

#include <windows.h>
#include <shtypes.h>
#include <objbase.h>
#include <wrl/client.h>

#include <memory>

namespace monosort {

// COM interface pointers.
using Microsoft::WRL::ComPtr;

// Frees CoTaskMem-allocated blocks (PIDLs, OLE strings).
struct CoTaskMemDeleter {
    void operator()(void* p) const noexcept {
        if (p) CoTaskMemFree(p);
    }
};

// Owns a CoTaskMem-allocated item ID list. (STRICT_TYPED_ITEMIDS is not enabled,
// so every PIDL flavor is just ITEMIDLIST*; we keep one owning type.)
using UniquePidl = std::unique_ptr<ITEMIDLIST, CoTaskMemDeleter>;

// Owns a CoTaskMem-allocated wide string (e.g. from IShellItem2::GetDisplayName).
using UniqueCoStr = std::unique_ptr<wchar_t, CoTaskMemDeleter>;

} // namespace monosort
