# LiquidDock OS4 TODO

## 1. HyperOS 4 横屏预旋转下 `ComposeTextures` 采样 `snap` 旋转 90° 的引擎缺陷

- **现象**：平板横屏（逻辑 `3008×1880`，Vulkan 预旋转缓冲 `1880×3008`）下，当桌面小组件（原版 `DlGlassImageFilter::pass_blur_rate == 0`）被强制改为 `pass_blur_rate = -1` 以绕过 `0.25x` 共享缓存时，`Canvas::AcquireGlassBlurTextures` 会额外回读当前 `EntityPass` 渲染目标 `snap`（`1880×3008`）并传入 `MiHyperMaterialEngine::ComposeTextures`。
- **根因**：
  - `ComposeTextures`（`libhyper_os_flutter.so`）采样实时壁纸 `wp`（`PassBlurState::ConsumePendingAHB`，`470×752`）的 UV 方向正确（0°），但采样 `snap`（`InlinePassContext::GetTexture()`，`1880×3008`）的 UV 在横屏预旋转场景下存在 **90° 转置（`x <-> y`）**。
  - 任何绘制顺序晚于其他组件、且其在 `1880×3008` 缓冲空间的 `(x_buf, y_buf)` 与前面组件转置后 `(y_buf, x_buf)` 重叠的区域（典型即首页左上角堆叠小组件）都会直接采样到旋转 90° 的其他桌面图标/小组件（无论静止还是开关文件夹缩放动画期间）。
  - 原版 HyperOS 4 未暴露此缺陷是因为桌面组件 `pass_blur_rate == 0`，原版 `AcquireGlassBlurTextures` 在 `pass_blur_rate == 0 && wp != NULL` 时直接跳过 `EndPass()` 令 `snap = NULL`。
- **当前处理**：
  - 保留完整实时 `snap` 采样（保证拖动文件夹/小组件时实时折射下方内容不失效），保留大文件夹首帧 vtable 学习修复与无二次下采样（`s0 = 1.0`），暂不做 `snap = NULL` 屏蔽。
- **后续根治方向**：
  - 反汇编 `MiComposeTexturesFragmentShader` / `ComposeTextures::$_1` 的 `ComposeInfo` UBO 矩阵计算，定位为何横屏预旋转下堆叠小组件采样 `snap` 时出现 90° UV 转置，而拖动文件夹时却能正常显示下方内容，从 UBO/坐标层面直接根治。

## 2. 放大后的 1×1→2×2 MAML 小组件内层圆角过大（先裁剪后放大）

- **现象**：平板横屏 `8×4` 下，将 `1×1` MAML 小组件（如第二页天气 `201478bf-213d-4885-a457-38ca9fff4270/widget_2x2`，`_id=198`）放大为 `2×2`（`576×575px / 204.8dp`）后，外层玻璃边框圆角为配置值 `20.0dp`（`56.0px`），但内层紫色卡片仍呈现约 `32.0dp`（`90.0px`）的圆形裁剪，导致四角与外层玻璃边框之间出现明显白边间隙；实测调整 `2×2` 小组件圆角配置对内层该圆角不生效。
- **已排除路径**：
  - 原包与 shadow 包内 `bg_1.png` / `bg_2.png` 均为 `440×440` 不透明直角图，`manifest.xml` 无圆角/遮罩定义（仅有 `disableCutRoundCorner="false"`）。
  - 拦截 `MamlWidgetGetxController.computeRoundedCornersRadius`（覆盖 `_pushWidgetRadius` 与 `MamlWidgetContainer._mamlWidget` 两处调用）返回折半值 `10.0dp` 乃至 `0.0dp`，内层紫色圆角均无任何像素变化（始终为 `d = 27px / R ≈ 90px`）。
  - `_NativeSceneBuilder.pushClipRRect` 对该区域无命中；`librust_maml_sdk.so` 的 `set_clip_rrect_callback` 仅服务于 MAML XML 元素自身的 `cornerRadiusX/Y`。
- **当前处理**：
  - 已全部回退放大圆角适配相关 hook 与临时诊断代码，恢复到研究圆角问题前的状态。
- **后续根治方向**：
  - 跟踪 `ClipContext.clipRRectAndPaint` / `clipRSuperellipseAndPaint` / `Canvas::ClipGeometry` 与 `_RustMamlPainter.paint` 缩放顺序，定位实际施加 `~32dp`（即 `1×1` 原圆角经等比放大）裁剪的渲染节点，改为“先放大、后按目标圆角裁剪”。
