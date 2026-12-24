# Temporary large-folder preview diagnostics (1383 only)

This branch does not enable preview icon glass or change capture policies. It
collects evidence before choosing a shared backdrop or single-parent-pass design.
Install only as an investigative build. The ordinary build is the control.

## Collect two short traces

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
