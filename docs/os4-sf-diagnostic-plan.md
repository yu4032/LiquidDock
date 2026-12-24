# OS4 8.01.03.1383: opt-in SF animation observation plan

Scope: diagnostic only. No mode change, no rendering hook, no bitmap or app identity collection, no modification of window transactions. The isolated implementation is in sf_probe.h and sf_probe_policy.h. It is statically verified against the indicated binary and host-tested, but not ARM64 compiled or device-tested. Base LiquidDock main 60e116d38ef66514d011e8f375c271293461152d.

## Verified inputs

APK 8.01.03.1383, extracted arm64 ELF files and GNU debugdata. `libapp.so` file size 34073936; SHA-256 `ed093eae5f3469ea2ee090afa3db7f29015b2fe9ad2b8b0e8b7825ad6212ddb0`; GNU build ID `4f1bdaedb6fbea5315d905125696fac3`. `libapp_launcher.so` size 17210472; SHA-256 `14e90c3f67b38c3c8ab914743ad9533ef1dc3f632815dfcd8d313bb0e1195ef4`. The Dart ELF RX LOAD has p_offset=p_vaddr; the Rust ELF executable LOAD has p_vaddr-p_offset=0x4000. Use resolved runtime VA, never file offsets in a hook.

The native wrapper `OnSFAnimationHomeCallback...on_sf_animation_progress_with_id`, Rust VA 0x806e28, is literally a single RET. It is not an implemented progress pipeline. `on_sf_animation_home_params` at 0x805e7c posts a stream payload into Dart at 0x8068dc via `Isolate::post`. Dart method `SfAnim._handleParamsEvent` VA 0x196b514 receives that event in x2, selects active animation states and handles a rotation-special case before calling `AnimStatusParam.fromFrb` at 0x196b604. The latter has x1 destination object, x2 source object and d0/d1 extra rotation inputs. It divides the first eight doubles from the source by DPR. Its entry is the safe observation boundary for **accepted** geometry, without reading a result that does not yet exist. Entry of `_handleParamsEvent` separately counts deliveries, including events that do not lead to an accepted geometry.

`AnimStatusParam.rect` at 0x10dad8c passes position fields +7,+0x17 to a center Offset and dimension fields +0x27,+0x37 as width and height. The helper at 0xc378e4 calculates center +/- size/2 and stores four rect edges. Thus the Frb source object at entry of `AnimStatusParam.fromFrb` (x2) has native pixel center X/Y, width/height at tagged offsets +0x13,+0x23,+0x33,+0x43. Associated interleaved fields, rotation fields and further alpha/progress fields should not be named without additional verification. No actual normalized progress is provided by the no-op progress callback. Width or area normalization, if calculated offline using observed endpoints, is a geometric proxy, not vendor animation progress.

Dart SF SurfaceControl request wrappers: `SfAnimAgent.createIconLayer`, `drawIconBitmap`, `releaseIconLayer`. Their entry observers count requested work only; asynchronous success or actual SurfaceControl z-order does not follow from requests. The Rust `SfAnimScManager::draw_icon_from_pixels` @ 0x734878 allocates a Bitmap and copies RGBA to it. SF background is not a live Flutter shader. `SfAnimDelegate.claimOwnership` x2 is an unboxed session number (or an opaque numeric ownership value); its code writes x2<<1 into tagged member +0x3b after checking prior owner. `releaseOwnership` @ 0x196236c is a 32-byte leaf, conditional clear only. **Do not patch this leaf in the first probe revision.** Instead record release-layer requests and correlate actual ownership from vendor logs / compositor traces. Do not log object addresses, session pointer identities, package names or image payloads.

## Entry guard data

Full function body SHA-256, computed directly from the pinned Dart ELF (not truncated prologues). All entries below begin with 0xa9bf79fd. Select only exact build + exact full function bodies, no AOT fallback or masked match. The first pass can choose only the two geometry callbacks and SF request/claim events.

| Exact symbol | VA | bytes | SHA-256 |
|---|---:|---:|---|
| SfAnim._handleParamsEvent (non-wrapper) | 0x196b514 | 240 | 5c728c8600a876804accbf19bc11f817542aa89ce19d78abe042a779366ed5ee |
| AnimStatusParam.fromFrb | 0x196b604 | 340 | ff4b1fc964257c572218dc2d4a7489490a309979496312da0a7800c4a922e9f4 |
| SfAnimDelegate.claimOwnership | 0x1962524 | 176 | 0c80485ac46ad18926cb25e4da404f3fe5271c02d9f0fb05618b5d246aa2ceec |
| SfAnimAgent.createIconLayer | 0x102fda4 | 156 | e0d4b6eea0b4640577612856eeda584bc233041058612c9381617049334e6a2b |
| SfAnimAgent.drawIconBitmap | 0x102f26c | 140 | df7e2d5c914b3838acb1d79e77550163b8a8455bc111c15da03411ff113f25de |
| SfAnimAgent.releaseIconLayer | 0xa5a8c4 | 124 | 75fc75f05ad611058906c1539dc75076b1b4e884d5df61dcd73c0a878396267f |
| SfAnimDelegate.releaseIconLayers (optional alternate) | 0xa5a6cc | 48 | 648cf36dc7d5284fe9ed54dfe5ea3733561b34fdc89b6037dc8552fb64ddb31b |

## Implemented probe and remaining verification

1. Separate diagnostic header, opt-in only on startup. This combined test APK requires the existing diagnostic log switch, Prismal, icon glass and return fade to be on before restart. No marker or added file access on the default-disabled path. Keep existing safe-mode and launcher identity gates. Integrate after exact launcher APK mapping and stale path rejection after normal feature hooks in `native_entry.c::install_grid_hook`, inside the existing installation lock; do not install before native ABI validation. Do not tie the usual grid/placement latch to success of a diagnostic.
2. Verify exact ZIP entry length and extracted ELF SHA (use existing `ld_sha256_region` and runtime lib_base resolver), then verify each executable region using strict bounds and full body SHA on mapped memory. Existing `ld_vaddr_to_runtime` translates VA. Verify all targets before a single hook is patched; one failed validation skips the whole diagnostic. If hook API returns partial failure, disarm diagnostics and never retry an uncertain changed site. Use normal guarded-hook API (register/soft pin) but do not call the grid-critical pin-failure path for diagnostic-only sites.
3. Reuse `LD_DART_OBSERVER` entry macro; no post-observer, no calls into Dart, no heap writes, no retained heap references, no AOT dynamic address scanning. `ld_read_heap` uses process_vm_readv so failed reads fail closed. For source x2, reject null, low/even pointer, size overflow; read the eight adjacent doubles (+0x13..+0x4b) as one bounded safe copy. On the separate logger thread (not inside the register-preserving Dart observer), extract center X/Y, width/height at indices 0,2,4,6; reject non-finite or negative dimension and compute px edges from center±size/2. This avoids changing original Dart FP status flags. Use monotonic nanoseconds, count receipt vs accepted geometry, distinguish invalid/rotation-filtered. On request event entry log only the event type; do not claim that SF ownership is confirmed. The app/window and icon layers must be independently verified from a compositor trace before interpreting the data.
4. Bounded lock-free capture (one process, max 256 total events, no allocation; max 120s since arming, with a 30s active window that starts on the first observed event). A concurrent writer must reserve a slot atomically and publish complete scalar data with a release flag; avoid retaining pointers. A dedicated logger thread drains completed entries every 250ms using stable SFPROBE prefixes in the existing LiquidDock4 tag; avoid per-frame persistent file writes, synchronous heap/object allocations and logging while holding native locks. A stopped observer must check a cheap atomic state and become a no-op. Do not claim this removes the inline trampoline until process restart. Test with one gesture per launch. Summary states reserved/emitted/dropped and capacity truncation. Parent supplies timing, not guessed endpoint duration.
5. Tests: default off; expiry without callback; finite exactly 256 total reservations across concurrent producers; first-entry time atomically assigned; invalid tag, missing object, truncated process read, NaN, Inf, negative size, overflow and failed mapping rejected; rect for (100,200,20,40) = (90,180,110,220); distinction between receipt, converted rect and requests; changed body/hash rejected, correct exact body accepted, no hook retries after uncertainty; no code-path changes to SF strategy/local fallback. Run existing host suite plus ARM64 NDK release/debug build; then verify default-disabled build behavior and opt-in single test gesture on the actual 1383 launcher. Compare Perfetto frame timing with diagnostic disabled/enabled to ensure the probe is not itself perturbing callback cadence.

Suggested event output (illustrative):
```
event=arm build=1383 capacity=256 deadline_ms=120000
t_ns=... event=callback_receipt n=...
t_ns=... event=rect_px left=... top=... right=... bottom=...
t_ns=... event=claim_request
t_ns=... event=icon_create_request
t_ns=... event=icon_draw_request
t_ns=... event=icon_release_request
event=summary received=... converted=... rejected=... truncated=... duration_ms=...
```

## No-code device check before any inline probe

Read vendor logcat (app-only gate strings, `SfAnim`, `canUseSfMode`, `SfAppOnlyStart`, ownership/bitmap events); don't clear existing logs. Run app open then return by gesture, once each from an ordinary icon and from a no-source case. Inspect availability of SurfaceFlinger layer/transaction tracing on the user's actual device (capture only app/home/animation layers and redact private layer names before sharing); compare trajectory, layer local bounds, alpha and layer ownership with captured timestamps. If actual SF icon is a separate bitmap surface, if callback timing is sparse, or if the home surface is not composited, this is evidence against a true traveling local glass effect merely by hooking static icon material. No strategy change is justified by this diagnostic alone.

Environment verification: no Android NDK or ARM64 compiler available in this cloud computer, no adb command or device there. The isolated prototype is not claimed runtime-working; ARM64 CI and actual device validation are still needed. Full host regression suite passed using the repository's synthetic heap fixture option for four existing layout tests (the sandbox denies self process_vm_readv with EPERM); all other tests used their normal mode. All six executable symbol addresses, lengths, SHA-256 and full ELF SHA-256 were independently rechecked from the pinned binary. No proprietary binary copied into the worktree.

After installing the combined ARM64 test APK, enable Prismal, icon glass, icon return fade and **模块日志 → 运行诊断 → 诊断日志**. Start the host log before using the module’s normal launcher restart control. Run one ordinary workspace icon app-launch and gesture-return as soon as the launcher is ready, then observe a 4×2 folder while still, sliding and dragging. This command captures both independent diagnostics:
```sh
timeout 65s adb logcat -T 1 -v monotonic -s LiquidDock4:I '*:S' \
  | grep --line-buffered -E 'preview diag|SFPROBE' > ld-combined.txt
```
Keep normal settings and SF strategy unchanged during the test. Disable diagnostic logging and restart Launcher to remove the probes afterwards. The combined draft is not a visual fix or a release build.


## Prismal fade-gate companion (same explicit diagnostic opt-in, no policy change)

The renderer records a bounded set (512 maximum) of completed 20 ms monotonic buckets from actual existing Prismal render calls and UBO bindings, independent of the detector's inferred frame clock. A bucket is sampled at most once per second during uninteresting baseline and at full bucket rate near SF events or during fade arming/changing alpha. This is a sampling interval, not a display frame label. The logger uses the same CLOCK_MONOTONIC source and SFPROBE tag; final unfinished thread-local bucket is intentionally not published. Both diagnostics stop when the SF probe expires or reaches its sample budget. No object IDs, coordinates for other icons, surfaces, package names, or screenshots are recorded.

Read fade_config, fade_bucket and fade_summary. The counts distinguish size-classified small icon render calls vs icon scope, enabled flags at render and at actual UBO bind, render/bind scope masks, nested scope/flag mismatches, valid scale samples, intended fade multiplier below one, observed original versus modified alpha, and arm/close/consecutive/previous-icon/scroll gates. The inferred frame clock age is independent of time bucket progression; a long age with actively counted draws indicates the existing pass-pointer/time detector is stale, not absent rendering. Scope masks use LD_GLASS_SCOPE_* indices from the current source, and zero value with corresponding sample count zero is not a measured alpha or scale. Render calls and UBO observations do not alone prove actual composited visual output.

The host synthetic UBO test verifies identical output bytes for the same fade state with diagnostic disabled and enabled, including a nontrivial alpha change from 0.75 to zero; it does not simulate a compositor SF return. The pure aggregation test verifies scope/flag/scale/alpha counters, high-vs-baseline selection and hard capacity. No changes to existing return fade thresholds, policy, UBO writes or sampling settings.
