# LiquidDock4

<p align="center">
  <a href="./README.md">简体中文</a> · <strong>English</strong>
</p>

<p align="center">
  <a href="https://github.com/yu4032/LiquidDock/actions/workflows/build.yml"><img alt="Build" src="https://github.com/yu4032/LiquidDock/actions/workflows/build.yml/badge.svg"></a>
  <a href="https://github.com/yu4032/LiquidDock/releases"><img alt="Release" src="https://img.shields.io/github/v/release/yu4032/LiquidDock"></a>
  <a href="./LICENSE"><img alt="License" src="https://img.shields.io/github/license/yu4032/LiquidDock"></a>
</p>

An LSPosed module for **HyperOS 4** and **HyperOS 3** tablets that brings Liquid Glass & Soft Glass materials together with flexible layout customization across the home screen, Dock, widgets, Workstation mode, and system surfaces.

- **HyperOS 4**: Download the latest [Release (`v3.0+`)](https://github.com/yu4032/LiquidDock/releases).
- **HyperOS 3**: Download **[Release v2.7.9](https://github.com/yu4032/LiquidDock/releases/tag/v2.7.9)** (branch [`archive/2.7.9`](https://github.com/yu4032/LiquidDock/tree/archive/2.7.9)).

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
- **Liquid Glass**: Full control over blur, thickness, refraction, dispersion, tint, highlights, caustics, edge reflections, strokes, and outer shadows — globally or individually for the **Dock, icons, widgets, and large folders**.
- **Native Soft Glass**: Customize the launcher's built-in Soft Glass edge band, thickness, refraction, reflection, blur, brightness, and lighting, with per-component overrides and **iOS continuous corners**.
- **Icon & Component Glass Details**: Live icon glass sizing and corner radius, downsampling, return fade-in, drag-state glass, and per-size large-folder glass background offsets.
- **Scoped Background Blur**: Independent background blur controls for Recents, expanded folders, All Apps, Workstation All Apps, and shortcut menus.

### 2. Free Home Grid & Icon Sizing
- **Free Home Grid**: Customize grid rows and columns with independent landscape and portrait margins, row gaps, split-screen horizontal offset, and page-indicator positioning.
- **Per-Surface Icon Scaling**: Independently scale icons for the workspace & All Apps, normal Dock, Workstation Dock, and small/large folders.

### 3. Large Folder Customization
- **Folder Styling & Swipe Paging**: Enable tablet large folders, **swipe horizontally directly on large folders to flip pages** (with slide-fade animation, exact glass-box clipping, and automatic passthrough in edit/drag mode), align folder footprint to icon sizes, toggle titles, and tune 4×2 preview insets.
- **Expanded Grid & Appearance**: Customize expanded folder rows and columns, plus per-size (**2×1 / 1×2 horizontal & vertical, 2×2, 4×2**) glass background expand/shrink offsets and independent corner radii.

### 4. Widget Enhancements
- **Widget-Only Forced Dark Mode**: Simulates dark mode exclusively for widgets (MAML, RemoteViews, RemoteCompose, and widget glass containers) while keeping the system and launcher in light mode.
- **Quick Widget Scaling**: Switch **1×1 ↔ 2×2**, **2×1 ↔ 4×2**, and **2×2 ↔ 4×4** directly from the long-press menu across system and third-party widgets while preserving circular widget corners.
- **Anti-Stretch Protection**: Prevent widgets from being distorted across custom grid aspect ratios.
- **Background Hiding & Whitening**: Scan active widgets on the home screen to hide unwanted background nodes or apply whitening, with rule export/import support.

### 5. Dock & Workstation Mode
- **Dock Geometry & Divider**: Customize height, width, corner radius, icon spacing, and bottom offset, plus divider size, position, color, and opacity.
- **Workstation Enhancements**: Customize Taskbar mode, floating overhang, icon vertical offset, independent Workstation desktop & All Apps margins, and unlock up to **6 split-screen** windows.

### 6. SystemUI & Third-Party App Glass
- **SystemUI**: Liquid Glass for the app top handle menu, Control Center / Notification Shade header gradient blur, and automatic gesture pill hiding on Home & Recents.
- **Security Center**: Liquid Glass for the sidebar (blur, tint, opacity, corner radius, and highlights) with an optional toggle for extra sidebar panels.
- **Wallpaper Flicker Fix**: Reduces wallpaper flicker and jitter during launcher animations and transitions.
- **Third-Party Apps**: Liquid Glass for **Gboard** floating keyboard (with real-time backdrop sampling and auto-resize after drag) and **MIUI System Search**.

### 7. Usability & Safety
- **Settings Experience**: Instant global search, theme palettes, optional glass UI styling, one-tap JSON config export/import, and a built-in log viewer.
- **Automatic Safe Mode**: Built-in status monitor that automatically enters safe mode if the launcher crashes repeatedly, keeping your home screen recoverable.

### HyperOS 3 (Use [`v2.7.9`](https://github.com/yu4032/LiquidDock/releases/tag/v2.7.9))

> HyperOS 3 users should install **[LiquidDock v2.7.9](https://github.com/yu4032/LiquidDock/releases/tag/v2.7.9)**.

- **Full-Component Liquid Glass**: Unified Liquid Glass across the Dock, icons, widgets, small/large folders, shortcut menus, dialogs, drag states, and system surfaces.
- **Free Home Grid**: Supports **2–10 columns and 2–6 rows** in landscape with independent portrait layouts, removes widget placement limits, and supports 80%–120% icon scaling.
- **Dock & Behavior**: Customize size, spacing, corner radius, shadows, dividers, and resize animations; hide the device-interconnect entry or filter recent apps with a blacklist.
- **Widget & Folder Details**: Widget background hiding and whitening, 2×2 large folders, and independent Liquid Glass backgrounds for expanded folders.
- **System Integration & Animations**: Hide the gesture pill, disable wallpaper zoom, and tune workspace fade-in and transition speeds.

## Compatibility

| Item | Supported Range |
| --- | --- |
| HyperOS | • **HyperOS 4**: Latest `v3.0+`<br>• **HyperOS 3 (`3.0.307+`)**: Use [`v2.7.9`](https://github.com/yu4032/LiquidDock/releases/tag/v2.7.9) |
| Android | Android 13 – Android 17 |
| Environment | LSPosed + Root |

## Quick Start

1. Download and install the matching APK from [GitHub Releases](https://github.com/yu4032/LiquidDock/releases).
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

> **Tip**: After updating or clearing Launcher data, tap **Restart Launcher** in the app to re-sync settings. If safe mode is triggered, you can exit it manually from the app.

## Building from Source

```bash
bash scripts/build_os4_apk.sh debug
```

## Credits

- [Compose Miuix](https://github.com/compose-miuix-ui/miuix) — MIUIX Compose UI components
- [PrismalAGSL](https://github.com/styropyr0/PrismalAGSL) / [Prismal](https://github.com/styropyr0/Prismal) — Liquid Glass UI components and optical model reference
- [LSPosed / libxposed](https://github.com/LSPosed/LSPosed) — Hooking framework and API
- [HyperCeiler](https://github.com/ReChronoRain/HyperCeiler) — HyperOS module development reference

## License

[GNU General Public License v3.0](LICENSE)
