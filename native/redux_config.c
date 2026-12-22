/* redux_config.c - unified INI loader for NFSMW Redux settings, UnlimiterData
 * tables, and shared guest/D3DX helpers. */
#include "redux_config.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <dirent.h>
#endif

static ReduxConfig g_cfg;
static ReduxCarIni g_car_inis[REDUX_MAX_CAR_INIS];
static int g_car_ini_cache_count = 0;

int redux_ieq(const char *a, const char *b) {
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
            return 0;
        ++a;
        ++b;
    }
    return *a == 0 && *b == 0;
}

/* Verified bStringHash (0x00460bf0): case-sensitive multiply-by-33. */
uint32_t redux_bstring_hash(const char *s) {
    uint32_t h = 0xffffffffu;
    if (!s)
        return h;
    while (*s)
        h = h * 33u + (uint8_t)*s++;
    return h;
}

/* Verified Attrib::StringHash32 (0x004519d0 -> 0x004517c0): Jenkins lookup2,
 * initval 0xabcdef00, returns 0 for NULL or empty strings. */
#define JENKINS_MIX(a, b, c)                                                                       \
    do {                                                                                           \
        (a) -= (b); (a) -= (c); (a) ^= ((c) >> 13);                                                \
        (b) -= (c); (b) -= (a); (b) ^= ((a) << 8);                                                 \
        (c) -= (a); (c) -= (b); (c) ^= ((b) >> 13);                                                \
        (a) -= (b); (a) -= (c); (a) ^= ((c) >> 12);                                                \
        (b) -= (c); (b) -= (a); (b) ^= ((a) << 16);                                                \
        (c) -= (a); (c) -= (b); (c) ^= ((b) >> 5);                                                 \
        (a) -= (b); (a) -= (c); (a) ^= ((c) >> 3);                                                 \
        (b) -= (c); (b) -= (a); (b) ^= ((a) << 10);                                                \
        (c) -= (a); (c) -= (b); (c) ^= ((b) >> 15);                                                \
    } while (0)

uint32_t redux_attrib_hash32(const char *s) {
    if (!s || !s[0])
        return 0u;
    const uint8_t *k = (const uint8_t *)s;
    uint32_t length = (uint32_t)strlen(s);
    uint32_t len = length;
    uint32_t a = 0x9e3779b9u;
    uint32_t b = 0x9e3779b9u;
    uint32_t c = 0xabcdef00u;

    while (len >= 12u) {
        a += (uint32_t)k[0] | ((uint32_t)k[1] << 8) | ((uint32_t)k[2] << 16) |
             ((uint32_t)k[3] << 24);
        b += (uint32_t)k[4] | ((uint32_t)k[5] << 8) | ((uint32_t)k[6] << 16) |
             ((uint32_t)k[7] << 24);
        c += (uint32_t)k[8] | ((uint32_t)k[9] << 8) | ((uint32_t)k[10] << 16) |
             ((uint32_t)k[11] << 24);
        JENKINS_MIX(a, b, c);
        k += 12;
        len -= 12u;
    }

    c += length;
    switch (len) {
    case 11: c += ((uint32_t)k[10] << 24); /* fall through */
    case 10: c += ((uint32_t)k[9] << 16);  /* fall through */
    case 9:  c += ((uint32_t)k[8] << 8);   /* fall through */
    case 8:  b += ((uint32_t)k[7] << 24);  /* fall through */
    case 7:  b += ((uint32_t)k[6] << 16);  /* fall through */
    case 6:  b += ((uint32_t)k[5] << 8);   /* fall through */
    case 5:  b += (uint32_t)k[4];          /* fall through */
    case 4:  a += ((uint32_t)k[3] << 24);  /* fall through */
    case 3:  a += ((uint32_t)k[2] << 16);  /* fall through */
    case 2:  a += ((uint32_t)k[1] << 8);   /* fall through */
    case 1:  a += (uint32_t)k[0];          /* fall through */
    default: break;
    }
    JENKINS_MIX(a, b, c);
    return c;
}
#undef JENKINS_MIX

void redux_write_guest_cstr(uint32_t addr, const char *s, size_t max_len) {
    size_t i = 0;
    for (; i + 1 < max_len && s[i]; ++i)
        wr8(addr + (uint32_t)i, (uint8_t)s[i]);
    wr8(addr + (uint32_t)i, 0);
}

void redux_read_guest_cstr(uint32_t addr, char *out, size_t max_len) {
    size_t i = 0;
    for (; i + 1 < max_len; ++i) {
        uint8_t ch = rd8(addr + (uint32_t)i);
        if (!ch)
            break;
        out[i] = (char)ch;
    }
    out[i] = 0;
}

float redux_rd_f32(uint32_t addr) {
    uint32_t bits = rd32(addr);
    float f = 0.0f;
    memcpy(&f, &bits, sizeof f);
    return f;
}

void redux_wr_f32(uint32_t addr, float v) {
    uint32_t bits = 0;
    memcpy(&bits, &v, sizeof bits);
    wr32(addr, bits);
}

uint32_t redux_f32_bits(float v) {
    uint32_t bits = 0;
    memcpy(&bits, &v, sizeof bits);
    return bits;
}

void redux_save_cpu(const X86 *c, ReduxCpuState *s) {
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

void redux_restore_cpu(X86 *c, const ReduxCpuState *s) {
    memcpy(c->r, s->r, sizeof s->r);
    c->eip = s->eip;
    c->eflags_cf = s->flags[0];
    c->eflags_zf = s->flags[1];
    c->eflags_sf = s->flags[2];
    c->eflags_of = s->flags[3];
    c->eflags_pf = s->flags[4];
    c->eflags_af = s->flags[5];
    c->eflags_df = s->flags[6];
}

void redux_call_cdecl4(X86 *c, uint32_t fn_addr, uint32_t ret_site, const char *path) {
    ReduxCpuState saved;
    redux_save_cpu(c, &saved);

    redux_write_guest_cstr(SLOT_STR_SCRATCH, path, 128u);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], 0u);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], 0u);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], 0u);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], SLOT_STR_SCRATCH);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], ret_site);

    recomp_call(c, fn_addr);
    redux_restore_cpu(c, &saved);
}

uint32_t redux_call_cdecl(X86 *c, uint32_t fn_addr, int argc, const uint32_t *args) {
    ReduxCpuState saved;
    redux_save_cpu(c, &saved);
    for (int i = argc - 1; i >= 0; --i) {
        c->r[R_ESP] -= 4u;
        wr32(c->r[R_ESP], args[i]);
    }
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);
    recomp_call(c, fn_addr);
    uint32_t res = c->r[R_EAX];
    redux_restore_cpu(c, &saved);
    return res;
}

uint32_t redux_call_thiscall(X86 *c, uint32_t fn_addr, uint32_t this_ptr, int argc,
                             const uint32_t *args) {
    ReduxCpuState saved;
    redux_save_cpu(c, &saved);
    c->r[R_ECX] = this_ptr;
    for (int i = argc - 1; i >= 0; --i) {
        c->r[R_ESP] -= 4u;
        wr32(c->r[R_ESP], args[i]);
    }
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);
    recomp_call(c, fn_addr);
    uint32_t res = c->r[R_EAX];
    redux_restore_cpu(c, &saved);
    return res;
}

uint32_t redux_vcall(X86 *c, uint32_t obj, uint32_t vt_off, int argc, const uint32_t *args) {
    if (obj <= 0x10000u || obj + 4u >= GUEST_SIZE)
        return 0u;
    uint32_t vt = rd32(obj);
    if (vt <= 0x10000u || vt + vt_off + 4u >= GUEST_SIZE)
        return 0u;
    uint32_t fn = rd32(vt + vt_off);
    if (!fn)
        return 0u;
    return redux_call_thiscall(c, fn, obj, argc, args);
}

/* __stdcall COM method call (IDirect3DDevice9, ID3DXEffect, VB/IB): pushes
 * args[argc-1..0], then `obj` as [ESP+4] (NOT in ECX). */
uint32_t redux_com_call(X86 *c, uint32_t obj, uint32_t vt_off, int argc, const uint32_t *args) {
    if (obj <= 0x10000u || obj + 4u >= GUEST_SIZE)
        return 0u;
    uint32_t vt = rd32(obj);
    if (vt <= 0x10000u || vt + vt_off + 4u >= GUEST_SIZE)
        return 0u;
    uint32_t fn = rd32(vt + vt_off);
    if (!fn)
        return 0u;
    ReduxCpuState saved;
    redux_save_cpu(c, &saved);
    for (int i = argc - 1; i >= 0; --i) {
        c->r[R_ESP] -= 4u;
        wr32(c->r[R_ESP], args[i]);
    }
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], obj);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);
    recomp_call(c, fn);
    uint32_t res = c->r[R_EAX];
    redux_restore_cpu(c, &saved);
    return res;
}

uint32_t redux_fx_get_param(X86 *c, uint32_t fx, uint32_t vt_off, const char *name) {
    if (!fx || fx >= GUEST_SIZE)
        return 0u;
    uint32_t vt = rd32(fx);
    if (!vt || vt >= GUEST_SIZE)
        return 0u;
    uint32_t fn = rd32(vt + vt_off);
    if (!fn)
        return 0u;

    ReduxCpuState saved;
    redux_save_cpu(c, &saved);

    redux_write_guest_cstr(SLOT_STR_SCRATCH, name, 128u);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], SLOT_STR_SCRATCH);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], 0u);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], fx);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);

    recomp_call(c, fn);
    uint32_t handle = c->r[R_EAX];

    redux_restore_cpu(c, &saved);
    return handle;
}

void redux_fx_set_int(X86 *c, uint32_t fx, uint32_t handle, uint32_t val) {
    if (!fx || fx >= GUEST_SIZE || !handle)
        return;
    uint32_t vt = rd32(fx);
    if (!vt || vt >= GUEST_SIZE)
        return;
    uint32_t fn = rd32(vt + FX_VT_SET_INT);
    if (!fn)
        return;

    ReduxCpuState saved;
    redux_save_cpu(c, &saved);

    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], val);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], handle);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], fx);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);

    recomp_call(c, fn);
    redux_restore_cpu(c, &saved);
}

void redux_fx_set_float(X86 *c, uint32_t fx, uint32_t handle, float val) {
    if (!fx || fx >= GUEST_SIZE || !handle)
        return;
    uint32_t vt = rd32(fx);
    if (!vt || vt >= GUEST_SIZE)
        return;
    uint32_t fn = rd32(vt + FX_VT_SET_FLOAT);
    if (!fn)
        return;

    ReduxCpuState saved;
    redux_save_cpu(c, &saved);

    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], redux_f32_bits(val));
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], handle);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], fx);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);

    recomp_call(c, fn);
    redux_restore_cpu(c, &saved);
}

void redux_fx_set_vec4(X86 *c, uint32_t fx, uint32_t handle, const float v[4]) {
    if (!fx || fx >= GUEST_SIZE || !handle)
        return;
    uint32_t vt = rd32(fx);
    if (!vt || vt >= GUEST_SIZE)
        return;
    uint32_t fn = rd32(vt + FX_VT_SET_VECTOR);
    if (!fn)
        return;

    ReduxCpuState saved;
    redux_save_cpu(c, &saved);

    for (uint32_t k = 0; k < 4u; ++k)
        wr32(SLOT_VEC_SCRATCH + 4u * k, redux_f32_bits(v[k]));
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], SLOT_VEC_SCRATCH);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], handle);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], fx);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);

    recomp_call(c, fn);
    redux_restore_cpu(c, &saved);
}

void redux_fx_set_texture(X86 *c, uint32_t fx, uint32_t handle, uint32_t tex_guest_ptr) {
    if (!fx || fx >= GUEST_SIZE || !handle || !tex_guest_ptr)
        return;
    uint32_t vt = rd32(fx);
    if (!vt || vt >= GUEST_SIZE)
        return;
    uint32_t fn = rd32(vt + FX_VT_SET_TEXTURE);
    if (!fn)
        return;

    ReduxCpuState saved;
    redux_save_cpu(c, &saved);

    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], tex_guest_ptr);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], handle);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], fx);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);

    recomp_call(c, fn);
    redux_restore_cpu(c, &saved);
}

int redux_flag_enabled(uint32_t bit, int ini_default) {
    uint32_t flags = rd32(SLOT_REDUX_FLAGS);
    if (flags & REDUX_FLAG_MOD_OVERRIDE)
        return (flags & bit) != 0u;
    return ini_default != 0;
}

int redux_path_join(char *out, size_t out_sz, const char *base, const char *rel) {
    if (!out || out_sz == 0 || !base || !rel)
        return 0;
    size_t bl = strlen(base);
    int need_sep = (bl > 0 && base[bl - 1] != '/' && base[bl - 1] != '\\');
    int n = snprintf(out, out_sz, "%s%s%s", base, need_sep ? "/" : "", rel);
    return n > 0 && (size_t)n < out_sz;
}

static int resolve_ci_rel_path(char *out, size_t out_sz, const char *base,
                               const char *rel_win_path) {
    if (!out || out_sz == 0 || !base || !base[0] || !rel_win_path || !rel_win_path[0])
        return 0;
    char rel[512];
    size_t i = 0;
    for (; i + 1u < sizeof rel && rel_win_path[i]; ++i)
        rel[i] = rel_win_path[i] == '\\' ? '/' : rel_win_path[i];
    rel[i] = '\0';

    /* Fast path: exact case match. */
    if (redux_path_join(out, out_sz, base, rel)) {
        FILE *f = fopen(out, "rb");
        if (f) {
            fclose(f);
            return 1;
        }
    }

#ifndef _WIN32
    char cur[1280];
    size_t bl = strlen(base);
    if (bl >= sizeof cur)
        return 0;
    memcpy(cur, base, bl + 1u);
    while (bl > 1u && (cur[bl - 1u] == '/' || cur[bl - 1u] == '\\'))
        cur[--bl] = '\0';

    const char *p = rel;
    while (*p) {
        while (*p == '/')
            ++p;
        if (!*p)
            break;
        const char *end = strchr(p, '/');
        size_t slen = end ? (size_t)(end - p) : strlen(p);
        char seg[256];
        if (slen == 0 || slen >= sizeof seg)
            return 0;
        memcpy(seg, p, slen);
        seg[slen] = '\0';

        DIR *d = opendir(cur);
        if (!d)
            return 0;
        char matched[256] = "";
        struct dirent *de;
        while ((de = readdir(d)) != NULL) {
            if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0)
                continue;
            if (redux_ieq(de->d_name, seg)) {
                size_t ml = strlen(de->d_name);
                if (ml < sizeof matched) {
                    memcpy(matched, de->d_name, ml + 1u);
                    break;
                }
            }
        }
        closedir(d);
        if (!matched[0])
            return 0;

        char next[1280];
        if (!redux_path_join(next, sizeof next, cur, matched))
            return 0;
        size_t nl = strlen(next);
        if (nl >= sizeof cur)
            return 0;
        memcpy(cur, next, nl + 1u);
        p = end ? end + 1 : p + slen;
    }

    FILE *f = fopen(cur, "rb");
    if (!f)
        return 0;
    fclose(f);
    size_t fl = strlen(cur);
    if (fl >= out_sz)
        return 0;
    memcpy(out, cur, fl + 1u);
    return 1;
#else
    return 0;
#endif
}

int redux_host_file_exists(const char *rel_win_path) {
    const char *base = recomp_game_dir();
    char full[1280];
    return resolve_ci_rel_path(full, sizeof full, base, rel_win_path);
}

/* ---- INI parser ---------------------------------------------------------- */

typedef void (*IniHandler)(const char *sec, const char *key, const char *val, void *ctx);

static char *trim_ws(char *s) {
    while (*s && isspace((unsigned char)*s))
        ++s;
    size_t len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1]))
        s[--len] = '\0';
    return s;
}

static void strip_inline_comment(char *s) {
    int in_q = 0;
    for (size_t i = 0; s[i]; ++i) {
        if (s[i] == '"') {
            in_q = !in_q;
            continue;
        }
        if (in_q)
            continue;
        if (s[i] == ';' || s[i] == '#') {
            s[i] = '\0';
            break;
        }
        if (s[i] == '/' && s[i + 1] == '/') {
            s[i] = '\0';
            break;
        }
        if (s[i] == '(' && i > 0 && isspace((unsigned char)s[i - 1])) {
            /* Handles NFSMWGraphicsSettings.ini "ToggleVisualTreatment = 86 (Default = 86 = V)" */
            s[i] = '\0';
            break;
        }
    }
}

static void unquote(char *s) {
    size_t len = strlen(s);
    if (len >= 2 && s[0] == '"' && s[len - 1] == '"') {
        memmove(s, s + 1, len - 2);
        s[len - 2] = '\0';
    }
}

static int parse_ini_file(const char *path, IniHandler fn, void *ctx) {
    FILE *f = fopen(path, "rb");
    if (!f)
        return 0;
    char line[512];
    char sec[96] = "";
    while (fgets(line, (int)sizeof line, f)) {
        char *p = line;
        /* Skip UTF-8 BOM if present on first line. */
        if ((unsigned char)p[0] == 0xef && (unsigned char)p[1] == 0xbb &&
            (unsigned char)p[2] == 0xbf)
            p += 3;
        strip_inline_comment(p);
        p = trim_ws(p);
        if (!*p)
            continue;
        if (p[0] == '[') {
            char *end = strchr(p + 1, ']');
            if (end) {
                *end = '\0';
                snprintf(sec, sizeof sec, "%s", trim_ws(p + 1));
            }
            continue;
        }
        char *eq = strchr(p, '=');
        if (!eq)
            continue;
        *eq = '\0';
        char *key = trim_ws(p);
        char *val = trim_ws(eq + 1);
        unquote(val);
        fn(sec, key, val, ctx);
    }
    fclose(f);
    return 1;
}

static int parse_int(const char *v) {
    return (int)strtol(v, NULL, 0);
}

static uint32_t parse_u32(const char *v) {
    return (uint32_t)strtoul(v, NULL, 0);
}

static float parse_f32(const char *v) {
    return (float)strtod(v, NULL);
}

static void copy_str(char *dst, size_t dst_sz, const char *src) {
    if (!dst_sz)
        return;
    size_t n = strlen(src);
    if (n >= dst_sz)
        n = dst_sz - 1;
    memcpy(dst, src, n);
    dst[n] = '\0';
}

/* ---- Per-file INI handlers ----------------------------------------------- */

static void on_wsf(const char *s, const char *k, const char *v, void *ctx) {
    ReduxConfig *c = (ReduxConfig *)ctx;
    if (redux_ieq(s, "MAIN")) {
        if (redux_ieq(k, "FMVWidescreenMode"))
            c->wsf_fmv_mode = parse_int(v);
    } else if (redux_ieq(s, "MISC")) {
        if (redux_ieq(k, "ImproveGamepadSupport"))
            c->wsf_improve_gamepad = parse_int(v);
        else if (redux_ieq(k, "LeftStickDeadzone"))
            c->wsf_left_stick_deadzone = parse_f32(v);
        else if (redux_ieq(k, "ForceHighSpecAudio"))
            c->wsf_force_high_spec_audio = parse_int(v);
    } else if (redux_ieq(s, "GRAPHICS")) {
        if (redux_ieq(k, "ShadowsRes"))
            c->wsf_shadows_res = parse_int(v);
        else if (redux_ieq(k, "ShadowsFix"))
            c->wsf_shadows_fix = parse_int(v);
        else if (redux_ieq(k, "ImproveShadowLOD"))
            c->wsf_improve_shadow_lod = parse_int(v);
        else if (redux_ieq(k, "AutoScaleShadowsRes"))
            c->wsf_auto_scale_shadows = parse_int(v);
        else if (redux_ieq(k, "RainDropletsScale"))
            c->wsf_rain_droplets_scale = parse_f32(v);
        else if (redux_ieq(k, "DisableMotionBlur"))
            c->wsf_disable_motion_blur = parse_int(v);
    } else if (redux_ieq(s, "NOSTrail")) {
        if (redux_ieq(k, "FixNOSTrailLength"))
            c->wsf_fix_nos_trail_len = parse_int(v);
        else if (redux_ieq(k, "CustomNOSTrailLength"))
            c->wsf_nos_trail_len = parse_f32(v);
        else if (redux_ieq(k, "FixNOSTrailPosition"))
            c->wsf_fix_nos_trail_pos = parse_int(v);
        else if (redux_ieq(k, "NOSTrailPositionScalar"))
            c->wsf_nos_trail_pos = parse_f32(v);
    }
}

static void on_unlimiter(const char *s, const char *k, const char *v, void *ctx) {
    ReduxConfig *c = (ReduxConfig *)ctx;
    if (redux_ieq(s, "Main")) {
        if (redux_ieq(k, "ReplacementModel"))
            c->unl_replacement_model = parse_int(v);
        else if (redux_ieq(k, "TrafficCarCount"))
            c->unl_traffic_car_count = parse_int(v);
        else if (redux_ieq(k, "EnableManufacturerHook"))
            c->unl_manufacturer_hook = parse_int(v);
        else if (redux_ieq(k, "EnableExtraCustomization"))
            c->unl_extra_customization = parse_int(v);
        else if (redux_ieq(k, "MyCarsBackroom"))
            c->unl_my_cars_backroom = parse_int(v);
        else if (redux_ieq(k, "EnableCopDestroyedStringHook"))
            c->unl_cop_destroyed_hook = parse_int(v);
        else if (redux_ieq(k, "EnableRandomPartsHook"))
            c->unl_random_parts_hook = parse_int(v);
        else if (redux_ieq(k, "EnableBonusCarsHook"))
            c->unl_bonus_cars_hook = parse_int(v);
    } else if (redux_ieq(s, "Fixes")) {
        if (redux_ieq(k, "DisappearingWheelsFix"))
            c->unl_disappearing_wheels_fix = parse_int(v);
        else if (redux_ieq(k, "SecondaryLogoFix"))
            c->unl_secondary_logo_fix = parse_int(v);
        else if (redux_ieq(k, "AddOnCopsDamageFix"))
            c->unl_addon_cops_damage_fix = parse_int(v);
        else if (redux_ieq(k, "ChallengeSeriesOpponentNameFix"))
            c->unl_cs_opponent_name_fix = parse_int(v);
        else if (redux_ieq(k, "PaintMenuFix"))
            c->unl_paint_menu_fix = parse_int(v);
        else if (redux_ieq(k, "FNGFix"))
            c->unl_fng_fix = parse_int(v);
    } else if (redux_ieq(s, "Misc")) {
        if (redux_ieq(k, "ExpandMemoryPools"))
            c->unl_expand_memory_pools = parse_int(v);
        else if (redux_ieq(k, "ForceStockPartsOnAddOnOpponents"))
            c->unl_force_stock_parts_ai = parse_int(v);
        else if (redux_ieq(k, "DisableTextureReplacement"))
            c->unl_disable_tex_replacement = parse_int(v);
    }
}

static void on_graphics(const char *s, const char *k, const char *v, void *ctx) {
    ReduxConfig *c = (ReduxConfig *)ctx;
    if (redux_ieq(s, "Main")) {
        if (redux_ieq(k, "OverrideGameSettings"))
            c->gfx_override_settings = parse_int(v);
        else if (redux_ieq(k, "OverrideVisualTreatment"))
            c->gfx_override_vt = parse_int(v);
        else if (redux_ieq(k, "OverrideOther"))
            c->gfx_override_other = parse_int(v);
    } else if (redux_ieq(s, "Hotkeys")) {
        if (redux_ieq(k, "ToggleVisualTreatment"))
            c->gfx_vk_toggle_vt = parse_int(v);
        else if (redux_ieq(k, "ReloadConfig"))
            c->gfx_vk_reload = parse_int(v);
    } else if (redux_ieq(s, "Graphics")) {
        if (redux_ieq(k, "TextureFiltering"))
            c->gfx_tex_filtering = parse_int(v);
        else if (redux_ieq(k, "VSync"))
            c->gfx_vsync = parse_int(v);
        else if (redux_ieq(k, "WorldLevelOfDetail"))
            c->gfx_world_lod = parse_int(v);
        else if (redux_ieq(k, "RoadReflectionDetail"))
            c->gfx_road_refl_detail = parse_int(v);
        else if (redux_ieq(k, "ShadowDetail"))
            c->gfx_shadow_detail = parse_int(v);
        else if (redux_ieq(k, "CarGeometryDetail"))
            c->gfx_car_geo_detail = parse_int(v);
        else if (redux_ieq(k, "CarReflectionDetail"))
            c->gfx_car_refl_detail = parse_int(v);
        else if (redux_ieq(k, "CarReflectionUpdateRate"))
            c->gfx_car_refl_update_rate = parse_int(v);
        else if (redux_ieq(k, "RainEffect"))
            c->gfx_rain_effect = parse_int(v);
        else if (redux_ieq(k, "OverBright"))
            c->gfx_overbright = parse_int(v);
        else if (redux_ieq(k, "VisualTreatment"))
            c->gfx_visual_treatment = parse_int(v);
    } else if (redux_ieq(s, "VisualTreatment")) {
        if (redux_ieq(k, "Red"))
            c->gfx_vt_red = parse_f32(v);
        else if (redux_ieq(k, "Green"))
            c->gfx_vt_green = parse_f32(v);
        else if (redux_ieq(k, "Blue"))
            c->gfx_vt_blue = parse_f32(v);
        else if (redux_ieq(k, "ColorBloomIntensity"))
            c->gfx_vt_color_bloom = parse_f32(v);
        else if (redux_ieq(k, "Saturation"))
            c->gfx_vt_saturation = parse_f32(v);
        else if (redux_ieq(k, "BlackBloomIntensity"))
            c->gfx_vt_black_bloom = parse_f32(v);
    } else if (redux_ieq(s, "Other")) {
        if (redux_ieq(k, "UnderCarShadowDarkness"))
            c->gfx_undercar_shadow_darkness = parse_f32(v);
    }
}

static void on_mb(const char *s, const char *k, const char *v, void *ctx) {
    ReduxConfig *c = (ReduxConfig *)ctx;
    (void)s;
    if (redux_ieq(k, "MotionBlurAmount"))
        c->mb_amount = parse_f32(v);
    else if (redux_ieq(k, "MotionBlurMinEffectiveSpeed"))
        c->mb_min_speed = parse_f32(v);
}

static void on_hd_refl(const char *s, const char *k, const char *v, void *ctx) {
    ReduxConfig *c = (ReduxConfig *)ctx;
    if (redux_ieq(s, "RESOLUTION")) {
        if (redux_ieq(k, "HDReflections"))
            c->refl_hd = parse_int(v);
        else if (redux_ieq(k, "OldGPUCompatibility"))
            c->refl_old_gpu = parse_int(v);
        else if (redux_ieq(k, "VehicleScale"))
            c->refl_vehicle_scale = parse_f32(v);
        else if (redux_ieq(k, "RoadScale"))
            c->refl_road_scale = parse_f32(v);
        else if (redux_ieq(k, "MirrorScale"))
            c->refl_mirror_scale = parse_f32(v);
    } else if (redux_ieq(s, "GENERAL")) {
        if (redux_ieq(k, "ImproveReflectionLOD"))
            c->refl_improve_lod = parse_int(v);
        else if (redux_ieq(k, "ForceEnableMirror"))
            c->refl_force_mirror = parse_int(v);
        else if (redux_ieq(k, "RestoreVisualTreatment"))
            c->refl_restore_vt = parse_int(v);
        else if (redux_ieq(k, "RestoreShaders"))
            c->refl_restore_shaders = parse_int(v);
        else if (redux_ieq(k, "RestoreShadows"))
            c->refl_restore_shadows = parse_int(v);
        else if (redux_ieq(k, "RestoreDetails"))
            c->refl_restore_details = parse_int(v);
        else if (redux_ieq(k, "RestoreBackfaceCulling"))
            c->refl_restore_bfc = parse_int(v);
        else if (redux_ieq(k, "RestoreWaterReflections"))
            c->refl_restore_water = parse_int(v);
        else if (redux_ieq(k, "RemoveLastGenEffects"))
            c->refl_remove_lastgen = parse_int(v);
        else if (redux_ieq(k, "OptimizeRenderDistance"))
            c->refl_optimize_dist = parse_int(v);
        else if (redux_ieq(k, "VehicleReflectionBrightness"))
            c->refl_vehicle_brightness = parse_f32(v);
    } else if (redux_ieq(s, "EXTRA")) {
        if (redux_ieq(k, "DisableBackFaceCulling"))
            c->refl_disable_bfc = parse_int(v);
    }
}

static void on_fe_shadows(const char *s, const char *k, const char *v, void *ctx) {
    ReduxConfig *c = (ReduxConfig *)ctx;
    (void)s;
    if (redux_ieq(k, "RenderWorldShadows"))
        c->fe_render_world_shadows = parse_int(v);
    else if (redux_ieq(k, "RenderCarShadows"))
        c->fe_render_car_shadows = parse_int(v);
    else if (redux_ieq(k, "DisableShadowsOnCars"))
        c->fe_disable_shadows_on_cars = parse_int(v);
    else if (redux_ieq(k, "RestoreShadows"))
        c->fe_restore_shadows = parse_int(v);
}

static void on_xenon(const char *s, const char *k, const char *v, void *ctx) {
    ReduxConfig *c = (ReduxConfig *)ctx;
    if (redux_ieq(s, "MAIN")) {
        if (redux_ieq(k, "TexturePack"))
            copy_str(c->xenon_texture_pack, sizeof c->xenon_texture_pack, v);
        else if (redux_ieq(k, "UseD3DDeviceTexture"))
            c->xenon_use_d3d_tex = parse_int(v);
        else if (redux_ieq(k, "Contrails"))
            c->xenon_contrails = parse_int(v);
        else if (redux_ieq(k, "NISContrails"))
            c->xenon_nis_contrails = parse_int(v);
        else if (redux_ieq(k, "PassShadowMap"))
            c->xenon_pass_shadow_map = parse_int(v);
        else if (redux_ieq(k, "UseCGStyle"))
            c->xenon_use_cg_style = parse_int(v);
        else if (redux_ieq(k, "ContrailSpeed"))
            c->xenon_contrail_speed = parse_f32(v);
        else if (redux_ieq(k, "LimitContrailRate"))
            c->xenon_limit_contrail_rate = parse_int(v);
        else if (redux_ieq(k, "LimitSparkRate"))
            c->xenon_limit_spark_rate = parse_int(v);
    } else if (redux_ieq(s, "Limits")) {
        if (redux_ieq(k, "ContrailTargetFPS"))
            c->xenon_contrail_target_fps = parse_f32(v);
        else if (redux_ieq(k, "SparkTargetFPS"))
            c->xenon_spark_target_fps = parse_f32(v);
        else if (redux_ieq(k, "ContrailMinIntensity"))
            c->xenon_contrail_min_intensity = parse_f32(v);
        else if (redux_ieq(k, "ContrailMaxIntensity"))
            c->xenon_contrail_max_intensity = parse_f32(v);
        else if (redux_ieq(k, "SparkIntensity"))
            c->xenon_spark_intensity = parse_f32(v);
        else if (redux_ieq(k, "MaxParticles"))
            c->xenon_max_particles = parse_int(v);
        else if (redux_ieq(k, "NGEffectListSize"))
            c->xenon_effect_list_size = parse_int(v);
    } else if (redux_ieq(s, "Elasticity")) {
        if (c->xenon_elasticity_count < REDUX_MAX_ELASTICITY && k[0]) {
            uint32_t h = 0u;
            if (k[0] == '0' && (k[1] == 'x' || k[1] == 'X') && k[2]) {
                char *end = NULL;
                unsigned long hv = strtoul(k, &end, 16);
                h = (end && *end == '\0') ? (uint32_t)hv : redux_attrib_hash32(k);
            } else {
                h = redux_attrib_hash32(k);
            }
            c->xenon_elasticity[c->xenon_elasticity_count].hash = h;
            c->xenon_elasticity[c->xenon_elasticity_count].value = parse_f32(v);
            c->xenon_elasticity_count++;
        }
    }
}

static void on_extra_options(const char *s, const char *k, const char *v, void *ctx) {
    ReduxConfig *c = (ReduxConfig *)ctx;
    if (redux_ieq(s, "Hotkeys")) {
        if (redux_ieq(k, "HeatLevelHack"))
            c->eo_vk_heat_hack = parse_int(v);
        else if (redux_ieq(k, "ChangeHeatLevel"))
            c->eo_vk_change_heat = parse_int(v);
        else if (redux_ieq(k, "ToggleCops"))
            c->eo_vk_toggle_cops = parse_int(v);
        else if (redux_ieq(k, "CopLights"))
            c->eo_vk_cop_lights = parse_int(v);
        else if (redux_ieq(k, "Headlights"))
            c->eo_vk_headlights = parse_int(v);
        else if (redux_ieq(k, "FreezeCar"))
            c->eo_vk_freeze_car = parse_int(v);
        else if (redux_ieq(k, "FreezeCamera"))
            c->eo_vk_freeze_cam = parse_int(v);
        else if (redux_ieq(k, "UnlockAllThings"))
            c->eo_vk_unlock_all = parse_int(v);
        else if (redux_ieq(k, "AutoDrive"))
            c->eo_vk_autodrive = parse_int(v);
    } else if (redux_ieq(s, "LapControllers")) {
        if (redux_ieq(k, "UnfreezeKO"))
            c->eo_unfreeze_ko = parse_int(v);
        else if (redux_ieq(k, "Minimum"))
            c->eo_lap_min = parse_int(v);
        else if (redux_ieq(k, "Maximum"))
            c->eo_lap_max = parse_int(v);
        else if (redux_ieq(k, "RandomRace"))
            c->eo_lap_random = parse_int(v);
    } else if (redux_ieq(s, "OpponentControllers")) {
        if (redux_ieq(k, "Minimum"))
            c->eo_opp_min = parse_int(v);
        else if (redux_ieq(k, "Maximum"))
            c->eo_opp_max = parse_int(v);
        else if (redux_ieq(k, "RandomRace"))
            c->eo_opp_random = parse_int(v);
    } else if (redux_ieq(s, "TrafficControllers")) {
        if (redux_ieq(k, "Low"))
            c->eo_traffic_low = parse_int(v);
        else if (redux_ieq(k, "Medium"))
            c->eo_traffic_med = parse_int(v);
        else if (redux_ieq(k, "High"))
            c->eo_traffic_high = parse_int(v);
    } else if (redux_ieq(s, "Menu")) {
        if (redux_ieq(k, "ShowSpecialVinyls"))
            c->eo_show_special_vinyls = parse_int(v);
        else if (redux_ieq(k, "CarSelectTireSteerAngle"))
            c->eo_car_select_steer_angle = parse_f32(v);
        else if (redux_ieq(k, "AllowLongerProfileNames"))
            c->eo_allow_longer_profile_names = parse_int(v);
        else if (redux_ieq(k, "ShowLanguageSelectScreen"))
            c->eo_show_lang_select = parse_int(v);
    } else if (redux_ieq(s, "Gameplay")) {
        if (redux_ieq(k, "UnlockAllThings"))
            c->eo_unlock_all = parse_int(v);
        else if (redux_ieq(k, "ForceBlackEdition"))
            c->eo_force_black_edition = parse_int(v);
        else if (redux_ieq(k, "UnlockBurgerKingChallenge"))
            c->eo_unlock_burger_king = parse_int(v);
        else if (redux_ieq(k, "NoRevLimiter"))
            c->eo_no_rev_limiter = parse_int(v);
        else if (redux_ieq(k, "PurchasedCarLimit"))
            c->eo_purchased_car_limit = parse_int(v);
        else if (redux_ieq(k, "GameSpeed"))
            c->eo_game_speed = parse_f32(v);
        else if (redux_ieq(k, "NosTrailRepeatCount"))
            c->eo_nos_trail_repeat = parse_int(v);
        else if (redux_ieq(k, "ShowPercentOn1LapRaces"))
            c->eo_show_percent_1lap = parse_int(v);
        else if (redux_ieq(k, "WorldMapAnywhere"))
            c->eo_world_map_anywhere = parse_int(v);
        else if (redux_ieq(k, "SkipTrackAnywhere"))
            c->eo_skip_track_anywhere = parse_int(v);
        else if (redux_ieq(k, "EnableMaxPerformanceOnShop"))
            c->eo_enable_max_perf_shop = parse_int(v);
        else if (redux_ieq(k, "BetterHandlingWithFlatTires"))
            c->eo_better_flat_tires = parse_int(v);
        else if (redux_ieq(k, "BetterRandomRaces"))
            c->eo_better_random_races = parse_int(v);
        else if (redux_ieq(k, "StartingCash"))
            c->eo_starting_cash = parse_int(v);
        else if (redux_ieq(k, "AwardedCash"))
            c->eo_awarded_cash = parse_int(v);
        else if (redux_ieq(k, "SBRechargeTime"))
            c->eo_sb_recharge_time = parse_f32(v);
        else if (redux_ieq(k, "SBRechargeSpeedLimit"))
            c->eo_sb_recharge_speed = parse_f32(v);
        else if (redux_ieq(k, "SBMassMultiplier"))
            c->eo_sb_mass_mult = parse_f32(v);
        else if (redux_ieq(k, "WorldAnimationSpeed"))
            c->eo_world_anim_speed = parse_f32(v);
    } else if (redux_ieq(s, "Pursuit")) {
        if (redux_ieq(k, "HeatLevelOverride"))
            c->eo_heat_override = parse_int(v);
        else if (redux_ieq(k, "MinimumHeatLevel"))
            c->eo_min_heat = parse_int(v);
        else if (redux_ieq(k, "MaximumHeatLevel"))
            c->eo_max_heat = parse_int(v);
        else if (redux_ieq(k, "ShowPursuitCops"))
            c->eo_show_pursuit_cops = parse_int(v);
        else if (redux_ieq(k, "ShowNonPursuitCops"))
            c->eo_show_non_pursuit_cops = parse_int(v);
        else if (redux_ieq(k, "SpeedingLimit"))
            c->eo_speeding_limit = parse_f32(v);
        else if (redux_ieq(k, "ExcessiveSpeedingLimit"))
            c->eo_excessive_speeding_limit = parse_f32(v);
        else if (redux_ieq(k, "RecklessDrivingLimit"))
            c->eo_reckless_driving_limit = parse_f32(v);
    } else if (redux_ieq(s, "Weather")) {
        if (redux_ieq(k, "AlwaysRain"))
            c->eo_always_rain = parse_int(v);
        else if (redux_ieq(k, "GeneralRainAmount"))
            c->eo_rain_amount = parse_f32(v);
        else if (redux_ieq(k, "RoadReflectionAmount"))
            c->eo_road_refl_amount = parse_f32(v);
        else if (redux_ieq(k, "RainSize"))
            c->eo_rain_size = parse_f32(v);
        else if (redux_ieq(k, "RainIntensity"))
            c->eo_rain_intensity = parse_f32(v);
        else if (redux_ieq(k, "RainCrossing"))
            c->eo_rain_crossing = parse_f32(v);
        else if (redux_ieq(k, "RainSpeed"))
            c->eo_rain_speed = parse_f32(v);
        else if (redux_ieq(k, "RainGravity"))
            c->eo_rain_gravity = parse_f32(v);
    } else if (redux_ieq(s, "Fixes")) {
        if (redux_ieq(k, "BustedNISFix"))
            c->eo_busted_nis_fix = parse_int(v);
        else if (redux_ieq(k, "ImmobileCollisionsFix"))
            c->eo_immobile_collisions_fix = parse_int(v);
        else if (redux_ieq(k, "HelicopterBountyFix"))
            c->eo_helicopter_bounty_fix = parse_int(v);
        else if (redux_ieq(k, "ZeroBountyFix"))
            c->eo_zero_bounty_fix = parse_int(v);
        else if (redux_ieq(k, "CarSkinFix"))
            c->eo_car_skin_fix = parse_int(v);
        else if (redux_ieq(k, "DDayFix"))
            c->eo_dday_fix = parse_int(v);
    } else if (redux_ieq(s, "Misc")) {
        if (redux_ieq(k, "SkipMovies"))
            c->eo_skip_movies = parse_int(v);
        else if (redux_ieq(k, "SkipNISs"))
            c->eo_skip_niss = parse_int(v);
        else if (redux_ieq(k, "EnableSound"))
            c->eo_enable_sound = parse_int(v);
        else if (redux_ieq(k, "EnableMusic"))
            c->eo_enable_music = parse_int(v);
        else if (redux_ieq(k, "ForceMaximumFSAALevel"))
            c->eo_force_max_fsaa = parse_int(v);
        else if (redux_ieq(k, "ForceCarLOD"))
            c->eo_force_car_lod = parse_int(v);
        else if (redux_ieq(k, "ForceTireLOD"))
            c->eo_force_tire_lod = parse_int(v);
    }
}

static int race_mode_index(const char *s) {
    static const char *const names[REDUX_RF_MODE_COUNT] = {
        "Sprint",    "Circuit",     "Drag",     "LapKnockout", "Tollbooth",
        "Speedtrap", "TokenPickup", "Cashgrab", "Challenge",
    };
    for (int i = 0; i < REDUX_RF_MODE_COUNT; ++i) {
        if (redux_ieq(s, names[i]))
            return i;
    }
    return -1;
}

static void on_race_fixes(const char *s, const char *k, const char *v, void *ctx) {
    ReduxConfig *c = (ReduxConfig *)ctx;
    if (redux_ieq(s, "Main")) {
        if (redux_ieq(k, "QuickRaceModeSelectMenuHook") || redux_ieq(k, "QuickRaceModeSelectHook"))
            c->rf_mode_select_hook = parse_int(v);
        else if (redux_ieq(k, "QuickRaceTrackOptionsHook"))
            c->rf_track_options_hook = parse_int(v);
        else if (redux_ieq(k, "ChallengeSeriesFixes"))
            c->rf_challenge_series_fixes = parse_int(v);
        else if (redux_ieq(k, "LANFixes"))
            c->rf_lan_fixes = parse_int(v);
        return;
    }
    if (redux_ieq(s, "Cashgrab") && redux_ieq(k, "ShowCashbagMessage")) {
        c->rf_show_cashbag_message = parse_int(v);
        return;
    }
    if (redux_ieq(s, "StartingPursuitCondition")) {
        if (redux_ieq(k, "Minimum"))
            c->rf_min_pursuit_cond = parse_int(v);
        else if (redux_ieq(k, "Maximum"))
            c->rf_max_pursuit_cond = parse_int(v);
        return;
    }
    int mode = race_mode_index(s);
    if (mode >= 0) {
        ReduxRaceModeCfg *m = &c->rf_modes[mode];
        if (redux_ieq(k, "ShowInMenu"))
            m->show_in_menu = parse_int(v);
        else if (redux_ieq(k, "CopDensity"))
            m->cop_density = parse_int(v);
        else if (redux_ieq(k, "NumOpponents"))
            m->num_opponents = parse_int(v);
        else if (redux_ieq(k, "TrafficLevel"))
            m->traffic_level = parse_int(v);
        else if (redux_ieq(k, "StartingPursuitCondition"))
            m->starting_pursuit_cond = parse_int(v);
    }
}

static void on_car_ini(const char *s, const char *k, const char *v, void *ctx) {
    ReduxCarIni *ci = (ReduxCarIni *)ctx;
    if (redux_ieq(s, "Main")) {
        if (redux_ieq(k, "ForceLODA"))
            ci->force_lod_a = parse_int(v);
        else if (redux_ieq(k, "EngineType"))
            ci->engine_type = parse_int(v);
    } else if (redux_ieq(s, "Parts")) {
        if (redux_ieq(k, "BodyKits"))
            ci->body_kits = parse_int(v);
        else if (redux_ieq(k, "Spoilers"))
            ci->spoilers = parse_int(v);
        else if (redux_ieq(k, "Rims"))
            ci->rims = parse_int(v);
        else if (redux_ieq(k, "Hoods"))
            ci->hoods = parse_int(v);
        else if (redux_ieq(k, "RoofScoops"))
            ci->roof_scoops = parse_int(v);
        else if (redux_ieq(k, "Interior"))
            ci->interior = parse_int(v);
        else if (redux_ieq(k, "Roof"))
            ci->roof = parse_int(v);
        else if (redux_ieq(k, "Brakes"))
            ci->brakes = parse_int(v);
        else if (redux_ieq(k, "Headlights"))
            ci->headlights = parse_int(v);
        else if (redux_ieq(k, "Taillights"))
            ci->taillights = parse_int(v);
        else if (redux_ieq(k, "Mirrors"))
            ci->mirrors = parse_int(v);
        else if (redux_ieq(k, "Attachments"))
            ci->attachments = parse_int(v);
    } else if (redux_ieq(s, "Visual")) {
        if (redux_ieq(k, "Paint"))
            ci->paint = parse_int(v);
        else if (redux_ieq(k, "Vinyls"))
            ci->vinyls = parse_int(v);
        else if (redux_ieq(k, "RimPaint"))
            ci->rim_paint = parse_int(v);
        else if (redux_ieq(k, "WindowTint"))
            ci->window_tint = parse_int(v);
        else if (redux_ieq(k, "Decals"))
            ci->decals = parse_int(v);
        else if (redux_ieq(k, "DecalsWindshield"))
            ci->decals_windshield = parse_int(v);
        else if (redux_ieq(k, "DecalsRearWindow"))
            ci->decals_rear_window = parse_int(v);
        else if (redux_ieq(k, "DecalsLeftDoor"))
            ci->decals_left_door = parse_int(v);
        else if (redux_ieq(k, "DecalsRightDoor"))
            ci->decals_right_door = parse_int(v);
        else if (redux_ieq(k, "DecalsLeftQuarter"))
            ci->decals_left_quarter = parse_int(v);
        else if (redux_ieq(k, "DecalsRightQuarter"))
            ci->decals_right_quarter = parse_int(v);
        else if (redux_ieq(k, "Numbers"))
            ci->numbers = parse_int(v);
        else if (redux_ieq(k, "CustomGauges"))
            ci->custom_gauges = parse_int(v);
        else if (redux_ieq(k, "Driver"))
            ci->driver = parse_int(v);
        else if (redux_ieq(k, "LicensePlate"))
            ci->license_plate = parse_int(v);
        else if (redux_ieq(k, "Tires"))
            ci->tires = parse_int(v);
    } else if (redux_ieq(s, "RandomParts")) {
        if (redux_ieq(k, "ForceCustomizationLevel"))
            ci->random_force_level = parse_int(v);
        else if (redux_ieq(k, "CustomRandomParts"))
            ci->custom_random_parts = parse_int(v);
        else if (redux_ieq(k, "BodyKits"))
            ci->rp_body_kits = parse_int(v);
        else if (redux_ieq(k, "Spoilers"))
            ci->rp_spoilers = parse_int(v);
        else if (redux_ieq(k, "Rims"))
            ci->rp_rims = parse_int(v);
        else if (redux_ieq(k, "Hoods"))
            ci->rp_hoods = parse_int(v);
        else if (redux_ieq(k, "RoofScoops"))
            ci->rp_roof_scoops = parse_int(v);
        else if (redux_ieq(k, "Interior"))
            ci->rp_interior = parse_int(v);
        else if (redux_ieq(k, "Roof"))
            ci->rp_roof = parse_int(v);
        else if (redux_ieq(k, "Brakes"))
            ci->rp_brakes = parse_int(v);
        else if (redux_ieq(k, "Headlights"))
            ci->rp_headlights = parse_int(v);
        else if (redux_ieq(k, "Taillights"))
            ci->rp_taillights = parse_int(v);
        else if (redux_ieq(k, "Mirrors"))
            ci->rp_mirrors = parse_int(v);
        else if (strncmp(k, "Attachment", 10) == 0 && k[10] >= '0' && k[10] <= '9' && !k[11])
            ci->rp_att[k[10] - '0'] = parse_int(v);
        else if (redux_ieq(k, "Paint"))
            ci->rp_paint = parse_int(v);
        else if (redux_ieq(k, "Vinyls"))
            ci->rp_vinyls = parse_int(v);
        else if (redux_ieq(k, "RimPaint"))
            ci->rp_rim_paint = parse_int(v);
        else if (redux_ieq(k, "WindowTint"))
            ci->rp_window_tint = parse_int(v);
        else if (strncmp(k, "DecalsWindshield", 16) == 0 && k[16] >= '1' && k[16] <= '8' && !k[17])
            ci->rp_decals_ws[k[16] - '1'] = parse_int(v);
        else if (strncmp(k, "DecalsRearWindow", 16) == 0 && k[16] >= '1' && k[16] <= '8' && !k[17])
            ci->rp_decals_rw[k[16] - '1'] = parse_int(v);
        else if (strncmp(k, "DecalsLeftDoor", 14) == 0 && k[14] >= '1' && k[14] <= '8' && !k[15])
            ci->rp_decals_ld[k[14] - '1'] = parse_int(v);
        else if (strncmp(k, "DecalsRightDoor", 15) == 0 && k[15] >= '1' && k[15] <= '8' && !k[16])
            ci->rp_decals_rd[k[15] - '1'] = parse_int(v);
        else if (strncmp(k, "DecalsLeftQuarter", 17) == 0 && k[17] >= '1' && k[17] <= '8' && !k[18])
            ci->rp_decals_lq[k[17] - '1'] = parse_int(v);
        else if (strncmp(k, "DecalsRightQuarter", 18) == 0 && k[18] >= '1' && k[18] <= '8' && !k[19])
            ci->rp_decals_rq[k[18] - '1'] = parse_int(v);
        else if (redux_ieq(k, "Driver"))
            ci->rp_driver = parse_int(v);
        else if (redux_ieq(k, "LicensePlate"))
            ci->rp_license_plate = parse_int(v);
        else if (redux_ieq(k, "Tires"))
            ci->rp_tires = parse_int(v);
    }
}

static void on_manufs(const char *s, const char *k, const char *v, void *ctx) {
    ReduxConfig *c = (ReduxConfig *)ctx;
    if (!redux_ieq(s, "Manufacturers") || c->manuf_count >= REDUX_MAX_MANUF)
        return;
    ReduxManufEntry *e = &c->manufs[c->manuf_count++];
    e->id = parse_int(k);
    copy_str(e->name, sizeof e->name, v);
}

static void on_cop_strs(const char *s, const char *k, const char *v, void *ctx) {
    ReduxConfig *c = (ReduxConfig *)ctx;
    if (s[0] != 'S' && s[0] != 's')
        return;
    if (redux_ieq(s, "CopDestroyedStrings"))
        return;
    int idx = parse_int(s + 6) - 1;
    if (idx < 0 || idx >= REDUX_MAX_COP_STR)
        return;
    if (idx + 1 > c->cop_str_count)
        c->cop_str_count = idx + 1;
    ReduxCopStrEntry *e = &c->cop_strs[idx];
    if (redux_ieq(k, "PVehicle")) {
        copy_str(e->pvehicle, sizeof e->pvehicle, v);
        e->pvehicle_hash = redux_attrib_hash32(v);
    } else if (redux_ieq(k, "String")) {
        copy_str(e->string_label, sizeof e->string_label, v);
    }
}

static void on_bonus_cars(const char *s, const char *k, const char *v, void *ctx) {
    ReduxConfig *c = (ReduxConfig *)ctx;
    if (redux_ieq(s, "BonusCars"))
        return;
    if (strncmp(s, "BonusCar", 8) != 0)
        return;
    int bonus_id = parse_int(s + 8);
    ReduxBonusCarEntry *e = NULL;
    for (int i = 0; i < c->bonus_car_count; ++i) {
        if (c->bonus_cars[i].bonus_id == bonus_id) {
            e = &c->bonus_cars[i];
            break;
        }
    }
    if (!e) {
        if (c->bonus_car_count >= REDUX_MAX_BONUS_CARS)
            return;
        e = &c->bonus_cars[c->bonus_car_count++];
        memset(e, 0, sizeof *e);
        e->bonus_id = bonus_id;
        e->car_record_id = 0xffffffffu;
        e->category = 0x000f0008u;
        e->blacklist = 15;
    }
    if (redux_ieq(k, "PresetName"))
        copy_str(e->preset, sizeof e->preset, v);
    else if (redux_ieq(k, "CarRecordID"))
        e->car_record_id = parse_u32(v);
    else if (redux_ieq(k, "Category"))
        e->category = parse_u32(v);
    else if (redux_ieq(k, "CEOnly"))
        e->ce_only = parse_int(v);
    else if (redux_ieq(k, "UnlockConditionType"))
        e->unlock_type = parse_int(v);
    else if (redux_ieq(k, "Blacklist"))
        e->blacklist = parse_int(v);
    else if (redux_ieq(k, "UnlockConditionString"))
        copy_str(e->unlock_string, sizeof e->unlock_string, v);
}

static void on_fng_fixes(const char *s, const char *k, const char *v, void *ctx) {
    ReduxConfig *c = (ReduxConfig *)ctx;
    if (redux_ieq(s, "FNGFixes") || strncmp(s, "FNG", 3) != 0)
        return;
    int idx = parse_int(s + 3) - 1;
    if (idx < 0 || idx >= REDUX_MAX_FNG_FIXES)
        return;
    if (idx + 1 > c->fng_fix_count)
        c->fng_fix_count = idx + 1;
    ReduxFngFixEntry *e = &c->fng_fixes[idx];
    if (redux_ieq(k, "FNGName"))
        copy_str(e->fng_name, sizeof e->fng_name, v);
    else if (redux_ieq(k, "ObjectPrefix"))
        copy_str(e->prefix, sizeof e->prefix, v);
    else if (redux_ieq(k, "NumberOfObjects"))
        e->count = parse_int(v);
    else if (strncmp(k, "Child", 5) == 0 && k[5] >= '1' && k[5] <= '9') {
        int cidx = parse_int(k + 5) - 1;
        if (cidx >= 0 && cidx < 16)
            copy_str(e->children[cidx], sizeof e->children[cidx], v);
    }
}

static void on_rim_brands(const char *s, const char *k, const char *v, void *ctx) {
    ReduxConfig *c = (ReduxConfig *)ctx;
    if (redux_ieq(s, "RimBrands") || strncmp(s, "Brand", 5) != 0)
        return;
    int idx = parse_int(s + 5);
    if (idx < 0 || idx >= REDUX_MAX_RIM_BRANDS)
        return;
    if (idx + 1 > c->rim_brand_count)
        c->rim_brand_count = idx + 1;
    ReduxRimBrandEntry *e = &c->rim_brands[idx];
    if (redux_ieq(k, "BrandName"))
        copy_str(e->brand, sizeof e->brand, v);
    else if (redux_ieq(k, "String"))
        copy_str(e->string_label, sizeof e->string_label, v);
    else if (redux_ieq(k, "Texture"))
        copy_str(e->texture, sizeof e->texture, v);
    else if (redux_ieq(k, "NoRimSize"))
        e->no_rim_size = parse_int(v);
}

static void set_defaults(ReduxConfig *c) {
    int prev_gen = c->generation;
    memset(c, 0, sizeof *c);
    c->generation = prev_gen + 1;

    c->wsf_fmv_mode = 2;
    c->wsf_improve_gamepad = 1;
    c->wsf_left_stick_deadzone = 10.0f;
    c->wsf_force_high_spec_audio = 1;
    c->wsf_shadows_res = 4096;
    c->wsf_shadows_fix = 1;
    c->wsf_improve_shadow_lod = 1;
    c->wsf_auto_scale_shadows = 1;
    c->wsf_rain_droplets_scale = 0.5f;
    c->wsf_fix_nos_trail_len = 1;
    c->wsf_nos_trail_len = 0.25f;
    c->wsf_fix_nos_trail_pos = 1;
    c->wsf_nos_trail_pos = 0.3f;

    c->unl_replacement_model = 1;
    c->unl_traffic_car_count = 10;
    c->unl_manufacturer_hook = 1;
    c->unl_extra_customization = 1;
    c->unl_my_cars_backroom = 1;
    c->unl_cop_destroyed_hook = 1;
    c->unl_random_parts_hook = 1;
    c->unl_bonus_cars_hook = 1;
    c->unl_disappearing_wheels_fix = 1;
    c->unl_secondary_logo_fix = 1;
    c->unl_addon_cops_damage_fix = 1;
    c->unl_cs_opponent_name_fix = 1;
    c->unl_paint_menu_fix = 1;
    c->unl_fng_fix = 1;
    c->unl_expand_memory_pools = 1;
    c->unl_force_stock_parts_ai = 1;

    c->gfx_override_vt = 1;
    c->gfx_override_other = 1;
    c->gfx_vk_toggle_vt = 86; /* 'V' */
    c->gfx_vk_reload = 135;   /* F24 */
    c->gfx_tex_filtering = 2;
    c->gfx_world_lod = 3;
    c->gfx_road_refl_detail = 3;
    c->gfx_shadow_detail = 2;
    c->gfx_car_geo_detail = 1;
    c->gfx_car_refl_detail = 1;
    c->gfx_car_refl_update_rate = 3;
    c->gfx_rain_effect = 1;
    c->gfx_vt_red = 0.75f;
    c->gfx_vt_green = 0.70f;
    c->gfx_vt_blue = 0.55f;
    c->gfx_vt_color_bloom = 0.80f;
    c->gfx_vt_saturation = 0.90f;
    c->gfx_vt_black_bloom = 0.70f;
    c->gfx_undercar_shadow_darkness = 90.0f;

    c->mb_amount = 0.5f;
    c->mb_min_speed = 25.0f;

    c->refl_hd = 1;
    c->refl_vehicle_scale = 1.0f;
    c->refl_road_scale = 1.0f;
    c->refl_mirror_scale = 1.0f;
    c->refl_improve_lod = 1;
    c->refl_force_mirror = 1;
    c->refl_restore_vt = 1;
    c->refl_restore_shaders = 1;
    c->refl_restore_details = 1;
    c->refl_restore_bfc = 1;
    c->refl_restore_water = 1;
    c->refl_remove_lastgen = 1;
    c->refl_optimize_dist = 1;
    c->refl_vehicle_brightness = 0.8f;
    c->refl_disable_bfc = 1;

    c->fe_render_world_shadows = 1;
    c->fe_render_car_shadows = 1;
    c->fe_disable_shadows_on_cars = 1;
    c->fe_restore_shadows = 1;

    copy_str(c->xenon_texture_pack, sizeof c->xenon_texture_pack, "GLOBAL\\XenonEffects.tpk");
    c->xenon_use_d3d_tex = 1;
    c->xenon_contrails = 1;
    c->xenon_contrail_speed = 44.0f;
    c->xenon_limit_contrail_rate = 1;
    c->xenon_limit_spark_rate = 1;
    c->xenon_contrail_target_fps = 30.0f;
    c->xenon_spark_target_fps = 60.0f;
    c->xenon_contrail_min_intensity = 0.1f;
    c->xenon_contrail_max_intensity = 0.75f;
    c->xenon_spark_intensity = 1.0f;
    c->xenon_max_particles = 10000;
    c->xenon_effect_list_size = 500;

    c->eo_vk_heat_hack = 118;
    c->eo_vk_change_heat = 33;
    c->eo_vk_toggle_cops = 145;
    c->eo_vk_cop_lights = 79;
    c->eo_vk_headlights = 72;
    c->eo_vk_freeze_car = 115;
    c->eo_vk_freeze_cam = 19;
    c->eo_vk_unlock_all = 116;
    c->eo_vk_autodrive = 117;
    c->eo_force_black_edition = 1;
    c->eo_unlock_burger_king = 1;
    c->eo_no_rev_limiter = 1;
    c->eo_purchased_car_limit = 25;
    c->eo_force_car_lod = -1;
    c->eo_force_tire_lod = -1;
    c->eo_show_special_vinyls = 1;
    c->eo_sb_recharge_time = 25.0f;
    c->eo_sb_recharge_speed = 100.0f;
    c->eo_sb_mass_mult = 2.0f;
    c->eo_world_anim_speed = 45.0f;
    c->eo_car_select_steer_angle = 21.6723f;
    c->eo_rain_amount = 1.0f;
    c->eo_road_refl_amount = 1.0f;
    c->eo_rain_size = 0.01f;
    c->eo_rain_intensity = 0.45f;
    c->eo_rain_crossing = 0.02f;
    c->eo_rain_speed = 0.03f;
    c->eo_rain_gravity = 0.35f;
    c->eo_heat_override = 1;
    c->eo_min_heat = 1;
    c->eo_max_heat = 10;
    c->eo_game_speed = 1.0f;
    c->eo_nos_trail_repeat = 8;
    c->eo_show_pursuit_cops = 1;
    c->eo_show_non_pursuit_cops = 1;
    c->eo_speeding_limit = 67.0f;
    c->eo_excessive_speeding_limit = 80.5f;
    c->eo_reckless_driving_limit = 89.4f;
    c->eo_enable_sound = 1;
    c->eo_enable_music = 1;
    c->eo_force_max_fsaa = -1;
    c->eo_allow_longer_profile_names = 1;
    c->eo_world_map_anywhere = 1;
    c->eo_skip_track_anywhere = 1;
    c->eo_show_percent_1lap = 1;
    c->eo_unfreeze_ko = 1;
    c->eo_busted_nis_fix = 1;
    c->eo_immobile_collisions_fix = 1;
    c->eo_enable_max_perf_shop = 1;
    c->eo_better_flat_tires = 2;
    c->eo_better_random_races = 1;
    c->eo_starting_cash = 1;
    c->eo_awarded_cash = 10000;
    c->eo_lap_min = 0;
    c->eo_lap_max = 127;
    c->eo_lap_random = 127;
    c->eo_opp_min = 0;
    c->eo_opp_max = 6;
    c->eo_opp_random = 6;
    c->eo_traffic_low = 10;
    c->eo_traffic_med = 30;
    c->eo_traffic_high = 50;
    c->eo_helicopter_bounty_fix = 1;
    c->eo_zero_bounty_fix = 1;
    c->eo_car_skin_fix = 1;
    c->eo_dday_fix = 1;
    c->eo_show_lang_select = 1;

    c->rf_mode_select_hook = 1;
    c->rf_track_options_hook = 1;
    c->rf_challenge_series_fixes = 1;
    c->rf_lan_fixes = 1;
    c->rf_show_cashbag_message = 1;
    c->rf_min_pursuit_cond = 1;
    c->rf_max_pursuit_cond = 5;
    for (int i = 0; i < REDUX_RF_MODE_COUNT; ++i) {
        c->rf_modes[i].show_in_menu = (i <= 5) ? 1 : 0;
        c->rf_modes[i].cop_density = (i <= 7) ? 1 : 0;
        c->rf_modes[i].num_opponents = (i == 4) ? 1 : 0;
        c->rf_modes[i].traffic_level = 0;
        c->rf_modes[i].starting_pursuit_cond = 0;
    }

    c->general_car_ini.valid = 1;
    c->general_car_ini.engine_type = -1;
    c->general_car_ini.body_kits = 1;
    c->general_car_ini.spoilers = 1;
    c->general_car_ini.rims = 1;
    c->general_car_ini.hoods = 1;
    c->general_car_ini.roof_scoops = 1;
    c->general_car_ini.paint = 1;
    c->general_car_ini.vinyls = 1;
    c->general_car_ini.rim_paint = 1;
    c->general_car_ini.window_tint = 1;
    c->general_car_ini.decals = 1;
    c->general_car_ini.decals_windshield = 1;
    c->general_car_ini.decals_rear_window = 1;
    c->general_car_ini.decals_left_door = 1;
    c->general_car_ini.decals_right_door = 1;
    c->general_car_ini.decals_left_quarter = 1;
    c->general_car_ini.decals_right_quarter = 1;
    c->general_car_ini.numbers = 1;
    c->general_car_ini.custom_gauges = 1;
    c->general_car_ini.license_plate = 1;
    c->general_car_ini.random_force_level = -2;
    c->general_car_ini.rp_body_kits = 1;
    c->general_car_ini.rp_spoilers = 1;
    c->general_car_ini.rp_rims = 1;
    c->general_car_ini.rp_hoods = 1;
    c->general_car_ini.rp_roof_scoops = 1;
    c->general_car_ini.rp_paint = 1;
    c->general_car_ini.rp_vinyls = 1;
    c->general_car_ini.rp_rim_paint = 1;
    c->general_car_ini.rp_window_tint = 1;
}

void redux_config_reload(void) {
    set_defaults(&g_cfg);
    const char *base = recomp_game_dir();
    if (!base || !base[0]) {
        g_cfg.loaded = 1;
        return;
    }

    char path[1024];
    int n_inis = 0;
    const struct {
        const char *rel;
        IniHandler fn;
    } files[] = {
        {"scripts/NFSMostWanted.WidescreenFix.ini", on_wsf},
        {"scripts/NFSMWUnlimiterSettings.ini", on_unlimiter},
        {"scripts/NFSMWGraphicsSettings.ini", on_graphics},
        {"scripts/NFSMWMotionBlurControllerSettings.ini", on_mb},
        {"scripts/NFSMWHDReflections.ini", on_hd_refl},
        {"scripts/NFSMWFEShadows.ini", on_fe_shadows},
        {"scripts/NFSMW_XenonEffects.ini", on_xenon},
        {"scripts/NFSMWExtraOptionsSettings.ini", on_extra_options},
        {"scripts/NFSMWRaceFixesSettings.ini", on_race_fixes},
        {"scripts/UnlimiterData/_CarManufacturers.ini", on_manufs},
        {"scripts/UnlimiterData/_CopDestroyedStrings.ini", on_cop_strs},
        {"scripts/UnlimiterData/_BonusCars.ini", on_bonus_cars},
        {"scripts/UnlimiterData/_FNGFixes.ini", on_fng_fixes},
        {"scripts/UnlimiterData/_RimBrands.ini", on_rim_brands},
    };
    g_car_ini_cache_count = 0;
    for (size_t i = 0; i < sizeof(files) / sizeof(files[0]); ++i) {
        if (resolve_ci_rel_path(path, sizeof path, base, files[i].rel) &&
            parse_ini_file(path, files[i].fn, &g_cfg))
            ++n_inis;
    }
    if (resolve_ci_rel_path(path, sizeof path, base, "scripts/UnlimiterData/_General.ini") &&
        parse_ini_file(path, on_car_ini, &g_cfg.general_car_ini))
        ++n_inis;
    g_cfg.loaded = 1;
    fprintf(stderr,
            "[redux] config loaded (%d files): ShadowsRes=%d MB=%.2f/%.1f VT=(%.2f,%.2f,%.2f) "
            "Manufs=%d CopStr=%d Bonus=%d FNG=%d Rims=%d\n",
            n_inis, g_cfg.wsf_shadows_res, g_cfg.mb_amount, g_cfg.mb_min_speed, g_cfg.gfx_vt_red,
            g_cfg.gfx_vt_green, g_cfg.gfx_vt_blue, g_cfg.manuf_count, g_cfg.cop_str_count,
            g_cfg.bonus_car_count, g_cfg.fng_fix_count, g_cfg.rim_brand_count);
}

const ReduxCarIni *redux_get_car_ini(const char *car_name) {
    const ReduxConfig *cfg = redux_config_get();
    if (!car_name || !car_name[0])
        return &cfg->general_car_ini;
    for (int i = 0; i < g_car_ini_cache_count; ++i) {
        if (redux_ieq(g_car_inis[i].car_name, car_name))
            return &g_car_inis[i];
    }
    if (g_car_ini_cache_count >= REDUX_MAX_CAR_INIS)
        return &cfg->general_car_ini;
    ReduxCarIni *ci = &g_car_inis[g_car_ini_cache_count++];
    *ci = cfg->general_car_ini;
    copy_str(ci->car_name, sizeof ci->car_name, car_name);
    const char *base = recomp_game_dir();
    if (base && base[0]) {
        char rel[96], full[1280];
        snprintf(rel, sizeof rel, "scripts/UnlimiterData/%s.ini", car_name);
        if (resolve_ci_rel_path(full, sizeof full, base, rel))
            parse_ini_file(full, on_car_ini, ci);
    }
    return ci;
}

const ReduxConfig *redux_config_get(void) {
    if (!g_cfg.loaded)
        redux_config_reload();
    return &g_cfg;
}
