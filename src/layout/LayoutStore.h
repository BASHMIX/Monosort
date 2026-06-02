#pragma once

#include <shobjidl.h>

#include <string>

namespace monosort {

struct RestoreResult {
    int matched = 0; // icons repositioned
    int missing = 0; // entries in the file no longer present on the desktop
};

// Resolves the layout file path: returns `override` if non-empty, otherwise the
// default (%APPDATA%\Monosort\layout.json). Creates the parent directory for the
// default location. Throws on failure to resolve the known folder.
std::wstring ResolveLayoutPath(const std::wstring& override);

// Writes every desktop icon's position to a JSON file.
void SaveLayout(IFolderView2* folderView, const std::wstring& path);

// Restores positions from a JSON file, matching by parsing name.
RestoreResult RestoreLayout(IFolderView2* folderView, const std::wstring& path);

} // namespace monosort
