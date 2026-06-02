#pragma once

namespace monosort {

// Creates the "Desktop Layout Tools" classic cascading context menu under
// HKEY_CLASSES_ROOT\DesktopBackground\Shell. Requires elevation.
void InstallContextMenu();

// Removes the context-menu registry keys. Requires elevation.
void UninstallContextMenu();

} // namespace monosort
