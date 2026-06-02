#pragma once

#include <string>

#include "sort/SortKey.h"

namespace monosort {

enum class Verb {
    None,
    Help,
    Sort,
    SaveLayout,
    RestoreLayout,
    ListMonitors,
    Install,
    Uninstall,
};

struct Options {
    Verb verb = Verb::None;

    // Field to sort by (only meaningful when verb == Sort).
    SortKey sortKey = SortKey::Type;

    // Sort target: when hasMonitor is false, the monitor under the cursor is used.
    bool hasMonitor = false;
    int monitor = 0; // 1-based index into MonitorManager order.

    // Optional override for the save/restore layout file. Empty => default path.
    std::wstring layoutFile;

    // Parse diagnostics.
    bool parseError = false;
    std::wstring errorMessage;
};

} // namespace monosort
