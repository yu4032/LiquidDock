"""Guard the ARM64-only creator trampoline against mode-specific gating.

The host preview_source fixture separately executes the native creator/element
witness checks, including stale, replaced and unmounted objects. The trampoline
is only assembled on ARM64, so test this source-level policy explicitly.
"""

from pathlib import Path
import unittest


class IconCreatorRouteTest(unittest.TestCase):
    def test_creator_is_not_restricted_to_workstation(self):
        source = (
            Path(__file__).resolve().parents[1] / "native" / "preview_render_owner.h"
        ).read_text(encoding="utf-8")
        bridge = source.split("static void ld_icon_bg_route_creator(", 1)[1].split(
            "LD_DART_ROUTED_OBSERVER(", 1
        )[0]
        entry = source.split("static void repl_icon_bg_creator(void)", 1)[1].split(
            "static void ld_icon_bg_direct_creator_install(", 1
        )[0]
        # Both paths used to reject non-workstation BackdropFilter creation,
        # reviving the full Element tree traversal during ordinary drawer scroll.
        # The ordinary BackdropFilter branch must remain unconditional.
        # The separate TopFadeMask branch may require ordinary drawer mode.
        self.assertNotIn("g_ws_is_laptop_mode", bridge.split("if(ld_icon_bg_creator_needs_stock", 1)[0])
        self.assertIn("ld_icon_bg_creator_needs_stock(&h,c->x[1])||", bridge)
        self.assertIn("ld_drawer_mask_creator_needs_stock", bridge)
        self.assertNotIn("g_ws_is_laptop_mode", entry)
        self.assertIn('"mov w17, #0x21dd\\n"', entry)


if __name__ == "__main__":
    unittest.main()
