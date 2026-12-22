/* redux_fe_shadows.c - native C implementation of NFSMWFEShadows.asi (v2.1):
 * renders FE world & car geometry into the 4096^2 shadow map, disables FE-only
 * car shading during non-main views, prevents shadow-pass effect ticks, forces
 * shadow receiving on sorted FE floor/wall textures, tunes FE slope bias,
 * disables self-shadowing on cars in FE, forces ZWRITE on FE platform decals,
 * and swaps shader[8] -> shader[0] for FE world shadow casting. */
#include "redux_config.h"

#include <math.h>
#include <stdio.h>

void native_00723fa0(X86 *c);
void native_0074e160(X86 *c);
void native_0050d320(X86 *c);
void native_006e0ab0(X86 *c);
void native_006e54e0(X86 *c);
void native_006c8000(X86 *c);
void native_006c68b0(X86 *c);

#define GAME_FLOW_STATE         0x00925e90u
#define GFX_SHADOW_DETAIL       0x00901830u
#define SHADOW_SLOPE_BIAS_ADDR  0x00901abcu
#define SHADOW_RT_WIDTH_ADDR    0x0093db3cu
#define CUR_VIEW_DESC_PTR       0x00982a20u
#define EVIEW_MODE_BASE         0x009195e4u
#define EVIEW_SHADOW_MAP        0x00919c70u
#define SHADER_WORLD_FULL_PTR   0x0093de78u
#define SHADER_WORLD_LOW_PTR    0x0093de98u
#define SHADOW_MAP_RENDER_RET   0x006e518bu

#define DRAW_QUEUE_COUNT_ADDR   0x00982cdcu
#define DRAW_NODE_BASE_ADDR     0x0093e878u
#define DRAW_NODE_STRIDE        0x44u
#define DRAW_SORT_PAIRS_PTR     0x009877b4u
#define DRAW_QUEUE_MAX_NODES    0x1000u

#define SHMAT_CACHE_MAT         0x00988554u
#define SHMAT_CACHE_SHADER      0x00988550u
#define SHMAT_CACHE_VIEW        0x008fae9cu

#define FN_GET_FE_GARAGE_MGR    0x007a1fa0u /* cdecl 0 args */
#define FN_FE_GARAGE_RENDER     0x007a2200u /* thiscall (pass), ret 4 */
#define FN_RENDER_CARS          0x00750980u /* cdecl (eView*, int) */
#define FN_D3DX_MATRIX_MUL      0x007e7d5eu /* stdcall (out, a, b), ret 0xc */

static int s_in_fe_shadow_world_pass = 0;

static int fe_shadows_master_on(const ReduxConfig *cfg) {
    return redux_flag_enabled(REDUX_FLAG_FE_SHADOWS,
                              cfg->fe_render_world_shadows || cfg->fe_render_car_shadows);
}

static void refresh_fe_shadow_world_shader(void) {
    const ReduxConfig *cfg = redux_config_get();
    int use_full = fe_shadows_master_on(cfg) && cfg->fe_restore_shadows &&
                   rd8(GAME_FLOW_STATE) == 3u && (int8_t)rd8(GFX_SHADOW_DETAIL) > 0;
    uint32_t sh = rd32(use_full ? SHADER_WORLD_FULL_PTR : SHADER_WORLD_LOW_PTR);
    if (sh)
        wr32(SLOT_FE_SHADOW_WORLD_SHADER, sh);
}

void redux_fe_shadows_apply_startup(void) {
    const ReduxConfig *cfg = redux_config_get();
    wr32(SLOT_FE_CAR_SHADING, rd32(GAME_FLOW_STATE));
    refresh_fe_shadow_world_shader();
    fprintf(stderr,
            "[redux] FEShadows active: World=%d Car=%d DisableOnCars=%d RestoreShadows=%d\n",
            cfg->fe_render_world_shadows, cfg->fe_render_car_shadows,
            cfg->fe_disable_shadows_on_cars, cfg->fe_restore_shadows);
}

void redux_fe_shadows_tick(void) {
    wr32(SLOT_FE_CAR_SHADING, rd32(GAME_FLOW_STATE));
    refresh_fe_shadow_world_shader();
}

/* Hook #1: RenderWorldIntoShadowMap (0x00723fa0, ret == 0x006e518b). */
void native_00723fa0(X86 *c) {
    uint32_t ret = rd32(c->r[R_ESP]);
    fn_00723fa0(c);
    if (ret != SHADOW_MAP_RENDER_RET)
        return;

    const ReduxConfig *cfg = redux_config_get();
    if (!fe_shadows_master_on(cfg) || rd8(GAME_FLOW_STATE) != 3u ||
        (int8_t)rd8(GFX_SHADOW_DETAIL) <= 0)
        return;

    uint32_t fe_mgr = redux_call_cdecl(c, FN_GET_FE_GARAGE_MGR, 0, NULL);
    if (!fe_mgr)
        return;

    if ((int8_t)cfg->fe_render_world_shadows > 0) {
        s_in_fe_shadow_world_pass = 1;
        uint32_t args[1] = {4u};
        redux_call_thiscall(c, FN_FE_GARAGE_RENDER, fe_mgr, 1, args);
        s_in_fe_shadow_world_pass = 0;
    }
    if ((int8_t)cfg->fe_render_car_shadows > 0) {
        uint32_t args[2] = {EVIEW_SHADOW_MAP, 0u};
        redux_call_cdecl(c, FN_RENDER_CARS, 2, args);
    }
}

/* Hook #2: Car render state (0x0074e160) — suppress FE-only car shading
 * branch during non-main views via SLOT_FE_CAR_SHADING (patched at 0x0074e367). */
void native_0074e160(X86 *c) {
    uint32_t state = rd32(GAME_FLOW_STATE);
    const ReduxConfig *cfg = redux_config_get();
    if (fe_shadows_master_on(cfg) && state == 3u) {
        uint32_t vdesc = rd32(CUR_VIEW_DESC_PTR);
        if (vdesc > 0x10000u && vdesc + 8u < GUEST_SIZE) {
            uint32_t vid = rd32(vdesc + 4u);
            if (vid < 32u && rd32(EVIEW_MODE_BASE + vid * 0x70u) != 1u)
                state = 0u;
        }
    }
    wr32(SLOT_FE_CAR_SHADING, state);
    fn_0074e160(c);
}

/* Hook #3: eEffectManager::Update (0x0050d320, thiscall, ret 4) — skip when
 * triggered via FEGarageWorldManager::Render(4) inside Hook #1. */
void native_0050d320(X86 *c) {
    if (s_in_fe_shadow_world_pass) {
        uint32_t esp = c->r[R_ESP];
        c->eip = rd32(esp);
        c->r[R_ESP] = esp + 8u;
        return;
    }
    fn_0050d320(c);
}

/* Hook #4: DrawNode submit (0x006e0ab0, cdecl) — temporarily clear tex->sort_bias
 * (+0x51) in FE so sorted garage floor/wall surfaces enter the shadow-receiver
 * LOD/technique setup block (0x006e0bed..0x006e0dc2), then restore both the
 * texture byte and the vanilla transparent sort_key (bit 31 set) in DrawNode
 * (+0x38) and the sort-pair array so draw order stays intact. */
void native_006e0ab0(X86 *c) {
    const ReduxConfig *cfg = redux_config_get();
    uint32_t tex_arr = rd32(c->r[R_ESP] + 0x14u);
    uint32_t tex0 = 0u;
    uint8_t saved_bias = 0u;
    int patched = 0;
    uint32_t prev_count = rd32(DRAW_QUEUE_COUNT_ADDR);

    if (fe_shadows_master_on(cfg) && rd8(GAME_FLOW_STATE) == 3u &&
        (int8_t)rd8(GFX_SHADOW_DETAIL) > 0 && tex_arr > 0x10000u && tex_arr + 4u < GUEST_SIZE) {
        tex0 = rd32(tex_arr);
        if (tex0 > 0x10000u && tex0 + 0x56u < GUEST_SIZE && rd8(tex0 + 0x54u) != 2u) {
            saved_bias = rd8(tex0 + 0x51u);
            if (saved_bias != 0u) {
                wr8(tex0 + 0x51u, 0u);
                patched = 1;
            }
        }
    }

    fn_006e0ab0(c);

    if (patched) {
        wr8(tex0 + 0x51u, saved_bias);
        if (prev_count < DRAW_QUEUE_MAX_NODES && rd32(DRAW_QUEUE_COUNT_ADDR) == prev_count + 1u) {
            uint32_t sort_key = ((uint32_t)(int32_t)(int8_t)saved_bias) | 0x80000000u;
            wr32(DRAW_NODE_BASE_ADDR + prev_count * DRAW_NODE_STRIDE + 0x38u, sort_key);
            uint32_t pairs = rd32(DRAW_SORT_PAIRS_PTR);
            if (pairs > 0x10000u && pairs + (prev_count + 1u) * 8u < GUEST_SIZE)
                wr32(pairs + prev_count * 8u + 4u, sort_key);
        }
    }
}

/* Hook #5 & #8: Shadow pass setup (0x006e54e0) — override slope-scaled depth
 * bias in FE (max(2.0, shadow_w / 1024.0)) and refresh SLOT_FE_SHADOW_WORLD_SHADER. */
void native_006e54e0(X86 *c) {
    refresh_fe_shadow_world_shader();
    const ReduxConfig *cfg = redux_config_get();
    if (fe_shadows_master_on(cfg) && rd8(GAME_FLOW_STATE) == 3u) {
        int32_t shadow_w = (int32_t)rd32(SHADOW_RT_WIDTH_ADDR);
        float slope = ((float)shadow_w / 2048.0f) * 2.0f;
        if (slope < 2.0f)
            slope = 2.0f;
        uint32_t saved = rd32(SHADOW_SLOPE_BIAS_ADDR);
        redux_wr_f32(SHADOW_SLOPE_BIAS_ADDR, slope);
        fn_006e54e0(c);
        wr32(SHADOW_SLOPE_BIAS_ADDR, saved);
        return;
    }
    fn_006e54e0(c);
}

/* Hook #6: SetShaderMatrices (0x006c8000, cdecl) — DisableShadowsOnCars in FE
 * by setting SHADOWMAP_MATRIX._12 = -qNaN (0xffc00000) on CarShader (id == 4). */
void native_006c8000(X86 *c) {
    uint32_t esp = c->r[R_ESP];
    uint32_t mat_ptr = rd32(esp + 4u);
    uint32_t view_id = rd32(esp + 8u);
    uint32_t cur_sh = rd32(REDUX_CURRENT_SHADER_PTR);
    int will_update = (mat_ptr != rd32(SHMAT_CACHE_MAT)) || (cur_sh != rd32(SHMAT_CACHE_SHADER)) ||
                      (view_id != rd32(SHMAT_CACHE_VIEW));

    fn_006c8000(c);

    if (!will_update)
        return;
    const ReduxConfig *cfg = redux_config_get();
    if (!fe_shadows_master_on(cfg) || !cfg->fe_disable_shadows_on_cars ||
        rd8(GAME_FLOW_STATE) != 3u || (int8_t)rd8(GFX_SHADOW_DETAIL) <= 0)
        return;
    cur_sh = rd32(REDUX_CURRENT_SHADER_PTR);
    if (cur_sh <= 0x10000u || cur_sh + 0x4cu >= GUEST_SIZE || rd8(cur_sh + 4u) != 4u)
        return;
    uint32_t shadow_view = rd32(EVIEW_SHADOW_MAP);
    uint32_t fx = rd32(cur_sh + 0x48u);
    uint32_t tbl = rd32(cur_sh + 0x44u);
    if (!shadow_view || !fx || !tbl || mat_ptr <= 0x10000u)
        return;
    uint32_t h_shmat = rd32(tbl + 0xc54u);
    if (!h_shmat)
        return;

    uint32_t mm_args[3] = {SLOT_MAT_SCRATCH, mat_ptr, shadow_view + 0x40u};
    redux_call_cdecl(c, FN_D3DX_MATRIX_MUL, 3, mm_args);
    wr32(SLOT_MAT_SCRATCH + 4u, 0xffc00000u); /* -qNaN breaks FE car self-shadowing */
    uint32_t sm_args[2] = {h_shmat, SLOT_MAT_SCRATCH};
    redux_com_call(c, fx, 0x98u, 2, sm_args); /* ID3DXEffect::SetMatrix */
}

/* Hook #7: SetActiveTexture (0x006c68b0, cdecl) — RestoreShadows forces
 * D3DRS_ZWRITEENABLE = 1 on the two alpha-blended FE platform textures. */
void native_006c68b0(X86 *c) {
    uint32_t tex = rd32(c->r[R_ESP] + 4u);
    fn_006c68b0(c);

    const ReduxConfig *cfg = redux_config_get();
    if (!fe_shadows_master_on(cfg) || !cfg->fe_restore_shadows || rd8(GAME_FLOW_STATE) != 3u ||
        (int8_t)rd8(GFX_SHADOW_DETAIL) <= 0)
        return;
    if (tex <= 0x10000u || tex + 0x58u >= GUEST_SIZE || rd8(tex + 0x56u) == 0u)
        return;
    uint32_t hash = rd32(tex + 0x24u);
    if (hash != 0x2ee02501u && hash != 0x1bf93ef9u)
        return;
    uint32_t dev = rd32(REDUX_D3D_DEVICE_PTR);
    if (dev > 0x10000u && dev < GUEST_SIZE) {
        uint32_t rs_args[2] = {0x0eu, 1u}; /* D3DRS_ZWRITEENABLE = TRUE */
        redux_com_call(c, dev, 0xe4u, 2, rs_args);
    }
}
