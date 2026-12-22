/* redux_visuals.c - native NFSMWGraphics, MotionBlurController, 4096^2 Vulkan
 * shadow maps (CreateShadowMap 0x006c8770), HDReflections, FEShadows, and
 * XenonEffects configuration. */
#include "redux_config.h"

#include <stdio.h>

void native_006c8770(X86 *c);
void native_006c86b0(X86 *c);
void native_006c86c0(X86 *c);
void native_006bd7c0(X86 *c);
void native_006d71f0(X86 *c);
void native_006e6e40(X86 *c);
void native_00750b10(X86 *c);

/* Verified speed.exe.bak graphics globals (from LoadSettings 0x006c1c00). */
#define GFX_CAR_REFL_DETAIL    0x009017b8u /* g_CarEnvironmentMapEnable */
#define GFX_CAR_REFL_RATE      0x009017bcu /* g_CarEnvironmentMapUpdateData */
#define GFX_ROAD_REFL_DETAIL   0x009017d4u /* g_RoadReflectionEnable */
#define GFX_MOTION_BLUR_OPT    0x009017dcu /* g_MotionBlurEnable */
#define GFX_WORLD_LOD          0x009017f4u /* g_WorldLodLevel */
#define GFX_CAR_GEO_DETAIL     0x009017f8u /* g_CarLodLevel */
#define GFX_OVERBRIGHT         0x009017fcu /* g_OverBrightEnable */
#define GFX_FSAA_LEVEL         0x00901808u /* g_FSAALevel */
#define GFX_RAIN_EFFECT        0x00901810u /* g_RainEnable */
#define GFX_TEX_FILTERING      0x00901818u /* g_TextureFiltering */
#define GFX_VSYNC              0x00901824u /* g_VSyncOn */
#define GFX_VISUAL_TREATMENT   0x00901828u /* g_VisualTreatment */
#define GFX_SHADOW_DETAIL      0x00901830u /* g_ShadowDetail */
#define GFX_VT_STRUCT_PTR      0x00982af0u
#define GFX_UNDERCAR_SHADOW    0x008a0e50u
#define MB_MIN_EFFECTIVE_SPEED 0x008f9b10u

/* Verified HDReflections / FEShadows globals */
#define REFL_MIRROR_W          0x008f9008u
#define REFL_MIRROR_H          0x008f900cu
#define REFL_VEH_RES_GLOBAL    0x008f8ff4u
#define REFL_VEH_BRIGHTNESS    0x008f935cu
#define PLAYER_SETTINGS_LIST   0x0091cf90u
#define SHADOW_SLOPE_BIAS_ADDR 0x00901abcu
#define BACKBUF_W_ADDR         0x00982be4u
#define BACKBUF_H_ADDR         0x00982be8u

/* CreateShadowMap (0x006c8770) globals */
#define SHADOW_COLOR_TEX_PTR   0x00982cf0u
#define SHADOW_DEPTH_TEX_PTR   0x00982cf8u
#define SHADOW_COLOR_SURF_PTR  0x00982cecu
#define SHADOW_DEPTH_SURF_PTR  0x00982cf4u
#define SHADOW_DEPTH_MODE      0x00982c08u
#define D3DFMT_A8R8G8B8        0x15u
#define D3DFMT_D24S8           0x4bu
#define D3DFMT_DF16            0x36314644u

/* Mirror VisualTreatment / details addresses (verified against speed.exe.bak). */
#define MIRROR_COLOR_TEX_PTR 0x00982a7cu
#define MIRROR_COLOR_SURF_PTR 0x00982a80u
#define MIRROR_VIEW_PTR      0x00919730u
#define MIRROR_VIEW_ENABLED  0x00919738u
#define MIRROR_RT_DESC_PTR   0x0093db0cu
#define GAME_FLOW_STATE      0x00925e90u
#define VT_ACTIVE_BYTE       0x008f9b5cu
#define VT_PINGPONG_IDX      0x00982c60u
#define VT_TEX_ARRAY_ADDR    0x0093def8u
#define VT_SURF_ARRAY_ADDR   0x0093de60u
#define VT_BLOOM_TEX_PTR     0x00982964u
#define VT_CUR_RT_SURF_PTR   0x00982a28u
#define VT_CUR_VIEW_DESC_PTR 0x00982a20u
#define ROAD_REFL_TEX_PTR    0x00982a6cu
#define VIEW_ARRAY_MODE_BASE 0x009195e4u
#define VIEW_ENTRY_STRIDE    0x70u
#define VT_EFFECT_SHADER_PTR  0x0093deb8u
#define FE_EFFECT_SHADER_PTR  0x0093de9cu
#define MIRROR_ALPHA_MASK_PTR 0x00982b4cu
#define PARTICLE_SHADER_PTR   0x0093dec0u
#define GFX_PARTICLES         0x009017ecu
#define FN_VT_APPLY_TARGET    0x006d53d0u /* thiscall (char), ret 4 */
#define FN_DRAW_SCREEN_QUAD   0x006cff40u /* cdecl (tex, color, src_blend, dst_blend) */
#define FN_MIRROR_FLARES     0x007538d0u /* cdecl (view, 0) */
#define FN_MIRROR_DETAILS    0x00503d00u /* thiscall (view), ret 4 */
#define MIRROR_DETAILS_OBJ   0x009166c0u

static int s_last_vt_key = 0;
static int s_last_reload_key = 0;
static int s_vt_hotkey_override = -1;
static uint32_t s_last_bb_w = 0, s_last_bb_h = 0;
static int s_last_hd_refl = -1;
static uint32_t s_last_ps_ptr = 0;
static uint32_t s_mirror_vt_tex = 0, s_mirror_vt_surf = 0;
static uint32_t s_mirror_vt_w = 0, s_mirror_vt_h = 0;
static int s_in_mirror_vt = 0;

static uint32_t clamp_pow2_res(uint32_t v, uint32_t lo, uint32_t hi) {
    if (v < lo)
        return lo;
    if (v > hi)
        return hi;
    uint32_t p = lo;
    while ((p << 1) <= v && (p << 1) <= hi)
        p <<= 1;
    return p;
}

static uint32_t clamp_dim(uint32_t v, uint32_t lo, uint32_t hi) {
    if (v < lo)
        return lo;
    if (v > hi)
        return hi;
    return (v + 3u) & ~3u;
}

static uint32_t chosen_shadow_res(void) {
    const ReduxConfig *cfg = redux_config_get();
    uint32_t flags = rd32(SLOT_REDUX_FLAGS);
    uint32_t want = (flags & REDUX_FLAG_MOD_OVERRIDE) ? rd32(SLOT_SHADOW_RES)
                                                      : (uint32_t)cfg->wsf_shadows_res;
    if (want == 0u)
        want = 4096u;
    return clamp_pow2_res(want, 512u, 8192u);
}

static void update_reflection_dims(uint32_t bb_w, uint32_t bb_h, int hd_on) {
    const ReduxConfig *cfg = redux_config_get();
    if (!hd_on) {
        wr32(SLOT_REFL_ROAD_W, 320u);
        wr32(SLOT_REFL_ROAD_H, 240u);
        wr32(SLOT_REFL_VEH_RES, 256u);
        wr32(SLOT_REFL_MIRROR_W, 256u);
        wr32(SLOT_REFL_MIRROR_H, 256u);
        wr32(REFL_MIRROR_W, 256u);
        wr32(REFL_MIRROR_H, 256u);
        wr32(REFL_VEH_RES_GLOBAL, 256u);
        return;
    }
    if (bb_w < 320u || bb_h < 240u) {
        bb_w = 1280u;
        bb_h = 720u;
    }

    uint32_t road_w = clamp_dim((uint32_t)((float)bb_w * 0.5f * cfg->refl_road_scale), 320u, 2048u);
    uint32_t road_h = clamp_dim((uint32_t)((float)bb_h * 0.5f * cfg->refl_road_scale), 240u, 2048u);
    uint32_t veh = clamp_pow2_res((uint32_t)((float)bb_h * 0.5f * cfg->refl_vehicle_scale), 256u,
                                  1024u);
    uint32_t mir_w =
        clamp_dim((uint32_t)((float)bb_h * 0.5f * cfg->refl_mirror_scale), 256u, 1536u);
    uint32_t mir_h =
        clamp_dim((uint32_t)((float)bb_h * (1.0f / 6.0f) * cfg->refl_mirror_scale), 128u, 512u);

    wr32(SLOT_REFL_ROAD_W, road_w);
    wr32(SLOT_REFL_ROAD_H, road_h);
    wr32(SLOT_REFL_VEH_RES, veh);
    wr32(SLOT_REFL_MIRROR_W, mir_w);
    wr32(SLOT_REFL_MIRROR_H, mir_h);
    wr32(REFL_MIRROR_W, mir_w);
    wr32(REFL_MIRROR_H, mir_h);
    wr32(REFL_VEH_RES_GLOBAL, veh);
}

static uint32_t dev_create_texture(X86 *c, uint32_t dev, uint32_t w, uint32_t h, uint32_t levels,
                                   uint32_t usage, uint32_t fmt, uint32_t pool, uint32_t out_ptr) {
    uint32_t vt = rd32(dev);
    if (!vt || vt >= GUEST_SIZE)
        return 0x80004005u;
    uint32_t fn = rd32(vt + 0x5cu);
    if (!fn)
        return 0x80004005u;

    ReduxCpuState saved;
    redux_save_cpu(c, &saved);

    /* IDirect3DDevice9::CreateTexture(this, w, h, levels, usage, fmt, pool, ppTex, pShared) */
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], 0u);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], out_ptr);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], pool);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], fmt);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], usage);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], levels);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], h);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], w);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], dev);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);

    recomp_call(c, fn);
    uint32_t hr = c->r[R_EAX];
    redux_restore_cpu(c, &saved);
    return hr;
}

static uint32_t tex_get_surface_level0(X86 *c, uint32_t tex, uint32_t out_ptr) {
    if (!tex || tex >= GUEST_SIZE)
        return 0x80004005u;
    uint32_t vt = rd32(tex);
    if (!vt || vt >= GUEST_SIZE)
        return 0x80004005u;
    uint32_t fn = rd32(vt + 0x48u);
    if (!fn)
        return 0x80004005u;

    ReduxCpuState saved;
    redux_save_cpu(c, &saved);

    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], out_ptr);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], 0u);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], tex);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);

    recomp_call(c, fn);
    uint32_t hr = c->r[R_EAX];
    redux_restore_cpu(c, &saved);
    return hr;
}

static void com_release(X86 *c, uint32_t obj) {
    if (!obj || obj >= GUEST_SIZE)
        return;
    uint32_t vt = rd32(obj);
    if (!vt || vt >= GUEST_SIZE)
        return;
    uint32_t fn = rd32(vt + 0x08u);
    if (!fn)
        return;
    ReduxCpuState saved;
    redux_save_cpu(c, &saved);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], obj);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);
    recomp_call(c, fn);
    redux_restore_cpu(c, &saved);
}

static void dev_stretch_rect(X86 *c, uint32_t dev, uint32_t src_surf, uint32_t dst_surf) {
    if (!dev || dev >= GUEST_SIZE || !src_surf || !dst_surf)
        return;
    uint32_t vt = rd32(dev);
    if (!vt || vt >= GUEST_SIZE)
        return;
    uint32_t fn = rd32(vt + 0x88u);
    if (!fn)
        return;
    ReduxCpuState saved;
    redux_save_cpu(c, &saved);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], 0u);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], 0u);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], dst_surf);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], 0u);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], src_surf);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], dev);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);
    recomp_call(c, fn);
    redux_restore_cpu(c, &saved);
}

static void dev_set_render_target(X86 *c, uint32_t dev, uint32_t idx, uint32_t surf) {
    if (!dev || dev >= GUEST_SIZE)
        return;
    uint32_t vt = rd32(dev);
    if (!vt || vt >= GUEST_SIZE)
        return;
    uint32_t fn = rd32(vt + 0x94u);
    if (!fn)
        return;
    ReduxCpuState saved;
    redux_save_cpu(c, &saved);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], surf);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], idx);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], dev);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);
    recomp_call(c, fn);
    redux_restore_cpu(c, &saved);
}

static uint32_t dev_get_render_target(X86 *c, uint32_t dev, uint32_t idx, uint32_t out_ptr) {
    if (!dev || dev >= GUEST_SIZE || !out_ptr)
        return 0x80004005u;
    uint32_t vt = rd32(dev);
    if (!vt || vt >= GUEST_SIZE)
        return 0x80004005u;
    uint32_t fn = rd32(vt + 0x98u);
    if (!fn)
        return 0x80004005u;
    ReduxCpuState saved;
    redux_save_cpu(c, &saved);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], out_ptr);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], idx);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], dev);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);
    recomp_call(c, fn);
    uint32_t hr = c->r[R_EAX];
    redux_restore_cpu(c, &saved);
    return hr;
}

static void dev_set_depth_stencil(X86 *c, uint32_t dev, uint32_t surf) {
    if (!dev || dev >= GUEST_SIZE)
        return;
    uint32_t vt = rd32(dev);
    if (!vt || vt >= GUEST_SIZE)
        return;
    uint32_t fn = rd32(vt + 0x9cu);
    if (!fn)
        return;
    ReduxCpuState saved;
    redux_save_cpu(c, &saved);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], surf);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], dev);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);
    recomp_call(c, fn);
    redux_restore_cpu(c, &saved);
}

static uint32_t dev_get_depth_stencil(X86 *c, uint32_t dev, uint32_t out_ptr) {
    if (!dev || dev >= GUEST_SIZE || !out_ptr)
        return 0x80004005u;
    uint32_t vt = rd32(dev);
    if (!vt || vt >= GUEST_SIZE)
        return 0x80004005u;
    uint32_t fn = rd32(vt + 0xa0u);
    if (!fn)
        return 0x80004005u;
    ReduxCpuState saved;
    redux_save_cpu(c, &saved);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], out_ptr);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], dev);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);
    recomp_call(c, fn);
    uint32_t hr = c->r[R_EAX];
    redux_restore_cpu(c, &saved);
    return hr;
}

static void release_mirror_vt_target(X86 *c) {
    if (s_mirror_vt_surf) {
        com_release(c, s_mirror_vt_surf);
        s_mirror_vt_surf = 0u;
    }
    if (s_mirror_vt_tex) {
        com_release(c, s_mirror_vt_tex);
        s_mirror_vt_tex = 0u;
    }
    s_mirror_vt_w = 0u;
    s_mirror_vt_h = 0u;
}

static int ensure_mirror_vt_target(X86 *c, uint32_t dev, uint32_t w, uint32_t h) {
    if (s_mirror_vt_tex && s_mirror_vt_surf && s_mirror_vt_w == w && s_mirror_vt_h == h)
        return 1;
    release_mirror_vt_target(c);
    wr32(SLOT_VEC_SCRATCH, 0u);
    if ((int32_t)dev_create_texture(c, dev, w, h, 1u, 1u, D3DFMT_A8R8G8B8, 0u, SLOT_VEC_SCRATCH) <
        0)
        return 0;
    uint32_t tex = rd32(SLOT_VEC_SCRATCH);
    if (!tex)
        return 0;
    wr32(SLOT_VEC_SCRATCH, 0u);
    if ((int32_t)tex_get_surface_level0(c, tex, SLOT_VEC_SCRATCH) < 0) {
        com_release(c, tex);
        return 0;
    }
    uint32_t surf = rd32(SLOT_VEC_SCRATCH);
    if (!surf) {
        com_release(c, tex);
        return 0;
    }
    s_mirror_vt_tex = tex;
    s_mirror_vt_surf = surf;
    s_mirror_vt_w = w;
    s_mirror_vt_h = h;
    return 1;
}

static void update_shadow_bias(uint32_t res) {
    /* WidescreenFix ShadowsRes depth-bias scaling: above 3072, scale linearly
     * relative to 3072 so 4096^2 D24S8 shadows avoid self-shadowing acne. */
    float scale = (res > 3072u) ? ((float)res / 3072.0f) : 1.0f;
    float bias = 4.0f * scale;
    redux_wr_f32(SLOT_SHADOW_DEPTH_BIAS, bias);
    redux_wr_f32(SHADOW_SLOPE_BIAS_ADDR, bias);
}

/* GetShadowMapWidth (0x006c86b0) and GetShadowMapHeight (0x006c86c0):
 * must match the size allocated in native_006c8770 (vanilla hardcoded 1024). */
void native_006c86b0(X86 *c) {
    uint32_t ret = rd32(c->r[R_ESP]);
    c->r[R_EAX] = chosen_shadow_res();
    c->eip = ret;
    c->r[R_ESP] += 4u;
}

void native_006c86c0(X86 *c) {
    uint32_t ret = rd32(c->r[R_ESP]);
    c->r[R_EAX] = chosen_shadow_res();
    c->eip = ret;
    c->r[R_ESP] += 4u;
}

static void ensure_redux_default_gfx(void) {
    const ReduxConfig *cfg = redux_config_get();
    uint32_t res = chosen_shadow_res();
    if (res >= 1024u && rd32(GFX_SHADOW_DETAIL) == 0u)
        wr32(GFX_SHADOW_DETAIL, 2u);
    if (cfg->refl_hd && rd32(GFX_ROAD_REFL_DETAIL) == 0u)
        wr32(GFX_ROAD_REFL_DETAIL, 3u);
    if (cfg->refl_hd && rd32(GFX_CAR_REFL_DETAIL) == 0u)
        wr32(GFX_CAR_REFL_DETAIL, 3u);
    if (cfg->refl_hd && rd32(GFX_CAR_REFL_RATE) == 0u)
        wr32(GFX_CAR_REFL_RATE, 3u);
    if (rd32(GFX_WORLD_LOD) == 0u)
        wr32(GFX_WORLD_LOD, 3u);
    if (rd32(GFX_CAR_GEO_DETAIL) == 0u)
        wr32(GFX_CAR_GEO_DETAIL, 1u);
    if (!cfg->gfx_override_settings && rd32(GFX_TEX_FILTERING) < 2u)
        wr32(GFX_TEX_FILTERING, 2u);
    if (rd32(GFX_OVERBRIGHT) == 0u)
        wr32(GFX_OVERBRIGHT, 1u);
    if (s_vt_hotkey_override < 0 && rd32(GFX_VISUAL_TREATMENT) == 0u &&
        !(rd32(SLOT_REDUX_FLAGS) & REDUX_FLAG_MOD_OVERRIDE))
        wr32(GFX_VISUAL_TREATMENT, 1u);
}

static void redux_visuals_prepare_render_targets(void) {
    const ReduxConfig *cfg = redux_config_get();
    uint32_t res = chosen_shadow_res();
    ensure_redux_default_gfx();
    update_shadow_bias(res);
    int hd_on = redux_flag_enabled(REDUX_FLAG_HD_REFLECTIONS, cfg->refl_hd);
    s_last_hd_refl = hd_on;
    s_last_bb_w = rd32(BACKBUF_W_ADDR);
    s_last_bb_h = rd32(BACKBUF_H_ADDR);
    update_reflection_dims(s_last_bb_w, s_last_bb_h, hd_on);
}

/* CreateRenderTargets (0x006bd7c0): ensure HD reflection and shadow dimensions
 * are configured before CreateMirrorTarget (0x006bcfa0) and viewport table
 * setup (0x006bd0d0) execute. */
void native_006bd7c0(X86 *c) {
    release_mirror_vt_target(c);
    redux_visuals_prepare_render_targets();
    fn_006bd7c0(c);
}

/* Re-apply the rounded mirror alpha mask (0x00982b4c) onto mir_surf with
 * COLORWRITEMODE=8 (alpha write only), replicating 006dea11..006deaf4 after
 * VisualTreatment's ping-pong StretchRect overwrites mir_surf.a. */
static void reapply_mirror_alpha_mask(X86 *c, uint32_t dev) {
    uint32_t fe_shader = rd32(FE_EFFECT_SHADER_PTR);
    uint32_t mask_obj = rd32(MIRROR_ALPHA_MASK_PTR);
    if (!fe_shader || fe_shader >= GUEST_SIZE || !mask_obj || mask_obj >= GUEST_SIZE || !dev ||
        dev >= GUEST_SIZE)
        return;
    uint32_t mask_ti = rd32(mask_obj);
    if (!mask_ti || mask_ti >= GUEST_SIZE)
        return;
    uint32_t mask_tex = rd32(mask_ti + 0x18u);
    if (!mask_tex)
        return;

    uint32_t fe_vt = rd32(fe_shader);
    uint32_t fe_tbl = rd32(fe_shader + 0x44u);
    uint32_t fe_fx = rd32(fe_shader + 0x48u);
    uint32_t fe_decl = rd32(fe_shader + 0x4cu);
    uint32_t dev_vt = rd32(dev);
    if (!fe_vt || fe_vt >= GUEST_SIZE || !fe_tbl || fe_tbl >= GUEST_SIZE || !fe_fx ||
        fe_fx >= GUEST_SIZE || !dev_vt || dev_vt >= GUEST_SIZE)
        return;
    uint32_t cw_handle = rd32(fe_tbl + 0x484u);
    uint32_t fx_vt = rd32(fe_fx);
    if (!cw_handle || !fx_vt || fx_vt >= GUEST_SIZE)
        return;

    uint32_t fn_sh_begin = rd32(fe_vt + 0x04u);
    uint32_t fn_sh_end = rd32(fe_vt + 0x08u);
    uint32_t fn_set_decl = rd32(dev_vt + 0x15cu);
    uint32_t fn_fx_begin = rd32(fx_vt + 0xfcu);
    uint32_t fn_fx_end = rd32(fx_vt + 0x10cu);
    uint32_t fn_fx_set_int = rd32(fx_vt + 0x68u);
    if (!fn_sh_begin || !fn_sh_end || !fn_set_decl || !fn_fx_begin || !fn_fx_end || !fn_fx_set_int)
        return;

    uint32_t prev_shader = rd32(REDUX_CURRENT_SHADER_PTR);
    ReduxCpuState saved;
    redux_save_cpu(c, &saved);

    uint32_t passes_ptr = (c->r[R_ESP] - 4u) & ~3u;
    c->r[R_ESP] = passes_ptr;
    wr32(passes_ptr, 0u);

    wr32(REDUX_CURRENT_SHADER_PTR, fe_shader);

    c->r[R_ECX] = fe_shader;
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);
    recomp_call(c, fn_sh_begin);

    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], fe_decl);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], dev);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);
    recomp_call(c, fn_set_decl);

    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], 0u);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], passes_ptr);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], fe_fx);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);
    recomp_call(c, fn_fx_begin);

    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], 8u);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], cw_handle);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], fe_fx);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);
    recomp_call(c, fn_fx_set_int);

    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], 1u);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], 2u);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], 0xffffffffu);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], mask_tex);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);
    recomp_call(c, FN_DRAW_SCREEN_QUAD);
    c->r[R_ESP] += 16u;

    c->r[R_ECX] = fe_shader;
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);
    recomp_call(c, fn_sh_end);

    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], fe_fx);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);
    recomp_call(c, fn_fx_end);

    wr32(REDUX_CURRENT_SHADER_PTR, prev_shader);

    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], 0xfu);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], cw_handle);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], fe_fx);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);
    recomp_call(c, fn_fx_set_int);

    redux_restore_cpu(c, &saved);
}

/* HDReflections companion hook (0x10002eb0): clear REFLECTEDTEX (0x00982a6c)
 * when rendering non-main views so RestoreShaders doesn't sample the main
 * camera's road reflection target inside the mirror or vehicle envmap. */
void native_006d71f0(X86 *c) {
    uint32_t vdesc = rd32(VT_CUR_VIEW_DESC_PTR);
    if (vdesc && vdesc + 8u < GUEST_SIZE) {
        uint32_t vid = rd32(vdesc + 4u);
        if (vid < 32u) {
            uint32_t vmode = rd32(VIEW_ARRAY_MODE_BASE + vid * VIEW_ENTRY_STRIDE);
            if (vmode != 1u) {
                uint32_t saved_tex = rd32(ROAD_REFL_TEX_PTR);
                wr32(ROAD_REFL_TEX_PTR, 0u);
                fn_006d71f0(c);
                wr32(ROAD_REFL_TEX_PTR, saved_tex);
                return;
            }
        }
    }
    fn_006d71f0(c);
}

static void reapply_mirror_alpha_mask_bound(X86 *c, uint32_t dev, uint32_t mir_surf) {
    if (!dev || dev >= GUEST_SIZE || !mir_surf)
        return;
    wr32(SLOT_VEC_SCRATCH, 0u);
    wr32(SLOT_VEC_SCRATCH + 4u, 0u);
    int32_t hr_rt = (int32_t)dev_get_render_target(c, dev, 0u, SLOT_VEC_SCRATCH);
    uint32_t prev_rt = (hr_rt >= 0) ? rd32(SLOT_VEC_SCRATCH) : 0u;
    int32_t hr_ds = (int32_t)dev_get_depth_stencil(c, dev, SLOT_VEC_SCRATCH + 4u);
    uint32_t prev_ds = (hr_ds >= 0) ? rd32(SLOT_VEC_SCRATCH + 4u) : 0u;

    dev_set_render_target(c, dev, 0u, mir_surf);
    dev_set_depth_stencil(c, dev, 0u);
    reapply_mirror_alpha_mask(c, dev);
    if (prev_rt) {
        dev_set_render_target(c, dev, 0u, prev_rt);
        com_release(c, prev_rt);
    }
    if (prev_ds) {
        dev_set_depth_stencil(c, dev, prev_ds);
        com_release(c, prev_ds);
    }
}

/* HDReflections RestoreVisualTreatment on the rearview mirror RT before
 * 0x006e6e40 composites the mirror quad onto the backbuffer. Uses a scratch
 * RT to ping-pong so Vulkan never samples and writes the same image. */
void native_006e6e40(X86 *c) {
    const ReduxConfig *cfg = redux_config_get();
    uint32_t param_1 = rd32(c->r[R_ESP] + 4u);
    if (!s_in_mirror_vt && param_1 == 0u && rd8(MIRROR_VIEW_ENABLED) != 0u &&
        rd32(GAME_FLOW_STATE) == 6u) {
        uint32_t mir_surf = rd32(MIRROR_COLOR_SURF_PTR);
        uint32_t dev = rd32(REDUX_D3D_DEVICE_PTR);
        if (cfg->refl_restore_vt && rd32(GFX_VISUAL_TREATMENT) != 0u &&
            rd8(VT_ACTIVE_BYTE) != 0u) {
            uint32_t vt = rd32(GFX_VT_STRUCT_PTR);
            uint32_t vt_fx = rd32(VT_EFFECT_SHADER_PTR);
            uint32_t mir_tex = rd32(MIRROR_COLOR_TEX_PTR);
            uint32_t mw = rd32(REFL_MIRROR_W);
            uint32_t mh = rd32(REFL_MIRROR_H);
            if (vt && vt_fx && mir_tex && mir_surf && dev && mw && mh &&
                ensure_mirror_vt_target(c, dev, mw, mh)) {
                s_in_mirror_vt = 1;
                uint32_t saved_idx = rd32(VT_PINGPONG_IDX);
                uint32_t saved_tex0 = rd32(VT_TEX_ARRAY_ADDR);
                uint32_t saved_tex1 = rd32(VT_TEX_ARRAY_ADDR + 4u);
                uint32_t saved_surf0 = rd32(VT_SURF_ARRAY_ADDR);
                uint32_t saved_surf1 = rd32(VT_SURF_ARRAY_ADDR + 4u);
                uint32_t saved_bloom = rd32(VT_BLOOM_TEX_PTR);
                uint32_t saved_cur_rt = rd32(VT_CUR_RT_SURF_PTR);
                uint32_t saved_cur_view = rd32(VT_CUR_VIEW_DESC_PTR);

                wr32(VT_PINGPONG_IDX, 0u);
                wr32(VT_TEX_ARRAY_ADDR, mir_tex);
                wr32(VT_TEX_ARRAY_ADDR + 4u, s_mirror_vt_tex);
                wr32(VT_SURF_ARRAY_ADDR, mir_surf);
                wr32(VT_SURF_ARRAY_ADDR + 4u, s_mirror_vt_surf);
                wr32(VT_BLOOM_TEX_PTR, mir_tex);
                wr32(VT_CUR_RT_SURF_PTR, mir_surf);
                wr32(VT_CUR_VIEW_DESC_PTR, MIRROR_RT_DESC_PTR);

                ReduxCpuState saved;
                redux_save_cpu(c, &saved);
                c->r[R_ECX] = vt;
                c->r[R_ESP] -= 4u;
                wr32(c->r[R_ESP], 0u);
                c->r[R_ESP] -= 4u;
                wr32(c->r[R_ESP], REDUX_RET_SITE);
                recomp_call(c, FN_VT_APPLY_TARGET);
                redux_restore_cpu(c, &saved);

                if (rd32(VT_PINGPONG_IDX) == 1u)
                    dev_stretch_rect(c, dev, s_mirror_vt_surf, mir_surf);

                reapply_mirror_alpha_mask_bound(c, dev, mir_surf);

                wr32(VT_PINGPONG_IDX, saved_idx);
                wr32(VT_TEX_ARRAY_ADDR, saved_tex0);
                wr32(VT_TEX_ARRAY_ADDR + 4u, saved_tex1);
                wr32(VT_SURF_ARRAY_ADDR, saved_surf0);
                wr32(VT_SURF_ARRAY_ADDR + 4u, saved_surf1);
                wr32(VT_BLOOM_TEX_PTR, saved_bloom);
                wr32(VT_CUR_RT_SURF_PTR, saved_cur_rt);
                wr32(VT_CUR_VIEW_DESC_PTR, saved_cur_view);
                s_in_mirror_vt = 0;
            }
        } else if (mir_surf && dev) {
            s_in_mirror_vt = 1;
            reapply_mirror_alpha_mask_bound(c, dev, mir_surf);
            s_in_mirror_vt = 0;
        }
    }
    fn_006e6e40(c);
}

/* HDReflections RestoreDetails for the rearview mirror view (0x00919730):
 * draws car shadows/flares before 0x00750b10 and extra lights/details after. */
void native_00750b10(X86 *c) {
    const ReduxConfig *cfg = redux_config_get();
    uint32_t view = rd32(c->r[R_ESP] + 4u);
    if (view == MIRROR_VIEW_PTR && cfg->refl_restore_details) {
        ReduxCpuState saved;
        redux_save_cpu(c, &saved);
        c->r[R_ESP] -= 4u;
        wr32(c->r[R_ESP], 0u);
        c->r[R_ESP] -= 4u;
        wr32(c->r[R_ESP], MIRROR_VIEW_PTR);
        c->r[R_ESP] -= 4u;
        wr32(c->r[R_ESP], REDUX_RET_SITE);
        recomp_call(c, FN_MIRROR_FLARES);
        redux_restore_cpu(c, &saved);

        fn_00750b10(c);

        /* 0x00503d00 expects the particle shader (0x0093dec0) active, matching 006df47a..006df4d9. */
        uint32_t shader = rd32(PARTICLE_SHADER_PTR);
        uint32_t dev = rd32(REDUX_D3D_DEVICE_PTR);
        if (cfg->refl_restore_details >= 2 && rd32(GFX_PARTICLES) != 0u && shader &&
            shader < GUEST_SIZE && dev && dev < GUEST_SIZE) {
            uint32_t sh_vt = rd32(shader);
            uint32_t fx = rd32(shader + 0x48u);
            uint32_t decl = rd32(shader + 0x4cu);
            uint32_t dev_vt = rd32(dev);
            if (sh_vt && sh_vt < GUEST_SIZE && fx && fx < GUEST_SIZE && dev_vt &&
                dev_vt < GUEST_SIZE) {
                uint32_t fx_vt = rd32(fx);
                uint32_t fn_sh_begin = rd32(sh_vt + 0x04u);
                uint32_t fn_sh_end = rd32(sh_vt + 0x08u);
                uint32_t fn_set_decl = rd32(dev_vt + 0x15cu);
                uint32_t fn_fx_begin = (fx_vt && fx_vt < GUEST_SIZE) ? rd32(fx_vt + 0xfcu) : 0u;
                uint32_t fn_fx_end = (fx_vt && fx_vt < GUEST_SIZE) ? rd32(fx_vt + 0x10cu) : 0u;
                if (fn_sh_begin && fn_sh_end && fn_set_decl && fn_fx_begin && fn_fx_end) {
                    uint32_t prev_shader = rd32(REDUX_CURRENT_SHADER_PTR);
                    wr32(REDUX_CURRENT_SHADER_PTR, shader);

                    redux_save_cpu(c, &saved);
                    uint32_t passes_ptr = (c->r[R_ESP] - 4u) & ~3u;
                    c->r[R_ESP] = passes_ptr;
                    wr32(passes_ptr, 0u);

                    c->r[R_ECX] = shader;
                    c->r[R_ESP] -= 4u;
                    wr32(c->r[R_ESP], REDUX_RET_SITE);
                    recomp_call(c, fn_sh_begin);

                    c->r[R_ESP] -= 4u;
                    wr32(c->r[R_ESP], decl);
                    c->r[R_ESP] -= 4u;
                    wr32(c->r[R_ESP], dev);
                    c->r[R_ESP] -= 4u;
                    wr32(c->r[R_ESP], REDUX_RET_SITE);
                    recomp_call(c, fn_set_decl);

                    c->r[R_ESP] -= 4u;
                    wr32(c->r[R_ESP], 0u);
                    c->r[R_ESP] -= 4u;
                    wr32(c->r[R_ESP], passes_ptr);
                    c->r[R_ESP] -= 4u;
                    wr32(c->r[R_ESP], fx);
                    c->r[R_ESP] -= 4u;
                    wr32(c->r[R_ESP], REDUX_RET_SITE);
                    recomp_call(c, fn_fx_begin);

                    c->r[R_ECX] = MIRROR_DETAILS_OBJ;
                    c->r[R_ESP] -= 4u;
                    wr32(c->r[R_ESP], MIRROR_VIEW_PTR);
                    c->r[R_ESP] -= 4u;
                    wr32(c->r[R_ESP], REDUX_RET_SITE);
                    recomp_call(c, FN_MIRROR_DETAILS);

                    c->r[R_ECX] = shader;
                    c->r[R_ESP] -= 4u;
                    wr32(c->r[R_ESP], REDUX_RET_SITE);
                    recomp_call(c, fn_sh_end);

                    c->r[R_ESP] -= 4u;
                    wr32(c->r[R_ESP], fx);
                    c->r[R_ESP] -= 4u;
                    wr32(c->r[R_ESP], REDUX_RET_SITE);
                    recomp_call(c, fn_fx_end);

                    redux_restore_cpu(c, &saved);
                    wr32(REDUX_CURRENT_SHADER_PTR, prev_shader);
                }
            }
        }
        return;
    }
    fn_00750b10(c);
}

/* Native CreateShadowMap (0x006c8770, cdecl 0 args) supporting 512..8192 (default 4096^2). */
void native_006c8770(X86 *c) {
    uint32_t ret = rd32(c->r[R_ESP]);
    uint32_t dev = rd32(REDUX_D3D_DEVICE_PTR);
    if (!dev || dev >= GUEST_SIZE) {
        fn_006c8770(c);
        return;
    }

    uint32_t res = chosen_shadow_res();
    uint32_t hr = dev_create_texture(c, dev, res, res, 1u, 1u, D3DFMT_A8R8G8B8, 0u,
                                     SHADOW_COLOR_TEX_PTR);
    if ((int32_t)hr < 0) {
        fprintf(stderr, "[redux] CreateShadowMap: color RT %ux%u failed (0x%08x), falling back\n",
                res, res, hr);
        fn_006c8770(c);
        return;
    }

    uint32_t mode = rd32(SHADOW_DEPTH_MODE);
    uint32_t dfmt = D3DFMT_D24S8;
    if (mode == 1u) {
        dfmt = D3DFMT_D24S8;
        hr = dev_create_texture(c, dev, res, res, 1u, 2u, dfmt, 0u, SHADOW_DEPTH_TEX_PTR);
        if ((int32_t)hr < 0) {
            c->r[R_EAX] = 0x80004005u;
            c->eip = ret;
            c->r[R_ESP] += 4u;
            return;
        }
    } else if (mode == 2u) {
        dfmt = D3DFMT_DF16;
        hr = dev_create_texture(c, dev, res, res, 1u, 2u, dfmt, 0u, SHADOW_DEPTH_TEX_PTR);
        if ((int32_t)hr < 0) {
            c->r[R_EAX] = 0x80004005u;
            c->eip = ret;
            c->r[R_ESP] += 4u;
            return;
        }
    }

    uint32_t col_tex = rd32(SHADOW_COLOR_TEX_PTR);
    uint32_t dep_tex = rd32(SHADOW_DEPTH_TEX_PTR);
    if (!col_tex || !dep_tex ||
        (int32_t)tex_get_surface_level0(c, col_tex, SHADOW_COLOR_SURF_PTR) < 0 ||
        (int32_t)tex_get_surface_level0(c, dep_tex, SHADOW_DEPTH_SURF_PTR) < 0 ||
        rd32(SHADOW_DEPTH_SURF_PTR) == 0u) {
        c->r[R_EAX] = 0x80004005u;
        c->eip = ret;
        c->r[R_ESP] += 4u;
        return;
    }

    static uint32_t s_logged_res = 0;
    if (s_logged_res != res) {
        s_logged_res = res;
        fprintf(stderr, "[redux] CreateShadowMap: %ux%u (depth mode=%u fmt=0x%x)\n", res, res, mode,
                dfmt);
    }

    c->r[R_EAX] = 0u;
    c->eip = ret;
    c->r[R_ESP] += 4u;
}

void redux_visuals_apply_startup(void) {
    const ReduxConfig *cfg = redux_config_get();

    redux_wr_f32(SLOT_MOTION_BLUR_AMT, cfg->wsf_disable_motion_blur ? 0.0f : cfg->mb_amount);
    redux_wr_f32(MB_MIN_EFFECTIVE_SPEED, cfg->mb_min_speed);
    redux_wr_f32(SLOT_RAIN_SCALE, cfg->wsf_rain_droplets_scale);
    redux_wr_f32(SLOT_NOS_TRAIL_LEN, cfg->wsf_nos_trail_len);
    redux_wr_f32(SLOT_NOS_TRAIL_POS, cfg->wsf_nos_trail_pos);

    if (cfg->gfx_override_other)
        redux_wr_f32(GFX_UNDERCAR_SHADOW, cfg->gfx_undercar_shadow_darkness);
    if (cfg->gfx_override_settings) {
        wr32(GFX_TEX_FILTERING, (uint32_t)cfg->gfx_tex_filtering);
        wr32(GFX_VSYNC, (uint32_t)cfg->gfx_vsync);
        wr32(GFX_WORLD_LOD, (uint32_t)cfg->gfx_world_lod);
        wr32(GFX_ROAD_REFL_DETAIL, (uint32_t)cfg->gfx_road_refl_detail);
        wr32(GFX_SHADOW_DETAIL, (uint32_t)cfg->gfx_shadow_detail);
        wr32(GFX_CAR_GEO_DETAIL, (uint32_t)cfg->gfx_car_geo_detail);
        wr32(GFX_CAR_REFL_DETAIL, (uint32_t)cfg->gfx_car_refl_detail);
        wr32(GFX_CAR_REFL_RATE, (uint32_t)cfg->gfx_car_refl_update_rate);
        wr32(GFX_RAIN_EFFECT, (uint32_t)cfg->gfx_rain_effect);
        wr32(GFX_OVERBRIGHT, (uint32_t)cfg->gfx_overbright);
        wr32(GFX_VISUAL_TREATMENT, (uint32_t)cfg->gfx_visual_treatment);
    }
    /* Ensure dynamic shadow map creation (0x006bd7c0 checks g_ShadowDetail > 0)
     * and full Redux world LOD / anisotropic filtering are active on defaults. */
    ensure_redux_default_gfx();
    update_shadow_bias(chosen_shadow_res());

    redux_wr_f32(REFL_VEH_BRIGHTNESS, cfg->refl_vehicle_brightness);
    int fe_on = redux_flag_enabled(REDUX_FLAG_FE_SHADOWS,
                                   cfg->fe_render_world_shadows || cfg->fe_render_car_shadows);

    int hd_on = redux_flag_enabled(REDUX_FLAG_HD_REFLECTIONS, cfg->refl_hd);
    s_last_hd_refl = hd_on;
    s_last_bb_w = rd32(BACKBUF_W_ADDR);
    s_last_bb_h = rd32(BACKBUF_H_ADDR);
    update_reflection_dims(s_last_bb_w, s_last_bb_h, hd_on);

    fprintf(stderr,
            "[redux] Visuals applied: ShadowRes=%u Bloom=2x MB=%.2f HDRefl=%d "
            "(road=%ux%u veh=%u mirror=%ux%u) FEShadows=%d UnderCar=%.1f\n",
            chosen_shadow_res(), redux_rd_f32(SLOT_MOTION_BLUR_AMT), hd_on, rd32(SLOT_REFL_ROAD_W),
            rd32(SLOT_REFL_ROAD_H), rd32(SLOT_REFL_VEH_RES), rd32(REFL_MIRROR_W),
            rd32(REFL_MIRROR_H), fe_on, redux_rd_f32(GFX_UNDERCAR_SHADOW));
    fprintf(stderr,
            "[redux] XenonEffects config: Contrails=%d NIS=%d UseD3DTex=%d Speed=%.1f "
            "FPS=%.0f/%.0f Intensity=%.2f..%.2f Sparks=%.2f MaxParticles=%d ListSize=%d\n",
            cfg->xenon_contrails, cfg->xenon_nis_contrails, cfg->xenon_use_d3d_tex,
            cfg->xenon_contrail_speed, cfg->xenon_contrail_target_fps, cfg->xenon_spark_target_fps,
            cfg->xenon_contrail_min_intensity, cfg->xenon_contrail_max_intensity,
            cfg->xenon_spark_intensity, cfg->xenon_max_particles, cfg->xenon_effect_list_size);
}

void redux_visuals_frame_tick(X86 *c) {
    (void)c;
    const ReduxConfig *cfg = redux_config_get();

    /* ReloadConfig hotkey from NFSMWGraphicsSettings.ini */
    if (cfg->gfx_vk_reload > 0 && cfg->gfx_vk_reload < 256) {
        int down = recomp_host_key_down((uint32_t)cfg->gfx_vk_reload);
        if (down && !s_last_reload_key) {
            redux_config_reload();
            redux_visuals_apply_startup();
            redux_extra_options_apply_startup();
        }
        s_last_reload_key = down;
    }

    /* ToggleVisualTreatment hotkey (default 'V' = VK 86) */
    if (cfg->gfx_vk_toggle_vt > 0 && cfg->gfx_vk_toggle_vt < 256) {
        int down = recomp_host_key_down((uint32_t)cfg->gfx_vk_toggle_vt);
        if (down && !s_last_vt_key) {
            int cur = s_vt_hotkey_override >= 0 ? s_vt_hotkey_override
                                                : (rd8(GFX_VISUAL_TREATMENT) != 0);
            s_vt_hotkey_override = cur ? 0 : 1;
            wr8(GFX_VISUAL_TREATMENT, (uint8_t)s_vt_hotkey_override);
            fprintf(stderr, "[redux] VisualTreatment toggled %s\n",
                    s_vt_hotkey_override ? "ON" : "OFF");
        }
        s_last_vt_key = down;
    }

    /* Sync VisualTreatment enable byte with F10 overlay + hotkey override. */
    if (s_vt_hotkey_override >= 0) {
        wr8(GFX_VISUAL_TREATMENT, (uint8_t)s_vt_hotkey_override);
    } else if (rd32(SLOT_REDUX_FLAGS) & REDUX_FLAG_MOD_OVERRIDE) {
        int on = (rd32(SLOT_REDUX_FLAGS) & REDUX_FLAG_VISUAL_TREATMENT) != 0u;
        wr8(GFX_VISUAL_TREATMENT, on ? 1u : 0u);
    }

    /* Override live VisualTreatment tint/bloom/saturation struct if active. */
    if (cfg->gfx_override_vt) {
        uint32_t vt = rd32(GFX_VT_STRUCT_PTR);
        if (vt > 0x10000u && vt + 0xe0u < GUEST_SIZE) {
            redux_wr_f32(vt + 0xc0u, cfg->gfx_vt_red);
            redux_wr_f32(vt + 0xc4u, cfg->gfx_vt_green);
            redux_wr_f32(vt + 0xc8u, cfg->gfx_vt_blue);
            redux_wr_f32(vt + 0xd0u, cfg->gfx_vt_color_bloom);
            redux_wr_f32(vt + 0xd4u, cfg->gfx_vt_saturation);
            redux_wr_f32(vt + 0xd8u, cfg->gfx_vt_black_bloom);
        }
    }

    if (cfg->gfx_override_other)
        redux_wr_f32(GFX_UNDERCAR_SHADOW, cfg->gfx_undercar_shadow_darkness);

    /* Dynamic HD reflection dimensions when resolution or toggle changes. */
    int hd_on = redux_flag_enabled(REDUX_FLAG_HD_REFLECTIONS, cfg->refl_hd);
    uint32_t bb_w = rd32(BACKBUF_W_ADDR);
    uint32_t bb_h = rd32(BACKBUF_H_ADDR);
    if (hd_on != s_last_hd_refl || bb_w != s_last_bb_w || bb_h != s_last_bb_h) {
        s_last_hd_refl = hd_on;
        s_last_bb_w = bb_w;
        s_last_bb_h = bb_h;
        update_reflection_dims(bb_w, bb_h, hd_on);
    }

    /* Ensure fresh profiles default RearViewMirror ON when ForceEnableMirror=1,
     * while still allowing the player to toggle it off in Options afterwards. */
    if (cfg->refl_force_mirror) {
        uint32_t obj = rd32(PLAYER_SETTINGS_LIST);
        uint32_t ps = (obj && obj + 0x14u < GUEST_SIZE) ? rd32(obj + 0x10u) : 0u;
        if (ps && ps != s_last_ps_ptr && ps + 0x40u < GUEST_SIZE) {
            s_last_ps_ptr = ps;
            if (rd8(ps + 0x39u) == 0u) {
                wr8(ps + 0x39u, 1u);
                fprintf(stderr, "[redux] RearViewMirror defaulted ON (PlayerSettings=0x%08x)\n",
                        ps);
            }
        }
    }
}
