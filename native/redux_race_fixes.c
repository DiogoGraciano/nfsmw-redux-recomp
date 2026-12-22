/* redux_race_fixes.c - native C implementation of NFSMWRaceFixes.asi:
 * - FN_0058fea0: DefaultQuickRaceOptions (fixes prior bug that wrote show_in_menu
 *   flags over QuickRaceOptions[0..8].laps!)
 * - FN_007aa900: QuickRaceModeSelectHook (real mode select carousel)
 * - FN_0056e090 / FN_0056e010: expanded mode icon/label hashes (incl. 9 & 10)
 * - FN_0056dd20: ApplyTrackOptionsToRaceParams (cop density, pursuit cond, traffic)
 * - FN_007ba7c0 + FN_007ac4f0 / FN_007ac580: QuickRaceTrackOptions::Setup with
 *   recomp-safe CopDensity & StartingPursuitCondition widgets on guest vtable 0x008b78c8
 * - FN_007ae8a0: ChallengeSeriesFixes (per-mode icon instead of hardcoded Tollbooth)
 * - FN_007aa8b0: LANFixes (clamp LAN race mode 4..8 -> Sprint, 3 -> Circuit)
 * - FN_0060e030: ShowCashbagMessage (Cashgrab "+%d" HUD toast) */
#include "redux_config.h"

#include <stdio.h>
#include <string.h>

void native_0058fea0(X86 *c);
void native_007aa900(X86 *c);
void native_0056e090(X86 *c);
void native_0056e010(X86 *c);
void native_0056dd20(X86 *c);
void native_007ba7c0(X86 *c);
void native_007ac4f0(X86 *c);
void native_007ac580(X86 *c);
void native_007ae8a0(X86 *c);
void native_007aa8b0(X86 *c);
void native_0060e030(X86 *c);

#define FE_DB_PTR              0x0091cf90u
#define FE_MGR_PTR             0x0091cadcu
#define GAME_RACE_PTR          0x0091e000u

#define VT_MODE_SELECT_ITEM    0x008b75b0u
#define VT_OPT_LAPS            0x008b788cu
#define VT_OPT_TRAFFIC         0x008b7850u
#define VT_OPT_OPPONENTS       0x008b779cu
#define VT_OPT_DIFFICULTY      0x008b77d8u
#define VT_OPT_CATCHUP         0x008b7814u
#define VT_OPT_CUSTOM          0x008b78c8u /* Track Direction vtable reused for custom widgets */
#define VT_CS_EVENT_ITEM       0x008b79d4u

#define PAD_LEFT_MSG           0x9120409eu
#define PAD_RIGHT_MSG          0xb5971bf1u

#define FN_ALLOC               0x00652ad0u /* cdecl (size) */
#define FN_DEF_TRACK           0x0057fb50u /* cdecl 0 args */
#define FN_MODE_ITEM_CTOR      0x00586fa0u /* thiscall (icon_h, label_h, 0), ret 0xc */
#define FN_ADD_OPTION          0x00573960u /* thiscall (item), ret 4 */
#define FN_GET_MENU_COUNT      0x00571e80u /* cdecl (pkg) */
#define FN_FENG_SEND_MSG       0x00516c90u /* thiscall (msg, pkg, 0), ret 0xc */
#define FN_FENG_SEND_MSG2      0x00516c50u /* thiscall (msg, arg, 0xff), ret 0xc */
#define FN_GET_QR_OPTS         0x0056dbe0u /* thiscall (0xb), ret 4 */
#define FN_SET_RP_LAPS         0x005e9a70u /* thiscall (laps), ret 4 */
#define FN_SET_RP_COPS         0x005e9b80u /* thiscall (bool), ret 4 */
#define FN_SET_RP_PARAM        0x005e74c0u /* thiscall (hash, &val, 0), ret 0xc */
#define FN_SET_RP_OPPS         0x005dce60u /* thiscall (opps), ret 4 */
#define FN_SET_RP_CATCHUP      0x005e9b60u /* thiscall (bool), ret 4 */
#define FN_SET_RP_DIFF         0x005e9ae0u /* thiscall (diff), ret 4 */
#define FN_SET_RP_TRAFFIC      0x005e9a90u /* thiscall (traffic), ret 4 */
#define FN_SET_RP_DIR          0x005dce50u /* thiscall (dir), ret 4 */
#define FN_IS_ONLINE1          0x00605480u /* cdecl 0 args */
#define FN_IS_ONLINE2          0x00605460u /* cdecl 0 args */
#define FN_GET_RACE_TYPE       0x005faa20u /* thiscall 0 args */
#define FN_GET_EVENT_CAT       0x005fa9a0u /* thiscall 0 args */
#define FN_GET_EVENT_NAME      0x005fb990u /* thiscall 0 args */
#define FN_GET_EVENT_ICON      0x0056dea0u /* thiscall (cat, 1), ret 8 */
#define FN_GET_EVENT_STR       0x0057fdc0u /* thiscall (name), ret 4 */
#define FN_CS_ITEM_CTOR        0x005881c0u /* thiscall (icon, str), ret 8 */
#define FN_CS_ADD_ITEM         0x0059bd30u /* thiscall (item), ret 4 */
#define FN_SET_HEADER_HASH     0x00525220u /* cdecl (pkg, obj_hash, str_hash) */
#define FN_WIDGET_CTOR         0x00589300u /* thiscall (1), ret 4 */
#define FN_ADD_WIDGET          0x00588570u /* thiscall (w, 1), ret 8 */
#define FN_FIND_COLOR          0x005af1c0u /* cdecl (str) */
#define FN_WIDGET_REFRESH      0x00589440u /* thiscall 0 args */
#define FN_SET_LABEL_HASH      0x00515c00u /* cdecl (obj, hash) */
#define FN_SET_LABEL_PRINTF    0x00515d70u /* cdecl (obj, fmt, arg) */
#define FN_MENU_FINALIZE       0x005a5ea0u /* thiscall (0), ret 4 */
#define FN_GET_INTERFACE       0x005d59f0u /* thiscall (id), ret 4 */

/* Custom widget side-table (0 host pointers in guest memory!). */
typedef struct {
    uint32_t widget_ptr;
    int kind; /* 1 = CopDensity, 2 = StartingPursuitCondition */
} RfCustomWidget;

#define RF_MAX_CUSTOM_WIDGETS 16
static RfCustomWidget s_custom_widgets[RF_MAX_CUSTOM_WIDGETS];
static int s_custom_widget_count = 0;
static uint8_t s_rf_pursuit_cond[12] = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};

static void register_custom_widget(uint32_t w, int kind) {
    if (s_custom_widget_count < RF_MAX_CUSTOM_WIDGETS) {
        s_custom_widgets[s_custom_widget_count].widget_ptr = w;
        s_custom_widgets[s_custom_widget_count].kind = kind;
        ++s_custom_widget_count;
    }
}

static int find_custom_widget_kind(uint32_t w) {
    for (int i = 0; i < s_custom_widget_count; ++i) {
        if (s_custom_widgets[i].widget_ptr == w)
            return s_custom_widgets[i].kind;
    }
    return 0;
}

static uint32_t mode_icon_hash(uint32_t mode) {
    switch (mode) {
    case 0u:  return 0x2521e5ebu; /* Sprint */
    case 1u:  return 0xe9638d3eu; /* Circuit */
    case 2u:  return 0xaaab31e9u; /* Drag */
    case 3u:  return 0x3a015595u; /* Lap Knockout */
    case 4u:  return 0x1a091045u; /* Tollbooth */
    case 5u:  return 0x66c9a7b6u; /* Speedtrap */
    case 6u:  return 0x97c5b6a0u; /* Token Pickup */
    case 7u:  return 0xce985a7au; /* Cashgrab */
    case 8u:  return 0x9a962438u; /* Challenge */
    case 9u:  return 0x66c9a7b6u; /* Speedtrap (variant) */
    case 10u: return 0x1a091045u; /* Tollbooth (variant) */
    default:  return 0x9a962438u;
    }
}

/* cFrontendDatabase::DefaultQuickRaceOptions (0x0058fea0, thiscall, ret 0).
 * Fixes prior bug where show_in_menu flags were written over QuickRaceOptions[].laps. */
void native_0058fea0(X86 *c) {
    const ReduxConfig *cfg = redux_config_get();
    if (!cfg->rf_track_options_hook) {
        fn_0058fea0(c);
        return;
    }
    uint32_t self = c->r[R_ECX];
    uint32_t esp = c->r[R_ESP];
    uint32_t ret = rd32(esp);
    if (self > 0x10000u && self + 0x20u + 11u * 0x18u < GUEST_SIZE) {
        uint32_t def_track = redux_call_cdecl(c, FN_DEF_TRACK, 0, NULL);
        for (uint32_t i = 0; i < 11u; ++i) {
            uint32_t rec = self + 0x20u + i * 0x18u;
            wr32(rec + 0x00u, 0x03000001u); /* laps=1, dir=0, b2=0, opps=3 */
            wr32(rec + 0x04u, 0x01010001u); /* diff=1, cop_density=0, traffic=1, catchup=1 */
            wr16(rec + 0x08u, 0x0300u);     /* cops=0, b9=3 */
            wr32(rec + 0x0cu, def_track);
            wr32(rec + 0x10u, def_track);
        }
        uint8_t ko_opps = rd8(self + 0x6bu);
        wr8(self + 0x20u, 1u);     /* Sprint laps = 1 */
        wr8(self + 0x50u, 1u);     /* Drag laps = 1 */
        wr8(self + 0x98u, 1u);     /* Speedtrap laps = 1 */
        wr8(self + 0x80u, 1u);     /* Tollbooth laps = 1 */
        wr8(self + 0x68u, ko_opps);/* KO laps = KO opponents */
        wr8(self + 0x83u, 0u);     /* Tollbooth opps = 0 */
    }
    c->eip = ret;
    c->r[R_ESP] = esp + 4u;
}

/* QuickRaceModeSelectHook (0x007aa900, thiscall, ret 0). */
void native_007aa900(X86 *c) {
    const ReduxConfig *cfg = redux_config_get();
    if (!cfg->rf_mode_select_hook) {
        fn_007aa900(c);
        return;
    }
    uint32_t self = c->r[R_ECX];
    uint32_t esp = c->r[R_ESP];
    uint32_t ret = rd32(esp);
    if (self <= 0x10000u || self + 0x130u >= GUEST_SIZE) {
        fn_007aa900(c);
        return;
    }

    static const struct {
        uint32_t mode_id;
        const char *icon;
        const char *label;
    } kCarousel[9] = {
        {1u, "MODE_ICON_CIRCUIT", "RACETYPES_CIRCUIT"},
        {0u, "MODE_ICON_SPRINT", "RACETYPES_SPRINT"},
        {2u, "MODE_ICON_DRAG", "RACETYPES_DRAG"},
        {4u, "MILESTONE_TOLLBOOTH", "RACETYPES_TOLLBOOTH"},
        {8u, "MODE_ICON_CHALLENGE_SERIES", "RACETYPES_CHALLENGE"},
        {3u, "MODE_ICON_LAP_KNOCKOUT", "RACETYPES_KNOCKOUT"},
        {5u, "MILESTONE_SPEEDTRAP", "RACETYPES_SPEEDTRAP"},
        {7u, "MODE_ICON_MULTIPOINT_CASHGRAB", "RACETYPES_CASH_GRAB"},
        {6u, "MODE_ICON_MULTIPOINT_TOKEN", "RACETYPES_TOKEN_PICKUP"},
    };

    for (size_t i = 0; i < 9u; ++i) {
        uint32_t mid = kCarousel[i].mode_id;
        if (mid >= REDUX_RF_MODE_COUNT || !cfg->rf_modes[mid].show_in_menu)
            continue;
        uint32_t alloc_args[1] = {0x50u};
        uint32_t item = redux_call_cdecl(c, FN_ALLOC, 1, alloc_args);
        if (!item)
            continue;
        uint32_t ctor_args[3] = {redux_bstring_hash(kCarousel[i].icon),
                                 redux_bstring_hash(kCarousel[i].label), 0u};
        redux_call_thiscall(c, FN_MODE_ITEM_CTOR, item, 3, ctor_args);
        wr32(item + 0x00u, VT_MODE_SELECT_ITEM);
        wr32(item + 0x4cu, mid);
        uint32_t add_args[1] = {item};
        redux_call_thiscall(c, FN_ADD_OPTION, self, 1, add_args);
    }

    uint32_t pkg = rd32(self + 0x10u);
    uint32_t cnt_args[1] = {pkg};
    uint32_t cnt = redux_call_cdecl(c, FN_GET_MENU_COUNT, 1, cnt_args);
    if (rd8(self + 0x129u) != 0u) {
        wr8(self + 0x11cu, 0u);
        wr16(self + 0x119u, 1u);
        wr32(self + 0x110u, 0u);
    }
    uint32_t sel_args[1] = {cnt};
    redux_vcall(c, self + 0x2cu, 0x40u, 1, sel_args);

    uint32_t mgr = rd32(FE_MGR_PTR);
    uint32_t res = 0u;
    if (mgr > 0x10000u) {
        uint32_t m_args[3] = {0x21828323u, pkg, 0u};
        res = redux_call_thiscall(c, FN_FENG_SEND_MSG, mgr, 3, m_args);
    }
    c->r[R_EAX] = res;
    c->eip = ret;
    c->r[R_ESP] = esp + 4u;
}

/* Mode icon texture hash (0x0056e090, stdcall, ret 0x4). */
void native_0056e090(X86 *c) {
    uint32_t esp = c->r[R_ESP];
    uint32_t mode = rd32(esp + 4u);
    uint32_t hash = 0u;
    int handled = 0;

    if (mode >= 6u && mode <= 10u) {
        hash = mode_icon_hash(mode);
        handled = 1;
    } else if (mode > 10u) {
        hash = 0u;
        handled = 1;
    }

    if (handled) {
        c->r[R_EAX] = hash;
        c->eip = rd32(esp);
        c->r[R_ESP] = esp + 8u;
        return;
    }
    fn_0056e090(c);
}

/* Mode label string hash (0x0056e010, stdcall, ret 0x4). */
void native_0056e010(X86 *c) {
    uint32_t esp = c->r[R_ESP];
    uint32_t mode = rd32(esp + 4u);
    uint32_t hash = 0u;
    int handled = 0;

    if (mode == 6u) {
        hash = 0x634ba8dau; /* Token Pickup */
        handled = 1;
    } else if (mode == 7u) {
        hash = 0x0d0c9448u; /* Cashgrab */
        handled = 1;
    } else if (mode == 8u) {
        hash = 0x213cc8d1u; /* Challenge */
        handled = 1;
    }

    if (handled) {
        c->r[R_EAX] = hash;
        c->eip = rd32(esp);
        c->r[R_ESP] = esp + 8u;
        return;
    }
    fn_0056e010(c);
}

/* QuickRace::ApplyTrackOptionsToRaceParams (0x0056dd20, thiscall, ret 8). */
void native_0056dd20(X86 *c) {
    const ReduxConfig *cfg = redux_config_get();
    if (!cfg->rf_track_options_hook) {
        fn_0056dd20(c);
        return;
    }
    uint32_t self = c->r[R_ECX];
    uint32_t esp = c->r[R_ESP];
    uint32_t ret = rd32(esp);
    uint32_t rp = rd32(esp + 4u);
    uint32_t opts = rd32(esp + 8u);
    if (self <= 0x10000u || rp <= 0x10000u || opts <= 0x10000u) {
        c->r[R_EAX] = opts ? opts : rp;
        c->eip = ret;
        c->r[R_ESP] = esp + 12u;
        return;
    }

    uint32_t mode = rd32(self + 0x18u);
    uint32_t laps = (mode == 1u || mode == 3u) ? (uint32_t)rd8(opts + 0x04u) : 1u;
    uint32_t l_args[1] = {laps};
    redux_call_thiscall(c, FN_SET_RP_LAPS, rp, 1, l_args);

    if (mode == 8u) {
        uint32_t c_args[1] = {1u};
        redux_call_thiscall(c, FN_SET_RP_COPS, rp, 1, c_args);
        wr32(SLOT_VEC_SCRATCH, 100u);
        uint32_t p_args[3] = {0xdbc08d32u, SLOT_VEC_SCRATCH, 0u};
        redux_call_thiscall(c, FN_SET_RP_PARAM, rp, 3, p_args);
        uint32_t o_args[1] = {0u};
        redux_call_thiscall(c, FN_SET_RP_OPPS, rp, 1, o_args);
    } else {
        uint32_t cops = rd8(opts + 0x0cu) != 0u ? 1u : 0u;
        uint32_t c_args[1] = {cops};
        redux_call_thiscall(c, FN_SET_RP_COPS, rp, 1, c_args);
        if (cops) {
            static const uint32_t kCopDensity[4] = {0u, 33u, 66u, 100u};
            uint8_t cd = rd8(opts + 0x09u);
            wr32(SLOT_VEC_SCRATCH, kCopDensity[cd < 4u ? cd : 3u]);
            uint32_t p_args[3] = {0xdbc08d32u, SLOT_VEC_SCRATCH, 0u};
            redux_call_thiscall(c, FN_SET_RP_PARAM, rp, 3, p_args);

            uint32_t cond = (mode < 12u) ? (uint32_t)s_rf_pursuit_cond[mode] : 1u;
            wr32(rp + 0x20u, cond);
            wr32(SLOT_VEC_SCRATCH + 4u, cond);
            uint32_t p2_args[3] = {0xe4211f4fu, SLOT_VEC_SCRATCH + 4u, 0u};
            redux_call_thiscall(c, FN_SET_RP_PARAM, rp, 3, p2_args);
        }
        uint32_t opps = (mode == 6u) ? 0u : (uint32_t)rd8(opts + 0x07u);
        uint32_t o_args[1] = {opps};
        redux_call_thiscall(c, FN_SET_RP_OPPS, rp, 1, o_args);
    }

    uint32_t cu_args[1] = {rd8(opts + 0x0bu) != 0u ? 1u : 0u};
    redux_call_thiscall(c, FN_SET_RP_CATCHUP, rp, 1, cu_args);
    uint32_t df_args[1] = {(uint32_t)rd8(opts + 0x08u)};
    redux_call_thiscall(c, FN_SET_RP_DIFF, rp, 1, df_args);

    uint8_t tr = rd8(opts + 0x0au);
    int traffic_tbl[4] = {0, cfg->eo_traffic_low, cfg->eo_traffic_med, cfg->eo_traffic_high};
    uint32_t tr_args[1] = {(uint32_t)(tr < 4u ? traffic_tbl[tr] : traffic_tbl[3])};
    redux_call_thiscall(c, FN_SET_RP_TRAFFIC, rp, 1, tr_args);

    uint32_t dr_args[1] = {rd8(opts + 0x05u) == 1u ? 1u : 0u};
    redux_call_thiscall(c, FN_SET_RP_DIR, rp, 1, dr_args);

    c->r[R_EAX] = rp;
    c->eip = ret;
    c->r[R_ESP] = esp + 12u;
}

static uint32_t add_track_option_widget(X86 *c, uint32_t self, uint32_t vtable_va, int custom_kind) {
    uint32_t a_args[1] = {0x5cu};
    uint32_t w = redux_call_cdecl(c, FN_ALLOC, 1, a_args);
    if (!w)
        return 0u;
    uint32_t ctor_args[1] = {1u};
    redux_call_thiscall(c, FN_WIDGET_CTOR, w, 1, ctor_args);
    wr32(w + 0x00u, vtable_va);
    if (custom_kind)
        register_custom_widget(w, custom_kind);
    uint32_t add_args[2] = {w, 1u};
    redux_call_thiscall(c, FN_ADD_WIDGET, self, 2, add_args);
    return w;
}

/* QuickRaceTrackOptions::Setup (0x007ba7c0, thiscall, ret 0). */
void native_007ba7c0(X86 *c) {
    const ReduxConfig *cfg = redux_config_get();
    s_custom_widget_count = 0;
    if (!cfg->rf_track_options_hook) {
        fn_007ba7c0(c);
        return;
    }
    int is_online = ((redux_call_cdecl(c, FN_IS_ONLINE1, 0, NULL) & 0xffu) != 0u) ||
                    ((redux_call_cdecl(c, FN_IS_ONLINE2, 0, NULL) & 0xffu) != 0u);
    if (is_online) {
        fn_007ba7c0(c);
        return;
    }

    uint32_t self = c->r[R_ECX];
    uint32_t esp = c->r[R_ESP];
    uint32_t ret = rd32(esp);
    uint32_t fe_db = rd32(FE_DB_PTR);
    if (self <= 0x10000u || fe_db <= 0x10000u) {
        fn_007ba7c0(c);
        return;
    }

    static const char *const kTitles[9] = {
        "SPRINT_OPTIONS",       "CIRCUIT_OPTIONS",   "DRAG_OPTIONS",
        "KNOCKOUT_OPTIONS",     "TOLLBOOTH_OPTIONS", "SPEEDTRAP_OPTIONS",
        "TOKEN_PICKUP_OPTIONS", "CASHGRAB_OPTIONS",  "CHALLENGE_OPTIONS",
    };
    uint32_t ev = rd32(self + 0x128u);
    uint32_t mode = ev ? redux_call_thiscall(c, FN_GET_RACE_TYPE, ev, 0, NULL)
                       : rd32(fe_db + 0x18u);
    const char *title = (mode < 9u) ? kTitles[mode] : "OL_RACE_TRACK_OPTIONS";
    uint32_t hdr_args[3] = {rd32(self + 0x10u), 0x42adb44cu, redux_bstring_hash(title)};
    redux_call_cdecl(c, FN_SET_HEADER_HASH, 3, hdr_args);

    mode = rd32(fe_db + 0x18u);
    int opps_ok = !((rd8(fe_db + 0x12cu) & 4u) && rd8(fe_db) == 2u);
    const ReduxRaceModeCfg *mc = (mode < REDUX_RF_MODE_COUNT) ? &cfg->rf_modes[mode] : NULL;

    if (mode == 1u || mode == 3u) {
        uint32_t lw = add_track_option_widget(c, self, VT_OPT_LAPS, 0);
        if (mode == 3u && !cfg->eo_unfreeze_ko && lw) {
            redux_write_guest_cstr(SLOT_STR_SCRATCH, "GREY", 16u);
            uint32_t f_args[1] = {SLOT_STR_SCRATCH};
            wr32(self + 0x160u, redux_call_cdecl(c, FN_FIND_COLOR, 1, f_args));
            redux_call_thiscall(c, FN_WIDGET_REFRESH, self, 0, NULL);
        }
    }

    if (mode != 2u || (mc && mc->traffic_level))
        add_track_option_widget(c, self, VT_OPT_TRAFFIC, 0);

    if (mode == 8u) {
        if (mc && mc->starting_pursuit_cond)
            add_track_option_widget(c, self, VT_OPT_CUSTOM, 2);
    } else if (opps_ok) {
        if (mode == 4u) {
            if (mc && mc->num_opponents) {
                add_track_option_widget(c, self, VT_OPT_OPPONENTS, 0);
                add_track_option_widget(c, self, VT_OPT_DIFFICULTY, 0);
                add_track_option_widget(c, self, VT_OPT_CATCHUP, 0);
            }
        } else if (mode != 6u) {
            add_track_option_widget(c, self, VT_OPT_OPPONENTS, 0);
            add_track_option_widget(c, self, VT_OPT_DIFFICULTY, 0);
            add_track_option_widget(c, self, VT_OPT_CATCHUP, 0);
        }
        if (mc && mc->cop_density)
            add_track_option_widget(c, self, VT_OPT_CUSTOM, 1);
        if (mc && mc->starting_pursuit_cond)
            add_track_option_widget(c, self, VT_OPT_CUSTOM, 2);
    }

    uint32_t fin_args[1] = {0u};
    redux_call_thiscall(c, FN_MENU_FINALIZE, self, 1, fin_args);
    c->eip = ret;
    c->r[R_ESP] = esp + 4u;
}

/* Custom widget Act ([0x008b78c8 + 0x04] = 0x007ac4f0, thiscall, ret 8). */
void native_007ac4f0(X86 *c) {
    uint32_t self = c->r[R_ECX];
    int kind = find_custom_widget_kind(self);
    if (!kind) {
        fn_007ac4f0(c);
        return;
    }
    uint32_t esp = c->r[R_ESP];
    uint32_t ret = rd32(esp);
    uint32_t arg0 = rd32(esp + 4u);
    uint32_t msg = rd32(esp + 8u);
    uint32_t fe_db = rd32(FE_DB_PTR);
    if (fe_db <= 0x10000u) {
        c->eip = ret;
        c->r[R_ESP] = esp + 12u;
        return;
    }
    uint32_t q_args[1] = {0x0bu};
    uint32_t opts = redux_call_thiscall(c, FN_GET_QR_OPTS, fe_db, 1, q_args);
    uint8_t mode = rd8(fe_db + 0x18u);
    if (opts <= 0x10000u) {
        c->eip = ret;
        c->r[R_ESP] = esp + 12u;
        return;
    }

    if (kind == 1) {
        uint8_t val = rd8(opts + 0x09u);
        uint8_t lo = (mode == 8u) ? 1u : 0u;
        if (msg == PAD_LEFT_MSG)
            val = (val <= lo) ? 3u : (uint8_t)(val - 1u);
        else if (msg == PAD_RIGHT_MSG)
            val = (val >= 3u) ? lo : (uint8_t)(val + 1u);
        wr8(opts + 0x09u, val);
        wr8(opts + 0x0cu, (mode == 8u || val != 0u) ? 1u : 0u);
        if (val == 0u && mode < 12u) {
            s_rf_pursuit_cond[mode] = 1u;
            uint32_t mgr = rd32(FE_MGR_PTR);
            if (mgr > 0x10000u) {
                uint32_t m_args[3] = {0x92b703b5u, arg0, 0xffu};
                redux_call_thiscall(c, FN_FENG_SEND_MSG2, mgr, 3, m_args);
            }
        }
    } else if (kind == 2 && mode < 12u) {
        const ReduxConfig *cfg = redux_config_get();
        int lo = cfg->rf_min_pursuit_cond > 0 ? cfg->rf_min_pursuit_cond : 1;
        int hi = cfg->rf_max_pursuit_cond >= lo ? cfg->rf_max_pursuit_cond : 5;
        if (rd8(opts + 0x09u) == 0u) {
            s_rf_pursuit_cond[mode] = 1u;
        } else {
            int val = (int)s_rf_pursuit_cond[mode];
            if (msg == PAD_LEFT_MSG)
                val = (val <= lo) ? hi : (val - 1);
            else if (msg == PAD_RIGHT_MSG)
                val = (val >= hi) ? lo : (val + 1);
            s_rf_pursuit_cond[mode] = (uint8_t)val;
        }
    }

    wr8(self + 0x2au, 1u);
    uint32_t u_args[1] = {msg};
    redux_vcall(c, self, 0x38u, 1, u_args);
    redux_vcall(c, self, 0x0cu, 0, NULL);

    c->eip = ret;
    c->r[R_ESP] = esp + 12u;
}

/* Custom widget Draw ([0x008b78c8 + 0x0c] = 0x007ac580, thiscall, ret 0). */
void native_007ac580(X86 *c) {
    uint32_t self = c->r[R_ECX];
    int kind = find_custom_widget_kind(self);
    if (!kind) {
        fn_007ac580(c);
        return;
    }
    uint32_t esp = c->r[R_ESP];
    uint32_t ret = rd32(esp);
    uint32_t fe_db = rd32(FE_DB_PTR);
    if (fe_db > 0x10000u) {
        uint32_t q_args[1] = {0x0bu};
        uint32_t opts = redux_call_thiscall(c, FN_GET_QR_OPTS, fe_db, 1, q_args);
        uint8_t mode = rd8(fe_db + 0x18u);
        if (opts > 0x10000u) {
            if (kind == 1) {
                if (mode == 8u)
                    wr8(fe_db + 0xe8u, 1u);
                uint8_t val = rd8(opts + 0x09u);
                static const uint32_t kHashes[4] = {
                    0x8cdc3937u, /* COMMON_NONE */
                    0x73c615a3u, /* COMMON_MINIMUM */
                    0xa2cca838u, /* Moderate */
                    0x61d1c5a5u, /* COMMON_MAXIMUM */
                };
                wr8(opts + 0x0cu, val == 0u ? 0u : 1u);
                uint32_t v_args[2] = {rd32(self + 0x30u), kHashes[val < 4u ? val : 3u]};
                redux_call_cdecl(c, FN_SET_LABEL_HASH, 2, v_args);
                uint32_t l_args[2] = {rd32(self + 0x2cu), redux_bstring_hash("HEAT_LEVEL")};
                redux_call_cdecl(c, FN_SET_LABEL_HASH, 2, l_args);
            } else if (kind == 2 && mode < 12u) {
                redux_write_guest_cstr(SLOT_STR_SCRATCH, "%d", 8u);
                uint32_t p_args[3] = {rd32(self + 0x30u), SLOT_STR_SCRATCH,
                                      (uint32_t)s_rf_pursuit_cond[mode]};
                redux_call_cdecl(c, FN_SET_LABEL_PRINTF, 3, p_args);
                uint32_t l_args[2] = {rd32(self + 0x2cu), redux_bstring_hash("QR_OPT_CONDITION")};
                redux_call_cdecl(c, FN_SET_LABEL_HASH, 2, l_args);
            }
        }
    }
    c->eip = ret;
    c->r[R_ESP] = esp + 4u;
}

/* ChallengeSeriesFixes: replace hardcoded Tollbooth icon with mode icon (0x007ae8a0). */
void native_007ae8a0(X86 *c) {
    if (!redux_config_get()->rf_challenge_series_fixes) {
        fn_007ae8a0(c);
        return;
    }
    uint32_t self = c->r[R_ECX];
    uint32_t esp = c->r[R_ESP];
    uint32_t ret = rd32(esp);
    uint32_t ev = rd32(esp + 4u);
    if (self > 0x10000u && ev > 0x10000u) {
        uint32_t cat = redux_call_thiscall(c, FN_GET_EVENT_CAT, ev, 0, NULL);
        uint32_t icon = 0u;
        if (cat == 0u) {
            uint32_t mode = redux_call_thiscall(c, FN_GET_RACE_TYPE, ev, 0, NULL);
            icon = mode_icon_hash(mode);
        } else {
            uint32_t fe_db = rd32(FE_DB_PTR);
            uint32_t g_args[2] = {cat, 1u};
            icon = fe_db ? redux_call_thiscall(c, FN_GET_EVENT_ICON, fe_db, 2, g_args) : 0u;
        }
        uint32_t a_args[1] = {0x1cu};
        uint32_t item = redux_call_cdecl(c, FN_ALLOC, 1, a_args);
        if (item) {
            uint32_t name = redux_call_thiscall(c, FN_GET_EVENT_NAME, ev, 0, NULL);
            uint32_t fe_db = rd32(FE_DB_PTR);
            uint32_t s_args[1] = {name};
            uint32_t str = fe_db ? redux_call_thiscall(c, FN_GET_EVENT_STR, fe_db, 1, s_args) : 0u;
            uint32_t c_args[2] = {icon, str};
            redux_call_thiscall(c, FN_CS_ITEM_CTOR, item, 2, c_args);
            wr32(item + 0x00u, VT_CS_EVENT_ITEM);
            wr32(item + 0x18u, ev);
        }
        uint32_t add_args[1] = {item};
        redux_call_thiscall(c, FN_CS_ADD_ITEM, self + 0x2cu, 1, add_args);
    }
    c->eip = ret;
    c->r[R_ESP] = esp + 8u;
}

/* LANFixes (0x007aa8b0, thiscall, ret 0x14): clamp modes 4..8 -> Sprint, 3 -> Circuit. */
void native_007aa8b0(X86 *c) {
    uint32_t esp = c->r[R_ESP];
    uint32_t msg = rd32(esp + 8u);
    fn_007aa8b0(c);
    if (!redux_config_get()->rf_lan_fixes || msg != 0x0c407210u)
        return;
    uint32_t fe_db = rd32(FE_DB_PTR);
    if (fe_db <= 0x10000u)
        return;
    uint32_t flags = rd32(fe_db + 0x12cu);
    if (((flags >> 3) & 1u) || ((flags >> 6) & 1u)) {
        uint32_t lm = rd32(fe_db + 0x168u);
        if (lm >= 4u && lm <= 8u)
            wr32(fe_db + 0x168u, 0u);
        else if (lm == 3u)
            wr32(fe_db + 0x168u, 1u);
    }
}

/* ShowCashbagMessage (0x0060e030, cdecl (racer_obj, float amount)). */
void native_0060e030(X86 *c) {
    uint32_t esp = c->r[R_ESP];
    uint32_t racer = rd32(esp + 4u);
    float amount = redux_rd_f32(esp + 8u);
    fn_0060e030(c);

    if (!redux_config_get()->rf_show_cashbag_message || racer <= 0x10000u)
        return;
    uint32_t gr = rd32(GAME_RACE_PTR);
    if (gr <= 0x10000u)
        return;
    uint32_t ev = rd32(gr + 0x1968u);
    if (ev <= 0x10000u || redux_call_thiscall(c, FN_GET_RACE_TYPE, ev, 0, NULL) != 7u)
        return;
    uint32_t p1 = redux_vcall(c, racer, 0x20u, 0, NULL);
    if (p1 <= 0x10000u)
        return;
    uint32_t p2 = redux_vcall(c, p1, 0x20u, 0, NULL);
    if (p2 <= 0x10000u)
        return;
    uint32_t i_args[1] = {0x005650b0u};
    uint32_t ihud = redux_call_thiscall(c, FN_GET_INTERFACE, rd32(p2 + 4u), 1, i_args);
    if (ihud <= 0x10000u)
        return;
    char msg[32];
    snprintf(msg, sizeof msg, "+%.0f", amount);
    redux_write_guest_cstr(SLOT_STR_SCRATCH, msg, sizeof msg);
    uint32_t h_args[6] = {SLOT_STR_SCRATCH, 0u, 0x8ab83edbu, 0x87807869u, 0x609f6b15u, 3u};
    redux_vcall(c, ihud, 0x04u, 6, h_args);
}

void redux_race_fixes_apply_startup(void) {
    const ReduxConfig *cfg = redux_config_get();
    int shown = 0;
    for (int i = 0; i < REDUX_RF_MODE_COUNT; ++i) {
        if (cfg->rf_modes[i].show_in_menu)
            ++shown;
    }
    fprintf(stderr,
            "[redux] RaceFixes active: ModeMenu=%d TrackOpts=%d ChallengeFixes=%d LANFixes=%d "
            "CashbagMsg=%d ModesShown=%d/%d PursuitCond=%d..%d\n",
            cfg->rf_mode_select_hook, cfg->rf_track_options_hook, cfg->rf_challenge_series_fixes,
            cfg->rf_lan_fixes, cfg->rf_show_cashbag_message, shown, REDUX_RF_MODE_COUNT,
            cfg->rf_min_pursuit_cond, cfg->rf_max_pursuit_cond);
}
