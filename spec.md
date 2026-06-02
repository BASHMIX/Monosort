# Monosort — Targeted Desktop Icon Sorter

**Version:** 0.1 (spec)
**Platform:** Windows 10 / 11 (x64), Classic context menu configuration
**Language / Build:** C++17, Win32 API, COM, CMake (MSVC toolchain)

## 1. Overview

Monosort is a single native executable (`monosort.exe`) that manages desktop icons in a
multi-monitor environment. Its distinguishing feature is **per-monitor sorting**: it reorders the
icons that belong to one physical monitor and leaves every other display's icons exactly where they
are. It also persists and restores precise icon layouts, and installs itself as a **classic
cascading context-menu** on the desktop background.

All shell interaction uses the **documented, in-process automation surface** of Explorer's desktop
view: `IShellWindows` → `IShellBrowser` → `IShellView` → `IFolderView2`, with `IShellItem2` for item
metadata. **No memory injection, no cross-process `LVM_*` SendMessage, no undocumented structures.**

### 1.1 Goals
- Sort icons on exactly one monitor by file **type**, then **alphabetically**, repositioning only
  within that monitor's grid.
- Save all desktop icon positions to a local JSON file and restore them accurately.
- Provide a CLI plus a registry-installed classic cascading context menu wired to the CLI.

### 1.2 Non-Goals
- No GUI window (CLI + context menu only).
- No support for the "auto arrange" / "align to grid" desktop modes while sorting (the tool
  temporarily clears those flags; see §6.3).
- No icon-content rendering or thumbnail manipulation.

## 2. Technology & Constraints

| Concern            | Decision |
|--------------------|----------|
| Language standard  | C++17 |
| Build system       | CMake ≥ 3.20, MSVC (Visual Studio 2022 toolset) |
| Char set           | Unicode (`UNICODE` / `_UNICODE`) |
| Shell access       | `IShellWindows`, `IShellBrowser`, `IShellView`, `IFolderView2`, `IShellItem2`, `IShellFolder` |
| COM smart pointers | `Microsoft::WRL::ComPtr` (ships with Windows SDK, no ATL dependency) |
| JSON               | `nlohmann/json` via CMake `FetchContent` |
| DPI                | Per-Monitor-V2 awareness (manifest) — see §5.4 |
| Forbidden          | Code/memory injection, raw `LVM_*` window messages, undocumented Explorer internals |

## 3. Project Structure

```
Monosort/
├── CMakeLists.txt              # top-level build, FetchContent(nlohmann/json)
├── spec.md
├── README.md
├── app.manifest               # asInvoker + PerMonitorV2 DPI awareness
├── cmake/
│   └── (helper modules if needed)
└── src/
    ├── main.cpp                       # entry point, CLI dispatch, COM lifetime
    ├── cli/
    │   ├── CommandLineParser.h/.cpp   # argv -> Options struct
    │   └── Options.h                  # parsed-command model + Verb enum
    ├── com/
    │   ├── ComInit.h                  # RAII CoInitializeEx (STA)
    │   ├── ComPtrs.h                  # ComPtr aliases, CoTaskMem RAII, PIDL RAII
    │   └── HrCheck.h                  # HRESULT check / throw helper + error text
    ├── shell/
    │   ├── DesktopView.h/.cpp         # acquire IFolderView2 for the desktop
    │   ├── DesktopItem.h              # {PIDL, path, displayName, ext, POINT pos}
    │   └── DesktopEnumerator.h/.cpp   # enumerate all items + positions + metadata
    ├── monitor/
    │   └── MonitorManager.h/.cpp      # EnumDisplayMonitors, index<->rect, hit-test
    ├── sort/
    │   └── IconSorter.h/.cpp          # filter-by-monitor, sort, grid layout, reposition
    ├── layout/
    │   └── LayoutStore.h/.cpp         # save/restore JSON (nlohmann)
    └── registry/
        ├── MenuInstaller.h/.cpp       # --install / --uninstall registry writes
        └── Elevation.h/.cpp           # IsElevated + self-relaunch via ShellExecuteEx runas
```

## 4. COM Handling Strategy

- **Apartment**: `CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)` in `main` (the shell automation
  objects require an STA). RAII type `ComInit` calls `CoUninitialize()` on scope exit; the object is
  constructed before any COM work and destroyed last.
- **Smart pointers**: `Microsoft::WRL::ComPtr<T>` for every interface pointer. No manual
  `AddRef`/`Release`. Convenience aliases in `com/ComPtrs.h`.
- **PIDLs**: `LPITEMIDLIST` / `PIDLIST_ABSOLUTE` / `PITEMID_CHILD` wrapped in a
  `unique_ptr`-style RAII type whose deleter calls `CoTaskMemFree`. Bulk child-PIDL arrays for
  `SelectAndPositionItems` are held in a `std::vector<UniquePidl>` plus a parallel
  `std::vector<PCITEMID_CHILD>` of raw views passed to the API.
- **OLE strings**: paths from `GetDisplayName` are `CoTaskMemFree`-freed via the same RAII helper.
- **Error handling**: every `HRESULT` checked with `HR(expr)` (throws `std::system_error` carrying
  the HRESULT and a `_com_error`-formatted message). `main` wraps the dispatch in try/catch,
  prints a readable message to `stderr`, and returns a non-zero exit code.

## 5. Acquiring the Desktop's `IFolderView2`

### 5.1 Canonical, documented sequence
```
CoCreateInstance(CLSID_ShellWindows, … IID_PPV_ARGS(&shellWindows));
VARIANT vtEmpty{};                                    // VT_EMPTY
long hwnd = 0;
ComPtr<IDispatch> disp;
shellWindows->FindWindowSW(&vtEmpty, &vtEmpty,
        SWC_DESKTOP, &hwnd, SWFO_NEEDDISPATCH, &disp); // locate the desktop
ComPtr<IServiceProvider> sp;        disp.As(&sp);
ComPtr<IShellBrowser> browser;      sp->QueryService(SID_STopLevelBrowser, IID_PPV_ARGS(&browser));
ComPtr<IShellView> view;            browser->QueryActiveShellView(&view);
ComPtr<IFolderView2> folderView;    view.As(&folderView);
```
This is the supported way to reach the live desktop view; it works whether or not the desktop is the
focused window.

### 5.2 Items, positions, and metadata
- `folderView->ItemCount(SVGIO_ALLVIEW, &count)`
- `folderView->GetFolder(IID_PPV_ARGS(&desktopFolder))` → `IShellFolder` (parent for item binding).
- For each index `i`:
  - `folderView->Item(i, &pidlChild)` → child PIDL.
  - `folderView->GetItemPosition(pidlChild, &pt)` → icon top-left in the desktop ListView coordinate
    space (see §5.3).
  - `SHCreateItemWithParent(nullptr, desktopFolder, pidlChild, IID_PPV_ARGS(&item2))` → `IShellItem2`.
  - Path: `item2->GetDisplayName(SIGDN_DESKTOPABSOLUTEPARSING, &path)` (handles both file-system
    items and virtual items such as "This PC" / "Recycle Bin", which have parsing names but no
    file-system path).
  - File-system path (when present): `SIGDN_FILESYSPATH`.
  - **Type key for sorting**: the Explorer "Type" column text, obtained from the item's absolute
    PIDL (`SHGetIDListFromObject` → `SHGetFileInfo(SHGFI_PIDL | SHGFI_TYPENAME)`), which works for
    both file-system and virtual items. The lower-cased file extension is the secondary
    discriminator and the fallback type key when no type text is available.
    > Implementation note: this replaces the originally-specced `IShellItem2::GetString(PKEY_ItemTypeText)`,
    > whose `INITGUID`/`<propkey.h>` setup conflicted with the Windows SDK headers under `/permissive-`.

### 5.3 Coordinate space
`GetItemPosition` / `SelectAndPositionItems` operate in the desktop ListView's client coordinates,
whose origin corresponds to the **top-left of the primary monitor's work area**. On multi-monitor
systems, icons on monitors left of / above the primary have **negative** coordinates. `MonitorManager`
therefore works in this same virtual space: monitor rectangles from `EnumDisplayMonitors`
(`rcMonitor`/`rcWork`) are already in virtual-screen coordinates that align with the icon space when
the process is Per-Monitor-V2 DPI-aware (§5.4). A one-time calibration note and assertion are included
so that, if alignment drift is detected on exotic setups, it surfaces clearly rather than silently
mis-sorting.

### 5.4 DPI awareness
`app.manifest` declares `PerMonitorV2`. This keeps `EnumDisplayMonitors` rectangles and the desktop
icon coordinate space in the same physical-pixel frame, which is essential for correct hit-testing on
mixed-DPI multi-monitor layouts. The manifest is embedded into the executable by CMake.

## 6. Core Feature: Sort by Type on a Targeted Monitor

### 6.1 Resolving the target monitor
- If `--monitor <N>` (1-based) is supplied, use that index from `MonitorManager`.
- Otherwise (the context-menu path): `GetCursorPos(&pt)` then
  `MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST)`, and map the `HMONITOR` to its rectangle.
  > Caveat documented in README: the cursor is read when the exe launches (just after the menu
  > click), so it reflects the monitor the menu was invoked on. This is reliable because the
  > flyout stays on the clicked monitor.

### 6.2 Filtering + sorting
1. Enumerate **all** desktop items (§5.2).
2. Keep only items whose stored `POINT` falls inside the target monitor's `rcMonitor`
   (point-in-rect, using the icon's center to avoid edge ambiguity).
3. Sort the kept items by the selected `SortKey`, with display name (natural,
   case-insensitive `StrCmpLogicalW`) as the universal tie-breaker:
   - **Type** — Explorer type text (`StrCmpIW`), then name.
   - **Name** — name only.
   - **Size** — `sizeBytes` descending (folders report 0, so they group last), then name.
   - **Date** — `modifiedTime` (last-write FILETIME) descending, then name.
   Size and last-write time come from `SHGetDataFromIDList(SHGDFIL_FINDDATA)`
   (`WIN32_FIND_DATA`), gathered during enumeration alongside the type text.

### 6.3 Grid layout within the monitor
- Read spacing: `folderView->GetSpacing(&spacing)` (falls back to `GetDefaultSpacing`).
- Origin: the target monitor's `rcWork` top-left (work area excludes the taskbar on that monitor).
- Fill **top-to-bottom, then wrap to the next column** (Windows desktop default flow), computing how
  many rows fit in `rcWork.height / spacing.y`.
- **Clear interfering view flags first**:
  `folderView->SetCurrentFolderFlags(FWF_AUTOARRANGE | FWF_SNAPTOGRID, 0)` so manual coordinates are
  honored. (Prior flags are read with `GetCurrentFolderFlags`; restoring them is intentionally **not**
  done because re-enabling auto-arrange would immediately undo the sort — documented behavior.)
- Build parallel arrays `PCITEMID_CHILD[]` and `POINT[]` for the sorted, kept items and call once:
  `folderView->SelectAndPositionItems(count, apidl, apt, SVSI_POSITIONITEM | SVSI_SELECT)`.
- Items on other monitors are never referenced, so their positions are untouched.

## 7. Core Feature: Save / Restore Layout

### 7.1 Save (`--save-layout [--layout-file <path>]`)
- Enumerate all items (§5.2). For each, record:
  `{ "parsingName": <SIGDN_DESKTOPABSOLUTEPARSING>, "name": <display>, "x": pt.x, "y": pt.y }`.
- Write a JSON document:
  ```json
  {
    "version": 1,
    "savedUtc": "2026-06-02T12:00:00Z",
    "spacing": { "x": 75, "y": 75 },
    "icons": [ { "parsingName": "...", "name": "...", "x": 0, "y": 0 } ]
  }
  ```
- Default path: `%APPDATA%\Monosort\layout.json` (via `SHGetKnownFolderPath(FOLDERID_RoamingAppData)`),
  directory created if missing.

### 7.2 Restore (`--restore-layout [--layout-file <path>]`)
- Load JSON, build a `parsingName → POINT` map.
- Enumerate current items; for each match build the child-PIDL + target POINT arrays.
- Clear `FWF_AUTOARRANGE | FWF_SNAPTOGRID` (§6.3), then one `SelectAndPositionItems` call for all
  matched items. Items present on disk but absent from the file are left as-is; entries in the file
  no longer present on the desktop are skipped (count reported to stdout).

## 8. CLI Specification

| Argument | Meaning |
|----------|---------|
| `--sort-type` | Sort the target monitor by type, then name. |
| `--sort-name` | Sort the target monitor by name (A–Z). |
| `--sort-size` | Sort the target monitor by size (largest first; folders last). |
| `--sort-date` | Sort the target monitor by date modified (newest first). |
| `--monitor <N>` | Optional 1-based monitor index; overrides cursor detection. |
| `--save-layout` | Save all icon positions to the layout file. |
| `--restore-layout` | Restore positions from the layout file. |
| `--layout-file <path>` | Override the default layout JSON path. |
| `--list-monitors` | Print detected monitors (index, rect, primary flag) and exit. |
| `--install` | Create the cascading context menu (self-elevates if needed). |
| `--uninstall` | Remove the context-menu registry keys (self-elevates if needed). |
| `--help` / `-h` | Usage. |

- Exactly one **primary verb** (one of the `--sort-*` modes / `--save-layout` / `--restore-layout` /
  `--install` / `--uninstall` / `--list-monitors`) is required; combining two is an error.
- The four `--sort-*` flags share one sort pipeline, selecting a `SortKey`
  (`Type` / `Name` / `Size` / `Date`) consumed by `SortMonitor`.
- Parsing is a small hand-rolled scanner over `argv` (no external CLI dependency) producing an
  `Options` struct with a `Verb` enum; unknown flags produce a usage error and non-zero exit.

## 9. Registry: Classic Cascading Context Menu

Target hive: `HKEY_CLASSES_ROOT\DesktopBackground\Shell` (right-click on empty desktop). The cascade
uses the documented **`ExtendedSubCommandsKey`** mechanism: a parent verb with a `MUIVerb` and an
`ExtendedSubCommandsKey` value (and **no** `command` subkey) renders as a flyout; the referenced key's
`shell` subkey enumerates the child verbs.

### 9.1 Key structure created by `--install`
```
HKEY_CLASSES_ROOT\DesktopBackground\Shell\Monosort
    (REG_SZ)  MUIVerb               = "Desktop Layout Tools"
    (REG_SZ)  Icon                  = "<exePath>,0"
    (REG_SZ)  ExtendedSubCommandsKey = "Monosort.Cascade"

HKEY_CLASSES_ROOT\Monosort.Cascade\shell
  \01_SortType      MUIVerb="Sort by Type"          command="\"<exePath>\" --sort-type"
  \02_SortName      MUIVerb="Sort by Name"          command="\"<exePath>\" --sort-name"
  \03_SortSize      MUIVerb="Sort by Size"          command="\"<exePath>\" --sort-size"
  \04_SortDate      MUIVerb="Sort by Date Modified" command="\"<exePath>\" --sort-date"
  \05_SaveLayout    MUIVerb="Save Layout"           command="\"<exePath>\" --save-layout"
                    CommandFlags=0x20 (ECF_SEPARATORBEFORE)  -> divider above
  \06_RestoreLayout MUIVerb="Restore Layout"        command="\"<exePath>\" --restore-layout"
```
Notes:
- The numeric prefixes on the child verb key names control display order (alphabetical).
- `--install` first deletes the `Monosort.Cascade` subtree, so re-running it after an
  upgrade refreshes the entries cleanly without leaving stale verbs behind.
- A `CommandFlags` REG_DWORD of `0x20` (ECF_SEPARATORBEFORE) draws a divider above an entry.
- `<exePath>` is the canonical full path of the running executable (`GetModuleFileNameW`), quoted to
  tolerate spaces. The bare `--sort-type` relies on runtime cursor→monitor detection (§6.1), so the
  single static entry is correct for any monitor count and survives hot-plugging.
- Optional `Position = "Bottom"` / `Icon` values may be added; documented as optional polish.

### 9.2 `--uninstall`
Recursively deletes `HKEY_CLASSES_ROOT\DesktopBackground\Shell\Monosort` and
`HKEY_CLASSES_ROOT\Monosort.Cascade` (via `RegDeleteTreeW`).

### 9.3 Elevation
- `HKEY_CLASSES_ROOT` writes require admin. `Elevation::IsElevated()` checks the process token
  (`GetTokenInformation` / `TokenElevation`).
- If not elevated when `--install`/`--uninstall` is requested, relaunch self with
  `ShellExecuteExW` using the `runas` verb, forwarding the same argument, wait for the child, and
  propagate its exit code. The manifest requests `asInvoker` so normal operations (sort/save/restore)
  never trigger UAC — only install/uninstall self-elevate on demand.

## 10. CMake Build

- `cmake_minimum_required(VERSION 3.20)`, `project(Monosort LANGUAGES CXX)`, `CMAKE_CXX_STANDARD 17`.
- `FetchContent` for `nlohmann/json` (pinned tag).
- Target `monosort` (WIN32 console app): sources from `src/**`, `app.manifest` embedded.
- Compile definitions: `UNICODE`, `_UNICODE`, `NOMINMAX`, `WIN32_LEAN_AND_MEAN`.
- Link libraries: `Shell32`, `Shlwapi`, `Ole32`, `OleAut32`, `User32`, `Gdi32`, `Advapi32`.
- Warnings: `/W4`; build the project headers with `/permissive-`.

## 11. Risks & Open Considerations
- **Coordinate alignment** under unusual DPI/monitor arrangements (§5.3/§5.4) — mitigated by
  PerMonitorV2 and a calibration assertion; flagged for testing on a real mixed-DPI rig.
- **Auto-arrange / align-to-grid** enabled by the user defeats manual positioning; the tool clears
  these flags and documents that it does not re-enable them.
- **Virtual items** (Recycle Bin, This PC) have no file-system path; keyed by parsing name in
  save/restore.
- **Cursor timing** for menu-driven monitor detection (§6.1) — acceptable given flyout placement.

## 12. Verification Plan
- `--list-monitors` prints a sane monitor table matching Windows Display settings.
- Manually scatter icons across two monitors; `--sort-type --monitor 2` reorders only monitor 2.
- `--save-layout`, scramble icons, `--restore-layout`; positions return to saved values.
- `--install` (accept UAC), confirm "Desktop Layout Tools" flyout with three children on desktop
  right-click; exercise each; `--uninstall` removes it cleanly (`reg query` shows keys gone).
