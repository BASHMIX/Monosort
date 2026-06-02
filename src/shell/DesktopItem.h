#pragma once

#include <windows.h>

#include <string>

#include "com/ComPtrs.h"

namespace monosort {

// One desktop icon: its child PIDL (owned), identity strings, and grid position.
// Move-only because it owns a PIDL.
struct DesktopItem {
    UniquePidl pidl;             // child PIDL relative to the desktop folder
    std::wstring parsingName;    // SIGDN_DESKTOPABSOLUTEPARSING (stable identity)
    std::wstring displayName;    // SIGDN_NORMALDISPLAY (user-visible name)
    std::wstring typeText;       // Explorer "Type" column text
    std::wstring extension;      // lower-cased extension incl. dot, or empty
    unsigned long long sizeBytes = 0;     // file size; 0 for folders / virtual items
    unsigned long long modifiedTime = 0;  // last-write FILETIME as 100ns ticks
    POINT pos{};                 // top-left, desktop ListView coordinates

    DesktopItem() = default;
    DesktopItem(DesktopItem&&) = default;
    DesktopItem& operator=(DesktopItem&&) = default;
    DesktopItem(const DesktopItem&) = delete;
    DesktopItem& operator=(const DesktopItem&) = delete;
};

} // namespace monosort
