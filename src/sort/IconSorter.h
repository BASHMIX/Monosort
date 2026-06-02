#pragma once

#include <shobjidl.h>

#include "monitor/MonitorManager.h"
#include "sort/SortKey.h"

namespace monosort {

// Sorts the icons that belong to one monitor by the given key, repositioning
// them within that monitor's grid. Icons on other monitors are untouched.
// Returns the number of icons repositioned.
int SortMonitor(IFolderView2* folderView, const MonitorInfo& monitor, SortKey key);

} // namespace monosort
