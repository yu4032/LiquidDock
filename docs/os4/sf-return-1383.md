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
  compare the viewport, identity transform, fullscreen start and onscreen end against it.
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
The viewport must equal the texture extent and the matrix must be identity. If the framework
does provide a size, it must agree. The same launcher rotation publication must still be
current at UBO application. A missing or partial root texture never authorizes a fade.

When diagnostic logging is enabled, bounded process-lifetime stage breadcrumbs distinguish
claim direction/stack/model rejection, start ownership/config/session rejection, first accepted
actual rect, explicit termination and root texture/viewport/fresh-return rejection. They contain
no item names, IDs, heap addresses or per-frame coordinates; repeated root rejects of the same
reason are suppressed. The source still observes only real vendor callbacks; diagnostic logging
does not modify any eligibility, geometry, progress or SF behavior.
