/* redux_unlimiter.c - native C implementation of NFSMWUnlimiter.asi:
 * - Startup seeds (SLOT_MAX_RIM_CAT, SLOT_TMP_STR_NUMBERS, 0x007bf95b order byte)
 * - ManufacturerHook (with REDUX_MAX_MANUF=256 + "DEFAULT" fallback)
 * - ReplacementModel fallback
 * - RimBrands lookup (fixed i+2 / fallback 1) + GetSelectedBrandHash + RefreshHeader
 * - BonusCarsHook suite (FN_00590d40, FN_0058a0d0, FN_00576ad0, FN_007a3c00, FN_007a3c70)
 * - RandomPartsHook + ForceStockPartsOnAddOnOpponents (FN_0075b220)
 * - AddOnCopsDamageFix (FN_0075f5d0 post-wrapper)
 * - PaintMenuFix (FN_007b27e0 post-wrapper)
 * - FNGFix (FN_005bc4d0 post-wrapper, clones objects + renames FEGroup children)
 * - CopDestroyedStringHook + HelicopterBountyFix string (FN_00595af0, Attrib::StringHash32)
 * - EngineType IsCastrol / IsRotary (FN_007a5750, FN_007a5770)
 * - Dynamic random racer name count (FN_006cba50)
 * - Null guard (FN_006e9e40)
 * - RideInfo::SetPart paired syncing for slots 0x00, 0x17, 0x18, 0x1d, 0x1f, 0x21 (FN_00756e90)
 * - MyCarsBackroom (FN_007a65c0, FN_007a60e0, FN_007b1210, FN_007bfc50, FN_007bfd30)
 * - ExtraCustomization menu/render suite (FN_007bcdb0, FN_007bfbd0, FN_007bc3c0,
 *   FN_007a6e50, FN_007b26e0, FN_007a5f40, FN_007a7030, FN_007b63a0, FN_007a50e0,
 *   FN_00737d70, FN_00751860, FN_0074d780, FN_007bd060, FN_007b7380, FN_007b7dd0) */
#include "redux_config.h"

#include <stdio.h>
#include <string.h>

void native_00581790(X86 *c);
void native_0075c6c0(X86 *c);
void native_007a6490(X86 *c);
void native_00751540(X86 *c);
void native_00756e90(X86 *c);
void native_007b27e0(X86 *c);
void native_005bc4d0(X86 *c);
void native_00595af0(X86 *c);
void native_0075f5d0(X86 *c);
void native_007a5750(X86 *c);
void native_007a5770(X86 *c);
void native_006cba50(X86 *c);
void native_0075b220(X86 *c);
void native_00590d40(X86 *c);
void native_0058a0d0(X86 *c);
void native_00576ad0(X86 *c);
void native_007a3c00(X86 *c);
void native_007a3c70(X86 *c);
void native_006e9e40(X86 *c);
void native_007a65c0(X86 *c);
void native_007a60e0(X86 *c);
void native_007b1210(X86 *c);
void native_007bfc50(X86 *c);
void native_007bfd30(X86 *c);
void native_007bcdb0(X86 *c);
void native_007bfbd0(X86 *c);
void native_007bc3c0(X86 *c);
void native_007a6e50(X86 *c);
void native_007b26e0(X86 *c);
void native_007a5f40(X86 *c);
void native_007a7030(X86 *c);
void native_007b63a0(X86 *c);
void native_007a50e0(X86 *c);
void native_00737d70(X86 *c);
void native_00751860(X86 *c);
void native_0074d780(X86 *c);
void native_007bd060(X86 *c);
void native_007b7380(X86 *c);
void native_007b7dd0(X86 *c);

#define CAR_TYPE_INFO_ARRAY_PTR 0x009b09d8u
#define CAR_TYPE_INFO_STRIDE    0xd0u
#define CAR_NAME_HASH_TABLE_PTR 0x009b09c4u
#define VLT_DB_PTR              0x009b09d4u
#define CAR_PART_DB_PTR         0x009b26a8u
#define CUSTOMIZE_MGR_PTR       0x009b9ec0u
#define CUR_RIDE_PTR            0x009b9ec4u
#define FE_DB_PTR               0x0091cf90u
#define FE_MGR_PTR              0x0091cadcu
#define UNLOCK_ALL_BYTE         0x00926124u
#define IS_BLACK_EDITION_BYTE   0x008f8718u
#define IN_MY_CARS_BYTE         0x009b9e8du
#define PENDING_SCROLL_IDX      0x009b9e84u
#define SEL_PART_NODE_PTR       0x009ba080u

#define FN_GET_CAR_INFO         0x0051e1a0u
#define FN_FREE_CAR_INF         0x0045a430u
#define FN_NEW_GET_CAR_PART     0x00747c40u
#define FN_GET_PART_ATTR_I      0x00747ac0u /* thiscall (hash, def), ret 8 */
#define FN_HAS_PART_ATTR        0x00747a50u /* thiscall (hash), ret 4 */
#define FN_GET_PART_ATTR_S      0x00747ae0u /* thiscall (hash), ret 4 */
#define FN_GET_PART_ATTR_F      0x00747b00u /* thiscall (hash, def), ret 8 */
#define FN_GET_PART_DEBUG_NAME  0x00739850u /* thiscall 0 args */
#define FN_GET_CAR_NAME         0x00668370u /* cdecl (car_id) */
#define FN_BSTRING_HASH2        0x00460c20u /* cdecl (suffix, base_hash) */
#define FN_BSTRING_HASH         0x00460bf0u /* cdecl (str) */
#define FN_GET_LOC_STR_OPT      0x0056bc00u /* cdecl (hash) -> NULL if absent */
#define FN_GET_LOC_STR          0x0056bc10u /* cdecl (hash) */
#define FN_GET_LANG             0x0056bb20u /* cdecl 0 args (1 = French) */
#define FN_BSNPRINTF            0x004647e0u /* cdecl (buf, len, fmt, ...) */
#define FN_ALLOC                0x00652ad0u /* cdecl (size) */
#define FN_COP_DMG_CTOR         0x0075f0a0u /* thiscall (ride_info), ret 4 */
#define FN_BRANDOM_INT          0x0045da30u /* cdecl (max) */
#define FN_SET_STOCK_PARTS      0x007594a0u /* thiscall 0 args */
#define FN_SET_RANDOM_PART      0x007596e0u /* thiscall (slot, -1), ret 8 */
#define FN_FIND_OBJ             0x00524850u /* cdecl (pkg, hash) */
#define FN_SHOW_OBJ             0x00514cc0u /* cdecl (obj) */
#define FN_HIDE_OBJ             0x00514c70u /* cdecl (obj) */
#define FN_OBJ_SET_COLOR        0x005157e0u /* cdecl (obj, argb) */
#define FN_SCROLLER_GET_OBJ     0x00588220u /* thiscall (idx), ret 4 */
#define FN_SCROLLER_GET_DATUM   0x00588250u /* thiscall (idx), ret 4 */
#define FN_PKG_FIND_HASH        0x005b8550u /* thiscall (hash), ret 4 */
#define FN_PKG_REBUILD_1        0x005b87e0u /* thiscall 0 args */
#define FN_PKG_REBUILD_2        0x005b88f0u /* thiscall 0 args */
#define FN_GET_INTERFACE        0x005d59f0u /* thiscall (id), ret 4 */
#define FN_HUD_NOTIFY           0x00568030u /* thiscall (6 args), ret 0x18 */
#define FN_IS_IN_BACKROOM       0x00575b00u /* cdecl 0 args */
#define FN_SET_BACKROOM         0x00575b10u /* cdecl (bool) */
#define FN_IS_MY_CARS           0x007a56c0u /* cdecl 0 args */
#define FN_FENG_SEND_MSG        0x00516c90u /* thiscall (msg, pkg, 0), ret 0xc */
#define FN_FENG_SWITCH_PKG      0x00525940u /* thiscall (fng, param, 0, 0), ret 0x10 */
#define FN_FENG_GET_TOP         0x00516e10u /* cdecl (slot) */
#define FN_FENG_SHOW_TOP        0x00516e30u /* thiscall 0 args */
#define FN_ADD_CAT_OPTION       0x007bb560u /* thiscall (fng, icon, name, cat_id), ret 0x10 */
#define FN_SET_HDR_HASH         0x00525220u /* cdecl (pkg, obj_hash, str_hash) */
#define FN_SETUP_PERF           0x007bbfd0u /* thiscall 0 args */
#define FN_SETUP_VINYLS         0x007bc730u /* thiscall 0 args */
#define FN_GET_CUR_CAR_ID       0x005816b0u /* thiscall 0 args */
#define FN_GET_PART_FROM_RIDE   0x0056f250u /* thiscall (car_id, slot), ret 8 */
#define FN_GET_EQUIPPED_PART    0x007aed20u /* thiscall (slot), ret 4 */
#define FN_GET_PARTS_LIST       0x007af4f0u /* thiscall (slot, &list, filter), ret 0xc */
#define FN_LIST_DTOR            0x007b3f00u /* thiscall 0 args */
#define FN_IS_PART_OWNED        0x007b5ef0u /* thiscall (cat, datum), ret 8 */
#define FN_GET_PART_COST        0x007a4e50u /* thiscall (node, 0), ret 8 */
#define FN_ADD_PART_ITEM        0x007b1740u /* thiscall (node, icon, unk, 0, cost, owned), ret 0x18 */
#define FN_CUST_MGR_BACK        0x007a4af0u /* thiscall 0 args */
#define FN_CUST_PARTS_REFRESH   0x007b7080u /* thiscall 0 args */
#define FN_SET_INIT_OPT         0x007b1070u /* thiscall 0 args */
#define FN_PRESET_FIND          0x00748130u /* cdecl (hash) */
#define FN_CAR_REC_CREATE       0x00590a20u /* thiscall (preset_name), ret 4 */
#define FN_CAR_REC_FIND         0x0056ecc0u /* cdecl (car_record_id) */
#define FN_STREAM_TICK          0x0066b910u /* cdecl 0 args */

#define SLOT_MANUF_STR 0x00a1edd0u
#define SLOT_MANUF_MAX 48u

static int s_racer_names_scanned = 0;

static void ret_pop(X86 *c, uint32_t ret, uint32_t esp, uint32_t bytes, uint32_t eax) {
    c->r[R_EAX] = eax;
    c->eip = ret;
    c->r[R_ESP] = esp + bytes;
}

static uint32_t call_new_get_car_part(X86 *c, uint32_t car_id, uint32_t slot, uint32_t hash) {
    uint32_t args[5] = {car_id, slot, hash, 0u, 0xffffffffu};
    return redux_call_thiscall(c, FN_NEW_GET_CAR_PART, CAR_PART_DB_PTR, 5, args);
}

static const char *current_car_name(uint32_t car_id, char out[32]) {
    out[0] = '\0';
    uint32_t arr = rd32(CAR_TYPE_INFO_ARRAY_PTR);
    uint32_t count = rd32(SLOT_CAR_COUNT);
    if (arr > 0x10000u && car_id < count && arr + (car_id + 1u) * CAR_TYPE_INFO_STRIDE < GUEST_SIZE)
        redux_read_guest_cstr(arr + car_id * CAR_TYPE_INFO_STRIDE, out, 32u);
    return out;
}

static const ReduxCarIni *current_car_ini(X86 *c) {
    uint32_t car_id = redux_call_thiscall(c, FN_GET_CUR_CAR_ID, rd32(CUR_RIDE_PTR), 0, NULL);
    char name[32];
    current_car_name(car_id, name);
    return redux_get_car_ini(name);
}

static const ReduxManufEntry *find_manuf(const ReduxConfig *cfg, int id) {
    for (int i = 0; i < cfg->manuf_count; ++i) {
        if (cfg->manufs[i].id == id)
            return &cfg->manufs[i];
    }
    return NULL;
}

static const ReduxBonusCarEntry *find_bonus_by_hash(const ReduxConfig *cfg, uint32_t preset_hash,
                                                    int only_bonus_cat) {
    for (int i = 0; i < cfg->bonus_car_count; ++i) {
        const ReduxBonusCarEntry *bc = &cfg->bonus_cars[i];
        if (!bc->preset[0])
            continue;
        if (only_bonus_cat && bc->category != 0x000f0008u)
            continue;
        if (redux_bstring_hash(bc->preset) == preset_hash)
            return bc;
    }
    return NULL;
}

static uint32_t get_part_attr_i(X86 *c, uint32_t part, const char *attr, uint32_t def) {
    if (part <= 0x10000u || part >= GUEST_SIZE)
        return def;
    uint32_t args[2] = {redux_bstring_hash(attr), def};
    return redux_call_thiscall(c, FN_GET_PART_ATTR_I, part, 2, args);
}

/* ---- ManufacturerHook (0x00581790, thiscall, ret 0) ----------------------- */
void native_00581790(X86 *c) {
    const ReduxConfig *cfg = redux_config_get();
    if (!cfg->unl_manufacturer_hook || cfg->manuf_count <= 0 || c->r[R_ECX] == 0u) {
        fn_00581790(c);
        return;
    }

    uint32_t esp = c->r[R_ESP];
    uint32_t ret = rd32(esp);
    uint32_t car_type_id = rd32(c->r[R_ECX] + 4u);

    uint32_t out_rec = (esp - 0x24u) & ~3u;
    for (uint32_t k = 0; k < 5u; ++k)
        wr32(out_rec + k * 4u, 0u);
    c->r[R_ESP] = out_rec;
    uint32_t g_args[3] = {car_type_id, 0u, 0u};
    redux_call_thiscall(c, FN_GET_CAR_INFO, out_rec, 3, g_args);

    uint32_t info = rd32(out_rec + 8u);
    int manuf_id = -1;
    if (info > 0x10000u && info + 0x41u < GUEST_SIZE)
        manuf_id = (int)rd8(info + 0x40u);

    redux_call_thiscall(c, FN_FREE_CAR_INF, out_rec, 0, NULL);
    c->r[R_ESP] = esp;

    if (manuf_id >= 0) {
        const ReduxManufEntry *m = find_manuf(cfg, manuf_id);
        const char *name = (m && m->name[0]) ? m->name : "DEFAULT";
        redux_write_guest_cstr(SLOT_MANUF_STR, name, SLOT_MANUF_MAX);
        ret_pop(c, ret, esp, 4u, SLOT_MANUF_STR);
        return;
    }

    redux_write_guest_cstr(SLOT_MANUF_STR, "DEFAULT", SLOT_MANUF_MAX);
    ret_pop(c, ret, esp, 4u, SLOT_MANUF_STR);
}

/* ---- ReplacementModel fallback (0x0075c6c0, thiscall, ret 4) -------------- */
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

/* ---- GetRimBrandIndex (0x007a6490, cdecl) — fixed i+2, fallback 1 --------- */
void native_007a6490(X86 *c) {
    const ReduxConfig *cfg = redux_config_get();
    if (!cfg->unl_extra_customization || cfg->rim_brand_count <= 0) {
        fn_007a6490(c);
        return;
    }
    uint32_t esp = c->r[R_ESP];
    uint32_t ret = rd32(esp);
    uint32_t hash = rd32(esp + 4u);
    for (int i = 0; i < cfg->rim_brand_count; ++i) {
        const ReduxRimBrandEntry *rb = &cfg->rim_brands[i];
        if (!rb->brand[0])
            continue;
        if (redux_bstring_hash(rb->brand) == hash) {
            ret_pop(c, ret, esp, 8u, (uint32_t)(i + 2));
            return;
        }
    }
    ret_pop(c, ret, esp, 8u, 1u);
}

/* ---- ForceLODA override (CarPart::GetModelNameHash, 0x00751540) ----------- */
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
                    force_a = redux_get_car_ini(name)->force_lod_a ? 1 : 0;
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

void native_00751540(X86 *c) {
    uint32_t self = c->r[R_ECX];
    if (self == 0u || rd16(self + 0xcu) == 0xffffu || rd32(VLT_DB_PTR) == 0u) {
        ret_pop(c, rd32(c->r[R_ESP]), c->r[R_ESP], 12u, 0u);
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

/* ---- RideInfo::SetPart paired syncing (0x00756e90, thiscall, ret 0xc) ----- */
typedef struct {
    uint32_t slot;
    uint32_t offset;
    const char *suffix;
} PairedPartTarget;

static void sync_paired_parts(X86 *c, uint32_t self, uint32_t slot, uint32_t part) {
    static const PairedPartTarget kRoofPairs[] = {
        {0x19u, 0xacu, "BASE"},          {0x1au, 0xb0u, "BASE"},
        {0x1bu, 0xb4u, "BASE"},          {0x23u, 0xd4u, "BASE"},
        {0x24u, 0xd8u, "BASE"},          {0x25u, 0xdcu, "BASE"},
        {0x46u, 0x160u, "BASE"},         {0x47u, 0x164u, "BASE"},
    };
    static const PairedPartTarget kBodyPairs[] = {
        {0x2eu, 0x100u, "WIDEBODY_FRONT_BUMPER"},
        {0x2fu, 0x104u, "WIDEBODY_REAR_BUMPER"},
        {0x30u, 0x108u, "DOOR_LEFT"},
        {0x31u, 0x10cu, "DOOR_RIGHT"},
        {0x32u, 0x110u, "DOOR_PANEL_LEFT"},
        {0x33u, 0x114u, "DOOR_PANEL_RIGHT"},
        {0x48u, 0x168u, "DECAL_LEFT_DOOR"},
        {0x49u, 0x16cu, "DECAL_RIGHT_DOOR"},
        {0x4au, 0x170u, "DECAL_LEFT_QUARTER"},
        {0x4bu, 0x174u, "DECAL_RIGHT_QUARTER"},
    };
    static const PairedPartTarget kBrakePairs[] = {
        {0x22u, 0xd0u, "REAR_BRAKE"},
    };
    static const PairedPartTarget kHeadlightPairs[] = {
        {0x20u, 0xc8u, "LEFT_HEADLIGHT_GLASS"},
        {0x28u, 0xe8u, "RIGHT_HEADLIGHT"},
        {0x29u, 0xecu, "RIGHT_HEADLIGHT_GLASS"},
    };
    static const PairedPartTarget kBrakelightPairs[] = {
        {0x1eu, 0xc0u, "LEFT_BRAKELIGHT_GLASS"},
        {0x26u, 0xe0u, "RIGHT_BRAKELIGHT"},
        {0x27u, 0xe4u, "RIGHT_BRAKELIGHT_GLASS"},
    };
    static const PairedPartTarget kMirrorPairs[] = {
        {0x2au, 0xf0u, "RIGHT_SIDE_MIRROR"},
    };

    const char *primary_suffix = NULL;
    const PairedPartTarget *targets = NULL;
    size_t target_count = 0;

    if (slot == 0x00u) {
        primary_suffix = "BASE";
        targets = kRoofPairs;
        target_count = sizeof(kRoofPairs) / sizeof(kRoofPairs[0]);
    } else if (slot == 0x17u) {
        primary_suffix = "BODY";
        targets = kBodyPairs;
        target_count = sizeof(kBodyPairs) / sizeof(kBodyPairs[0]);
    } else if (slot == 0x18u) {
        primary_suffix = "FRONT_BRAKE";
        targets = kBrakePairs;
        target_count = sizeof(kBrakePairs) / sizeof(kBrakePairs[0]);
    } else if (slot == 0x1fu) {
        primary_suffix = "LEFT_HEADLIGHT";
        targets = kHeadlightPairs;
        target_count = sizeof(kHeadlightPairs) / sizeof(kHeadlightPairs[0]);
    } else if (slot == 0x1du) {
        primary_suffix = "LEFT_BRAKELIGHT";
        targets = kBrakelightPairs;
        target_count = sizeof(kBrakelightPairs) / sizeof(kBrakelightPairs[0]);
    } else if (slot == 0x21u) {
        primary_suffix = "LEFT_SIDE_MIRROR";
        targets = kMirrorPairs;
        target_count = sizeof(kMirrorPairs) / sizeof(kMirrorPairs[0]);
    } else {
        return;
    }

    uint32_t car_id = rd32(self);
    char car_name[32];
    if (!current_car_name(car_id, car_name)[0])
        return;

    if (part == 0u) {
        for (size_t i = 0; i < target_count; ++i)
            wr32(self + targets[i].offset, 0u);
        return;
    }
    if (part <= 0x10000u || part + 4u >= GUEST_SIZE)
        return;

    char prefix[64];
    char full[128];
    int matched = 0;

    if (slot == 0x17u) {
        uint32_t kit = get_part_attr_i(c, part, "KITNUMBER", 0u);
        if (kit <= 99u) {
            snprintf(prefix, sizeof prefix, "%s_KIT%02u_", car_name, kit);
            matched = 1;
        }
    } else {
        uint32_t part_hash = rd32(part);
        snprintf(prefix, sizeof prefix, "%s_", car_name);
        snprintf(full, sizeof full, "%s%s", prefix, primary_suffix);
        if (redux_bstring_hash(full) == part_hash)
            matched = 1;
        if (!matched) {
            snprintf(prefix, sizeof prefix, "%s_KIT00_", car_name);
            snprintf(full, sizeof full, "%s%s", prefix, primary_suffix);
            if (redux_bstring_hash(full) == part_hash)
                matched = 1;
        }
        if (!matched) {
            for (int style = 0; style <= 99; ++style) {
                snprintf(prefix, sizeof prefix, "%s_STYLE%02d_", car_name, style);
                snprintf(full, sizeof full, "%s%s", prefix, primary_suffix);
                if (redux_bstring_hash(full) == part_hash) {
                    matched = 1;
                    break;
                }
            }
        }
    }

    if (!matched)
        return;

    for (size_t i = 0; i < target_count; ++i) {
        if (slot == 0x18u) {
            /* FRONT_BRAKE -> REAR_BRAKE with fallback to BRAKE_KIT00 / BRAKE_STYLExx. */
            snprintf(full, sizeof full, "%s%s", prefix, targets[i].suffix);
            uint32_t res = call_new_get_car_part(c, car_id, targets[i].slot,
                                                 redux_bstring_hash(full));
            if (!res) {
                uint32_t style = get_part_attr_i(c, part, "STYLE", 0u);
                snprintf(full, sizeof full, "BRAKE_STYLE%02u", style);
                res = call_new_get_car_part(c, car_id, targets[i].slot, redux_bstring_hash(full));
            }
            if (!res)
                res = call_new_get_car_part(c, car_id, targets[i].slot,
                                            redux_bstring_hash("BRAKE_KIT00"));
            if (res)
                wr32(self + targets[i].offset, res);
        } else {
            snprintf(full, sizeof full, "%s%s", prefix, targets[i].suffix);
            uint32_t res = call_new_get_car_part(c, car_id, targets[i].slot,
                                                 redux_bstring_hash(full));
            if (res || slot != 0x17u)
                wr32(self + targets[i].offset, res);
        }
    }
}

void native_00756e90(X86 *c) {
    uint32_t self = c->r[R_ECX];
    uint32_t esp = c->r[R_ESP];
    uint32_t slot = rd32(esp + 4u);
    uint32_t part = rd32(esp + 8u);
    if (self > 0x10000u &&
        (slot == 0x00u || slot == 0x17u || slot == 0x18u || slot == 0x1du || slot == 0x1fu ||
         slot == 0x21u))
        sync_paired_parts(c, self, slot, part);
    fn_00756e90(c);
}

/* ---- PaintMenuFix (0x007b27e0, thiscall, ret 0) --------------------------- */
void native_007b27e0(X86 *c) {
    uint32_t self = c->r[R_ECX];
    fn_007b27e0(c);
    if (!redux_config_get()->unl_paint_menu_fix || self <= 0x10000u || self + 0x240u >= GUEST_SIZE)
        return;
    uint32_t scroller = self + 0x220u;
    uint32_t base_idx = rd32(self + 0x23cu);
    for (uint32_t i = 0; i < 0x50u; ++i) {
        uint32_t o_args[1] = {i};
        uint32_t obj = redux_call_thiscall(c, FN_SCROLLER_GET_OBJ, scroller, 1, o_args);
        if (obj <= 0x10000u)
            continue;
        uint32_t d_args[1] = {base_idx + i};
        uint32_t datum = redux_call_thiscall(c, FN_SCROLLER_GET_DATUM, scroller, 1, d_args);
        if (datum <= 0x10000u)
            continue;
        uint32_t p18 = rd32(datum + 0x18u);
        uint32_t part = p18 > 0x10000u ? rd32(p18 + 0x0cu) : 0u;
        if (part <= 0x10000u)
            continue;
        uint8_t r = (uint8_t)get_part_attr_i(c, part, "RED", 0u);
        uint8_t g = (uint8_t)get_part_attr_i(c, part, "GREEN", 0u);
        uint8_t b = (uint8_t)get_part_attr_i(c, part, "BLUE", 0u);
        uint32_t argb = 0xff000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
        uint32_t c_args[2] = {rd32(obj + 0x0cu), argb};
        redux_call_cdecl(c, FN_OBJ_SET_COLOR, 2, c_args);
    }
}

/* ---- FNGFix (0x005bc4d0, thiscall, ret 4) --------------------------------- */
void native_005bc4d0(X86 *c) {
    uint32_t pkg = c->r[R_ECX];
    fn_005bc4d0(c);
    uint32_t al = c->r[R_EAX] & 0xffu;

    const ReduxConfig *cfg = redux_config_get();
    if (!cfg->unl_fng_fix || cfg->fng_fix_count <= 0 || pkg <= 0x10000u ||
        pkg + 0x4cu >= GUEST_SIZE)
        return;

    uint32_t name_ptr = rd32(pkg + 0x0cu);
    if (name_ptr <= 0x10000u || name_ptr >= GUEST_SIZE)
        return;
    char pkg_name[64];
    redux_read_guest_cstr(name_ptr, pkg_name, sizeof pkg_name);

    for (int r = 0; r < cfg->fng_fix_count; ++r) {
        const ReduxFngFixEntry *rule = &cfg->fng_fixes[r];
        if (!rule->fng_name[0] || !redux_ieq(pkg_name, rule->fng_name) || rule->count <= 1)
            continue;
        char buf[96];
        int first_missing = 0;
        for (int i = 1; i <= rule->count; ++i) {
            snprintf(buf, sizeof buf, "%s%d", rule->prefix, i);
            uint32_t f_args[1] = {redux_bstring_hash(buf)};
            if (!redux_call_thiscall(c, FN_PKG_FIND_HASH, pkg, 1, f_args)) {
                first_missing = i;
                break;
            }
        }
        if (first_missing <= 1)
            continue;
        snprintf(buf, sizeof buf, "%s%d", rule->prefix, first_missing - 1);
        uint32_t f_args[1] = {redux_bstring_hash(buf)};
        uint32_t last_obj = redux_call_thiscall(c, FN_PKG_FIND_HASH, pkg, 1, f_args);
        if (last_obj <= 0x10000u)
            continue;

        for (int k = first_missing; k <= rule->count; ++k) {
            uint32_t z_args[1] = {0u};
            uint32_t clone = redux_vcall(c, last_obj, 0x04u, 1, z_args);
            if (clone <= 0x10000u)
                break;
            snprintf(buf, sizeof buf, "%s%d", rule->prefix, k);
            wr32(clone + 0x10u, redux_bstring_hash(buf));
            wr32(clone + 0x58u, 0u);
            wr32(clone + 0x08u, last_obj);
            wr32(clone + 0x04u, rd32(last_obj + 0x04u));
            wr32(last_obj + 0x04u, clone);
            wr32(pkg + 0x48u, rd32(pkg + 0x48u) + 1u);

            if (rd32(clone) == 0x008a2e24u) { /* FEGroup vtable */
                uint32_t child = rd32(clone + 0x64u);
                uint32_t end = rd32(clone + 0x68u);
                uint32_t cnt = rd32(clone + 0x60u);
                for (uint32_t ci = 0; ci < cnt && child > 0x10000u && child != end; ++ci) {
                    if (ci < 16u && rule->children[ci][0]) {
                        snprintf(buf, sizeof buf, "%s%d", rule->children[ci], k);
                        wr32(child + 0x10u, redux_bstring_hash(buf));
                    }
                    child = rd32(child + 0x04u);
                }
            }
            last_obj = clone;
        }
        redux_call_thiscall(c, FN_PKG_REBUILD_1, pkg, 0, NULL);
        redux_call_thiscall(c, FN_PKG_REBUILD_2, pkg, 0, NULL);
    }
    c->r[R_EAX] = al;
}

/* ---- CopDestroyedStringHook + HelicopterBountyFix (0x00595af0) ------------ */
void native_00595af0(X86 *c) {
    const ReduxConfig *cfg = redux_config_get();
    if (!cfg->unl_cop_destroyed_hook || cfg->cop_str_count <= 0) {
        fn_00595af0(c);
        return;
    }
    uint32_t self = c->r[R_ECX];
    uint32_t esp = c->r[R_ESP];
    uint32_t ret = rd32(esp);
    int32_t new_count = (int32_t)rd32(esp + 4u);
    uint32_t pv_hash = rd32(esp + 8u);
    int32_t bounty = (int32_t)rd32(esp + 12u);
    int32_t mult = (int32_t)rd32(esp + 16u);
    int32_t prev = (self > 0x10000u) ? (int32_t)rd32(self + 0x2cu) : 0;

    if (new_count <= prev) {
        if (self > 0x10000u)
            wr32(self + 0x2cu, (uint32_t)new_count);
        ret_pop(c, ret, esp, 20u, (uint32_t)prev);
        return;
    }

    uint32_t str_hash = 0u;
    for (int i = 0; i < cfg->cop_str_count; ++i) {
        if (cfg->cop_strs[i].pvehicle_hash == pv_hash && cfg->cop_strs[i].string_label[0]) {
            str_hash = redux_bstring_hash(cfg->cop_strs[i].string_label);
            break;
        }
    }
    if (!str_hash && cfg->eo_helicopter_bounty_fix &&
        pv_hash == redux_attrib_hash32("copheli")) {
        str_hash = 0x4ee07213u;
    }

    if (str_hash) {
        uint32_t l_args[1] = {str_hash};
        uint32_t fmt = redux_call_cdecl(c, FN_GET_LOC_STR, 1, l_args);
        if (fmt) {
            uint32_t buf = (esp - 0x60u) & ~0xfu;
            c->r[R_ESP] = buf;
            uint32_t s_args[4] = {buf, 63u, fmt, (uint32_t)(bounty * mult)};
            redux_call_cdecl(c, FN_BSNPRINTF, 4, s_args);
            uint32_t obj = rd32(0x0092d884u) ? rd32(0x0092d87cu) : self;
            uint32_t a = (obj > 0x10000u) ? redux_call_thiscall(c, 0x006f8f10u, rd32(obj), 0, NULL)
                                          : 0u;
            uint32_t i_args[1] = {0x005650b0u};
            uint32_t hud = (a > 0x10000u) ? redux_call_thiscall(c, FN_GET_INTERFACE, rd32(a + 4u),
                                                                1, i_args)
                                          : 0u;
            if (hud > 0x10000u) {
                uint32_t n_args[6] = {buf,
                                      0u,
                                      0x8ab83edbu,
                                      redux_bstring_hash("COPS_TAKENOUT_ICON"),
                                      redux_bstring_hash("COPS"),
                                      2u};
                redux_call_thiscall(c, FN_HUD_NOTIFY, hud, 6, n_args);
            }
            c->r[R_ESP] = esp;
        }
    }
    if (self > 0x10000u)
        wr32(self + 0x2cu, (uint32_t)new_count);
    ret_pop(c, ret, esp, 20u, (uint32_t)prev);
}

/* ---- AddOnCopsDamageFix (0x0075f5d0 post-wrapper, thiscall, ret 4) -------- */
void native_0075f5d0(X86 *c) {
    uint32_t self = c->r[R_ECX];
    uint32_t ride = rd32(c->r[R_ESP] + 4u);
    fn_0075f5d0(c);

    if (!redux_config_get()->unl_addon_cops_damage_fix || self <= 0x10000u ||
        ride <= 0x10000u || rd32(self + 0x40u) != 0u)
        return;
    uint32_t car_id = rd32(ride);
    uint32_t arr = rd32(CAR_TYPE_INFO_ARRAY_PTR);
    uint32_t count = rd32(SLOT_CAR_COUNT);
    if (car_id == 4u || car_id == 0x33u || car_id >= count || arr <= 0x10000u)
        return;
    if (rd8(arr + car_id * CAR_TYPE_INFO_STRIDE + 0x94u) == 1u) {
        uint32_t a_args[1] = {0xd0u};
        uint32_t mem = redux_call_cdecl(c, FN_ALLOC, 1, a_args);
        if (mem > 0x10000u) {
            uint32_t c_args[1] = {self};
            redux_call_thiscall(c, FN_COP_DMG_CTOR, mem, 1, c_args);
            wr32(self + 0x40u, mem);
        }
    }
}

/* ---- EngineType IsCastrol (0x007a5750) / IsRotary (0x007a5770) ------------ */
void native_007a5750(X86 *c) {
    uint32_t esp = c->r[R_ESP];
    uint32_t car_id = rd32(esp + 4u);
    char name[32];
    current_car_name(car_id, name);
    int et = redux_get_car_ini(name)->engine_type;
    if (et == -1) {
        fn_007a5750(c);
        return;
    }
    uint32_t is_c = 0u;
    if (et == 1) {
        uint32_t a[1] = {4u};
        is_c = redux_call_thiscall(c, 0x006530a0u, 0x008f8408u, 1, a) & 0xffu;
    }
    ret_pop(c, rd32(esp), esp, 4u, is_c);
}

void native_007a5770(X86 *c) {
    uint32_t esp = c->r[R_ESP];
    uint32_t car_id = rd32(esp + 4u);
    char name[32];
    current_car_name(car_id, name);
    int et = redux_get_car_ini(name)->engine_type;
    if (et == -1) {
        fn_007a5770(c);
        return;
    }
    ret_pop(c, rd32(esp), esp, 4u, (et == 2) ? 1u : 0u);
}

/* ---- Dynamic random racer name count (0x006cba50 stub) -------------------- */
void native_006cba50(X86 *c) {
    if (!s_racer_names_scanned && rd32(0x0091cf90u) != 0u) {
        char buf[32];
        uint32_t count = 0u;
        for (uint32_t i = 0; i < 1000u; ++i) {
            snprintf(buf, sizeof buf, "RACERNAME_%03u", i);
            uint32_t args[1] = {redux_bstring_hash(buf)};
            if (!redux_call_cdecl(c, FN_GET_LOC_STR_OPT, 1, args))
                break;
            ++count;
        }
        if (count > 0u) {
            wr32(SLOT_RACER_NAME_COUNT, count);
            s_racer_names_scanned = 1;
            fprintf(stderr, "[redux] Unlimiter: scanned %u RACERNAME entries\n", count);
        }
    }
    fn_006cba50(c);
}

/* ---- RandomPartsHook + ForceStockPartsOnAddOnOpponents (0x0075b220) ------- */
static void rand_part_if(X86 *c, uint32_t self, int enabled, uint32_t slot) {
    if (!enabled)
        return;
    uint32_t args[2] = {slot, 0xffffffffu};
    redux_call_thiscall(c, FN_SET_RANDOM_PART, self, 2, args);
}

void native_0075b220(X86 *c) {
    const ReduxConfig *cfg = redux_config_get();
    if (!cfg->unl_random_parts_hook) {
        fn_0075b220(c);
        return;
    }
    uint32_t self = c->r[R_ECX];
    uint32_t esp = c->r[R_ESP];
    uint32_t ret = rd32(esp);
    if (self <= 0x10000u) {
        ret_pop(c, ret, esp, 4u, 0u);
        return;
    }

    redux_call_thiscall(c, FN_SET_STOCK_PARTS, self, 0, NULL);
    rand_part_if(c, self, 1, 0x4cu); /* Paint */

    uint32_t car_id = rd32(self);
    char name[32];
    current_car_name(car_id, name);
    const ReduxCarIni *ci = redux_get_car_ini(name);

    if (ci->custom_random_parts) {
        rand_part_if(c, self, ci->rp_body_kits, 0x17u);
        rand_part_if(c, self, ci->rp_spoilers, 0x2cu);
        rand_part_if(c, self, ci->rp_rims, 0x42u);
        rand_part_if(c, self, ci->rp_hoods, 0x3fu);
        rand_part_if(c, self, ci->rp_roof_scoops, 0x3eu);
        rand_part_if(c, self, ci->rp_interior, 0x1cu);
        rand_part_if(c, self, ci->rp_roof, 0x00u);
        rand_part_if(c, self, ci->rp_brakes, 0x18u);
        rand_part_if(c, self, ci->rp_headlights, 0x1fu);
        rand_part_if(c, self, ci->rp_taillights, 0x1du);
        rand_part_if(c, self, ci->rp_mirrors, 0x21u);
        for (int i = 0; i < 10; ++i)
            rand_part_if(c, self, ci->rp_att[i], 0x34u + (uint32_t)i);
        rand_part_if(c, self, ci->rp_vinyls, 0x4du);
        rand_part_if(c, self, ci->rp_rim_paint, 0x4eu);
        rand_part_if(c, self, ci->rp_window_tint, 0x83u);
        rand_part_if(c, self, ci->rp_driver, 0x2bu);
        rand_part_if(c, self, ci->rp_license_plate, 0x45u);
        rand_part_if(c, self, ci->rp_tires, 0x40u);
        for (int i = 0; i < 8; ++i) {
            rand_part_if(c, self, ci->rp_decals_ws[i], 0x53u + (uint32_t)i);
            rand_part_if(c, self, ci->rp_decals_rw[i], 0x5bu + (uint32_t)i);
            rand_part_if(c, self, ci->rp_decals_lq[i], 0x73u + (uint32_t)i);
            rand_part_if(c, self, ci->rp_decals_rq[i], 0x7bu + (uint32_t)i);
        }
        for (int i = 0; i < 6; ++i) {
            rand_part_if(c, self, ci->rp_decals_ld[i], 0x63u + (uint32_t)i);
            rand_part_if(c, self, ci->rp_decals_rd[i], 0x6bu + (uint32_t)i);
        }
    } else {
        int lvl = ci->random_force_level;
        if (lvl == -2) {
            uint32_t r_args[1] = {3u};
            lvl = (int)redux_call_cdecl(c, FN_BRANDOM_INT, 1, r_args);
        }
        int is_addon_stock = cfg->unl_force_stock_parts_ai && car_id >= 0x54u;
        if (lvl == 0) {
            if (!is_addon_stock) {
                rand_part_if(c, self, 1, 0x17u);
                rand_part_if(c, self, 1, 0x2cu);
            }
            rand_part_if(c, self, 1, 0x42u);
        } else if (lvl == 1) {
            rand_part_if(c, self, 1, 0x4du);
        } else if (lvl >= 2) {
            if (!is_addon_stock) {
                rand_part_if(c, self, 1, 0x17u);
                rand_part_if(c, self, 1, 0x2cu);
                rand_part_if(c, self, 1, 0x3eu);
                rand_part_if(c, self, 1, 0x3fu);
            }
            rand_part_if(c, self, 1, 0x42u);
            rand_part_if(c, self, 1, 0x4du);
            rand_part_if(c, self, 1, 0x83u);
        }
    }
    ret_pop(c, ret, esp, 4u, 0u);
}

/* ---- BonusCarsHook suite -------------------------------------------------- */
void native_00590d40(X86 *c) {
    const ReduxConfig *cfg = redux_config_get();
    if (!cfg->unl_bonus_cars_hook || cfg->bonus_car_count <= 0) {
        fn_00590d40(c);
        return;
    }
    uint32_t self = c->r[R_ECX];
    fn_00590d40(c);
    if (self <= 0x10000u)
        return;
    /* Add any custom _BonusCars.ini presets not already created by vanilla loop. */
    for (int i = 0; i < cfg->bonus_car_count; ++i) {
        const ReduxBonusCarEntry *bc = &cfg->bonus_cars[i];
        if (!bc->preset[0] || bc->bonus_id < 0)
            continue;
        redux_write_guest_cstr(SLOT_STR_SCRATCH, bc->preset, 64u);
        uint32_t s_args[1] = {SLOT_STR_SCRATCH};
        uint32_t ph = redux_call_cdecl(c, 0x005af1c0u, 1, s_args);
        uint32_t f_args[1] = {ph};
        if (!redux_call_cdecl(c, FN_PRESET_FIND, 1, f_args))
            continue;
        int exists = 0;
        for (uint32_t r = 0; r < 0xc8u; ++r) {
            uint32_t rec_addr = self + r * 0x14u;
            uint32_t id = rd32(rec_addr);
            if (id == ph || (bc->car_record_id != 0xffffffffu && id == bc->car_record_id)) {
                wr32(rec_addr + 0x0cu, bc->category);
                exists = 1;
                break;
            }
        }
        if (exists)
            continue;
        redux_write_guest_cstr(SLOT_STR_SCRATCH, bc->preset, 64u);
        uint32_t c_args[1] = {SLOT_STR_SCRATCH};
        uint32_t rec = redux_call_thiscall(c, FN_CAR_REC_CREATE, self, 1, c_args);
        if (rec > 0x10000u) {
            if (bc->car_record_id != 0xffffffffu)
                wr32(rec + 0x00u, bc->car_record_id);
            wr32(rec + 0x0cu, bc->category);
        }
        redux_call_cdecl(c, FN_STREAM_TICK, 0, NULL);
    }
}

void native_0058a0d0(X86 *c) {
    const ReduxConfig *cfg = redux_config_get();
    if (rd8(UNLOCK_ALL_BYTE) != 0u) {
        ret_pop(c, rd32(c->r[R_ESP]), c->r[R_ESP], 4u, 1u);
        return;
    }
    if (!cfg->unl_bonus_cars_hook || cfg->bonus_car_count <= 0) {
        fn_0058a0d0(c);
        return;
    }
    uint32_t esp = c->r[R_ESP];
    uint32_t ret = rd32(esp);
    uint32_t preset_hash = rd32(esp + 4u);
    uint32_t car_rec_id = rd32(esp + 8u);
    uint32_t profile = rd32(esp + 12u);

    const ReduxBonusCarEntry *bc = find_bonus_by_hash(cfg, preset_hash, 1);
    if (!bc && car_rec_id != 0u) {
        uint32_t f_args[1] = {car_rec_id};
        uint32_t rec = redux_call_cdecl(c, FN_CAR_REC_FIND, 1, f_args);
        if (rec > 0x10000u) {
            for (int i = 0; i < cfg->bonus_car_count; ++i) {
                if (cfg->bonus_cars[i].car_record_id == car_rec_id &&
                    cfg->bonus_cars[i].category == 0x000f0008u) {
                    bc = &cfg->bonus_cars[i];
                    break;
                }
            }
        }
    }
    if (!bc || bc->unlock_type == -1) {
        fn_0058a0d0(c);
        return;
    }
    if (bc->ce_only && rd8(IS_BLACK_EDITION_BYTE) == 0u) {
        ret_pop(c, ret, esp, 4u, 0u);
        return;
    }
    uint32_t fe_db = rd32(FE_DB_PTR);
    uint32_t prof_ptr = (profile <= 1u && fe_db > 0x10000u) ? rd32(fe_db + 0x10u + profile * 4u)
                                                            : (fe_db > 0x10000u ? rd32(fe_db + 0x10u) : 0u);
    uint8_t cur_bl = (prof_ptr > 0x10000u) ? rd8(prof_ptr + 0xb0u) : 16u;
    uint32_t flags = (prof_ptr > 0x10000u) ? rd32(prof_ptr + 0xacu) : 0u;
    uint32_t unlocked = 0u;
    switch (bc->unlock_type) {
    case 0: unlocked = 1u; break;
    case 1: unlocked = (cur_bl < (uint8_t)bc->blacklist) ? 1u : 0u; break;
    case 2: unlocked = (flags & 0x8000u) != 0u; break;
    case 3: unlocked = (flags & 0x40000u) != 0u; break;
    case 4: unlocked = (flags & 0x10000u) != 0u; break;
    case 5:
    case 6: unlocked = (flags & 0x4000u) != 0u; break;
    default: fn_0058a0d0(c); return;
    }
    ret_pop(c, ret, esp, 4u, unlocked);
}

void native_00576ad0(X86 *c) {
    const ReduxConfig *cfg = redux_config_get();
    uint32_t esp = c->r[R_ESP];
    uint32_t preset_hash = rd32(esp + 4u);
    if (cfg->unl_bonus_cars_hook) {
        const ReduxBonusCarEntry *bc = find_bonus_by_hash(cfg, preset_hash, 1);
        if (bc) {
            ret_pop(c, rd32(esp), esp, 4u, bc->ce_only ? 1u : 0u);
            return;
        }
    }
    fn_00576ad0(c);
}

void native_007a3c00(X86 *c) {
    const ReduxConfig *cfg = redux_config_get();
    uint32_t esp = c->r[R_ESP];
    uint32_t preset_hash = rd32(esp + 4u);
    if (cfg->unl_bonus_cars_hook) {
        const ReduxBonusCarEntry *bc = find_bonus_by_hash(cfg, preset_hash, 1);
        if (bc) {
            ret_pop(c, rd32(esp), esp, 4u, (uint32_t)bc->blacklist);
            return;
        }
    }
    fn_007a3c00(c);
}

void native_007a3c70(X86 *c) {
    const ReduxConfig *cfg = redux_config_get();
    uint32_t esp = c->r[R_ESP];
    uint32_t preset_hash = rd32(esp + 4u);
    if (cfg->unl_bonus_cars_hook) {
        const ReduxBonusCarEntry *bc = find_bonus_by_hash(cfg, preset_hash, 1);
        if (bc) {
            if (bc->unlock_string[0]) {
                uint32_t h = redux_bstring_hash(bc->unlock_string);
                uint32_t l_args[1] = {h};
                if (redux_call_cdecl(c, FN_GET_LOC_STR_OPT, 1, l_args)) {
                    ret_pop(c, rd32(esp), esp, 4u, h);
                    return;
                }
            }
            const char *msg = "TEST";
            if (bc->ce_only && rd8(IS_BLACK_EDITION_BYTE) == 0u) {
                msg = "TEST";
            } else {
                switch (bc->unlock_type) {
                case 1: msg = "CARLOT_UNLOCK_MSG_01"; break;
                case 2: msg = "CARLOT_BONUSCAR_UNLOCK_MSG_01"; break;
                case 4: msg = "CARLOT_BONUSCAR_UNLOCK_MSG_02"; break;
                case 5: msg = "CARLOT_BONUSCAR_UNLOCK_MSG_03"; break;
                case 6: msg = "CARLOT_BONUSCAR_UNLOCK_MSG_04"; break;
                default: msg = "TEST"; break;
                }
            }
            ret_pop(c, rd32(esp), esp, 4u, redux_bstring_hash(msg));
            return;
        }
    }
    fn_007a3c70(c);
}

/* ---- Null-pointer guard (0x006e9e40) -------------------------------------- */
void native_006e9e40(X86 *c) {
    uint32_t self = c->r[R_ECX];
    if (self <= 0x10000u || rd32(self + 8u) == 0u || rd32(rd32(self + 8u)) == 0u) {
        ret_pop(c, rd32(c->r[R_ESP]), c->r[R_ESP], 4u, 0u);
        return;
    }
    fn_006e9e40(c);
}

/* ---- MyCarsBackroom (5 C hooks; 2 NOPs already in game.toml) -------------- */
void native_007a65c0(X86 *c) {
    fn_007a65c0(c);
    if (!redux_config_get()->unl_my_cars_backroom)
        return;
    if ((redux_call_cdecl(c, FN_IS_IN_BACKROOM, 0, NULL) & 0xffu) == 0u &&
        (redux_call_cdecl(c, FN_IS_MY_CARS, 0, NULL) & 0xffu) != 0u) {
        wr32(0x00905ed0u, 0x0089fa38u); /* ShoppingCart_QR.fng */
    }
}

void native_007a60e0(X86 *c) {
    if (!redux_config_get()->unl_my_cars_backroom) {
        fn_007a60e0(c);
        return;
    }
    if ((redux_call_cdecl(c, FN_IS_IN_BACKROOM, 0, NULL) & 0xffu) != 0u) {
        uint32_t z[1] = {0u};
        redux_call_cdecl(c, FN_SET_BACKROOM, 1, z);
        uint32_t s[1] = {(redux_call_cdecl(c, FN_IS_MY_CARS, 0, NULL) & 0xffu) ? 3u : 1u};
        uint32_t top = redux_call_cdecl(c, FN_FENG_GET_TOP, 1, s);
        if (top > 0x10000u)
            redux_call_thiscall(c, FN_FENG_SHOW_TOP, top, 0, NULL);
        ret_pop(c, rd32(c->r[R_ESP]), c->r[R_ESP], 4u, rd32(0x00905ea4u));
        return;
    }
    fn_007a60e0(c);
}

void native_007b1210(X86 *c) {
    uint32_t self = c->r[R_ECX];
    fn_007b1210(c);
    if (!redux_config_get()->unl_my_cars_backroom || self <= 0x10000u)
        return;
    uint32_t fe_db = rd32(FE_DB_PTR);
    if (fe_db > 0x10000u && (rd8(fe_db + 0x12cu) & 0x20u) != 0u &&
        (redux_call_cdecl(c, FN_IS_IN_BACKROOM, 0, NULL) & 0xffu) == 0u) {
        uint32_t f_args[2] = {rd32(self + 0x10u), 0xdc6ee739u};
        uint32_t obj = redux_call_cdecl(c, FN_FIND_OBJ, 2, f_args);
        if (obj > 0x10000u) {
            uint32_t s_args[1] = {obj};
            redux_call_cdecl(c, FN_SHOW_OBJ, 1, s_args);
        }
    }
}

void native_007bfc50(X86 *c) {
    if (!redux_config_get()->unl_my_cars_backroom ||
        (redux_call_cdecl(c, FN_IS_MY_CARS, 0, NULL) & 0xffu) == 0u) {
        fn_007bfc50(c);
        return;
    }
    uint32_t self = c->r[R_ECX];
    uint32_t esp = c->r[R_ESP];
    uint32_t ret = rd32(esp);
    uint8_t enter_br = (redux_call_cdecl(c, FN_IS_IN_BACKROOM, 0, NULL) & 0xffu) ? 0u : 1u;
    uint32_t br_args[1] = {enter_br};
    redux_call_cdecl(c, FN_SET_BACKROOM, 1, br_args);
    redux_call_thiscall(c, 0x007a66d0u, self, 1, br_args);
    uint32_t sel = rd32(self + 0x38u);
    uint32_t saved_idx = sel ? redux_vcall(c, self + 0x2cu, 0x24u, 1, &sel) : 0u;
    uint32_t mgr = rd32(FE_MGR_PTR);
    if (mgr > 0x10000u) {
        uint32_t m_args[3] = {enter_br ? 0xa1caff8du : 0x005c01c5u, rd32(self + 0x10u), 0u};
        redux_call_thiscall(c, FN_FENG_SEND_MSG, mgr, 3, m_args);
    }
    uint32_t slot[1] = {enter_br ? 4u : 3u};
    uint32_t top = redux_call_cdecl(c, FN_FENG_GET_TOP, 1, slot);
    if (top > 0x10000u)
        redux_call_thiscall(c, FN_FENG_SHOW_TOP, top, 0, NULL);
    redux_call_thiscall(c, 0x007a65c0u, self, 0, NULL);
    redux_vcall(c, self + 0x2cu, 0x0cu, 0, NULL);
    redux_vcall(c, self + 0x2cu, 0x3cu, 0, NULL);
    redux_call_thiscall(c, 0x007bcdb0u, self, 0, NULL);
    if (rd8(self + 0x129u) != 0u) {
        wr8(self + 0x2cu + 0xf0u, 0u);
        wr8(self + 0x2cu + 0xedu, 1u);
        wr8(self + 0x2cu + 0xeeu, 0u);
        wr32(self + 0x2cu + 0xe4u, 0u);
    }
    uint32_t s_args[1] = {saved_idx};
    redux_vcall(c, self + 0x2cu, 0x40u, 1, s_args);
    redux_vcall(c, self, 0x0cu, 0, NULL);
    ret_pop(c, ret, esp, 4u, 0u);
}

void native_007bfd30(X86 *c) {
    uint32_t msg = rd32(c->r[R_ESP] + 4u);
    if (redux_config_get()->unl_my_cars_backroom && msg == 0x911ab364u &&
        (redux_call_cdecl(c, FN_IS_IN_BACKROOM, 0, NULL) & 0xffu) != 0u) {
        /* Exit backroom cleanly using CustomizeMain toggle (0x007bfc50). */
        uint32_t self = c->r[R_ECX];
        uint32_t esp = c->r[R_ESP];
        uint32_t ret = rd32(esp);
        redux_call_thiscall(c, 0x007bfc50u, self, 0, NULL);
        ret_pop(c, ret, esp, 20u, 0u);
        return;
    }
    fn_007bfd30(c);
}

/* ---- ExtraCustomization suite --------------------------------------------- */
static void add_cat_opt(X86 *c, uint32_t self, uint32_t fng_ptr, const char *icon,
                        const char *name, uint32_t cat_id) {
    uint32_t args[4] = {fng_ptr, redux_bstring_hash(icon), redux_bstring_hash(name), cat_id};
    redux_call_thiscall(c, FN_ADD_CAT_OPTION, self, 4, args);
}

static void finish_cat_menu(X86 *c, uint32_t self, uint32_t back_fng, uint32_t hdr_hash) {
    wr32(self + 0x1b0u, hdr_hash);
    if (back_fng)
        wr32(self + 0x14cu, back_fng);
    if (rd8(self + 0x129u) != 0u) {
        wr8(self + 0x11cu, 0u);
        wr8(self + 0x119u, 1u);
        wr8(self + 0x11au, 0u);
        wr32(self + 0x110u, 0u);
    }
    uint32_t p[1] = {0u};
    redux_vcall(c, self + 0x2cu, 0x40u, 1, p);
}

void native_007bcdb0(X86 *c) {
    if (!redux_config_get()->unl_extra_customization) {
        fn_007bcdb0(c);
        return;
    }
    uint32_t self = c->r[R_ECX];
    uint32_t esp = c->r[R_ESP];
    uint32_t ret = rd32(esp);
    uint32_t fng = rd32(0x00905ea8u);
    int br = (redux_call_cdecl(c, FN_IS_IN_BACKROOM, 0, NULL) & 0xffu) != 0u;
    uint32_t p_args[4] = {fng, br ? 0x73272ed2u : 0x6e0ca66cu, 0x055dce1au, 0x801u};
    redux_call_thiscall(c, FN_ADD_CAT_OPTION, self, 4, p_args);
    uint32_t pf_args[4] = {fng, br ? 0xc61c8d3au : 0x3987d054u, 0xbaef8282u, 0x802u};
    uint32_t pf_opt = redux_call_thiscall(c, FN_ADD_CAT_OPTION, self, 4, pf_args);
    if (!br)
        wr32(self + 0x1a8u, pf_opt);
    uint32_t v_args[4] = {fng, br ? 0xe69d4f7cu : 0x3e31ba56u, 0xbfa7d7c4u, 0x803u};
    redux_call_thiscall(c, FN_ADD_CAT_OPTION, self, 4, v_args);
    ret_pop(c, ret, esp, 4u, 0u);
}

void native_007bc3c0(X86 *c) {
    const ReduxConfig *cfg = redux_config_get();
    if (!cfg->unl_extra_customization || cfg->rim_brand_count <= 0) {
        fn_007bc3c0(c);
        return;
    }
    uint32_t self = c->r[R_ECX];
    uint32_t esp = c->r[R_ESP];
    uint32_t ret = rd32(esp);
    uint32_t fng = rd32(0x00905ec0u);
    for (int i = 0; i < cfg->rim_brand_count; ++i) {
        const ReduxRimBrandEntry *rb = &cfg->rim_brands[i];
        if (!rb->texture[0] && !rb->string_label[0])
            continue;
        add_cat_opt(c, self, fng, rb->texture, rb->string_label, 0x702u + (uint32_t)i);
    }
    finish_cat_menu(c, self, rd32(0x00905ea8u), 0xe032d89eu);
    ret_pop(c, ret, esp, 4u, 0u);
}

void native_007bfbd0(X86 *c) {
    const ReduxConfig *cfg = redux_config_get();
    if (!cfg->unl_extra_customization) {
        fn_007bfbd0(c);
        return;
    }
    uint32_t self = c->r[R_ECX];
    uint32_t esp = c->r[R_ESP];
    uint32_t ret = rd32(esp);
    if (self <= 0x10000u) {
        fn_007bfbd0(c);
        return;
    }

    uint32_t cat = rd32(self + 0x150u);
    const ReduxCarIni *ci = current_car_ini(c);
    int br = (redux_call_cdecl(c, FN_IS_IN_BACKROOM, 0, NULL) & 0xffu) != 0u;

    if (cat == 0x801u) {
        if (br) {
            if (ci->body_kits)   add_cat_opt(c, self, rd32(0x00905eb0u), "MARKER_ICON_PARTS_BODYKITS", "CO_BODY_KITS", 0x101u);
            if (ci->spoilers)    add_cat_opt(c, self, rd32(0x00905eccu), "MARKER_ICON_PARTS_SPOILERS", "CO_SPOILERS", 0x102u);
            if (ci->rims)        add_cat_opt(c, self, rd32(0x00905eacu), "MARKER_ICON_PARTS_RIMS", "CO_RIMS", 0x103u);
            if (ci->hoods)       add_cat_opt(c, self, rd32(0x00905eb0u), "MARKER_ICON_PARTS_HOODS", "CO_HOODS", 0x104u);
            if (ci->roof_scoops) add_cat_opt(c, self, rd32(0x00905eb0u), "MARKER_ICON_PARTS_ROOFSCOOPS", "CO_ROOF_SCOOPS", 0x105u);
            finish_cat_menu(c, self, rd32(0x00905ea4u), 0x5d285ae7u);
        } else {
            if (ci->body_kits)       add_cat_opt(c, self, rd32(0x00905eb0u), "VISUAL_PART_BODY", "CO_BODY_KITS", 0x101u);
            if (ci->spoilers)        add_cat_opt(c, self, rd32(0x00905eccu), "VISUAL_PART_SPOILER", "CO_SPOILERS", 0x102u);
            if (ci->rims)            add_cat_opt(c, self, rd32(0x00905eacu), "VISUAL_PART_RIMS", "CO_RIMS", 0x103u);
            if (ci->hoods)           add_cat_opt(c, self, rd32(0x00905eb0u), "VISUAL_PART_HOOD", "CO_HOODS", 0x104u);
            if (ci->roof_scoops)     add_cat_opt(c, self, rd32(0x00905eb0u), "VISUAL_PART_ROOF_SCOOP", "CO_ROOF_SCOOPS", 0x105u);
            if (ci->interior)        add_cat_opt(c, self, rd32(0x00905eb0u), "VISUAL_PART_INTERIOR", "CO_INTERIOR", 0x106u);
            if (ci->roof)            add_cat_opt(c, self, rd32(0x00905eb0u), "VISUAL_PART_ROOF", "CO_ROOF", 0x107u);
            if (ci->brakes)          add_cat_opt(c, self, rd32(0x00905eb0u), "VISUAL_PART_BRAKE", "CO_BRAKES", 0x108u);
            if (ci->headlights)      add_cat_opt(c, self, rd32(0x00905eb0u), "VISUAL_PART_HEAD_LIGHTS", "CO_HEADLIGHTS", 0x109u);
            if (ci->taillights)      add_cat_opt(c, self, rd32(0x00905eb0u), "VISUAL_PART_TAIL_LIGHTS", "CO_TAILLIGHTS", 0x10au);
            if (ci->mirrors)         add_cat_opt(c, self, rd32(0x00905eb0u), "VISUAL_PART_SIDE_MIRROR", "CO_SIDE_MIRROR", 0x10bu);
            if (ci->attachments > 0) add_cat_opt(c, self, rd32(0x00905eacu), "VISUAL_PART_ATTACHMENT", "CO_ATTACHMENTS", 0x10cu);
            finish_cat_menu(c, self, rd32(0x00905ea4u), 0x055dce1au);
        }
    } else if (cat == 0x802u) {
        redux_call_thiscall(c, FN_SETUP_PERF, self, 0, NULL);
    } else if (cat == 0x803u) {
        if (br) {
            if (ci->paint)         add_cat_opt(c, self, rd32(0x00905ebcu), "MARKER_ICON_VISUAL_PAINT", "CO_PAINT", 0x301u);
            if (ci->vinyls)        add_cat_opt(c, self, rd32(0x00905eacu), "MARKER_ICON_VISUAL_VINYLS", "CO_VINYLS", 0x302u);
            if (ci->decals)        add_cat_opt(c, self, rd32(0x00905eacu), "MARKER_ICON_VISUAL_DECALS", "CO_DECALS", 0x305u);
            if (ci->custom_gauges) add_cat_opt(c, self, rd32(0x00905ec4u), "MARKER_ICON_VISUAL_HUD", "CO_CUSTOM_HUD", 0x307u);
            finish_cat_menu(c, self, rd32(0x00905ea4u), 0x10c3fe31u);
        } else {
            if (ci->paint)         add_cat_opt(c, self, rd32(0x00905ebcu), "PAINT_MOD_BASE", "CO_PAINT", 0x301u);
            if (ci->vinyls)        add_cat_opt(c, self, rd32(0x00905eacu), "VISUAL_PART_VINYL", "CO_VINYLS", 0x302u);
            if (ci->rim_paint)     add_cat_opt(c, self, rd32(0x00905ebcu), "PAINT_MOD_PART_RIMS", "CO_RIM_PAINT", 0x303u);
            if (ci->window_tint)   add_cat_opt(c, self, rd32(0x00905eb0u), "VISUAL_PART_WINDOW_TINTING", "CO_WINDOW_TINT", 0x304u);
            if (ci->decals)        add_cat_opt(c, self, rd32(0x00905eacu), "VISUAL_PART_DECALS", "CO_DECALS", 0x305u);
            if (ci->numbers)       add_cat_opt(c, self, SLOT_TMP_STR_NUMBERS, "VISUAL_PART_NUMBERS", "CO_NUMBERS", 0x306u);
            if (ci->custom_gauges) add_cat_opt(c, self, rd32(0x00905ec4u), "VISUAL_PART_HUDS", "CO_CUSTOM_HUD", 0x307u);
            if (ci->driver)        add_cat_opt(c, self, rd32(0x00905eb0u), "VISUAL_PART_DRIVER", "CO_DRIVER", 0x308u);
            if (ci->license_plate) add_cat_opt(c, self, rd32(0x00905eb0u), "VISUAL_PART_LICENSE_PLATE", "CO_LICENSE_PLATE", 0x309u);
            if (ci->tires)         add_cat_opt(c, self, rd32(0x00905eb0u), "VISUAL_PART_TIRE", "CO_TIRES", 0x314u);
            finish_cat_menu(c, self, rd32(0x00905ea4u), 0xbfa7d7c4u);
        }
    } else if (cat == 0x103u) {
        redux_call_thiscall(c, 0x007bc3c0u, self, 0, NULL);
    } else if (cat == 0x10cu) {
        int n = ci->attachments;
        if (n < 0) n = 0;
        if (n > 10) n = 10;
        char lbl[32];
        for (int i = 1; i <= n; ++i) {
            snprintf(lbl, sizeof lbl, "CO_ATTACHMENT_%d", i);
            add_cat_opt(c, self, rd32(0x00905eb0u), "VISUAL_PART_ATTACHMENT", lbl,
                        0x10cu + (uint32_t)i);
        }
        finish_cat_menu(c, self, rd32(0x00905ea8u), redux_bstring_hash("CO_ATTACHMENTS"));
    } else if (cat == 0x302u) {
        redux_call_thiscall(c, FN_SETUP_VINYLS, self, 0, NULL);
    } else if (cat == 0x305u) {
        uint32_t fng = rd32(0x00905eacu);
        if (ci->decals_windshield)    add_cat_opt(c, self, fng, "DECAL_ZONE_WINDSHIELD", "CO_DECAL_WINDSHIELD", 0x501u);
        if (ci->decals_rear_window)   add_cat_opt(c, self, fng, "DECAL_ZONE_REARWINDOW", "CO_DECAL_REAR_WINDOW", 0x502u);
        if (ci->decals_left_door)     add_cat_opt(c, self, fng, "DECAL_ZONE_LEFTDOOR", "CO_DECAL_LEFT_DOOR", 0x503u);
        if (ci->decals_right_door)    add_cat_opt(c, self, fng, "DECAL_ZONE_RIGHTDOOR", "CO_DECAL_RIGHT_DOOR", 0x504u);
        if (ci->decals_left_quarter)  add_cat_opt(c, self, fng, "DECAL_ZONE_LEFTPANEL", "CO_DECAL_LEFT_QUARTER", 0x505u);
        if (ci->decals_right_quarter) add_cat_opt(c, self, fng, "DECAL_ZONE_RIGHTPANEL", "CO_DECAL_RIGHT_QUARTER", 0x506u);
        finish_cat_menu(c, self, rd32(0x00905ea8u), 0x9de6e6e1u);
    } else if (cat >= 0x501u && cat <= 0x506u) {
        static const uint32_t kZoneSlot[6] = {0x46u, 0x47u, 0x48u, 0x49u, 0x4au, 0x4bu};
        static const int kZoneMax[6] = {8, 8, 6, 6, 8, 8};
        static const char *const kZoneIcon[6] = {
            "DECAL_ZONE_WINDSHIELD", "DECAL_ZONE_REARWINDOW", "DECAL_LEFTDOOR_SLOT%d",
            "DECAL_RIGHTDOOR_SLOT%d", "DECAL_ZONE_LEFTPANEL", "DECAL_ZONE_RIGHTPANEL",
        };
        uint32_t zi = cat - 0x501u;
        uint32_t car_id = redux_call_thiscall(c, FN_GET_CUR_CAR_ID, rd32(CUR_RIDE_PTR), 0, NULL);
        uint32_t p_args[2] = {car_id, kZoneSlot[zi]};
        uint32_t part = redux_call_thiscall(c, FN_GET_PART_FROM_RIDE, CUSTOMIZE_MGR_PTR, 2, p_args);
        int nd = part ? (int)get_part_attr_i(c, part, "NUM_DECALS", (uint32_t)kZoneMax[zi])
                      : kZoneMax[zi];
        if (nd > kZoneMax[zi]) nd = kZoneMax[zi];
        if (nd < 0) nd = 0;
        char lbl[32], icn[48];
        for (int i = 1; i <= nd; ++i) {
            snprintf(lbl, sizeof lbl, "CO_DECAL_SLOT_%d", i);
            snprintf(icn, sizeof icn, kZoneIcon[zi], i);
            add_cat_opt(c, self, rd32(0x00905eb8u), icn, lbl, 0x600u + (uint32_t)i);
        }
        finish_cat_menu(c, self, rd32(0x00905eacu), 0x74d1887du);
    } else {
        fn_007bfbd0(c);
        return;
    }

    redux_call_thiscall(c, FN_SET_INIT_OPT, self, 0, NULL);
    ret_pop(c, ret, esp, 4u, 0u);
}

void native_007a6e50(X86 *c) {
    const ReduxConfig *cfg = redux_config_get();
    if (cfg->unl_extra_customization && c->r[R_ECX] > 0x10000u) {
        int idx = (int)rd32(c->r[R_ECX] + 0x148u) - 0x702;
        if (idx >= 0 && idx < cfg->rim_brand_count && cfg->rim_brands[idx].brand[0]) {
            uint32_t esp = c->r[R_ESP];
            ret_pop(c, rd32(esp), esp, 4u, redux_bstring_hash(cfg->rim_brands[idx].brand));
            return;
        }
    }
    fn_007a6e50(c);
}

void native_007b26e0(X86 *c) {
    uint32_t self = c->r[R_ECX];
    fn_007b26e0(c);
    const ReduxConfig *cfg = redux_config_get();
    if (!cfg->unl_extra_customization || self <= 0x10000u)
        return;
    int idx = (int)rd32(self + 0x148u) - 0x702;
    if (idx >= 0 && idx < cfg->rim_brand_count && cfg->rim_brands[idx].no_rim_size) {
        static const uint32_t kArrows[2] = {0x4bf687bfu, 0x4bf5f2dcu};
        for (size_t i = 0; i < 2u; ++i) {
            uint32_t f_args[2] = {rd32(self + 0x10u), kArrows[i]};
            uint32_t obj = redux_call_cdecl(c, FN_FIND_OBJ, 2, f_args);
            if (obj > 0x10000u) {
                uint32_t h_args[1] = {obj};
                redux_call_cdecl(c, FN_HIDE_OBJ, 1, h_args);
            }
        }
    }
}

void native_007a5f40(X86 *c) {
    uint32_t esp = c->r[R_ESP];
    uint32_t slot = rd32(esp + 4u);
    const char *lbl = NULL;
    char att_lbl[24];
    if (slot >= 0x34u && slot <= 0x3du) {
        snprintf(att_lbl, sizeof att_lbl, "CO_ATTACHMENT_%u", slot - 0x34u + 1u);
        lbl = att_lbl;
    } else if (slot >= 0x53u && slot <= 0x5au) {
        lbl = "CO_DECAL_WINDSHIELD";
    } else if (slot >= 0x5bu && slot <= 0x62u) {
        lbl = "CO_DECAL_REAR_WINDOW";
    } else if (slot >= 0x63u && slot <= 0x68u) {
        lbl = "CO_DECAL_LEFT_DOOR";
    } else if (slot >= 0x6bu && slot <= 0x70u) {
        lbl = "CO_DECAL_RIGHT_DOOR";
    } else if (slot >= 0x73u && slot <= 0x7au) {
        lbl = "CO_DECAL_LEFT_QUARTER";
    } else if (slot >= 0x7bu && slot <= 0x82u) {
        lbl = "CO_DECAL_RIGHT_QUARTER";
    } else {
        switch (slot) {
        case 0x00u: lbl = "CO_ROOF"; break;
        case 0x17u: lbl = "CO_BODY_KITS"; break;
        case 0x18u: lbl = "CO_BRAKES"; break;
        case 0x1cu: lbl = "CO_INTERIOR"; break;
        case 0x1du: lbl = "CO_TAILLIGHTS"; break;
        case 0x1fu: lbl = "CO_HEADLIGHTS"; break;
        case 0x21u: lbl = "CO_SIDE_MIRROR"; break;
        case 0x2bu: lbl = "CO_DRIVER"; break;
        case 0x2cu: lbl = "CO_SPOILERS"; break;
        case 0x3eu: lbl = "CO_ROOF_SCOOPS"; break;
        case 0x3fu: lbl = "CO_HOODS"; break;
        case 0x40u: lbl = "CO_TIRES"; break;
        case 0x42u: lbl = "CO_RIMS"; break;
        case 0x45u: lbl = "CO_LICENSE_PLATE"; break;
        case 0x4cu: lbl = "CO_PAINT"; break;
        case 0x4du: lbl = "CO_VINYLS"; break;
        case 0x4eu: lbl = "CO_RIM_PAINT"; break;
        case 0x71u: lbl = "CO_NUMBERS"; break;
        case 0x83u: lbl = "CO_WINDOW_TINT"; break;
        case 0x84u: lbl = "CO_CUSTOM_HUD"; break;
        default: break;
        }
    }
    if (lbl) {
        ret_pop(c, rd32(esp), esp, 8u, redux_bstring_hash(lbl));
        return;
    }
    fn_007a5f40(c);
}

void native_007a7030(X86 *c) {
    uint32_t esp = c->r[R_ESP];
    uint32_t loc = rd32(esp + 4u);
    uint32_t cat = rd32(esp + 8u);
    int32_t n = (int32_t)cat - 0x601;
    int32_t res = -1;
    if (loc == 0x501u && n >= 0 && n <= 7) res = 0x53 + n;
    else if (loc == 0x502u && n >= 0 && n <= 7) res = 0x5b + n;
    else if (loc == 0x503u && n >= 0 && n <= 5) res = 0x63 + n;
    else if (loc == 0x504u && n >= 0 && n <= 5) res = 0x6b + n;
    else if (loc == 0x505u && n >= 0 && n <= 7) res = 0x73 + n;
    else if (loc == 0x506u && n >= 0 && n <= 7) res = 0x7b + n;
    ret_pop(c, rd32(esp), esp, 12u, (uint32_t)res);
}

void native_007b63a0(X86 *c) {
    uint32_t self = c->r[R_ECX];
    if (!redux_config_get()->unl_extra_customization || self <= 0x10000u) {
        fn_007b63a0(c);
        return;
    }
    uint32_t node = rd32(self + 0x54u);
    uint32_t item = node > 0x10000u ? rd32(node + 0x0cu) : 0u;
    if (item > 0x10000u && rd8(item + 0x1cu) == 0u) {
        uint32_t slot = rd32(item + 0x10u);
        int is_extra = (slot == 0x00u || slot == 0x17u || slot == 0x18u || slot == 0x1cu ||
                        slot == 0x1du || slot == 0x1fu || slot == 0x21u || slot == 0x2bu ||
                        (slot >= 0x34u && slot <= 0x3du) || slot == 0x40u || slot == 0x45u ||
                        slot == 0x83u || slot == 0x84u);
        if (is_extra) {
            uint32_t esp = c->r[R_ESP];
            uint32_t ret = rd32(esp);
            uint32_t part = rd32(item + 0x0cu);
            uint32_t cat_args[1] = {slot};
            uint32_t cat_hash = redux_call_thiscall(c, 0x007a5f40u, CUSTOMIZE_MGR_PTR, 1, cat_args);
            uint32_t c_args[1] = {cat_hash};
            uint32_t cat_str = redux_call_cdecl(c, FN_GET_LOC_STR, 1, c_args);
            uint32_t part_str = 0u;
            if (part > 0x10000u) {
                uint32_t lh = redux_bstring_hash("LANGUAGEHASH");
                uint32_t h_args[1] = {lh};
                if (redux_call_thiscall(c, FN_HAS_PART_ATTR, part, 1, h_args)) {
                    uint32_t g_args[1] = {lh};
                    uint32_t ph = redux_call_thiscall(c, FN_GET_PART_ATTR_S, part, 1, g_args);
                    uint32_t l_args[1] = {ph};
                    part_str = redux_call_cdecl(c, FN_GET_LOC_STR, 1, l_args);
                } else {
                    part_str = redux_call_thiscall(c, FN_GET_PART_DEBUG_NAME, part, 0, NULL);
                }
            }
            if (cat_str && part_str && rd32(self + 0x10u)) {
                int fr = (redux_call_cdecl(c, FN_GET_LANG, 0, NULL) == 1u);
                redux_write_guest_cstr(SLOT_STR_SCRATCH, fr ? "%s : %s" : "%s: %s", 16u);
                uint32_t buf = (esp - 0x100u) & ~0xfu;
                c->r[R_ESP] = buf;
                uint32_t s_args[5] = {buf, 127u, SLOT_STR_SCRATCH, cat_str, part_str};
                redux_call_cdecl(c, FN_BSNPRINTF, 5, s_args);
                uint32_t obj = redux_call_cdecl(c, FN_FIND_OBJ, 2,
                                                (uint32_t[]){rd32(self + 0x10u), 0x875f7899u});
                if (obj > 0x10000u)
                    redux_call_cdecl(c, 0x00515ca0u, 2, (uint32_t[]){obj, buf});
                c->r[R_ESP] = esp;
                ret_pop(c, ret, esp, 4u, 0u);
                return;
            }
        }
    }
    fn_007b63a0(c);
}

void native_007a50e0(X86 *c) {
    if (redux_config_get()->unl_extra_customization) {
        uint32_t esp = c->r[R_ESP];
        uint32_t cat = rd32(esp + 4u);
        if (cat < 0x101u || (cat >= 0x106u && cat <= 0x200u) ||
            (cat >= 0x308u && cat <= 0x401u) || cat >= 0x708u) {
            ret_pop(c, rd32(esp), esp, 8u, 0u);
            return;
        }
    }
    fn_007a50e0(c);
}

/* ---- Texture replacement hooks (0x00737d70, 0x00751860) ------------------- */
static uint32_t get_part_tex_name_hash(X86 *c, uint32_t part) {
    if (part <= 0x10000u || part >= GUEST_SIZE)
        return 0u;
    return get_part_attr_i(c, part, "TEXTURE_NAME", 0u);
}

void native_00737d70(X86 *c) {
    uint32_t self = c->r[R_ECX];
    fn_00737d70(c);
    const ReduxConfig *cfg = redux_config_get();
    if (!cfg->unl_extra_customization || cfg->unl_disable_tex_replacement || self <= 0x10000u)
        return;
    uint32_t ride = rd32(self + 0x84u);
    if (ride <= 0x10000u)
        return;

    uint32_t interior_tex = get_part_tex_name_hash(c, rd32(ride + 0xb8u));
    if (interior_tex) {
        uint32_t cid[1] = {rd32(ride)};
        uint32_t cname_ptr = redux_call_cdecl(c, FN_GET_CAR_NAME, 1, cid);
        char cname[32] = "";
        if (cname_ptr > 0x10000u)
            redux_read_guest_cstr(cname_ptr, cname, sizeof cname);
        char buf[64];
        snprintf(buf, sizeof buf, "%s_INTERIOR", cname);
        uint32_t base_h = redux_bstring_hash(buf);
        redux_write_guest_cstr(SLOT_STR_SCRATCH, "_N", 8u);
        uint32_t tex_n = redux_call_cdecl(c, FN_BSTRING_HASH2, 2,
                                          (uint32_t[]){SLOT_STR_SCRATCH, interior_tex});
        uint32_t base_n = redux_call_cdecl(c, FN_BSTRING_HASH2, 2,
                                           (uint32_t[]){SLOT_STR_SCRATCH, base_h});
        wr32(self + 0x2ccu, base_h);
        wr32(self + 0x2d0u, interior_tex);
        wr32(self + 0x2d4u, 0xffffffffu);
        wr32(self + 0x338u, base_n);
        wr32(self + 0x33cu, tex_n);
        wr32(self + 0x340u, 0xffffffffu);
    }

    uint32_t plate_tex = get_part_tex_name_hash(c, rd32(ride + 0x15cu));
    if (plate_tex) {
        wr32(self + 0x278u, 0x4c95c6f8u);
        wr32(self + 0x27cu, plate_tex);
        wr32(self + 0x280u, 0xffffffffu);
    }

    uint32_t tire_tex = get_part_tex_name_hash(c, rd32(ride + 0x148u));
    if (tire_tex) {
        wr32(self + 0x338u, 0xe4cea024u);
        wr32(self + 0x33cu, tire_tex);
        wr32(self + 0x340u, 0xffffffffu);
    }
}

void native_00751860(X86 *c) {
    uint32_t esp = c->r[R_ESP];
    uint32_t out_arr = rd32(esp + 4u);
    uint32_t ride = rd32(esp + 8u);
    fn_00751860(c);
    uint32_t count = c->r[R_EAX];
    const ReduxConfig *cfg = redux_config_get();
    if (!cfg->unl_extra_customization || cfg->unl_disable_tex_replacement || !out_arr ||
        ride <= 0x10000u || count == 0u || count > 0x57u)
        return;

    uint32_t interior_tex = get_part_tex_name_hash(c, rd32(ride + 0xb8u));
    if (!interior_tex)
        return;
    char cname[32];
    if (!current_car_name(rd32(ride), cname)[0])
        return;
    char buf[64];
    snprintf(buf, sizeof buf, "%s_INTERIOR", cname);
    uint32_t base_h = redux_bstring_hash(buf);
    redux_write_guest_cstr(SLOT_STR_SCRATCH, "_N", 8u);
    uint32_t base_n = redux_call_cdecl(c, FN_BSTRING_HASH2, 2,
                                       (uint32_t[]){SLOT_STR_SCRATCH, base_h});
    uint32_t tex_n = redux_call_cdecl(c, FN_BSTRING_HASH2, 2,
                                      (uint32_t[]){SLOT_STR_SCRATCH, interior_tex});
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t h = rd32(out_arr + i * 4u);
        if (h == base_h)
            wr32(out_arr + i * 4u, interior_tex);
        else if (h == base_n)
            wr32(out_arr + i * 4u, tex_n);
    }
}

/* ---- CarRenderInfo::UpdateWheelYRenderOffset (0x0074d780) ----------------- */
void native_0074d780(X86 *c) {
    uint32_t self = c->r[R_ECX];
    fn_0074d780(c);
    if (!redux_config_get()->unl_extra_customization || self <= 0x10000u)
        return;
    uint32_t ride = rd32(self + 0x84u);
    uint32_t body_part = ride > 0x10000u ? rd32(ride + 0xa4u) : 0u;
    if (body_part <= 0x10000u)
        return;
    uint32_t f_bits = redux_call_thiscall(c, FN_GET_PART_ATTR_F, body_part, 2,
                                          (uint32_t[]){redux_bstring_hash("FRONT_TIRE_OFFSET"), 0u});
    uint32_t r_bits = redux_call_thiscall(c, FN_GET_PART_ATTR_F, body_part, 2,
                                          (uint32_t[]){redux_bstring_hash("REAR_TIRE_OFFSET"), 0u});
    float fo = 0.0f, ro = 0.0f;
    memcpy(&fo, &f_bits, sizeof fo);
    memcpy(&ro, &r_bits, sizeof ro);
    if (fo != 0.0f) {
        redux_wr_f32(self + 0x110u, redux_rd_f32(self + 0x110u) + fo);
        redux_wr_f32(self + 0x114u, redux_rd_f32(self + 0x114u) + fo);
    }
    if (ro != 0.0f) {
        redux_wr_f32(self + 0x118u, redux_rd_f32(self + 0x118u) + ro);
        redux_wr_f32(self + 0x11cu, redux_rd_f32(self + 0x11cu) + ro);
    }
}

/* ---- Delegated Class (c) #1: CustomizeParts::Setup (0x007bd060) ----------- */
static int lookup_extra_part_cat(uint32_t cat, uint32_t *hdr, uint32_t *icon, uint32_t *slot) {
    if (cat >= 0x10du && cat <= 0x115u) {
        *hdr = 0xb81f39e9u + (cat - 0x10du);
        *icon = 0x5524b4d1u;
        *slot = 0x34u + (cat - 0x10du);
        return 1;
    }
    switch (cat) {
    case 0x106u: *hdr = 0xcbc529dcu; *icon = 0x524b1d74u; *slot = 0x1cu; return 1;
    case 0x107u: *hdr = 0xf86904c6u; *icon = 0x0294ec5eu; *slot = 0x00u; return 1;
    case 0x108u: *hdr = 0x91997ee8u; *icon = 0x54125a8du; *slot = 0x18u; return 1;
    case 0x109u: *hdr = 0xd16c070du; *icon = 0xf69ac384u; *slot = 0x1fu; return 1;
    case 0x10au: *hdr = 0xf9d99da5u; *icon = 0x2cbb2d1cu; *slot = 0x1du; return 1;
    case 0x10bu: *hdr = 0xd3dae7cfu; *icon = 0x0dd35467u; *slot = 0x21u; return 1;
    case 0x116u: *hdr = 0xbc067739u; *icon = 0x5524b4d1u; *slot = 0x3du; return 1;
    case 0x308u: *hdr = 0x964861fcu; *icon = 0xdb0c8f94u; *slot = 0x2bu; return 1;
    case 0x309u: *hdr = 0x3cc9a5c8u; *icon = 0xd68f9860u; *slot = 0x45u; return 1;
    case 0x314u: *hdr = 0x05aa9137u; *icon = 0x0295ebfcu; *slot = 0x40u; return 1;
    default: return 0;
    }
}

void native_007bd060(X86 *c) {
    uint32_t self = c->r[R_ECX];
    uint32_t hdr = 0u, icon = 0u, slot = 0u;
    if (!redux_config_get()->unl_extra_customization || self <= 0x10000u ||
        !lookup_extra_part_cat(rd32(self + 0x148u), &hdr, &icon, &slot)) {
        fn_007bd060(c);
        return;
    }

    uint32_t esp = c->r[R_ESP];
    uint32_t ret = rd32(esp);
    wr32(self + 0x15cu, hdr);
    uint32_t equipped = redux_call_thiscall(c, FN_GET_EQUIPPED_PART, CUSTOMIZE_MGR_PTR, 1, &slot);

    uint32_t list_hdr = (esp - 0x20u) & ~0xfu;
    c->r[R_ESP] = list_hdr;
    wr32(list_hdr + 0u, list_hdr);
    wr32(list_hdr + 4u, list_hdr);
    uint32_t gp_args[3] = {slot, list_hdr, 0u};
    redux_call_thiscall(c, FN_GET_PARTS_LIST, CUSTOMIZE_MGR_PTR, 3, gp_args);

    uint32_t sel_idx = 0u;
    uint32_t cur_idx = 1u;
    uint32_t node = rd32(list_hdr);
    while (node > 0x10000u && node != list_hdr) {
        uint32_t next = rd32(node);
        uint32_t prev = rd32(node + 4u);
        wr32(prev, next);
        wr32(next + 4u, prev);
        uint32_t item = node - 4u;
        uint32_t own_args[2] = {rd32(self + 0x148u), rd32(item + 0x14u)};
        uint32_t owned = redux_call_thiscall(c, FN_IS_PART_OWNED, CUSTOMIZE_MGR_PTR, 2, own_args);
        uint32_t part = rd32(item + 0x0cu);
        int32_t tier = (part > 0x10000u) ? (int32_t)(int8_t)(rd8(part + 0x05u) >> 5) : 0;
        uint32_t cost_args[2] = {item, 0u};
        uint32_t cost = redux_call_thiscall(c, FN_GET_PART_COST, CUSTOMIZE_MGR_PTR, 2, cost_args);
        uint32_t add_args[6] = {item, icon, (uint32_t)tier, 0u, owned, cost};
        redux_call_thiscall(c, FN_ADD_PART_ITEM, self, 6, add_args);
        if (equipped && part == equipped)
            sel_idx = cur_idx;
        ++cur_idx;
        node = rd32(list_hdr);
    }

    uint32_t pending = rd32(PENDING_SCROLL_IDX);
    if (rd8(self + 0x129u) != 0u) {
        wr8(self + 0x11cu, 0u);
        wr8(self + 0x119u, 1u);
        wr8(self + 0x11au, 0u);
        wr32(self + 0x110u, 0u);
    }
    uint32_t scroll[1] = {pending ? pending : sel_idx};
    redux_vcall(c, self + 0x2cu, 0x40u, 1, scroll);
    if (pending)
        wr32(PENDING_SCROLL_IDX, 0u);
    redux_vcall(c, self, 0x0cu, 0, NULL);
    redux_call_thiscall(c, FN_LIST_DTOR, list_hdr, 0, NULL);

    c->r[R_ESP] = esp;
    ret_pop(c, ret, esp, 4u, 0u);
}

/* ---- Delegated Class (c) #2: CustomizeParts::NotificationMessage (0x007b7380) */
void native_007b7380(X86 *c) {
    uint32_t self = c->r[R_ECX];
    uint32_t esp = c->r[R_ESP];
    uint32_t msg = rd32(esp + 4u);
    if (redux_config_get()->unl_extra_customization && msg == 0x911ab364u && self > 0x10000u) {
        uint32_t cat = rd32(self + 0x148u);
        if (cat >= 0x10du && cat <= 0x116u) {
            uint32_t ret = rd32(esp);
            redux_call_thiscall(c, FN_CUST_MGR_BACK, CUSTOMIZE_MGR_PTR, 0, NULL);
            uint32_t param = (0x10cu << 16) | rd32(self + 0x14cu);
            uint32_t s_args[4] = {rd32(0x00905eacu), param, 0u, 0u};
            redux_call_thiscall(c, FN_FENG_SWITCH_PKG, rd32(FE_MGR_PTR), 4, s_args);
            ret_pop(c, ret, esp, 20u, 0u);
            return;
        }
    }
    fn_007b7380(c);
}

/* ---- Delegated Class (c) #3: CustomizeRims::BuildRimList (0x007b7dd0) ------- */
void native_007b7dd0(X86 *c) {
    const ReduxConfig *cfg = redux_config_get();
    uint32_t self = c->r[R_ECX];
    int idx = (self > 0x10000u) ? ((int)rd32(self + 0x148u) - 0x702) : -1;
    if (!cfg->unl_extra_customization || idx < 0 || idx >= cfg->rim_brand_count ||
        !cfg->rim_brands[idx].no_rim_size) {
        fn_007b7dd0(c);
        return;
    }

    uint32_t esp = c->r[R_ESP];
    uint32_t ret = rd32(esp);
    int32_t req_sel = (int32_t)rd32(esp + 4u);

    redux_vcall(c, self + 0x2cu, 0x0cu, 0, NULL);
    redux_vcall(c, self + 0x2cu, 0x3cu, 0, NULL);
    uint32_t brand_hash = redux_call_thiscall(c, 0x007a6e50u, self, 0, NULL);

    uint32_t list_hdr = (esp - 0x20u) & ~0xfu;
    c->r[R_ESP] = list_hdr;
    wr32(list_hdr + 0u, list_hdr);
    wr32(list_hdr + 4u, list_hdr);
    uint32_t gp_args[3] = {0x42u, list_hdr, brand_hash};
    redux_call_thiscall(c, FN_GET_PARTS_LIST, CUSTOMIZE_MGR_PTR, 3, gp_args);

    uint32_t equipped = 0u;
    if (req_sel == -1) {
        uint32_t s = 0x42u;
        equipped = redux_call_thiscall(c, FN_GET_EQUIPPED_PART, CUSTOMIZE_MGR_PTR, 1, &s);
    }

    uint32_t sel_idx = 0u;
    uint32_t cur_idx = 1u;
    uint32_t node = rd32(list_hdr);
    while (node > 0x10000u && node != list_hdr) {
        uint32_t next = rd32(node);
        uint32_t prev = rd32(node + 4u);
        wr32(prev, next);
        wr32(next + 4u, prev);
        uint32_t item = node - 4u;
        /* Skip INNER_RADIUS filter for NoRimSize = 1 brands (Brand0). */
        uint32_t own_args[2] = {rd32(self + 0x148u), rd32(item + 0x14u)};
        uint32_t owned = redux_call_thiscall(c, FN_IS_PART_OWNED, CUSTOMIZE_MGR_PTR, 2, own_args);
        uint32_t part = rd32(item + 0x0cu);
        int32_t tier = (part > 0x10000u) ? (int32_t)(int8_t)(rd8(part + 0x05u) >> 5) : 0;
        uint32_t cost_args[2] = {item, 0u};
        uint32_t cost = redux_call_thiscall(c, FN_GET_PART_COST, CUSTOMIZE_MGR_PTR, 2, cost_args);
        uint32_t add_args[6] = {item, 0x0294d2a3u, (uint32_t)tier, 0u, owned, cost};
        redux_call_thiscall(c, FN_ADD_PART_ITEM, self, 6, add_args);
        if (equipped && part == equipped)
            sel_idx = cur_idx;
        ++cur_idx;
        node = rd32(list_hdr);
    }

    if (req_sel == -1)
        req_sel = (equipped && sel_idx) ? (int32_t)sel_idx : 1;
    uint32_t pending = rd32(PENDING_SCROLL_IDX);
    if (rd8(self + 0x129u) != 0u) {
        wr8(self + 0x2cu + 0xf0u, 0u);
        wr8(self + 0x2cu + 0xedu, 1u);
        wr8(self + 0x2cu + 0xeeu, 0u);
        wr32(self + 0x2cu + 0xe4u, 0u);
    }
    uint32_t scroll[1] = {pending ? pending : (uint32_t)req_sel};
    redux_vcall(c, self + 0x2cu, 0x40u, 1, scroll);
    if (pending)
        wr32(PENDING_SCROLL_IDX, 0u);
    redux_call_thiscall(c, FN_LIST_DTOR, list_hdr, 0, NULL);

    c->r[R_ESP] = esp;
    ret_pop(c, ret, esp, 8u, 0u);
}

void redux_unlimiter_apply_startup(void) {
    const ReduxConfig *cfg = redux_config_get();
    uint32_t max_rim_cat = 0x702u + (uint32_t)(cfg->rim_brand_count > 0 ? cfg->rim_brand_count - 1
                                                                        : 9);
    wr32(SLOT_MAX_RIM_CAT, max_rim_cat);
    redux_write_guest_cstr(SLOT_TMP_STR_NUMBERS, "Numbers.fng", 16u);
    if (cfg->unl_bonus_cars_hook)
        wr8(0x007bf95bu, 1u); /* preserve _BonusCars.ini order */

    fprintf(stderr,
            "[redux] Unlimiter active: ReplacementModel=%d TrafficCount=%d Manufs=%d CopStr=%d "
            "BonusCars=%d FNGFixes=%d RimBrands=%d (MaxRimCat=0x%x) MyCarsBackroom=%d "
            "ExtraCust=%d CopsDamageFix=%d ForceStockAI=%d\n",
            cfg->unl_replacement_model, cfg->unl_traffic_car_count, cfg->manuf_count,
            cfg->cop_str_count, cfg->bonus_car_count, cfg->fng_fix_count, cfg->rim_brand_count,
            max_rim_cat, cfg->unl_my_cars_backroom, cfg->unl_extra_customization,
            cfg->unl_addon_cops_damage_fix, cfg->unl_force_stock_parts_ai);
}
