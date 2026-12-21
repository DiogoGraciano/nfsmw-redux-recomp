/* redux_fixes.c - native C replacements for core NFSMW Redux safety hooks,
 * Car Type Unlimiter, SpeedReflect streaming packs (WHEELS/UNIVERSAL +
 * XenonEffects / gamepad icon TPKs), and HDContentSupport fonts. */
#include "redux_config.h"

#include <stdio.h>
#include <string.h>

void native_00501640(X86 *c);
void native_00756a90(X86 *c);
void native_00503380(X86 *c);
void native_00585d60(X86 *c);
void native_006d1260(X86 *c);

#define CAR_TYPE_INFO_ARRAY_PTR 0x009b09d8u
#define CAR_TYPE_INFO_STRIDE    0xd0u
#define CAR_TYPE_INFO_USAGE_OFF 0x94u
#define VANILLA_CAR_COUNT       84u
#define MAX_REASONABLE_CARS     1024u

#define FN_LOAD_STREAM_TEX   0x00507dc0u /* cdecl (char *path, cb, param, flags) */
#define FN_LOAD_STREAM_SOLID 0x00507700u /* cdecl (char *path, cb, param, flags) */
#define STREAM_PACKS_RET     0x006649f2u /* return site right after vanilla packs */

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
        if (redux_ieq(name, vanilla[i]))
            return 1;
    }
    return 0;
}

static int host_file_exists(const char *rel_win_path) {
    const char *base = recomp_game_dir();
    if (!base || !base[0])
        return 0;
    char rel[256], full[1280];
    size_t i = 0;
    for (; i + 1u < sizeof rel && rel_win_path[i]; ++i)
        rel[i] = rel_win_path[i] == '\\' ? '/' : rel_win_path[i];
    rel[i] = '\0';
    if (!redux_path_join(full, sizeof full, base, rel))
        return 0;
    FILE *f = fopen(full, "rb");
    if (!f)
        return 0;
    fclose(f);
    return 1;
}

static void try_load_extra_tpk(X86 *c, const char *win_path, const char *label) {
    if (!host_file_exists(win_path))
        return;
    redux_call_cdecl4(c, FN_LOAD_STREAM_TEX, STREAM_PACKS_RET, win_path);
    fprintf(stderr, "[redux] %s: registered %s\n", label, win_path);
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

/* SpeedReflect + Redux startup initialization hook (right after vanilla packs
 * are registered at 0x006649f2). */
void native_00503380(X86 *c) {
    uint32_t ret = rd32(c->r[R_ESP]);
    if (ret == STREAM_PACKS_RET) {
        redux_config_reload();
        const ReduxConfig *cfg = redux_config_get();

        uint32_t arr = rd32(CAR_TYPE_INFO_ARRAY_PTR);
        uint32_t count = rd32(SLOT_CAR_COUNT);
        if (arr != 0u && count > 0u && count <= MAX_REASONABLE_CARS) {
            unsigned tex_loaded = 0, geo_loaded = 0;
            for (uint32_t i = 0; i < count; ++i) {
                uint32_t entry = arr + i * CAR_TYPE_INFO_STRIDE;
                char name[17];
                redux_read_guest_cstr(entry, name, sizeof name);
                if (!name[0] || is_vanilla_streaming_pack(name))
                    continue;
                int32_t usage = (int32_t)rd32(entry + CAR_TYPE_INFO_USAGE_OFF);
                char path[128];
                if (usage == 3) {
                    snprintf(path, sizeof path, "CARS\\%s\\TEXTURES.BIN", name);
                    redux_call_cdecl4(c, FN_LOAD_STREAM_TEX, STREAM_PACKS_RET, path);
                    fprintf(stderr, "[redux] SpeedReflect: loaded %s\n", path);
                    ++tex_loaded;
                    snprintf(path, sizeof path, "CARS\\%s\\GEOMETRY.BIN", name);
                    redux_call_cdecl4(c, FN_LOAD_STREAM_SOLID, STREAM_PACKS_RET, path);
                    fprintf(stderr, "[redux] SpeedReflect: loaded %s\n", path);
                    ++geo_loaded;
                } else if (usage == 4) {
                    snprintf(path, sizeof path, "CARS\\%s\\GEOMETRY.BIN", name);
                    redux_call_cdecl4(c, FN_LOAD_STREAM_SOLID, STREAM_PACKS_RET, path);
                    fprintf(stderr, "[redux] SpeedReflect: loaded %s\n", path);
                    ++geo_loaded;
                }
            }
            fprintf(stderr,
                    "[redux] SpeedReflect: registered %u extra tex and %u extra geo streaming "
                    "packs\n",
                    tex_loaded, geo_loaded);
        }

        redux_extra_options_apply_startup();
        redux_visuals_apply_startup();
        if (redux_flag_enabled(REDUX_FLAG_HD_TEXTURES, 1))
            redux_textures_init();

        if (redux_flag_enabled(REDUX_FLAG_XENON_EFFECTS, cfg->xenon_contrails))
            try_load_extra_tpk(c, "GLOBAL\\XenonEffects.tpk", "XenonEffects");

        uint32_t flags = rd32(SLOT_REDUX_FLAGS);
        int icons = (flags & REDUX_FLAG_MOD_OVERRIDE) ? (int)rd32(SLOT_GAMEPAD_ICONS)
                                                      : cfg->wsf_improve_gamepad;
        if (icons == 1) {
            if (host_file_exists("scripts\\buttons-xbox.tpk"))
                try_load_extra_tpk(c, "scripts\\buttons-xbox.tpk", "GamepadIcons");
            else
                try_load_extra_tpk(c, "GLOBAL\\XtendedInputButtons.tpk", "GamepadIcons");
        } else if (icons == 2) {
            if (host_file_exists("scripts\\buttons-playstation.tpk"))
                try_load_extra_tpk(c, "scripts\\buttons-playstation.tpk", "GamepadIcons");
            else
                try_load_extra_tpk(c, "GLOBAL\\XtendedInputButtons.tpk", "GamepadIcons");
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
