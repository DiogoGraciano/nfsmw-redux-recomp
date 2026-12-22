/* redux_xenon.c - native C implementation of NFSMW_XenonEffects.asi:
 * permanent XenonEffects.tpk loading, D3D9 dynamic VB / static IB particle
 * renderer, emittergroup/emitterdata spark & contrail spawning, parabolic
 * world-collision raycast + bounce physics, and [Elasticity] overrides. */
#include "redux_config.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void native_00508c30(X86 *c);
void native_006bd620(X86 *c);
void native_00503d00(X86 *c);
void native_00509b30(X86 *c);
void native_00750e20(X86 *c);
void native_00745f20(X86 *c);

#define GAME_FLOW_STATE       0x00925e90u
#define FRAME_COUNT_ADDR      0x00982b78u
#define IN_NIS_ADDR           0x009885c8u
#define MAIN_VIEW_PTR         0x00919650u
#define REDIR_FRAME_TIME      0x00a1e800u
#define IDENTITY_MAT_ADDR     0x008a3028u
#define SHADER_PARTICLE_UNSH  0x0093debcu /* slot 17: unshadowed */
#define SHADER_PARTICLE_SH    0x0093dec0u /* slot 18: shadowed */

#define FN_CREATE_RES_FILE    0x0065fd30u /* cdecl (path, 0, 0, 0, 0) */
#define FN_RES_BEGIN_LOADING  0x006616f0u /* thiscall (cb, param), ret 8 */
#define FN_SERVICE_RES_LOAD   0x006626b0u /* cdecl 0 args */
#define FN_GET_TEX_INFO       0x00503400u /* cdecl (hash, def, unloaded) */
#define FN_BSTRING_HASH       0x00460bf0u /* cdecl (str) */
#define FN_BNORMALIZE         0x00410220u /* cdecl (vec3*) -> len in ST0 */
#define FN_BRANDOM_INT        0x0045d9a0u /* cdecl (max, &seed) */
#define FN_BRANDOM_FLT        0x0045d9e0u /* cdecl (max, &seed) -> ST0 */
#define FN_BTRANSFORM_VEC     0x004fa510u /* cdecl (out, mat, vec) */
#define FN_ATTR_FIND_COLL     0x00455fd0u /* cdecl (classKey, collKey) */
#define FN_ATTR_INST_CTOR     0x00452380u /* thiscall (classKey, collKey, 0), ret 0xc */
#define FN_ATTR_INST_DTOR     0x0045a430u /* thiscall 0 args */
#define FN_ATTR_GET           0x004546c0u /* thiscall (outAttr, hash), ret 8 */
#define FN_ATTR_GET_LEN       0x00452d40u /* thiscall 0 args */
#define FN_ATTR_GET_PTR       0x00454810u /* thiscall (hash, idx), ret 8 */
#define FN_ATTR_REF_KEY       0x004560d0u /* thiscall 0 args */
#define FN_ATTR_SUB_LOOKUP    0x00456cb0u /* thiscall (out, ref, 0), ret 0xc */
#define FN_DEFAULT_DATA_AREA  0x006269b0u /* cdecl (size) */
#define FN_WCOLL_INFO_CTOR    0x004048c0u /* thiscall 0 args */
#define FN_WCOLL_CHECK        0x007854b0u /* thiscall (ray, outInfo, flags), ret 0xc */
#define FN_SET_SHADER_MATS    0x006c8000u /* cdecl (mat*, viewId) */
#define FN_SET_ACTIVE_TEX     0x006c68b0u /* cdecl (texInfo*, flags) */

#define CLASS_EMITTERGROUP    0x6f5943f1u
#define KEY_CONTRAIL          0x16afde7bu
#define ATTR_ZCONTRAIL        0xfe40e637u
#define ATTR_EMITTERS         0xb0d98a89u
#define ATTR_UV_U0            0x28638d89u
#define ATTR_UV_V0            0xd2603865u
#define ATTR_UV_U1            0xe2cc8106u

#define D3DUSAGE_WRITEONLY    0x0008u
#define D3DUSAGE_DYNAMIC      0x0200u
#define D3DLOCK_DISCARD       0x2000u
#define D3DFMT_INDEX16        0x0065u
#define D3DPOOL_DEFAULT       0u
#define D3DPOOL_MANAGED       1u
#define D3DPT_TRIANGLELIST    4u

#define MAX_XENON_EFFECTS_CAP 2048

typedef struct {
    float intensity;
    float vel[4];
    float mat[16];
    uint32_t emitter_group_coll;
    uint32_t owner_obj;
} NGEffect;

typedef struct {
    float pos[3];
    uint32_t color;
    float vel[3];
    float accel_z;
    float hit_normal[3];
    float lifetime;
    float next_event_t;
    float age;
    uint8_t elasticity_u8;
    uint8_t pad39[3];
    uint8_t flags; /* bit0=sprite/random-UV, bit1=pending hit, bit2=bounced */
    uint8_t extra[3];
    uint8_t width_u8;
    uint8_t length_u8;
    uint8_t rand_uv[2];
    uint8_t uv[4]; /* u0, v0, u1, v1 */
} NGParticle;

static uint32_t s_vb = 0u;
static uint32_t s_ib = 0u;
static uint32_t s_main_tex = 0u;
static uint32_t s_cached_dev = 0u;
static uint32_t s_max_particles = 0u;
static uint32_t s_active_quads = 0u;
static int s_pack_loaded = 0;

static float s_xenon_dt = 0.0f;
static uint32_t s_last_spark_frame = 0xffffffffu;
static uint32_t s_last_contrail_frame = 0xffffffffu;
static uint32_t s_rng_seed = 0xdeadbeefu;

static NGParticle *s_particles = NULL;
static uint32_t s_particle_cap = 0u;
static uint32_t s_particle_count = 0u;

static NGEffect *s_effects = NULL;
static int s_effect_cap = 0;
static int s_effect_count = 0;

static int xenon_enabled(const ReduxConfig *cfg) {
    return redux_flag_enabled(REDUX_FLAG_XENON_EFFECTS, cfg->xenon_contrails);
}

static uint32_t xenon_interval(float target_fps) {
    if (target_fps <= 0.0f)
        return 1u;
    float ft = redux_rd_f32(REDIR_FRAME_TIME);
    float sim_fps = (ft > 1e-4f && ft < 0.1f) ? (1.0f / ft) : 60.0f;
    float ratio = sim_fps / target_fps;
    int iv = (int)(ratio + 0.5f);
    return iv < 1 ? 1u : (uint32_t)iv;
}

static float lookup_elasticity(const ReduxConfig *cfg, uint32_t coll_key) {
    for (int i = 0; i < cfg->xenon_elasticity_count; ++i) {
        if (cfg->xenon_elasticity[i].hash == coll_key)
            return cfg->xenon_elasticity[i].value;
    }
    return 0.0f;
}

static float guest_rand_flt(X86 *c, float max_val) {
    if (max_val <= 0.0f)
        return 0.0f;
    s_rng_seed = s_rng_seed * 1664525u + 1013904223u;
    (void)c;
    return ((float)(s_rng_seed >> 8) * (1.0f / 16777216.0f)) * max_val;
}

static uint32_t guest_rand_int(uint32_t max_val) {
    if (max_val == 0u)
        return 0u;
    s_rng_seed = s_rng_seed * 1664525u + 1013904223u;
    return (s_rng_seed >> 8) % max_val;
}

static void release_xenon_buffers(X86 *c) {
    if (s_vb) {
        redux_com_call(c, s_vb, 0x08u, 0, NULL);
        s_vb = 0u;
    }
    if (s_ib) {
        redux_com_call(c, s_ib, 0x08u, 0, NULL);
        s_ib = 0u;
    }
    s_main_tex = 0u;
    s_cached_dev = 0u;
    s_active_quads = 0u;
}

static void ensure_buffers_allocated(const ReduxConfig *cfg) {
    uint32_t max_p = cfg->xenon_max_particles > 0 ? (uint32_t)cfg->xenon_max_particles : 10000u;
    if (max_p > 65532u)
        max_p = 65532u;
    if (!s_particles || s_particle_cap != max_p) {
        free(s_particles);
        s_particles = (NGParticle *)calloc(max_p, sizeof(NGParticle));
        s_particle_cap = s_particles ? max_p : 0u;
        s_particle_count = 0u;
    }
    int max_e = cfg->xenon_effect_list_size > 0 ? cfg->xenon_effect_list_size : 500;
    if (max_e > MAX_XENON_EFFECTS_CAP)
        max_e = MAX_XENON_EFFECTS_CAP;
    if (!s_effects || s_effect_cap != max_e) {
        free(s_effects);
        s_effects = (NGEffect *)calloc((size_t)max_e, sizeof(NGEffect));
        s_effect_cap = s_effects ? max_e : 0;
        s_effect_count = 0;
    }
}

void redux_xenon_apply_startup(void) {
    const ReduxConfig *cfg = redux_config_get();
    ensure_buffers_allocated(cfg);
    fprintf(stderr,
            "[redux] XenonEffects engine ready: Pack=%s MaxParticles=%u ListSize=%d "
            "Elasticity=%d Contrails=%d LimitC=%d LimitS=%d\n",
            cfg->xenon_texture_pack, s_particle_cap, s_effect_cap, cfg->xenon_elasticity_count,
            cfg->xenon_contrails, cfg->xenon_limit_contrail_rate, cfg->xenon_limit_spark_rate);
}

/* Permanent TPK load via CreateResourceFile (0x0065fd30) + BeginLoading + ServiceResourceLoading,
 * replacing the streaming pack loader call previously in redux_fixes.c. */
void redux_xenon_init_pack(X86 *c) {
    const ReduxConfig *cfg = redux_config_get();
    if (!cfg->xenon_texture_pack[0] || !redux_host_file_exists(cfg->xenon_texture_pack))
        return;
    ensure_buffers_allocated(cfg);
    redux_write_guest_cstr(SLOT_STR_SCRATCH, cfg->xenon_texture_pack, 128u);
    uint32_t cr_args[5] = {SLOT_STR_SCRATCH, 0u, 0u, 0u, 0u};
    uint32_t res = redux_call_cdecl(c, FN_CREATE_RES_FILE, 5, cr_args);
    if (res > 0x10000u && res < GUEST_SIZE) {
        uint32_t bl_args[2] = {0u, 0u};
        redux_call_thiscall(c, FN_RES_BEGIN_LOADING, res, 2, bl_args);
        redux_call_cdecl(c, FN_SERVICE_RES_LOAD, 0, NULL);
        s_pack_loaded = 1;
        fprintf(stderr, "[redux] XenonEffects: loaded permanent resource %s\n",
                cfg->xenon_texture_pack);
    }
}

static int ensure_xenon_d3d(X86 *c) {
    const ReduxConfig *cfg = redux_config_get();
    uint32_t dev = rd32(REDUX_D3D_DEVICE_PTR);
    if (dev <= 0x10000u || dev >= GUEST_SIZE)
        return 0;
    if (s_cached_dev != dev)
        release_xenon_buffers(c);
    ensure_buffers_allocated(cfg);
    if (!s_particles || s_particle_cap == 0u)
        return 0;

    uint32_t max_p = s_particle_cap;
    if (max_p > 16380u)
        max_p = 16380u; /* uint16 index limit: 4 verts/quad -> 65520 <= 65535 */

    if (!s_vb || !s_ib || s_max_particles != max_p) {
        release_xenon_buffers(c);
        uint32_t out_vb = SLOT_VEC_SCRATCH;
        uint32_t out_ib = SLOT_VEC_SCRATCH + 4u;
        wr32(out_vb, 0u);
        wr32(out_ib, 0u);

        uint32_t vb_args[6] = {(max_p + 3u) * 96u, D3DUSAGE_WRITEONLY | D3DUSAGE_DYNAMIC, 0u,
                               D3DPOOL_DEFAULT, out_vb, 0u};
        uint32_t hr_vb = redux_com_call(c, dev, 0x68u, 6, vb_args);
        uint32_t ib_args[6] = {max_p * 12u, D3DUSAGE_WRITEONLY, D3DFMT_INDEX16, D3DPOOL_MANAGED,
                               out_ib, 0u};
        uint32_t hr_ib = redux_com_call(c, dev, 0x6cu, 6, ib_args);
        s_vb = rd32(out_vb);
        s_ib = rd32(out_ib);
        if ((int32_t)hr_vb < 0 || (int32_t)hr_ib < 0 || !s_vb || !s_ib) {
            release_xenon_buffers(c);
            return 0;
        }

        uint32_t out_ptr = SLOT_VEC_SCRATCH + 8u;
        wr32(out_ptr, 0u);
        uint32_t lock_args[4] = {0u, 0u, out_ptr, 0u};
        if ((int32_t)redux_com_call(c, s_ib, 0x2cu, 4, lock_args) >= 0) {
            uint32_t mapped = rd32(out_ptr);
            if (mapped > 0x10000u && mapped + max_p * 12u < GUEST_SIZE) {
                for (uint32_t i = 0; i < max_p; ++i) {
                    uint16_t b = (uint16_t)(i * 4u);
                    uint32_t off = mapped + i * 12u;
                    wr16(off + 0u, b + 0u);
                    wr16(off + 2u, b + 1u);
                    wr16(off + 4u, b + 2u);
                    wr16(off + 6u, b + 0u);
                    wr16(off + 8u, b + 2u);
                    wr16(off + 10u, b + 3u);
                }
            }
            redux_com_call(c, s_ib, 0x30u, 0, NULL);
        }
        s_cached_dev = dev;
        s_max_particles = max_p;
    }

    if (!s_main_tex && s_pack_loaded) {
        redux_write_guest_cstr(SLOT_STR_SCRATCH, "MAIN", 16u);
        uint32_t h_args[1] = {SLOT_STR_SCRATCH};
        uint32_t h = redux_call_cdecl(c, FN_BSTRING_HASH, 1, h_args);
        uint32_t ti_args[3] = {h, 0u, 0u};
        s_main_tex = redux_call_cdecl(c, FN_GET_TEX_INFO, 3, ti_args);
    }
    return 1;
}

static void enqueue_ng_effect(uint32_t owner_obj, uint32_t coll_ptr, uint32_t mat_ptr,
                              uint32_t vel_ptr, float intensity) {
    if (!s_effects || s_effect_count >= s_effect_cap)
        return;
    if (coll_ptr <= 0x10000u || coll_ptr >= GUEST_SIZE)
        return;
    if (mat_ptr <= 0x10000u || mat_ptr + 0x40u >= GUEST_SIZE)
        return;
    if (vel_ptr <= 0x10000u || vel_ptr + 0x10u >= GUEST_SIZE)
        return;

    NGEffect *e = &s_effects[s_effect_count++];
    e->intensity = intensity;
    for (uint32_t k = 0; k < 4u; ++k)
        e->vel[k] = redux_rd_f32(vel_ptr + k * 4u);
    for (uint32_t k = 0; k < 16u; ++k)
        e->mat[k] = redux_rd_f32(IDENTITY_MAT_ADDR + k * 4u);
    e->mat[12] = redux_rd_f32(mat_ptr + 0x30u);
    e->mat[13] = redux_rd_f32(mat_ptr + 0x34u);
    e->mat[14] = redux_rd_f32(mat_ptr + 0x38u);
    e->mat[15] = redux_rd_f32(mat_ptr + 0x3cu);
    e->emitter_group_coll = coll_ptr;
    e->owner_obj = owner_obj;
}

static void world_collision_ray(X86 *c, NGParticle *p) {
    /* Reserve scratch buffer cleanly on guest stack below current ESP. */
    uint32_t esp_save = c->r[R_ESP];
    uint32_t buf = (esp_save - 0x140u) & ~0xfu;
    c->r[R_ESP] = buf;

    float t = p->lifetime;
    p->pos[2] += 0.15f;
    float p1x = p->pos[0];
    float p1y = -p->pos[1];
    float p1z = p->pos[2] + 0.15f;
    float p2x = p->pos[0] + p->vel[0] * t;
    float p2y = -(p->pos[1] + p->vel[1] * t);
    float p2z = p->pos[2] + p->vel[2] * t + p->accel_z * t * t;

    uint32_t ray = buf + 0x00u;     /* 32 B: from (vec4), to (vec4) */
    uint32_t info = buf + 0x20u;    /* 128 B: WCollisionInfo */
    uint32_t mgr = buf + 0xa0u;     /* 16 B: WCollisionMgr stub */

    /* Match 0x100033a4..0x1000347b physics (-y, z, x, 1) swizzle. */
    redux_wr_f32(ray + 0x00u, p1y);
    redux_wr_f32(ray + 0x04u, p1z);
    redux_wr_f32(ray + 0x08u, p1x);
    redux_wr_f32(ray + 0x0cu, 1.0f);
    redux_wr_f32(ray + 0x10u, p2y);
    redux_wr_f32(ray + 0x14u, p2z);
    redux_wr_f32(ray + 0x18u, p2x);
    redux_wr_f32(ray + 0x1cu, 1.0f);

    redux_call_thiscall(c, FN_WCOLL_INFO_CTOR, info, 0, NULL);
    wr32(mgr + 0x00u, 0u);
    wr32(mgr + 0x04u, 3u);
    uint32_t wargs[3] = {ray, info, 3u};
    uint32_t hit = redux_call_thiscall(c, FN_WCOLL_CHECK, mgr, 3, wargs);
    if (hit) {
        float hit_y = redux_rd_f32(info + 0x04u);
        float a = p->accel_z;
        float b = p->vel[2];
        float c_term = p->pos[2] - hit_y;
        float disc = b * b - 4.0f * a * c_term;
        float t_hit = 0.00005f;
        if (disc > 0.00005f && fabsf(a) > 1e-6f) {
            float sd = sqrtf(disc);
            float t1 = (-b + sd) / (2.0f * a);
            float t2 = (-b - sd) / (2.0f * a);
            t_hit = (t1 >= 0.00005f) ? t1 : t2;
        }
        if (t_hit > 0.00005f && t_hit <= p->lifetime) {
            p->next_event_t = t_hit;
            p->flags |= 2u;
            p->hit_normal[0] = redux_rd_f32(info + 0x18u);
            p->hit_normal[1] = -redux_rd_f32(info + 0x10u);
            p->hit_normal[2] = redux_rd_f32(info + 0x14u);
        }
    }

    c->r[R_ESP] = esp_save;
}

static void bounce_particle(X86 *c, NGParticle *p) {
    float t = p->next_event_t;
    p->pos[0] += p->vel[0] * t;
    p->pos[1] += p->vel[1] * t;
    p->pos[2] += p->vel[2] * t + p->accel_z * t * t;

    float vx = p->vel[0];
    float vy = p->vel[1];
    float vz = p->vel[2] + 2.0f * p->accel_z * t;
    float len = sqrtf(vx * vx + vy * vy + vz * vz);
    if (len > 1e-6f) {
        vx /= len;
        vy /= len;
        vz /= len;
    }

    float nx = p->hit_normal[0];
    float ny = p->hit_normal[1];
    float nz = p->hit_normal[2];
    float dot = vx * nx + vy * ny + vz * nz;
    float scale = len * ((float)p->elasticity_u8 * (1.0f / 255.0f));
    p->vel[0] = (vx - 2.0f * dot * nx) * scale;
    p->vel[1] = (vy - 2.0f * dot * ny) * scale;
    p->vel[2] = (vz - 2.0f * dot * nz) * scale;

    p->age = 0.0f;
    p->next_event_t = p->lifetime;
    p->flags = (uint8_t)((p->flags & 1u) | 4u);
    world_collision_ray(c, p);
}

static void advance_particles(X86 *c, float dt) {
    uint32_t write_idx = 0u;
    for (uint32_t i = 0; i < s_particle_count; ++i) {
        NGParticle *p = &s_particles[i];
        float next_age = p->age + dt;
        if (next_age <= p->next_event_t) {
            p->age = next_age;
            if (write_idx != i)
                s_particles[write_idx] = *p;
            ++write_idx;
        } else if ((p->flags & 2u) && (p->lifetime - next_age) > dt) {
            p->lifetime -= next_age;
            bounce_particle(c, p);
            if (write_idx != i)
                s_particles[write_idx] = *p;
            ++write_idx;
        }
    }
    s_particle_count = write_idx;
}

static void emit_from_emitter_data(X86 *c, const ReduxConfig *cfg, uint32_t ed_inst,
                                   uint32_t data_ptr, uint32_t uv_ptr, uint32_t coll_key,
                                   const NGEffect *eff, float dt, float intensity,
                                   int no_collide) {
    if (!s_particles || data_ptr <= 0x10000u || data_ptr + 0x98u >= GUEST_SIZE)
        return;

    float eff_int = intensity > 1.0f ? intensity : 1.0f;
    float base_n = redux_rd_f32(data_ptr + 0x8cu);
    float rate_f = redux_rd_f32(data_ptr + 0x70u);
    float emit_f = eff_int * base_n * (1.0f - rate_f * 100.0f);
    if (emit_f <= 0.00005f)
        return;

    /* Match NFSMW_XenonEffects.asi runtime behavior so uv[0..3] always come from uv_ptr. */
    uint8_t flags = 0u;
    uint8_t b_u0 = 0u, b_v0 = 0u, b_u1 = 0u;
    (void)ed_inst;

    uint32_t r = (uint32_t)(fminf(1.0f, fmaxf(0.0f, redux_rd_f32(data_ptr + 0x50u))) * 255.0f);
    uint32_t g = (uint32_t)(fminf(1.0f, fmaxf(0.0f, redux_rd_f32(data_ptr + 0x54u))) * 255.0f);
    uint32_t b = (uint32_t)(fminf(1.0f, fmaxf(0.0f, redux_rd_f32(data_ptr + 0x58u))) * 255.0f);
    uint32_t a = (uint32_t)(fminf(1.0f, fmaxf(0.0f, redux_rd_f32(data_ptr + 0x5cu))) * 255.0f);
    if (intensity != 1.0f) {
        float af = fminf(42.0f, fmaxf(0.0f, intensity * 42.0f));
        a = (uint32_t)af;
    }
    uint32_t color = (a << 24) | (r << 16) | (g << 8) | b;

    /* Unshifted guest EmitterData has len_b at +0x80; Elasticity comes only from INI. */
    float elas_f = lookup_elasticity(cfg, coll_key);
    uint8_t elas_u8 = (uint8_t)(int)fminf(255.0f, fmaxf(0.0f, elas_f));
    uint8_t width_u8 = (uint8_t)(int)fminf(255.0f, fmaxf(0.0f, redux_rd_f32(data_ptr + 0x78u)));

    float u0 = 0.0f, v0 = 0.0f, u1 = 255.0f, v1 = 255.0f;
    if (uv_ptr > 0x10000u && uv_ptr + 0x10u < GUEST_SIZE) {
        u0 = redux_rd_f32(uv_ptr + 0x00u);
        v0 = redux_rd_f32(uv_ptr + 0x04u);
        u1 = redux_rd_f32(uv_ptr + 0x08u);
        v1 = redux_rd_f32(uv_ptr + 0x0cu);
    }

    float dt_step = dt / emit_f;
    float age_acc = 0.0f;
    float remaining = emit_f;
    uint32_t max_p = s_max_particles ? s_max_particles : s_particle_cap;

    float ex_pos[3] = {redux_rd_f32(data_ptr + 0x00u), redux_rd_f32(data_ptr + 0x04u),
                       redux_rd_f32(data_ptr + 0x08u)};
    float sp_pos[3] = {redux_rd_f32(data_ptr + 0x20u), redux_rd_f32(data_ptr + 0x24u),
                       redux_rd_f32(data_ptr + 0x28u)};
    float sp_vel[3] = {redux_rd_f32(data_ptr + 0x10u), redux_rd_f32(data_ptr + 0x14u),
                       redux_rd_f32(data_ptr + 0x18u)};
    float mu_vel[3] = {redux_rd_f32(data_ptr + 0x30u), redux_rd_f32(data_ptr + 0x34u),
                       redux_rd_f32(data_ptr + 0x38u)};
    float lo_vel[3] = {redux_rd_f32(data_ptr + 0x40u), redux_rd_f32(data_ptr + 0x44u),
                       redux_rd_f32(data_ptr + 0x48u)};
    float grav_b = redux_rd_f32(data_ptr + 0x74u);
    float grav_v = redux_rd_f32(data_ptr + 0x7cu);
    float len_b = redux_rd_f32(data_ptr + 0x80u);
    float len_v = redux_rd_f32(data_ptr + 0x84u);
    float life_s = redux_rd_f32(data_ptr + 0x6cu) * (1.0f - redux_rd_f32(data_ptr + 0x88u));
    if (life_s <= 0.00005f)
        life_s = 0.25f;

    while (remaining > 0.00005f && s_particle_count < max_p) {
        remaining -= 1.0f;
        float streak = len_b + guest_rand_flt(c, len_v);
        if (streak <= 0.00005f)
            break;
        if (streak > 255.0f)
            streak = 255.0f;

        NGParticle *p = &s_particles[s_particle_count++];
        memset(p, 0, sizeof *p);
        p->color = color;
        p->flags = flags;
        p->elasticity_u8 = elas_u8;
        p->width_u8 = width_u8;
        p->lifetime = life_s;
        p->next_event_t = life_s;
        p->age = age_acc;
        p->accel_z = grav_b - grav_v + 2.0f * guest_rand_flt(c, grav_v);

        float rx = 1.0f - (2.0f * guest_rand_flt(c, sp_vel[0]) - sp_vel[0]);
        float ry = 1.0f - (2.0f * guest_rand_flt(c, sp_vel[1]) - sp_vel[1]);
        float rz = 1.0f - (2.0f * guest_rand_flt(c, sp_vel[2]) - sp_vel[2]);
        p->vel[0] = (lo_vel[0] + mu_vel[0] * eff->vel[0]) * rx;
        p->vel[1] = (lo_vel[1] + mu_vel[1] * eff->vel[1]) * ry;
        p->vel[2] = (lo_vel[2] + mu_vel[2] * eff->vel[2]) * rz;

        float lx = ex_pos[0] + guest_rand_flt(c, sp_pos[0]) - sp_pos[0] * 0.5f;
        float ly = ex_pos[1] + guest_rand_flt(c, sp_pos[1]) - sp_pos[1] * 0.5f;
        float lz = ex_pos[2] + guest_rand_flt(c, sp_pos[2]) - sp_pos[2] * 0.5f;
        float wx = eff->mat[0] * lx + eff->mat[4] * ly + eff->mat[8] * lz + eff->mat[12];
        float wy = eff->mat[1] * lx + eff->mat[5] * ly + eff->mat[9] * lz + eff->mat[13];
        float wz = eff->mat[2] * lx + eff->mat[6] * ly + eff->mat[10] * lz + eff->mat[14];
        p->pos[0] = wx + p->vel[0] * age_acc;
        p->pos[1] = wy + p->vel[1] * age_acc;
        p->pos[2] = wz + p->vel[2] * age_acc + p->accel_z * age_acc * age_acc;

        if (flags & 1u) {
            p->uv[0] = b_u0;
            p->uv[1] = (uint8_t)(int)fminf(255.0f, fmaxf(0.0f, v0));
            p->uv[2] = (uint8_t)(int)fminf(255.0f, fmaxf(0.0f, v1));
            p->length_u8 = (uint8_t)guest_rand_int(255u);
            p->rand_uv[0] = (uint8_t)guest_rand_int(255u);
            p->rand_uv[1] = (uint8_t)guest_rand_int(255u);
            p->extra[0] = b_v0;
            p->extra[1] = b_u0;
            p->extra[2] = b_u1;
        } else {
            p->uv[0] = (uint8_t)(int)fminf(255.0f, fmaxf(0.0f, u0));
            p->uv[1] = (uint8_t)(int)fminf(255.0f, fmaxf(0.0f, v0));
            p->uv[2] = (uint8_t)(int)fminf(255.0f, fmaxf(0.0f, u1));
            p->uv[3] = (uint8_t)(int)fminf(255.0f, fmaxf(0.0f, v1));
            p->length_u8 = (uint8_t)(int)fminf(255.0f, fmaxf(0.0f, streak));
        }

        if (!no_collide)
            world_collision_ray(c, p);
        age_acc += dt_step;
    }
}

static void update_ng_particles(X86 *c) {
    const ReduxConfig *cfg = redux_config_get();
    float dt = s_xenon_dt;
    s_xenon_dt = 0.0f;
    if (!s_particles || !s_effects)
        return;

    if (dt > 0.0f && s_particle_count > 0u)
        advance_particles(c, dt);

    uint32_t esp_save = c->r[R_ESP];
    uint32_t scratch = (esp_save - 0x100u) & ~0xfu;
    c->r[R_ESP] = scratch;
    uint32_t eg_inst = scratch + 0x00u;
    uint32_t attr_obj = scratch + 0x20u;
    uint32_t ed_inst = scratch + 0x40u;
    uint32_t uv_inst = scratch + 0x60u;

    for (int ei = 0; ei < s_effect_count; ++ei) {
        const NGEffect *eff = &s_effects[ei];
        if (eff->owner_obj != 0u) {
            if (eff->owner_obj <= 0x10000u || eff->owner_obj + 0x1cu >= GUEST_SIZE)
                continue;
            if (((rd32(eff->owner_obj + 0x18u) >> 4) & 1u) == 0u)
                continue;
        }
        for (uint32_t off = 0u; off < 20u; off += 4u)
            wr32(eg_inst + off, 0u);
        uint32_t ctor_args[3] = {eff->emitter_group_coll, 0u, 0u};
        redux_call_thiscall(c, FN_ATTR_INST_CTOR, eg_inst, 3, ctor_args);
        if (rd32(eg_inst + 0x04u) == 0u) {
            redux_call_thiscall(c, FN_ATTR_INST_DTOR, eg_inst, 0, NULL);
            continue;
        }
        uint32_t get_args[2] = {attr_obj, ATTR_EMITTERS};
        redux_call_thiscall(c, FN_ATTR_GET, eg_inst, 2, get_args);
        int cnt = (int)redux_call_thiscall(c, FN_ATTR_GET_LEN, attr_obj, 0, NULL);

        for (int i = 0; i < cnt; ++i) {
            uint32_t ptr_args[2] = {ATTR_EMITTERS, (uint32_t)i};
            uint32_t ref = redux_call_thiscall(c, FN_ATTR_GET_PTR, eg_inst, 2, ptr_args);
            if (!ref) {
                uint32_t d_args[1] = {0xcu};
                ref = redux_call_cdecl(c, FN_DEFAULT_DATA_AREA, 1, d_args);
            }
            if (!ref)
                continue;
            uint32_t em_coll = redux_call_thiscall(c, FN_ATTR_REF_KEY, ref, 0, NULL);
            if (em_coll <= 0x10000u || em_coll + 0x24u >= GUEST_SIZE)
                continue;
            for (uint32_t off = 0u; off < 20u; off += 4u)
                wr32(ed_inst + off, 0u);
            uint32_t ed_args[3] = {em_coll, 0u, 0u};
            redux_call_thiscall(c, FN_ATTR_INST_CTOR, ed_inst, 3, ed_args);
            uint32_t data_ptr = rd32(ed_inst + 0x08u);
            if (!data_ptr) {
                uint32_t d_args[1] = {0x98u};
                data_ptr = redux_call_cdecl(c, FN_DEFAULT_DATA_AREA, 1, d_args);
            }
            uint32_t coll_key = rd32(em_coll + 0x20u);
            int has_uv = 0;
            uint32_t uv_ptr = 0u;
            if (data_ptr > 0x10000u && data_ptr + 0x6cu < GUEST_SIZE) {
                for (uint32_t off = 0u; off < 20u; off += 4u)
                    wr32(uv_inst + off, 0u);
                uint32_t sub_args[3] = {data_ptr + 0x60u, 0u, 0u};
                redux_call_thiscall(c, FN_ATTR_SUB_LOOKUP, uv_inst, 3, sub_args);
                has_uv = 1;
                uv_ptr = rd32(uv_inst + 0x08u);
                if (!uv_ptr) {
                    uint32_t d_args[1] = {0x10u};
                    uv_ptr = redux_call_cdecl(c, FN_DEFAULT_DATA_AREA, 1, d_args);
                }
            }
            emit_from_emitter_data(c, cfg, ed_inst, data_ptr, uv_ptr, coll_key, eff,
                                   dt > 0.0f ? dt : (1.0f / 60.0f),
                                   eff->owner_obj == 0u ? eff->intensity : 1.0f,
                                   eff->owner_obj == 0u ? 1 : 0);
            if (has_uv)
                redux_call_thiscall(c, FN_ATTR_INST_DTOR, uv_inst, 0, NULL);
            redux_call_thiscall(c, FN_ATTR_INST_DTOR, ed_inst, 0, NULL);
        }
        redux_call_thiscall(c, FN_ATTR_INST_DTOR, eg_inst, 0, NULL);
    }
    s_effect_count = 0;
    c->r[R_ESP] = esp_save;

    s_active_quads = 0u;
    if (s_particle_count == 0u || !s_vb)
        return;

    uint32_t count = s_particle_count;
    if (count > s_max_particles)
        count = s_max_particles;
    uint32_t out_ptr = SLOT_VEC_SCRATCH;
    wr32(out_ptr, 0u);
    uint32_t lock_args[4] = {0u, count * 96u, out_ptr, D3DLOCK_DISCARD};
    if ((int32_t)redux_com_call(c, s_vb, 0x2cu, 4, lock_args) < 0)
        return;
    uint32_t mapped = rd32(out_ptr);
    if (mapped > 0x10000u && mapped + count * 96u < GUEST_SIZE) {
        static const float kInv2048 = 1.0f / 2048.0f;
        static const float kInv255 = 1.0f / 255.0f;
        for (uint32_t i = 0; i < count; ++i) {
            const NGParticle *p = &s_particles[i];
            float t0 = p->age;
            float t1 = t0 + (float)p->length_u8 * kInv2048;
            float w = (float)p->width_u8 * kInv2048;

            float x0 = p->pos[0] + p->vel[0] * t0;
            float y0 = p->pos[1] + p->vel[1] * t0;
            float z0 = p->pos[2] + p->vel[2] * t0 + p->accel_z * t0 * t0;
            float x1 = p->pos[0] + p->vel[0] * t1;
            float y1 = p->pos[1] + p->vel[1] * t1;
            float z1 = p->pos[2] + p->vel[2] * t1 + p->accel_z * t1 * t1;

            float u0 = (float)p->uv[0] * kInv255;
            float v0 = (float)p->uv[1] * kInv255;
            float u1 = (float)p->uv[2] * kInv255;
            float v1 = (float)p->uv[3] * kInv255;

            uint32_t q = mapped + i * 96u;
            /* v0 = P0 */
            redux_wr_f32(q + 0u, x0);
            redux_wr_f32(q + 4u, y0);
            redux_wr_f32(q + 8u, z0);
            wr32(q + 12u, p->color);
            redux_wr_f32(q + 16u, u0);
            redux_wr_f32(q + 20u, v0);
            /* v1 = P0 + (0,0,w) */
            redux_wr_f32(q + 24u, x0);
            redux_wr_f32(q + 28u, y0);
            redux_wr_f32(q + 32u, z0 + w);
            wr32(q + 36u, p->color);
            redux_wr_f32(q + 40u, u1);
            redux_wr_f32(q + 44u, v0);
            /* v2 = P1 + (0,0,w) */
            redux_wr_f32(q + 48u, x1);
            redux_wr_f32(q + 52u, y1);
            redux_wr_f32(q + 56u, z1 + w);
            wr32(q + 60u, p->color);
            redux_wr_f32(q + 64u, u1);
            redux_wr_f32(q + 68u, v1);
            /* v3 = P1 */
            redux_wr_f32(q + 72u, x1);
            redux_wr_f32(q + 76u, y1);
            redux_wr_f32(q + 80u, z1);
            wr32(q + 84u, p->color);
            redux_wr_f32(q + 88u, u0);
            redux_wr_f32(q + 92u, v1);
        }
        s_active_quads = count;
    }
    redux_com_call(c, s_vb, 0x30u, 0, NULL);
}

static void render_ng_particles(X86 *c, uint32_t view) {
    const ReduxConfig *cfg = redux_config_get();
    if (s_active_quads == 0u || s_particle_count == 0u || !s_vb || !s_ib)
        return;

    uint32_t dev = rd32(REDUX_D3D_DEVICE_PTR);
    if (dev <= 0x10000u || dev >= GUEST_SIZE)
        return;

    uint32_t prev_sh = rd32(REDUX_CURRENT_SHADER_PTR);
    uint32_t prev_fx =
        (prev_sh > 0x10000u && prev_sh + 0x4cu < GUEST_SIZE) ? rd32(prev_sh + 0x48u) : 0u;
    int switch_shader = (cfg->xenon_pass_shadow_map == 0);
    if (switch_shader) {
        uint32_t unsh = rd32(SHADER_PARTICLE_UNSH);
        if (unsh)
            wr32(REDUX_CURRENT_SHADER_PTR, unsh);
    }
    uint32_t sh = rd32(REDUX_CURRENT_SHADER_PTR);
    if (sh <= 0x10000u || sh + 0x4cu >= GUEST_SIZE) {
        wr32(REDUX_CURRENT_SHADER_PTR, prev_sh);
        return;
    }
    uint32_t fx = rd32(sh + 0x48u);
    if (fx <= 0x10000u || fx >= GUEST_SIZE) {
        wr32(REDUX_CURRENT_SHADER_PTR, prev_sh);
        return;
    }

    /* Avoid nested ID3DXEffect::Begin/End when PassShadowMap == 1 or same effect is active. */
    int do_begin = switch_shader && (fx != prev_fx);
    if (do_begin) {
        wr32(SLOT_VEC_SCRATCH, 0u);
        uint32_t b_args[2] = {SLOT_VEC_SCRATCH, 0u};
        redux_com_call(c, fx, 0xfcu, 2, b_args);
    }

    uint32_t sm_args[2] = {0x00987ab0u, rd32(view + 4u)};
    redux_call_cdecl(c, FN_SET_SHADER_MATS, 2, sm_args);

    uint32_t p_args[1] = {0u};
    redux_com_call(c, fx, 0x100u, 1, p_args);
    uint32_t rs_zw0[2] = {0x0eu, 0u};
    redux_com_call(c, dev, 0xe4u, 2, rs_zw0);

    uint32_t ss_args[4] = {0u, s_vb, 0u, 0x18u};
    redux_com_call(c, dev, 0x190u, 4, ss_args);
    uint32_t si_args[1] = {s_ib};
    redux_com_call(c, dev, 0x1a0u, 1, si_args);

    if (s_main_tex > 0x10000u && s_main_tex + 4u < GUEST_SIZE) {
        if (cfg->xenon_use_d3d_tex) {
            uint32_t plat = rd32(s_main_tex);
            if (plat > 0x10000u && plat + 0x1cu < GUEST_SIZE) {
                uint32_t d3d_tex = rd32(plat + 0x18u);
                if (d3d_tex) {
                    uint32_t st_args[2] = {0u, d3d_tex};
                    redux_com_call(c, dev, 0x104u, 2, st_args);
                }
            }
            static const uint32_t kStates[][2] = {
                {0x18u, 0xb0u}, /* ALPHAREF */
                {0x0fu, 0u},    /* ALPHATESTENABLE */
                {0x1bu, 1u},    /* ALPHABLENDENABLE */
                {0x19u, 5u},    /* ALPHAFUNC = GREATER */
                {0x13u, 5u},    /* SRCBLEND = SRCALPHA */
                {0x14u, 2u},    /* DESTBLEND = ONE */
                {0xa8u, 7u},    /* COLORWRITEENABLE = RGB */
            };
            for (size_t i = 0; i < sizeof(kStates) / sizeof(kStates[0]); ++i) {
                uint32_t rs[2] = {kStates[i][0], kStates[i][1]};
                redux_com_call(c, dev, 0xe4u, 2, rs);
            }
        } else {
            uint32_t at_args[2] = {s_main_tex, 0u};
            redux_call_cdecl(c, FN_SET_ACTIVE_TEX, 2, at_args);
        }
    }

    redux_com_call(c, fx, 0x104u, 0, NULL); /* CommitChanges */
    uint32_t dip_args[6] = {D3DPT_TRIANGLELIST, 0u, 0u, s_active_quads * 4u, 0u,
                            s_active_quads * 2u};
    redux_com_call(c, dev, 0x148u, 6, dip_args);

    uint32_t rs_zw1[2] = {0x0eu, 1u};
    redux_com_call(c, dev, 0xe4u, 2, rs_zw1);
    redux_com_call(c, fx, 0x108u, 0, NULL); /* EndPass */
    if (do_begin)
        redux_com_call(c, fx, 0x10cu, 0, NULL); /* End */
    wr32(REDUX_CURRENT_SHADER_PTR, prev_sh);
}

/* Patch #1: ParticleSystem::Update (0x00508c30, thiscall, ret 4) — capture dt. */
void native_00508c30(X86 *c) {
    float dt = redux_rd_f32(c->r[R_ESP] + 4u);
    fn_00508c30(c);
    s_xenon_dt = dt;
}

/* Patch #4: ReleaseRenderTargets (0x006bd620) — free dynamic VB/IB cleanly. */
void native_006bd620(X86 *c) {
    release_xenon_buffers(c);
    fn_006bd620(c);
}

/* Patch #6: ParticleSystem::Render (0x00503d00, thiscall, ret 4).
 * CRITICAL: gate on main view (0x00919650) so native_00750b10's mirror call
 * does not consume s_xenon_dt or render particles with mirror matrices. */
void native_00503d00(X86 *c) {
    uint32_t view = rd32(c->r[R_ESP] + 4u);
    fn_00503d00(c);

    const ReduxConfig *cfg = redux_config_get();
    if (!xenon_enabled(cfg) || view != MAIN_VIEW_PTR || rd32(GAME_FLOW_STATE) != 6u)
        return;
    if (!ensure_xenon_d3d(c))
        return;
    update_ng_particles(c);
    render_ng_particles(c, view);
}

/* Patch #7: EmitterGroup trigger (0x00509b30, thiscall, ret 8) — spawn sparks
 * from Attrib key 0xfe40e637 when the 3 entry guards allow execution. */
void native_00509b30(X86 *c) {
    uint32_t self = c->r[R_ECX];
    float dt = redux_rd_f32(c->r[R_ESP] + 8u);
    int will_run = 0;
    if (self > 0x10000u && self + 0x90u < GUEST_SIZE) {
        float zero = redux_rd_f32(0x00890968u);
        float hi = redux_rd_f32(self + 0x74u);
        float lo = redux_rd_f32(self + 0x70u);
        will_run = (dt > zero && dt < hi && dt >= lo);
    }

    fn_00509b30(c);

    const ReduxConfig *cfg = redux_config_get();
    if (!will_run || !xenon_enabled(cfg))
        return;
    uint32_t attrib_inst = rd32(self + 0x7cu);
    if (attrib_inst <= 0x10000u || attrib_inst >= GUEST_SIZE)
        return;

    uint32_t esp_save = c->r[R_ESP];
    uint32_t attr_obj = (esp_save - 0x40u) & ~0xfu;
    c->r[R_ESP] = attr_obj;

    uint32_t get_args[2] = {attr_obj, ATTR_ZCONTRAIL};
    redux_call_thiscall(c, FN_ATTR_GET, attrib_inst, 2, get_args);
    int count = (int)redux_call_thiscall(c, FN_ATTR_GET_LEN, attr_obj, 0, NULL);
    for (int i = 0; i < count; ++i) {
        uint32_t ptr_args[2] = {ATTR_ZCONTRAIL, (uint32_t)i};
        uint32_t ref = redux_call_thiscall(c, FN_ATTR_GET_PTR, attrib_inst, 2, ptr_args);
        if (!ref) {
            uint32_t d_args[1] = {0xcu};
            ref = redux_call_cdecl(c, FN_DEFAULT_DATA_AREA, 1, d_args);
        }
        uint32_t coll_ptr = ref ? redux_call_thiscall(c, FN_ATTR_REF_KEY, ref, 0, NULL) : 0u;
        if (coll_ptr <= 0x10000u || coll_ptr >= GUEST_SIZE)
            continue;
        if (cfg->xenon_limit_spark_rate) {
            uint32_t frame = rd32(FRAME_COUNT_ADDR);
            uint32_t iv = xenon_interval(cfg->xenon_spark_target_fps);
            if (s_last_spark_frame != 0xffffffffu &&
                (s_last_spark_frame + iv > frame || s_last_spark_frame == frame))
                continue;
            s_last_spark_frame = frame;
        }
        enqueue_ng_effect(rd32(self + 0x8cu), coll_ptr, self + 0x20u, self + 0x60u,
                          cfg->xenon_spark_intensity);
    }

    c->r[R_ESP] = esp_save;
}

/* Patch #8: CarRenderConn::Render (0x00750e20, thiscall, ret 4) — contrails. */
void native_00750e20(X86 *c) {
    uint32_t self = c->r[R_ECX];
    uint32_t view = rd32(c->r[R_ESP] + 4u);
    const ReduxConfig *cfg = redux_config_get();

    if (xenon_enabled(cfg) && cfg->xenon_contrails && self > 0x10000u &&
        self + 0x408u < GUEST_SIZE && view > 0x10000u && view + 0x48u < GUEST_SIZE &&
        rd8(self + 0x400u) != 0u && rd8(self + 0x60u) == 0u && rd32(self + 0x28u) == 3u) {
        uint32_t vmode = rd32(view + 8u);
        if (vmode == 1u || vmode == 2u) {
            uint32_t head = view + 0x44u;
            uint32_t node = rd32(head);
            uint32_t cam = (node != head && node != 0u) ? (node - 4u) : 0u;
            if (cam > 0x10000u && (redux_vcall(c, cam, 0x24u, 0, NULL) & 0xffu) != 0u) {
                uint32_t fc_args[2] = {CLASS_EMITTERGROUP, KEY_CONTRAIL};
                uint32_t coll_ptr = redux_call_cdecl(c, FN_ATTR_FIND_COLL, 2, fc_args);
                uint32_t vel_ptr = rd32(self + 0x38u);
                uint32_t mat_ptr = rd32(self + 0x34u);
                if (coll_ptr > 0x10000u && coll_ptr < GUEST_SIZE && vel_ptr > 0x10000u &&
                    mat_ptr > 0x10000u) {
                    float intensity = cfg->xenon_contrail_max_intensity;
                    if (!cfg->xenon_use_cg_style) {
                        float vx = redux_rd_f32(vel_ptr + 0u);
                        float vy = redux_rd_f32(vel_ptr + 4u);
                        float vz = redux_rd_f32(vel_ptr + 8u);
                        float spd = sqrtf(vx * vx + vy * vy + vz * vz);
                        float base = cfg->xenon_contrail_speed > 0.0f ? cfg->xenon_contrail_speed
                                                                      : 44.0f;
                        float t = (spd - base) / base;
                        float lerped = cfg->xenon_contrail_min_intensity +
                                       t * (cfg->xenon_contrail_max_intensity -
                                            cfg->xenon_contrail_min_intensity);
                        intensity = fminf(cfg->xenon_contrail_max_intensity, lerped);
                    }
                    int emit = 1;
                    if (cfg->xenon_limit_contrail_rate) {
                        uint32_t frame = rd32(FRAME_COUNT_ADDR);
                        uint32_t iv = xenon_interval(cfg->xenon_contrail_target_fps);
                        if (s_last_contrail_frame != 0xffffffffu &&
                            (s_last_contrail_frame + iv > frame || s_last_contrail_frame == frame))
                            emit = 0;
                        else
                            s_last_contrail_frame = frame;
                    }
                    if (emit)
                        enqueue_ng_effect(0u, coll_ptr, mat_ptr, vel_ptr, intensity);
                }
            }
        }
    }

    fn_00750e20(c);
}

/* Patch #9: CarRenderConn::Update (0x00745f20, thiscall, ret 8) — toggle
 * contrail active flag at CarRenderConn+0x400 / +0x404. */
void native_00745f20(X86 *c) {
    uint32_t self = c->r[R_ECX];
    uint32_t render_info = rd32(c->r[R_ESP] + 8u);
    fn_00745f20(c);

    const ReduxConfig *cfg = redux_config_get();
    if (self <= 0x10000u || self + 0x408u >= GUEST_SIZE)
        return;
    wr32(self + 0x400u, 0u);
    wr32(self + 0x404u, 0u);
    if (!xenon_enabled(cfg) || !cfg->xenon_contrails)
        return;
    if ((rd8(self + 0x3f8u) & 0x04u) == 0u)
        return;
    uint32_t vel_ptr = rd32(self + 0x38u);
    if (vel_ptr <= 0x10000u || vel_ptr + 12u >= GUEST_SIZE)
        return;
    float vx = redux_rd_f32(vel_ptr + 0u);
    float vy = redux_rd_f32(vel_ptr + 4u);
    float vz = redux_rd_f32(vel_ptr + 8u);
    float spd = sqrtf(vx * vx + vy * vy + vz * vz);
    uint8_t on = (spd >= cfg->xenon_contrail_speed) ? 1u : 0u;
    if (render_info > 0x10000u && render_info + 0x74u < GUEST_SIZE &&
        rd8(render_info + 0x71u) != 0u && cfg->xenon_use_cg_style)
        on = 1u;
    if (rd32(IN_NIS_ADDR) != 0u && !cfg->xenon_nis_contrails)
        on = 0u;
    wr8(self + 0x400u, on);
    wr32(self + 0x404u,
         (on && render_info > 0x10000u && render_info + 0x70u < GUEST_SIZE)
             ? rd32(render_info + 0x6cu)
             : 0u);
}
