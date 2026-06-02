#pragma once

#include <string>

namespace monosort {

// True if the current process token is elevated (running as administrator).
bool IsElevated();

// Relaunches this executable elevated (UAC "runas") with the given arguments,
// waits for it, and returns its exit code. Returns 1 if the user declined or
// the relaunch failed.
int RelaunchElevated(const std::wstring& arguments);

} // namespace monosort
