#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static void ld_blog(const char *fmt, ...) { (void)fmt; }
#include "grid_conf.h"
#include "hook_page_pin.h"
static struct ld_grid_conf g_home_options;
static unsigned g_ld_conf_inotify_active, g_ld_conf_inotify_gen, g_dock_size_dirty;
static int g_icon_glass_radius_installed;
#include "preview_lattice.h"
#include "preview_motion.h"
#include "preview_static_scene.h"
#include "glass_superellipse.h"
#define LD_FOLDER_SWIPE_PAGE_H
static uint64_t g_fsp_clip_until_ms;
static int64_t g_fsp_clip_folder_id;
static uint64_t ld_fsp_now_ms(void){return 100;}
#include "prismal_glass.h"

static int elide_square(float size) {
    /* Opaque normal SourceOver paint and valid optional rect, using exactly
     * the fields the production SaveLayer predicate recognizes. */
    _Alignas(8) uint8_t paint[0x90] = {0};
    _Alignas(8) uint8_t bounds[0x20] = {0};
    float alpha = 1.f, rect[4] = {0.f, 0.f, size, size};
    memcpy(paint + 0x0c, &alpha, sizeof alpha);
    paint[0x3c] = 3;
    memcpy(bounds, rect, sizeof rect);
    bounds[16] = 1;
    return ld_should_elide_icon_savelayer(paint, bounds, NULL, 2, 0);
}

/* Exercise the same render -> BindUBO path as Impeller. The fake native
 * renderer supplies its current geometry to the UBO and records what was drawn. */
static uint8_t icon_ubo[0x180];
static int icon_scissor_calls;
static uint64_t icon_last_lt,icon_last_rb,icon_first_lt,icon_first_rb;
static float icon_render_w, icon_render_h, icon_render_x, icon_render_y;
static float icon_f32(size_t off) {
    float v;
    memcpy(&v, icon_ubo + off, sizeof v);
    return v;
}
static uint8_t *map_icon_ubo(void *buffer) { return buffer; }
static uint8_t icon_bind_ok(void *binder, void *view) { (void)binder; (void)view; return 1; }
static void icon_set_scissor(void *pass, uint64_t lt, uint64_t rb) {
    (void)pass;if(!icon_scissor_calls){icon_first_lt=lt;icon_first_rb=rb;}icon_last_lt=lt;icon_last_rb=rb;
    icon_scissor_calls++;
}
static uint8_t render_icon_test(void *self, const void *ctx, const void *entity, void *pass) {
    (void)ctx; (void)entity; (void)pass;
    memcpy(&icon_render_w, (uint8_t *)self + 0x1c8u, 4);
    memcpy(&icon_render_h, (uint8_t *)self + 0x1ccu, 4);
    /* 1383 Render: fallback origin is physical self+1d0/1d4; the
     * actual alternate origin/size is chosen only when both lengths >0. */
    float alt[4];memcpy(alt,(uint8_t*)self+0x1d8u,sizeof alt);
    if(alt[2]>0&&alt[3]>0){icon_render_x=alt[0];icon_render_y=alt[1];}
    else{memcpy(&icon_render_x,(uint8_t*)self+0x1d0u,4);memcpy(&icon_render_y,(uint8_t*)self+0x1d4u,4);}
    memset(icon_ubo, 0, sizeof icon_ubo);
    ld_write_vec3(icon_ubo, 0x10u, icon_render_w, icon_render_h, 30.0f);
    struct { void *buf, *p1, *p2; uint64_t offset, len; } view =
        {icon_ubo, NULL, NULL, 0, sizeof icon_ubo};
    return repl_bind_ubo(NULL, &view);
}
static void test_icon_edge_render(void) {
    struct ld_prismal_options global, scopes[LD_GLASS_SCOPE_COUNT];
    ld_prismal_options_defaults(&global);
    for (int i = 0; i < LD_GLASS_SCOPE_COUNT; i++) scopes[i] = global;
    struct ld_prismal_options *icon = &scopes[LD_GLASS_SCOPE_ICON];
    icon->outer_shadow_enabled = 1;
    icon->outer_shadow_radius = 4.0;
    icon->outer_shadow_offset_y = -2.0;
    icon->outer_shadow_r = 19;
    icon->outer_shadow_g = 45;
    icon->outer_shadow_b = 83;
    icon->outer_shadow_a = 120;
    icon->outer_shadow_light_follow = 0.75;
    icon->backlit_width = 1.2;
    icon->backlit_strength = 0.65;
    ld_prismal_publish_scoped_opts(&global, scopes);
    g_orig_glass_contents_render = render_icon_test;
    g_fn_devbuf_get_contents = map_icon_ubo;
    g_orig_bind_ubo = icon_bind_ok;
    g_orig_set_scissor = icon_set_scissor;
    g_prismal_glass_active = 1;
    g_ld_gse_tls_kind = LD_GLASS_KIND_SMALL_ICON;
    g_ld_gse_tls_kind_known = 1;
    uint8_t contents[0x200] = {0};
    ld_write_vec4(contents, 0x1d8u, 0, 0, 160, 160);
    ld_write_vec2(contents, 0x1c8u, 160, 160);
    uint8_t original[sizeof contents];
    memcpy(original, contents, sizeof contents);
    float entity[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 200,200,0,1};
    int pass = 0, other = 0;
    repl_set_scissor(&pass, 0, ((uint64_t)1000 << 32) | 1000);
    icon_scissor_calls = 0;
    assert(repl_glass_contents_render(contents, NULL, entity, &pass));
    float d = ld_prismal_get_density();
    /* A geometry-only icon classification and roomy scissor are not ownership. */
    assert(icon_f32(0x12c) == 0 && icon_f32(0x130) == 0);
    assert(fabsf(icon_f32(0x134) + 2.0f * d) < 1e-5f);
    assert(fabsf(icon_f32(0x138) - 0.75f) < 1e-5f);
    assert(fabsf(icon_f32(0x120) - 19.0f / 255.0f) < 1e-5f);
    assert(fabsf(icon_f32(0x124) - 45.0f / 255.0f) < 1e-5f);
    assert(fabsf(icon_f32(0x128) - 83.0f / 255.0f) < 1e-5f);
    assert(fabsf(icon_f32(0x110) - 1.2f * d) < 1e-5f);
    assert(fabsf(icon_f32(0x114) - 0.65f) < 1e-5f);
    float pad = icon_f32(0x13c);
    assert(pad == 0);
    assert(fabsf(icon_render_w - (160.0f + 2.0f * pad)) < 1e-4f);
    assert(fabsf(icon_render_h - icon_render_w) < 1e-4f);
    assert(!memcmp(contents, original, sizeof contents));
    assert(icon_scissor_calls == 0);
    assert(!g_tls_icon_shadow_draw && g_tls_expand_pad_px == 0.0f);

    // A rotated affine matrix cannot replace a verified live owner.
    float rotated[16] = {0,1,0,0, -1,0,0,0, 0,0,1,0, 400,200,0,1};
    assert(repl_glass_contents_render(contents, NULL, rotated, &pass));
    assert(icon_f32(0x12c) == 0 && icon_render_w == 160);
    assert(!memcmp(contents, original, sizeof contents));
    rotated[3] = 0.1f;
    assert(repl_glass_contents_render(contents, NULL, rotated, &pass));
    assert(icon_f32(0x12c) == 0 && icon_render_w == 160);

    // Tight clip and unmatched pass never draw a corner-only shadow.
    repl_set_scissor(&pass, ((uint64_t)200 << 32) | 200,
                     ((uint64_t)360 << 32) | 360);
    icon_scissor_calls = 0;
    assert(repl_glass_contents_render(contents, NULL, entity, &pass));
    assert(icon_f32(0x12c) == 0 && icon_f32(0x130) == 0 && icon_f32(0x13c) == 0);
    assert(icon_render_w == 160 && icon_render_h == 160);
    assert(fabsf(icon_f32(0x114) - 0.65f) < 1e-5f);
    assert(!memcmp(contents, original, sizeof contents) && icon_scissor_calls == 0);
    repl_set_scissor(&other, 0, ((uint64_t)1000 << 32) | 1000);
    assert(repl_glass_contents_render(contents, NULL, entity, &pass));
    assert(icon_f32(0x12c) == 0 && icon_render_w == 160);
    g_orig_set_scissor = NULL;
    assert(repl_glass_contents_render(contents, NULL, entity, &other));
    assert(icon_f32(0x12c) == 0 && icon_render_w == 160);
    g_orig_set_scissor = icon_set_scissor;

    // Explicit switch off is not a global change.
    icon->outer_shadow_enabled = 0;
    ld_prismal_publish_scoped_opts(&global, scopes);
    repl_set_scissor(&pass, 0, ((uint64_t)1000 << 32) | 1000);
    assert(repl_glass_contents_render(contents, NULL, entity, &pass));
    // Preserve separately enabled in-quad outline, but no unproven extrusion.
    assert(icon_f32(0x12c) == 0 && icon_f32(0x130) == 0);
    assert(icon_f32(0x114) > 0 && icon_f32(0x13c) == 0);
    assert(icon_render_w == 160);
    icon->icon_backlit_enabled = 0;
    ld_prismal_publish_scoped_opts(&global, scopes);
    assert(repl_glass_contents_render(contents, NULL, entity, &pass));
    assert(icon_f32(0x12c) == 0 && icon_f32(0x130) == 0 && icon_render_w == 160);
    assert(icon_f32(0x114)==0 && icon_f32(0x13c)==0);
    g_ld_gse_tls_kind = LD_GLASS_KIND_NONE;
    g_ld_gse_tls_kind_known = 0;
}

/* Exact 1383 render bridge fixture: physical draw uses identity but the
 * local leaf ClipRRect was authored in dp. Only its glass draw may widen. */
static void icon_wr64(void*p,unsigned off,uint64_t v){memcpy((uint8_t*)p+off,&v,8);}
static void icon_vec(void*p,unsigned off,void*data,unsigned bytes){uintptr_t b=(uintptr_t)data;icon_wr64(p,off,b);icon_wr64(p,off+8,b+bytes);icon_wr64(p,off+16,b+bytes);}
static void test_icon_local_clip_render(void){
    struct ld_prismal_options o;ld_prismal_options_defaults(&o);
    o.icon_outer_shadow_enabled=1;o.outer_shadow_radius=4;o.outer_shadow_a=120;o.outer_shadow_offset_y=2;
    ld_prismal_publish_scoped_opts(&o,NULL);
    g_orig_glass_contents_render=render_icon_test;g_fn_devbuf_get_contents=map_icon_ubo;g_orig_bind_ubo=icon_bind_ok;g_orig_set_scissor=icon_set_scissor;
    g_prismal_glass_active=1;g_ld_gse_tls_kind=LD_GLASS_KIND_SMALL_ICON;g_ld_gse_tls_kind_known=1;
    _Alignas(8) uint8_t canvas[0x190]={0},sub[0x30]={0},cov[0x40]={0},replay[0x120]={0},rec[0x260]={0},contents[0x200]={0},pass[0x1980]={0},ctx[0x28]={0};
    /* Actual LazyRenderingConfig is 24 bytes; last word owns InlinePassContext. */
    uintptr_t pages[]={(uintptr_t)rec},contexts[6]={0,0,(uintptr_t)ctx,0,0,(uintptr_t)ctx},vt[12]={0};
    g_icon_clip_engine_base=(uintptr_t)vt-0x119e938u;vt[0x58/8]=g_icon_clip_engine_base+0xe01148u;icon_wr64(pass,0,(uintptr_t)vt);icon_wr64(pass,0x20,1000);icon_wr64(pass,0x28,1000);icon_wr64(pass,0x2d0,0x123456);
    float vp[6]={0,1000,1000,0,0,1},P[16]={.002f,0,0,0,0,-.002f,0,0,0,0,1,0,-1,1,0,1};memcpy(pass+0x1958,vp,24);memcpy(pass+0x178,P,64);
    icon_wr64(ctx,0x20,(uintptr_t)pass);icon_vec(canvas,0x160,contexts,3*sizeof(uintptr_t));
    icon_vec(canvas,0xf8,sub,sizeof sub);icon_vec(sub,0x18,cov,sizeof cov);icon_vec(sub,0,replay,sizeof replay);icon_wr64(canvas,0x120,(uintptr_t)pages);icon_wr64(canvas,0x128,(uintptr_t)(pages+1));icon_wr64(canvas,0x140,1);
    float base[4]={0,0,1000,1000},leaf[4]={100,100,260,260},matrix[16]={160.f/60,0,0,0,0,160.f/60,0,0,0,0,1,0,100,100,0,1},entity[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    memcpy(cov,base,16);cov[0x10]=1;memcpy(cov+0x20,leaf,16);cov[0x30]=1;icon_wr64(cov+0x20,0x18,1);memcpy(replay+0x108,leaf,16);replay[0x118]=1;ld_write_u32(replay,0xc4,1);ld_write_u32(replay,0x11c,7);ld_write_u32(rec,0x40,7);icon_wr64(rec,0x48,1);rec[0x63]=1;ld_write_vec2(rec,0x64,12,12);ld_write_vec4(rec,0x7c,0,0,60,60);memcpy(rec,matrix,64);memcpy(rec+0x8c,matrix,64);memcpy(replay+0xc8,matrix,64);
    ld_write_vec4(contents,0x1d8,100,100,160,160);ld_write_vec2(contents,0x1c8,160,160);uint8_t orig[sizeof contents];memcpy(orig,contents,sizeof contents);
    struct ld_gse_draw_kind draw={.kind=LD_GLASS_KIND_SMALL_ICON,.known=1,.canvas=canvas,.icon_identity=1};g_ld_gse_draw_kind=&draw;
    uint64_t lt=ld_icon_scissor_xy(100,100),rb=ld_icon_scissor_xy(260,260);
    repl_set_scissor(pass,lt,rb);icon_scissor_calls=0;
    assert(repl_glass_contents_render(contents,NULL,entity,pass));
    assert(icon_render_w>160&&icon_f32(0x12c)>0&&icon_scissor_calls==2&&icon_last_lt==lt&&icon_last_rb==rb);
    assert(fabsf(icon_render_x+icon_render_w*.5f-180.f)<1e-4f);
    assert(fabsf(icon_render_y+icon_render_h*.5f-180.f)<1e-4f);
    assert(!memcmp(contents,orig,sizeof orig));
    /* Fallback rect and native physical SDF origin must expand together.
     * Native physical size feeds shape construction before BindUBO. */
    ld_write_vec4(contents,0x1d8,0,0,0,0);
    ld_write_vec4(contents,0x28,100,100,260,260);
    ld_write_vec2(contents,0x1d0,100,100);
    uint8_t fallback_orig[sizeof contents];memcpy(fallback_orig,contents,sizeof contents);
    repl_set_scissor(pass,lt,rb);icon_scissor_calls=0;
    assert(repl_glass_contents_render(contents,NULL,entity,pass));
    float physical_pad=icon_f32(0x13c);
    assert(physical_pad>0 && fabsf(icon_render_w-160-2*physical_pad)<1e-4f);
    assert(fabsf(icon_render_x+icon_render_w*.5f-180.f)<1e-4f);
    assert(fabsf(icon_render_y+icon_render_h*.5f-180.f)<1e-4f);
    assert(!memcmp(contents,fallback_orig,sizeof contents));
    assert(icon_scissor_calls==2 && icon_last_lt==lt && icon_last_rb==rb);
    /* Unproved fallback must not mutate either origin or native extent. */
    draw.icon_identity=0;icon_scissor_calls=0;
    assert(repl_glass_contents_render(contents,NULL,entity,pass));
    assert(icon_render_x==100&&icon_render_y==100&&icon_render_w==160&&icon_render_h==160);
    assert(!memcmp(contents,fallback_orig,sizeof contents)&&icon_scissor_calls==0);
    /* An alternate extent below the hook threshold is not native fallback. */
    draw.icon_identity=1;ld_write_vec4(contents,0x1d8,100,100,6,6);
    icon_scissor_calls=0;
    assert(repl_glass_contents_render(contents,NULL,entity,pass));
    assert(icon_render_x==100&&icon_render_y==100&&icon_render_w==160&&icon_render_h==160);
    assert(icon_f32(0x13c)==0&&icon_scissor_calls==0);
    memcpy(contents,orig,sizeof orig);
    draw.icon_identity=0;icon_scissor_calls=0;
    assert(repl_glass_contents_render(contents,NULL,entity,pass));assert(icon_render_w==160&&icon_f32(0x12c)==0&&icon_scissor_calls==0);
    /* Even a genuine owner cannot attest a stale wide scissor. */
    draw.icon_identity=1;
    repl_set_scissor(pass,ld_icon_scissor_xy(0,0),ld_icon_scissor_xy(1000,1000));icon_scissor_calls=0;
    assert(repl_glass_contents_render(contents,NULL,entity,pass));
    assert(icon_render_w==160&&icon_f32(0x12c)==0&&icon_scissor_calls==0);
    repl_set_scissor(pass,lt,rb);
    /* Nested pass (two full records) still cannot widen the leaf. */
    icon_vec(canvas,0x160,contexts,sizeof contexts);icon_scissor_calls=0;
    assert(repl_glass_contents_render(contents,NULL,entity,pass));assert(icon_render_w==160&&icon_scissor_calls==0);
    /* True nested subpass: origin translates global coverage into the
     * local Pass target. The entire halo still fits both actual ancestors. */
    _Alignas(8) uint8_t nested_sub[0x60]={0},outer_cov[0x40]={0},outer_replay[0x120]={0},saved_layer[0x138]={0};
    float root_base[4]={0,0,1600,1400},root_parent[4]={100,100,1450,1300};
    float child_base[4]={200,150,1200,1150},child_leaf[4]={300,250,460,410};
    memcpy(outer_cov,root_base,16);outer_cov[0x10]=1;
    memcpy(outer_cov+0x20,root_parent,16);outer_cov[0x30]=1;icon_wr64(outer_cov+0x20,0x18,1);
    memcpy(outer_replay+0x108,root_parent,16);outer_replay[0x118]=1;ld_write_u32(outer_replay,0xc4,1);
    memcpy(cov,child_base,16);icon_wr64(cov,0x18,1);
    memcpy(cov+0x20,child_leaf,16);icon_wr64(cov+0x20,0x18,2);
    memcpy(replay+0x108,child_leaf,16);icon_wr64(rec,0x48,2);
    matrix[12]=300;matrix[13]=250;memcpy(rec,matrix,64);memcpy(rec+0x8c,matrix,64);
    float local_clip_matrix[16];memcpy(local_clip_matrix,matrix,64);local_clip_matrix[12]-=200;local_clip_matrix[13]-=150;memcpy(replay+0xc8,local_clip_matrix,64);
    ld_write_vec2(saved_layer,0x128,200,150);
    icon_vec(nested_sub,0x18,outer_cov,sizeof outer_cov);icon_vec(nested_sub,0,outer_replay,sizeof outer_replay);
    memcpy(nested_sub+0x30,sub,0x30);
    icon_vec(canvas,0xf8,nested_sub,sizeof nested_sub);icon_vec(canvas,0x178,saved_layer,sizeof saved_layer);
    icon_vec(canvas,0x160,contexts,sizeof contexts);icon_scissor_calls=0;
    assert(repl_glass_contents_render(contents,NULL,entity,pass));
    assert(icon_render_w>160&&icon_scissor_calls==2&&icon_last_lt==lt&&icon_last_rb==rb);
    /* SaveLayer floor/ceil rounds fractional global bounds to the actual
     * texture extent; a full halo must still remain inside unrounded clips. */
    float fractional[4]={200.8f,150.9f,1199.7f,1149.8f};
    memcpy(cov,fractional,16);icon_scissor_calls=0;
    assert(repl_glass_contents_render(contents,NULL,entity,pass));
    assert(icon_render_w>160&&icon_scissor_calls==2);
    memcpy(cov,child_base,16);
    /* Any ancestor GPU geometry may represent a nonrectangular clip. */
    icon_wr64(outer_replay,8,1);icon_scissor_calls=0;
    assert(repl_glass_contents_render(contents,NULL,entity,pass));assert(icon_render_w==160&&icon_scissor_calls==0);
    icon_wr64(outer_replay,8,0);
    /* A genuine outer ancestor crops only the halo; body remains intact. */
    root_parent[0]=290;memcpy(outer_cov+0x20,root_parent,16);memcpy(outer_replay+0x108,root_parent,16);
    icon_scissor_calls=0;assert(repl_glass_contents_render(contents,NULL,entity,pass));assert(icon_render_w>160&&icon_scissor_calls==2);
    root_parent[0]=100;memcpy(outer_cov+0x20,root_parent,16);memcpy(outer_replay+0x108,root_parent,16);
    icon_wr64(cov,0x18,0);icon_scissor_calls=0;
    assert(repl_glass_contents_render(contents,NULL,entity,pass));assert(icon_render_w==160&&icon_scissor_calls==0);
    icon_wr64(cov,0x18,1);
    ld_write_vec2(saved_layer,0x128,199,150);icon_scissor_calls=0;
    assert(repl_glass_contents_render(contents,NULL,entity,pass));assert(icon_render_w==160&&icon_scissor_calls==0);
    ld_write_vec2(saved_layer,0x128,200,150);
    icon_wr64(pass,0x2d0,0x987654);icon_scissor_calls=0;
    assert(repl_glass_contents_render(contents,NULL,entity,pass));assert(icon_render_w==160&&icon_scissor_calls==0);
    g_icon_clip_engine_base=0;g_ld_gse_draw_kind=NULL;g_ld_gse_tls_kind=LD_GLASS_KIND_NONE;g_ld_gse_tls_kind_known=0;
}

/* These controls existed in the native schema while their OS4 UI routes
 * were hidden. Exercise parsing, scoped bake, and the actual render/BindUBO
 * sequence for each known non-icon kind. No change to capture/layer policy. */
static void test_component_edge_render(void) {
    static const char conf_text[] =
        "glass_enabled=1\n"
        "prismal_outer_shadow_enabled=1\nprismal_outer_shadow_radius=2.0\n"
        "prismal_outer_shadow_a=100.0\nprismal_backlit_enabled=1\n"
        "prismal_backlit_width=0.4\nprismal_backlit_strength=0.2\n"
        "prismal_scope_dock_outer_shadow_radius=3.0\nprismal_scope_dock_outer_shadow_a=110.0\n"
        "prismal_scope_dock_backlit_width=0.6\n"
        "prismal_scope_widget_outer_shadow_radius=4.0\nprismal_scope_widget_outer_shadow_a=120.0\n"
        "prismal_scope_widget_backlit_width=0.8\n"
        "prismal_scope_large_folder_outer_shadow_radius=5.0\nprismal_scope_large_folder_outer_shadow_a=130.0\n"
        "prismal_scope_large_folder_backlit_width=1.0\n"
        "prismal_scope_popup_outer_shadow_radius=6.0\nprismal_scope_popup_outer_shadow_a=140.0\n"
        "prismal_scope_popup_backlit_width=1.2\n"
        "end=1\n";
    struct ld_grid_conf conf;
    assert(ld_grid_conf_parse(conf_text, strlen(conf_text), &conf));
    ld_prismal_publish_scoped_opts(&conf.prismal, conf.prismal_scopes);
    g_prismal_glass_active = 1;
    g_orig_glass_contents_render = render_icon_test;
    g_fn_devbuf_get_contents = map_icon_ubo;
    g_orig_bind_ubo = icon_bind_ok;
    g_orig_set_scissor = icon_set_scissor;
    struct {
        enum ld_glass_kind kind;
        float radius, alpha, width;
        float geo_w, geo_h;
    } cases[] = {
        {LD_GLASS_KIND_DOCK, 3.f, 110.f, 0.6f, 550.f, 140.f},
        {LD_GLASS_KIND_WIDGET, 4.f, 120.f, 0.8f, 400.f, 400.f},
        {LD_GLASS_KIND_LARGE_FOLDER, 5.f, 130.f, 1.f, 500.f, 500.f},
        {LD_GLASS_KIND_LARGE_FOLDER_2X1, 5.f, 130.f, 1.f, 500.f, 260.f},
        {LD_GLASS_KIND_POPUP, 6.f, 140.f, 1.2f, 400.f, 450.f},
    };
    float d = ld_prismal_get_density();
    float entity[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 200,200,0,1};
    static _Alignas(8) uint8_t pass[0x1980],other[0x1980];
    static uintptr_t vt[12];
    g_icon_clip_engine_base=(uintptr_t)vt-0x119e938u;vt[0x58/8]=g_icon_clip_engine_base+0xe01148u;
    icon_wr64(pass,0,(uintptr_t)vt);icon_wr64(pass,0x20,2000);icon_wr64(pass,0x28,1800);icon_wr64(pass,0x2d0,0x123456);
    icon_wr64(other,0,(uintptr_t)vt);icon_wr64(other,0x2d0,0x654321);
    const uint64_t old_lt=ld_icon_scissor_xy(5,6),old_rb=ld_icon_scissor_xy(1000,1200);
    repl_set_scissor(pass,old_lt,old_rb);
    for (unsigned i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        uint8_t contents[0x200] = {0}, original[0x200];
        ld_write_vec4(contents, 0x1d8u, 0, 0, cases[i].geo_w, cases[i].geo_h);
        ld_write_vec2(contents, 0x1c8u, cases[i].geo_w, cases[i].geo_h);
        memcpy(original, contents, sizeof contents);
        g_ld_gse_tls_kind = cases[i].kind;
        g_ld_gse_tls_kind_known = 1;
        icon_scissor_calls=0;
        assert(repl_glass_contents_render(contents, NULL, entity, pass));
        assert(icon_scissor_calls==2&&icon_last_lt==old_lt&&icon_last_rb==old_rb);
        assert(icon_first_lt==0&&icon_first_rb==ld_icon_scissor_xy(2000,1800));
        assert(fabsf(icon_f32(0x12c) - cases[i].alpha / 255.f) < 1e-5f);
        assert(fabsf(icon_f32(0x130) - cases[i].radius * d) < 1e-5f);
        assert(fabsf(icon_f32(0x110) - cases[i].width * d) < 1e-5f);
        assert(fabsf(icon_f32(0x114) - 0.2f) < 1e-5f); /* unset field inherits global */
        assert(icon_f32(0x13c) > 0.f);
        assert(icon_render_w > cases[i].geo_w && icon_render_h > cases[i].geo_h);
        assert(!memcmp(contents, original, sizeof contents));
        assert(!g_tls_icon_shadow_draw && g_tls_expand_pad_px == 0.f);
        /* A different pass's tracked state cannot restore this one.
         * Preserve the native scissor rather than leak an unbounded write. */
        repl_set_scissor(other,ld_icon_scissor_xy(11,12),ld_icon_scissor_xy(230,240));
        icon_scissor_calls=0;
        assert(repl_glass_contents_render(contents,NULL,entity,pass));
        assert(icon_scissor_calls==0&&g_tls_scissor_pass==other);
        assert(!memcmp(contents,original,sizeof contents));
        repl_set_scissor(pass,old_lt,old_rb);
        icon_wr64(pass,0x2d0,0x987654);icon_scissor_calls=0;
        assert(repl_glass_contents_render(contents,NULL,entity,pass));assert(icon_scissor_calls==0);
        icon_wr64(pass,0x2d0,0x123456);
        repl_set_scissor(pass,old_lt,old_rb);
    }
    g_icon_clip_engine_base=0;g_tls_scissor_pass=NULL;
    g_ld_gse_tls_kind = LD_GLASS_KIND_NONE;
    g_ld_gse_tls_kind_known = 0;
}


/* This uses the production UBO write path with a verified model/clip and
 * encoded occupied cells, not a synthetic renderer texture. */
static void test_preview_grid_ubo(void) {
    struct ld_prismal_options o;
    struct ld_prismal_baked_ubo baked;
    ld_prismal_options_defaults(&o);
    ld_prismal_bake_ubo(&baked,&o,3.0f);
    g_home_options.glass_enabled=1;g_home_options.glass_icons=1;
    g_home_options.large_folder_glass=1;g_preview_lattice_enabled=1;
    g_home_options.glass_icon_corner=16;
    struct ld_prismal_options scopes[LD_GLASS_SCOPE_COUNT];
    for(int i=0;i<LD_GLASS_SCOPE_COUNT;i++)scopes[i]=o;
    scopes[LD_GLASS_SCOPE_ICON].lens_refraction=0;
    scopes[LD_GLASS_SCOPE_ICON].icon_backlit_enabled=0;
    scopes[LD_GLASS_SCOPE_ICON].continuous_corners=1;
    scopes[LD_GLASS_SCOPE_ICON].icon_outer_shadow_enabled=1;
    scopes[LD_GLASS_SCOPE_ICON].outer_shadow_radius=6;
    scopes[LD_GLASS_SCOPE_ICON].outer_shadow_offset_y=-2;
    scopes[LD_GLASS_SCOPE_ICON].outer_shadow_r=51;
    scopes[LD_GLASS_SCOPE_ICON].outer_shadow_g=102;
    scopes[LD_GLASS_SCOPE_ICON].outer_shadow_b=153;
    scopes[LD_GLASS_SCOPE_ICON].outer_shadow_a=204;
    ld_prismal_publish_scoped_opts(&o,scopes);
    ld_prismal_snapshot_enter();

    unsigned slot=ld_preview_slot(17);
    struct ld_preview_lattice l={{.15f,.30f},{.3f,.4f},{.1f,.2f},3u|(2u<<8),0x25u};
    g_preview_views[slot].direction=1;
    g_preview_views[slot].id=17;g_preview_views[slot].fw=393.0;g_preview_views[slot].fh=170.0;
    g_preview_views[slot].generation=7;g_preview_views[slot].actual_build=1;
#ifdef LD_PREVIEW_REFERENCE_DP
    g_preview_views[slot].reference_icon_dp=60;
#endif
    g_preview_encoded[slot][0]=l;g_preview_encoded_ok[slot][0]=1;
    struct ld_gse_draw_kind draw={.kind=LD_GLASS_KIND_LARGE_FOLDER,.known=1};
    draw.folder.seen=1;draw.folder.model=17;
    draw.folder.observed_rect[2]=393;draw.folder.observed_rect[3]=170;
    g_ld_gse_draw_kind=&draw;
    uint8_t ubo[0x180]={0}; uint32_t flags;
    ld_write_u32(ubo,0x160u,0x12345678u);
    ld_write_vec3(ubo,0x10u,1179,510,30);
    ld_prismal_fill_ubo_baked(ubo,&baked,3.0f,1,LD_GLASS_KIND_LARGE_FOLDER,1,0);
    memcpy(&flags,ubo+0x94,4);assert(flags&32u);
    assert(!memcmp(ubo+0x140,&l,32));
    assert(flags&LD_PREVIEW_STYLE_CONTINUOUS);
    uint32_t native_cs;memcpy(&native_cs,ubo+0x160u,4);assert(native_cs==0x12345678u);
    struct ld_preview_icon_style child_style;
    memcpy(&child_style,ubo+0x164u,sizeof child_style);
    assert(ld_preview_style_radius(child_style)>0 && ld_preview_style_edge(child_style)>0);
    assert(ld_preview_style_lens(child_style)==0 && child_style.outline==0); /* ICON scope, not parent */
    assert(child_style.shadow_rgba==0xcc996633u);
    assert(ld_preview_style_shadow_radius(child_style.shadow_params)>0);
    assert(ld_preview_style_shadow_offset(child_style.shadow_params)<0);
#ifdef LD_PREVIEW_REFERENCE_DP
    assert(fabsf(ld_preview_style_radius(child_style)-27.2f)<.1f); /* child 102px / normal 180px × 48px radius */
#endif
    /* The elongated parent is a separate engine enum for both directions.
     * A correctly encoded singleton lattice must reach the same UBO path. */
    for(unsigned vertical=0;vertical<2;vertical++){
        struct ld_preview_lattice slim={{.2f,.2f},{.35f,.35f},{.2f,.6f},2u|(1u<<8),3};
        float w=169.739f,h=58.02f;
        if(vertical){w=58.02f;h=169.739f;slim.dims=1u|(2u<<8);slim.size[0]=.6f;slim.size[1]=.2f;}
        g_preview_views[slot].fw=w;g_preview_views[slot].fh=h;
        g_preview_encoded[slot][0]=slim;
        draw.kind=LD_GLASS_KIND_LARGE_FOLDER_2X1;
        draw.folder.observed_rect[2]=w;draw.folder.observed_rect[3]=h;
        memset(ubo,0,sizeof ubo);ld_write_vec3(ubo,0x10u,w*3,h*3,30);
        ld_prismal_fill_ubo_baked(ubo,&baked,3.0f,1,LD_GLASS_KIND_LARGE_FOLDER_2X1,1,0);
        memcpy(&flags,ubo+0x94,4);assert(flags&32u);
        assert(!memcmp(ubo+0x140,&slim,32));
        draw.kind=LD_GLASS_KIND_WIDGET;
        ld_prismal_fill_ubo_baked(ubo,&baked,3.0f,1,LD_GLASS_KIND_WIDGET,1,0);
        memcpy(&flags,ubo+0x94,4);assert(!(flags&32u));
    }
    g_preview_views[slot].fw=393;g_preview_views[slot].fh=170;
    g_preview_encoded[slot][0]=l;draw.kind=LD_GLASS_KIND_LARGE_FOLDER;
    draw.folder.observed_rect[2]=393;draw.folder.observed_rect[3]=170;
    memset(ubo,0,sizeof ubo);ld_write_vec3(ubo,0x10u,1179,510,30);
    /* A frozen motion packet is attached to this native filter operation,
     * not a newer page's lattice. Verify actual UBO flag/packed alpha and
     * fail-closed invalidity on the same draw. */
    struct ld_preview_motion_item mi={.id=17,.layout_generation=42,.valid=1,.fw=393,.fh=170,
        .reference_dp=60,.lattice=l};
    mi.lattice.origin[0]+=.05f;mi.lattice.dims|=32768u<<16;
    draw.folder.filter=0x1000;g_preview_motion_enabled=1;
    assert(ld_preview_clone_store(draw.folder.filter,&mi));
    ld_prismal_fill_ubo_baked(ubo,&baked,3.0f,1,LD_GLASS_KIND_LARGE_FOLDER,1,0);
    memcpy(&flags,ubo+0x94,4); assert((flags&160u)==160u);
    assert(!memcmp(ubo+0x140,&mi.lattice,32));
    assert(!memcmp(ubo+0x164,&child_style,sizeof child_style)); /* identical style, only actual pose alpha/origin changes */
    mi.valid=0;assert(ld_preview_clone_store(draw.folder.filter,&mi));
    ld_prismal_fill_ubo_baked(ubo,&baked,3.0f,1,LD_GLASS_KIND_LARGE_FOLDER,1,0);
    memcpy(&flags,ubo+0x94,4); assert(!(flags&160u));
    ld_preview_clone_erase(draw.folder.filter);
    /* Native settled scene already consumed: tracker stopped, but legacy
     * stock icon clipping may still be active for 1200ms. It must not hide
     * the following stationary child draw when verified motion is enabled. */
    g_fsp_clip_folder_id=17;g_fsp_clip_until_ms=1300;
    ld_prismal_fill_ubo_baked(ubo,&baked,3.0f,1,LD_GLASS_KIND_LARGE_FOLDER,1,0);
    memcpy(&flags,ubo+0x94,4);assert((flags&160u)==32u);
    /* Old actual static scene owns its immutable page. New global tracking
     * and a newer page cannot blank or resize its old clone's glass. */
    struct ld_preview_scene_packet prearm={.generation=11},live;
    ld_preview_scene_append_static(&prearm);
    assert(ld_preview_scene_store(0x2000,0x3000,&prearm));
    ld_preview_motion_track(17,100);
    g_preview_encoded[slot][0].mask=1;g_preview_encoded[slot][0].size[0]=.08f;
    assert(ld_preview_scene_lookup(0x2000,0x3000,&live));
    struct ld_preview_motion_item frozen;
    assert(ld_preview_scene_item(&live,17,&frozen)==LD_PREVIEW_MOTION_VALID);
    assert(frozen.lattice.mask==l.mask&&frozen.lattice.size[0]==l.size[0]);
    assert(ld_preview_clone_store(draw.folder.filter,&frozen));
    ld_prismal_fill_ubo_baked(ubo,&baked,3.0f,1,LD_GLASS_KIND_LARGE_FOLDER,1,0);
    memcpy(&flags,ubo+0x94,4);assert((flags&160u)==160u);
    assert(!memcmp(ubo+0x140,&frozen.lattice,32)&&!memcmp(ubo+0x164,&child_style,sizeof child_style));
    ld_preview_clone_erase(draw.folder.filter);ld_preview_scene_erase(0x2000);
    ld_prismal_fill_ubo_baked(ubo,&baked,3.0f,1,LD_GLASS_KIND_LARGE_FOLDER,1,0);
    memcpy(&flags,ubo+0x94,4);assert(!(flags&32u)); /* unknown active scene still fails closed */
    for(unsigned i=0;i<LD_PREVIEW_ARM_SLOTS;i++)if(g_preview_arms[i].id==17)ld_preview_motion_untrack(i);
    g_preview_motion_enabled=0;
    ld_prismal_fill_ubo_baked(ubo,&baked,3.0f,1,LD_GLASS_KIND_LARGE_FOLDER,1,0);
    memcpy(&flags,ubo+0x94,4);assert(!(flags&32u)); /* old fallback only when unavailable */
    g_fsp_clip_until_ms=0;
    /* A different geometry/model or another component must not reuse a grid. */
    draw.folder.model=18;
    ld_prismal_fill_ubo_baked(ubo,&baked,3.0f,1,LD_GLASS_KIND_LARGE_FOLDER,1,0);
    memcpy(&flags,ubo+0x94,4);assert(!(flags&32u)&&!(flags&LD_PREVIEW_STYLE_CONTINUOUS));
    draw.folder.model=17;
    ld_prismal_fill_ubo_baked(ubo,&baked,3.0f,1,LD_GLASS_KIND_WIDGET,1,0);
    memcpy(&flags,ubo+0x94,4);assert(!(flags&32u));
    g_ld_gse_draw_kind=NULL;g_preview_lattice_enabled=0;
    ld_prismal_snapshot_leave();
    g_home_options.glass_icon_corner=0;
    g_home_options.glass_enabled=0;g_home_options.glass_icons=0;g_home_options.large_folder_glass=0;
}

static void test_preview_mini_ubo(void) {
    struct ld_prismal_options o,scopes[LD_GLASS_SCOPE_COUNT];struct ld_prismal_baked_ubo baked;ld_prismal_options_defaults(&o);ld_prismal_bake_ubo(&baked,&o,3);
    for(int i=0;i<LD_GLASS_SCOPE_COUNT;i++)scopes[i]=o;
    ld_prismal_publish_scoped_opts(&o,scopes);ld_prismal_snapshot_enter();
    g_home_options.glass_enabled=1;g_home_options.glass_icons=1;g_home_options.large_folder_glass=1;g_preview_lattice_enabled=1;
    struct ld_preview_view v={.id=117,.fw=100,.fh=100,.count=7,.direction=1,.seen=127,.normal=7|8|64,.reference_icon_dp=58};
    v.rect[0]=(struct ld_preview_rect){0,0,40,40};v.rect[1]=(struct ld_preview_rect){50,0,40,40};v.rect[2]=(struct ld_preview_rect){0,50,40,40};
    for(unsigned i=0;i<4;i++)v.rect[3+i]=(struct ld_preview_rect){50+(i&1)*20,50+(i>>1)*20,17,17};
    assert(ld_preview_lattice_publish(&v));
    struct ld_preview_lattice l;struct ld_preview_mini mini;float ref;uint32_t expected[8],flags=0;
    assert(ld_preview_lattice_get_full(117,100,100,&l,&ref,&mini)&&mini.mask==9);
    assert(ld_preview_pack_compact(&l,&mini,expected));
    struct ld_gse_draw_kind draw={.kind=LD_GLASS_KIND_LARGE_FOLDER,.known=1};draw.folder.seen=1;draw.folder.model=117;draw.folder.filter=0x12800;
    draw.folder.observed_rect[2]=100;draw.folder.observed_rect[3]=100;g_ld_gse_draw_kind=&draw;
    uint8_t ubo[0x180]={0};ld_write_vec3(ubo,0x10u,300,300,30);ld_write_u32(ubo,0x160,0x1234);
    ld_prismal_fill_ubo_baked(ubo,&baked,3,1,LD_GLASS_KIND_LARGE_FOLDER,1,0);
    memcpy(&flags,ubo+0x94,4);assert((flags&288u)==288u);assert(!memcmp(ubo+0x140,expected,32));
    uint32_t cs=0;memcpy(&cs,ubo+0x160,4);assert(cs==0x1234);
    struct ld_preview_motion_item mi={.id=117,.layout_generation=20,.valid=1,.fw=100,.fh=100,.reference_dp=58,.lattice=l,.mini=mini};
    mi.mini.origin[0]+=.1f;mi.lattice.origin[0]+=.1f;mi.lattice.dims|=32768u<<16;
    assert(ld_preview_pack_compact(&mi.lattice,&mi.mini,expected));
    g_preview_motion_enabled=1;assert(ld_preview_clone_store(draw.folder.filter,&mi));
    ld_prismal_fill_ubo_baked(ubo,&baked,3,1,LD_GLASS_KIND_LARGE_FOLDER,1,0);
    memcpy(&flags,ubo+0x94,4);assert((flags&416u)==416u);assert(!memcmp(ubo+0x140,expected,32));
    mi.mini.mask=0;assert(ld_preview_clone_store(draw.folder.filter,&mi));
    ld_prismal_fill_ubo_baked(ubo,&baked,3,1,LD_GLASS_KIND_LARGE_FOLDER,1,0);
    memcpy(&flags,ubo+0x94,4);assert((flags&416u)==160u);assert(!memcmp(ubo+0x140,&mi.lattice,32));
    ld_preview_clone_erase(draw.folder.filter);ld_preview_lattice_reset(117);ld_prismal_snapshot_leave();
    g_ld_gse_draw_kind=NULL;g_preview_motion_enabled=0;g_preview_lattice_enabled=0;
    g_home_options.glass_enabled=0;g_home_options.glass_icons=0;g_home_options.large_folder_glass=0;
}

int main(void) {
    test_preview_mini_ubo();
    test_preview_grid_ubo();
    (void)ld_glass_superellipse_install;
    (void)ld_soft_glass_corner_install;
    (void)ld_soft_glass_se_install;
    (void)ld_prismal_inotify_reload_cb;
    test_icon_edge_render();
    test_icon_local_clip_render();
    test_component_edge_render();
    g_prismal_glass_active = 1;
    ld_gse_record_large_folder_dim(2, 2, 0, 183.f);
    ld_gse_record_large_folder_dim(2, 2, 1, 183.f);
    /* A 183dp folder has the same raw-number range as an icon in pixels.
     * Preserve its isolation and that of its edit/drag scale variants. */
    assert(!elide_square(183.f));
    assert(!elide_square(167.f));
    assert(!elide_square(200.f));
    assert(!elide_square(70.f)); /* unverified engine must preserve the layer */
    g_ld_savelayer_elision_verified = 1;
    assert(elide_square(70.f)); /* verified engine, unambiguous logical icon */
    assert(elide_square(125.f)); /* no match to this recorded folder */
    assert(!elide_square(300.f));
    ld_gse_record_large_folder_dim(2, 2, 0, 70.f);
    ld_gse_record_large_folder_dim(2, 2, 1, 70.f);
    assert(!elide_square(70.f * ld_prismal_get_density())); /* compact folder in pixel bounds */
    puts("PASS prismal_folder_sampling_test");
}
