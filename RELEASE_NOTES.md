# Monosort v1.0.0

**Targeted multi-monitor desktop icon sorting for Windows 10 & 11.**

Monosort sorts the icons on a single chosen monitor — leaving every other display
untouched — saves/restores exact icon layouts, and adds a classic cascading desktop
context menu. It uses only documented Shell COM APIs (no memory injection, no `LVM_*`
message hacking).

## ✨ Highlights

- **Per-monitor sorting** that never disturbs other displays.
- **Four sort modes:** Type, Name (A–Z), Size (largest first), Date Modified (newest first).
- **Runtime monitor detection** — the context-menu sort targets the monitor under your cursor.
- **Pixel-perfect Save / Restore** of icon layouts (including virtual items like This PC & Recycle Bin).
- **Classic cascading context menu** ("Desktop Layout Tools") with idempotent install.
- **Per-Monitor-V2 DPI awareness** for correct coordinates on mixed-DPI setups.

## 📋 Changelog

### Added
- Targeted per-monitor sorting via `IFolderView2::SelectAndPositionItems`, filtered by the
  target monitor's bounds (`EnumDisplayMonitors`).
- Sort modes: `--sort-type`, `--sort-name`, `--sort-size`, `--sort-date`.
- Layout state management: `--save-layout` / `--restore-layout` (JSON at
  `%APPDATA%\Monosort\layout.json`, overridable with `--layout-file`).
- Classic cascading context menu under `HKEY_CLASSES_ROOT\DesktopBackground\Shell`
  using `ExtendedSubCommandsKey`; `--install` / `--uninstall` with UAC self-elevation.
- `--list-monitors` diagnostic and `--monitor <N>` targeting override.
- Embedded application icon and Per-Monitor-V2 DPI manifest.

### Engineering notes
- Item type text via `SHGetFileInfo`; size & date via `SHGetDataFromIDList(SHGDFIL_FINDDATA)`.
- `--install` is idempotent (clears its cascade subtree first) so re-running after an
  upgrade refreshes cleanly.
- Strictly documented Shell automation: `IShellWindows` → `IShellBrowser` → `IShellView`
  → `IFolderView2`, `IShellItem2`. No injection, no undocumented internals.

## 📦 Installation

1. Download `monosort.exe` from the assets below and place it somewhere stable, e.g.
   `%LOCALAPPDATA%\Monosort\`.
2. Run `monosort.exe --install` (accept the UAC prompt).
3. Right-click the desktop → **Desktop Layout Tools**.

To remove: `monosort.exe --uninstall`.

## 🖥️ Requirements

- Windows 10 or 11 (x64).

## 🔢 Verified

- Targeted sort confirmed to move only the selected monitor's icons (0 icons moved on others).
- Save → scramble → restore round-trip verified bit-for-bit across 168 icons.
- Size/date orderings cross-checked against on-disk file metadata.

---

**Full build instructions and documentation:** see [`README.md`](README.md) and [`spec.md`](spec.md).
