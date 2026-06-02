#include "layout/LayoutStore.h"

#include <windows.h>
#include <shlobj.h>      // SHGetKnownFolderPath, SHCreateDirectoryExW

#include <ctime>
#include <fstream>
#include <stdexcept>
#include <unordered_map>
#include <vector>

#include <nlohmann/json.hpp>

#include "com/HrCheck.h"
#include "com/ComPtrs.h"
#include "shell/DesktopEnumerator.h"

namespace monosort {

namespace {

using nlohmann::json;

std::string WideToUtf8(const std::wstring& w) {
    if (w.empty()) return std::string();
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()),
                                nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()),
                        out.data(), n, nullptr, nullptr);
    return out;
}

std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return std::wstring();
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()),
                                nullptr, 0);
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()),
                        out.data(), n);
    return out;
}

std::string IsoUtcNow() {
    std::time_t t = std::time(nullptr);
    std::tm tmUtc{};
    gmtime_s(&tmUtc, &t);
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &tmUtc);
    return std::string(buf);
}

} // namespace

std::wstring ResolveLayoutPath(const std::wstring& overridePath) {
    if (!overridePath.empty()) {
        return overridePath;
    }

    PWSTR appData = nullptr;
    HR(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &appData));
    UniqueCoStr owned(appData);

    std::wstring dir = std::wstring(owned.get()) + L"\\Monosort";
    SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr); // ok if it already exists
    return dir + L"\\layout.json";
}

void SaveLayout(IFolderView2* folderView, const std::wstring& path) {
    std::vector<DesktopItem> items = EnumerateDesktopItems(folderView);
    const POINT spacing = GetIconSpacing(folderView);

    json doc;
    doc["version"] = 1;
    doc["savedUtc"] = IsoUtcNow();
    doc["spacing"] = { {"x", spacing.x}, {"y", spacing.y} };

    json icons = json::array();
    for (const auto& item : items) {
        icons.push_back({
            {"parsingName", WideToUtf8(item.parsingName)},
            {"name", WideToUtf8(item.displayName)},
            {"x", item.pos.x},
            {"y", item.pos.y},
        });
    }
    doc["icons"] = std::move(icons);

    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        throw std::runtime_error("Could not open layout file for writing.");
    }
    const std::string text = doc.dump(2);
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
}

RestoreResult RestoreLayout(IFolderView2* folderView, const std::wstring& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        throw std::runtime_error("Could not open layout file for reading.");
    }
    json doc = json::parse(in, nullptr, /*allow_exceptions=*/true);

    // Map saved identity -> target position.
    std::unordered_map<std::wstring, POINT> wanted;
    if (doc.contains("icons") && doc["icons"].is_array()) {
        for (const auto& entry : doc["icons"]) {
            if (!entry.contains("parsingName")) continue;
            std::wstring key = Utf8ToWide(entry["parsingName"].get<std::string>());
            POINT p{ entry.value("x", 0L), entry.value("y", 0L) };
            wanted[key] = p;
        }
    }

    std::vector<DesktopItem> items = EnumerateDesktopItems(folderView);

    std::vector<PCITEMID_CHILD> apidl;
    std::vector<POINT> apt;
    for (const auto& item : items) {
        auto it = wanted.find(item.parsingName);
        if (it != wanted.end()) {
            apidl.push_back(item.pidl.get());
            apt.push_back(it->second);
        }
    }

    RestoreResult result;
    result.matched = static_cast<int>(apidl.size());
    result.missing = static_cast<int>(wanted.size()) - result.matched;
    if (result.missing < 0) result.missing = 0;

    if (!apidl.empty()) {
        folderView->SetCurrentFolderFlags(FWF_AUTOARRANGE | FWF_SNAPTOGRID, 0);
        HR(folderView->SelectAndPositionItems(
            static_cast<UINT>(apidl.size()), apidl.data(), apt.data(), SVSI_POSITIONITEM));
    }

    return result;
}

} // namespace monosort
