#pragma once

#include <windows.h>

#include <string>
#include <vector>

namespace monosort {

struct MonitorInfo {
    HMONITOR handle = nullptr;
    RECT rcMonitor{}; // full bounds, virtual-screen coordinates
    RECT rcWork{};    // work area (excludes that monitor's taskbar)
    bool primary = false;
    int index = 0;            // 1-based, in enumeration order
    std::wstring deviceName;  // e.g. "\\\\.\\DISPLAY1"
};

// Enumerates monitors via EnumDisplayMonitors and offers index/point lookup.
class MonitorManager {
public:
    // (Re)builds the monitor list. Throws std::runtime_error if none are found.
    void Refresh();

    const std::vector<MonitorInfo>& All() const { return monitors_; }

    // 1-based lookup; returns nullptr if out of range.
    const MonitorInfo* ByIndex(int oneBased) const;

    // Nearest monitor to a point (MONITOR_DEFAULTTONEAREST); nullptr if list empty.
    const MonitorInfo* ByPoint(POINT pt) const;

private:
    std::vector<MonitorInfo> monitors_;
};

} // namespace monosort
