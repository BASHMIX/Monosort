#pragma once

#include <shobjidl.h>

#include <vector>

#include "shell/DesktopItem.h"

namespace monosort {

// Enumerates every desktop icon (SVGIO_ALLVIEW) with its position and identity.
// Items whose position or shell item cannot be obtained are skipped.
std::vector<DesktopItem> EnumerateDesktopItems(IFolderView2* folderView);

// Returns the icon grid spacing, falling back to the default spacing.
POINT GetIconSpacing(IFolderView2* folderView);

} // namespace monosort
