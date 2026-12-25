# Workstation icon-glass transition sampling (8.01.03.1383)

## Evidence

On the 120 Hz workstation capture, with full-resolution live icon glass
(`override=1, icon_downsample=0`), the 2 s trace contains 14 GPU completion
intervals above 8.33 ms (maximum 11.27 ms) and 21 buffer-release waits
totalling 75.4 ms. With icon glass disabled there are no intervals above
8.33 ms or buffer-release waits. The first 400 ms accounts for 12 of the
14 over-budget intervals. Stock sampling removes over-budget GPU intervals
in the supplied comparison but still incurs buffer waits; switching to the
window-background cache indiscriminately is not a complete remedy.

The raster profile shows AcquireGlassBlurTextures inside DrawHyperMaterial,
with ComposeTextures, LMBlur and RestoreClipState. The full-resolution
live path cannot reuse the window PassBlur cache: negative pass_blur_rate
keeps the per-icon capture identity, and the engine ends the inline pass
before the capture. On 1383:

- DrawHyperMaterial saves input s0 at 0xc3c23c and multiplies it by the
  top clip's float at +0x58 (0xc3dcd8–0xc3dcdc). It forwards the original s0
  into Acquire at 0xc3f278–0xc3f29c.
- Acquire saves the same float at 0xc45990, reads clip opacity at 0xc45fc4,
  multiplies them at 0xc46094, and stores the compositing value at 0xc46130.
  It is not the Compose resolution.
- Acquire supplies the vendor spatial multiplier 0.25 in s0 to
  ComposeTextures at 0xc46ed4/0xc46ef4. The existing Compose hook verifies
  the dimension calculation and implements the stationary-quality setting.

## Scope and policy (superseded CI282 experiment)

For an exact ordinary icon draw in workstation mode on the attested engine,
use the *current* draw's native partial opacity as the fade witness. With
the existing motion-quality option enabled and stationary override active,
cap the live Compose texture multiplier at 0.5 (never raise a lower user
selection). Preserve the native compositing alpha. Leave the per-icon
live rate and background source intact; do not force the shared wallpaper
path, skip a glass draw, or alter retained visibility. As soon as the
draw is opaque, the stationary sampling target applies again. No timer,
page latch, new AOT hook or persistent animation flag is used. Other draws,
unknown engines and explicit shared sampling use existing behavior.

The actual frame-time benefit is a device-validation question: this change
reduces Compose pixel work (at a 1.0 stationary multiplier, nominally
75% during qualifying fades) but does not remove every per-icon EndPass.
It cannot accelerate a wholly opaque motion by the fade witness alone.

## Validation (CI282 experiment)

Run Linux host tests and the optimized CI build. On the same 120 Hz
device, repeat identical enter/exit sequences with icon glass on and
motion-quality enabled. Confirm the low-rate `ws icon fade sampling`
witness, compare GPU completion tails and buffer waits, and inspect both
transition directions, resting glass, and unrelated ordinary desktop
draws. Do not count an unchanged or absent fade witness as visual success.

## CI282 follow-up: measured UI bottleneck

CI282 device logs show the partial-opacity witness active, but enter/exit
and page swipes still drop frames. Six consecutive initial-owner misses
at 93160.305–93160.321 each visit the same 6000 nodes, with 25 unsupported
visitors and 3860 checked reads per scan. Recorded walk times sum to
19.670 ms; this is already over two 120 Hz frame budgets, before rendering.
The scan cannot identify newly materialized AllApps backdrops past the
bounded tree prefix.

On the exact 1383 AOT, RenderObjectElement.mount and .update call
_updateRenderObjectCreatorForTrace with a live renderElement (LR 13170e0
and 13113c4). The stock helper allocates a DebugCreator at 13114b8,
stores the Element at +7, and stores it into RenderObject +17 with the
existing GC write barrier. RenderBackdropFilter.paint copies the value
to BackdropFilterLayer +3f at 1254298, again using the stock write barrier.
The two trace guards normally prevent this metadata from being populated.

Selectively route only workstation BackdropFilter elements through the
stock helper body, reusing an already-current creator. Enable the stock
paint copy (one attested guard word), without enabling global tracing or
retaining native pointers to Dart objects. Both renderer and layer have
the normal Flutter-managed creator lifetime; unmount invalidates the
element's widget/render references. On lookup verify exact creator CID,
current Element.widget and RenderObject CIDs, layer handle and recipe,
and then run the pre-existing full owner ancestry witness. No raw native
reference is kept after the callback. An unavailable or stale creator
still uses the original checked fallback, never a guessed owner.

The unsuccessful half-resolution trial is withdrawn; native opacity
preservation is retained. Sampling quality and backdrop source are
otherwise unchanged. The new owner batch diagnostics distinguish
direct lookups and full walks even during subsequent AllApps paging.
This fixes the observed repeated UI traversal by avoiding it on the
attested direct path. It does not claim that GPU EndPass/Compose cost
has vanished: real-device validation must compare both actual direct
lookup admission and frame timing for enter/exit and page swipes.

The `ws icon acquire batch` diagnostic additionally reports the actual native live-rate draws, Compose and reflect calls, and synchronous Acquire wall time, at most twice per second on the rendering thread. It measures CPU-side capture work, not GPU execution or FPS; compare against the existing atrace GPU completion and buffer-release intervals.

## CI283 follow-up: coalescing live capture

CI283's 24 lookup batches show direct=142, walk=0, so the owner
traversal is no longer the measured bottleneck. During opening the native
Acquire wall total reached 207.022 ms per 500 ms; during paging the log
records 3066 Compose/Reflect pairs over two seconds. These are inclusive
CPU wall times, not GPU timestamps.

The exact 1383 engine's Acquire/QueryGlassCache/TryGet/Remove paths were
cross-checked against disassembly. Negative-rate keys use a live canvas
capture; native cache lookup checks padded rectangle containment and
wallpaper generation, and returns native per-request UV geometry. Rate
zero and merely adjusting the grouped blur ID do not solve this workload.
An exact AllApps owner witness and root-frame scope allow a private
negative-rate cache entry: the first icon retains original capture, one
union is captured before its draw, then contained icons sample that
same live background. This deliberately excludes earlier icon draws from
the shared background, rather than reproducing their incidental feedback.
It retains full-resolution sampling and does not substitute wallpaper.
No cached native texture pointer crosses frames. Incompatible material,
transform, render pass, scale, or geometry declines to the ordinary path.

The 24-icon synthetic model counts two producers instead of 24 once
the preceding frame supplies bounded union geometry. The native ABI
mock checks shared reference ownership transfer and miss fallback. This
is a capture-count model, not a device FPS measurement; exact admission
and performance on real animation frames are still to be verified.

## CI284 follow-up: skip glass during stock AllApps motion

Device feedback: shared capture did not resolve severe jank. Remove the
experimental capture-sharing implementation, retaining the exact owner
linkage. The user now prefers no icon glass during animation.

The 1383 AOT controller fields are sampled once in RenderView.compositeFrame:
live AllApps visibility/open state, background progress, active or pending
Folme Values (including staggered icon entries), and the sole current
PagePosition.isScrollingNotifier. Page alignment admits the terminal frame
even if the scrolling notifier has not yet reset. Detached/unknown state
clears the scalar on every sample; there is no persistent hide latch or
filter mutation. An actual partially opaque AllApps draw also qualifies.

The sole native DrawHyperMaterial caller in Canvas::SaveLayer tests its
Boolean result at c3580c. Returning true follows c35810's stock Canvas::Save
and opacity/clip-state bookkeeping, leaving icon children intact but avoiding
the original backdrop capture and drawing. Only exact verified icon owners
with GLOBAL/ICON material scope qualify. During positive AllApps motion
ordinary desktop icon backgrounds may also be skipped as they transition;
explicit folders, widgets, Dock and popup materials and contradictory owners
are excluded. Exact engine attestation includes SaveLayer, DrawHyperMaterial
and FindGlassFilter. Unknown/unmatched inputs use the stock path. No glass
quality or downsample setting is changed, and normal draws automatically
resume when the live animation witness clears. Real device frame timing and
the final visible scene still require verification.

## Configurable pause

After CI285 improved performance on the device, expose the same AllApps
animation pause under the icon-glass page, enabled by default, with live
configuration. The preference is `liquid_os4_ws_allapps_pause_glass`;
native `prismal_ws_allapps_pause_glass` defaults to one when absent from
older configs. Disabling immediately inhibits both the motion observer's
heap reads and the native glass bypass; no hook is removed/reinstalled.
The setting is independent of sampling/downsample and retains CI285's
workstation AllApps scope (entry, exit and paging).

## Folder and drawer regression follow-up

The current device log identified `preview motion UI disabled: mismatch
+1d3c514`. The AllApps entry hook had changed the compositeFrame region
that the folder preview installer independently attests. Both consumers
now attach to one attested FlutterView.render scene observer with separate
readiness, and compositeFrame remains pristine. AllApps suppression is
restricted to exact AllApps icon ownership and rejects any folder owner.

Slim 2x1 / 1x2 preview sources use the large-span predicate and the
corresponding distinct render kind. Singleton-axis geometry is supported;
a stock resize transition with mismatched actual icon/geometry counts
still declines rather than inventing or truncating slots.

In the ordinary drawer (laptop=0), 11 observed owner lookups visited 49,199
nodes with 78.796 ms aggregate CPU walk time, including an individual
12.965 ms walk. Extend the exact stock creator route to ordinary mode
without changing its ABI, class/caller/recipe checks. For exact small icon
draws only, normalize inherited WIDGET/GLOBAL material scope to ICON;
raw scope metadata, sampling and wallpaper routing remain unchanged.

The ordinary drawer's stock TopFadeMask can isolate child painting from
the separately composed drawer background. The user wants to retain the
native fade, so no mask bypass or wallpaper substitution is made. Obtaining
the correct parent background through that isolation remains a separate
rendering investigation. The fixes above do not claim to resolve that
source mismatch or to measure real device FPS.

## Ordinary drawer: sampling parent without removing fade

The stock TopFadeMask builds a ShaderMaskLayer, whose paint saves an
isolated transparent child before painting icons and applies its mask
afterward. The ordinary drawer background is independently composed
(image, color/opacity, and optional blur). Sampling only the child plus
raw wallpaper is not equivalent to sampling that actual parent. Prefill
of the masked child was explicitly rejected: for translucent parent B,
foreground I, and mask m, it adds m*(1-I.a)*(1-B.a)*B relative to stock.
The mask itself remains unchanged.

The 1383-only implementation proves the exact TopFadeMask builder and
RenderObject/LayerHandle, tags its fresh native CanvasGradient peer,
then follows the stock pushShaderMask to the native mask layer. Native
Paint/SaveLayerEntry/Builder records identify the exact immutable plain
SaveLayer op (opcode 81, 40 bytes); use actual DisplayList IDs and destructor
cleanup, not geometric guesses or modified operations. A verified
dispatcher scopes that exact SaveLayer and its restore.

Only a present-frame root parent is admitted. Native FlipBackdrop resolves
that parent before the mask child is created; retain its texture only
while the matching parent/child pass and target remain owned. Existing
Compose receives the same absolute crop, wallpaper and wallpaper
transform; only its backdrop texture and origin become the retained
parent. Thus the native premultiplied parent-over-wallpaper shader is
used as a sampling path, without painting the background into the mask.
The private negative cache namespace retains per-icon IDs within the
verified frame, restores the filter setting and removes its recorded
keys through native Remove at the next matching root scope. Unknown
identity, non-root parent, aliasing, unsupported crop/ID or invalid
result declines without using guessed wallpaper. The folder preview's
shared builder verification hashes the authorized full post-hook body,
not an unconditional attestation bypass.

Focused fixtures exercise both native/managed object lifetimes, immutable
op transfer, deferred delegates, parent pass ownership, cache cleanup,
invalid scope/geometry and full post-hook digest. Device admission,
appearance and frame timing still require verification. No native fade
change or guessed fallback source is introduced.

## Intermittent parent/wallpaper follow-up (CI288 device)

CI288 could admit the first mask of a frame and reject any subsequent
category mask, reject absent/zero native operation IDs, and allow stock
pre-Acquire group/stack cache shortcuts. The stock category builder
creates a TopFadeMask for each category, including those temporarily
coexistent during a horizontal transition. Its widget remains present
when the fade ratio is inactive and the native layer is not painted.
Therefore the icon's drawer identity must be independent of active
mask state. Add exact owner state 5 (ordinary drawer) obtained only
through the current validated TopFadeMask builder ancestor; keep
workstation, ordinary home and conflicting ownership distinct.

For such a drawer draw, live source routing is independent of sampling
quality: the icon downsample preference selects the native 0.25 scale,
not wallpaper-only rate-zero cache. Temporarily set live rate during
the exact native draw, then restore it; honor explicit fixed-wallpaper
policy. Exact stock pre-Acquire TryGet/Query caller sites decline to
normal Acquire only for this drawer identity. A private first/retry
lookup also misses only when its precise native key matches the
transaction. This ensures invalid cached child content is not accepted
merely because the cache returned a texture.

Sequential root masks use up to eight separately keyed capture scopes
per frame, and failed first scopes do not block subsequent siblings;
only previous-frame keys of the current live ContentContext are removed.
Absent optional IDs are native key zero, valid within a single immutable
parent scope; mutable direct-root zero-ID captures always miss. When a
mask is inactive, exact drawer root draws use a separate private cache
and attest that native Compose's real root texture was sampled. A native
empty wallpaper input remains empty (the verified single-source shader
uses the same crop/offset); no synthetic wallpaper is introduced. Nested
unproven parents, unavailable/aliased textures and unsupported engine
regions still decline safely. Low-rate outcome counters distinguish
valid captures, fallback and native retries without affecting rendering.

## Ordinary drawer: defer redundant child resolve and clip replay

CI291 stabilized the parent source; the user confirmed scrolling no longer
switches to wallpaper. Native Acquire still calls GetRenderPass at c467c8,
EndPass(false) at c467dc, GetRenderPass at c46c80 and RestoreClipState at
c46cb0 on its child-capture miss route. The actual Compose call at c46ef4
replaces that resolved child texture with the already available immutable
mask-parent texture. A direct-root draw is different: its source is mutable
and still needs the stock resolve.

The independently attested stock branch c46754 -> c46cb4 also leaves the
child pass open before the same AutoCommandBuffer construction. Here we
use two function-level hooks rather than changing the vendor rate, branch,
clipping geometry, crop, shader, resolution, fade, or texture lease API.
The new policy applies only to a fresh private native key in a verified
mask-parent transaction. The exact native caller stack contains the actual
negative rate at +480, key at +1248, four int64 crop components at
+528/536/544/552 and ClipRestoreInfo at +640 (the float crop is computed from
these integers at c46e78..c46e9c). Require the same current Canvas, contexts,
parent and non-aliasing current/alternate descendant textures, current
InlinePassContext and current RenderPass. A duplicate native key may replace
an existing lease; it must keep the stock EndPass. ID0 is allowed only for
its first reservation in that scope, never reused for an elided producer.

EndPass and RestoreClipState are a paired, call-local decision. The second
native GetRenderPass returns the existing active pass (d88b80..d88ba8); no
clip replay is needed on that same pass. Validate the same crop and pass again
at Compose. If the proof no longer holds, recover the exact native EndPass,
GetRenderPass and RestoreClipState with the original stack ClipRestoreInfo.
If safe recovery is impossible, reject Compose with both native inputs empty
and let Acquire use its ordinary failure path; never sample unresolved child
color. No pointers are held after the native transaction. The remaining
Compose, blur, reflection, shadow, original gradient, actual mask/leaf closes
and all native cache key/lease operations are unmodified. The already-attested
parent resolve is enqueued before the new offscreen AutoCommandBuffer, and
native acquisition of unique output cache leases is retained at c4798c and
c479ac; no current-scope manual eviction is added. Real Vulkan timing and
lease/command ordering still require device validation.

Install after the icon-clip exact region gate (it hashes RestoreClipState),
before hooking Acquire; incomplete installation stays inactive. The host
fixture checks actual-crop and native-key witnesses, pass/alias/root rejection,
fresh versus repeated keys, matching restore, successful Compose, recovery,
failed recovery and transaction cleanup. The `drawer capture batch` now
reports `endpass_seen`, `endpass_elided`, `recovered`, and `reuse_failed`.
These are real admission counts, not GPU time. The prerequisite dependency
model for 32 mask-parent misses found 32 redundant EndPass boundaries
removed with identical modeled pixels; it does not predict device FPS.

## Drawer scroll shadow: nested rectangular viewport proof

After CI293 the user observed improved performance, but the exterior shadow
was visible only at zero vertical displacement. An earlier ordinary-drawer
log already showed stage33 at depth 2 on a full-size 1880x3008 target (e.g.
101078.738 and 101119.842). This is the rejected preceding GPU clip replay,
not a material parameter or sampling-color change. When TopFadeMask is
active, the viewport can produce a genuine rectangle GPU replay inside the
mask's child pass. The former FillRect producer records only depth 0 and
`ld_icon_rect_witness_match` rejects every nested depth, even with an exact
rectangular native producer. The host regression recreates this failure with
a nonzero mask origin and full target: it fails before the nested witness,
then admits a bounded exterior scissor after the same exact witness.

Track bounded same-frame FillRect witnesses by native subpass depth and
replay index (a sparse 32-entry nested pool; preserve the existing root
bank). The exact 1383 EntityPassClipStack PushSubpass/PopSubpass functions
invalidate a new or popped depth and all descendants, even when native
allocator addresses and bytes happen to be identical across sibling masks.
Native ClipGeometry at c3956c..c396d0 subtracts the saved target origin from
its frozen transform; preserve raw bounds in global coordinates, verify the
actual pass-local replay matrix, and match every ancestor's actual retained
coverage. Nested admission is disabled if either lifecycle hook cannot be
attested/installed, the depth transition is unexpected, or a slot is missing.
No round, difference, unknown or stale clip is widened. Native body, fade
mask, real target bounds and actual ancestor clipping remain unchanged.
Tight icon-sized targets still cannot truthfully admit exterior geometry;
this change does not pretend a larger scissor can create missing pixels.
