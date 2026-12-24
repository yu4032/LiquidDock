import collections
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1] / "native"

class PreviewShaderAbiTest(unittest.TestCase):
    def test_uniform_offsets_and_existing_sampler_budget(self):
        text = (ROOT / "prismal_os4_spv.h").read_text()
        words = [int(h, 16) for h in re.findall(r"0x([0-9a-f]+)u", text)]
        self.assertEqual(words[:2], [0x07230203, 0x00010300])
        offsets = collections.defaultdict(list)
        binds = set()
        counts = collections.Counter()
        i = 5
        while i < len(words):
            n, op = words[i] >> 16, words[i] & 0xffff
            self.assertGreater(n, 0)
            self.assertLessEqual(i+n, len(words))
            counts[op] += 1
            if op == 72 and n == 5 and words[i+3] == 35:
                offsets[words[i+1]].append(words[i+4])
            if op == 71 and n == 4 and words[i+2] == 33:
                binds.add(words[i+3])
            i += n
        self.assertEqual(i, len(words))
        ubo = next(v for v in offsets.values() if 0x160 in v and 0x140 in v)
        self.assertEqual(ubo[-4:], [0x140, 0x150, 0x158, 0x160])
        self.assertIn(0x7c, ubo)
        self.assertIn(0x94, ubo)
        self.assertEqual(binds, {64, 65, 66})
        # Baseline compiled by the same glslc target had 22 static image sample
        # opcodes. The child embeds its displacement into existing samples,
        # not an extra sample loop. This is an instruction-budget check,
        # NOT a GPU frame-time measurement or dynamic instruction count.
        self.assertEqual(sum(counts[x] for x in range(87, 98)), 22)

    def test_feature_is_explicit_and_occupancy_checked(self):
        text = (ROOT / "prismal_os4.frag").read_text()
        self.assertIn("(ubo.p_flags & 32u) != 0u", text)
        self.assertIn("cols * rows <= 32u", text)
        self.assertIn("p_previewPacked.y & (1u << index)", text)
        self.assertIn("(cKy + halfSz) / innerSize", text)
        self.assertIn("dLens * lensDir + previewBendPx", text)

if __name__ == "__main__":
    unittest.main()
