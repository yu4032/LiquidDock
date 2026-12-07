# LiquidDock4

<p align="center">
  <strong>简体中文</strong> · <a href="./README_EN.md">English</a>
</p>

<p align="center">
  <a href="https://github.com/yu4032/LiquidDock/actions/workflows/build.yml"><img alt="Build" src="https://github.com/yu4032/LiquidDock/actions/workflows/build.yml/badge.svg"></a>
  <a href="https://github.com/yu4032/LiquidDock/releases"><img alt="Release" src="https://img.shields.io/github/v/release/yu4032/LiquidDock"></a>
  <a href="./LICENSE"><img alt="License" src="https://img.shields.io/github/license/yu4032/LiquidDock"></a>
</p>

面向 **HyperOS 4（Android 17）** 与 **HyperOS 3** 平板的 LSPosed 液态玻璃与桌面布局定制模块，为系统桌面、Dock、小组件、工作台及系统界面带来高度可定制的视觉与交互体验。

- **HyperOS 4（`v3.0+` / `main`）**：针对新一代 Flutter/Dart + Rust AOT 桌面提供原生层适配，并与独立进程 LSPosed Hook 协同工作。
- **HyperOS 3（请使用 [`v2.7.9`](https://github.com/yu4032/LiquidDock/releases/tag/v2.7.9)）**：面向旧版 Java 视图桌面（`com.miui.home release-4.50.x.x`），请前往 [Release v2.7.9](https://github.com/yu4032/LiquidDock/releases/tag/v2.7.9) 下载安装包，完整源码归档见 [`archive/2.7.9`](https://github.com/yu4032/LiquidDock/tree/archive/2.7.9) 分支。

<p align="center">
  <a href="https://github.com/user-attachments/assets/475380c6-9f2e-4bff-bf99-aa811aa4a414"><img width="3008" height="1880" alt="LiquidDock4 主屏效果预览" src="https://github.com/user-attachments/assets/475380c6-9f2e-4bff-bf99-aa811aa4a414" /></a>
</p>

<details>
<summary><strong>更多效果展示</strong></summary>

<table align="center">
<tr>
<td width="50%" align="center" valign="top">
<p><strong>快捷菜单</strong></p>
<a href="https://github.com/user-attachments/assets/4a8104b4-d4de-4319-b6d8-99b3d9603b20"><img width="300" alt="快捷菜单" src="https://github.com/user-attachments/assets/4a8104b4-d4de-4319-b6d8-99b3d9603b20" /></a>
</td>
<td width="50%" align="center" valign="top">
<p><strong>桌面对话框</strong></p>
<a href="https://github.com/user-attachments/assets/7b4a152b-bb7a-4b36-a8de-841ec0ea2618"><img width="300" alt="桌面对话框" src="https://github.com/user-attachments/assets/7b4a152b-bb7a-4b36-a8de-841ec0ea2618" /></a>
</td>
</tr>
<tr>
<td width="50%" align="center" valign="top">
<p><strong>安全中心侧边栏</strong></p>
<a href="https://github.com/user-attachments/assets/ec773cda-b8cf-4ac8-9a78-afce2437519c"><img height="280" alt="安全中心侧边栏" src="https://github.com/user-attachments/assets/ec773cda-b8cf-4ac8-9a78-afce2437519c" /></a>
</td>
<td width="50%" align="center" valign="top">
<p><strong>系统搜索</strong></p>
<a href="https://github.com/user-attachments/assets/41c5e987-bc6d-45d3-ac2f-c14b44d61057"><img width="300" alt="系统搜索" src="https://github.com/user-attachments/assets/41c5e987-bc6d-45d3-ac2f-c14b44d61057" /></a>
</td>
</tr>
</table>

<p align="center">
<strong>玻璃细节</strong><br />
<a href="https://github.com/user-attachments/assets/caf50253-187d-4dbe-acfb-08ebc70769c4"><img width="440" alt="玻璃细节" src="https://github.com/user-attachments/assets/caf50253-187d-4dbe-acfb-08ebc70769c4" /></a>
</p>

<p align="center">
<strong>应用顶部菜单</strong><br />
<a href="https://github.com/user-attachments/assets/9f39ca0c-3fd3-4cc4-ba6c-d8af01354788"><img width="640" alt="应用顶部菜单" src="https://github.com/user-attachments/assets/9f39ca0c-3fd3-4cc4-ba6c-d8af01354788" /></a>
</p>

<p align="center">
<strong>多任务操作按钮</strong><br />
<a href="https://github.com/user-attachments/assets/badcd56c-b013-4a12-a018-bc505ee943f2"><img width="640" alt="多任务操作按钮" src="https://github.com/user-attachments/assets/badcd56c-b013-4a12-a018-bc505ee943f2" /></a>
</p>

</details>

## 功能一览

### 1. 液态玻璃与原生柔光玻璃
- **液态玻璃（Prismal 光学材质）**：提供模糊、厚度、折射率、穹顶、位移、色散、底色、鲜艳度、方向高光、焦散、边缘反射、光学描边与外阴影等完整光学参数；支持全局基准，并为 **Dock、桌面图标、小组件、大文件夹** 提供独立材质覆写。
- **原生柔光玻璃**：支持直接调节系统桌面原生柔光玻璃的边缘带宽度、厚度、折射率、反射偏移、背景模糊、亮度曲线与光照强度，同样支持按组件独立覆盖。
- **图标与组件玻璃细节**：支持实时刷新图标玻璃尺寸与圆角、图标玻璃下采样优化、图标返回渐显、拖拽态玻璃材质，以及小组件深色内容适配。
- **背景模糊独立控制**：支持分别调节多任务、展开文件夹、所有应用、工作台所有应用与快捷菜单的背景模糊强度。

### 2. 自由桌面网格与图标尺寸
- **自由桌面网格**：自定义桌面网格行列数，支持横屏与竖屏独立的水平/上下边距、行间距、分屏水平偏移与页面指示器位置。
- **分场景图标缩放**：独立调节工作区与所有应用页图标大小、普通 Dock 图标大小、工作台 Dock 图标大小，以及大小文件夹内图标缩放。

### 3. 大文件夹定制
- **大文件夹样式**：支持开启桌面大文件夹、大文件夹与图标尺寸对齐、显示/隐藏标题、自定义 4×2 对称预览内边距。
- **展开网格与外观**：支持自定义文件夹展开后的行列数（兼容横屏 2 行无裁剪显示），并可分别调节大小文件夹的玻璃开关、独立材质与圆角。

### 4. 小组件增强与节点级清理
- **小组件自由缩放**：长按小组件菜单一键切换 **1×1 ↔ 2×2**、**2×1 ↔ 4×2** 与 **2×2 ↔ 4×4**（完整支持 AppWidget、MAML 与 RemoteViews，并自动保留圆形小组件圆角）。
- **防拉伸与布局微调**：支持防止小组件在不同网格比例下被异常拉伸。
- **节点级背景隐藏与白化**：可扫描当前桌面已挂载的 MAML 与 RemoteViews 小组件，按精确节点隐藏背景或进行白化适配，并支持隐藏规则的导出与导入备份。

### 5. Dock 栏与工作台（Workstation）
- **Dock 栏定制**：自定义 Dock 高度、宽度、圆角、图标间距与底部位置；支持自定义 Dock 分隔线的尺寸、位置、颜色与透明度。
- **工作台模式增强**：支持工作台任务栏模式、悬空边距、图标垂直偏移、工作台桌面独立横竖屏边距与指示器位置、工作台所有应用（All Apps）横竖屏独立边距，以及解锁最多 **6 个多分屏** 窗口。

### 6. 系统界面与第三方应用扩展
- **SystemUI**：应用顶部控制器菜单液态玻璃、控制中心/通知中心顶部渐变模糊调节、进入桌面或多任务时自动隐藏手势小白条。
- **安全中心（Android 17 适配）**：侧边栏液态玻璃（模糊、染色、透明度、圆角与高光独立可调），并提供「侧边栏扩展面板玻璃」独立开关。
- **系统壁纸修复**：在 `system` 作用域强制桌面壁纸客户端合成，缓解桌面动画过渡时的闪烁与抖动。
- **第三方应用**：
  - **Gboard**：悬浮键盘液态玻璃，支持实时背景采样与拖动后自动进入大小调整；
  - **MIUI 系统搜索**：系统搜索框液态玻璃。

### 7. 模块体验与安全机制
- **现代化设置界面**：基于 MIUIX Compose 构建，支持全局设置项实时搜索定位、动态/固定主题配色与设置界面自身液态玻璃效果、全量配置 JSON 导入/导出与实时模块日志查看。
- **动态符号解码与自动熔断**：关键偏移采用运行时动态 AOT 语义解码；内置 Hook 运行状态健康监控，并在 **20 秒内桌面连续崩溃 8 次时自动进入安全模式**，跳过全部原生 Hook 以确保桌面始终可恢复。

### HyperOS 3（OS3 · 请使用 [`v2.7.9`](https://github.com/yu4032/LiquidDock/releases/tag/v2.7.9)）

> **说明**：`v3.0+` 起主分支专注 HyperOS 4；HyperOS 3 用户请直接下载安装 **[LiquidDock v2.7.9](https://github.com/yu4032/LiquidDock/releases/tag/v2.7.9)**（源码位于 [`archive/2.7.9`](https://github.com/yu4032/LiquidDock/tree/archive/2.7.9) 分支）。

- **全组件液态玻璃**：为 Dock、图标、小组件、大小文件夹、长按快捷菜单、桌面弹窗、拖拽态及系统扩展界面提供统一液态玻璃效果，支持模糊、折射、色散、高光、描边与外阴影的全局继承或独立覆写。
- **自由桌面网格**：支持横屏 **2–10 列、2–6 行**（竖屏独立保存位置），取消旋转映射与 2×1/2×2/4×2 小组件放置限制，支持 80%–120% 桌面图标缩放。
- **Dock 与行为控制**：支持尺寸、间距、圆角、阴影、分隔线、尺寸变化动画，以及隐藏手机互联入口与 Dock 近期应用黑名单。
- **RemoteViews 与文件夹细节**：支持基于部件标题的 RemoteViews 背景隐藏与精确白化、真实 2×2 大文件夹占位及展开文件夹独立液态玻璃背景。
- **系统联动与动画**：支持手势小白条隐藏、禁用壁纸缩放、工作区渐显与自定义过渡速率。

> 更细粒度的参数说明请参阅 [FEATURES.md](FEATURES.md)。

## 兼容环境

| 项目 | 要求 / 支持范围 | 实测环境 |
| --- | --- | --- |
| HyperOS 版本 | • **HyperOS 4（`v3.0+`）**<br>• **HyperOS 3（`3.0.307+`，请使用 [`v2.7.9`](https://github.com/yu4032/LiquidDock/releases/tag/v2.7.9)）** | `OS4.0.3.0.XAOCNXM` |
| Android 版本 | Android 13+（`minSdk = 33`） | Android 17（API `37`） |
| 架构 | `arm64-v8a`（16KB 页面对齐） | `arm64-v8a` |
| 系统桌面 | • **OS4**：Flutter/Dart + Rust AOT 桌面<br>• **OS3（v2.7.9）**：`release-4.50.x.x` | `RELEASE-8.01.02.8583` / `8602` / `9239` / `8.01.03.308` |
| 框架与权限 | 支持 libxposed API 102 的 LSPosed + Root（`su`） | LSPosed `v2.2.1` + Zygisk Next `1.5.3` |

## 快速开始

1. 从 [GitHub Releases](https://github.com/yu4032/LiquidDock/releases) 下载并安装最新 APK。
2. 在 **LSPosed** 中启用 **LiquidDock4**，并按需勾选作用域：

| 作用域 | 说明 |
| --- | --- |
| `com.miui.home` | **必选**：桌面网格、Dock、大文件夹、小组件、工作台与玻璃材质 |
| `system` | **必选**：小组件布局约束与壁纸防闪烁（变更后需重启设备） |
| `com.android.systemui` | 可选：手势小白条、应用顶部菜单玻璃、控制中心顶部模糊 |
| `com.miui.securitycenter` | 可选：安全中心侧边栏玻璃 |
| `com.google.android.inputmethod.latin` | 可选：Gboard 悬浮键盘玻璃 |
| `com.android.quicksearchbox` | 可选：MIUI 系统搜索框玻璃 |

3. 重启对应作用域或重启设备。
4. 打开 **LiquidDock4** 按需开启功能并调整参数。

> **提示**：更新或清空过桌面数据后，建议在模块内点击「重启系统桌面」以重新同步配置；若触发安全模式，可在模块内手动退出。

## 本地构建

需先编译 `libliquiddock4.so` 再注入 APK、进行 16KB 对齐并签名（仅运行 `./gradlew assembleDebug` 不会包含 Native 库）：

```bash
bash scripts/build_os4_apk.sh debug
```

## 相关文档

- [FEATURES.md](FEATURES.md) — 完整功能与参数说明
- [CHANGELOG.md](CHANGELOG.md) — 版本更新日志
- [CONTRIBUTING.md](CONTRIBUTING.md) — 参与贡献与开发约定

## 致谢

- [Compose Miuix](https://github.com/compose-miuix-ui/miuix) — MIUIX Compose 界面框架
- [PrismalAGSL](https://github.com/styropyr0/PrismalAGSL) / [Prismal](https://github.com/styropyr0/Prismal) — 液态玻璃组件与光学模型参考
- [LSPosed / libxposed](https://github.com/LSPosed/LSPosed) — Hook 框架与 API
- [HyperCeiler](https://github.com/ReChronoRain/HyperCeiler) — HyperOS 模块开发参考

## License

[GNU General Public License v3.0](LICENSE)
