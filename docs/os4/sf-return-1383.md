# Icon glass: 8.01.03.1383 return source

This adapter observes, but never controls, SurfaceFlinger. It supplies real return progress to a
separately verified renderer. Normalized width progress is (startW-currentW)/(startW-endW).
Only the final 10% contributes alpha, using smoothstep. This does not insert a shader into the
vendor's separate icon bitmap layer, force a local Flutter flight, or claim a device visual pass.

* Exact libapp.so SHA-256 and mapped bodies must match the install table. Unknown, partial, or
  absent paths never publish a flight. A disabled material switch branches through the original
  callbacks; toggling cold-to-hot does not reconstruct a return already in progress.
* At the unique 0x19620e4 call, _initRenderStrategy's frame[-8] is the Folme driver (x1 at entry).
  The +0x97 enum matches the exact instance used by _checkAndNotifyBackHome (PP+0x2b608);
  startPop saves its current _getItemInfo result at frame[-0x1a0] and passes it as x6 into
  _initStrategy (LR 0x1f882c0); the latter retains it at frame[-0x38] through its call to
  _initRenderStrategy (LR 0x1b9eab4). Both frame copies must agree. We do not use driver+0xc7:
  startPop writes it only **after** strategy selection. Accept only an ordinary app in
  the workspace (type 0, 1x1, container -100, positive item ID), never the claim alone.
* _postTimeout, when called at 0x1f280ec after the start result has been accepted, supplies the
  live SfAnim receiver. +0x0f is the actual native session ID. Its caller frame[-0x60] is the
  SfAnimParam retained by the Dart function across native start. The older frame must return
  to 0x1966740 in SfWindowAnimImplementor.animTo. The next caller must be either:
  - 0x196398c in tryStartSf (delegate in frame[-8]), or
  - 0x1f25550 in the async prepare continuation (captured context in frame[-0x138],
    delegate at context+0x0f, as in the calls to _awaitIconsDrawn and _discardStalePrepareIfNeeded).
  Read the current delegate's +0x3b owner Smi and require the same recent qualified claim and
  display generation. Only scalars survive the callback; no Dart pointer survives a safepoint.
* SfAnimParamsBuilder.build writes the four SfAnimSingleParam references at +0xf/+0x13/+0x17/+0x1b.
  _single forwards its two doubles as +7/+0xf. These are center X/Y, width, height in display pixels
  **after** the builder's rotation conversion. The type stored at +0x8f must be 2, not open 1.
  Only near-fullscreen sources and an onscreen square destination are admitted by the renderer.
  Framework screen size was zero throughout the device log after the original fix, so a verified
  source can now retain pending geometry with a known rotation but unavailable dimensions.
  That does not authorize fading: each root render must attest its actual texture extent and
  verify full logical viewport coverage by the exact identity or admitted Vulkan pre-rotation transform,
  and validate the fullscreen start and onscreen end in logical display pixels.
  No previous render dimensions are cached, and no guessed source dimensions are substituted.
* AnimStatusParam.fromFrb is observed only from the accepted branch of _handleParamsEvent (return
  address 0x196b5c8). That caller's frame[-8] is the current SfAnim receiver; its session ID
  must match. Only raw center X/Y and width/height from +0x13/+0x23/+0x33/+0x43 are consumed.
  The adapter does not infer a start, end, or direction from monotonicity of the callback stream.
* A replacement start, adjustment, cancel request or matching terminal state invalidates the
  publication. The renderer must independently match the display, actual icon bounds and kind;
  geometry older than 50ms is unavailable. Age only rejects stale input, never drives alpha.

The host suite covers the open/return width series seen on device and builds synthetic, bounded
Dart stacks for both ownership paths. These checks do not prove the destination is drawn by Flutter
before SurfaceFlinger releases its icon layer.

## Root texture extent (1383)

The exact RenderToTarget body (0xc621dc) at 0xc62268..0xc62288 checks the color attachment
present byte at target+0x38, loads its texture at target+0 and calls vtable+0x28. TextureGLES
and TextureVK share the attested GetSize leaf at 0xdb2860 (ldp x8,x1,[x0,#0x20]; mov x0,x8;
ret), so the adapter verifies the live function pointer and copies those two int64 dimensions
from the in-flight texture. It never calls an arbitrary vtable function. The three full
GPUSurfaceGL/Vulkan AcquireFrame callback bodies are attested, not just their BL instructions.
When the root matrix is identity the viewport must equal the texture extent. Vulkan's verified
pre-rotation callback may instead use an orthogonal quarter-turn. It must cover the complete
texture exactly, including the correct swapped extents and translation. If the framework provides
a size, it must agree with the logical viewport rather than the pre-rotated texture. The same launcher rotation publication must still be
current at UBO application. A missing or partial root texture never authorizes a fade.

When diagnostic logging is enabled, bounded process-lifetime stage breadcrumbs distinguish
claim direction/stack/model rejection, start ownership/config/session rejection, first accepted
actual rect, explicit termination and root texture/viewport/fresh-return rejection. They contain
no item names, IDs, heap addresses or per-frame coordinates; repeated root rejects of the same
reason are suppressed. The source still observes only real vendor callbacks; diagnostic logging
does not modify any eligibility, geometry, progress or SF behavior.


## Vulkan pre-rotation and display coordinate mapping

CI256 confirmed both the source claim and real first sample, then reported root viewport/matrix
rejection with launcher rotation 3 and unknown framework dimensions. The exact Vulkan
KHRSwapchainImplVK constructor e05e78 saves x3 (requested TSize<long> reference) at e06078,
copies its original two dimensions to +0xe0 at e080f4, and stores the Vk current-transform
angle at +0xdc (lookup table 588d44). AcquireNextDrawable e09e54..68 transfers these to
SurfaceVK +0x104/+0x108/+0x110. AcquireFrame f4ae04..b0 captures the same angle and logical
extent in callback +0x120/+0x128/+0x130. The f4c528..f4d2cc branch uses those extents for
the viewport and the **actual texture GetSize** for the rigid turn's translation.
RenderToTarget c63464..c6358c multiplies the matrix into Canvas's transform stack before
replaying the display list. The 90/180/270-degree paths require the exact attested Vulkan
caller and producer bodies. A different viewport, scale, offset, shear, projection, reflection
or nonmatching texture cannot pass. The logical coordinates of the drawn clip are recovered by
the exact inverse of the root isometry, before applying the existing strict icon identity and
center/extent matching. The SF builder's own transformHomeToDisplay (10ce184) is independent
of Vk pre-rotation: its output is in the Android logical display orientation, and its body
and getHomeRotation are attested. No global change to rotation, SurfaceFlinger or capture.

This repairs the coordinate-system gate for a **static destination handoff**. It cannot
establish that Flutter renders the destination glass before the independent SF bitmap is
released or provide live glass on that moving bitmap. Device testing remains necessary.

## Deferred read-only source/ordering experiment

The CI257 log reached root Canvas quarter=3 and progressed from alpha 0 through 1,
but every target match and confirmation remained zero. This is not corrected by
weakening geometry gates. The following optional diagnostic changes neither the
SurfaceControl animation nor renderer inputs/outputs.

With debug logging enabled **before launcher startup**, one independent observer
can run at exact root EndReplay caller c64454, before the original EndReplay.
Installation requires full matching EndReplay, AcquireGlassBlurTextures and
ConsumePendingAHB bodies, in addition to the existing root/return attestation.
The current root Canvas, screen and current fresh ordinary-return epoch must
agree. For each epoch, at most one pre-fade, intermediate-alpha and full-alpha
sample is taken, globally capped at 48 messages. Normal launches, nested targets,
unknown callers and disabled logging do not inspect any fields.

The exact read chain matches AcquireGlassBlurTextures c46250..c46318:
Canvas+0 → ContentContext; ContentContext+0 → Context shared pointer;
Context+8 → holder; holder+0x10 → PassBlurState shared pointer.
ContextVK/GLES vtable address points are checked. State+0 is the imported Texture
pair, +0x28 the opaque pending hardware-buffer handle (never dereferenced), and
+0x30/+0x34 the raw pending pair passed to the importer. +0x60 is the importer,
not pending. TextureVK/GLES vtable address points and GetSize slot must match the
attested db2860 leaf; read the two immutable dimensions at texture+0x20 directly
via bounded, failure-returning process_vm_readv (no unchecked dereference). No
virtual call, no pending import, no new capture, no buffer mapping, no retention,
no copied pixels, no changes to alpha, geometry or GPU state. A changing
publication is reported unstable, not as a usable texture. Even a valid extent
does not prove the texture is current wallpaper or that a moving overlay is visible.

Probe status values:
0 = verified imported texture extent; 1 = Canvas read unavailable;
2 = Context/holder read unavailable; 3 = unexpected Context type;
4 = state read/ownership unavailable; 5 = no PassBlurState;
6 = no imported texture; 7 = unexpected texture type/ownership/GetSize;
8 = invalid texture extent; 9 = unstable publication.
Pending and imported texture are separate; importer dimension values are logged
in raw +0x30,+0x34 order, not assumed to be logical screen width/height.
Phase 0/1/2 means alpha zero/intermediate/full on the verified return source.

### Device-only SurfaceFlinger ordering trace (no new APK required)

The native Rust transaction ABI is not yet independently session-attested, so
there is deliberately no new Rust hook. A short read-only SF layers/transactions
trace can discriminate ordering before another visual patch. First confirm these
sources on the actual device (some vendor builds restrict tracing):

```sh
adb shell perfetto --query | grep -E 'android.surfaceflinger.(layers|transactions|frametimeline)'
```

On a device supporting both layers and transactions, save the following as
`liquiddock-sf-return.pbtxt`. Based on the official
[AOSP LayerTracing ACTIVE configuration](https://android.googlesource.com/platform/frameworks/native/+/cb0c1e7c7322a99dd81680b67c0bee9e1c224051/services/surfaceflinger/Tracing/LayerTracing.h)
and [AOSP Traceur Winscope source](https://android.googlesource.com/platform/packages/apps/Traceur/+/29570fb8ada182c25f9e5bd0254993487280cd89/src_common/com/android/traceur/PerfettoUtils.java);
the command has not been executed on the user's device. Do not enable input event,
screen capture, or unrelated data sources.

```text
buffers { size_kb: 32768 fill_policy: RING_BUFFER }
duration_ms: 12000
data_sources {
  config {
    name: "android.surfaceflinger.layers"
    surfaceflinger_layers_config {
      mode: MODE_ACTIVE
      trace_flags: TRACE_FLAG_COMPOSITION
      trace_flags: TRACE_FLAG_BUFFERS
    }
  }
}
data_sources {
  config {
    name: "android.surfaceflinger.transactions"
    surfaceflinger_transactions_config { mode: MODE_ACTIVE }
  }
}
```

```sh
adb shell perfetto --txt -c - -o /data/misc/perfetto-traces/liquiddock-sf-return.pftrace < liquiddock-sf-return.pbtxt
adb pull /data/misc/perfetto-traces/liquiddock-sf-return.pftrace
```

During the 12-second interval: launch an ordinary 1×1 workspace app icon, return
to the home page with the usual gesture (screen orientation held fixed), and wait
for the animation to finish. Record the same return in a device video if needed
to establish visible timing. Trace layer IDs, parent chain, relative Z,
visibility/alpha, matrix, position, crop, buffer dimensions and occlusion for
the icon versus the launcher root. This metadata may reveal app names; test only
a nonsensitive app and share only the requested trace. No settings changes,
root grant, capture of private pixels or global animation change.

Native `SfAnimScManager::apply_icon_params_to_transaction` at 736924 issues
matrix/position/alpha/crop/corner/show transactions; measured crop and position
must determine actual icon pose, not the app-window spring rectangle. Compare
those layer transactions against the launcher root's visibility throughout
the tail. Only if actual same-frame window texture and ordering are proven
should a separate transparent moving material be designed. A plain outline
would itself require a verified solid Paint ABI/root transform and balanced
clip; neither is assumed or implemented here.
