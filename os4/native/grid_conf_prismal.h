#ifndef LIQUIDDOCK_GRID_CONF_PRISMAL_H
#define LIQUIDDOCK_GRID_CONF_PRISMAL_H

#include "grid_conf_types.h"

/* 纯十进制整数（无符号、无空格、无前导零、无多余字符），范围 [lo,hi]；出格 = 非法 */
static inline int ld_grid_parse_int(const char *s, int lo, int hi, int *outv)
{
    int v = 0;
    if (!s || !*s) return 0;
    if (s[0] == '0' && s[1] != '\0') return 0;  /* 非规范写法一律拒绝 */
    for (const char *p = s; *p; p++) {
        if (*p < '0' || *p > '9') return 0;
        if (v > 1000000) return 0;              /* 防溢出（远超合法上限） */
        v = v * 10 + (*p - '0');
    }
    if (v < lo || v > hi) return 0;
    *outv = v;
    return 1;
}

static inline int ld_grid_parse_signed_int(const char *s, int lo, int hi, int *outv)
{
    if (!s || !*s) return 0;
    int sign = 1;
    if (*s == '-') {
        sign = -1;
        ++s;
        if (!*s || *s == '0') return 0;
    }
    int abs_v = 0;
    if (!ld_grid_parse_int(s, 0, 1000000, &abs_v)) return 0;
    int v = sign * abs_v;
    if (v < lo || v > hi) return 0;
    *outv = v;
    return 1;
}

/* 0/1 开关（与 hooks_dock.c 相同：首字节 '0'/'1' 且恰好 2 字节） */
static inline int ld_grid_parse_bool01(const char *s, int *outv)
{
    if (!s || (s[0] != '0' && s[0] != '1') || s[1] != '\0') return 0;
    *outv = s[0] - '0';
    return 1;
}

/* 有限浮点，整串消费（与 hooks_dock.c 相同） */
static inline int ld_grid_parse_double(const char *s, double *outv)
{
    char *end = NULL;
    double v;
    if (!s || !*s) return 0;
    v = strtod(s, &end);
    if (end == s || *end != '\0' || !isfinite(v)) return 0;
    *outv = v;
    return 1;
}

/* Signed decimal accepted by Kotlin Double.toString; hex, whitespace, NaN and infinity rejected. */
static inline int ld_grid_parse_bounded_decimal(const char *s, double lo, double hi, double *outv)
{
    const char *q = s;
    int digits = 0, dots = 0;
    double v;
    if (!q || !*q) return 0;
    if (*q == '-' || *q == '+') ++q;
    for (; *q && *q != 'e' && *q != 'E'; ++q) {
        if (*q >= '0' && *q <= '9') ++digits;
        else if (*q == '.') ++dots;
        else return 0;
    }
    if (digits == 0 || dots > 1) return 0;
    if (*q == 'e' || *q == 'E') {
        int exponent_digits = 0;
        ++q;
        if (*q == '-' || *q == '+') ++q;
        for (; *q >= '0' && *q <= '9'; ++q) ++exponent_digits;
        if (exponent_digits == 0) return 0;
    }
    if (*q != '\0' || !ld_grid_parse_double(s, &v) || v < lo || v > hi) return 0;
    *outv = v;
    return 1;
}

struct ld_prismal_conf_entry {
    const char *name;
    size_t off;
    int is_bool;
    double lo, hi;
};

static inline const struct ld_prismal_conf_entry *ld_prismal_conf_table(size_t *out_n)
{
    static const struct ld_prismal_conf_entry tbl[] = {
        {"prismal_continuous_corners", offsetof(struct ld_prismal_options, continuous_corners), 1, 0, 1},
        {"prismal_show_normals", offsetof(struct ld_prismal_options, show_normals), 1, 0, 1},
        {"prismal_backlit_enabled", offsetof(struct ld_prismal_options, backlit_enabled), 1, 0, 1},
        {"prismal_blur", offsetof(struct ld_prismal_options, blur), 0, 0.0, 60.0},
        {"prismal_thickness", offsetof(struct ld_prismal_options, thickness), 0, 1.0, 60.0},
        {"prismal_lens_refraction", offsetof(struct ld_prismal_options, lens_refraction), 0, 0.0, 8.0},
        {"prismal_refraction_inset", offsetof(struct ld_prismal_options, refraction_inset), 0, 0.0, 80.0},
        {"prismal_htw", offsetof(struct ld_prismal_options, htw), 0, 1.0, 120.0},
        {"prismal_smin_smoothing", offsetof(struct ld_prismal_options, smin_smoothing), 0, 0.0, 24.0},
        {"prismal_backlit_width", offsetof(struct ld_prismal_options, backlit_width), 0, 0.0, 5.0},
        {"prismal_ior", offsetof(struct ld_prismal_options, ior), 0, 1.0, 2.0},
        {"prismal_normal_strength", offsetof(struct ld_prismal_options, normal_strength), 0, 0.0, 3.0},
        {"prismal_dome", offsetof(struct ld_prismal_options, dome), 0, 0.0, 2.0},
        {"prismal_depth_effect", offsetof(struct ld_prismal_options, depth_effect), 0, 0.0, 1.0},
        {"prismal_chromatic", offsetof(struct ld_prismal_options, chromatic), 0, 0.0, 40.0},
        {"prismal_brightness", offsetof(struct ld_prismal_options, brightness), 0, 0.5, 2.0},
        {"prismal_caustics", offsetof(struct ld_prismal_options, caustics), 0, 0.0, 1.0},
        {"prismal_highlight_width", offsetof(struct ld_prismal_options, highlight_width), 0, 0.5, 3.0},
        {"prismal_tint_r", offsetof(struct ld_prismal_options, tint_r), 0, 0.0, 255.0},
        {"prismal_tint_g", offsetof(struct ld_prismal_options, tint_g), 0, 0.0, 255.0},
        {"prismal_tint_b", offsetof(struct ld_prismal_options, tint_b), 0, 0.0, 255.0},
        {"prismal_tint_a", offsetof(struct ld_prismal_options, tint_a), 0, 0.0, 255.0},
        {"prismal_base_r", offsetof(struct ld_prismal_options, base_r), 0, 0.0, 255.0},
        {"prismal_base_g", offsetof(struct ld_prismal_options, base_g), 0, 0.0, 255.0},
        {"prismal_base_b", offsetof(struct ld_prismal_options, base_b), 0, 0.0, 255.0},
        {"prismal_base_a", offsetof(struct ld_prismal_options, base_a), 0, 0.0, 255.0},
        {"prismal_displacement_scale", offsetof(struct ld_prismal_options, displacement_scale), 0, 0.0, 4.0},
        {"prismal_edge_falloff", offsetof(struct ld_prismal_options, edge_falloff), 0, 0.0, 20.0},
        {"prismal_fresnel_reflect", offsetof(struct ld_prismal_options, fresnel_reflect), 0, 0.0, 5.0},
        {"prismal_dispersion_r", offsetof(struct ld_prismal_options, dispersion_r), 0, 0.0, 4.0},
        {"prismal_dispersion_b", offsetof(struct ld_prismal_options, dispersion_b), 0, 0.0, 4.0},
        {"prismal_vibrancy", offsetof(struct ld_prismal_options, vibrancy), 0, 0.0, 3.0},
        {"prismal_os4_edge_width_px", offsetof(struct ld_prismal_options, os4_edge_width_px), 0, 3.0, 64.0},
        {"prismal_os4_reflect_offset_px", offsetof(struct ld_prismal_options, os4_reflect_offset_px), 0, 0.0, 40.0},
        {"prismal_os4_reflection_strength", offsetof(struct ld_prismal_options, os4_reflection_strength), 0, 0.0, 2.0},
        {"prismal_os4_reflection_lighten", offsetof(struct ld_prismal_options, os4_reflection_lighten), 0, 0.0, 1.0},
        {"prismal_os4_directional_angle_range", offsetof(struct ld_prismal_options, os4_directional_angle_range), 0, 0.05, 1.50},
        {"prismal_os4_directional_intensity", offsetof(struct ld_prismal_options, os4_directional_intensity), 0, 0.0, 2.0},
        {"prismal_os4_directional_opposite_intensity", offsetof(struct ld_prismal_options, os4_directional_opposite_intensity), 0, 0.0, 2.0},
        {"prismal_light_dir_x", offsetof(struct ld_prismal_options, light_dir_x), 0, -2.0, 2.0},
        {"prismal_light_dir_y", offsetof(struct ld_prismal_options, light_dir_y), 0, -2.0, 2.0},
        {"prismal_shadow_r", offsetof(struct ld_prismal_options, shadow_r), 0, 0.0, 255.0},
        {"prismal_shadow_g", offsetof(struct ld_prismal_options, shadow_g), 0, 0.0, 255.0},
        {"prismal_shadow_b", offsetof(struct ld_prismal_options, shadow_b), 0, 0.0, 255.0},
        {"prismal_shadow_a", offsetof(struct ld_prismal_options, shadow_a), 0, 0.0, 255.0},
        {"prismal_shadow_softness", offsetof(struct ld_prismal_options, shadow_softness), 0, 0.0, 20.0},
        {"prismal_transmittance", offsetof(struct ld_prismal_options, transmittance), 0, 0.0, 1.0},
        {"prismal_backdrop_scale_x", offsetof(struct ld_prismal_options, backdrop_scale_x), 0, 0.25, 4.0},
        {"prismal_backdrop_scale_y", offsetof(struct ld_prismal_options, backdrop_scale_y), 0, 0.25, 4.0},
        {"prismal_parallax_scale", offsetof(struct ld_prismal_options, parallax_scale), 0, 0.0, 4.0},
        {"prismal_backlit_strength", offsetof(struct ld_prismal_options, backlit_strength), 0, 0.0, 1.0},
        {"prismal_backlit_extent", offsetof(struct ld_prismal_options, backlit_extent), 0, 0.0, 1.0},
        {"prismal_backlit_softness", offsetof(struct ld_prismal_options, backlit_softness), 0, 0.05, 2.0},
        {"prismal_disable_stationary_downsample", offsetof(struct ld_prismal_options, disable_stationary_downsample), 1, 0, 1},
        {"prismal_icon_downsample", offsetof(struct ld_prismal_options, icon_downsample), 1, 0, 1},
        {"prismal_ws_allapps_pause_glass", offsetof(struct ld_prismal_options, ws_allapps_pause_glass), 1, 0, 1},
        {"prismal_icon_fixed_wallpaper", offsetof(struct ld_prismal_options, icon_fixed_wallpaper), 1, 0, 1},
        {"prismal_widget_corner", offsetof(struct ld_prismal_options, widget_corner), 0, 0.0, 128.0},
        {"prismal_small_folder_corner", offsetof(struct ld_prismal_options, small_folder_corner), 0, 0.0, 128.0},
        {"prismal_outer_shadow_enabled", offsetof(struct ld_prismal_options, outer_shadow_enabled), 1, 0, 1},
        {"prismal_outer_shadow_radius", offsetof(struct ld_prismal_options, outer_shadow_radius), 0, 0.0, 24.0},
        {"prismal_outer_shadow_offset_y", offsetof(struct ld_prismal_options, outer_shadow_offset_y), 0, -16.0, 16.0},
        {"prismal_outer_shadow_r", offsetof(struct ld_prismal_options, outer_shadow_r), 0, 0.0, 255.0},
        {"prismal_outer_shadow_g", offsetof(struct ld_prismal_options, outer_shadow_g), 0, 0.0, 255.0},
        {"prismal_outer_shadow_b", offsetof(struct ld_prismal_options, outer_shadow_b), 0, 0.0, 255.0},
        {"prismal_outer_shadow_a", offsetof(struct ld_prismal_options, outer_shadow_a), 0, 0.0, 255.0},
        {"prismal_outer_shadow_light_follow", offsetof(struct ld_prismal_options, outer_shadow_light_follow), 0, 0.0, 1.0},
        {"prismal_icon_backlit_enabled", offsetof(struct ld_prismal_options, icon_backlit_enabled), 1, 0, 1},
        {"prismal_icon_outer_shadow_enabled", offsetof(struct ld_prismal_options, icon_outer_shadow_enabled), 1, 0, 1},
        {"prismal_motion_downsample", offsetof(struct ld_prismal_options, motion_downsample), 1, 0, 1},
        {"prismal_icon_return_fade", offsetof(struct ld_prismal_options, icon_return_fade), 1, 0, 1},
        {"prismal_stationary_sampling_scale", offsetof(struct ld_prismal_options, stationary_sampling_scale), 0, 0.25, 1.0},
        {"prismal_static_background", offsetof(struct ld_prismal_options, static_background), 1, 0, 1},
        {"prismal_scroll_sampling_cap", offsetof(struct ld_prismal_options, scroll_sampling_cap), 1, 0, 1},
        {"prismal_scroll_sampling_scale", offsetof(struct ld_prismal_options, scroll_sampling_scale), 0, 0.25, 1.0},
    };
    *out_n = sizeof(tbl) / sizeof(tbl[0]);
    return tbl;
}

/* Match `suffix` against `tbl[i].name + 8` (after "prismal_"). */
static inline int ld_prismal_conf_kv_suffix(const char *suffix, const char *val,
                                            struct ld_prismal_options *p, uint64_t seen[2])
{
    size_t n = 0;
    const struct ld_prismal_conf_entry *tbl = ld_prismal_conf_table(&n);
    for (size_t i = 0; i < n; ++i) {
        if (strcmp(suffix, tbl[i].name + 8) != 0) continue;
        size_t word = i >> 6;
        uint64_t bit = 1ull << (i & 63u);
        if (word >= 2u || (seen[word] & bit)) return -1;
        seen[word] |= bit;
        if (tbl[i].is_bool) {
            if (strcmp(val, "0") != 0 && strcmp(val, "1") != 0) return -1;
            *(int *)((uint8_t *)p + tbl[i].off) = (val[0] == '1') ? 1 : 0;
            return 1;
        } else {
            double v = 0;
            const char *q = val;
            int digits = 0, frac = 0, dot = 0;
            if (!q || !*q) return -1;
            if (*q == '-' || *q == '+') ++q;
            for (; *q; ++q) {
                if (*q >= '0' && *q <= '9') { ++digits; if (dot) ++frac; }
                else if (*q == '.' && !dot) dot = 1;
                else return -1;
            }
            if (digits == 0 || (dot && frac == 0)) return -1;
            char *endp = NULL;
            errno = 0;
            v = strtod(val, &endp);
            if (errno || !endp || *endp != '\0' || !isfinite(v) || v < tbl[i].lo || v > tbl[i].hi) return -1;
            *(double *)((uint8_t *)p + tbl[i].off) = v;
            return 1;
        }
    }
    return 0;
}

static inline int ld_prismal_conf_kv(const char *key, const char *val,
                                     struct ld_prismal_options *p, uint64_t seen[2])
{
    if (!key || strncmp(key, "prismal_", 8) != 0) return 0;
    return ld_prismal_conf_kv_suffix(key + 8, val, p, seen);
}

static inline void ld_prismal_inherit_unset(struct ld_prismal_options *dst,
                                            const struct ld_prismal_options *base,
                                            const uint64_t seen[2])
{
    size_t n = 0;
    const struct ld_prismal_conf_entry *tbl = ld_prismal_conf_table(&n);
    for (size_t i = 0; i < n; ++i) {
        size_t word = i >> 6;
        uint64_t bit = 1ull << (i & 63u);
        if (word < 2u && (seen[word] & bit)) continue;
        size_t sz = tbl[i].is_bool ? sizeof(int) : sizeof(double);
        memcpy((uint8_t *)dst + tbl[i].off, (const uint8_t *)base + tbl[i].off, sz);
    }
    dst->large_folder_corner = base->large_folder_corner;
    dst->large_folder_2x1_corner = base->large_folder_2x1_corner;
}

/* Compatibility with old publishers which emitted two special global icon
 * switches. Generic, explicit icon-scope fields take precedence. Never let an
 * old switch override another component's inherited edge material. */
static inline void ld_prismal_normalize_icon_switches(
        struct ld_prismal_options scopes[LD_GLASS_SCOPE_COUNT],
        const struct ld_prismal_options *base, const uint64_t icon_seen[2])
{
    struct ld_prismal_options *icon = &scopes[LD_GLASS_SCOPE_ICON];
    size_t n = 0;
    const struct ld_prismal_conf_entry *tbl = ld_prismal_conf_table(&n);
    for (size_t i = 0; i < n; ++i) {
        size_t word = i >> 6;
        if (word >= 2u || (icon_seen[word] & (1ull << (i & 63u)))) continue;
        if (tbl[i].off == offsetof(struct ld_prismal_options, backlit_enabled) &&
            base->icon_backlit_enabled >= 0)
            icon->backlit_enabled = base->icon_backlit_enabled;
        if (tbl[i].off == offsetof(struct ld_prismal_options, outer_shadow_enabled) &&
            base->icon_outer_shadow_enabled >= 0)
            icon->outer_shadow_enabled = base->icon_outer_shadow_enabled;
    }
    for (int i = 0; i < LD_GLASS_SCOPE_COUNT; ++i) {
        scopes[i].icon_backlit_enabled = -1;
        scopes[i].icon_outer_shadow_enabled = -1;
    }
}

/* Plain decimal only (no exponent, whitespace, NaN or infinity). */
static inline int ld_grid_parse_plain_decimal(const char *s, double lo, double hi, double *outv)
{
    const char *p=s;
    int digits=0, fraction_digits=0, dot=0;
    double v;
    if(!p || !*p) return 0;
    if(*p=='-' || *p=='+') ++p;
    for(;*p;++p) {
        if(*p>='0' && *p<='9') { ++digits; if(dot) ++fraction_digits; }
        else if(*p=='.' && !dot) dot=1;
        else return 0;
    }
    if(digits==0 || (dot && fraction_digits==0) || !ld_grid_parse_double(s,&v)
            || v<lo || v>hi) return 0;
    *outv=v;
    return 1;
}



/* AOT addresses extracted from the installed Launcher .gnu_debugdata by the
 * module app. Address bounds are checked against mapped executable segments;
 * optional exact-build checks are controlled by hook_safety_enabled. */
static inline int ld_grid_parse_aot_targets_ex(const char *s,uint64_t *vaddr,size_t *bytes,size_t count,size_t max_bytes,int allow_zero)
{
    if(!s || !*s) return 0;
    const char *p=s;
    if(count<1 || count>32) return 0;
    for(size_t i=0;i<count;i++) {
        if(p[0]!='0' || p[1]!='x') return 0;
        p+=2;
        if(!((*p>='0' && *p<='9') || (*p>='a' && *p<='f'))) return 0;
        const char *start=p;
        errno=0;
        char *end=NULL;
        unsigned long long address=strtoull(p,&end,16);
        if(errno || end==p || *end!=':' || (size_t)(end-start)>12) return 0;
        p=end+1;
        size_t length=0;
        const char *last=p;
        while(*p>='0' && *p<='9') {
            if(length>max_bytes) return 0;
            length=length*10+(size_t)(*p-'0');
            p++;
        }
        if(p==last || (*last=='0' && p-last>1)) return 0;
        if(allow_zero && address==0 && length==0) {
            vaddr[i]=0;
            bytes[i]=0;
        } else {
            if(address<0x4000 || address%4 || length<8 || length>max_bytes
                    || address>UINTPTR_MAX
                    || (uintptr_t)length>UINTPTR_MAX-(uintptr_t)address)
                return 0;
            vaddr[i]=(uint64_t)address;
            bytes[i]=length;
        }
        if(i+1<count) {
            if(*p!=',') return 0;
            p++;
        } else if(*p!='\0') return 0;
    }
    for(size_t i=0;i<count;i++)
        for(size_t j=i+1;j<count;j++)
            if(vaddr[i]!=0 && vaddr[i]==vaddr[j]) return 0;
    return 1;
}
static inline int ld_grid_parse_aot_targets_max(const char *s,uint64_t *vaddr,size_t *bytes,size_t count,size_t max_bytes)
{
    return ld_grid_parse_aot_targets_ex(s,vaddr,bytes,count,max_bytes,0);
}
static inline int ld_grid_parse_aot_targets(const char *s,uint64_t *vaddr,size_t *bytes,size_t count)
{
    return ld_grid_parse_aot_targets_max(s,vaddr,bytes,count,2048);
}


#endif /* LIQUIDDOCK_GRID_CONF_PRISMAL_H */
