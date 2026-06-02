#include "sort/IconSorter.h"

#include <windows.h>
#include <shlwapi.h>     // StrCmpLogicalW, StrCmpIW

#include <algorithm>
#include <vector>

#include "com/HrCheck.h"
#include "shell/DesktopEnumerator.h"

namespace monosort {

namespace {

// Representative point for monitor hit-testing: the cell center.
POINT CellCenter(const DesktopItem& item, POINT spacing) {
    return POINT{ item.pos.x + spacing.x / 2, item.pos.y + spacing.y / 2 };
}

// Natural, case-insensitive name order (the universal tie-breaker).
bool ByName(const DesktopItem* a, const DesktopItem* b) {
    return StrCmpLogicalW(a->displayName.c_str(), b->displayName.c_str()) < 0;
}

// Orders two items by the chosen key, falling back to name on ties.
bool Less(const DesktopItem* a, const DesktopItem* b, SortKey key) {
    switch (key) {
        case SortKey::Name:
            return ByName(a, b);
        case SortKey::Size:
            // Largest first.
            if (a->sizeBytes != b->sizeBytes) return a->sizeBytes > b->sizeBytes;
            return ByName(a, b);
        case SortKey::Date:
            // Newest first.
            if (a->modifiedTime != b->modifiedTime) return a->modifiedTime > b->modifiedTime;
            return ByName(a, b);
        case SortKey::Type:
        default: {
            int t = StrCmpIW(a->typeText.c_str(), b->typeText.c_str());
            if (t != 0) return t < 0;
            return ByName(a, b);
        }
    }
}

} // namespace

int SortMonitor(IFolderView2* folderView, const MonitorInfo& monitor, SortKey key) {
    std::vector<DesktopItem> items = EnumerateDesktopItems(folderView);
    const POINT spacing = GetIconSpacing(folderView);

    // Keep only icons whose cell center lands on the target monitor.
    std::vector<const DesktopItem*> kept;
    kept.reserve(items.size());
    for (const auto& item : items) {
        POINT center = CellCenter(item, spacing);
        if (PtInRect(&monitor.rcMonitor, center)) {
            kept.push_back(&item);
        }
    }

    if (kept.empty()) {
        return 0;
    }

    std::sort(kept.begin(), kept.end(),
              [key](const DesktopItem* a, const DesktopItem* b) { return Less(a, b, key); });

    // Clear flags that would override manual coordinates. We intentionally do
    // not restore them: re-enabling auto-arrange would immediately undo the sort.
    folderView->SetCurrentFolderFlags(FWF_AUTOARRANGE | FWF_SNAPTOGRID, 0);

    // Lay out top-to-bottom, then wrap to the next column (desktop default flow),
    // anchored at the monitor's work area so the taskbar is avoided.
    const LONG workHeight = monitor.rcWork.bottom - monitor.rcWork.top;
    const int maxRows = std::max<int>(1, static_cast<int>(workHeight / spacing.y));

    std::vector<PCITEMID_CHILD> apidl;
    std::vector<POINT> apt;
    apidl.reserve(kept.size());
    apt.reserve(kept.size());

    for (size_t k = 0; k < kept.size(); ++k) {
        const int col = static_cast<int>(k) / maxRows;
        const int row = static_cast<int>(k) % maxRows;
        POINT p{
            monitor.rcWork.left + col * spacing.x,
            monitor.rcWork.top + row * spacing.y,
        };
        apidl.push_back(kept[k]->pidl.get());
        apt.push_back(p);
    }

    HR(folderView->SelectAndPositionItems(
        static_cast<UINT>(apidl.size()), apidl.data(), apt.data(), SVSI_POSITIONITEM));

    return static_cast<int>(apidl.size());
}

} // namespace monosort
