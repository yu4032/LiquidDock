# LiquidDock4

<p align="center">
  <strong>简体中文</strong> · <a href="./README_EN.md">English</a>
</p>

<p align="center">
  <a href="https://github.com/yu4032/LiquidDock/actions/workflows/build.yml"><img alt="Build" src="https://github.com/yu4032/LiquidDock/actions/workflows/build.yml/badge.svg"></a>
  <a href="https://github.com/yu4032/LiquidDock/releases"><img alt="Release" src="https://img.shields.io/github/v/release/yu4032/LiquidDock"></a>
  <a href="./LICENSE"><img alt="License" src="https://img.shields.io/github/license/yu4032/LiquidDock"></a>
</p>

面向 **HyperOS 4** 与 **HyperOS 3** 平板的 LSPosed 液态玻璃与桌面布局定制模块，为系统桌面、Dock、小组件、工作台及系统界面带来更自由的视觉与交互体验。

- **HyperOS 4**：请下载最新 [Release（`v3.0+`）](https://github.com/yu4032/LiquidDock/releases)。
- **HyperOS 3**：请下载 **[Release v2.7.9](https://github.com/yu4032/LiquidDock/releases/tag/v2.7.9)**（对应分支 [`archive/2.7.9`](https://github.com/yu4032/LiquidDock/tree/archive/2.7.9)）。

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
- **液态玻璃**：支持模糊、厚度、折射、色散、底色、高光、焦散、边缘反射、光学描边与外阴影等完整光学参数；可全局生效，也可为 **Dock、桌面图标、小组件、大文件夹** 单独定制。
- **原生柔光玻璃**：直接调节系统桌面原生柔光玻璃的边缘带宽度、厚度、折射、反射、模糊、亮度与光照强度，同样支持按组件独立覆盖与 **iOS 风格连续圆角**。
- **图标与组件玻璃细节**：实时调节图标玻璃尺寸与圆角，支持下采样优化、图标返回渐显、拖拽态玻璃材质及分尺寸大文件夹玻璃背景偏移。
- **背景模糊调节**：分别控制多任务、展开文件夹、所有应用、工作台所有应用与快捷菜单的背景模糊强度。

### 2. 自由桌面网格与图标尺寸
- **自由桌面网格**：自定义网格行列数，支持横屏与竖屏独立的水平/上下边距、行间距、分屏水平偏移与页面指示器位置。
- **分场景图标缩放**：分别调节工作区与所有应用页、普通 Dock、工作台 Dock 及大小文件夹内的图标尺寸。

### 3. 大文件夹定制
- **大文件夹样式与翻页**：支持开启桌面大文件夹、**桌面直接横向滑动翻页**（含平移渐隐渐显与精准裁剪，长按编辑自动放行）、对齐图标尺寸、控制标题显隐与 4×2 预览内边距。
- **展开网格与外观**：自定义文件夹展开后的行列数，支持 **2×1 / 1×2（水平与垂直）、2×2、4×2** 分尺寸玻璃背景扩展/收缩与独立圆角。

### 4. 小组件增强
- **小组件独立强制深色模式**：仅对小组件自身模拟深色模式（覆盖 MAML、RemoteViews、RemoteCompose 与小组件玻璃背景），不影响系统与桌面浅色外观。
- **小组件自由缩放**：在长按菜单一键切换 **1×1 ↔ 2×2**、**2×1 ↔ 4×2** 与 **2×2 ↔ 4×4**，支持系统与第三方小组件。
- **防拉伸保护**：防止小组件在自定义网格比例下被异常拉伸。
- **背景隐藏与白化**：扫描当前桌面小组件，按精确节点隐藏不需要的背景或进行白化适配，支持规则导入与导出。

### 5. Dock 栏与工作台
- **Dock 栏定制**：自定义高度、宽度、圆角、图标间距与底部位置；支持自定义分隔线的尺寸、位置、颜色与透明度。
- **工作台增强**：支持任务栏模式、悬空边距、图标垂直偏移、工作台桌面独立横竖屏边距、所有应用横竖屏边距，以及解锁最多 **6 个多分屏** 窗口。

### 6. 系统界面与第三方应用扩展
- **SystemUI**：应用顶部菜单液态玻璃、控制中心/通知中心顶部渐变模糊、桌面/多任务自动隐藏手势小白条。
- **安全中心**：侧边栏液态玻璃（模糊、染色、透明度、圆角与高光独立可调），并提供扩展面板玻璃开关。
- **壁纸防闪烁**：缓解超高分辨率壁纸闪烁和抖动。需要 Hook system。
- **第三方应用**：支持 **Gboard** 悬浮键盘液态玻璃（含实时背景采样与拖动后自动调整大小）与 **MIUI 系统搜索框** 液态玻璃。

### 7. 便捷设置与安全保护
- **设置体验**：支持全局设置项实时搜索、主题配色与设置页液态玻璃效果、配置一键导入/导出及模块日志查看。
- **自动安全模式**：内置状态监控；桌面短时间内连续崩溃时自动熔断进入安全模式，保证桌面始终可恢复。

### HyperOS 3（请使用 [`v2.7.9`](https://github.com/yu4032/LiquidDock/releases/tag/v2.7.9)）

> HyperOS 3 用户请直接下载安装 **[LiquidDock v2.7.9](https://github.com/yu4032/LiquidDock/releases/tag/v2.7.9)**。

- **全组件液态玻璃**：为 Dock、图标、小组件、大小文件夹、长按快捷菜单、桌面弹窗、拖拽态及系统扩展界面提供统一液态玻璃效果。
- **自由桌面网格**：支持横屏 **2–10 列、2–6 行**（竖屏独立保存位置），取消小组件放置限制，支持 80%–120% 图标缩放。
- **Dock 与行为控制**：支持尺寸、间距、圆角、阴影、分隔线、尺寸变化动画，以及隐藏手机互联入口与 Dock 近期应用黑名单。
- **小组件与文件夹细节**：支持小组件背景隐藏与精确白化、2×2 大文件夹及展开文件夹独立液态玻璃背景。
- **系统联动与动画**：支持手势小白条隐藏、禁用壁纸缩放、工作区渐显与自定义过渡速率。

## 兼容环境

| 项目 | 支持范围 |
| --- | --- |
| HyperOS 版本 | • **HyperOS 4**：使用最新 `v3.0+`<br>• **HyperOS 3（3.0.307+）**：请使用 [`v2.7.9`](https://github.com/yu4032/LiquidDock/releases/tag/v2.7.9) |
| Android 版本 | Android 13 – Android 17 |
| 运行环境 | LSPosed + Root |

## 快速开始

1. 从 [GitHub Releases](https://github.com/yu4032/LiquidDock/releases) 下载并安装对应版本的 APK。
2. 在 **LSPosed** 中启用 **LiquidDock4**，按需勾选作用域：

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

> **提示**：更新或清空桌面数据后，建议在模块内点击「重启系统桌面」同步配置；若触发安全模式，可在模块内手动退出。

## 本地构建

```bash
bash scripts/build_os4_apk.sh debug
```

## 致谢

- [Compose Miuix](https://github.com/compose-miuix-ui/miuix) — MIUIX Compose 界面框架
- [PrismalAGSL](https://github.com/styropyr0/PrismalAGSL) / [Prismal](https://github.com/styropyr0/Prismal) — 液态玻璃组件与光学模型参考
- [LSPosed / libxposed](https://github.com/LSPosed/LSPosed) — Hook 框架与 API
- [HyperCeiler](https://github.com/ReChronoRain/HyperCeiler) — HyperOS 模块开发参考

## License

[GNU General Public License v3.0](LICENSE)
