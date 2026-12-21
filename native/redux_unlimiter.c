/* redux_unlimiter.c - native C hooks for NFSMW Unlimiter:
 * manufacturer strings, missing-car replacement model, rim brands,
 * bonus cars unlock conditions, AI random parts guard, and add-on cop damage guard. */
#include "redux_config.h"

#include <stdio.h>
#include <string.h>

void native_00581790(X86 *c);
void native_0075c6c0(X86 *c);
void native_007a6490(X86 *c);
void native_0058a9f0(X86 *c);
void native_00751540(X86 *c);
void native_00756e90(X86 *c);

#define CAR_TYPE_INFO_ARRAY_PTR 0x009b09d8u
#define CAR_TYPE_INFO_STRIDE    0xd0u
#define CAR_NAME_HASH_TABLE_PTR 0x009b09c4u
#define VLT_DB_PTR              0x009b09d4u
#define UNLOCK_ALL_BYTE         0x00926124u

#define FN_GET_CAR_INFO 0x0051e1a0u /* thiscall (id, 0, 0) into ECX out record */
#define FN_FREE_CAR_INF 0x0045a430u /* thiscall */

/* Dedicated 48-byte manufacturer name return buffer inside 0x00a1edd0..0x00a1edff
 * (strictly below SLOT_STR_SCRATCH=0x00a1ee00 and animation_counter=0x00a1ef00). */
#define SLOT_MANUF_STR 0x00a1edd0u
#define SLOT_MANUF_MAX 48u

static const ReduxManufEntry *find_manuf(const ReduxConfig *cfg, int id) {
    for (int i = 0; i < cfg->manuf_count; ++i) {
        if (cfg->manufs[i].id == id)
            return &cfg->manufs[i];
    }
    return NULL;
}

/* Car manufacturer name lookup (thiscall, ret 0).
 * Reads the manufacturer ID from the car's frontend VLT record and resolves it
 * through UnlimiterData/_CarManufacturers.ini when enabled. */
void native_00581790(X86 *c) {
    const ReduxConfig *cfg = redux_config_get();
    if (!cfg->unl_manufacturer_hook || cfg->manuf_count <= 0 || c->r[R_ECX] == 0u) {
        fn_00581790(c);
        return;
    }

    uint32_t esp = c->r[R_ESP];
    uint32_t ret = rd32(esp);
    uint32_t car_type_id = rd32(c->r[R_ECX] + 4u);

    ReduxCpuState saved;
    redux_save_cpu(c, &saved);

    /* Allocate a temporary 0x14-byte output record on the guest stack. */
    uint32_t out_rec = esp - 0x24u;
    wr32(out_rec, 0u);
    wr32(out_rec + 4u, 0u);
    wr32(out_rec + 8u, 0u);
    wr32(out_rec + 12u, 0u);
    wr32(out_rec + 16u, 0u);

    c->r[R_ECX] = out_rec;
    c->r[R_ESP] = out_rec;
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], 0u);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], 0u);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], car_type_id);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);
    recomp_call(c, FN_GET_CAR_INFO);

    uint32_t info = rd32(out_rec + 8u);
    int manuf_id = -1;
    if (info > 0x10000u && info + 0x41u < GUEST_SIZE)
        manuf_id = (int)rd8(info + 0x40u);

    c->r[R_ECX] = out_rec;
    c->r[R_ESP] = out_rec;
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);
    recomp_call(c, FN_FREE_CAR_INF);

    redux_restore_cpu(c, &saved);

    if (manuf_id >= 0) {
        const ReduxManufEntry *m = find_manuf(cfg, manuf_id);
        if (m && m->name[0]) {
            redux_write_guest_cstr(SLOT_MANUF_STR, m->name, SLOT_MANUF_MAX);
            c->r[R_EAX] = SLOT_MANUF_STR;
            c->eip = ret;
            c->r[R_ESP] = esp + 4u;
            return;
        }
    }

    fn_00581790(c);
}

/* Car texture loader (thiscall, ret 0x4): substitute ReplacementModel if a
 * requested car ID is out of bounds or its TEXTURES.BIN is absent. */
void native_0075c6c0(X86 *c) {
    const ReduxConfig *cfg = redux_config_get();
    uint32_t param_2 = rd32(c->r[R_ESP] + 4u);
    uint32_t arr = rd32(CAR_TYPE_INFO_ARRAY_PTR);
    uint32_t count = rd32(SLOT_CAR_COUNT);

    if (param_2 > 0x10000u && param_2 + 4u < GUEST_SIZE && arr > 0x10000u &&
        cfg->unl_replacement_model >= 0 && (uint32_t)cfg->unl_replacement_model < count) {
        uint32_t car_id = rd32(param_2);
        int need_replace = (car_id >= count);
        if (!need_replace) {
            char name[17];
            char rel[64];
            redux_read_guest_cstr(arr + car_id * CAR_TYPE_INFO_STRIDE, name, sizeof name);
            if (!name[0]) {
                need_replace = 1;
            } else {
                snprintf(rel, sizeof rel, "CARS\\%s\\TEXTURES.BIN", name);
                if (!redux_host_file_exists(rel))
                    need_replace = 1;
            }
        }
        if (need_replace) {
            fprintf(stderr,
                    "[redux] Unlimiter: ReplacementModel substituting car_id=%u -> %d\n",
                    car_id, cfg->unl_replacement_model);
            wr32(param_2, (uint32_t)cfg->unl_replacement_model);
            fn_0075c6c0(c);
            wr32(param_2, car_id);
            return;
        }
    }
    fn_0075c6c0(c);
}

/* Rim brand index lookup (stdcall, ret 0x4).
 * Checks UnlimiterData/_RimBrands.ini hashes first, falling back to vanilla. */
void native_007a6490(X86 *c) {
    const ReduxConfig *cfg = redux_config_get();
    uint32_t esp = c->r[R_ESP];
    uint32_t hash = rd32(esp + 4u);

    if (cfg->rim_brand_count > 1) {
        for (int i = 1; i < cfg->rim_brand_count; ++i) {
            const ReduxRimBrandEntry *rb = &cfg->rim_brands[i];
            if (!rb->brand[0])
                continue;
            if (redux_bstring_hash(rb->brand) == hash) {
                c->r[R_EAX] = (uint32_t)i;
                c->eip = rd32(esp);
                c->r[R_ESP] = esp + 8u;
                return;
            }
        }
    }
    fn_007a6490(c);
}

/* Bonus car unlock check (cdecl: flags, car_record_id, arg3). */
void native_0058a9f0(X86 *c) {
    const ReduxConfig *cfg = redux_config_get();
    if (rd8(UNLOCK_ALL_BYTE) != 0u) {
        uint32_t esp = c->r[R_ESP];
        c->r[R_EAX] = 1u;
        c->eip = rd32(esp);
        c->r[R_ESP] = esp + 4u;
        return;
    }
    if (cfg->unl_bonus_cars_hook && cfg->bonus_car_count > 0) {
        uint32_t esp = c->r[R_ESP];
        uint32_t car_record_id = rd32(esp + 8u);
        for (int i = 0; i < cfg->bonus_car_count; ++i) {
            const ReduxBonusCarEntry *bc = &cfg->bonus_cars[i];
            if (bc->car_record_id != 0u && bc->car_record_id == car_record_id) {
                if (bc->unlock_type == 0) {
                    c->r[R_EAX] = 1u;
                    c->eip = rd32(esp);
                    c->r[R_ESP] = esp + 4u;
                    return;
                }
                break;
            }
        }
    }
    fn_0058a9f0(c);
}

static uint32_t s_last_lod_car_hash = 0u;
static int s_last_lod_force_a = 0;
static int s_last_lod_valid = 0;
static uint32_t s_logged_loda[32];
static int s_logged_loda_count = 0;

static void log_force_loda_once(uint32_t car_hash, const char *name) {
    for (int i = 0; i < s_logged_loda_count; ++i) {
        if (s_logged_loda[i] == car_hash)
            return;
    }
    if (s_logged_loda_count < 32)
        s_logged_loda[s_logged_loda_count++] = car_hash;
    fprintf(stderr, "[redux] Unlimiter: ForceLODA=1 active for %s\n", name);
}

static int lookup_force_lod_a(uint32_t car_name_hash) {
    if (s_last_lod_valid && s_last_lod_car_hash == car_name_hash)
        return s_last_lod_force_a;

    int force_a = 0;
    uint32_t arr = rd32(CAR_TYPE_INFO_ARRAY_PTR);
    uint32_t count = rd32(SLOT_CAR_COUNT);
    if (arr > 0x10000u && count > 0u && count <= 512u &&
        arr + count * CAR_TYPE_INFO_STRIDE < GUEST_SIZE) {
        for (uint32_t i = 0; i < count; ++i) {
            if (rd32(arr + i * CAR_TYPE_INFO_STRIDE + 0x50u) == car_name_hash) {
                char name[32];
                redux_read_guest_cstr(arr + i * CAR_TYPE_INFO_STRIDE, name, sizeof name);
                if (name[0]) {
                    const ReduxCarIni *ci = redux_get_car_ini(name);
                    force_a = ci->force_lod_a ? 1 : 0;
                    if (force_a)
                        log_force_loda_once(car_name_hash, name);
                }
                break;
            }
        }
    }

    s_last_lod_car_hash = car_name_hash;
    s_last_lod_force_a = force_a;
    s_last_lod_valid = 1;
    return force_a;
}

/* RandomPartsHook / ForceStockPartsOnAddOnOpponents guard + ForceLODA override
 * (CarPart::GetModelNameHash, thiscall, ret 0x8). */
void native_00751540(X86 *c) {
    uint32_t self = c->r[R_ECX];
    if (self == 0u || rd16(self + 0xcu) == 0xffffu || rd32(VLT_DB_PTR) == 0u) {
        uint32_t esp = c->r[R_ESP];
        c->r[R_EAX] = 0u;
        c->eip = rd32(esp);
        c->r[R_ESP] = esp + 12u;
        return;
    }
    if (rd8(self + 6u) == 1u) {
        uint32_t hash_tbl = rd32(CAR_NAME_HASH_TABLE_PTR);
        if (hash_tbl > 0x10000u && hash_tbl + 256u * 4u < GUEST_SIZE) {
            uint32_t car_hash = rd32(hash_tbl + (uint32_t)rd8(self + 7u) * 4u);
            if (lookup_force_lod_a(car_hash))
                wr32(c->r[R_ESP] + 8u, 0u);
        }
    }
    fn_00751540(c);
}

/* AddOnCopsDamageFix guard (thiscall, ret 0xc): prevents out-of-bounds reads
 * when add-on cop vehicles resolve damage/decal hashes for slot 0x17. */
void native_00756e90(X86 *c) {
    const ReduxConfig *cfg = redux_config_get();
    uint32_t self = c->r[R_ECX];
    if (cfg->unl_addon_cops_damage_fix && self != 0u) {
        uint32_t esp = c->r[R_ESP];
        uint32_t slot = rd32(esp + 4u);
        uint32_t count = rd32(SLOT_CAR_COUNT);
        uint32_t car_id = rd32(self);
        if (slot == 0x17u && (rd32(CAR_TYPE_INFO_ARRAY_PTR) == 0u || car_id >= count)) {
            c->r[R_EAX] = 0u;
            c->eip = rd32(esp);
            c->r[R_ESP] = esp + 16u;
            return;
        }
    }
    fn_00756e90(c);
}

void redux_unlimiter_apply_startup(void) {
    const ReduxConfig *cfg = redux_config_get();
    fprintf(stderr,
            "[redux] Unlimiter active: ReplacementModel=%d TrafficCount=%d Manufs=%d CopStr=%d "
            "BonusCars=%d FNGFixes=%d RimBrands=%d MyCarsBackroom=%d CopsDamageFix=%d "
            "ForceStockAI=%d\n",
            cfg->unl_replacement_model, cfg->unl_traffic_car_count, cfg->manuf_count,
            cfg->cop_str_count, cfg->bonus_car_count, cfg->fng_fix_count, cfg->rim_brand_count,
            cfg->unl_my_cars_backroom, cfg->unl_addon_cops_damage_fix,
            cfg->unl_force_stock_parts_ai);
}
