#include <windows.h>

#include <cstdio>
#include <exception>

#include "cli/CommandLineParser.h"
#include "com/ComInit.h"
#include "layout/LayoutStore.h"
#include "monitor/MonitorManager.h"
#include "registry/Elevation.h"
#include "registry/MenuInstaller.h"
#include "shell/DesktopView.h"
#include "sort/IconSorter.h"

namespace {

using namespace monosort;

void PrintMonitors(const MonitorManager& mm) {
    std::wprintf(L"Detected %zu monitor(s):\n", mm.All().size());
    for (const auto& m : mm.All()) {
        std::wprintf(
            L"  [%d] %-12s %s  bounds=(%ld,%ld)-(%ld,%ld)  work=(%ld,%ld)-(%ld,%ld)\n",
            m.index,
            m.deviceName.c_str(),
            m.primary ? L"(primary)" : L"         ",
            m.rcMonitor.left, m.rcMonitor.top, m.rcMonitor.right, m.rcMonitor.bottom,
            m.rcWork.left, m.rcWork.top, m.rcWork.right, m.rcWork.bottom);
    }
}

// Resolves the monitor to sort: explicit --monitor index, or the one under the
// cursor (matching the context-menu invocation point).
const MonitorInfo* ResolveTargetMonitor(const MonitorManager& mm, const Options& opt) {
    if (opt.hasMonitor) {
        return mm.ByIndex(opt.monitor);
    }
    POINT cursor{};
    GetCursorPos(&cursor);
    return mm.ByPoint(cursor);
}

const wchar_t* SortKeyName(SortKey key) {
    switch (key) {
        case SortKey::Name: return L"name";
        case SortKey::Size: return L"size";
        case SortKey::Date: return L"date modified";
        case SortKey::Type:
        default:            return L"type";
    }
}

int RunSort(const Options& opt) {
    ComInit com;
    MonitorManager mm;
    mm.Refresh();

    const MonitorInfo* target = ResolveTargetMonitor(mm, opt);
    if (!target) {
        std::fwprintf(stderr, L"Error: monitor %d not found (%zu detected).\n",
                      opt.monitor, mm.All().size());
        return 1;
    }

    DesktopView view;
    view.Acquire();

    int moved = SortMonitor(view.FolderView(), *target, opt.sortKey);
    std::wprintf(L"Sorted %d icon(s) on monitor %d by %s.\n",
                 moved, target->index, SortKeyName(opt.sortKey));
    return 0;
}

int RunSaveLayout(const Options& opt) {
    ComInit com;
    DesktopView view;
    view.Acquire();

    std::wstring path = ResolveLayoutPath(opt.layoutFile);
    SaveLayout(view.FolderView(), path);
    std::wprintf(L"Saved layout to %s\n", path.c_str());
    return 0;
}

int RunRestoreLayout(const Options& opt) {
    ComInit com;
    DesktopView view;
    view.Acquire();

    std::wstring path = ResolveLayoutPath(opt.layoutFile);
    RestoreResult r = RestoreLayout(view.FolderView(), path);
    std::wprintf(L"Restored %d icon(s) from %s (%d saved entr%s no longer present).\n",
                 r.matched, path.c_str(), r.missing, r.missing == 1 ? L"y" : L"ies");
    return 0;
}

int RunInstallOrUninstall(Verb verb) {
    const bool install = (verb == Verb::Install);
    if (!IsElevated()) {
        return RelaunchElevated(install ? L"--install" : L"--uninstall");
    }

    if (install) {
        InstallContextMenu();
        std::wprintf(L"Installed 'Desktop Layout Tools' context menu.\n");
    } else {
        UninstallContextMenu();
        std::wprintf(L"Removed 'Desktop Layout Tools' context menu.\n");
    }
    return 0;
}

} // namespace

int wmain(int argc, wchar_t** argv) {
    using namespace monosort;

    Options opt = ParseCommandLine(argc, argv);

    if (opt.parseError) {
        std::fwprintf(stderr, L"Error: %s\n\n%s", opt.errorMessage.c_str(), UsageText());
        return 2;
    }
    if (opt.verb == Verb::Help) {
        std::wprintf(L"%s", UsageText());
        return 0;
    }

    try {
        switch (opt.verb) {
            case Verb::Sort:          return RunSort(opt);
            case Verb::SaveLayout:    return RunSaveLayout(opt);
            case Verb::RestoreLayout: return RunRestoreLayout(opt);
            case Verb::ListMonitors: {
                MonitorManager mm;
                mm.Refresh();
                PrintMonitors(mm);
                return 0;
            }
            case Verb::Install:
            case Verb::Uninstall:     return RunInstallOrUninstall(opt.verb);
            default:                  return 0;
        }
    } catch (const std::exception& ex) {
        std::fprintf(stderr, "Error: %s\n", ex.what());
        return 1;
    }
}
