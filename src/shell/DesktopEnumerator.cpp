#include "shell/DesktopEnumerator.h"

#include <windows.h>
#include <shlobj.h>      // SHCreateItemWithParent, SHGetIDListFromObject
#include <shlwapi.h>     // PathFindExtensionW
#include <shellapi.h>    // SHGetFileInfoW, SHFILEINFOW

#include <cwctype>

#include "com/HrCheck.h"

namespace monosort {

namespace {

// Reads a SIGDN display name into a std::wstring (empty on failure).
std::wstring DisplayName(IShellItem2* item, SIGDN form) {
    LPWSTR raw = nullptr;
    if (SUCCEEDED(item->GetDisplayName(form, &raw)) && raw) {
        UniqueCoStr owned(raw);
        return std::wstring(owned.get());
    }
    return std::wstring();
}

// Explorer "Type" column text via the item's absolute PIDL. Works for both
// file-system and virtual items. Empty on failure.
std::wstring TypeText(IShellItem2* item) {
    LPITEMIDLIST rawAbs = nullptr;
    if (FAILED(SHGetIDListFromObject(item, &rawAbs)) || !rawAbs) {
        return std::wstring();
    }
    UniquePidl pidlAbs(rawAbs);

    SHFILEINFOW info{};
    if (SHGetFileInfoW(reinterpret_cast<LPCWSTR>(pidlAbs.get()), 0, &info, sizeof(info),
                       SHGFI_PIDL | SHGFI_TYPENAME)) {
        return std::wstring(info.szTypeName);
    }
    return std::wstring();
}

// Fills size (bytes) and last-write time (FILETIME ticks) from the item's
// WIN32_FIND_DATA. Leaves both at 0 for virtual items / folders that have none.
void ReadSizeAndDate(IShellFolder* parent, PCUITEMID_CHILD child,
                     unsigned long long& sizeBytes, unsigned long long& modifiedTime) {
    WIN32_FIND_DATAW fd{};
    if (SUCCEEDED(SHGetDataFromIDListW(parent, child, SHGDFIL_FINDDATA, &fd, sizeof(fd)))) {
        sizeBytes = (static_cast<unsigned long long>(fd.nFileSizeHigh) << 32) |
                    fd.nFileSizeLow;
        modifiedTime = (static_cast<unsigned long long>(fd.ftLastWriteTime.dwHighDateTime) << 32) |
                       fd.ftLastWriteTime.dwLowDateTime;
    }
}

std::wstring LowerExtension(const std::wstring& nameOrPath) {
    if (nameOrPath.empty()) return std::wstring();
    const wchar_t* ext = PathFindExtensionW(nameOrPath.c_str());
    std::wstring result(ext ? ext : L"");
    for (wchar_t& c : result) {
        c = static_cast<wchar_t>(std::towlower(c));
    }
    return result;
}

} // namespace

POINT GetIconSpacing(IFolderView2* folderView) {
    POINT spacing{};
    if (FAILED(folderView->GetSpacing(&spacing)) || spacing.x <= 0 || spacing.y <= 0) {
        if (FAILED(folderView->GetDefaultSpacing(&spacing)) || spacing.x <= 0 || spacing.y <= 0) {
            // Last-resort sane defaults (96-DPI desktop grid).
            spacing.x = 75;
            spacing.y = 75;
        }
    }
    return spacing;
}

std::vector<DesktopItem> EnumerateDesktopItems(IFolderView2* folderView) {
    ComPtr<IShellFolder> desktopFolder;
    HR(folderView->GetFolder(IID_PPV_ARGS(&desktopFolder)));

    int count = 0;
    HR(folderView->ItemCount(SVGIO_ALLVIEW, &count));

    std::vector<DesktopItem> items;
    items.reserve(static_cast<size_t>(count > 0 ? count : 0));

    for (int i = 0; i < count; ++i) {
        LPITEMIDLIST rawPidl = nullptr;
        if (FAILED(folderView->Item(i, &rawPidl)) || !rawPidl) {
            continue;
        }
        UniquePidl pidl(rawPidl);

        const auto pidlChild = reinterpret_cast<PCUITEMID_CHILD>(pidl.get());

        POINT pt{};
        if (FAILED(folderView->GetItemPosition(pidlChild, &pt))) {
            continue;
        }

        ComPtr<IShellItem2> item2;
        if (FAILED(SHCreateItemWithParent(nullptr, desktopFolder.Get(), pidlChild,
                                          IID_PPV_ARGS(&item2)))) {
            continue;
        }

        DesktopItem item;
        item.pos = pt;
        item.parsingName = DisplayName(item2.Get(), SIGDN_DESKTOPABSOLUTEPARSING);
        item.displayName = DisplayName(item2.Get(), SIGDN_NORMALDISPLAY);
        item.typeText = TypeText(item2.Get());
        item.extension =
            LowerExtension(!item.parsingName.empty() ? item.parsingName : item.displayName);

        // Fallback type key so sorting stays deterministic when the type text
        // is unavailable.
        if (item.typeText.empty()) {
            item.typeText = item.extension;
        }

        ReadSizeAndDate(desktopFolder.Get(), pidlChild, item.sizeBytes, item.modifiedTime);

        item.pidl = std::move(pidl);
        items.push_back(std::move(item));
    }

    return items;
}

} // namespace monosort
