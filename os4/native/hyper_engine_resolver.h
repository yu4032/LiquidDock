#ifndef LIQUIDDOCK_HYPER_ENGINE_RESOLVER_H
#define LIQUIDDOCK_HYPER_ENGINE_RESOLVER_H

/* Cross-version dynamic resolver for libhyper_os_flutter.so.
 * Primary path: decompresses .gnu_debugdata (XZ mini-ELF) once, caches it, and
 * resolves unique C++ STT_FUNC symbols by mangled prefix.
 * Fallback path: masked ARM64 instruction signatures (ignoring PC-relative
 * ADRP/ADD/B/BL immediates) across the executable .text segment discovered from
 * /proc/self/maps, with optional hint vaddr fast-path. */

#include <pthread.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "xz_mini.h"

struct ld_hyper_engine_info {
    uintptr_t elf_base;
    uintptr_t text_start;
    uintptr_t text_end;
    char elf_path[512];
};

static pthread_mutex_t g_ld_he_sym_lock = PTHREAD_MUTEX_INITIALIZER;
static uintptr_t g_ld_he_dbg_base;
static uint64_t g_ld_he_dbg_load_bias;
static int g_ld_he_dbg_state; /* 0=unloaded, 1=loaded, -1=unavailable */
static uint8_t *g_ld_he_dbg_elf;
static size_t g_ld_he_dbg_len;

static int ld_hyper_engine_locate(struct ld_hyper_engine_info *out)
{
    if (!out) return 0;
    memset(out, 0, sizeof *out);
    FILE *maps = fopen("/proc/self/maps", "r");
    if (!maps) return 0;
    char line[768];
    while (fgets(line, sizeof line, maps)) {
        if (!strstr(line, "libhyper_os_flutter.so")) continue;
        unsigned long start = 0, end = 0;
        char perms[8] = {0};
        if (sscanf(line, "%lx-%lx %7s", &start, &end, perms) != 3) continue;
        if (!out->elf_base) out->elf_base = (uintptr_t)start;
        if (!out->elf_path[0]) {
            const char *slash = strchr(line, '/');
            if (slash) {
                size_t len = strlen(slash);
                while (len > 0 && (slash[len - 1] == '\n' || slash[len - 1] == '\r' ||
                                   slash[len - 1] == ' ')) {
                    len--;
                }
                if (len > 10 && memcmp(slash + len - 10, " (deleted)", 10) == 0) {
                    len -= 10;
                }
                if (len > 0 && len < sizeof(out->elf_path)) {
                    memcpy(out->elf_path, slash, len);
                    out->elf_path[len] = '\0';
                }
            }
        }
        if (perms[0] == 'r' && perms[2] == 'x') {
            /* Merge contiguous r-xp VMAs (Dobby mprotect splits .text into adjacent VMAs). */
            if (!out->text_start) {
                out->text_start = (uintptr_t)start;
                out->text_end = (uintptr_t)end;
            } else if ((uintptr_t)start == out->text_end) {
                out->text_end = (uintptr_t)end;
            } else if ((uintptr_t)(end - start) > (out->text_end - out->text_start)) {
                out->text_start = (uintptr_t)start;
                out->text_end = (uintptr_t)end;
            }
        }
    }
    fclose(maps);
    return out->elf_base != 0 && out->text_start != 0 && out->text_end > out->text_start;
}

static inline int ld_he_read_exact(FILE *f, uint64_t off, void *dst, size_t len)
{
    if (fseeko(f, (off_t)off, SEEK_SET) != 0) return 0;
    return fread(dst, 1, len, f) == len;
}

static int ld_he_load_debugdata_locked(const struct ld_hyper_engine_info *eng)
{
    if (!eng || !eng->elf_base || !eng->elf_path[0]) return 0;
    if (g_ld_he_dbg_base == eng->elf_base && g_ld_he_dbg_state != 0) {
        return g_ld_he_dbg_state == 1;
    }
    free(g_ld_he_dbg_elf);
    g_ld_he_dbg_elf = NULL;
    g_ld_he_dbg_len = 0;
    g_ld_he_dbg_load_bias = 0;
    g_ld_he_dbg_base = eng->elf_base;
    g_ld_he_dbg_state = -1;

    FILE *f = fopen(eng->elf_path, "rb");
    if (!f) return 0;

    uint8_t eh[64];
    if (!ld_he_read_exact(f, 0, eh, sizeof eh) ||
        memcmp(eh, "\x7f""ELF", 4) != 0 || eh[4] != 2u || eh[5] != 1u) {
        fclose(f);
        return 0;
    }

    uint64_t e_phoff = 0, e_shoff = 0;
    uint16_t e_phentsize = 0, e_phnum = 0;
    uint16_t e_shentsize = 0, e_shnum = 0, e_shstrndx = 0;
    memcpy(&e_phoff, eh + 0x20, 8);
    memcpy(&e_shoff, eh + 0x28, 8);
    memcpy(&e_phentsize, eh + 0x36, 2);
    memcpy(&e_phnum, eh + 0x38, 2);
    memcpy(&e_shentsize, eh + 0x3a, 2);
    memcpy(&e_shnum, eh + 0x3c, 2);
    memcpy(&e_shstrndx, eh + 0x3e, 2);

    uint64_t min_load_vaddr = UINT64_MAX;
    if (e_phoff && e_phentsize >= 56 && e_phnum && e_phnum <= 64) {
        for (uint16_t i = 0; i < e_phnum; i++) {
            uint8_t ph[56];
            if (!ld_he_read_exact(f, e_phoff + (uint64_t)i * e_phentsize, ph, sizeof ph)) break;
            uint32_t p_type = 0;
            uint64_t p_vaddr = 0;
            memcpy(&p_type, ph + 0, 4);
            memcpy(&p_vaddr, ph + 16, 8);
            if (p_type == 1u && p_vaddr < min_load_vaddr) min_load_vaddr = p_vaddr;
        }
    }
    if (min_load_vaddr != UINT64_MAX) g_ld_he_dbg_load_bias = min_load_vaddr;

    if (!e_shoff || e_shentsize < 64 || !e_shnum || e_shnum > 256 || e_shstrndx >= e_shnum) {
        fclose(f);
        return 0;
    }

    uint8_t *sh_buf = (uint8_t *)malloc((size_t)e_shnum * e_shentsize);
    if (!sh_buf) {
        fclose(f);
        return 0;
    }
    if (!ld_he_read_exact(f, e_shoff, sh_buf, (size_t)e_shnum * e_shentsize)) {
        free(sh_buf);
        fclose(f);
        return 0;
    }

    uint64_t shstr_off = 0, shstr_sz = 0;
    memcpy(&shstr_off, sh_buf + (size_t)e_shstrndx * e_shentsize + 24, 8);
    memcpy(&shstr_sz, sh_buf + (size_t)e_shstrndx * e_shentsize + 32, 8);
    if (!shstr_off || !shstr_sz || shstr_sz > 256u * 1024u) {
        free(sh_buf);
        fclose(f);
        return 0;
    }

    char *shstr = (char *)malloc((size_t)shstr_sz + 1u);
    if (!shstr) {
        free(sh_buf);
        fclose(f);
        return 0;
    }
    if (!ld_he_read_exact(f, shstr_off, shstr, (size_t)shstr_sz)) {
        free(shstr);
        free(sh_buf);
        fclose(f);
        return 0;
    }
    shstr[shstr_sz] = '\0';

    uint64_t dbg_off = 0, dbg_sz = 0;
    for (uint16_t i = 0; i < e_shnum; i++) {
        const uint8_t *sh = sh_buf + (size_t)i * e_shentsize;
        uint32_t sh_name = 0;
        memcpy(&sh_name, sh + 0, 4);
        if ((uint64_t)sh_name >= shstr_sz) continue;
        if (strcmp(shstr + sh_name, ".gnu_debugdata") == 0) {
            memcpy(&dbg_off, sh + 24, 8);
            memcpy(&dbg_sz, sh + 32, 8);
            break;
        }
    }
    free(shstr);
    free(sh_buf);

    if (!dbg_off || dbg_sz < 24u || dbg_sz > 16u * 1024u * 1024u) {
        fclose(f);
        return 0;
    }

    uint8_t *comp = (uint8_t *)malloc((size_t)dbg_sz);
    if (!comp) {
        fclose(f);
        return 0;
    }
    if (!ld_he_read_exact(f, dbg_off, comp, (size_t)dbg_sz)) {
        free(comp);
        fclose(f);
        return 0;
    }
    fclose(f);

    uint8_t *mini = NULL;
    size_t mini_len = 0;
    bool ok = xz_mini_decompress(comp, (size_t)dbg_sz, &mini, &mini_len);
    free(comp);
    if (!ok || !mini || mini_len < 64u) {
        free(mini);
        return 0;
    }

    g_ld_he_dbg_elf = mini;
    g_ld_he_dbg_len = mini_len;
    g_ld_he_dbg_state = 1;
    return 1;
}

static __attribute__((unused)) void ld_he_release_debugdata_cache(void)
{
    pthread_mutex_lock(&g_ld_he_sym_lock);
    free(g_ld_he_dbg_elf);
    g_ld_he_dbg_elf = NULL;
    g_ld_he_dbg_len = 0;
    g_ld_he_dbg_base = 0;
    g_ld_he_dbg_load_bias = 0;
    g_ld_he_dbg_state = 0;
    pthread_mutex_unlock(&g_ld_he_sym_lock);
}

static __attribute__((unused)) uintptr_t ld_he_resolve_sym_prefix(
    const struct ld_hyper_engine_info *eng, const char *prefix)
{
    if (!eng || !eng->elf_base || !eng->text_start || !prefix || !prefix[0]) return 0;
    size_t plen = strlen(prefix);
    uintptr_t result = 0;

    pthread_mutex_lock(&g_ld_he_sym_lock);
    if (!ld_he_load_debugdata_locked(eng)) {
        pthread_mutex_unlock(&g_ld_he_sym_lock);
        return 0;
    }
    const uint8_t *elf = g_ld_he_dbg_elf;
    size_t elf_len = g_ld_he_dbg_len;
    if (elf && elf_len >= 64u && memcmp(elf, "\x7f""ELF", 4) == 0 && elf[4] == 2u && elf[5] == 1u) {
        uint64_t e_shoff = 0;
        uint16_t e_shentsize = 0, e_shnum = 0;
        memcpy(&e_shoff, elf + 0x28, 8);
        memcpy(&e_shentsize, elf + 0x3a, 2);
        memcpy(&e_shnum, elf + 0x3c, 2);
        if (e_shoff && e_shentsize >= 64u && e_shnum &&
            e_shoff <= elf_len &&
            (uint64_t)e_shentsize * e_shnum <= elf_len - e_shoff) {
            for (uint16_t i = 0; i < e_shnum; i++) {
                const uint8_t *sh = elf + e_shoff + (size_t)i * e_shentsize;
                uint32_t sh_type = 0, sh_link = 0;
                uint64_t sh_offset = 0, sh_size = 0;
                memcpy(&sh_type, sh + 4, 4);
                memcpy(&sh_offset, sh + 24, 8);
                memcpy(&sh_size, sh + 32, 8);
                memcpy(&sh_link, sh + 40, 4);
                if (sh_type != 2u) continue; /* SHT_SYMTAB */
                if (sh_link >= e_shnum || sh_offset > elf_len || sh_size > elf_len - sh_offset) break;

                const uint8_t *str_sh = elf + e_shoff + (size_t)sh_link * e_shentsize;
                uint64_t str_off = 0, str_size = 0;
                memcpy(&str_off, str_sh + 24, 8);
                memcpy(&str_size, str_sh + 32, 8);
                if (str_off > elf_len || str_size == 0 || str_size > elf_len - str_off) break;

                const char *strtab = (const char *)(elf + str_off);
                size_t count = (size_t)(sh_size / 24u);
                size_t matches = 0;
                uint64_t matched_val = 0;
                for (size_t idx = 0; idx < count; idx++) {
                    const uint8_t *ent = elf + sh_offset + idx * 24u;
                    uint32_t st_name = 0;
                    uint8_t st_info = ent[4];
                    uint64_t st_value = 0;
                    memcpy(&st_name, ent + 0, 4);
                    memcpy(&st_value, ent + 8, 8);
                    if ((st_info & 0x0fu) != 2u || st_value == 0) continue; /* STT_FUNC */
                    if ((uint64_t)st_name >= str_size) continue;
                    size_t avail = (size_t)(str_size - st_name);
                    if (avail <= plen) continue;
                    const char *name = strtab + st_name;
                    if (strncmp(name, prefix, plen) == 0 && memchr(name, '\0', avail) != NULL) {
                        matches++;
                        if (matches == 1u) matched_val = st_value;
                        else break;
                    }
                }
                if (matches == 1u && matched_val >= g_ld_he_dbg_load_bias) {
                    uintptr_t rt = eng->elf_base + (uintptr_t)(matched_val - g_ld_he_dbg_load_bias);
                    if (rt >= eng->text_start && rt < eng->text_end) {
                        result = rt;
                    }
                }
                break;
            }
        }
    }
    pthread_mutex_unlock(&g_ld_he_sym_lock);
    return result;
}

static inline int ld_he_match_masked(uintptr_t addr, const uint32_t *pat,
                                     const uint32_t *msk, size_t n)
{
    const uint32_t *p = (const uint32_t *)addr;
    for (size_t i = 0; i < n; i++) {
        uint32_t m = msk ? msk[i] : 0xffffffffu;
        if ((p[i] & m) != (pat[i] & m)) return 0;
    }
    return 1;
}

/* Find all occurrences (up to max_out) of a masked ARM64 pattern in [start, end). */
static size_t ld_he_scan_masked_range(uintptr_t start, uintptr_t end,
                                      const uint32_t *pat, const uint32_t *msk,
                                      size_t n, uintptr_t *out, size_t max_out)
{
    if (!pat || n == 0 || !out || max_out == 0 || start >= end) return 0;
    size_t bytes = n * sizeof(uint32_t);
    if ((size_t)(end - start) < bytes) return 0;

    size_t anchor = 0;
    uint32_t anchor_mask = msk ? msk[0] : 0xffffffffu;
    for (size_t i = 0; i < n; i++) {
        uint32_t m = msk ? msk[i] : 0xffffffffu;
        if (m == 0xffffffffu) { anchor = i; anchor_mask = m; break; }
    }
    uint32_t anchor_val = pat[anchor] & anchor_mask;

    const uint32_t *base = (const uint32_t *)start;
    size_t total_words = (size_t)(end - start) / sizeof(uint32_t);
    size_t limit = total_words - n;
    size_t found = 0;
    for (size_t i = 0; i <= limit; i++) {
        if ((base[i + anchor] & anchor_mask) != anchor_val) continue;
        int ok = 1;
        for (size_t k = 0; k < n; k++) {
            if (k == anchor) continue;
            uint32_t m = msk ? msk[k] : 0xffffffffu;
            if ((base[i + k] & m) != (pat[k] & m)) { ok = 0; break; }
        }
        if (ok) {
            out[found++] = start + i * sizeof(uint32_t);
            if (found >= max_out) break;
        }
    }
    return found;
}

/* Fast-path check at elf_base + hint_vaddr; falls back to full .text scan. */
static uintptr_t ld_he_resolve_unique(const struct ld_hyper_engine_info *eng,
                                      uintptr_t hint_vaddr,
                                      const uint32_t *pat, const uint32_t *msk,
                                      size_t n)
{
    if (!eng || !eng->text_start || !pat || n == 0) return 0;
    size_t bytes = n * sizeof(uint32_t);
    if (hint_vaddr) {
        uintptr_t cand = eng->elf_base + hint_vaddr;
        if (cand >= eng->text_start && cand + bytes <= eng->text_end &&
            ld_he_match_masked(cand, pat, msk, n)) {
            return cand;
        }
    }
    uintptr_t hits[2] = {0, 0};
    size_t cnt = ld_he_scan_masked_range(eng->text_start, eng->text_end, pat, msk, n, hits, 2);
    return (cnt == 1) ? hits[0] : 0;
}

/* Resolve a function expected to lie near a known anchor (e.g. BindUMaskTex near BindUBO). */
static uintptr_t ld_he_resolve_near(const struct ld_hyper_engine_info *eng,
                                    uintptr_t hint_vaddr,
                                    uintptr_t anchor_addr, size_t back_span, size_t fwd_span,
                                    const uint32_t *pat, const uint32_t *msk, size_t n)
{
    if (!eng || !eng->text_start || !pat || n == 0) return 0;
    size_t bytes = n * sizeof(uint32_t);
    if (hint_vaddr) {
        uintptr_t cand = eng->elf_base + hint_vaddr;
        if (cand >= eng->text_start && cand + bytes <= eng->text_end &&
            ld_he_match_masked(cand, pat, msk, n)) {
            return cand;
        }
    }
    if (!anchor_addr) return 0;
    uintptr_t lo = (anchor_addr > eng->text_start + back_span) ? (anchor_addr - back_span) : eng->text_start;
    uintptr_t hi = (anchor_addr + fwd_span < eng->text_end) ? (anchor_addr + fwd_span) : eng->text_end;
    uintptr_t hits[2] = {0, 0};
    size_t cnt = ld_he_scan_masked_range(lo, hi, pat, msk, n, hits, 2);
    return (cnt == 1) ? hits[0] : 0;
}

static __attribute__((unused)) uintptr_t ld_he_resolve_sym_or_unique(
    const struct ld_hyper_engine_info *eng, const char *sym_prefix,
    uintptr_t hint_vaddr, const uint32_t *pat, const uint32_t *msk, size_t n)
{
    uintptr_t hit = ld_he_resolve_sym_prefix(eng, sym_prefix);
    if (hit) return hit;
    return ld_he_resolve_unique(eng, hint_vaddr, pat, msk, n);
}

static __attribute__((unused)) uintptr_t ld_he_resolve_sym_or_near(
    const struct ld_hyper_engine_info *eng, const char *sym_prefix,
    uintptr_t hint_vaddr, uintptr_t anchor_addr, size_t back_span, size_t fwd_span,
    const uint32_t *pat, const uint32_t *msk, size_t n)
{
    uintptr_t hit = ld_he_resolve_sym_prefix(eng, sym_prefix);
    if (hit) return hit;
    return ld_he_resolve_near(eng, hint_vaddr, anchor_addr, back_span, fwd_span, pat, msk, n);
}

#endif /* LIQUIDDOCK_HYPER_ENGINE_RESOLVER_H */
