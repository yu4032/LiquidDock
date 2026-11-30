# OS4 SystemUI 玻璃链路取证

设备：红米 K Pad（turner），OS 4.0.3.0.XAOCNXM / Android 17
取证文件：

| 文件 | 版本 | 大小 | sha256 |
|---|---|---|---|
| `MiuiSystemUI.apk` | 17.03.260226.r | 52,391,611 B | `8113a3b4…396d` |
| `MIUISystemUIPlugin.apk` | 18.3.2.67.0 | — | — |
| `framework.jar` | 随系统 | — | — |

工具：`dexsql`（SQL 查询 + smali 反编译）、`aapt2`（资源表）。

---

## 1. 通知卡片的柔光玻璃

调用链：

```
NotificationRowGlassEffect.apply
  └─ NotificationRowBlurEffect.apply
       ├─ 安装 mBackground（NotificationBackgroundView.mBackground）
       ├─ setMiViewBlurMode(1)
       └─ MiGlassCompat.setMiGlassCompat(backgroundNormal, R.array.notification_glass_params)
          + MiGlassCompat.setMiViewMaterialTypeCompat(1, view)
```

相关类（classes.dex，`com.android.systemui.statusbar.notification.style.vieweffect`）：

- `NotificationRowGlassEffect`
- `NotificationRowGlassFullAodEffect`
- `NotificationRowGlassOnKeyguardEffect`
- `NotificationRowGlassOnKeyguardLightWallPaperEffect`
- `NotificationRowBlurEffect` / `NotificationRowBlurOnKeyguardEffect`
- `FlipRowGlassEffect`

`MiGlassCompat`（`com.miui.systemui.util`）是纯反射包装：

| 方法 | 目标 |
|---|---|
| `setMiGlassCompat(View, float[])` | `View.setMiGlass(float[])` |
| `setMiGlassBlurRadius(View, int, int)` | `View.setMiGlassBlurRadius(int, int)`（smallBlurRadius / bigBlurRadius） |
| `setMiGlassSdfMaxSizeCompat(View, float, float)` | `View.setMiGlassSdfMaxSize(float, float)` |
| `setMiViewMaterialTypeCompat(int, View)` | `View.setMiViewMaterialType(int)`，type 1 = 玻璃材质 |

`framework.jar` 中对应方法：`View.setMiGlass([F)`、`View.setMiViewMaterialType(I)`、
`View.setMiGlassBlurRadius(II)`、`View.setMiGlassSdfMaxSize(FF)`。

## 2. 玻璃参数：42 个 float

`setMiGlass` 的参数数组来自资源，46 个变体按场景区分。实测值：

```
notification_glass_params_normal      0.67,0.16,0.09,0.0,0.24,1.4,-0.02,0.30,0.6,1.0,
                                      0.03,1.0,1.0,1.0,0.10,0.2,0.3,1.0,1.0,72.0,
                                      3.8,80.0,800.0,1.2,1.0,-0.4,0.6,-0.8,1.4,0.7,
                                      0.8,1.15,4.0,2.0,0,0,0,0,0,0,0,0

notification_glass_params_full_aod    0.9,0.7,0.4,0.2,0.34,1.2,0.0,0.4,0.6,1.0,
                                      0.02,1.0,1.0,1.0,0.10,0.26,0.3,1.8,1.0,72.0,
                                      3.8,80.0,1000.0,1.0,0.8,-0.4,0.6,-0.8,1.1,0.6,
                                      0.8,1.15,3.0,0.0,...

notification_glass_params_on_keyguard 0.0,2.0,0.3,0.4,0.15,1.4,0.08,0.2,0.6,1.0,
                                      0.03,1.0,1.0,1.0,0.15,0.15,0.4,1.2,1.0,72.0,
                                      3.8,80.0,1000.0,1.0,0.8,-0.4,0.6,-0.8,1.3,0.6,
                                      0.8,1.15,3.0,2.4,...

focus_notification_glass_params_normal 0.6,0.22,0.24,0.0,0.2,1.8,0.1,0.3,0.6,1.0,
                                      0.02,0.06,0.06,0.06,0.70,0.2,0.3,1.0,1.0,72.0,
                                      3.8,80.0,1200.0,1.4,1.2,-0.4,0.6,-0.8,1.3,0.9,
                                      1.4,1.15,3.0,4.0,0,...
```

跨变体对比得到的槽位候选（用于把 Prismal 参数投影进原生材质）：

| 槽位 | 普通 | AOD | 锁屏 | 聚焦 | 候选语义 |
|---|---|---|---|---|---|
| `[10..13]` | 0.03,1,1,1 | 0.02,1,1,1 | 0.03,1,1,1 | 0.02,0.06,0.06,0.06 | 边缘/折射衰减或粗糙度 |
| `[19]` | 72.0 | 72.0 | 72.0 | 72.0 | 恒定：模糊尺度类 |
| `[20..22]` | 3.8,80,800 | 3.8,80,1000 | 3.8,80,1000 | 3.8,80,1200 | 边缘光长度/厚度，末位随场景变化 |
| `[14],[15],[23]` | 0.10,0.2,1.2 | 0.10,0.26,1.0 | 0.15,0.15,1.0 | 0.70,0.2,1.4 | 高光强度、透明度 |
| `[28..34]` | 1.4,0.7,0.8,1.15,4.0,2.0 | 1.1,0.6,0.8,1.15,3.0,0 | 1.3,0.6,0.8,1.15,3.0,2.4 | 1.3,0.9,1.4,1.15,3.0,4.0 | 色散/菲涅尔/高光形态 |

## 3. 通知栈的 PassBlur（模糊结果投递）

`framework.jar` 相关符号：

```
SurfaceControl.Transaction#SetPassBlurSurface(SurfaceControl, Surface)
SurfaceControl.Transaction#setUpdateTextureFlag(SurfaceControl, boolean, float)
SurfaceControl.Transaction#setMiPassBlurEnhanceFlag(...)
SurfaceControl.Transaction#setMiBlurWinExc(SurfaceControl, String[])
View#setPassWindowBlurEnabled(boolean)      // 投递门控
View#getPassWindowBlurEnabled()
View#setMiBackgroundBlurMode(int)
View#setMiBackgroundBlurRadius(int)
View#setMiViewBlurMode(int)
View#setMiBackgroundBlurScaleRatio(float)
```

MIUI 侧唯一调用点（`com.miui.systemui.shade.blur`）：

```
ShadeBlendBlurControllerImpl$BlurProvider.setPassBlur(boolean)
    → View.setPassWindowBlurEnabled(boolean)
    → updateSlowdownBlurFlag(...)
BlurProvider.setBlurRatio(float)   → View.setMiBackgroundBlurRadius(int)
                                  → View.setMiBackgroundBlurScaleRatio(float)
BlurProvider.setEnabled(boolean)   → View.setMiBackgroundBlurMode(int)
BlurProvider.applyGlassBlurBlurRatio() → View.setMiGlassBlurRadius(int, int)
```

即：通知栈的柔光玻璃是 **SF 侧对窗口图层做模糊**，java 层只写视图属性；`SetPassBlurSurface` 只是把这个模糊结果额外投递到一块 `Surface`。

## 4. 投递出帧的实测条件

只做 `SetPassBlurSurface(root, producerSurface)` + `setUpdateTextureFlag(root, true, scale)` 时，
producer 绑定成功但**零帧**。加上完整原生材质路径后立刻出帧：

```
passWindowBlur=true ok=true state=true
frame callback #1
frame callback #2
frame callback #3
```

完整路径 = `setPassWindowBlurEnabled(true)` + `setMiBackgroundBlurMode(1)` +
`setMiBackgroundBlurRadius(px)` + `setMiViewBlurMode(1)`，与 handle-menu 玻璃所用的一致
（`MiBlurBridge.applyPassWindowBlur`）。

补充事实：

- `SurfaceControl` 端点是按窗口建立的，`surfaceSequenceId` 在通知栈展开时会 +1，但绑定仍然有效；按序号变化解绑重绑会丢帧。
- 关闭投递门控（`setPassWindowBlurEnabled(false)`）会立刻停止出帧。
- 出帧后把 `setMiBackgroundBlurRadius` 归零，可以在保留投递的同时隐藏原生模糊合成（handle-menu 的做法）。

## 5. 资源定位

```
aapt2 dump resources MiuiSystemUI.apk | grep glass_params
  array/notification_glass_params_{normal,full_aod,on_keyguard}
  array/focus_notification_glass_params_{normal,full_aod,on_keyguard}
  array/notification_glass_params 0x7f03…     size=42
```

## 6. 接入成功后的时序（实测）

```
notif glass hooks installed, ready=false
passblur endpoint valid=true surf=3008x1880 buf=1880x3008 rot=1 seq=1 layer=…
notif glass layer host=NotificationShadeWindowView 3008x1880 @overlay=0,0
notif glass producer bound layer=… seq=1
notif glass passWindowBlur=true ok=true state=true
notif glass first frame 3008x1880 nodes=1
notif glass took over 4 card(s)
notif glass frames=241 → 481 → 721 → …
```

关键顺序：绑定 producer → 打开 pass-window 门控（出帧的前提）→ 几何节点独立于背景接管先登记 →
首帧 present → 卡片交出背景。任一环节倒置都会停在「绑定成功但零帧」或「透明无玻璃」。

## 7. 最终方案：只换参数，不换渲染

不做叠加层、不建容器、不做额外合成。SystemUI 把玻璃参数交给
`MiGlassCompat.setMiGlassCompat(View, float[])` → `View.setMiGlass(float[])`，
由系统渲染器出图（见第 1、2 节）。接管点只有一个：

```
hook MiGlassCompat.setMiGlassCompat(View, float[])
    → 参数数组替换为 Prismal 预设（42 个 float）
```

因此玻璃的层级、裁剪、滚动、缩放、AOD/锁屏变体、控制中心，全部保持原生行为；
进程内没有额外的 View、EGL 上下文或 framebuffer。

预设由 `notification_glass_params_normal` 派生，只改这几段：

| 槽位 | 基线 | Prismal 预设 | 目标 |
|---|---|---|---|
| `[0]` | 0.67 | 0.30（strength 0.6） | 底色更通透 |
| `[10..13]` | 0.03,1,1,1 | 0.16,1.5,1.5,1.5 | 边缘折射更强 |
| `[14],[15],[23]` | 0.10,0.2,1.2 | 0.20,0.26,1.35 | 高光更强 |
| `[20..22]` | 3.8,80,800 | 4.6,110,900 | 边缘光更长更细 |
| `[28..34]` | 1.4,0.7,0.8,1.15,4.0,2.0 | 1.9,0.95,1.15,1.2,5.0,2.6 | 色散/菲涅尔更强 |

实测：

```
native glass param hook installed
native glass params applied #1 / #2 / #3
```

## 8. 逐卡片 Prismal（当前实现）

原生玻璃画在 `NotificationBackgroundView` 自己的背景层。所以 Prismal 也放在同一处：

```
NotificationBackgroundView (FrameLayout)
  └─ [0] SystemUiNotificationGlassView (TextureView, MATCH_PARENT)   ← Prismal 输出
```

与桌面 `Miuix307ZeroCopyRenderer.install(host.addView(gpuBackdrop))` 同构。原生材质被剥掉
（`setMiGlass(null)` + `setMiViewMaterialType(0)` + `setMiViewBlurMode(0)`），全系统只剩这一层玻璃。

合成：一张窗口尺寸的玻璃 framebuffer，逐卡片用 `uCropRect` 裁出自己的区域贴到卡片 surface。
着色器语义是关键：

```glsl
vec2 uv = uCropRect.xy + vUv * uCropRect.zw;   // xy = 偏移, zw = 尺寸
```

即 `uCropRect = (x/W, (H-y-h)/H, w/W, h/H)`。GL 的 v 轴向上、屏幕 y 向下，纵向必须翻转；
写成 `(left, top, right, bottom)` 会整块错位。

实测：`card output 1407x193 total=10 / frames=1681 nodes=7 outputs=10`。

## 9. 原生玻璃实际怎么画（反编译）

`View.setMiGlass(float[])` 只是把参数送进 RenderNode：

```
View.setMiGlass(float[] params)
  ├─ ViewRootImpl.getSupportedBionicMaterial()   // 不支持直接 return
  └─ mRenderNode.setMiGlass(float[] params)      // HWUI RenderNode（native）
View.setMiGlassBlurRadius(int, int)
  └─ mRenderNode.setMiGlassBlurRadius(int, int)
```

也就是说：原生柔光玻璃是 **HWUI 在渲染这一层时做的材质**，它的背景输入是**窗口自己的
background blur**（SF 侧模糊层，`View.setPassWindowBlurEnabled(true)` 决定是否把这张模糊
内容交给应用侧消费）。这条输入的几个性质决定了实现方式：

1. **实时**：每次合成都是当前背景模糊，不依赖应用侧快照；
2. **跟随窗口变换**：窗口在最近任务里被缩放，模糊内容同步缩放，不需要应用换算；
3. **投递门控**：`setPassWindowBlurEnabled(true)` 之后 `SetPassBlurSurface` 的 producer 才有帧。

所以正确做法不是另建背景源，而是复用同一条输入，只在“画玻璃”这一步换成 Prismal：

| 原生 | 本实现 |
|---|---|
| SF 背景模糊层 | 同一个 PassBlur producer（`Miuix307PassBlurBridge.bind`） |
| RenderNode 内绘制玻璃材质 | PrismalRenderer 画到自有 framebuffer |
| 由窗口变换自动缩放 | 卡片矩形取**根视图坐标**（`getLocationInWindow`），缩放交给视图树 |
| `setMiGlassBlurRadius` | 不动；窗口模糊保持开启，producer 才持续有帧 |

之前两个错误正好违背这三点：用 `getLocationOnScreen` 屏幕坐标去采整窗背景（进最近任务
窗口缩放后，玻璃里就是一张被放大的旧图），以及首帧后把窗口模糊半径设成 0（等于掐断了
原生玻璃自己用的那条输入，背景不再更新，移动时抖动）。
