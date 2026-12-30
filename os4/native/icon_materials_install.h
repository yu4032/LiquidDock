#pragma once
/* OS4 icon glass pattern matchers and material/radius/container hook installation (included by native_entry.c). */

/* The icon-glass hook windows are not symbol-addressable; they are pinned per
 * Launcher build. Enable only after re-pinning the windows for this build. */
#define LD_PIN_ICON_GLASS 1

static const uint32_t ld_pat_bdi[16] = {
    0xa9bf79fdu, 0xaa0f03fdu, 0xd10081efu, 0xaa0103e2u, 0xf81f03a1u, 0xb842b040u,
    0x8b1c8000u, 0xf9402370u, 0x6b10001fu, 0x54000d80u, 0xf81f83a0u, 0x94106f9cu,
    0xaa0003e3u, 0xf85f83a0u, 0xf81e83a3u, 0xb800b060u,
};
static const uint32_t ld_pat_wrap[20] = {
    0xa9bf79fdu, 0xaa0f03fdu, 0xd10061efu, 0xaa0203e0u, 0xaa0103e3u, 0xf81f83a1u,
    0xb800b060u, 0x385ff070u, 0x385ff011u, 0x8a500a30u, 0xea5c821fu, 0x54000040u,
    0x941134ccu, 0xaa0303e1u, 0x97ffed15u, 0xf85f83a0u, 0xb842b001u, 0x8b1c8021u,
    0xf9402370u, 0x6b10003fu,
};
static const uint32_t ld_pat_common[16] = {
    0xa9bf79fdu, 0xaa0f03fdu, 0xd10121efu, 0xf9400ba0u, 0xb8417002u, 0x8b1c8042u,
    0xf81f83a2u, 0xb8413040u, 0x8b1c8000u, 0xd28020f1u, 0xb8716801u, 0x8b1c8021u,
    0x97ea078au, 0xaa0003e2u, 0xf85f83a0u, 0xf81f03a2u,
};
static const uint32_t ld_pat_body[48] = {
    0xa9bf79fdu, 0xaa0f03fdu, 0xd10121efu, 0xf9400ba0u, 0xb8417002u, 0x8b1c8042u,
    0xf81f83a2u, 0xb840f040u, 0x8b1c8000u, 0xb842b001u, 0x8b1c8021u, 0xf9402370u,
    0x6b10003fu, 0x540012e0u, 0xd2802171u, 0xb8716820u, 0x8b1c8000u, 0xaa0003e1u,
    0x97df6dcbu, 0xaa0003e2u, 0xf85f83a0u, 0xf81f03a2u, 0xb840f001u, 0x8b1c8021u,
    0xb842b023u, 0x8b1c8063u, 0xf9402370u, 0x6b10007fu, 0x54001160u, 0xd2802271u,
    0xb8716861u, 0x8b1c8021u, 0x97df6dbdu, 0xaa0003e2u, 0xf85f83a0u, 0xf81e83a2u,
    0xb840f001u, 0x8b1c8021u, 0xb842b023u, 0x8b1c8063u, 0xf9402370u, 0x6b10007fu,
    0x54001000u, 0xd28021f1u, 0xb8716861u, 0x8b1c8021u, 0x97df6dafu, 0xaa0003e2u,
};
static const uint32_t ld_pat_sys_radius[48] = {
    0xa9bf79fdu, 0xaa0f03fdu, 0xd100a1efu, 0xf94013a0u, 0xb8417001u, 0x8b1c8021u,
    0xf81f83a1u, 0xd2800021u, 0x94114a95u, 0xaa0003e1u, 0xf85f83a0u, 0xf81f03a1u,
    0xb800b020u, 0xf9403f40u, 0xf952bc00u, 0xf9402370u, 0x6b10001fu, 0x54000081u,
    0x9140ab62u, 0xf9453c42u, 0x941146ffu, 0xaa0003e1u, 0x97df6ce7u, 0xaa0003e1u,
    0xf9400ba0u, 0xf81f83a1u, 0x372000c0u, 0x97c6791fu, 0x37200080u, 0xf85f83a0u,
    0x7100081fu, 0x54000160u, 0xf9400ba0u, 0x37200080u, 0xd2800041u, 0x97c678d3u,
    0x362000c0u, 0x9142b760u, 0xf941a400u, 0xaa1d03efu, 0xa8c179fdu, 0xd65f03c0u,
    0xf85f03a2u, 0xf9400fb0u, 0xf90001f0u, 0xf9405364u, 0x97c67889u, 0xf81f83a0u,
};
static const uint32_t ld_pat_child_orig[9] = {
    0x940c68ecu, 0xf85f03a2u, 0x9142b761u, 0xf941a821u, 0xf81f83a0u,
    0x94114b35u, 0xaa0003e1u, 0xf85f83a0u, 0xb800b001u,
};

static uintptr_t ld_find_sysa(const ld_lib_info *lib, uintptr_t sysb_rt)
{
    const size_t word_count = sizeof ld_pat_sys_radius / sizeof(uint32_t);
    uintptr_t hint_rt = 0;
    if (ld_vaddr_to_runtime(lib, 0x1789ad8u, &hint_rt) && hint_rt != sysb_rt &&
        executable_range(hint_rt, sizeof ld_pat_sys_radius)) {
        if (ld_aot_match_words((const uint32_t *)hint_rt, ld_pat_sys_radius, word_count))
            return hint_rt;
    }
    uint32_t m0 = ld_aot_inst_mask(ld_pat_sys_radius[0]);
    uint32_t exp0 = ld_pat_sys_radius[0];
    for (uint16_t i = 0; i < lib->phnum; i++) {
        const unsigned char *ph = ld_phdr_at(lib, i);
        uint32_t p_type, p_flags;
        uint64_t p_vaddr, p_filesz;
        memcpy(&p_type, ph + 0, 4);
        memcpy(&p_flags, ph + 4, 4);
        if (p_type != 1 || !(p_flags & 1)) continue;
        memcpy(&p_vaddr, ph + 16, 8);
        memcpy(&p_filesz, ph + 32, 8);
        uintptr_t seg_start = lib->elf_base + (uintptr_t)p_vaddr;
        size_t seg_len = (size_t)p_filesz;
        if (seg_len < sizeof ld_pat_sys_radius) continue;
        size_t max_scan = seg_len - sizeof ld_pat_sys_radius;
        for (size_t off = 0; off <= max_scan; off += 4) {
            const uint32_t *live = (const uint32_t *)(seg_start + off);
            if (((live[0] ^ exp0) & m0) != 0) continue;
            if ((uintptr_t)live != sysb_rt && ld_aot_match_words(live, ld_pat_sys_radius, word_count)) {
                return (uintptr_t)live;
            }
        }
    }
    return 0;
}

static bool ld_icon_is_dart_prologue(uintptr_t addr)
{
    if (!executable_range(addr, 8u)) return false;
    const uint32_t *w = (const uint32_t *)addr;
    return w[0] == 0xa9bf79fdu && w[1] == 0xaa0f03fdu;
}

static uintptr_t ld_icon_find_sysb(uintptr_t common_rt)
{
    if (!common_rt) return 0;
    const size_t word_count = sizeof ld_pat_sys_radius / sizeof(uint32_t);
    /* Scan forward from common_rt for the adjacent radius closure (was fixed +0x2c0). */
    for (size_t off = 0x180u; off <= 0x480u; off += 4u) {
        uintptr_t cand = common_rt + off;
        if (executable_range(cand, sizeof ld_pat_sys_radius) &&
            ld_aot_match_words((const uint32_t *)cand, ld_pat_sys_radius, word_count)) {
            return cand;
        }
    }
    return 0;
}

static bool ld_icon_find_closure_bfg(uintptr_t sysb_rt,
                                     uint32_t *out_pool_add,
                                     uint32_t *out_pool_ldr,
                                     uintptr_t *out_bfg)
{
    if (!sysb_rt) return false;
    /* Find the closure immediately following sysb_rt's `ret` (0xd65f03c0). */
    uintptr_t closure = 0;
    for (size_t off = 0x140u; off <= 0x260u; off += 4u) {
        uintptr_t p = sysb_rt + off;
        if (!executable_range(p, 12u)) break;
        const uint32_t *w = (const uint32_t *)p;
        if (w[0] == 0xd65f03c0u && w[1] == 0xa9bf79fdu && w[2] == 0xaa0f03fdu) {
            closure = p + 4u;
            break;
        }
    }
    if (!closure || !executable_range(closure, 0xc0u)) return false;
    const uint32_t *cw = (const uint32_t *)closure;
    /* Match:
     *   add x4, x27, #imm, lsl #12   ((w & 0xffc003ff) == 0x91400364)
     *   ldr x4, [x4, #uimm]          ((w & 0xffc003ff) == 0xf9400084)
     *   bl  FolderBlurUtils.buildFolderGlass
     *   b   epilogue
     */
    for (size_t i = 4u; i + 3u < 0xc0u / 4u; i++) {
        if ((cw[i] & 0xffc003ffu) == 0x91400364u &&
            (cw[i + 1] & 0xffc003ffu) == 0xf9400084u &&
            (cw[i + 2] & 0xfc000000u) == 0x94000000u &&
            (cw[i + 3] & 0xfc000000u) == 0x14000000u) {
            int32_t imm26 = (int32_t)(cw[i + 2] & 0x03ffffffu);
            if (imm26 & 0x02000000) imm26 |= (int32_t)0xfc000000;
            uintptr_t bl_pc = closure + (i + 2u) * 4u;
            uintptr_t bfg = (uintptr_t)((intptr_t)bl_pc + ((intptr_t)imm26 << 2));
            if (ld_icon_is_dart_prologue(bfg)) {
                if (out_pool_add) *out_pool_add = cw[i];
                if (out_pool_ldr) *out_pool_ldr = cw[i + 1];
                if (out_bfg) *out_bfg = bfg;
                return true;
            }
        }
    }
    return false;
}

static uintptr_t ld_icon_find_child_site(uintptr_t sys_rt, uint32_t pool_add)
{
    if (!sys_rt || !executable_range(sys_rt, 0x200u)) return 0;
    for (size_t off = 0x110u; off <= 0x1b0u; off += 4u) {
        uintptr_t cand = sys_rt + off;
        if (!executable_range(cand, LD_ICON_GLASS_CHILD_WORDS * 4u)) break;
        const uint32_t *w = (const uint32_t *)cand;
        if ((pool_add && w[0] == pool_add && w[3] == 0xf81f83a0u && w[4] == 0x14000005u) ||
            ld_aot_match_words(w, ld_pat_child_orig, 9u)) {
            return cand;
        }
    }
    return 0;
}

static uintptr_t ld_icon_find_radius_site(uintptr_t sys_rt)
{
    if (!sys_rt || !executable_range(sys_rt, 0x180u)) return 0;
    const uint32_t *w = (const uint32_t *)sys_rt;
    for (size_t i = 0x20u; i + 4u < 0x180u / 4u; i++) {
        if (w[i] == 0xd2800041u && /* mov x1, #2 */
            (w[i + 1] & 0xfc000000u) == 0x94000000u && /* bl */
            (w[i + 2] & 0xffe00fffu) == 0xfc0003a0u && /* stur d0, [x29, #-imm] */
            (w[i + 3] & 0xfc000000u) == 0x94000000u && /* bl */
            (w[i + 4] & 0xffe00fffu) == 0xfc4003a0u) { /* ldur d0, [x29, #-imm] */
            return sys_rt + (i + 2u) * 4u;
        }
    }
    return 0;
}

static uintptr_t ld_icon_find_body_flag_site(uintptr_t body_rt)
{
    if (!body_rt || !executable_range(body_rt, 0xc0u)) return 0;
    const uint32_t *w = (const uint32_t *)body_rt;
    for (size_t i = 4u; i + 3u < 0xc0u / 4u; i++) {
        if ((w[i] & 0xfc000000u) == 0x94000000u && /* bl */
            w[i + 1] == 0xaa0003e2u && /* mov x2, x0 */
            w[i + 2] == 0xf85f83a0u && /* ldur x0, [x29, #-8] */
            w[i + 3] == 0xf81f03a2u) { /* stur x2, [x29, #-16] */
            return body_rt + (i + 1u) * 4u;
        }
    }
    return 0;
}

static uintptr_t ld_icon_find_body_size_site(uintptr_t body_rt)
{
    if (!body_rt || !executable_range(body_rt, 0x240u)) return 0;
    const uint32_t *w = (const uint32_t *)body_rt;
    for (size_t i = 0x30u; i + 1u < 0x240u / 4u; i++) {
        if (w[i] == 0xfc5c03a1u && /* ldur d1, [x29, #-0x40] */
            w[i + 1] == 0xfc5b83a0u) { /* ldur d0, [x29, #-0x48] */
            return body_rt + i * 4u;
        }
    }
    return 0;
}

static bool ld_icon_find_ble_bypass(uintptr_t fn_rt, size_t max_bytes,
                                    uintptr_t *out_site, uint32_t *out_old, uint32_t *out_new)
{
    if (!fn_rt || !executable_range(fn_rt, max_bytes)) return false;
    const uint32_t *w = (const uint32_t *)fn_rt;
    size_t n = max_bytes / 4u;
    for (size_t i = 4u; i + 2u < n; i++) {
        if ((w[i] & 0xffe00fffu) == 0xf8400041u && /* ldur x1, [x2, #imm] */
            w[i + 1] == 0xf100003fu) { /* cmp x1, #0 */
            uint32_t br = w[i + 2];
            if ((br & 0xff00001fu) == 0x5400000du) { /* b.le <target> */
                int32_t imm19 = (int32_t)((br >> 5) & 0x7ffffu);
                if (imm19 & 0x40000) imm19 -= 0x80000;
                *out_site = fn_rt + (i + 2u) * 4u;
                *out_old = br;
                *out_new = 0x14000000u | ((uint32_t)imm19 & 0x03ffffffu);
                return true;
            }
            if ((br & 0xfc000000u) == 0x14000000u) { /* already patched to b */
                *out_site = fn_rt + (i + 2u) * 4u;
                *out_old = br;
                *out_new = br;
                return true;
            }
        }
    }
    return false;
}

static bool ld_icon_find_rad_branch(uintptr_t fn_rt, size_t max_bytes,
                                    uintptr_t *out_site, uint32_t *out_old, uint32_t *out_new)
{
    if (!fn_rt || !executable_range(fn_rt, max_bytes)) return false;
    const uint32_t *w = (const uint32_t *)fn_rt;
    size_t n = max_bytes / 4u;
    for (size_t i = 8u; i + 2u < n; i++) {
        if (w[i] == 0xf85f03a0u && /* ldur x0, [x29, #-0x10] */
            w[i + 1] == 0xfc1b83a0u && /* stur d0, [x29, #-0x48] */
            ((w[i + 2] & 0xfff8001fu) == 0x37200000u || w[i + 2] == 0xd503201fu)) {
            *out_site = fn_rt + (i + 2u) * 4u;
            *out_old = w[i + 2];
            *out_new = 0xd503201fu; /* nop */
            return true;
        }
    }
    return false;
}

static bool ld_icon_find_scale_site(uintptr_t fn_rt, size_t max_bytes,
                                    uintptr_t *out_site, uint32_t *out_old, uint32_t *out_new)
{
    if (!fn_rt || !executable_range(fn_rt, max_bytes)) return false;
    const uint32_t *w = (const uint32_t *)fn_rt;
    size_t n = max_bytes / 4u;
    for (size_t i = 0x20u; i + 2u < n; i++) {
        if (w[i] == 0xf85e83a0u && /* ldur x0, [x29, #-0x18] */
            (w[i + 1] == 0xfc407000u || w[i + 1] == 0x1e6e1000u) &&
            w[i + 2] == 0xfc1c03a0u) { /* stur d0, [x29, #-0x40] */
            *out_site = fn_rt + (i + 1u) * 4u;
            *out_old = w[i + 1];
            *out_new = 0x1e6e1000u; /* fmov d0, #1.0 */
            return true;
        }
    }
    return false;
}

static bool ld_icon_find_opacity_site(uintptr_t fn_rt, size_t max_bytes,
                                      uintptr_t *out_site, uint32_t *out_old, uint32_t *out_new)
{
    if (!fn_rt || !executable_range(fn_rt, max_bytes)) return false;
    const uint32_t *w = (const uint32_t *)fn_rt;
    size_t n = max_bytes / 4u;
    for (size_t i = 0x20u; i + 2u < n; i++) {
        if (w[i] == 0xf85d83a1u && /* ldur x1, [x29, #-0x28] */
            (w[i + 1] == 0xfc407020u || w[i + 1] == 0x1e6e1000u) &&
            w[i + 2] == 0xfc027000u) { /* stur d0, [x0, #0x27] */
            *out_site = fn_rt + (i + 1u) * 4u;
            *out_old = w[i + 1];
            *out_new = 0x1e6e1000u; /* fmov d0, #1.0 */
            return true;
        }
    }
    return false;
}

static bool ld_icon_find_sys_rad_check(uintptr_t sys_rt,
                                       uintptr_t *out_site, uint32_t *out_old, uint32_t *out_new)
{
    if (!sys_rt || !executable_range(sys_rt, 0x100u)) return false;
    const uint32_t *w = (const uint32_t *)sys_rt;
    size_t n = 0x100u / 4u;
    for (size_t i = 8u; i + 4u < n; i++) {
        if (w[i] == 0xf9400ba0u && /* ldr x0, [x29, #0x10] */
            w[i + 1] == 0xf81f83a1u && /* stur x1, [x29, #-8] */
            ((w[i + 2] & 0xfff8001fu) == 0x37200000u || (w[i + 2] & 0xfc000000u) == 0x14000000u)) {
            /* Find the early-return `ret` (0xd65f03c0); jump target is right after `ret`. */
            for (size_t j = i + 3u; j + 1u < n && j <= i + 24u; j++) {
                if (w[j] == 0xd65f03c0u) {
                    int32_t delta = (int32_t)((j + 1u) - (i + 2u));
                    *out_site = sys_rt + (i + 2u) * 4u;
                    *out_old = w[i + 2];
                    *out_new = 0x14000000u | ((uint32_t)delta & 0x03ffffffu);
                    return true;
                }
            }
        }
    }
    return false;
}

/* Decode a Dart AOT AllocateObject stub:
 *   mov  x2, #imm16_lo        (0xd2800002 | (lo << 5))
 *   movk x2, #imm16_hi, lsl16 (0xf2a00002 | (hi << 5))
 * Header tag bits [31:12] hold the 20-bit class ID. */
static uint32_t ld_icon_decode_alloc_stub_cid(uintptr_t stub)
{
    if (!stub || !executable_range(stub, 12u)) return 0u;
    const uint32_t *w = (const uint32_t *)stub;
    if ((w[0] & 0xffe0001fu) != 0xd2800002u) return 0u;
    if ((w[1] & 0xffe0001fu) != 0xf2a00002u) return 0u;
    uint32_t lo = (w[0] >> 5) & 0xffffu;
    uint32_t hi = (w[1] >> 5) & 0xffffu;
    uint32_t cid = ((hi << 16) | lo) >> 12;
    return (cid >= 0x40u && cid < 0x10000u) ? cid : 0u;
}

static uintptr_t ld_icon_decode_bl_target(uintptr_t pc, uint32_t insn)
{
    if ((insn & 0xfc000000u) != 0x94000000u) return 0u;
    int32_t imm26 = (int32_t)(insn & 0x03ffffffu);
    if (imm26 & 0x02000000) imm26 |= (int32_t)0xfc000000u;
    return (uintptr_t)((intptr_t)pc + ((intptr_t)imm26 << 2));
}

static int ld_icon_decode_paint_scale_builder(uintptr_t fn_rt, size_t max_bytes,
                                              uintptr_t *out_site, uint32_t *out_scale_cid,
                                              uint32_t *out_box_cid, size_t *out_align_pp)
{
    if (!fn_rt || max_bytes < 0x1c0u || !executable_range(fn_rt, max_bytes)) return 0;
    const uint32_t *w = (const uint32_t *)fn_rt;
    size_t n = max_bytes / 4u;
    for (size_t i = 0x20u; i + 4u < n; ++i) {
        if (w[i] != 0xfc027000u) continue;                 /* stur d0, [x0, #0x27] */
        if ((w[i + 1u] & 0xffc003ffu) != 0x91400361u) continue; /* add x1, x27, #hi, lsl #12 */
        if ((w[i + 2u] & 0xffc003ffu) != 0xf9400021u) continue; /* ldr x1, [x1, #lo] */
        if (w[i + 3u] != 0xb802f001u) continue;            /* stur w1, [x0, #0x2f] */
        if (w[i - 1u] != 0xfc407020u && w[i - 1u] != 0x1e6e1000u) continue;
        size_t hi = (size_t)((w[i + 1u] >> 10) & 0xfffu) << 12;
        size_t lo = (size_t)((w[i + 2u] >> 10) & 0xfffu) * 8u;
        size_t pp_off = hi + lo;
        uint32_t scale_cid = 0u, box_cid = 0u;
        size_t scan_lo = (i > 40u) ? (i - 40u) : 0u;
        for (size_t j = i; j-- > scan_lo;) {
            uintptr_t tgt = ld_icon_decode_bl_target(fn_rt + j * 4u, w[j]);
            uint32_t cid = tgt ? ld_icon_decode_alloc_stub_cid(tgt) : 0u;
            if (!cid) continue;
            if (!scale_cid) {
                scale_cid = cid;
            } else {
                box_cid = cid;
                break;
            }
        }
        if (scale_cid && box_cid && pp_off >= 0x1000u) {
            *out_site = fn_rt + i * 4u;
            *out_scale_cid = scale_cid;
            *out_box_cid = box_cid;
            *out_align_pp = pp_off;
            return 1;
        }
    }
    return 0;
}

/* Dynamically attest both builder bodies before mutation: both must expose the
 * exact LiteFolmeOpacityScale target-scale store, matching Alignment.center
 * pool offset, and identical (LiteFolmeOpacityScale, SizedBox) class IDs. */
static int ld_icon_attest_paint_scale(const ld_lib_info *lib, uintptr_t body, uintptr_t common)
{
    (void)lib;
    uintptr_t body_site = 0, common_site = 0;
    uint32_t b_sc = 0, b_bx = 0, c_sc = 0, c_bx = 0;
    size_t b_pp = 0, c_pp = 0;
    if (!ld_icon_decode_paint_scale_builder(body, 0x300u, &body_site, &b_sc, &b_bx, &b_pp) ||
        !ld_icon_decode_paint_scale_builder(common, 0x260u, &common_site, &c_sc, &c_bx, &c_pp))
        return 0;
    if (b_sc != c_sc || b_bx != c_bx || b_pp != c_pp) return 0;
    g_icon_paint_scale_body_site = body_site;
    g_icon_paint_scale_common_site = common_site;
    g_icon_paint_scale_cid = b_sc;
    g_icon_paint_box_cid = b_bx;
    g_icon_paint_align_pp_off = b_pp;
    ld_blog("icon glass paint scale attested dynamically: scale_cid=%#x box_cid=%#x align_pp=%#zx",
            b_sc, b_bx, b_pp);
    return 1;
}

static void ld_icon_install_paint_scale(const struct native_api *api, uintptr_t body, uintptr_t common)
{
    (void)body;
    (void)common;
    if (__atomic_load_n(&g_icon_paint_scale_attested,__ATOMIC_ACQUIRE)!=1 ||
        __atomic_load_n(&g_icon_paint_scale_ready,__ATOMIC_ACQUIRE) ||
        !g_icon_paint_scale_body_site || !g_icon_paint_scale_common_site) return;
    const struct {uintptr_t site; void *replacement; void **original;} hooks[]={
        { g_icon_paint_scale_body_site, (void *)repl_icon_paint_scale_body, &g_orig_icon_paint_scale_body },
        { g_icon_paint_scale_common_site, (void *)repl_icon_paint_scale_common, &g_orig_icon_paint_scale_common }
    };
    for (size_t i=0; i<sizeof hooks/sizeof *hooks; ++i) {
        uintptr_t site=hooks[i].site;
        if (*hooks[i].original) continue;
        if (!executable_range(site-4u, 20u)) continue;
        const uint32_t *w = (const uint32_t *)site;
        if (w[-1] != 0x1e6e1000u ||
            w[0] != 0xfc027000u ||
            (w[1] & 0xffc003ffu) != 0x91400361u ||
            (w[2] & 0xffc003ffu) != 0xf9400021u ||
            w[3] != 0xb802f001u ||
            !ld_pin_code_pages_soft(site, 16u)) continue;
        void *backup=NULL;
        if (api->hook((void *)site,hooks[i].replacement,&backup)==0 && backup)
            *hooks[i].original=backup;
    }
    if (g_orig_icon_paint_scale_body && g_orig_icon_paint_scale_common) {
        __atomic_store_n(&g_icon_paint_scale_ready,1,__ATOMIC_RELEASE);
        ld_blog("icon glass: exact paint-only size offset active (both builders)");
    }
}

static void ld_install_icon_materials(const struct native_api *api,const ld_lib_info *lib)
{
    if(!LD_PIN_ICON_GLASS) { (void)api; (void)lib; return; }
    if(!g_hook_pin_ok || !api || !api->hook || !lib)
        return;
    int need_radius = g_home_options.glass_icon_corner > 0.0;
    int need_container = ld_icon_any_glass_enabled();
    int offset_requested = isfinite(g_home_options.glass_icon_size) && g_home_options.glass_icon_size != 0.0;
    int need_paint_scale = need_container && offset_requested &&
        __atomic_load_n(&g_icon_paint_scale_attested,__ATOMIC_ACQUIRE)==1 &&
        !__atomic_load_n(&g_icon_paint_scale_ready,__ATOMIC_ACQUIRE);
    int need_frame_hooks = need_radius && g_getstream_add_rt &&
                           (!g_orig_icon_glass_begin_frame || !g_orig_icon_glass_draw_frame);
    if (g_icon_glass_installed &&
        (!need_radius || (g_icon_glass_radius_installed && g_orig_icon_glass_dock_scale && !need_frame_hooks)) &&
        (!need_container || g_icon_glass_container_patched) && !need_paint_scale) {
        return;
    }
    static unsigned s_attempts = 0;
    if (s_attempts >= 8u) return;
    ++s_attempts;

    uintptr_t bdi_rt = ld_resolve_sym_or_aot(
        lib, g_home_options.icon_glass_targets_present,
        g_home_options.icon_glass_vaddr[0], g_home_options.icon_glass_size[0],
        0x1789520u, ld_pat_bdi, 16, "icon glass bdi");
    uintptr_t wrap_rt = ld_resolve_sym_or_aot(
        lib, g_home_options.icon_glass_targets_present,
        g_home_options.icon_glass_vaddr[1], g_home_options.icon_glass_size[1],
        0x178e9acu, ld_pat_wrap, 20, "icon glass wrap");
    uintptr_t common_rt = ld_resolve_sym_or_aot(
        lib, g_home_options.icon_glass_targets_present,
        g_home_options.icon_glass_vaddr[3], g_home_options.icon_glass_size[3],
        0x14e3074u, ld_pat_common, 16, "icon glass common");
    if (!common_rt && g_home_options.icon_glass_targets_present) {
        common_rt = ld_resolve_sym_scan_or_aot(
            lib, 1, g_home_options.icon_glass_vaddr[3], g_home_options.icon_glass_size[3], 0x300u,
            0x14e3074u, ld_pat_common, 16, "icon glass common");
    }
    uintptr_t body_rt = ld_resolve_sym_or_aot(
        lib, g_home_options.icon_glass_targets_present,
        g_home_options.icon_glass_vaddr[2], g_home_options.icon_glass_size[2],
        0x1789758u, ld_pat_body, 24, "icon glass body");
    if (!body_rt && g_home_options.icon_glass_targets_present) {
        body_rt = ld_resolve_sym_scan_or_aot(
            lib, 1, g_home_options.icon_glass_vaddr[2], g_home_options.icon_glass_size[2], 0x100u,
            0x1789758u, ld_pat_body, 24, "icon glass body");
    }
    if (!body_rt && bdi_rt) {
        for (size_t off = 0x180u; off <= 0x380u; off += 4u) {
            uintptr_t cand = bdi_rt + off;
            if (executable_range(cand, sizeof ld_pat_body) &&
                ld_aot_match_words((const uint32_t *)cand, ld_pat_body, 48)) {
                body_rt = cand;
                ld_blog("AOT pattern relocated (bdi+0x%zx): live 0x%lx (vaddr 0x%lx)",
                        off, (unsigned long)body_rt, (unsigned long)(body_rt - lib->elf_base));
                break;
            }
        }
    }
    uintptr_t sysb_rt = ld_icon_find_sysb(common_rt);
    uintptr_t sysa_rt = sysb_rt ? ld_find_sysa(lib, sysb_rt) : 0;

    uint32_t bfg_pool_add = 0, bfg_pool_ldr = 0;
    uintptr_t bfg_fn = 0;
    bool bfg_ok = ld_icon_find_closure_bfg(sysb_rt, &bfg_pool_add, &bfg_pool_ldr, &bfg_fn);
    if (sysb_rt && !g_scope_build_folder_glass) {
        g_scope_sysa_start = sysa_rt;
        g_scope_sysa_end = sysa_rt ? sysa_rt + 0x300u : 0;
        g_scope_sysb_start = sysb_rt;
        g_scope_sysb_end = sysb_rt + 0x300u;
        if (bfg_ok && bfg_fn) {
            g_scope_build_folder_glass = bfg_fn;
        }
    }

    if (!body_rt || !common_rt || !sysb_rt || !sysa_rt) {
        ld_blog("icon glass: core functions unavailable: bdi=%p wrap=%p common=%p body=%p sysb=%p sysa=%p",
                (void *)bdi_rt, (void *)wrap_rt, (void *)common_rt, (void *)body_rt, (void *)sysb_rt, (void *)sysa_rt);
        return;
    }

    if (!__atomic_load_n(&g_icon_paint_scale_attested,__ATOMIC_ACQUIRE)) {
        int attested=ld_icon_attest_paint_scale(lib,body_rt,common_rt) ? 1 : -1;
        __atomic_store_n(&g_icon_paint_scale_attested,attested,__ATOMIC_RELEASE);
        if (attested<0) ld_blog("icon glass size offset: unsupported AOT; retaining stock layout");
    }
    if(!g_icon_glass_installed) {
        uintptr_t getx_find_rt = 0;
        size_t getx_find_sz = 0;
        if (g_home_options.getx_find_target_present &&
            g_home_options.getx_find_vaddr &&
            g_home_options.getx_find_size >= 32u * sizeof(uint32_t) &&
            ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.getx_find_vaddr, &getx_find_rt) &&
            executable_range(getx_find_rt, g_home_options.getx_find_size)) {
            getx_find_sz = g_home_options.getx_find_size;
        }
        ld_resolve_icon_field_offsets(bdi_rt, body_rt, common_rt, getx_find_rt, getx_find_sz);
        uintptr_t flag_site = ld_icon_find_body_flag_site(body_rt);
        uintptr_t size_site = ld_icon_find_body_size_site(body_rt);
        if (!flag_site || !size_site) {
            ld_blog("icon glass body sites unavailable: flag=%p size=%p body=%p",
                    (void *)flag_site, (void *)size_site, (void *)body_rt);
            return;
        }
        uintptr_t sites[2] = { flag_site, size_site };
        void *const replacements[] = { (void*)repl_icon_glass_enabled, (void*)repl_icon_glass_size };
        void **const originals[] = { &g_orig_icon_glass_enabled, &g_orig_icon_glass_size };
        for (size_t i = 0; i < 2; i++) {
            if (*originals[i]) continue;
            void *backup = NULL;
            int rc = ld_pin_code_pages_soft(sites[i], 16)
                    ? api->hook((void*)sites[i], replacements[i], &backup) : -1;
            if (rc != 0 || !backup) {
                ld_blog("icon glass hook install failed at %p rc=%d backup=%d", (void *)sites[i], rc, backup != NULL);
                return;
            }
            *originals[i] = backup;
        }
        if (g_orig_icon_glass_enabled && g_orig_icon_glass_size) {
            g_icon_glass_installed = 1;
            ld_blog("icon glass hooks installed dynamically at body=%p (flag=+0x%zx size=+0x%zx)",
                    (void *)body_rt, (size_t)(flag_site - body_rt), (size_t)(size_site - body_rt));
        }
    }
    if (g_icon_glass_installed && bdi_rt && !g_orig_icon_glass_bdi && ld_pin_code_pages_soft(bdi_rt, 16)) {
        void *backup = NULL;
        if (api->hook((void *)bdi_rt, (void *)repl_icon_glass_bdi, &backup) == 0 && backup) {
            g_orig_icon_glass_bdi = backup;
            ld_blog("icon glass owner observer (bdi) installed at %p", (void *)bdi_rt);
        }
    }
    if (g_icon_glass_installed && wrap_rt && !g_orig_icon_glass_wrap && ld_pin_code_pages_soft(wrap_rt, 16)) {
        void *backup = NULL;
        if (api->hook((void *)wrap_rt, (void *)repl_icon_glass_wrap, &backup) == 0 && backup) {
            g_orig_icon_glass_wrap = backup;
            ld_blog("icon glass owner observer (wrap) installed at %p", (void *)wrap_rt);
        }
    }
    /* Keep HyperOS 4's native SurfaceFlinger bitmap flight (canUseSfMode) enabled:
     * forcing Dart's local Hero flight scales the live icon glass up to full screen
     * during app launch/return animations and causes severe frame drops. */
    if(g_icon_glass_installed && g_home_options.glass_icon_corner > 0.0) {
        if (!g_getstream_add_rt) {
            if (g_home_options.getstream_add_target_present &&
                g_home_options.getstream_add_vaddr &&
                g_home_options.getstream_add_size >= 16u) {
                uintptr_t sym_rt = 0;
                if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.getstream_add_vaddr, &sym_rt) &&
                    executable_range(sym_rt, g_home_options.getstream_add_size)) {
                    const uint32_t *w = (const uint32_t *)sym_rt;
                    if (w[0] == 0xa9bf79fdu && w[1] == 0xaa0f03fdu) {
                        g_getstream_add_rt = sym_rt;
                        ld_blog("icon glass GetStream.add resolved via sym at %p", (void *)sym_rt);
                    }
                }
            }
            if (!g_getstream_add_rt && !g_home_options.getstream_add_target_present &&
                !g_home_options.hook_safety_enabled) {
                g_getstream_add_rt = ld_find_aot_pattern(lib, LD_ICON_GLASS_GETSTREAM_ADD_START,
                        ld_pat_getstream_add, sizeof(ld_pat_getstream_add) / sizeof(ld_pat_getstream_add[0]));
            }
        }
        if (!g_orig_icon_glass_dock_scale) {
            uintptr_t dock_scale_rt = ld_resolve_sym_or_aot(
                lib, g_home_options.icon_glass_targets_present,
                g_home_options.icon_glass_vaddr[4], g_home_options.icon_glass_size[4],
                LD_ICON_GLASS_DOCK_SCALE_START,
                ld_pat_dock_scaled_size, sizeof(ld_pat_dock_scaled_size) / sizeof(ld_pat_dock_scaled_size[0]),
                "icon glass dock scale");
            if (!dock_scale_rt && g_home_options.icon_glass_targets_present) {
                dock_scale_rt = ld_resolve_sym_scan_or_aot(
                    lib, 1, g_home_options.icon_glass_vaddr[4], g_home_options.icon_glass_size[4], 0x200u,
                    LD_ICON_GLASS_DOCK_SCALE_START,
                    ld_pat_dock_scaled_size, sizeof(ld_pat_dock_scaled_size) / sizeof(ld_pat_dock_scaled_size[0]),
                    "icon glass dock scale");
            }
            if(dock_scale_rt && ld_pin_code_pages_soft(dock_scale_rt + 0x08u, 16)) {
                void *backup = NULL;
                if(api->hook((void *)(dock_scale_rt + 0x08u), (void *)repl_icon_glass_dock_scale, &backup) == 0 && backup) {
                    g_orig_icon_glass_dock_scale = backup;
                    pin_installed_hook(dock_scale_rt + 0x08u);
                    ld_blog("icon glass dock scale observer installed at %p (vaddr 0x%lx) gs=%p",
                            (void *)(dock_scale_rt + 0x08u), (unsigned long)(dock_scale_rt + 0x08u - lib->elf_base),
                            (void *)g_getstream_add_rt);
                }
            }
        }
        if (!g_orig_icon_glass_ws_dock_scale &&
            g_home_options.ws_dock_scale_target_present &&
            g_home_options.ws_dock_scale_vaddr &&
            g_home_options.ws_dock_scale_size >= 16u &&
            g_home_options.dock_icon_size_target_present) {
            uintptr_t calc_rt = 0;
            for (size_t i = 1; i < g_home_options.dock_icon_size_target_count && i < 12u; i++) {
                uintptr_t fn = 0;
                size_t fsz = g_home_options.dock_icon_size_size[i];
                if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.dock_icon_size_vaddr[i], &fn) &&
                    ld_decode_calc_scaled_prologue(fn, fsz)) {
                    calc_rt = fn;
                    break;
                }
            }
            uintptr_t ws_rt = 0;
            if (calc_rt &&
                ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.ws_dock_scale_vaddr, &ws_rt)) {
                /* ws_dock_scale_target is resolved directly to the closure (~1080B) via
                 * InstructionsTable; only extend past ws_dock_scale_size on legacy fallback. */
                size_t scan_bytes = (g_home_options.ws_dock_scale_size >= 512u)
                    ? g_home_options.ws_dock_scale_size
                    : (g_home_options.ws_dock_scale_size + 0x180u);
                if (executable_range(ws_rt, scan_bytes)) {
                    const uint32_t *w = (const uint32_t *)ws_rt;
                    size_t nwords = scan_bytes / sizeof(uint32_t);
                    for (size_t j = 0; j + 1 < nwords; j++) {
                        if ((w[j] & 0xfc000000u) != 0x94000000u) continue;
                        int32_t imm26 = (int32_t)(w[j] << 6) >> 6;
                        uintptr_t bl_pc = (uintptr_t)&w[j];
                        uintptr_t tgt = bl_pc + (intptr_t)imm26 * 4;
                        if (tgt == calc_rt) {
                            uintptr_t site = bl_pc + 4u;
                            if (ld_pin_code_pages_soft(site, 16)) {
                                void *backup = NULL;
                                if (api->hook((void *)site, (void *)repl_icon_glass_ws_dock_scale, &backup) == 0 && backup) {
                                    g_orig_icon_glass_ws_dock_scale = backup;
                                    pin_installed_hook(site);
                                    ld_blog("icon glass ws dock scale observer installed at %p (vaddr 0x%lx, +0x%zx)",
                                            (void *)site, (unsigned long)(site - lib->elf_base),
                                            (size_t)(site - ws_rt));
                                }
                            }
                            break;
                        }
                    }
                }
            }
        }
        if (g_getstream_add_rt && !g_orig_icon_glass_begin_frame) {
            uintptr_t bf_rt = 0;
            if (g_home_options.begin_frame_target_present &&
                g_home_options.begin_frame_vaddr &&
                g_home_options.begin_frame_size >= 16u) {
                uintptr_t sym_rt = 0;
                if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.begin_frame_vaddr, &sym_rt) &&
                    executable_range(sym_rt, g_home_options.begin_frame_size)) {
                    const uint32_t *w = (const uint32_t *)sym_rt;
                    if (w[0] == 0xa9bf79fdu && w[1] == 0xaa0f03fdu &&
                        ld_hook_site_safe(sym_rt, "beginFrame")) {
                        bf_rt = sym_rt;
                    }
                }
            }
            if (!bf_rt && !g_home_options.begin_frame_target_present &&
                !g_home_options.hook_safety_enabled) {
                uintptr_t cand = ld_find_aot_pattern(lib, LD_ICON_GLASS_BEGIN_FRAME_START,
                        ld_pat_begin_frame, sizeof(ld_pat_begin_frame) / sizeof(ld_pat_begin_frame[0]));
                if (cand && ld_hook_site_safe(cand, "beginFrame")) bf_rt = cand;
            }
            if (bf_rt && ld_pin_code_pages_soft(bf_rt, 16)) {
                void *backup = NULL;
                if (api->hook((void *)bf_rt, (void *)repl_icon_glass_begin_frame, &backup) == 0 && backup) {
                    g_orig_icon_glass_begin_frame = backup;
                    pin_installed_hook(bf_rt);
                    ld_blog("icon glass beginFrame hook installed at %p (vaddr 0x%lx)",
                            (void *)bf_rt, (unsigned long)(bf_rt - lib->elf_base));
                }
            }
        }
        if (g_getstream_add_rt && !g_orig_icon_glass_draw_frame) {
            uintptr_t df_rt = 0;
            if (g_home_options.draw_frame_target_present &&
                g_home_options.draw_frame_vaddr &&
                g_home_options.draw_frame_size >= 16u) {
                uintptr_t sym_rt = 0;
                if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.draw_frame_vaddr, &sym_rt) &&
                    executable_range(sym_rt, g_home_options.draw_frame_size)) {
                    const uint32_t *w = (const uint32_t *)sym_rt;
                    if (w[0] == 0xa9bf79fdu && w[1] == 0xaa0f03fdu &&
                        ld_hook_site_safe(sym_rt, "drawFrame")) {
                        df_rt = sym_rt;
                    }
                }
            }
            if (df_rt && ld_pin_code_pages_soft(df_rt, 16)) {
                void *backup = NULL;
                if (api->hook((void *)df_rt, (void *)repl_icon_glass_draw_frame, &backup) == 0 && backup) {
                    g_orig_icon_glass_draw_frame = backup;
                    pin_installed_hook(df_rt);
                    ld_blog("icon glass drawFrame hook installed at %p (vaddr 0x%lx)",
                            (void *)df_rt, (unsigned long)(df_rt - lib->elf_base));
                }
            }
        }
    }
    if(g_icon_glass_installed && g_home_options.glass_icon_corner > 0.0 && !g_icon_glass_radius_installed) {
        struct { uintptr_t site; void *replace; void **orig; } rad[] = {
            { ld_icon_find_radius_site(sysb_rt), (void*)repl_icon_glass_radius, &g_orig_icon_glass_radius },
            { ld_icon_find_radius_site(sysa_rt), (void*)repl_icon_glass_radius_b, &g_orig_icon_glass_radius_b },
        };
        for (size_t i = 0; i < 2; i++) {
            if (*rad[i].orig || !rad[i].site) continue;
            void *backup = NULL;
            if (ld_pin_code_pages_soft(rad[i].site, 16) &&
                api->hook((void*)rad[i].site, rad[i].replace, &backup) == 0 && backup) {
                *rad[i].orig = backup;
                g_icon_glass_radius_installed = 1;
                ld_blog("icon glass radius hook %zu installed at %p corner=%.1f",
                        i, (void *)rad[i].site, g_home_options.glass_icon_corner);
            }
        }
    }
    if((g_home_options.glass_enabled || g_home_options.soft_glass_enabled) && g_home_options.glass_icons && !g_icon_glass_container_patched) {
        struct {
            uintptr_t target;
            uint32_t expected;
            uint32_t patch;
            const char *name;
        } container_bypass[10] = {
            { 0, 0, 0, "buildDesktopIcon" },
            { 0, 0, 0, "wrapWithFolderCreateAnim" },
            { 0, 0, 0, "body_radius_branch" },
            { 0, 0, 0, "body_scale_1.0" },
            { 0, 0, 0, "body_opacity_1.0" },
            { 0, 0, 0, "common_radius_branch" },
            { 0, 0, 0, "common_scale_1.0" },
            { 0, 0, 0, "common_opacity_1.0" },
            { 0, 0, 0, "a_radius_check_bypass" },
            { 0, 0, 0, "b_radius_check_bypass" },
        };
        ld_icon_find_ble_bypass(bdi_rt, 0x1c0u, &container_bypass[0].target, &container_bypass[0].expected, &container_bypass[0].patch);
        ld_icon_find_ble_bypass(wrap_rt, 0x120u, &container_bypass[1].target, &container_bypass[1].expected, &container_bypass[1].patch);
        ld_icon_find_rad_branch(body_rt, 0x1e0u, &container_bypass[2].target, &container_bypass[2].expected, &container_bypass[2].patch);
        ld_icon_find_scale_site(body_rt, 0x2c0u, &container_bypass[3].target, &container_bypass[3].expected, &container_bypass[3].patch);
        ld_icon_find_opacity_site(body_rt, 0x2c0u, &container_bypass[4].target, &container_bypass[4].expected, &container_bypass[4].patch);
        ld_icon_find_rad_branch(common_rt, 0x1a0u, &container_bypass[5].target, &container_bypass[5].expected, &container_bypass[5].patch);
        ld_icon_find_scale_site(common_rt, 0x260u, &container_bypass[6].target, &container_bypass[6].expected, &container_bypass[6].patch);
        ld_icon_find_opacity_site(common_rt, 0x260u, &container_bypass[7].target, &container_bypass[7].expected, &container_bypass[7].patch);
        ld_icon_find_sys_rad_check(sysa_rt, &container_bypass[8].target, &container_bypass[8].expected, &container_bypass[8].patch);
        ld_icon_find_sys_rad_check(sysb_rt, &container_bypass[9].target, &container_bypass[9].expected, &container_bypass[9].patch);

        int patched_count = 0;
        for (size_t i = 0; i < sizeof container_bypass / sizeof *container_bypass; i++) {
            uintptr_t target = container_bypass[i].target;
            if (!target || !executable_range(target, 4)) {
                ld_blog("icon glass container bypass site unavailable: %s", container_bypass[i].name);
                continue;
            }
            uint32_t curr = *(volatile uint32_t *)target;
            if (curr == container_bypass[i].patch) {
                patched_count++;
                continue;
            }
            if (curr != container_bypass[i].expected) {
                ld_blog("icon glass container bypass mismatch at %s (%p): curr=%08x expected=%08x",
                        container_bypass[i].name, (void *)target, curr, container_bypass[i].expected);
                continue;
            }
            int rc = ld_patch_text_word(target, container_bypass[i].expected, container_bypass[i].patch);
            if (rc == 0) {
                patched_count++;
                ld_blog("icon glass container bypass patched at %s (%p) now=%08x",
                        container_bypass[i].name, (void *)target, *(volatile uint32_t *)target);
            }
        }

        /* Dynamically extracted buildFolderGlass from sysb closure */
        if (bfg_ok && bfg_fn) {
            g_scope_sysa_start = sysa_rt;
            g_scope_sysa_end = sysa_rt ? sysa_rt + 0x300u : 0;
            g_scope_sysb_start = sysb_rt;
            g_scope_sysb_end = sysb_rt ? sysb_rt + 0x300u : 0;
            if (!g_scope_build_folder_glass) g_scope_build_folder_glass = bfg_fn;

            struct {
                uintptr_t site;
                const char *sys_name;
            } child_sites[] = {
                { ld_icon_find_child_site(sysa_rt, bfg_pool_add), "SysA" },
                { ld_icon_find_child_site(sysb_rt, bfg_pool_add), "SysB" },
            };
            for (size_t s = 0; s < 2; s++) {
                uintptr_t site = child_sites[s].site;
                if (!site || !executable_range(site, LD_ICON_GLASS_CHILD_WORDS * 4)) {
                    ld_blog("icon glass %s child site unavailable; skipping", child_sites[s].sys_name);
                    continue;
                }
                int32_t delta = (int32_t)((intptr_t)bfg_fn - (intptr_t)(site + 2 * 4)) >> 2;
                uint32_t bl_call = 0x94000000u | ((uint32_t)delta & 0x03ffffffu);
                uint32_t new_words[LD_ICON_GLASS_CHILD_WORDS] = {
                    bfg_pool_add, bfg_pool_ldr, bl_call,
                    0xf81f83a0u, /* stur x0, [x29, #-8] */
                    0x14000005u, /* b #+0x14 */
                    0xd503201fu, 0xd503201fu, 0xd503201fu, 0xd503201fu
                };
                for (size_t w = 0; w < LD_ICON_GLASS_CHILD_WORDS; w++) {
                    uintptr_t word_target = site + w * 4;
                    uint32_t curr = *(volatile uint32_t *)word_target;
                    if (curr == new_words[w]) {
                        patched_count++;
                        continue;
                    }
                    int rc = ld_patch_text_word(word_target, curr, new_words[w]);
                    if (rc == 0) {
                        patched_count++;
                    } else {
                        ld_blog("icon glass %s child word %zu patch failed rc=%d", child_sites[s].sys_name, w, rc);
                    }
                }
            }
        } else {
            ld_blog("icon glass buildFolderGlass closure decode failed at sysb=%p; skipping child patches", (void *)sysb_rt);
        }

        int total_expected = (int)(sizeof container_bypass / sizeof *container_bypass + 2 * LD_ICON_GLASS_CHILD_WORDS);
        if (patched_count == total_expected) {
            g_icon_glass_container_patched = 1;
            ld_blog("icon glass material & container patches all %d sites OK (bfg=0x%lx)",
                    patched_count, (unsigned long)(bfg_fn ? bfg_fn - lib->elf_base : 0));
        } else {
            ld_blog("icon glass material & container patches partial: %d/%d", patched_count, total_expected);
        }
    }
    /* Install only after the existing scale=1 and opacity=1 patches; they
     * retain their baseline semantics irrespective of the configured offset. */
    if (offset_requested && g_icon_glass_container_patched)
        ld_icon_install_paint_scale(api,body_rt,common_rt);
    if(!g_icon_glass_state_logged) {
        g_icon_glass_state_logged=1;
        ld_blog("icon glass state enabled=%d icons=%d installed=%d radius=%d container=%d size=%.1f corner=%.1f",
                g_home_options.glass_enabled,g_home_options.glass_icons,g_icon_glass_installed,
                g_icon_glass_radius_installed,g_icon_glass_container_patched,
                g_home_options.glass_icon_size,g_home_options.glass_icon_corner);
    }
}
