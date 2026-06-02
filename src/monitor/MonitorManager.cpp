#include "monitor/MonitorManager.h"

#include <stdexcept>

namespace monosort {

namespace {

BOOL CALLBACK EnumProc(HMONITOR hMon, HDC, LPRECT, LPARAM data) {
    auto* monitors = reinterpret_cast<std::vector<MonitorInfo>*>(data);

    MONITORINFOEXW mi{};
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(hMon, &mi)) {
        return TRUE; // skip this monitor, keep enumerating
    }

    MonitorInfo info;
    info.handle = hMon;
    info.rcMonitor = mi.rcMonitor;
    info.rcWork = mi.rcWork;
    info.primary = (mi.dwFlags & MONITORINFOF_PRIMARY) != 0;
    info.deviceName = mi.szDevice;
    info.index = static_cast<int>(monitors->size()) + 1;
    monitors->push_back(info);
    return TRUE;
}

} // namespace

void MonitorManager::Refresh() {
    monitors_.clear();
    EnumDisplayMonitors(nullptr, nullptr, &EnumProc,
                        reinterpret_cast<LPARAM>(&monitors_));
    if (monitors_.empty()) {
        throw std::runtime_error("No display monitors were detected.");
    }
}

const MonitorInfo* MonitorManager::ByIndex(int oneBased) const {
    if (oneBased < 1 || oneBased > static_cast<int>(monitors_.size())) {
        return nullptr;
    }
    return &monitors_[static_cast<size_t>(oneBased - 1)];
}

const MonitorInfo* MonitorManager::ByPoint(POINT pt) const {
    if (monitors_.empty()) return nullptr;

    HMONITOR target = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    for (const auto& m : monitors_) {
        if (m.handle == target) return &m;
    }
    return &monitors_.front();
}

} // namespace monosort
