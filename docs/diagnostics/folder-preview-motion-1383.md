# 8.01.03.1383 folder preview motion: native proof and integration limits

The CI observations below identify historical evidence for the native ABI and
scene contract, not a current release gate. Verify support against the current
source and its pinned fingerprints.

CI258 device log attested that current-page list parsing now works for model 1
(4×2, 13 slots) and model 117 (2×2, 7 slots), including page replacement. The
user observed the nested material immediately after a shortcut menu rebuild,
confirming the single-pass shader can be visible; the material then vanished
during *internal* folder paging. No prior CI proved motion or first-frame visuals.

## Current widget, not gesture target

- FSP drag sends a native Value.to x/alpha target; release swaps the list once
  by `runLoadAction` → `assignAll` at `9c8504`, then native animReset. The module
  starts the incoming page at the opposite x offset and alpha .15, and settles
  it to zero/one. This is not a two-page renderer. Do not blindly remove the
  1200 ms clip watchdog or substitute pointer position for rendered pose.
- The exact 1383 preview child branch constructs `ChangeablePreviewIconAnimWidget`
  at `17d9f84–17d9fa8` (allocator `1ef56c0`, CID 0x237f). Its controller and slot
  are `+0xf` and `+0x13`, and direction `+0x1b`. The corresponding per-slot
  anim controller (allocator `1c8fbb0`, CID 0xaab) points to that controller at
  `+7` and the raw index at `+0xb`. `17ca5a4` resolves the controller at that
  slot; the compact map and model guard verify *current* membership.
- The built widget is the visual witness, not the asynchronous Rx target.
  Reactive closure @`17ca604`, observer @`17ca750`, has x0 of CID 0x216d;
  alpha +0xf, actual Offset +0x17 (CID 0x27e9, double x/y +7/+0xf), and scale
  +0x1b. X is already mirrored by the actual widget at `17ca6b8–17ca6d8`.
  The current page list and generation must match; a widget identity is not
  retained past the synchronous observer. Full-size occupied cells only.
  All witnessed x/alpha values must agree within 0.125dp and 1/255, y negligible,
  scale near one; other or incomplete shapes fail closed, never produce ghosts.
- Layout generation distinguishes list membership even with identical geometry.
  The existing runLoadAction invalidation remains mandatory. Retained unchanged
  widget scalars can be reused only with the exact same layout generation.

## Scene generation rather than latest model state

The folder backdrop and preview children can be siblings and a native backdrop
Layer may be retained by Flutter; a latest-by-model lookup or attaching mutable
motion to a reused original filter is therefore unsafe. Exact native proof:

1. `RendererBinding.drawFrame` flushes layout/paint, then
   `RenderView.compositeFrame` builds scene at `1d3c598`, calls `FlutterView.render`
   at `1d3c608`. The pinned `FlutterView.render` entry and exact LR scope a scalar
   packet after build/paint. No UI heap access in raster, no copied pixels.
2. `RuntimeController::Render` creates fresh LayerTree at `f33860`, calls
   `Engine::Render` at `f338c0` (LR `f338c4`), with invisible unique_ptr argument
   x2. Store distinct tree+root and native scene serial, clear on every submission
   even missing UI packet. Bounded table eviction loses evidence, never aliases.
3. `Rasterizer::DrawToSurfacesUnsafe` actual display virtual call at `e381e8`
   (LR `e381ec`) dispatches exact `ScopedFrame::Raster` at `b230b4`, argument x1
   is the LayerTree. Raster invokes `LayerTree::Paint` at `b24864`/`b24b0c`, which
   builds DisplayList. Only that on-screen call has scene TLS; unrelated/offscreen
   raster cannot use a stale scene record. Same retained tree may reraster.
4. Native `BackdropFilterLayer::Paint` @`b28628` passes filter +0x60 to the
   actual `BackdropFilterEntry`; `DisplayListBuilder::saveLayer` @`7dc110` calls
   `DlGlassImageFilter::shared()` @`7f1298`, storing clone in SaveLayerBackdropOp
   +0x28. Its `dispatch` @`7d2804/7d2824` passes that clone to Canvas (SaveLayer
   @`c34d58`, DrawHyperMaterial @`c35808`). The hook transfers the immutable scene
   item only to that actual clone, requiring attested owner model. Subsequent
   clones carry that immutable record; existing verified D2/D0/emplace cleanup
   erases it. Unknown/invalid closure cannot alias a future scene or a child.

## GPU contract and scope

The ordinary fixed lattice stays 32 bytes. The CPU shifts a copied origin.x by
witnessed physical dx / folder width, and packs witnessed child opacity to
UNORM16 in the high 16 bits of dims (bit 7 flag). Shader changes affect only
child glass tint/edge/outline/refraction, never parent opacity. Current icon-scope
style is scaled using actual normal-icon logical width and actual child bounds;
no reference to parent material size. Existing 0x180-byte UBO and 22 static
texture sampling instructions retained, no new native child filter, additional
capture or rendering pass. Static instruction count is not a GPU FPS claim.

The exact pinned 1383 source branches are deliberately narrow. Unsupported
per-cell scale/y movement, divergent pose, missing generation, incomplete
witness, unknown scene or ambiguous native ownership must retain ordinary
parent glass without stale child optics. This is source/host validation, not a
claim of successful cold-start or animated visuals on hardware. Prior failed
builds are not accepted as visual proof.

## Right-bottom miniature icons

`BigFolderCommonStrategy.setPreviewItemInfos @191fd0c` uses the class-specific
large-count L and total-items count. For `i >= L` the mini branch at `191ff30`
uses `j=i-L` (`191ff60`), column `j&1` (`1920000`), row `j/2` (`192009c`);
mini extent comes from strategy +0x5f/+0x67 and gap +0x8f. All actual WHXY
rectangles use the existing PreviewItemInfo list at strategy +0x4b. A special
`191fdd0–191fe2c` branch promotes the final slot to full-size for real_count=L+1;
therefore index alone cannot identify miniature geometry. The implementation
requires the actual four smaller regular 2×2 rectangles, including empty
structural slots, and uses actual ordinary occupied model identities for mask.
For the verified CI258 configurations the structural counts are 13/7. No
padding is invented for unsupported incomplete/irregular structures.

`refreshIconProperties @9cb2ec` uses all total slots, not only L; `17d9a38–44`
and `17da15c..19c` mark full-size rendering, but all actual preview slots go
through the same `17d9e98–17d9fa8` animation-wrapper selector. So miniature
witnesses use their own actual built x/alpha observations. A separate coherent
small-grid X translation is allowed; opacity must agree or miniature motion
is omitted for that particular scene. The normal grid is not suppressed just
because miniature evidence is absent. A 1dp disjoint-support guard rejects
conflicting parent-local full/mini geometry.

For verified miniature layout only, flag 8 (256) selects an alternate compact
encoding of the same 32 bytes at 0x140–0x15f: main origin SN16×2 (range
[-2,2]), pitch/size UN16, dims (cols-1 and rows-1, 5 bits each), small 2×2 mask
(bits 10–13), motion alpha high16, main occupancy mask, mini origin SN16×2,
mini pitch/size UN16. No clamp of offscreen origin; outside representable range
fails closed. Legacy single-lattice ABI remains supported. Shader selects the
covered occupied grid and runs one common optical SDF/sample path. It scales
mini radius, refraction, rim/highlight/outline from actual mini/full dimension,
not the parent folder; 22 static texture sampling opcodes and 0x180-byte UBO
retained. This is not a hardware frame-time measurement.
