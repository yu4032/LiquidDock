# Temporary large-folder preview diagnostics (1383 only)

This branch does not enable preview icon glass or change capture policies. It
collects evidence before choosing a shared backdrop or single-parent-pass design.
Install only as an investigative build. The ordinary build is the control.

## Collect two short traces

1. In LiquidDock, open **模块日志 → 运行诊断 → 诊断日志**. This switch is
   off by default. Enable it and let the normal settings publisher update the
   native configuration. Restart Launcher with the app's existing restart
   action (required for the diagnostic hooks). Do not clear Launcher data.
2. Prefer a workspace page containing one 2×2 large folder and ordinary icons.
   Leave the display still for three seconds; swipe away/back, then scroll the
   folder preview if enabled; hold/drag it briefly and release. Repeat separately
   for a 4×2 large folder with many visible preview icons. Record settings,
   orientation and approximate actions/time. Restart Launcher before each run
   so the process-level sample budgets reset. Start collection *before* restart:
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

The hook checks seven entire AOT function bodies against the uploaded 1383
bytes before observing the final `FolderPreviewIcon._wrapWithSemantics` entry
(call site from actual `FolderPreviewIcon.build`). Only this version is
supported. Unsupported or already patched bodies fail closed. It attempts
installation once per process with logging enabled, not on the default path.
The existing parent scope hook is reused only at the attested parent build site.

Records (logcat supplies timestamps and thread IDs):

- **child-build**: opaque numeric folder ID, folder model span, raw preview
  index, four scalar layout-info doubles recorded as `model_values_bits` (raw IEEE-754
  hex to avoid floating-point operations on the Dart callback; decode offline),
  as stored by the actual layout strategy, not a fabricated grid, or explicit
  unverified status.
  A build is not proof of rendered visibility; animation and clipping can
  change geometry after this point.
- **parent-build**: widget controller ID is accepted only if it equals the
  controller's model ID; native group remains unlinked. A matching child and
  parent model ID does not prove a correlation with a later engine draw.
- **folder-acquire**: raw filter scope, effective rate, group, raw return-address
  offset into the engine (0 if not in its mapped range). The 1383 engine has
  known callers at +0xc35bb8 (SaveLayer path), +0xc3f2a0 (DrawHyperMaterial
  direct path; check actual observed LR against disassembly). This does not
  prove texture-source equivalence or a parent identifier.
- **folder-draw**: native selected clip record, raw scope/group, counts of
  unwrap/acquire/compose and capture flags. This may be a local-space clip
  record, not a screen position. `model_id=unlinked` is intentional.

Fixed per-process diagnostic budgets are 256 child builds, 64 parent builds,
128 acquisitions, and 128 deduplicated folder draws. The Dart observers only
read synchronously and discard pointers before returning; no package name,
app labels, database content, or user path is recorded in the new logcat
records. No application configuration, model, layout, filter or shader is
mutated by this diagnostic. The production hooks still run their usual
configured behavior. Compare the trace with the actual 1383 engine; do not
infer shared captures from a matching rate or geometry alone.
