<p align="center">
  <img src="monosort_icon.png" alt="Monosort" width="160">
</p>

<h1 align="center">Monosort</h1>

<p align="center">
  <em>Targeted multi-monitor desktop icon sorting for Windows 10 & 11.</em>
</p>

---

Monosort is a native **C++17 / Win32 / COM** command-line tool that sorts the desktop
icons **on a single targeted monitor** in a multi-monitor setup — without disturbing the
icons on any other display. It also saves and restores precise icon layouts, and installs
a **classic (Win10-style) cascading desktop context menu**.

It talks to Explorer's live desktop view through the documented Shell automation
interfaces (`IShellWindows` → `IShellBrowser` → `IShellView` → `IFolderView2`). There is
**no memory injection and no `LVM_*` window-message hacking** — just supported APIs.

## Demo / Screenshots

> _Coming soon._
>
> <!-- Add a screen recording / images here, for example:
> ![Cascading context menu](docs/menu.png)
> ![Before and after sorting monitor 2](docs/sort.gif)
> -->

## Features

| Feature | Description |
|---------|-------------|
| 🎯 **Per-monitor sorting** | Sorts only the icons on the targeted monitor; every other display is left untouched. |
| 🔤 **Four sort modes** | By **type**, **name** (A–Z), **size** (largest first), or **date modified** (newest first). |
| 🖱️ **Runtime monitor detection** | The context-menu sort targets whichever monitor your cursor is on (`GetCursorPos` + `MonitorFromPoint`) — resilient to hot-plugging and resolution changes. |
| 💾 **Save / Restore layout** | Snapshot every icon's exact position to JSON and restore it later — pixel-perfect, including virtual items (This PC, Recycle Bin). |
| 🧩 **Classic cascading menu** | One-click install of a "Desktop Layout Tools" flyout on the desktop right-click menu. |
| 🛡️ **Safe & documented** | Uses only supported Shell COM APIs. No injection, no undocumented internals. |
| 🖥️ **Per-Monitor-V2 DPI aware** | Correct coordinates on mixed-DPI multi-monitor setups. |

## Requirements

- Windows 10 or 11 (x64).
- To **build**: Visual Studio 2022 (MSVC toolset) and CMake ≥ 3.20.
- `nlohmann/json` is fetched automatically at configure time (needs network on first configure).

## Building

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

The executable is produced at `build\Release\monosort.exe`.

## Installation

1. Copy `monosort.exe` to a stable location, e.g. `%LOCALAPPDATA%\Monosort\`:
   ```powershell
   $dest = "$env:LOCALAPPDATA\Monosort"
   New-Item -ItemType Directory -Force $dest | Out-Null
   Copy-Item build\Release\monosort.exe $dest
   ```
2. Install the context menu (writes to `HKEY_CLASSES_ROOT`, prompts for UAC):
   ```powershell
   & "$env:LOCALAPPDATA\Monosort\monosort.exe" --install
   ```
3. Right-click the desktop background → **Desktop Layout Tools**.

> `--install` is **idempotent** — it clears its old keys first, so after upgrading the
> executable you can simply re-run `--install` to refresh the menu and its paths.
>
> To remove everything: `monosort.exe --uninstall`.

## Usage

```
monosort.exe <command> [options]

Commands:
  --sort-type            Sort the target monitor by type, then by name.
  --sort-name            Sort the target monitor by name (A-Z).
  --sort-size            Sort the target monitor by size (largest first).
  --sort-date            Sort the target monitor by date modified (newest first).
  --save-layout          Save all desktop icon positions to the layout file.
  --restore-layout       Restore icon positions from the layout file.
  --list-monitors        Print detected monitors and exit.
  --install              Install the desktop cascading context menu (UAC).
  --uninstall            Remove the context menu (UAC).
  --help, -h             Show help.

Options:
  --monitor <N>          1-based monitor index for the sort commands.
                         If omitted, the monitor under the cursor is used.
  --layout-file <path>   Override the default layout JSON path
                         (default: %APPDATA%\Monosort\layout.json).
```

### Examples

```powershell
monosort.exe --list-monitors
monosort.exe --sort-type --monitor 2     # sort only monitor 2 by type
monosort.exe --sort-size --monitor 2     # largest files first (folders last)
monosort.exe --sort-date                 # newest first, on the monitor under the cursor
monosort.exe --save-layout
monosort.exe --restore-layout
monosort.exe --install                   # prompts for UAC; adds the menu
```

Sort directions: **name** A→Z, **size** largest-first (folders report size 0 and group
at the end), **date** newest-first. Display name is the tie-breaker for all modes.

## Context menu

`--install` creates a cascading flyout under
`HKEY_CLASSES_ROOT\DesktopBackground\Shell\Monosort` using the documented
`ExtendedSubCommandsKey` mechanism:

```
Desktop Layout Tools ▸
   Sort by Type
   Sort by Name
   Sort by Size
   Sort by Date Modified
   ──────────────
   Save Layout
   Restore Layout
```

The sort entries act on the monitor under the cursor at the moment you click.

## How it works

- **Desktop access** (`src/shell/DesktopView.cpp`) uses the supported automation chain
  `IShellWindows` → `IShellBrowser` → `IShellView` → `IFolderView2`. No injection, no `LVM_*`.
- **Enumeration** (`src/shell/DesktopEnumerator.cpp`) reads each icon's position, parsing
  name, type text (`SHGetFileInfo`), and size/date (`SHGetDataFromIDList(SHGDFIL_FINDDATA)`).
- **Targeted sorting** (`src/sort/IconSorter.cpp`) filters icons by the target monitor's
  bounds, sorts by the chosen `SortKey`, clears `FWF_AUTOARRANGE | FWF_SNAPTOGRID`, and
  repositions with a single `IFolderView2::SelectAndPositionItems` call.
- **Save/Restore** (`src/layout/LayoutStore.cpp`) serializes each icon's parsing name +
  position to JSON and replays it.
- **Context menu** (`src/registry/MenuInstaller.cpp`) writes the cascade; `--install` /
  `--uninstall` self-elevate via UAC (`src/registry/Elevation.cpp`).

See [`spec.md`](spec.md) for the full architecture.

## Project structure

```
Monosort/
├── CMakeLists.txt          FetchContent(nlohmann/json), MSVC flags, RC icon
├── app.manifest            asInvoker + PerMonitorV2 (embedded)
├── monosort.rc / .ico      application icon
├── spec.md                 architecture spec
└── src/
    ├── main.cpp
    ├── cli/                command-line parsing
    ├── com/                RAII helpers for COM, PIDLs, HRESULTs
    ├── shell/              desktop view + item enumeration
    ├── monitor/            EnumDisplayMonitors wrapper
    ├── sort/               SortKey + IconSorter
    ├── layout/             JSON save/restore
    └── registry/           context-menu install + elevation
```

## Caveats

- After sorting, **auto-arrange / align-to-grid is left disabled** — re-enabling it would
  immediately undo the manual layout.
- `--monitor <N>` uses `EnumDisplayMonitors` order, which may differ from the numbering in
  Windows Display Settings. Use `--list-monitors` to confirm.
- The installed menu commands bake in the executable's full path; if you move the exe,
  re-run `--install`.

## License

_TBD._
