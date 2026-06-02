#include "registry/MenuInstaller.h"

#include <windows.h>

#include <stdexcept>
#include <string>

namespace monosort {

namespace {

constexpr const wchar_t* kParentKey   = L"DesktopBackground\\Shell\\Monosort";
constexpr const wchar_t* kCascadeName = L"Monosort.Cascade";
constexpr const wchar_t* kCascadeShell = L"Monosort.Cascade\\shell";

std::wstring ExecutablePath() {
    wchar_t buf[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    if (n == 0 || n == MAX_PATH) {
        throw std::runtime_error("Could not determine the executable path.");
    }
    return std::wstring(buf, n);
}

void Check(LSTATUS status, const char* what) {
    if (status != ERROR_SUCCESS) {
        throw std::runtime_error(std::string(what) + " failed (Win32 error " +
                                 std::to_string(status) + "). Run elevated?");
    }
}

// RAII registry key handle.
class RegKey {
public:
    RegKey() = default;
    ~RegKey() { if (key_) RegCloseKey(key_); }
    RegKey(const RegKey&) = delete;
    RegKey& operator=(const RegKey&) = delete;

    void Create(HKEY root, const wchar_t* subkey) {
        if (key_) { RegCloseKey(key_); key_ = nullptr; }
        Check(RegCreateKeyExW(root, subkey, 0, nullptr, REG_OPTION_NON_VOLATILE,
                              KEY_WRITE, nullptr, &key_, nullptr),
              "RegCreateKeyEx");
    }

    void SetString(const wchar_t* name, const std::wstring& value) {
        const DWORD bytes = static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t));
        Check(RegSetValueExW(key_, name, 0, REG_SZ,
                             reinterpret_cast<const BYTE*>(value.c_str()), bytes),
              "RegSetValueEx");
    }

    void SetDword(const wchar_t* name, DWORD value) {
        Check(RegSetValueExW(key_, name, 0, REG_DWORD,
                             reinterpret_cast<const BYTE*>(&value), sizeof(value)),
              "RegSetValueEx");
    }

    HKEY get() const { return key_; }

private:
    HKEY key_ = nullptr;
};

// ECF_SEPARATORBEFORE: draws a separator line above this entry.
constexpr DWORD kSeparatorBefore = 0x20;

// Creates one submenu verb: <cascadeShell>\<keyName> with MUIVerb and command.
// When separatorBefore is true, a divider is drawn above the entry.
void CreateSubCommand(const wchar_t* keyName, const std::wstring& label,
                      const std::wstring& command, bool separatorBefore = false) {
    const std::wstring verbPath = std::wstring(kCascadeShell) + L"\\" + keyName;

    RegKey verb;
    verb.Create(HKEY_CLASSES_ROOT, verbPath.c_str());
    verb.SetString(L"MUIVerb", label);
    if (separatorBefore) {
        verb.SetDword(L"CommandFlags", kSeparatorBefore);
    }

    RegKey cmd;
    cmd.Create(HKEY_CLASSES_ROOT, (verbPath + L"\\command").c_str());
    cmd.SetString(nullptr, command); // default value
}

std::wstring Quote(const std::wstring& exe, const std::wstring& args) {
    return L"\"" + exe + L"\" " + args;
}

} // namespace

void InstallContextMenu() {
    const std::wstring exe = ExecutablePath();

    // Clear any prior cascade so re-installing (e.g. after an upgrade) never
    // leaves stale or duplicate submenu entries behind.
    RegDeleteTreeW(HKEY_CLASSES_ROOT, kCascadeName);

    // Parent flyout: MUIVerb + ExtendedSubCommandsKey and NO command => cascade.
    RegKey parent;
    parent.Create(HKEY_CLASSES_ROOT, kParentKey);
    parent.SetString(L"MUIVerb", L"Desktop Layout Tools");
    parent.SetString(L"Icon", exe + L",0");
    parent.SetString(L"ExtendedSubCommandsKey", kCascadeName);

    // Ensure the cascade container exists.
    RegKey shellKey;
    shellKey.Create(HKEY_CLASSES_ROOT, kCascadeShell);

    // Submenu entries (numeric prefixes control display order). The sort verbs
    // act on the monitor under the cursor; a separator divides them from the
    // layout commands.
    CreateSubCommand(L"01_SortType", L"Sort by Type", Quote(exe, L"--sort-type"));
    CreateSubCommand(L"02_SortName", L"Sort by Name", Quote(exe, L"--sort-name"));
    CreateSubCommand(L"03_SortSize", L"Sort by Size", Quote(exe, L"--sort-size"));
    CreateSubCommand(L"04_SortDate", L"Sort by Date Modified", Quote(exe, L"--sort-date"));
    CreateSubCommand(L"05_SaveLayout", L"Save Layout",
                     Quote(exe, L"--save-layout"), /*separatorBefore=*/true);
    CreateSubCommand(L"06_RestoreLayout", L"Restore Layout",
                     Quote(exe, L"--restore-layout"));
}

void UninstallContextMenu() {
    LSTATUS s1 = RegDeleteTreeW(HKEY_CLASSES_ROOT, kParentKey);
    if (s1 != ERROR_SUCCESS && s1 != ERROR_FILE_NOT_FOUND) {
        Check(s1, "RegDeleteTree(parent)");
    }
    LSTATUS s2 = RegDeleteTreeW(HKEY_CLASSES_ROOT, kCascadeName);
    if (s2 != ERROR_SUCCESS && s2 != ERROR_FILE_NOT_FOUND) {
        Check(s2, "RegDeleteTree(cascade)");
    }
}

} // namespace monosort
