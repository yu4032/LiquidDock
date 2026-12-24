import collections
import math
import struct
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
        self.assertEqual(ubo[-11:], [0x140, 0x150, 0x158, 0x160,
                                      0x164, 0x168, 0x16c, 0x170, 0x174, 0x178, 0x17c])
        self.assertIn(0x7c, ubo)
        self.assertIn(0x94, ubo)
        self.assertEqual(binds, {64, 65, 66})
        # Baseline compiled by the same glslc target had 22 static image sample
        # opcodes. The child embeds its displacement into existing samples,
        # not an extra sample loop. This is an instruction-budget check,
        # NOT a GPU frame-time measurement or dynamic instruction count.
        self.assertEqual(sum(counts[x] for x in range(87, 98)), 22)

    def test_motion_opacity_is_opt_in_and_child_only(self):
        text = (ROOT / "prismal_os4.frag").read_text()
        self.assertIn("(ubo.p_flags & 128u) != 0u", text)
        self.assertIn("float(previewDimensions >> 16u) / 65535.0 : 1.0", text)
        self.assertIn("previewAlpha > 0.0", text)
        # Apply motion alpha after local displacement and shading are computed;
        # clip/parent opacity and native parent refraction remain unchanged.
        self.assertIn("dLens * lensDir + previewBendPx * previewAlpha", text)
        self.assertIn("mix(ringShadedGlass, previewShadedGlass, previewAlpha)", text)
        self.assertNotIn("opacity *= previewAlpha", text)
        self.assertNotIn("* previewBody * previewAlpha", text)

    def test_compact_dual_lattice_contract(self):
        text = (ROOT / "prismal_os4.frag").read_text()
        self.assertIn("(ubo.p_flags & 256u) != 0u", text)
        self.assertIn("uvec4 p_previewGrid0", text)
        self.assertIn("uvec2 p_previewSize", text)
        self.assertIn("uintBitsToFloat(ubo.p_previewGrid0.xy)", text)
        self.assertIn("uintBitsToFloat(ubo.p_previewSize)", text)
        self.assertIn("unpackSnorm2x16(ubo.p_previewGrid0.x)", text)
        self.assertIn("unpackSnorm2x16(ubo.p_previewSize.y)", text)
        self.assertIn("(previewDimensions >> 10u) & 15u", text)
        self.assertIn("2u, 2u, miniMask", text)
        self.assertIn("if (compactPreview", text)
        self.assertIn("childMin / mainMin", text)
        for uniform in ("RadiusPx", "EdgePx", "LensPx", "ReachPx"):
            self.assertIn(f"preview{uniform} * childStyleScale", text)
        self.assertIn("outlineBase * childStyleScale", text)
        # One common shading branch, not a second independently sampled child.
        self.assertEqual(text.count("previewBendPx = -childNormal"), 1)

    def test_dual_lattice_numeric_contract(self):
        # CPU / GLSL binary contract, including negative and >1 origins
        # from translation, non-full mini occupancy, and alpha endpoints.
        def pack_snorm2(origin):
            return struct.unpack("<I", struct.pack("<hh", *(
                round(x * 32767 / 2) for x in origin)))[0]

        def unpack_snorm2(word):
            return tuple(max(-1., v / 32767) * 2 for v in
                         struct.unpack("<hh", struct.pack("<I", word)))

        def pack_unorm2(pair):
            return struct.unpack("<I", struct.pack("<HH", *(
                round(x * 65535) for x in pair)))[0]

        def unpack_unorm2(word):
            return tuple(v / 65535 for v in
                         struct.unpack("<HH", struct.pack("<I", word)))

        def occupied_cell(uv, origin, pitch, size, cols, rows, mask):
            ix, iy = (math.floor((u-o)/p + .5) if n > 1 else 0
                      for u, o, p, n in zip(uv, origin, pitch, (cols, rows)))
            if not (0 <= ix < cols and 0 <= iy < rows and
                    mask & (1 << (iy*cols+ix))):
                return False
            # At centers or far outside the small geometry, AA cannot change
            # these assertions; physical SDF AA is tested by the shader guard.
            return all(abs(u - (o+i*p)) <= d*.5 for u, o, i, p, d in
                       zip(uv, origin, (ix, iy), pitch, size))

        origin = (.2, .2)
        pitch = (.3, .3)
        size = (.23, .23)
        mini_origin = (.72, .72)
        mini_pitch = (.085, .085)
        mini_size = (.07, .07)
        main_mask = 0b00011111
        mini_mask = 0b0101
        for alpha in (0, 32768, 65535):
            dims = (3-1) | ((3-1)<<5) | (mini_mask<<10) | (alpha<<16)
            words = [pack_snorm2(origin), pack_unorm2(pitch), pack_unorm2(size),
                     dims, main_mask, pack_snorm2(mini_origin),
                     pack_unorm2(mini_pitch), pack_unorm2(mini_size)]
            self.assertEqual(len(struct.pack("<8I", *words)), 32)
            self.assertEqual((dims>>16)/65535, alpha/65535)
            self.assertEqual((dims&31)+1, 3)
            self.assertEqual(((dims>>5)&31)+1, 3)
            self.assertEqual((dims>>10)&15, mini_mask)
            decoded_origin, decoded_pitch, decoded_size = (
                unpack_snorm2(words[5]), unpack_unorm2(words[6]), unpack_unorm2(words[7]))
            self.assertTrue(occupied_cell(mini_origin, decoded_origin, decoded_pitch,
                             decoded_size, 2, 2, mini_mask))
            self.assertFalse(occupied_cell((mini_origin[0]+mini_pitch[0],mini_origin[1]),
                              decoded_origin, decoded_pitch, decoded_size, 2, 2, mini_mask))
            self.assertFalse(occupied_cell((.99,.99), decoded_origin, decoded_pitch,
                              decoded_size, 2, 2, mini_mask))
        for shifted in ((-1.2,.7),(1.24,.7)):
            decoded = unpack_snorm2(pack_snorm2(shifted))
            self.assertLess(max(abs(a-b) for a,b in zip(shifted,decoded)), 1/32767)
            self.assertFalse(occupied_cell((.99,.7), decoded, mini_pitch, mini_size,
                                             2, 2, mini_mask))
        ratio = min(unpack_unorm2(pack_unorm2(mini_size))) / min(unpack_unorm2(pack_unorm2(size)))
        self.assertAlmostEqual(ratio, .07/.23, places=3)

    def test_child_exterior_decoration_support(self):
        text = (ROOT / "prismal_os4.frag").read_text()
        self.assertIn("uint  p_previewGeometry", text)
        self.assertIn("uint  p_previewShadowColor", text)
        self.assertIn("uint  p_previewShadowParams", text)
        self.assertIn("previewShadowSupport", text)
        self.assertIn("previewOutline = outlineStrength * outlineEntry * outlineExit", text)
        self.assertIn("previewShadow =", text)
        self.assertIn("previewShadowColor.rgb", text)
        self.assertIn("max(mainHalo,miniHalo)", text)
        self.assertIn("uv+shadowShift/innerSize", text)
        self.assertIn("previewBody<.999", text)
        self.assertIn("miniDistance < mainDistance", text)
        self.assertIn("if (compactPreview", text)
        self.assertNotIn("max(0.0,-childSd))) * outlineStrength * previewBody", text)

    def test_exterior_halo_and_sparse_neighbor_numeric_contract(self):
        # The old AA-only gate erased useful decoration beyond ±AA.
        # Real 1D center-line cases exercise the bounded nearest-shifted
        # caster and max composition. Rounded corners are evaluated by GLSL.
        def halo(x, origin, pitch, cols, mask, width, radius, offset):
            shifted=x+offset
            nominal=max(0,min(cols-1,math.floor((shifted-origin)/pitch+.5)))
            candidates=[i for i in range(max(0,nominal-1),min(cols,nominal+2))
                        if mask&(1<<i)]
            if not candidates or radius<=0:return 0
            sd=min(abs(shifted-(origin+i*pitch))-width/2 for i in candidates)
            t=max(0,min(1,sd/(radius*2)))
            return (1-t*t*(3-2*t))**2

        self.assertGreater(halo(36,20,44,2,1,24,5,0),0)  # 4px beyond body
        self.assertEqual(halo(64,20,44,2,1,24,5,0),0)  # empty slot has no shadow
        self.assertGreater(halo(42,20,30,2,1,24,6,0),0)  # real halo enters empty slot
        self.assertGreater(halo(36,20,44,2,1,24,5,-3),halo(36,20,44,2,1,24,5,3))
        self.assertAlmostEqual(halo(42-1e-4,20,44,2,3,24,6,0),
                               halo(42+1e-4,20,44,2,3,24,6,0),places=5)
        main=halo(36,20,44,2,1,24,5,0)
        mini=halo(36,40,22,2,1,12,2.5,0)
        self.assertLessEqual(max(main,mini),1)
        self.assertEqual(halo(36,20,44,2,1,24,0,0),0)

    def test_feature_is_explicit_and_occupancy_checked(self):
        text = (ROOT / "prismal_os4.frag").read_text()
        self.assertIn("(ubo.p_flags & 32u) != 0u", text)
        self.assertIn("cols * rows <= 32u", text)
        self.assertIn("occupied & (1u << index)", text)
        self.assertIn("(cKy + halfSz) / innerSize", text)
        self.assertIn("dLens * lensDir + previewBendPx * previewAlpha", text)
        self.assertIn("(ubo.p_flags & 64u) != 0u", text)
        self.assertIn("previewLensPx", text)
        self.assertIn("outlineStrength > 0.0", text)
        self.assertNotIn("previewBody * 0.045", text)

if __name__ == "__main__":
    unittest.main()
