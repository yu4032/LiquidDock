#ifndef LD_OS4_GLASS_GATES_H
#define LD_OS4_GLASS_GATES_H
#include <stdint.h>
#include "dart_heap.h"

/* These functions return Dart canonical bool objects, not C booleans:
 * x22+0x20 is true, x22+0x30 false. The extended wrappers call their vendor
 * bodies first so cache initialization and Flutter reactive dependencies stay
 * registered, then remove the capability result as a rendering gate. */
static volatile uint8_t g_os4_glass_override __attribute__((used));
static volatile uint8_t g_os4_widget_glass_override __attribute__((used));
static volatile uint8_t g_os4_large_folder_glass_override __attribute__((used));
static volatile uint8_t g_os4_maml_blur_override __attribute__((used));
static volatile unsigned g_os4_glass_calls[3] __attribute__((used));
static void *g_os4_glass_original[3] __attribute__((used));
static bool g_os4_glass_installed;
static bool g_os4_glass_attempted;
static void *g_os4_render_gate_original[9] __attribute__((used));
static volatile uint16_t g_os4_render_gate_mask __attribute__((used));
static bool g_os4_render_gates_installed;
static void *g_orig_passblur_supported __attribute__((used));
static bool g_passblur_supported_installed;
static volatile uint32_t g_os4_recents_blur_percent __attribute__((used)) = 100;
static void *g_orig_recents_blur_radius __attribute__((used));
static volatile uint32_t g_os4_allapps_blur_percent __attribute__((used)) = 100;
static void *g_orig_allapps_blur_radius __attribute__((used));
static volatile uint32_t g_os4_ws_allapps_blur_percent __attribute__((used)) = 100;
static void *g_orig_ws_allapps_blur_build __attribute__((used));
static void *g_orig_ws_allapps_fast_blur __attribute__((used));
static void *g_orig_ws_fast_blur __attribute__((used));
static volatile uint32_t g_os4_folder_blur_percent __attribute__((used)) = 100;
static void *g_orig_folder_blur_radius __attribute__((used));
static volatile uint32_t g_os4_shortcut_blur_percent __attribute__((used)) = 100;
static volatile uint32_t g_os4_shortcut_popup_glass_enabled __attribute__((used)) = 0;
static volatile uint32_t g_os4_shortcut_popup_dark_mode __attribute__((used)) = 0;
static volatile uint32_t g_ld_shortcut_menu_open __attribute__((used)) = 0;
static void *g_orig_shortcut_blur_params __attribute__((used));
static void *g_orig_shortcut_blur_radius __attribute__((used));
static void *g_orig_shortcut_is_dark __attribute__((used));
static void *g_orig_shortcut_show_overlay __attribute__((used));
static void *g_orig_shortcut_hide_overlay __attribute__((used));
static void *g_orig_shortcut_divider_stacked __attribute__((used));
static void *g_orig_shortcut_divider_mirror __attribute__((used));
static void *g_orig_widget_enforced_radius __attribute__((used));
static volatile double g_widget_enforced_radius_override __attribute__((used));

__attribute__((used,naked)) static void repl_widget_enforced_radius(void)
{
    __asm__ volatile(
        "adrp x9, g_widget_enforced_radius_override\n"
        "add x9, x9, :lo12:g_widget_enforced_radius_override\n"
        "ldr d0, [x9]\n"
        "fcmp d0, #0.0\n"
        "b.le 1f\n"
        "ret\n"
        "1: adrp x16, g_orig_widget_enforced_radius\n"
        "add x16, x16, :lo12:g_orig_widget_enforced_radius\n"
        "ldr x16, [x16]\n"
        "br x16\n"
    );
}

__attribute__((used,naked)) static void repl_os4_allapps_blur_radius(void)
{
    __asm__ volatile(
        "adrp x9, g_os4_allapps_blur_percent\n"
        "add x9, x9, :lo12:g_os4_allapps_blur_percent\n"
        "ldar w9, [x9]\n"
        "cmp w9, #100\n"
        "b.hs 1f\n"
        "ucvtf d1, w9\n"
        "mov w10, #100\n"
        "ucvtf d2, w10\n"
        "fdiv d1, d1, d2\n"
        "fmul d0, d0, d1\n"
        "1: adrp x16, g_orig_allapps_blur_radius\n"
        "add x16, x16, :lo12:g_orig_allapps_blur_radius\n"
        "ldr x16, [x16]\n"
        "br x16\n"
    );
}

/* LaptopAllAppsBlurBackground.build returns Obx whose closure context[0] holds
 * boxed Double(dpr), which is ONLY multiplied by 26.0 * progress for blurRadiusPx. */
__attribute__((used,naked)) static void repl_os4_ws_allapps_blur_build(void)
{
    __asm__ volatile(
        "stp x29, x30, [x15, #-0x10]!\n"
        "mov x29, x15\n"
        "adrp x16, g_orig_ws_allapps_blur_build\n"
        "add x16, x16, :lo12:g_orig_ws_allapps_blur_build\n"
        "ldr x16, [x16]\n"
        "cbz x16, 2f\n"
        "blr x16\n"
        "cbz x0, 2f\n"
        "adrp x9, g_os4_ws_allapps_blur_percent\n"
        "add x9, x9, :lo12:g_os4_ws_allapps_blur_percent\n"
        "ldar w9, [x9]\n"
        "cmp w9, #100\n"
        "b.hs 2f\n"
        "ldur w10, [x0, #0xb]\n"
        "add x10, x10, x28, lsl #32\n"
        "tbz w10, #0, 2f\n"
        "ldur w11, [x10, #0x17]\n"
        "add x11, x11, x28, lsl #32\n"
        "tbz w11, #0, 2f\n"
        "ldur w12, [x11, #0xf]\n"
        "add x12, x12, x28, lsl #32\n"
        "tbz w12, #0, 2f\n"
        "ldur d0, [x12, #7]\n"
        "cbnz w9, 1f\n"
        "movz x13, #0x3f40, lsl #48\n"
        "fmov d0, x13\n"
        "b 3f\n"
        "1: ucvtf d1, w9\n"
        "mov w13, #100\n"
        "ucvtf d2, w13\n"
        "fdiv d1, d1, d2\n"
        "fmul d0, d0, d1\n"
        "3: stur d0, [x12, #7]\n"
        "2: mov x15, x29\n"
        "ldp x29, x30, [x15], #0x10\n"
        "ret\n"
    );
}

/* BlurUtilities.fastBlurWhenEnterOrExitAllApps takes progress (0..1) in d0 and
 * drives window-level system blur (BlurUtils.setBackgroundBlurRadius). */
__attribute__((used,naked)) static void repl_os4_ws_allapps_fast_blur(void)
{
    __asm__ volatile(
        "adrp x9, g_ws_is_laptop_mode\n"
        "add x9, x9, :lo12:g_ws_is_laptop_mode\n"
        "ldar w10, [x9]\n"
        "cbz w10, 2f\n"
        "adrp x9, g_os4_ws_allapps_blur_percent\n"
        "add x9, x9, :lo12:g_os4_ws_allapps_blur_percent\n"
        "b 3f\n"
        "2: adrp x9, g_os4_allapps_blur_percent\n"
        "add x9, x9, :lo12:g_os4_allapps_blur_percent\n"
        "3: ldar w9, [x9]\n"
        "cmp w9, #100\n"
        "b.hs 1f\n"
        "ucvtf d1, w9\n"
        "mov w10, #100\n"
        "ucvtf d2, w10\n"
        "fdiv d1, d1, d2\n"
        "fmul d0, d0, d1\n"
        "1: adrp x16, g_orig_ws_allapps_fast_blur\n"
        "add x16, x16, :lo12:g_orig_ws_allapps_fast_blur\n"
        "ldr x16, [x16]\n"
        "br x16\n"
    );
}

/* BlurUtilities.fastBlur takes ratio (0..1) in d0 and sets SurfaceFlinger
 * window backgroundBlurRadius (used by Workstation AllApps via LaptopGetXController). */
__attribute__((used,naked)) static void repl_os4_ws_fast_blur(void)
{
    __asm__ volatile(
        "adrp x9, g_ws_is_laptop_mode\n"
        "add x9, x9, :lo12:g_ws_is_laptop_mode\n"
        "ldar w10, [x9]\n"
        "cbz w10, 1f\n"
        "adrp x9, g_os4_ws_allapps_blur_percent\n"
        "add x9, x9, :lo12:g_os4_ws_allapps_blur_percent\n"
        "ldar w9, [x9]\n"
        "cmp w9, #100\n"
        "b.hs 1f\n"
        "ucvtf d1, w9\n"
        "mov w10, #100\n"
        "ucvtf d2, w10\n"
        "fdiv d1, d1, d2\n"
        "fmul d0, d0, d1\n"
        "1: adrp x16, g_orig_ws_fast_blur\n"
        "add x16, x16, :lo12:g_orig_ws_fast_blur\n"
        "ldr x16, [x16]\n"
        "br x16\n"
    );
}

__attribute__((used)) static double ld_folder_blur_pre(uintptr_t ctrl, uintptr_t null_obj,
                                                   uintptr_t x28, double prog)
{
    uint32_t pct = __atomic_load_n(&g_os4_folder_blur_percent, __ATOMIC_ACQUIRE);
    if ((ctrl & 1u) && (uint32_t)ctrl != (uint32_t)null_obj && ctrl >= 0x100000u) {
        uint32_t rx_w = 0;
        if (ld_read_heap(ctrl + g_ld_off.folder_blur_in_laptop, &rx_w, sizeof rx_w) &&
            (rx_w & 1u) && rx_w != (uint32_t)null_obj) {
            uintptr_t rx = (uintptr_t)rx_w + (x28 << 32);
            uint32_t val_w = 0;
            if (!ld_dart_is_ro_addr(rx) &&
                ld_read_heap(rx + g_ld_off.rx_value, &val_w, sizeof val_w) &&
                val_w == (uint32_t)(null_obj + 0x20u)) {
                /* Force FolderClingBlurWidget to use the normal blur mode (+0x13 = 1)
                 * instead of the darkened laptop-AllApps fallback (+0x13 = 0). */
                uint32_t dart_false = (uint32_t)(null_obj + 0x30u);
                memcpy((void *)(rx + g_ld_off.rx_value), &dart_false, sizeof dart_false);
                static unsigned logs;
                if (logs++ < 6u) {
                    ld_blog("folder_blur_pre: cleared inLaptopAllApps on ctrl=0x%lx", (unsigned long)ctrl);
                }
            }
        }
    }
    return (pct < 100u) ? prog * ((double)pct / 100.0) : prog;
}

__attribute__((used,naked)) static void repl_os4_folder_blur_radius(void)
{
    __asm__ volatile(
        "stp x29, x30, [sp, #-0x30]!\n"
        "stp x0, x1, [sp, #0x10]\n"
        "stp x2, x15, [sp, #0x20]\n"
        "mov x0, x1\n"
        "mov x1, x22\n"
        "mov x2, x28\n"
        "bl ld_folder_blur_pre\n"
        "ldp x2, x15, [sp, #0x20]\n"
        "ldp x0, x1, [sp, #0x10]\n"
        "ldp x29, x30, [sp], #0x30\n"
        "adrp x16, g_orig_folder_blur_radius\n"
        "add x16, x16, :lo12:g_orig_folder_blur_radius\n"
        "ldr x16, [x16]\n"
        "br x16\n"
    );
}

/* BlurLayerParams.getShortcutShowParams returns BlurLayerParams* in x0 with blurRadius at [x0, #7]. */
__attribute__((used,naked)) static void repl_os4_shortcut_blur_params(void)
{
    __asm__ volatile(
        "stp x29, x30, [x15, #-0x10]!\n"
        "mov x29, x15\n"
        "adrp x16, g_orig_shortcut_blur_params\n"
        "add x16, x16, :lo12:g_orig_shortcut_blur_params\n"
        "ldr x16, [x16]\n"
        "cbz x16, 2f\n"
        "blr x16\n"
        "cbz x0, 2f\n"
        "adrp x9, g_os4_shortcut_blur_percent\n"
        "add x9, x9, :lo12:g_os4_shortcut_blur_percent\n"
        "ldar w9, [x9]\n"
        "cmp w9, #100\n"
        "b.hs 2f\n"
        "ldur d0, [x0, #7]\n"
        "ucvtf d1, w9\n"
        "mov w10, #100\n"
        "ucvtf d2, w10\n"
        "fdiv d1, d1, d2\n"
        "fmul d0, d0, d1\n"
        "stur d0, [x0, #7]\n"
        "2: mov x15, x29\n"
        "ldp x29, x30, [x15], #0x10\n"
        "ret\n"
    );
}

/* Epilogue-tail hook on BlurLayerParams.getShortcutShowParams (the 16 bytes
 * ending at `mov x15, x29; ldp x29, x30, [x15], #0x10; ret`). Avoids Dobby's
 * 16-byte prologue trampoline clobbering x17 across `add x17, x27, ...` at +0x0c.
 * Preserves x0 and d0 (pending stur d0, [x0, #0x27]); scales [x0, #7] (blurRadius)
 * using d1/d2/d3 before tail-branching to g_orig_shortcut_blur_params. */
__attribute__((used,naked)) static void repl_os4_shortcut_blur_params_ep(void)
{
    __asm__ volatile(
        "cbz x0, 1f\n"
        "adrp x9, g_os4_shortcut_blur_percent\n"
        "add x9, x9, :lo12:g_os4_shortcut_blur_percent\n"
        "ldar w9, [x9]\n"
        "cmp w9, #100\n"
        "b.hs 1f\n"
        "ldur d1, [x0, #7]\n"
        "ucvtf d2, w9\n"
        "mov w10, #100\n"
        "ucvtf d3, w10\n"
        "fdiv d2, d2, d3\n"
        "fmul d1, d1, d2\n"
        "stur d1, [x0, #7]\n"
        "1: adrp x16, g_orig_shortcut_blur_params\n"
        "add x16, x16, :lo12:g_orig_shortcut_blur_params\n"
        "ldr x16, [x16]\n"
        "br x16\n"
    );
}

/* BlurUtilities.getShortcutMenuBlurRadiusPx returns double blurRadius in d0.
 * When shortcut_popup_glass is enabled and Prismal is active, encode an exact
 * IEEE-754 fractional marker (+95/256 = 0.37109375, hex 0x3fd7c00000000000)
 * onto floor(d0) so _ImageFilter.__initBlurV2 recognizes the popup menu's
 * BackdropFilter and swaps it to a dedicated LD_GLASS_SCOPE_POPUP glass filter. */
__attribute__((used,naked)) static void repl_os4_shortcut_blur_radius(void)
{
    __asm__ volatile(
        "stp x29, x30, [x15, #-0x10]!\n"
        "mov x29, x15\n"
        "adrp x16, g_orig_shortcut_blur_radius\n"
        "add x16, x16, :lo12:g_orig_shortcut_blur_radius\n"
        "ldr x16, [x16]\n"
        "cbz x16, 1f\n"
        "blr x16\n"
        "1: adrp x9, g_os4_shortcut_popup_glass_enabled\n"
        "add x9, x9, :lo12:g_os4_shortcut_popup_glass_enabled\n"
        "ldar w9, [x9]\n"
        "cbz w9, 3f\n"
        "adrp x10, g_prismal_glass_active\n"
        "add x10, x10, :lo12:g_prismal_glass_active\n"
        "ldar w10, [x10]\n"
        "cbz w10, 3f\n"
        "frintm d1, d0\n"
        "fmov d2, #1.0\n"
        "fcmp d1, d2\n"
        "fcsel d1, d1, d2, ge\n"
        "movz x11, #0x3fd7, lsl #48\n"
        "movk x11, #0xc000, lsl #32\n"
        "fmov d2, x11\n"
        "fadd d0, d1, d2\n"
        "b 2f\n"
        "3: adrp x9, g_os4_shortcut_blur_percent\n"
        "add x9, x9, :lo12:g_os4_shortcut_blur_percent\n"
        "ldar w9, [x9]\n"
        "cmp w9, #100\n"
        "b.hs 2f\n"
        "ucvtf d1, w9\n"
        "mov w10, #100\n"
        "ucvtf d2, w10\n"
        "fdiv d1, d1, d2\n"
        "fmul d0, d0, d1\n"
        "2: mov x15, x29\n"
        "ldp x29, x30, [x15], #0x10\n"
        "ret\n"
    );
}

/* ShortcutMenuUtils.isDark returns Dart bool (x22+0x20 = true, x22+0x30 = false). */
__attribute__((used,naked)) static void repl_os4_shortcut_is_dark(void)
{
    __asm__ volatile(
        "adrp x9, g_os4_shortcut_popup_dark_mode\n"
        "add x9, x9, :lo12:g_os4_shortcut_popup_dark_mode\n"
        "ldar w9, [x9]\n"
        "cbz w9, 1f\n"
        "add x0, x22, #0x20\n"
        "ret\n"
        "1: adrp x16, g_orig_shortcut_is_dark\n"
        "add x16, x16, :lo12:g_orig_shortcut_is_dark\n"
        "ldr x16, [x16]\n"
        "cbz x16, 2f\n"
        "br x16\n"
        "2: add x0, x22, #0x30\n"
        "ret\n"
    );
}

__attribute__((used,naked)) static void repl_os4_shortcut_show_overlay(void)
{
    __asm__ volatile(
        "adrp x9, g_ld_shortcut_menu_open\n"
        "add x9, x9, :lo12:g_ld_shortcut_menu_open\n"
        "mov w10, #1\n"
        "stlr w10, [x9]\n"
        "adrp x16, g_orig_shortcut_show_overlay\n"
        "add x16, x16, :lo12:g_orig_shortcut_show_overlay\n"
        "ldr x16, [x16]\n"
        "cbz x16, 1f\n"
        "br x16\n"
        "1: ret\n"
    );
}

__attribute__((used,naked)) static void repl_os4_shortcut_hide_overlay(void)
{
    __asm__ volatile(
        "adrp x9, g_ld_shortcut_menu_open\n"
        "add x9, x9, :lo12:g_ld_shortcut_menu_open\n"
        "stlr wzr, [x9]\n"
        "adrp x16, g_orig_shortcut_hide_overlay\n"
        "add x16, x16, :lo12:g_orig_shortcut_hide_overlay\n"
        "ldr x16, [x16]\n"
        "cbz x16, 1f\n"
        "br x16\n"
        "1: ret\n"
    );
}

/* Mid-function hooks at `cmp w0, w16; b.ne` in ShortcutMenuStackedWidget/_Mirror._buildDivider:
 * x0 = ThemeData.brightness, x16 = Brightness.dark. Keep x16 intact; use x17 to branch to orig. */
__attribute__((used,naked)) static void repl_os4_shortcut_divider_stacked(void)
{
    __asm__ volatile(
        "adrp x9, g_os4_shortcut_popup_dark_mode\n"
        "add x9, x9, :lo12:g_os4_shortcut_popup_dark_mode\n"
        "ldar w9, [x9]\n"
        "cbz w9, 1f\n"
        "mov x0, x16\n"
        "1: adrp x17, g_orig_shortcut_divider_stacked\n"
        "add x17, x17, :lo12:g_orig_shortcut_divider_stacked\n"
        "ldr x17, [x17]\n"
        "br x17\n"
    );
}

__attribute__((used,naked)) static void repl_os4_shortcut_divider_mirror(void)
{
    __asm__ volatile(
        "adrp x9, g_os4_shortcut_popup_dark_mode\n"
        "add x9, x9, :lo12:g_os4_shortcut_popup_dark_mode\n"
        "ldar w9, [x9]\n"
        "cbz w9, 1f\n"
        "mov x0, x16\n"
        "1: adrp x17, g_orig_shortcut_divider_mirror\n"
        "add x17, x17, :lo12:g_orig_shortcut_divider_mirror\n"
        "ldr x17, [x17]\n"
        "br x17\n"
    );
}
static void *g_orig_recents_home_hold __attribute__((used));
static bool g_recents_blur_installed;
static bool g_recents_blur_attempted;
static void *g_orig_widget_init_miui_attr __attribute__((used));
static bool g_widget_init_miui_attr_installed;
static volatile uint8_t g_os4_big_folder_enabled __attribute__((used));
static void *g_orig_folder_corner_drag __attribute__((used));
static bool g_folder_corner_drag_installed;
static volatile uint8_t g_os4_widget_1x1_to_2x2_enabled __attribute__((used));
static void *g_orig_widget_resize[5] __attribute__((used));
static bool g_widget_resize_unlock_installed;

#define LD_OS4_WIDGET_INT_GATE(fn, idx, val) \
__attribute__((used,naked)) static void fn(void) { \
    __asm__ volatile( \
        "adrp x16, g_os4_widget_1x1_to_2x2_enabled\n" \
        "ldrb w16, [x16, :lo12:g_os4_widget_1x1_to_2x2_enabled]\n" \
        "cbz w16, 1f\n" \
        "adrp x16, g_ld_widget_native_resize_probe\n" \
        "ldrb w16, [x16, :lo12:g_ld_widget_native_resize_probe]\n" \
        "cbnz w16, 1f\n" \
        "mov x0, #" #val "\n" \
        "ret\n" \
        "1: adrp x16, g_orig_widget_resize\n" \
        "add x16, x16, :lo12:g_orig_widget_resize\n" \
        "ldr x16, [x16, #" #idx " * 8]\n" \
        "cbz x16, 2f\n" \
        "br x16\n" \
        "2: mov x0, #0\n" \
        "ret\n" \
    ); \
}

LD_OS4_WIDGET_INT_GATE(repl_os4_widget_resize_mode, 0, 3)
LD_OS4_WIDGET_INT_GATE(repl_os4_widget_min_w, 1, 1)
LD_OS4_WIDGET_INT_GATE(repl_os4_widget_min_h, 2, 1)
LD_OS4_WIDGET_INT_GATE(repl_os4_widget_max_w, 3, 4096)
LD_OS4_WIDGET_INT_GATE(repl_os4_widget_max_h, 4, 4096)

__attribute__((used,naked)) static void repl_os4_folder_corner_drag(void) {
    __asm__ volatile(
        "adrp x16, g_os4_big_folder_enabled\n"
        "ldrb w16, [x16, :lo12:g_os4_big_folder_enabled]\n"
        "cbz w16, 1f\n"
        "add x0, x22, #0x20\n"
        "ret\n"
        "1: adrp x16, g_orig_folder_corner_drag\n"
        "ldr x16, [x16, :lo12:g_orig_folder_corner_drag]\n"
        "cbz x16, 2f\n"
        "br x16\n"
        "2: add x0, x22, #0x30\n"
        "ret\n"
    );
}

#define LD_OS4_BOOL_GATE(fn, offset, orig_off, retval) \
__attribute__((used,naked)) static void fn(void) { \
    __asm__ volatile( \
        "adrp x9, g_os4_glass_calls\n" \
        "add x9, x9, :lo12:g_os4_glass_calls\n" \
        "ldr w10, [x9, #" #offset "]\n" \
        "add w10, w10, #1\n" \
        "str w10, [x9, #" #offset "]\n" \
        "adrp x16, g_os4_glass_override\n" \
        "ldrb w16, [x16, :lo12:g_os4_glass_override]\n" \
        "cbz w16, 1f\n" \
        "add x0, x22, #" #retval "\n" \
        "ret\n" \
        "1: adrp x16, g_os4_glass_original\n" \
        "add x16, x16, :lo12:g_os4_glass_original\n" \
        "ldr x16, [x16, #" #orig_off "]\n" \
        "cbz x16, 2f\n" \
        "br x16\n" \
        "2: add x0, x22, #" #retval "\n" \
        "ret\n" \
    ); \
}
LD_OS4_BOOL_GATE(repl_os4_glass_supported, 0, 0, 0x20)
LD_OS4_BOOL_GATE(repl_os4_hyper_supported, 4, 8, 0x20)
LD_OS4_BOOL_GATE(repl_os4_material_enabled, 8, 16, 0x30)

#define LD_OS4_RENDER_GATE_VAR(fn, orig_off, var) \
__attribute__((used,naked)) static void fn(void) { \
    __asm__ volatile( \
        "stp x29, x30, [x15, #-0x10]!\n" \
        "mov x29, x15\n" \
        "adrp x16, g_os4_render_gate_original\n" \
        "add x16, x16, :lo12:g_os4_render_gate_original\n" \
        "ldr x16, [x16, #" #orig_off "]\n" \
        "cbz x16, 1f\n" \
        "blr x16\n" \
        "b 2f\n" \
        "1: add x0, x22, #0x20\n" \
        "2: adrp x9, " #var "\n" \
        "ldrb w9, [x9, :lo12:" #var "]\n" \
        "cbz w9, 3f\n" \
        "add x0, x22, #0x20\n" \
        "3: mov x15, x29\n" \
        "ldp x29, x30, [x15], #0x10\n" \
        "ret\n" \
    ); \
}

#define LD_OS4_RENDER_GATE(fn, orig_off) \
    LD_OS4_RENDER_GATE_VAR(fn, orig_off, g_os4_glass_override)
#define LD_OS4_WIDGET_RENDER_GATE(fn, orig_off) \
    LD_OS4_RENDER_GATE_VAR(fn, orig_off, g_os4_widget_glass_override)

LD_OS4_RENDER_GATE(repl_os4_blur_supported, 0)
/* Keep Flutter-side MAML/widget blur backdrop at vendor value so special-shape widgets
 * avoid unclipped square fill; OS4 widget glass is gated by isGlassOs4SupportedSync. */
LD_OS4_RENDER_GATE_VAR(repl_os4_maml_blur_supported, 8, g_os4_maml_blur_override)
LD_OS4_RENDER_GATE(repl_os4_any_material_active, 16)
LD_OS4_WIDGET_RENDER_GATE(repl_os4_widget_material_active, 24)
LD_OS4_RENDER_GATE(repl_os4_three_layer_blur_supported, 32)
LD_OS4_RENDER_GATE_VAR(repl_os4_folder_blur_supported, 40, g_os4_large_folder_glass_override)
LD_OS4_WIDGET_RENDER_GATE(repl_os4_widget_glass_supported, 48)
LD_OS4_RENDER_GATE(repl_os4_press_light_supported, 56)
LD_OS4_RENDER_GATE(repl_os4_hyper_material_effective, 64)

/* PassBlurBackgroundLight.supported is a separate renderer-version gate.
 * Keep its original initialization, then enable the native PassBlur path. */
__attribute__((used,naked)) static void repl_os4_passblur_supported(void)
{
    __asm__ volatile(
        "stp x29, x30, [x15, #-0x10]!\n"
        "mov x29, x15\n"
        "adrp x16, g_orig_passblur_supported\n"
        "add x16, x16, :lo12:g_orig_passblur_supported\n"
        "ldr x16, [x16]\n"
        "cbz x16, 1f\n"
        "blr x16\n"
        "b 2f\n"
        "1: add x0, x22, #0x20\n"
        "2: adrp x9, g_os4_glass_override\n"
        "ldrb w9, [x9, :lo12:g_os4_glass_override]\n"
        "cbz w9, 3f\n"
        "add x0, x22, #0x20\n"
        "3: mov x15, x29\n"
        "ldp x29, x30, [x15], #0x10\n"
        "ret\n"
    );
}

/* BlurLayerParams._getRecentBlurRadius returns an unboxed double in d0.
 * Scale it by g_os4_recents_blur_percent / 100.0 when < 100. */
__attribute__((used,naked)) static void repl_os4_recents_blur_radius(void)
{
    __asm__ volatile(
        "stp x29, x30, [x15, #-0x10]!\n"
        "mov x29, x15\n"
        "adrp x16, g_orig_recents_blur_radius\n"
        "add x16, x16, :lo12:g_orig_recents_blur_radius\n"
        "ldr x16, [x16]\n"
        "cbz x16, 1f\n"
        "blr x16\n"
        "1: adrp x9, g_os4_recents_blur_percent\n"
        "add x9, x9, :lo12:g_os4_recents_blur_percent\n"
        "ldr w9, [x9]\n"
        "cmp w9, #100\n"
        "b.hs 2f\n"
        "ucvtf d1, w9\n"
        "movz x10, #0x4059, lsl #48\n"
        "fmov d2, x10\n"
        "fdiv d1, d1, d2\n"
        "fmul d0, d0, d1\n"
        "2: mov x15, x29\n"
        "ldp x29, x30, [x15], #0x10\n"
        "ret\n"
    );
}

/* BlurLayerParams.getHomeHoldParams returns a BlurLayerParams* in x0 with
 * blurRadius (double) at [x0, #7]. The 16-byte hook trampoline clobbers x17
 * across the target's `add x17, x27, ...`, so recompute blurRadius via
 * repl_os4_recents_blur_radius and store it at [x0, #7]. */
__attribute__((used,naked)) static void repl_os4_recents_home_hold(void)
{
    __asm__ volatile(
        "stp x29, x30, [x15, #-0x10]!\n"
        "mov x29, x15\n"
        "sub x15, x15, #0x10\n"
        "adrp x16, g_orig_recents_home_hold\n"
        "add x16, x16, :lo12:g_orig_recents_home_hold\n"
        "ldr x16, [x16]\n"
        "cbz x16, 2f\n"
        "blr x16\n"
        "cbz x0, 2f\n"
        "stur x0, [x29, #-8]\n"
        "bl repl_os4_recents_blur_radius\n"
        "ldur x0, [x29, #-8]\n"
        "stur d0, [x0, #7]\n"
        "2: mov x15, x29\n"
        "ldp x29, x30, [x15], #0x10\n"
        "ret\n"
    );
}

/* Extend OS4 widget glass & rounded-corner clipping to all Android AppWidgets
 * (including third-party providers without MIUI metadata) when widget glass is enabled. */
__attribute__((used,naked)) static void repl_widget_init_miui_attr(void)
{
    __asm__ volatile(
        "stp x29, x30, [x15, #-0x10]!\n"
        "mov x29, x15\n"
        "str x1, [x15, #-0x10]!\n"
        "adrp x16, g_orig_widget_init_miui_attr\n"
        "add x16, x16, :lo12:g_orig_widget_init_miui_attr\n"
        "ldr x16, [x16]\n"
        "cbz x16, 1f\n"
        "blr x16\n"
        "1: ldr x1, [x15], #0x10\n"
        "adrp x9, g_os4_widget_glass_override\n"
        "ldrb w9, [x9, :lo12:g_os4_widget_glass_override]\n"
        "cbz w9, 2f\n"
        "add x9, x22, #0x20\n"
        "stur w9, [x1, #0xfb]\n"
        "mov x10, #0x10f\n"
        "str w9, [x1, x10]\n"
        "2: mov x15, x29\n"
        "ldp x29, x30, [x15], #0x10\n"
        "ret\n"
    );
}

static void *g_orig_pad_widget_container __attribute__((used));
static void *g_orig_phone_widget_container __attribute__((used));
__attribute__((used)) static void ld_observe_pad_widget_container(struct ld_dart_context *c) {
    if (!c || !g_os4_widget_glass_override) return;
    uintptr_t container = c->x[1];
    if (!(container & 1) || container == c->x[22]) return;
    uintptr_t item = ld_heap_pointer(c, container, 0xb);
    if (!item) {
        uintptr_t ctrl = ld_heap_pointer(c, container, 0xf);
        item = ctrl ? ld_heap_pointer(c, ctrl, 0xb) : 0;
    }
    if (!item || ld_dart_is_ro_addr(item)) return;
    uint32_t dart_true = (uint32_t)(c->x[22] + 0x20);
    memcpy((void *)(item + 0xfb), &dart_true, 4);
    memcpy((void *)(item + 0x10f), &dart_true, 4);
}
LD_DART_OBSERVER(repl_pad_widget_container, ld_observe_pad_widget_container, g_orig_pad_widget_container)
LD_DART_OBSERVER(repl_phone_widget_container, ld_observe_pad_widget_container, g_orig_phone_widget_container)
#endif
