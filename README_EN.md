# LiquidDock4

<p align="center">
  <a href="./README.md">简体中文</a> · <strong>English</strong>
</p>

<p align="center">
  <a href="https://github.com/yu4032/LiquidDock/actions/workflows/build.yml"><img alt="Build" src="https://github.com/yu4032/LiquidDock/actions/workflows/build.yml/badge.svg"></a>
  <a href="https://github.com/yu4032/LiquidDock/releases"><img alt="Release" src="https://img.shields.io/github/v/release/yu4032/LiquidDock"></a>
  <a href="./LICENSE"><img alt="License" src="https://img.shields.io/github/license/yu4032/LiquidDock"></a>
</p>

An LSPosed module for **HyperOS 4 (Android 17)** and **HyperOS 3** tablets that brings Liquid Glass & Soft Glass materials together with deep layout customization across the System Launcher, Dock, widgets, Workstation mode, and system surfaces.

- **HyperOS 4 (`v3.0+` / `main`)**: Combines native-layer adaptation for the Flutter/Dart + Rust AOT System Launcher with independent-process LSPosed hooks.
- **HyperOS 3 (use [`v2.7.9`](https://github.com/yu4032/LiquidDock/releases/tag/v2.7.9))**: Targets the legacy Java-View launcher (`com.miui.home release-4.50.x.x`). Download the APK from [Release v2.7.9](https://github.com/yu4032/LiquidDock/releases/tag/v2.7.9); full source is archived on [`archive/2.7.9`](https://github.com/yu4032/LiquidDock/tree/archive/2.7.9).

<p align="center">
  <a href="https://github.com/user-attachments/assets/475380c6-9f2e-4bff-bf99-aa811aa4a414"><img width="3008" height="1880" alt="Home-screen overview" src="https://github.com/user-attachments/assets/475380c6-9f2e-4bff-bf99-aa811aa4a414" /></a>
</p>

<details>
<summary><strong>More Screenshots</strong></summary>

<table align="center">
<tr>
<td width="50%" align="center" valign="top">
<p><strong>Shortcut menu</strong></p>
<a href="https://github.com/user-attachments/assets/4a8104b4-d4de-4319-b6d8-99b3d9603b20"><img width="300" alt="Shortcut menu" src="https://github.com/user-attachments/assets/4a8104b4-d4de-4319-b6d8-99b3d9603b20" /></a>
</td>
<td width="50%" align="center" valign="top">
<p><strong>Launcher dialog</strong></p>
<a href="https://github.com/user-attachments/assets/7b4a152b-bb7a-4b36-a8de-841ec0ea2618"><img width="300" alt="Launcher dialog" src="https://github.com/user-attachments/assets/7b4a152b-bb7a-4b36-a8de-841ec0ea2618" /></a>
</td>
</tr>
<tr>
<td width="50%" align="center" valign="top">
<p><strong>Security Center sidebar</strong></p>
<a href="https://github.com/user-attachments/assets/ec773cda-b8cf-4ac8-9a78-afce2437519c"><img height="280" alt="Security Center sidebar" src="https://github.com/user-attachments/assets/ec773cda-b8cf-4ac8-9a78-afce2437519c" /></a>
</td>
<td width="50%" align="center" valign="top">
<p><strong>System Search</strong></p>
<a href="https://github.com/user-attachments/assets/41c5e987-bc6d-45d3-ac2f-c14b44d61057"><img width="300" alt="System Search" src="https://github.com/user-attachments/assets/41c5e987-bc6d-45d3-ac2f-c14b44d61057" /></a>
</td>
</tr>
</table>

<p align="center">
<strong>Glass details</strong><br />
<a href="https://github.com/user-attachments/assets/caf50253-187d-4dbe-acfb-08ebc70769c4"><img width="440" alt="Glass details" src="https://github.com/user-attachments/assets/caf50253-187d-4dbe-acfb-08ebc70769c4" /></a>
</p>

<p align="center">
<strong>App control menu</strong><br />
<a href="https://github.com/user-attachments/assets/9f39ca0c-3fd3-4cc4-ba6c-d8af01354788"><img width="640" alt="App control menu" src="https://github.com/user-attachments/assets/9f39ca0c-3fd3-4cc4-ba6c-d8af01354788" /></a>
</p>

<p align="center">
<strong>Recents action buttons</strong><br />
<a href="https://github.com/user-attachments/assets/badcd56c-b013-4a12-a018-bc505ee943f2"><img width="640" alt="Recents action buttons" src="https://github.com/user-attachments/assets/badcd56c-b013-4a12-a018-bc505ee943f2" /></a>
</p>

</details>

## Features

### 1. Liquid Glass & Native Soft Glass
- **Liquid Glass (Prismal Optical Engine)**: Full optical control over blur, thickness, IOR, liquid dome, displacement, chromatic dispersion, base tint, vibrancy, directional highlights, caustics, edge reflections, optical strokes, and outer shadows — with a global baseline and independent per-component overrides for the **Dock, icons, widgets, and large folders**.
- **Native Soft Glass**: Directly tune the HyperOS 4 launcher's built-in Soft Glass parameters (edge band width, thickness, refraction, reflection offset, background blur, brightness curve, and lighting), also supporting per-component overrides.
- **Icon & Component Glass Details**: Live refresh for icon glass size and corner radius, icon glass downsampling, return fade-in, drag-state glass material, and dark-content adaptation for widgets.
- **Scoped Background Blur**: Independent background blur intensity controls for Recents, expanded folders, All Apps, Workstation All Apps, and shortcut menus.

### 2. Free Home Grid & Icon Sizing
- **Free Home Grid**: Customize desktop grid rows and columns with independent landscape and portrait horizontal/top/bottom margins, row gaps, split-screen horizontal offset, and page-indicator positioning.
- **Per-Surface Icon Scaling**: Independently adjust icon sizes for the workspace & All Apps, normal Dock, Workstation Dock, and small/large folders.

### 3. Large Folder Customization
- **Folder Presentation**: Enable tablet large folders, align large-folder footprint to icon sizes, toggle titles, and tune 4×2 symmetric preview insets.
- **Expanded Grid & Styling**: Customize expanded folder rows and columns (including clean 2-row landscape layouts without clipping), plus independent glass toggles, materials, and corner radii for small and large folders.

### 4. Widget Scaling & Node-Level Cleanup
- **Quick Widget Scaling**: Switch **1×1 ↔ 2×2**, **2×1 ↔ 4×2**, and **2×2 ↔ 4×4** directly from the widget long-press menu across AppWidget, MAML, and RemoteViews widgets while preserving circular widget corner radii.
- **Anti-Stretch Protection**: Prevent widgets from being distorted across non-stock grid aspect ratios.
- **Node-Level Background Hiding & Whitening**: Scan active MAML and RemoteViews widgets on the home screen to hide or whiten specific background nodes, with full rule export/import support.

### 5. Dock & Workstation Mode
- **Dock Geometry & Divider**: Tune Dock height, width, corner radius, icon spacing, and bottom offset, along with custom divider dimensions, position, color, and opacity.
- **Workstation Enhancements**: Customize Workstation Taskbar mode, floating overhang, icon vertical offset, independent Workstation desktop margins & page indicators, landscape/portrait Workstation All Apps margins, and unlock up to **6 split-screen** windows.

### 6. SystemUI & Third-Party App Glass
- **SystemUI**: Liquid Glass for the app top handle menu, Control Center / Notification Shade header gradient blur, and automatic gesture pill hiding on Home & Recents.
- **Security Center (Android 17 Ready)**: Liquid Glass for the sidebar (independent blur, tint, opacity, corner radius, and highlights) plus an opt-in switch for extra sidebar panels.
- **Wallpaper Flicker Fix**: Forces client composition for the launcher wallpaper in the `system` scope to reduce flicker and jitter during transitions.
- **Third-Party Apps**:
  - **Gboard**: Floating keyboard Liquid Glass with real-time backdrop sampling and auto-resize after handle drag.
  - **MIUI System Search**: Liquid Glass for the system search box.

### 7. Usability & Safety
- **Modern Settings UI**: Built with MIUIX Compose, featuring instant global search, dynamic/preset palettes, optional glass UI styling, JSON config import/export, and a live module log viewer.
- **Dynamic AOT Decoding & Auto Safe Mode**: Dynamically resolves critical launcher field offsets at runtime; includes a live Hook Health monitor and **automatic safe mode** (triggers if Launcher crashes 8 times within 20 seconds, bypassing all native hooks until manually exited).

### HyperOS 3 (OS3 — Use [`v2.7.9`](https://github.com/yu4032/LiquidDock/releases/tag/v2.7.9))

> **Note**: Starting from `v3.0+`, `main` focuses on HyperOS 4. HyperOS 3 users should install **[LiquidDock v2.7.9](https://github.com/yu4032/LiquidDock/releases/tag/v2.7.9)** (source preserved on [`archive/2.7.9`](https://github.com/yu4032/LiquidDock/tree/archive/2.7.9)).

- **Full-Component Liquid Glass**: Applies unified Liquid Glass across the Dock, icons, widgets, small/large folders, shortcut menus, dialogs, drag states, and system surfaces, with global inheritance or per-component overrides for blur, refraction, dispersion, highlights, outlines, and shadows.
- **Free Home Grid**: Supports **2–10 columns and 2–6 rows** in landscape with independent portrait layouts, removes rotation mapping and 2×1/2×2/4×2 placement restrictions, and adds 80%–120% home-icon scaling.
- **Dock & Behavior**: Customize size, spacing, corner radius, shadows, dividers, and resize animations; hide the device-interconnect entry or filter recent apps with a blacklist.
- **RemoteViews & Folder Details**: Node-level RemoteViews background hiding and precise tinting/whitening, true 2×2 large folders, and independent Liquid Glass backgrounds for expanded folders.
- **System Integration & Animations**: Hide the gesture pill, disable wallpaper zoom, and tune workspace fade-in and transition speeds.

> See [FEATURES.md](FEATURES.md) for the complete list of options and parameter details.

## Compatibility

| Item | Requirement / Scope | Verified Environment |
| --- | --- | --- |
| HyperOS | • **HyperOS 4 (`v3.0+`)**<br>• **HyperOS 3 (`3.0.307+`, use [`v2.7.9`](https://github.com/yu4032/LiquidDock/releases/tag/v2.7.9))** | `OS4.0.3.0.XAOCNXM` |
| Android | Android 13+ (`minSdk = 33`) | Android 17 (API `37`) |
| Architecture | `arm64-v8a` (16KB page-aligned) | `arm64-v8a` |
| System Launcher | • **OS4**: Flutter/Dart + Rust AOT<br>• **OS3 (v2.7.9)**: `release-4.50.x.x` | `RELEASE-8.01.02.8583` / `8602` / `9239` / `8.01.03.308` |
| Framework & Root | LSPosed (libxposed API 102) + Root (`su`) | LSPosed `v2.2.1` + Zygisk Next `1.5.3` |

## Quick Start

1. Download and install the latest APK from [GitHub Releases](https://github.com/yu4032/LiquidDock/releases).
2. Enable **LiquidDock4** in **LSPosed** and select the scopes you need:

| Scope | Purpose |
| --- | --- |
| `com.miui.home` | **Required**: Home grid, Dock, folders, widgets, Workstation mode, and glass materials |
| `system` | **Required**: Widget layout constraints and wallpaper flicker fix (reboot required on change) |
| `com.android.systemui` | Optional: Gesture pill hiding, app top handle menu glass, and header gradient blur |
| `com.miui.securitycenter` | Optional: Security Center sidebar glass |
| `com.google.android.inputmethod.latin` | Optional: Gboard floating keyboard glass |
| `com.android.quicksearchbox` | Optional: MIUI System Search glass |

3. Restart the selected scopes or reboot your device.
4. Open **LiquidDock4** to enable and customize features.

> **Tip**: After updating or clearing Launcher data, tap **Restart Launcher** in the app to re-sync native settings. If safe mode is triggered, you can exit it manually from the app.

## Building from Source

Build `libliquiddock4.so`, inject it into the APK, 16KB-align, and sign (`./gradlew assembleDebug` alone does not bundle the native library):

```bash
bash scripts/build_os4_apk.sh debug
```

## Documentation

- [FEATURES.md](FEATURES.md) — Full feature and settings reference
- [CHANGELOG.md](CHANGELOG.md) — Release history
- [CONTRIBUTING.md](CONTRIBUTING.md) — Development guidelines

## Credits

- [Compose Miuix](https://github.com/compose-miuix-ui/miuix) — MIUIX Compose UI components
- [PrismalAGSL](https://github.com/styropyr0/PrismalAGSL) / [Prismal](https://github.com/styropyr0/Prismal) — Liquid Glass UI components and optical model reference
- [LSPosed / libxposed](https://github.com/LSPosed/LSPosed) — Hooking framework and API
- [HyperCeiler](https://github.com/ReChronoRain/HyperCeiler) — HyperOS module development reference

## License

[GNU General Public License v3.0](LICENSE)
