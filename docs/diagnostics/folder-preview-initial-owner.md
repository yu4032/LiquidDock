# Initial folder glass association (8.01.03.1383)

This is the version-specific native owner proof. The opening CI258 observation
and final device-validation status are historical, not a current release gate.

CI258 confirmed the real preview-list parser and geometry: model 1/117 both
published `parsed=1 fit=1`; internal pagination published a changed mask. The
current process had no retained `BackdropFilter.updateRenderObject` with
materialized native recipe, leaving native acquisition `model_id=0`. Opening
and closing an ordinary app shortcut menu triggered a retained render update
and the user then saw preview glass. This is a reproduced owner-lifecycle
failure, not a model-grid or shader failure.

## Initial material proof (exact uploaded libapp.so)

* `BackdropFilterLayer.addToScene @18d23b0` passes its recipe (`+4f`), actual
  rect (`+5b`), and layer owner to `_NativeSceneBuilder.pushBackdropFilter`
  at `18d2494` (return `18d2498`). Caller frame `fp-8` is the actual Dart layer.
* `_NativeSceneBuilder.pushBackdropFilter` saves recipe at `fp-10` and rect
  at `fp-18`, then dispatches `_toNativeImageFilter` at `18d2570` (rect)
  or `18d2698` (no rect), returning the actual native wrapper in x0 at the
  observed sites `18d2574` and `18d269c`. Four relocated instructions at
  each site are ordinary register/stack operations, not branches.
* Wrapper CID `2de2` backref `+b` must equal exact live recipe CID `27bf`;
  wrapper `+7` carrier, field `+7`, native holder `+30` identify the live
  DlGlassImageFilter before FFI submission. Its vtable `+10` is the exact
  verified `shared()` hook entry, not a vtable learned from a prior draw.
* `RenderBackdropFilter.paint @1253f58` obtains its LayerHandle `+33`,
  LayerHandle.layer `+b`, sets rect using actual RenderBox size (`+5b` on
  modern API >=0x124), and assigns its recipe (`+6f` to Layer.filter `+4f`).
  `ImageFilter.setActualRectWithLayer@1254424` and layer setter `12547d4`
  establish this. On no-rect API, native FFI size dispatcher `e997d4` stores
  exact actual float2 width/height into native filter `+10`; this optional
  path is enabled only if its entire 80-byte engine body matches.
* On a new eligible native source, walk the current rooted Flutter Element
  tree synchronously. WidgetsBinding instance (`x26+78` static field table
  `+e58`, see `ae14c4`) has root `+123` (`1d3a808`). `visitChildElements`
  (`a95210`) dispatches `x21+(cid+eef)*8`; only verified visitor method bodies
  determine child storage, with every child independently linking to parent.
  Candidate widget CID `21dd` (allocator `1e57c84`), RenderBackdropFilter
  CID `17fa`, actual render recipe and layer identity must match exactly.
  Its direct GlassWidget CID `2486` and FolderGlassLightWidget state CID
  `1f54` with element/widget backrefs independently attest controller/model
  ID and parent ID. No inference from filter group, rect size, call order,
  or grid shape can produce owner identity.
* The bounded tree traversal (up to 6,000 nodes) occurs once per live native
  source with actual eligible parent geometry. Only native pointer + scalar
  model ID survive the synchronous UI callback. Destructor paths erase the
  owner and probe key. Existing verified `shared()` copies scalar identity
  to the actual display-list filter; retained-render path remains fallback.
  Source association is immutable; motion pose is **not** staged on this
  shared recipe. Per-frame motion requires a separate native layer token.

## Optional ordinary icon reference

Both actual `FolderPreviewIcon._buildDefaultIconWidget` (`17bc214`) and
`AppIcon.build` (`17fc6a4`) call `GridController.currentConfig` (`9546d8`),
then dereference `GridConfig+6b` and read `IconConfig+17` double DP. The
stock getter obtains current grid from static field table `+2fe8`, controller
`+2f` RxObjectMixin, actual value `+13` (`100fc9c`). We read the same current
cached fields, optional independent exact fingerprints, no Dart calls. A
missing/invalid reference returns zero. It travels with the same locked
lattice snapshot, not an extra independent read or UBO layout expansion.

## Limits

At the time of this investigation, host fixtures verified two folders in the
same root sharing a recipe but using different layers, stale parent exclusion, wrong recipe rejection, unknown
visitor fail-closed, native pointer collision/destructor cleanup, and atomic
reference-geometry retrieval. These tests do not execute Flutter or prove
cold-start visual behavior. Unknown tree path, absent valid layout, native
ABI mismatch or traversal budget exhaustion leaves ordinary parent material
unchanged. The association repair did not change background textures, scope
classification, capture rate or shader sample count. The original real-device
acceptance criterion was that the known 2x2/4x2 folders show child glass directly
at startup, without the shortcut-menu rebuild.
