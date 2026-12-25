# Historical large-folder preview investigation (8.01.03.1383)

**Historical record, not current build or installation instructions.** This
investigation began before preview icon glass was implemented and includes
superseded parser and owner-association hypotheses. CI numbers below identify
the original evidence, not supported build versions. The production feature
now uses the native owner and scene contracts documented in
[initial owner](folder-preview-initial-owner.md) and
[preview motion](folder-preview-motion-1383.md). Keep the exact ABI observations
here for future launcher-version comparison; do not reintroduce a historical
experimental path based only on these traces.

## Original trace collection procedure

1. In LiquidDock, open **模块日志 → 运行诊断 → 诊断日志**. This switch is
   off by default. Enable it and let the normal settings publisher update the
   native configuration. Do not restart Launcher yet; start the log capture
   below first, then use the app's existing restart action. Do not clear
   Launcher data. Keep Prismal and large-folder glass enabled during comparison.
2. Prefer a workspace page containing one 2×2 large folder and ordinary icons.
   Leave the display still for three seconds; swipe away/back, then scroll the
   folder preview if enabled; hold/drag it briefly and release. Repeat separately
   for a 4×2 large folder with many visible preview icons. Record settings,
   orientation and approximate actions/time. Start the capture command **before**
   restarting Launcher for each run so its installation outcomes are included
   and the process-level sample budgets reset:
   ```sh
   timeout 45s adb logcat -T 1 -v threadtime -s LiquidDock4:I '*:S' \
     | grep --line-buffered 'preview diag' > preview-2x2.txt
   ```
   Repeat with `preview-4x2.txt`. Select the intended ADB serial if multiple
   devices are connected. If the cap is consumed during startup, use a workspace
   with fewer folder views and repeat. Preserve the **enabled** / **skipped**
   message. A skipped install or no records is not a negative performance test.
3. Disable **诊断日志** and restart after recording. Send both short traces and
   note any unexpected behavior. No real-device performance result is implied.

The corrected hook checks seven entire AOT function bodies against the
uploaded 1383 bytes, including FolderPreviewIcon.build, before observing
FolderIconGetxController.previewIconInfo at its exact call site in that build.
This is the original lookup, before the later frame-slot reuse by a different
icon-model getter. It validates the growable preview list, backing array
class and both Smi lengths before resolving the layout item. A separate
attested FolderBackgroundWidget.build entry (with full body and site guard)
observes background model identity independently from glass hooks; the
existing light-glass gate is still observed only at its attested site.
Only this launcher version is supported. Unsupported or already patched
bodies fail closed; installation is attempted once per process with logging
enabled, never on the default path.

Records (logcat supplies timestamps and thread IDs):

- **hook-status**: actual glass toggles and installation results for native
  scope/light gate/unwrap/acquire/draw/Prismal. It is emitted at initial
  installation and again if the engine becomes ready; missing events cannot
  be interpreted until these flags are checked.
- **child-layout**: opaque numeric folder ID, span, raw index, list and backing
  lengths, class ID and four doubles (whxy_bits = model width, height,
  local x/y, raw IEEE-754 hex to avoid callback FP operations; decode offline).
  Status 1 means verified layout item; 2 model missing; 3 strategy missing;
  4 list invalid; 5 backing invalid; 6 index outside validated bounds;
  7 item/CID/read invalid; 8 geometry invalid. Failed geometry is zeroed.
  Identical per-folder/index samples are deduplicated. This getter runs before
  conditional/fallback/icon construction, so it does not prove visible
  occupancy, final draw bounds, RTL mirroring, or animation transforms.
- **parent-background-build**: actual background-widget controller model ID
  and spans. It does not establish a material group. **parent-build**: the
  light-glass widget's controller ID equals the controller's model ID before
  it is accepted. Both are observed independently of the child sample budget.
  Native group remains unlinked. Matching parent/child model IDs do not
  prove a correlation to an engine draw.
- **folder-acquire**: raw filter scope, effective rate, group, raw return-address
  offset into the engine (0 if not in its mapped range). The 1383 engine has
  known callers at +0xc35bb8 (SaveLayer path), +0xc3f2a0 (DrawHyperMaterial
  direct path; check actual observed LR against disassembly). This does not
  prove texture-source equivalence or a parent identifier.
- **folder-draw**: native selected clip record, raw scope/group, counts of
  unwrap/acquire/compose and capture flags. This may be a local-space clip
  record, not a screen position. `model_id=unlinked` is intentional.

Fixed per-process diagnostic budgets are 256 unique child layout records,
64 unique parent background builds, 64 unique light parent builds,
128 distinct acquisition keys and 128 deduplicated folder draws.
The capture command must include the enabled v2 and hook-status lines. The Dart observers only
read synchronously and discard pointers before returning; no package name,
app labels, database content, or user path is recorded in the new logcat
records. No application configuration, model, layout, filter or shader is
mutated by this diagnostic. The production hooks still run their usual
configured behavior. Compare the trace with the actual 1383 engine; do not
infer shared captures from a matching rate or geometry alone.

## Retained-renderer bridge on 8.01.03.1383 (investigation only)

The updater calls `BackdropFilter._getBackdropGroupKey` at +0x18a406c,
**after** `RenderBackdropFilter.filter=` at +0x18a403c. This observer reads only
at that exact return address. It does not use the group key. The current
BackdropFilter widget and actual render object must both match their element's
fields. The immediate parent is the GlassWidget produced by buildFolderGlass
(CID 0x2486), and its immediate parent must be the element whose linked State
has the exact _FolderGlassLightWidgetState CID (0x1f54). Parent state–element and
state–widget backreferences and independent controller/model ID must agree.

Read the effective RenderBackdropFilter.filter (+0x6f), rather than the input
widget recipe: Flutter retains the prior object when recipes compare equal.
Only a cached _GlassImageFilter.nativeFilter (+0x143) with the correct class and
recipe backreference is accepted. The FFI wrapper's peer chain and observed
engine vtable must agree. The association is opt-in and uses a separate metadata
table, not the live scope/sampling policies. Copy IDs only inside the existing
fully verified shared() lifetime path; clear on destruction, reject conflicting
IDs. Keys are native pointers only; no Dart object is retained.
A matching numeric group or clip never establishes an association.

The existing bounded child/parent records, install diagnostics and hook status
now also go to the rotating liquiddock4-boot.log. `preview owner render` status
0 means a different filter recipe, 1 not yet materialized, 2 observed live
native origin, 3 missing peer/vtable/lifetime evidence, 4 conflicting ID, 5 table collision.
Native draw model_id 0 means unlinked, -1 conflicting; only positive IDs are
positive observations. A clone made *before* the origin was identified can
remain unknown, as can a retained render tree that never updates.

**Not a visual implementation:** on the first mount the native image filter is
normally created lazily in the scene phase. An update is not guaranteed;
observing a candidate layout or ancestor ID does not prove visible, clipped,
or transformed icon rectangles in a submitted frame. No child blur, texture
acquisition, group modification, eager materialization, or forced downsample
rate is introduced. Use only with diagnostics enabled, not to benchmark FPS.

CI254 capture: 449 lines, including 128 native draw summaries. Of those, 64
were 393.078 units wide and 63 were 169.739 wide, both group 1; the remaining
one was group 0. None reported child layouts, parent builds, hook status, or
producer acquisition. This is not a negative test of any of those paths. The
new bridge retains a separate 64-record budget for positively linked draws
so two alternating anonymous clips cannot consume it. Startup/model reports
are bounded and opt-in. The new owner records add no native or Dart pointer
values to exported logs; pre-existing boot-level capture lines contain native
debug pointers. Unrelated clones and destroyed filters do not lock on a
negative table lookup. No real-device performance result is inferred.

## CI256 failure and direct producer replacement

On-device CI256 showed owner IDs 117 and 1 (2x2 and 4x2, with independent
169.739x169.689 and 393.078x169.689 native rects), successful parent association,
and UBO status 3 but no valid lattice. Status 3 can occur only after
`g_preview_lattice_enabled` is set, so it is not explained by all child hooks
failing installation. The old design depended on every individual child
building and a matching locale getter having executed. It additionally made
a non-proven editor-service lookup a mandatory precondition. No valid
per-child accumulation can be established from the supplied trace.

Exact 1383 source: runLoadAction +0x9c83b8 holds the actual item model used
for the current preview. +0x9c8424 reads its raw item type; +0x9c8450 writes
that into the PreviewIconItem (+0xf); +0x9c8458 writes the actual model
reference (+0x1f), and +0x9c8488 places this entry in the final indexed list.
The allocator +0x1c8f708 yields class 0xa9e. +0x9c8504 publishes the list to
controller +0x163's RxList. The actual FolderPreviewContainer closure calls
ListBase.toList at +0x17d983c and uses the returned list's length to construct
its complete children list. At +0x17d9840 the whole layout input is available
in x0, and the closure's live context holds its exact direction boolean
(+0x17d980c). Its rect positions, independently verified in +0x17d9db4 through
+0x17d9e94, are item x minus strategy horizontal padding and item y minus
vertical padding, density-rounded by native code, with the original width
and height.

The new producer reads this complete actual snapshot at a fingerprinted,
non-PC-relative 16-byte site; it compares copied list element references
against the current controller list, validates entry/model type and span,
and publishes all occupied ordinary slots in one operation. Unknown
placeholder or nonordinary models are not included in the mask (only known
0/1 one-cell application/shortcut models with persistent model IDs).
These slots remain eligible when stock icon fallback represents the same
ordinary application, rather than inventing a new slot. Mini-aggregate
geometry is recognized relative to all actual slots, including nonordinary
ones. The parent owner hook's independently verified element ancestry can
refresh a missing snapshot using the closest Directionality widget
(CID 0x2243, verified allocator +0x1cf1eec); the parent does not depend on
successful installation of the optional direct-list midpoint. The exact
Directionality wrapper selects object pool slot 0x37a8 for RTL and 0x37e8
for LTR. Direction is per-folder, not global.

Current-page reload clears previous snapshot; stale copied-list references
fail validation. All UI snapshots are scalar copies with no retained Dart
pointer. On raster, existing native owner lifetime association and actual
clip dimensions still gate the single existing shader pass. No extra
blur/filter/capture pass. Positive edit state still suppresses publication;
failure to find the optional editor service is no longer a mandatory gate.
Device-visible alignment and first-build/lazy native owner timing remain to
be tested. This change does not claim success until real-device evidence.

## CI257: real mutable-array ABI diagnosed

The device recorded `preview direct producer=1` and `live_build=1 dir=1
parsed=0` for both folders after each of three process starts. Thus the
real current-page producer was reached; the count was zeroed by error
reporting, not measured zero occupancy.

The previous parser erroneously required growable-list backing class
0x59. Exact uploaded 1383 instructions refute this: mutable Array allocation
at 0x1faef54 constructs tags 0x5a01c OR size bits (CID 0x5a);
List._allocateData at 0x927a3c calls that allocator, and allocation at
0x1fade88 writes 0x5c21c (GrowableList class). ListBase.toList's default
growable branch calls 0xf44b88 -> 0x928178 -> List._allocateData. Consequently
the actual snapshot's backing Array must be 0x5a, so the old 0x59 check
reliably rejects valid launcher data. This also explains why the FSP
strategy-list observer worked: its older read path does not require a
backing-array class ID. The exact preview parser is corrected; unrelated
shared Dart VM assumptions are not globally changed. The three allocator
bodies are independently attested before enabling the feature.

Host regression was reproduced red by replacing the old synthetic direct
0x59-array fixture with the actual allocator tags and GrowableList outer
objects for live, copied and geometry arrays. It passed once the actual
0x5a backing ABI was accepted. Additional fixtures exercise the observed
4x2 cap9+4 and 2x2 cap3+4 list capacities with synthetic rect positions
using measured parent dimensions. Numeric parse-stage and observed list
CID/length fields are bounded and opt-in, so any remaining device failure
can be differentiated without interpreting a missing record or a zeroed
error count as an observed empty folder. Stages 1–10 are model, strategy,
live list, copied list, current length agreement, geometry list, geometry
length, copied entry, geometry entry, complete; reported lengths are raw
Dart Smi. No new data pointers are logged.

This correction preserves the existing native owner association and
single parent-pass shader. The last PID trace had no observed positive
owner update; linkage to a lazily materialized parent filter still requires
a retained renderer update (as confirmed on CI255/256). Host success does
not establish first-visible-frame coverage, measured FPS or device visuals.
