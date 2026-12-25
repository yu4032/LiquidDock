# Measuring the OS4 stationary-downsample + icon-glass interaction

This is a diagnostics-only workflow; no source hooks, settings, properties,
app restarts, cache clears, or device files are changed by the analyzer.
Trace collection itself is a short-lived Perfetto recording that the device user
can initiate. Do not enable extra debug logging to measure steady-state costs.

## Repeatable device capture

Use the same launcher APK/engine hash, module build, display resolution,
refresh rate, orientation, workspace page, icon count, glass parameters,
wallpaper and brightness. Allow phone temperatures to settle and use a
prewarmed page. Record at least three captures per cell, alternate the order
to reduce thermal drift, and keep traces separate by scene/settings.
The settings **are user-selected in the UI** for comparison, not automatically
changed by this tool or proposed as a workaround.

| Stationary downsample disabled | Icon glass enabled | Purpose |
|---|---|---|
| off | off | stock-glass baseline |
| on | off | resolution effect independent of icons |
| off | on | icon cost with downsampling allowed |
| on | on | reported slow combination |

Keep icon-specific sampling and fixed-wallpaper options unchanged for this
first 2x2. For each cell, capture both (A) ten seconds stationary home screen,
(B) repeat the same side-to-side page swipe at consistent cadence, and
(C) same long-press/drag/release on a dense icon page, separately. If needed,
repeat the problematic cell with a folder/widget page to separate component
types. No input injection: interactions manually performed during trace.
A stationary desktop may submit few or no frames; do not call idle gaps
jank or treat P99 of a handful of frames as stable. If static repaint must
be measured, choose the same naturally animating home workload in every cell.

Example manual capture (explicit connected-device serial; ten seconds; stream
to host, no device file output):

```sh
adb -s SERIAL exec-out perfetto --txt -c - -o - \
  < scripts/os4_glass_trace.pbtxt > scene.pftrace
trace_processor export sqlite -o scene.sqlite scene.pftrace
python3 scripts/analyze_os4_glass_trace.py scene.sqlite > scene.json
```

These are Perfetto CLI commands documented by
[Perfetto command reference](https://perfetto.dev/docs/reference/perfetto-cli)
and [trace export reference](https://perfetto.dev/docs/getting-started/command-line-analysis).
Use a current Trace Processor binary locally. GPU stages or app markers may
not be exposed on every vendor build. A missing source is an unknown, not a
measurement of zero. The bundled SQLite analyzer has no extra Python package
dependencies and never connects to the device. Select a capture's motion-only
window with `--start-ms` and `--end-ms` as trace-relative millisecond offsets.

## Which evidence separates hypotheses?

* Surface FrameTimeline: compare same PID instance and launcher surface layer,
  app frame-duration P50/P95/P99, app-start cadence, matched display-frame-end
  cadence, and raw present/jank labels. Do not mix app frame duration with
  display cadence. The analyzer intentionally does not guess which of several
  launcher layers corresponds to the dominant visible desktop.
* CPU: scheduled time per launcher thread over the capture window. A rise on
  raster without a GPU-stage increase suggests more CPU-side rendering work,
  but attribution still needs trace inspection. Idle captures can have low
  frame count; compare scheduled milliseconds per second in that case.
* GPU: per-track union of reported GPU render-stage intervals (not summed
  overlapping spans). This is neither system GPU busy percent nor proven
  launcher attribution. Identify relevant GPU track IDs in Perfetto UI
  before passing `--gpu-track ID`; otherwise systemwide tracks are reported.
* Actual 8.01.03.1383 engine strings expose event vocabulary:
  `Canvas::AcquireGlassBlurTextures`, `Canvas::DrawHyperMaterial`,
  `DrawHyperMaterial::BlurMiss`, `DrawHyperMaterial::BlurHitBloomMiss`,
  `DrawHyperMaterial::BothCacheHit`, `DrawHyperMaterial::TwoLayerCache`,
  `Canvas::DrawHyperMaterial::CacheHit`, `InlinePassContext::EndPass`,
  `ApplyBlur::ComposeTextures`, `Canvas::saveLayer` and
  `Cv.SaveLayerCnt`, `Cv.SaveLyrDurUs`, `Cv.HyperMatCnt`.
  Strings prove names are present, not that every marker is enabled/recorded,
  and not one-to-one correspondence to actual GPU draws. The host tool
  counts only launcher-owned thread slices; inclusive durations are not additive.
  Counter values are raw samples until their reset/unit/cadence semantics are
  independently verified. Do not sum cumulative values.
* The existing module's `ld_blog` acquisition/Savelayer diagnostics are
  limited first-N logs; pipeline logs in `trace_thread` only report the first
  nonzero count. Neither is a reliable sustained draw count.
* Full-resolution texture scale is not necessarily a full-screen pass.
  Resolve actual render-target/viewport bounds and transformed scissor in
  the trace or narrow future instrumentation. If they are absent, the host
  tool cannot prove area. Count/cache changes prioritize hypotheses but
  cannot establish that the quality-preserving optimization is correct.

No quality setting is changed by the analysis. For any later optimization,
repeat the same trace matrix on the exact new module build and verify visually
against the original at both stationary and moving scenes, including glass
edges, reflection, wallpaper/folder/widget isolation, rotation and workbench
if supported. Report raw capture sizes/truncation or dropped trace packets and
do not draw comparisons from incomplete captures.
