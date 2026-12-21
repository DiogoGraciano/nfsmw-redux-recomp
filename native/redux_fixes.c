/* redux_fixes.c - native C replacements for essential NFSMW Redux hooks.
 *
 * Replaces the core runtime-safety and limit-lifting hooks that Windows Redux
 * relies on from ASI plugins (NFSMWUnlimiter, SpeedReflect) and the local
 * speed.exe patch:
 *  - 0x00501640 (eModel::ReplaceLightMaterial): guard against this == NULL
 *    (mirrors the 20-byte diff between local speed.exe and speed.exe.bak).
 *  - 0x00756a90 (LoaderCarInfo): compute dynamic CarCount from the 0x34600
 *    GLOBALB chunk size and publish it into SLOT_CAR_COUNT / SLOT_CAR_ARRAY_BYTES
 *    for the Car Type Unlimiter instruction patches in game.toml.
 *  - 0x00503380 (called right after vanilla streaming pack registration at
 *    0x006649f2): load extra CARS\<name>\TEXTURES.BIN and GEOMETRY.BIN packs
 *    for UNIVERSAL (usage == 4) and WHEELS (usage == 3) entries in CarTypeInfo.
 *  - 0x006d6cf0 (called per frame before rendering in 0x006de3c6): push
 *    NextGenGraphics shader constants (STANDARD_BRIGHTNESS, Preetham fog,
 *    shadow/reflection/metallic/rain/anim params) and sync COLORWRITEMODE=7
 *    across ShaderList[0..30] for FXC 10.1 recompiled effects. */
#include "funcs.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

void native_00501640(X86 *c);
void native_00756a90(X86 *c);
void native_00503380(X86 *c);
void native_00585d60(X86 *c);
void native_006d1260(X86 *c);
void native_006d6cf0(X86 *c);

/* Verified zero-filled .rsrc padding between STREAM_RING (ends 0x00a1ed7f)
 * and animation_counter sentinel (0x00a1ef00). */
#define SLOT_CAR_COUNT       0x00a1ed80u /* uint32: CarTypeInfo entry count (default 84) */
#define SLOT_CAR_ARRAY_BYTES 0x00a1ed84u /* uint32: CarCount * 0xD0 (default 0x4440) */
#define SLOT_STR_SCRATCH     0x00a1ee00u /* 128-byte scratch buffer for strings/paths */
#define SLOT_VEC_SCRATCH     0x00a1ee80u /* 16-byte scratch buffer for D3DXVECTOR4 */

#define CAR_TYPE_INFO_ARRAY_PTR 0x009b09d8u
#define CAR_TYPE_INFO_STRIDE    0xd0u
#define CAR_TYPE_INFO_USAGE_OFF 0x94u
#define VANILLA_CAR_COUNT       84u
#define MAX_REASONABLE_CARS     1024u

#define FN_LOAD_STREAM_TEX   0x00507dc0u /* cdecl (char *path, cb, param, flags) */
#define FN_LOAD_STREAM_SOLID 0x00507700u /* cdecl (char *path, cb, param, flags) */
#define STREAM_PACKS_RET     0x006649f2u /* return site right after vanilla packs */

#define SHADER_LIST_ADDR     0x0093de78u /* ShaderBase*[31] */
#define SHADER_LIST_COUNT    31u
#define SHADER_EFFECT_OFF    0x48u       /* ID3DXEffect* inside ShaderBase */
#define TOD_LIGHTING_PTR     0x009b392cu /* TimeOfDayLighting* */
#define ENV_SETTINGS_PTR     0x009196b8u /* EnvironmentSettings* */
#define WORLD_TIME_ADDR      0x008f8308u /* float world time in seconds */
#define NGG_RET_SITE         0x006de3cbu /* return address of CALL 0x006d6cf0 */

#define FX_VT_GET_PARAM_BY_NAME 0x24u
#define FX_VT_GET_PARAM_BY_SEM  0x28u
#define FX_VT_SET_INT           0x68u
#define FX_VT_SET_FLOAT         0x78u
#define FX_VT_SET_VECTOR        0x88u

static int ascii_ieq(const char *a, const char *b) {
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
            return 0;
        ++a;
        ++b;
    }
    return *a == 0 && *b == 0;
}

static int is_vanilla_streaming_pack(const char *name) {
    static const char *const vanilla[] = {
        "WHEELS",
        "SPOILER",
        "SPOILER_CARRERA",
        "SPOILER_HATCH",
        "SPOILER_PORSCHES",
        "ROOF",
    };
    for (size_t i = 0; i < sizeof(vanilla) / sizeof(vanilla[0]); ++i) {
        if (ascii_ieq(name, vanilla[i]))
            return 1;
    }
    return 0;
}

static void write_guest_cstr(uint32_t addr, const char *s, size_t max_len) {
    size_t i = 0;
    for (; i + 1 < max_len && s[i]; ++i)
        wr8(addr + (uint32_t)i, (uint8_t)s[i]);
    wr8(addr + (uint32_t)i, 0);
}

static void read_guest_cstr(uint32_t addr, char *out, size_t max_len) {
    size_t i = 0;
    for (; i + 1 < max_len; ++i) {
        uint8_t ch = rd8(addr + (uint32_t)i);
        if (!ch)
            break;
        out[i] = (char)ch;
    }
    out[i] = 0;
}

/* Invoke a cdecl (const char *path, 0, 0, 0) guest function cleanly. */
static void call_load_pack(X86 *c, uint32_t fn_addr, const char *path) {
    uint32_t r[8], eip = c->eip;
    uint32_t flags[7] = {c->eflags_cf, c->eflags_zf, c->eflags_sf, c->eflags_of,
                         c->eflags_pf, c->eflags_af, c->eflags_df};
    memcpy(r, c->r, sizeof r);

    write_guest_cstr(SLOT_STR_SCRATCH, path, 256);

    c->r[R_ESP] -= 4;
    wr32(c->r[R_ESP], 0u);
    c->r[R_ESP] -= 4;
    wr32(c->r[R_ESP], 0u);
    c->r[R_ESP] -= 4;
    wr32(c->r[R_ESP], 0u);
    c->r[R_ESP] -= 4;
    wr32(c->r[R_ESP], SLOT_STR_SCRATCH);
    c->r[R_ESP] -= 4;
    wr32(c->r[R_ESP], STREAM_PACKS_RET);

    recomp_call(c, fn_addr);

    memcpy(c->r, r, sizeof r);
    c->eip = eip;
    c->eflags_cf = flags[0];
    c->eflags_zf = flags[1];
    c->eflags_sf = flags[2];
    c->eflags_of = flags[3];
    c->eflags_pf = flags[4];
    c->eflags_af = flags[5];
    c->eflags_df = flags[6];
}

/* eModel::ReplaceLightMaterial(uint32 hash, void *mat) - thiscall, ret 0x8.
 * Guards against null `this`, matching the local Redux speed.exe fix. */
void native_00501640(X86 *c) {
    if (c->r[R_ECX] == 0u) {
        uint32_t esp = c->r[R_ESP];
        c->eip = rd32(esp);
        c->r[R_ESP] = esp + 12u;
        return;
    }
    fn_00501640(c);
}

/* LoaderCarInfo(bChunk *chunk) - cdecl.
 * Counts CarTypeInfo entries when GLOBALB chunk 0x34600 is loaded. */
void native_00756a90(X86 *c) {
    uint32_t esp = c->r[R_ESP];
    uint32_t chunk = rd32(esp + 4u);
    if (chunk != 0u && rd32(chunk) == 0x34600u) {
        uint32_t chunk_size = rd32(chunk + 4u);
        uint32_t arr = (chunk + 0x17u) & ~0xfu;
        uint32_t end = chunk + 8u + chunk_size;
        uint32_t count = (end > arr) ? (end - arr) / CAR_TYPE_INFO_STRIDE : VANILLA_CAR_COUNT;
        if (count < VANILLA_CAR_COUNT)
            count = VANILLA_CAR_COUNT;
        if (count > MAX_REASONABLE_CARS) {
            fprintf(stderr, "[redux] LoaderCarInfo: clamping unexpected CarCount=%u to %u\n",
                    count, MAX_REASONABLE_CARS);
            count = MAX_REASONABLE_CARS;
        }
        wr32(SLOT_CAR_COUNT, count);
        wr32(SLOT_CAR_ARRAY_BYTES, count * CAR_TYPE_INFO_STRIDE);
        fprintf(stderr, "[redux] LoaderCarInfo: CarTypeInfoArray=0x%08x CarCount=%u (0x%x bytes)\n",
                arr, count, count * CAR_TYPE_INFO_STRIDE);
    }
    fn_00756a90(c);
}

/* SpeedReflect equivalent: registers extra WHEELS (usage==3) and UNIVERSAL
 * (usage==4) streaming texture/geometry packs present in CarTypeInfoArray. */
void native_00503380(X86 *c) {
    uint32_t ret = rd32(c->r[R_ESP]);
    if (ret == STREAM_PACKS_RET) {
        uint32_t arr = rd32(CAR_TYPE_INFO_ARRAY_PTR);
        uint32_t count = rd32(SLOT_CAR_COUNT);
        if (arr != 0u && count > 0u && count <= MAX_REASONABLE_CARS) {
            unsigned tex_loaded = 0, geo_loaded = 0;
            for (uint32_t i = 0; i < count; ++i) {
                uint32_t entry = arr + i * CAR_TYPE_INFO_STRIDE;
                char name[17];
                read_guest_cstr(entry, name, sizeof name);
                if (!name[0] || is_vanilla_streaming_pack(name))
                    continue;
                int32_t usage = (int32_t)rd32(entry + CAR_TYPE_INFO_USAGE_OFF);
                char path[128];
                if (usage == 3) {
                    snprintf(path, sizeof path, "CARS\\%s\\TEXTURES.BIN", name);
                    call_load_pack(c, FN_LOAD_STREAM_TEX, path);
                    fprintf(stderr, "[redux] SpeedReflect: loaded %s\n", path);
                    ++tex_loaded;
                    snprintf(path, sizeof path, "CARS\\%s\\GEOMETRY.BIN", name);
                    call_load_pack(c, FN_LOAD_STREAM_SOLID, path);
                    fprintf(stderr, "[redux] SpeedReflect: loaded %s\n", path);
                    ++geo_loaded;
                } else if (usage == 4) {
                    snprintf(path, sizeof path, "CARS\\%s\\GEOMETRY.BIN", name);
                    call_load_pack(c, FN_LOAD_STREAM_SOLID, path);
                    fprintf(stderr, "[redux] SpeedReflect: loaded %s\n", path);
                    ++geo_loaded;
                }
            }
            fprintf(stderr, "[redux] SpeedReflect: registered %u extra tex and %u extra geo streaming packs\n",
                    tex_loaded, geo_loaded);
        }
    }
    fn_00503380(c);
}

/* NFSMWHDContentSupport: HDFontSupport logical atlas dimensions. */
static int hd_font_logical_size(uint32_t hash, uint16_t *w_out, uint16_t *h_out) {
    switch (hash) {
    case 0xa87927beu: /* FONT_ARIAL */
    case 0xab6215c1u: /* FONT_ARIAL12 */
    case 0x545570c6u: /* FONT_MW_BODY */
        *w_out = 256u;
        *h_out = 256u;
        return 1;
    case 0xe0463afau: /* FONT_MW_TITLE */
        *w_out = 512u;
        *h_out = 512u;
        return 1;
    case 0xc7bd87ceu: /* FONT_MW_CUSTOM_NUMBERS */
    case 0x01424892u: /* TAC_NUMBERS */
        *w_out = 128u;
        *h_out = 64u;
        return 1;
    default:
        return 0;
    }
}

static void call_with_hd_font_size(X86 *c, uint32_t tex, void (*fn)(X86 *)) {
    uint16_t lw = 0, lh = 0;
    if (tex != 0u && hd_font_logical_size(rd32(tex + 0x24u), &lw, &lh)) {
        uint16_t orig_w = rd16(tex + 0x44u);
        uint16_t orig_h = rd16(tex + 0x46u);
        wr16(tex + 0x44u, lw);
        wr16(tex + 0x46u, lh);
        fn(c);
        wr16(tex + 0x44u, orig_w);
        wr16(tex + 0x46u, orig_h);
        return;
    }
    fn(c);
}

void native_00585d60(X86 *c) {
    uint32_t obj = c->r[R_ECX];
    uint32_t tex = obj ? rd32(obj + 8u) : 0u;
    call_with_hd_font_size(c, tex, fn_00585d60);
}

void native_006d1260(X86 *c) {
    uint32_t tex = rd32(c->r[R_ESP] + 8u);
    call_with_hd_font_size(c, tex, fn_006d1260);
}

/* ---- NextGenGraphics: Next Gen Shader Values + COLORWRITEMODE sync ------- */

static float rd_f32(uint32_t addr) {
    uint32_t bits = rd32(addr);
    float f = 0.0f;
    memcpy(&f, &bits, sizeof f);
    return f;
}

static uint32_t f32_bits(float f) {
    uint32_t bits = 0;
    memcpy(&bits, &f, sizeof bits);
    return bits;
}

struct NggCpuState {
    uint32_t r[8];
    uint32_t eip;
    uint32_t flags[7];
};

static void ngg_save_cpu(const X86 *c, struct NggCpuState *s) {
    memcpy(s->r, c->r, sizeof s->r);
    s->eip = c->eip;
    s->flags[0] = c->eflags_cf;
    s->flags[1] = c->eflags_zf;
    s->flags[2] = c->eflags_sf;
    s->flags[3] = c->eflags_of;
    s->flags[4] = c->eflags_pf;
    s->flags[5] = c->eflags_af;
    s->flags[6] = c->eflags_df;
}

static void ngg_restore_cpu(X86 *c, const struct NggCpuState *s) {
    memcpy(c->r, s->r, sizeof c->r);
    c->eip = s->eip;
    c->eflags_cf = s->flags[0];
    c->eflags_zf = s->flags[1];
    c->eflags_sf = s->flags[2];
    c->eflags_of = s->flags[3];
    c->eflags_pf = s->flags[4];
    c->eflags_af = s->flags[5];
    c->eflags_df = s->flags[6];
}

static uint32_t fx_get_param(X86 *c, uint32_t fx, uint32_t vt_off, const char *name) {
    uint32_t vt = rd32(fx);
    if (!vt || vt >= GUEST_SIZE)
        return 0u;
    uint32_t fn = rd32(vt + vt_off);
    if (!fn)
        return 0u;

    struct NggCpuState saved;
    ngg_save_cpu(c, &saved);

    write_guest_cstr(SLOT_STR_SCRATCH, name, 128u);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], SLOT_STR_SCRATCH);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], 0u);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], fx);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], NGG_RET_SITE);

    recomp_call(c, fn);
    uint32_t handle = c->r[R_EAX];

    ngg_restore_cpu(c, &saved);
    return handle;
}

static void fx_set_int(X86 *c, uint32_t fx, uint32_t handle, uint32_t val) {
    if (!handle)
        return;
    uint32_t vt = rd32(fx);
    if (!vt || vt >= GUEST_SIZE)
        return;
    uint32_t fn = rd32(vt + FX_VT_SET_INT);
    if (!fn)
        return;

    struct NggCpuState saved;
    ngg_save_cpu(c, &saved);

    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], val);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], handle);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], fx);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], NGG_RET_SITE);

    recomp_call(c, fn);
    ngg_restore_cpu(c, &saved);
}

static void fx_set_float(X86 *c, uint32_t fx, uint32_t handle, float val) {
    if (!handle)
        return;
    uint32_t vt = rd32(fx);
    if (!vt || vt >= GUEST_SIZE)
        return;
    uint32_t fn = rd32(vt + FX_VT_SET_FLOAT);
    if (!fn)
        return;

    struct NggCpuState saved;
    ngg_save_cpu(c, &saved);

    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], f32_bits(val));
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], handle);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], fx);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], NGG_RET_SITE);

    recomp_call(c, fn);
    ngg_restore_cpu(c, &saved);
}

static void fx_set_vec4(X86 *c, uint32_t fx, uint32_t handle, const float v[4]) {
    if (!handle)
        return;
    uint32_t vt = rd32(fx);
    if (!vt || vt >= GUEST_SIZE)
        return;
    uint32_t fn = rd32(vt + FX_VT_SET_VECTOR);
    if (!fn)
        return;

    struct NggCpuState saved;
    ngg_save_cpu(c, &saved);

    for (uint32_t k = 0; k < 4u; ++k)
        wr32(SLOT_VEC_SCRATCH + 4u * k, f32_bits(v[k]));
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], SLOT_VEC_SCRATCH);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], handle);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], fx);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], NGG_RET_SITE);

    recomp_call(c, fn);
    ngg_restore_cpu(c, &saved);
}

struct NggShaderCache {
    uint32_t fx;
    uint32_t h_brightness;
    uint32_t h_shadow_bias;
    uint32_t h_shadow_on;
    uint32_t h_car_shadow_on;
    uint32_t h_car_shadow_col;
    uint32_t h_fog_br_bm;
    uint32_t h_fog_inv;
    uint32_t h_fog_c1;
    uint32_t h_fog_c2;
    uint32_t h_fog_c3;
    uint32_t h_fog_val;
    uint32_t h_sky_fog_pos;
    uint32_t h_surf_refl;
    uint32_t h_rain;
    uint32_t h_metallic;
    uint32_t h_tex_anim;
    uint32_t h_cw_mode;
};

static struct NggShaderCache s_ngg[SHADER_LIST_COUNT];

static void ngg_cache_shader(X86 *c, struct NggShaderCache *sc, uint32_t fx) {
    memset(sc, 0, sizeof *sc);
    sc->fx = fx;
    sc->h_brightness = fx_get_param(c, fx, FX_VT_GET_PARAM_BY_SEM, "STANDARD_BRIGHTNESS");
    sc->h_shadow_bias = fx_get_param(c, fx, FX_VT_GET_PARAM_BY_NAME, "g_fShadowMapBias");
    sc->h_shadow_on = fx_get_param(c, fx, FX_VT_GET_PARAM_BY_SEM, "SHADOWMAP_ENABLED");
    sc->h_car_shadow_on =
        fx_get_param(c, fx, FX_VT_GET_PARAM_BY_SEM, "SHADOWMAP_CAR_SHADOW_ENABLED");
    sc->h_car_shadow_col = fx_get_param(c, fx, FX_VT_GET_PARAM_BY_SEM, "CARSHADOWCOLOUR");
    sc->h_fog_br_bm = fx_get_param(c, fx, FX_VT_GET_PARAM_BY_SEM, "FOG_BR_PLUS_BM");
    sc->h_fog_inv = fx_get_param(c, fx, FX_VT_GET_PARAM_BY_SEM, "FOG_ONE_OVER_BRBM");
    sc->h_fog_c1 = fx_get_param(c, fx, FX_VT_GET_PARAM_BY_SEM, "FOG_CONST1");
    sc->h_fog_c2 = fx_get_param(c, fx, FX_VT_GET_PARAM_BY_SEM, "FOG_CONST2");
    sc->h_fog_c3 = fx_get_param(c, fx, FX_VT_GET_PARAM_BY_SEM, "FOG_CONST3");
    sc->h_fog_val = fx_get_param(c, fx, FX_VT_GET_PARAM_BY_SEM, "FOGVALUE");
    sc->h_sky_fog_pos = fx_get_param(c, fx, FX_VT_GET_PARAM_BY_SEM, "SKYFOGPOS");
    sc->h_surf_refl = fx_get_param(c, fx, FX_VT_GET_PARAM_BY_SEM, "SURFACE_REFLECTION");
    sc->h_rain = fx_get_param(c, fx, FX_VT_GET_PARAM_BY_SEM, "RAIN_INTENSITY");
    sc->h_metallic = fx_get_param(c, fx, FX_VT_GET_PARAM_BY_SEM, "METALLICSCALE");
    sc->h_tex_anim = fx_get_param(c, fx, FX_VT_GET_PARAM_BY_SEM, "TEXTUREANIMOFFSET");
    sc->h_cw_mode = fx_get_param(c, fx, FX_VT_GET_PARAM_BY_SEM, "COLORWRITEMODE");
}

void native_006d6cf0(X86 *c) {
    fn_006d6cf0(c);

    uint32_t tod = rd32(TOD_LIGHTING_PTR);
    float br_plus_bm[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    float inv_brbm[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    float fog_c1[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    float fog_c2[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    float fog_c3[4] = {1.0f, 1.0f, 0.0f, 0.0f};
    float fog_val = 0.0f;

    if (tod != 0u && tod < GUEST_SIZE) {
        float s_r = rd_f32(tod + 0x90u);
        float s_m = rd_f32(tod + 0x94u);
        float br[4], bm[4];
        for (uint32_t k = 0; k < 4u; ++k) {
            br[k] = s_r * rd_f32(tod + 0x70u + 4u * k);
            bm[k] = s_m * rd_f32(tod + 0x80u + 4u * k);
            br_plus_bm[k] = br[k] + bm[k];
        }
        float fog_w = rd_f32(tod + 0x98u);
        float g = rd_f32(tod + 0x9cu);
        float fog_dist = rd_f32(tod + 0xa0u);
        for (uint32_t k = 0; k < 3u; ++k) {
            inv_brbm[k] = br_plus_bm[k] != 0.0f ? 1.0f / br_plus_bm[k] : 0.0f;
            fog_c1[k] = br[k] * 0.059683103f;
            fog_c2[k] = bm[k] * 0.079577472f;
        }
        fog_c3[0] = (1.0f - g) * (1.0f - g);
        fog_c3[1] = 1.0f + g * g;
        fog_c3[2] = -2.0f * g;
        fog_c3[3] = fog_w;
        fog_val = fog_dist * 0.0003030303f;
    }

    uint32_t env = rd32(ENV_SETTINGS_PTR);
    float surf_refl =
        (env != 0u && env < GUEST_SIZE) ? rd_f32(env + 0x36a0u) * 1.5f * 1.1f : 0.0f;
    float t = rd_f32(WORLD_TIME_ADDR);
    float tex_anim[4] = {t * 0.05f, t * -0.025f, 0.0f, 0.0f};
    static const float car_shadow_col[4] = {0.5f, 0.5f, 0.5f, 1.0f};

    static int logged = 0;
    unsigned n_bright = 0, n_fog1 = 0, n_cw = 0;

    for (uint32_t i = 0; i < SHADER_LIST_COUNT; ++i) {
        uint32_t shader = rd32(SHADER_LIST_ADDR + 4u * i);
        if (!shader || shader >= GUEST_SIZE)
            continue;
        uint32_t fx = rd32(shader + SHADER_EFFECT_OFF);
        if (!fx || fx >= GUEST_SIZE || !rd32(fx))
            continue;

        struct NggShaderCache *sc = &s_ngg[i];
        if (sc->fx != fx)
            ngg_cache_shader(c, sc, fx);

        fx_set_float(c, fx, sc->h_brightness, 2.0f);
        fx_set_float(c, fx, sc->h_shadow_bias, 0.1f);
        fx_set_int(c, fx, sc->h_shadow_on, 1u);
        fx_set_int(c, fx, sc->h_car_shadow_on, 1u);
        fx_set_vec4(c, fx, sc->h_car_shadow_col, car_shadow_col);
        fx_set_float(c, fx, sc->h_sky_fog_pos, 1.0f);
        fx_set_float(c, fx, sc->h_surf_refl, surf_refl);
        fx_set_float(c, fx, sc->h_rain, 1.0f);
        fx_set_float(c, fx, sc->h_metallic, 3.5f);
        fx_set_vec4(c, fx, sc->h_tex_anim, tex_anim);
        fx_set_int(c, fx, sc->h_cw_mode, 7u);

        if (tod != 0u && tod < GUEST_SIZE) {
            fx_set_vec4(c, fx, sc->h_fog_br_bm, br_plus_bm);
            fx_set_vec4(c, fx, sc->h_fog_inv, inv_brbm);
            fx_set_float(c, fx, sc->h_fog_val, fog_val);
        }
        fx_set_vec4(c, fx, sc->h_fog_c1, fog_c1);
        fx_set_vec4(c, fx, sc->h_fog_c2, fog_c2);
        fx_set_vec4(c, fx, sc->h_fog_c3, fog_c3);

        if (!logged) {
            if (sc->h_brightness)
                ++n_bright;
            if (sc->h_fog_c1)
                ++n_fog1;
            if (sc->h_cw_mode)
                ++n_cw;
        }
    }

    if (!logged && (n_bright || n_fog1 || n_cw)) {
        logged = 1;
        fprintf(stderr,
                "[redux] NextGenShaderValues: brightness=%u fog_c1=%u cw_mode=%u shaders bound\n",
                n_bright, n_fog1, n_cw);
    }
}
