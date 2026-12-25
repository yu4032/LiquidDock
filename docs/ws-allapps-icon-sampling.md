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

## Scope and policy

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

## Validation

Run Linux host tests and the optimized CI build. On the same 120 Hz
device, repeat identical enter/exit sequences with icon glass on and
motion-quality enabled. Confirm the low-rate `ws icon fade sampling`
witness, compare GPU completion tails and buffer waits, and inspect both
transition directions, resting glass, and unrelated ordinary desktop
draws. Do not count an unchanged or absent fade witness as visual success.
