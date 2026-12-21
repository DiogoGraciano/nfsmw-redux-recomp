/* redux_visuals.c - native NFSMWGraphics, MotionBlurController, 4096^2 Vulkan
 * shadow maps (CreateShadowMap 0x006c8770), HDReflections, FEShadows, and
 * XenonEffects configuration. */
#include "redux_config.h"

#include <stdio.h>

void native_006c8770(X86 *c);
void native_006c86b0(X86 *c);
void native_006c86c0(X86 *c);
void native_006bd7c0(X86 *c);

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
#define FE_SHADOW_BYTE         0x008fae44u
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

static int s_last_vt_key = 0;
static int s_last_reload_key = 0;
static int s_vt_hotkey_override = -1;
static uint32_t s_last_bb_w = 0, s_last_bb_h = 0;
static int s_last_hd_refl = -1;
static uint32_t s_last_ps_ptr = 0;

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
        clamp_dim((uint32_t)((float)bb_w * 0.4f * cfg->refl_mirror_scale), 256u, 1024u);
    uint32_t mir_h =
        clamp_dim((uint32_t)((float)bb_h * 0.35f * cfg->refl_mirror_scale), 128u, 1024u);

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

static void redux_visuals_prepare_render_targets(void) {
    const ReduxConfig *cfg = redux_config_get();
    uint32_t res = chosen_shadow_res();
    if (res >= 1024u && rd32(GFX_SHADOW_DETAIL) == 0u)
        wr32(GFX_SHADOW_DETAIL, 2u);
    if (cfg->refl_hd && rd32(GFX_ROAD_REFL_DETAIL) == 0u)
        wr32(GFX_ROAD_REFL_DETAIL, 3u);
    if (cfg->refl_hd && rd32(GFX_CAR_REFL_DETAIL) == 0u)
        wr32(GFX_CAR_REFL_DETAIL, 1u);
    if (s_vt_hotkey_override < 0 && rd32(GFX_VISUAL_TREATMENT) == 0u &&
        !(rd32(SLOT_REDUX_FLAGS) & REDUX_FLAG_MOD_OVERRIDE))
        wr32(GFX_VISUAL_TREATMENT, 1u);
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
    redux_visuals_prepare_render_targets();
    fn_006bd7c0(c);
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
     * is enabled when ShadowsRes >= 1024 on a fresh profile with defaults. */
    if (chosen_shadow_res() >= 1024u && rd32(GFX_SHADOW_DETAIL) == 0u)
        wr32(GFX_SHADOW_DETAIL, 2u);
    if (cfg->refl_hd && rd32(GFX_ROAD_REFL_DETAIL) == 0u)
        wr32(GFX_ROAD_REFL_DETAIL, 3u);
    if (cfg->refl_hd && rd32(GFX_CAR_REFL_DETAIL) == 0u)
        wr32(GFX_CAR_REFL_DETAIL, 1u);
    if (s_vt_hotkey_override < 0 && rd32(GFX_VISUAL_TREATMENT) == 0u &&
        !(rd32(SLOT_REDUX_FLAGS) & REDUX_FLAG_MOD_OVERRIDE))
        wr32(GFX_VISUAL_TREATMENT, 1u);
    update_shadow_bias(chosen_shadow_res());

    redux_wr_f32(REFL_VEH_BRIGHTNESS, cfg->refl_vehicle_brightness);
    int fe_on = redux_flag_enabled(REDUX_FLAG_FE_SHADOWS,
                                   cfg->fe_render_world_shadows || cfg->fe_render_car_shadows);
    wr8(FE_SHADOW_BYTE, fe_on ? 1u : 0u);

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

    int fe_on = redux_flag_enabled(REDUX_FLAG_FE_SHADOWS,
                                   cfg->fe_render_world_shadows || cfg->fe_render_car_shadows);
    wr8(FE_SHADOW_BYTE, fe_on ? 1u : 0u);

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
