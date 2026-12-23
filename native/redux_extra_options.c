/* redux_extra_options.c - verified NFSMWExtraOptions globals, heat/car limits,
 * edge-detected hotkeys, and WidescreenFix gamepad deadzone/rumble sync. */
#include "redux_config.h"
#include "dx/host_api.h"

#include <stdio.h>

/* Verified directly in speed.exe.bak (see docs/analysis.md). */
#define EO_ADDR_EXCESS_SPEED_LIM  0x008a380cu /* float, default 80.5 */
#define EO_ADDR_SPEEDING_LIMIT    0x008a3810u /* float, default 67.0 */
#define EO_ADDR_RECKLESS_LIMIT    0x008a3814u /* float, default 89.4 */
#define EO_ADDR_ENABLE_SOUND      0x008f86f8u /* uint8, default 1 */
#define EO_ADDR_ENABLE_MUSIC      0x008f86fcu /* uint8, default 1 */
#define EO_ADDR_FORCE_MAX_FSAA    0x00901890u /* int32, default -1 */
#define EO_ADDR_SB_RECHARGE_TIME  0x00901ae4u /* float, default 25.0 */
#define EO_ADDR_SB_RECHARGE_SPEED 0x00901ae8u /* float, default 100.0 */
#define EO_ADDR_SB_MASS_MULT      0x00901aecu /* float, default 2.0 */
#define EO_ADDR_GAME_SPEED        0x00901b1cu /* float, default 1.0 */
#define EO_ADDR_FORCE_CAR_LOD     0x00903384u /* int32, default -1 */
#define EO_ADDR_FORCE_TIRE_LOD    0x00903388u /* int32, default -1 */
#define EO_ADDR_NOS_TRAIL_REPEAT  0x00903694u /* uint32, default 8 */
#define EO_ADDR_RAIN_AMOUNT       0x00904a14u /* float, default 1.0 */
#define EO_ADDR_RAIN_CROSSING     0x00904a24u /* float, default 0.02 */
#define EO_ADDR_RAIN_SPEED        0x00904a28u /* float, default 0.03 */
#define EO_ADDR_RAIN_GRAVITY      0x00904a2cu /* float, default 0.35 */
#define EO_ADDR_RAIN_SIZE         0x00904a90u /* float, default 0.01 */
#define EO_ADDR_RAIN_INTENSITY    0x00904a94u /* float, default 0.45 */
#define EO_ADDR_WORLD_ANIM_SPEED  0x00904aecu /* float, default 45.0 */
#define EO_ADDR_ROAD_REFL_AMOUNT  0x00904b38u /* float, default 1.0 */
#define EO_ADDR_STEER_ANGLE       0x00905e20u /* float, default 21.6723 */
#define EO_ADDR_FREEZE_CAMERA     0x00911020u /* uint8 */
#define EO_ADDR_FREEZE_CAR        0x00911038u /* uint8 */
#define EO_ADDR_AUTO_DRIVE        0x00911058u /* uint8 */
#define EO_ADDR_SHOW_PURSUIT_COPS 0x008f3aacu /* uint8: ShowPursuitCops */
#define EO_ADDR_SHOW_NONP_COPS    0x0091cf00u /* uint8: ShowNonPursuitCops */
#define EO_ADDR_SKIP_NISS         0x009260a4u /* uint8: SkipNISs */
#define EO_ADDR_UNLOCK_ALL        0x00926124u /* uint8 */
#define EO_ADDR_SKIP_MOVIES       0x00926144u /* uint8: SkipMovies */
#define EO_ADDR_ALWAYS_RAIN       0x009b0a30u /* uint8: AlwaysRain */
#define EO_ADDR_GAME_FLOW_STATE   0x00925e90u /* uint32 (6 = in race) */
#define EO_ADDR_UNFOCUSED         0x00982c50u /* uint8 (0 = focused) */
#define DDAY_CHECK_RET_1          0x0057f5aeu
#define DDAY_CHECK_RET_2          0x00531fb7u
#define USER_PROFILE_MGR          0x0091cf90u
#define GMANAGER_PTR              0x0091e00cu
#define CAREER_FLAG_INTRO_DONE    0x00000020u /* CareerProfile::flags bit 5 (005302c0 / 00612490) */
#define FN_ACTIVATE_MILESTONES_BIN 0x005e46f0u /* thiscall (uint32_t bin), ret 4 */
#define FN_ACTIVATE_SPEEDTRAPS_BIN 0x005e9d60u /* thiscall (uint32_t bin), ret 4 */
#define EO_ADDR_VEHICLE_COUNT     0x0092cd24u /* int32 active vehicle count */
#define EO_ADDR_RENDERABLE_ARR    0x0092cd28u /* array of PVehicle light interfaces (pv + 0xac) */
#define EO_ADDR_LOCAL_PLAYER      0x0092d888u /* IPlayer* */
#define EO_LIGHT_MASK_OFF         0x9cu       /* 0x7 = headlights, 0x7000 = cop lights */
#define FN_TOGGLE_COPS            0x00604f40u /* cdecl (int on) */
#define FN_SET_HEAT_LEVEL         0x00612660u /* cdecl (float heat) */
#define FN_FENG_FIND_OBJECT       0x00524850u /* cdecl (pkg, hash) */
#define FN_FENG_SET_CENTER        0x00525050u /* cdecl (obj, float x, float y) */
#define FN_ATTR_GET_PTR           0x00454810u /* thiscall (hash, idx), ret 8 */
#define FN_DEFAULT_DATA_AREA      0x006269b0u /* cdecl (size) */
#define FN_ATTRIB_HASH32          0x005cc240u /* cdecl (str) */
#define FN_GET_INTERFACE          0x005d59f0u /* thiscall (id), ret 4 */

void native_006703b0(X86 *c);
void native_007b1070(X86 *c);
void native_006a05e0(X86 *c);
void native_006b3d20(X86 *c);
void native_0056d7c0(X86 *c);
void native_00418f30(X86 *c);
void native_005dca70(X86 *c);
void native_005ac950(X86 *c);

static int s_last_unlock_key = 0;
static int s_last_freeze_cam_key = 0;
static int s_last_freeze_car_key = 0;
static int s_last_autodrive_key = 0;
static int s_last_heat_hack_key = 0;
static int s_last_change_heat_key = 0;
static int s_last_toggle_cops_key = 0;
static int s_last_cop_lights_key = 0;
static int s_last_headlights_key = 0;

static int s_heat_hack_on = 0;
static int s_cur_heat = 1;
static int s_cop_lights_on = 0;
static int s_headlights_on = 1;
static uint32_t s_player_light_iface = 0u;
static int s_last_deadzone_pct = -1;
static int s_last_curve_pct = -1;
static int s_last_rumble_on = -1;
static int s_last_mute_unfocused = -1;
static int s_last_hide_hud_key = 0;
static int s_last_pad_combo_cam = 0;
static int s_last_pad_combo_vt = 0;
static int s_last_pad_combo_tod = 0;
static int s_last_pad_combo_shot = 0;
static int s_last_pad_combo_hud = 0;
static uint32_t s_tod_preset_idx = 0;
static uint32_t s_led_tick = 0;
static uint32_t s_led_last_rgb = 0xffffffffu;

static void update_pad_led(int in_race) {
    uint8_t r = 255u, g = 110u, b = 0u; /* soft amber in menus */
    if (in_race) {
        if (s_heat_hack_on && s_cur_heat >= 2) {
            /* Alternating red/blue strobe when elevated heat mode is active. */
            if (((++s_led_tick) / 15u) & 1u) {
                r = 255u;
                g = 0u;
                b = 0u;
            } else {
                r = 0u;
                g = 32u;
                b = 255u;
            }
        } else {
            r = 0u;
            g = 140u;
            b = 255u; /* cool cyan while racing/roaming */
        }
    }
    uint32_t rgb = ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
    if (rgb != s_led_last_rgb) {
        s_led_last_rgb = rgb;
        host_pad_set_led(r, g, b);
    }
}

static int key_edge(int vk, int *prev) {
    if (vk <= 0 || vk >= 256)
        return 0;
    int down = recomp_host_key_down((uint32_t)vk);
    int pressed = down && !*prev;
    *prev = down;
    return pressed;
}

static int clamp_int(int v, int lo, int hi) {
    if (v < lo)
        return lo;
    if (v > hi)
        return hi;
    return v;
}

static void call_cdecl1(X86 *c, uint32_t fn_addr, uint32_t arg0) {
    ReduxCpuState saved;
    redux_save_cpu(c, &saved);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], arg0);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);
    recomp_call(c, fn_addr);
    redux_restore_cpu(c, &saved);
}

static uint32_t call_vtable_get_simable(X86 *c, uint32_t obj) {
    if (obj <= 0x10000u || obj + 4u >= GUEST_SIZE)
        return 0u;
    uint32_t vt = rd32(obj);
    if (vt <= 0x10000u || vt + 8u >= GUEST_SIZE)
        return 0u;
    uint32_t fn = rd32(vt + 4u);
    if (!fn)
        return 0u;
    ReduxCpuState saved;
    redux_save_cpu(c, &saved);
    c->r[R_ECX] = obj;
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);
    recomp_call(c, fn);
    uint32_t res = c->r[R_EAX];
    redux_restore_cpu(c, &saved);
    return res;
}

static uint32_t find_player_light_iface(X86 *c) {
    int32_t count = (int32_t)rd32(EO_ADDR_VEHICLE_COUNT);
    uint32_t player = rd32(EO_ADDR_LOCAL_PLAYER);
    if (count <= 0 || count > 256 || player <= 0x10000u || player >= GUEST_SIZE)
        return 0u;
    uint32_t player_sim = call_vtable_get_simable(c, player);
    if (!player_sim)
        return 0u;
    for (int32_t i = 0; i < count; ++i) {
        uint32_t obj = rd32(EO_ADDR_RENDERABLE_ARR + (uint32_t)i * 4u);
        if (obj <= 0x10000u || obj >= GUEST_SIZE)
            continue;
        if (call_vtable_get_simable(c, obj) == player_sim)
            return obj;
    }
    return 0u;
}

/* PVehicle::UpdateLightState (thiscall, 0 args): vanilla re-enables bits 0x7
 * every frame when INIS == 0; keep them off for the player car after H toggles off. */
void native_006703b0(X86 *c) {
    uint32_t pv = c->r[R_ECX];
    fn_006703b0(c);
    if (!s_headlights_on && pv > 0x10000u && pv + 0x14cu < GUEST_SIZE &&
        s_player_light_iface == pv + 0xacu) {
        wr32(pv + 0x148u, rd32(pv + 0x148u) & ~7u);
    }
}

/* EnableMaxPerformanceOnShop = 1: reposition button prompt 0x8805e665 after
 * fn_007b1070 (0x007b11ab already bypassed in game.toml). */
void native_007b1070(X86 *c) {
    uint32_t self = c->r[R_ECX];
    fn_007b1070(c);
    if (!redux_config_get()->eo_enable_max_perf_shop)
        return;
    if (self <= 0x10000u || self + 0x154u >= GUEST_SIZE || rd32(self + 0x150u) != 0x802u)
        return;
    uint32_t pkg = rd32(self + 0x10u);
    if (!pkg)
        return;
    uint32_t f_args[2] = {pkg, 0x8805e665u};
    uint32_t obj = redux_call_cdecl(c, FN_FENG_FIND_OBJECT, 2, f_args);
    if (obj > 0x10000u && obj < GUEST_SIZE) {
        uint32_t sc_args[3] = {obj, 0xc3710000u /* -241.0f */, 0x43340000u /* 180.0f */};
        redux_call_cdecl(c, FN_FENG_SET_CENTER, 3, sc_args);
    }
}

/* NoRevLimiter = 1: EngineRacer (vtable 0x008ab78c -> 0x006a05e0) and
 * EngineDrag (vtable 0x008ac034 -> 0x006b3d20) UseRevLimiter overrides. */
void native_006a05e0(X86 *c) {
    if (redux_config_get()->eo_no_rev_limiter) {
        uint32_t esp = c->r[R_ESP];
        c->r[R_EAX] = 0u;
        c->eip = rd32(esp);
        c->r[R_ESP] = esp + 4u;
        return;
    }
    fn_006a05e0(c);
}

void native_006b3d20(X86 *c) {
    if (redux_config_get()->eo_no_rev_limiter) {
        uint32_t esp = c->r[R_ESP];
        c->r[R_EAX] = 0u;
        c->eip = rd32(esp);
        c->r[R_ESP] = esp + 4u;
        return;
    }
    fn_006b3d20(c);
}

/* StartingCash + AwardedCash override (FUN_0056d7c0, thiscall, ret 4). */
void native_0056d7c0(X86 *c) {
    const ReduxConfig *cfg = redux_config_get();
    uint32_t self = c->r[R_ECX];
    uint32_t esp = c->r[R_ESP];
    uint8_t has_u2 = rd8(esp + 4u);
    if (self > 0x10000u && self + 0x10u < GUEST_SIZE) {
        wr32(self + 4u, rd32(self + 4u) | 2u);
        int32_t cash = (int32_t)rd32(self + 0x0cu);
        if (has_u2) {
            int32_t award = cfg->eo_awarded_cash;
            if (award < -29999)
                award = -29999;
            cash += award;
        }
        cash += cfg->eo_starting_cash;
        wr32(self + 0x0cu, (uint32_t)cash);
    }
    c->eip = rd32(esp);
    c->r[R_ESP] = esp + 8u;
}

/* ZeroBountyFix + HelicopterBountyFix (FUN_00418f30, thiscall, ret 4). */
void native_00418f30(X86 *c) {
    const ReduxConfig *cfg = redux_config_get();
    if (!cfg->eo_zero_bounty_fix && !cfg->eo_helicopter_bounty_fix) {
        fn_00418f30(c);
        return;
    }
    uint32_t self = c->r[R_ECX];
    uint32_t esp = c->r[R_ESP];
    uint32_t ret = rd32(esp);
    uint32_t cop = rd32(esp + 4u);
    if (self <= 0x10000u || cop <= 0x10000u || rd8(self + 0xa8u) == 0u) {
        c->eip = ret;
        c->r[R_ESP] = esp + 8u;
        return;
    }

    uint32_t attr_obj = redux_vcall(c, cop, 0xacu, 0, NULL);
    if (attr_obj > 0x10000u) {
        uint32_t heat_idx = rd32(self + 0x98u);
        if (cfg->eo_zero_bounty_fix && heat_idx >= 10u)
            heat_idx = 9u;
        uint32_t inst = redux_vcall(c, attr_obj, 0x94u, 0, NULL);
        uint32_t ptr = 0u;
        if (inst > 0x10000u) {
            uint32_t p_args[2] = {0xc07c8040u, heat_idx};
            ptr = redux_call_thiscall(c, FN_ATTR_GET_PTR, inst, 2, p_args);
        }
        if (!ptr) {
            uint32_t d_args[1] = {4u};
            ptr = redux_call_cdecl(c, FN_DEFAULT_DATA_AREA, 1, d_args);
        }
        int32_t bounty = ptr ? (int32_t)rd32(ptr) : 0;
        if (cfg->eo_helicopter_bounty_fix && bounty <= 10)
            bounty = 100000;
        wr32(self + 0xf4u, (uint32_t)bounty);

        uint32_t name_ptr = redux_vcall(c, cop, 0x4cu, 0, NULL);
        uint32_t h_args[1] = {name_ptr};
        wr32(self + 0xf8u, redux_call_cdecl(c, FN_ATTRIB_HASH32, 1, h_args));

        float timer = redux_rd_f32(self + 0xecu);
        int32_t mult = 1;
        if (timer > 0.0f) {
            mult = (int32_t)rd32(self + 0xf0u);
            if (mult < 3) {
                ++mult;
                wr32(self + 0xf0u, (uint32_t)mult);
            }
        } else {
            wr32(self + 0xecu, 0u);
            wr32(self + 0xf0u, 1u);
        }
        int32_t total = bounty * mult;

        uint32_t inst2 = redux_vcall(c, self, 0x140u, 0, NULL);
        if (inst2 > 0x10000u) {
            uint32_t p_args[2] = {0xbef78612u, 0u};
            uint32_t tptr = redux_call_thiscall(c, FN_ATTR_GET_PTR, inst2, 2, p_args);
            if (!tptr) {
                uint32_t d_args[1] = {4u};
                tptr = redux_call_cdecl(c, FN_DEFAULT_DATA_AREA, 1, d_args);
            }
            if (tptr) {
                uint32_t tbits = rd32(tptr);
                if (cfg->eo_zero_bounty_fix) {
                    float tf = 0.0f;
                    memcpy(&tf, &tbits, sizeof tf);
                    if (tf >= 120.0f)
                        tbits = 0x41200000u; /* 10.0f */
                }
                wr32(self + 0xecu, tbits);
            }
        }

        uint32_t p74 = rd32(self + 0x74u);
        uint32_t p1c = (p74 > 0x10000u) ? rd32(p74 + 0x1cu) : 0u;
        if (p1c > 0x10000u) {
            uint32_t i_args[1] = {0x4037e0u};
            uint32_t perp = redux_call_thiscall(c, FN_GET_INTERFACE, rd32(p1c + 4u), 1, i_args);
            if (perp > 0x10000u) {
                uint32_t b_args[1] = {(uint32_t)total};
                redux_vcall(c, perp, 0x38u, 1, b_args);
            }
        }
    }

    uint32_t n84 = rd32(self + 0x84u);
    if (n84 > 0x10000u) {
        uint32_t o4 = redux_vcall(c, cop, 0x04u, 0, NULL);
        if (o4 > 0x10000u) {
            uint32_t id = redux_vcall(c, o4, 0x34u, 0, NULL);
            uint32_t a58[1] = {id};
            if (redux_vcall(c, n84, 0x58u, 1, a58))
                redux_vcall(c, n84, 0x34u, 0, NULL);
        }
    }

    int32_t cnt = (int32_t)rd32(self + 0x13cu) + 1;
    wr32(self + 0x13cu, (uint32_t)cnt);
    uint32_t g91 = rd32(0x0091e00cu);
    if (g91 > 0x10000u) {
        uint32_t e_args[2] = {0x00891120u, redux_f32_bits((float)cnt)};
        redux_call_thiscall(c, 0x005eda20u, g91, 2, e_args);
    }

    c->eip = ret;
    c->r[R_ESP] = esp + 8u;
}

/* DDayFix (NFSMWExtraOptions 0x100049e0 / 0x10004a20): treat D-Day race 16.2.1
 * as beaten when current_bin < 16 so existing post-DDay saves aren't sent back
 * into prologue events. */
void native_005dca70(X86 *c) {
    uint32_t ret = rd32(c->r[R_ESP]);
    fn_005dca70(c);
    if ((ret == DDAY_CHECK_RET_1 || ret == DDAY_CHECK_RET_2) &&
        (c->r[R_EAX] & 0xffu) == 0u && redux_config_get()->eo_dday_fix) {
        uint32_t mgr = rd32(USER_PROFILE_MGR);
        if (mgr > 0x10000u && mgr + 0x14u < GUEST_SIZE) {
            uint32_t prof = rd32(mgr + 0x10u);
            if (prof > 0x10000u && prof + 0xb4u < GUEST_SIZE &&
                rd8(prof + 0xb0u) < 0x10u) {
                c->r[R_EAX] = (c->r[R_EAX] & ~0xffu) | 1u;
            }
        }
    }
}

/* CareerProfile::Load (0x005ac950, thiscall, ret 8, this = career + 0xa8):
 * recover pre-b7e3a2e saves whose current_bin is 1..15 (created while
 * 0x00926125 / 0x00926126 were miswritten as ShowPursuitCops/ShowNonPursuitCops):
 *   1. Ensure CareerIntroDone (0x20) is set so SkipCareerIntro (0x00612490)
 *      does not disable cops (SetCopsEnabled(0) -> 0x0090d5ec = 1) and stall
 *      pursuit world-load state 7 (0x006eef20) on the LOADING screen forever.
 *   2. Activate bin milestones/speedtraps if all for cur_bin are stuck at state 1. */
void native_005ac950(X86 *c) {
    uint32_t self = c->r[R_ECX];
    fn_005ac950(c);
    if (self <= 0x10000u || self + 0x10u >= GUEST_SIZE)
        return;
    uint8_t cur_bin = rd8(self + 8u);
    if (cur_bin < 1u || cur_bin > 15u)
        return;
    uint32_t cflags = rd32(self + 4u);
    if ((cflags & CAREER_FLAG_INTRO_DONE) == 0u) {
        wr32(self + 4u, cflags | CAREER_FLAG_INTRO_DONE);
        fprintf(stderr,
                "[redux] CareerLoad: set CareerIntroDone flag (0x20) for blacklist bin %u\n",
                (unsigned)cur_bin);
    }
    uint32_t gm = rd32(GMANAGER_PTR);
    if (gm <= 0x10000u || gm + 0xb4u >= GUEST_SIZE)
        return;
    uint32_t m_cnt = rd32(gm + 0xa4u);
    uint32_t m_arr = rd32(gm + 0xa8u);
    if (m_cnt == 0u || m_cnt > 256u || m_arr <= 0x10000u ||
        m_arr + m_cnt * 0x14u >= GUEST_SIZE)
        return;
    unsigned total_for_bin = 0u, active_or_done = 0u;
    for (uint32_t i = 0; i < m_cnt; ++i) {
        uint32_t elem = m_arr + i * 0x14u;
        if (rd16(elem + 0x0au) == (uint16_t)cur_bin) {
            ++total_for_bin;
            if (rd8(elem + 0x08u) >= 2u)
                ++active_or_done;
        }
    }
    if (total_for_bin > 0u && active_or_done == 0u) {
        uint32_t arg[1] = {(uint32_t)cur_bin};
        redux_call_thiscall(c, FN_ACTIVATE_MILESTONES_BIN, gm, 1, arg);
        redux_call_thiscall(c, FN_ACTIVATE_SPEEDTRAPS_BIN, gm, 1, arg);
        fprintf(stderr,
                "[redux] CareerLoad: recovered %u inactive milestones and speedtraps for "
                "blacklist bin %u\n",
                total_for_bin, (unsigned)cur_bin);
    }
}

void redux_extra_options_apply_startup(void) {
    const ReduxConfig *cfg = redux_config_get();

    redux_wr_f32(EO_ADDR_SB_RECHARGE_TIME, cfg->eo_sb_recharge_time);
    redux_wr_f32(EO_ADDR_SB_RECHARGE_SPEED, cfg->eo_sb_recharge_speed);
    redux_wr_f32(EO_ADDR_SB_MASS_MULT, cfg->eo_sb_mass_mult);
    redux_wr_f32(EO_ADDR_GAME_SPEED, cfg->eo_game_speed > 0.0f ? cfg->eo_game_speed : 1.0f);
    redux_wr_f32(EO_ADDR_WORLD_ANIM_SPEED, cfg->eo_world_anim_speed);
    redux_wr_f32(EO_ADDR_STEER_ANGLE, cfg->eo_car_select_steer_angle);

    redux_wr_f32(EO_ADDR_SPEEDING_LIMIT, cfg->eo_speeding_limit);
    redux_wr_f32(EO_ADDR_EXCESS_SPEED_LIM, cfg->eo_excessive_speeding_limit);
    redux_wr_f32(EO_ADDR_RECKLESS_LIMIT, cfg->eo_reckless_driving_limit);

    redux_wr_f32(EO_ADDR_RAIN_AMOUNT, cfg->eo_rain_amount);
    redux_wr_f32(EO_ADDR_RAIN_CROSSING, cfg->eo_rain_crossing);
    redux_wr_f32(EO_ADDR_RAIN_SPEED, cfg->eo_rain_speed);
    redux_wr_f32(EO_ADDR_RAIN_GRAVITY, cfg->eo_rain_gravity);
    redux_wr_f32(EO_ADDR_RAIN_SIZE, cfg->eo_rain_size);
    redux_wr_f32(EO_ADDR_RAIN_INTENSITY, cfg->eo_rain_intensity);
    redux_wr_f32(EO_ADDR_ROAD_REFL_AMOUNT, cfg->eo_road_refl_amount);

    wr32(EO_ADDR_NOS_TRAIL_REPEAT,
         (uint32_t)clamp_int(cfg->eo_nos_trail_repeat, 1, 64));
    if (cfg->eo_force_car_lod >= 0)
        wr32(EO_ADDR_FORCE_CAR_LOD, (uint32_t)cfg->eo_force_car_lod);
    if (cfg->eo_force_tire_lod >= 0)
        wr32(EO_ADDR_FORCE_TIRE_LOD, (uint32_t)cfg->eo_force_tire_lod);
    if (cfg->eo_force_max_fsaa >= 0)
        wr32(EO_ADDR_FORCE_MAX_FSAA, (uint32_t)cfg->eo_force_max_fsaa);

    wr8(EO_ADDR_ENABLE_SOUND, cfg->eo_enable_sound ? 1u : 0u);
    wr8(EO_ADDR_ENABLE_MUSIC, cfg->eo_enable_music ? 1u : 0u);
    wr8(EO_ADDR_SHOW_PURSUIT_COPS, cfg->eo_show_pursuit_cops ? 1u : 0u);
    wr8(EO_ADDR_SHOW_NONP_COPS, cfg->eo_show_non_pursuit_cops ? 1u : 0u);
    if (cfg->eo_skip_movies)
        wr8(EO_ADDR_SKIP_MOVIES, 1u);
    if (cfg->eo_skip_niss)
        wr8(EO_ADDR_SKIP_NISS, 1u);
    if (cfg->eo_always_rain)
        wr8(EO_ADDR_ALWAYS_RAIN, 1u);
    if (cfg->eo_unlock_all)
        wr8(EO_ADDR_UNLOCK_ALL, 1u);

    int car_limit = clamp_int(cfg->eo_purchased_car_limit, 1, 25);
    wr32(SLOT_CAR_LIMIT, (uint32_t)car_limit);

    float flat_mult = 0.4f;
    if (cfg->eo_better_flat_tires == 1)
        flat_mult = 0.5f;
    redux_wr_f32(SLOT_FLAT_TIRE_MULT, flat_mult);

    uint32_t eo_flags = rd32(SLOT_EO_FLAGS);
    int max_heat = (eo_flags & REDUX_EO_FLAG_MOD_OVERRIDE)
                       ? clamp_int((int)(redux_rd_f32(SLOT_MAX_HEAT) + 0.5f), 5, 10)
                       : (cfg->eo_heat_override ? clamp_int(cfg->eo_max_heat, 5, 10) : 5);
    int min_heat = cfg->eo_heat_override ? clamp_int(cfg->eo_min_heat, 1, max_heat) : 1;
    redux_wr_f32(SLOT_MAX_HEAT, (float)max_heat);
    redux_wr_f32(SLOT_MIN_HEAT, (float)min_heat);
    s_cur_heat = min_heat;

    int rumble_on = (eo_flags & REDUX_EO_FLAG_MOD_OVERRIDE)
                        ? ((eo_flags & REDUX_EO_FLAG_RUMBLE) != 0u)
                        : 1;
    s_last_rumble_on = rumble_on;
    host_pad_set_rumble_enabled(rumble_on);

    /* Apply initial gamepad stick deadzone from WidescreenFix INI or F10 mod. */
    uint32_t flags = rd32(SLOT_REDUX_FLAGS);
    int dz_pct = (flags & REDUX_FLAG_MOD_OVERRIDE) ? (int)rd32(SLOT_DEADZONE_PCT)
                                                   : (int)(cfg->wsf_left_stick_deadzone + 0.5f);
    dz_pct = clamp_int(dz_pct, 0, 50);
    s_last_deadzone_pct = dz_pct;
    host_pad_set_deadzone((float)dz_pct * 0.01f);

    int curve_pct = (flags & REDUX_FLAG_MOD_OVERRIDE) ? (int)rd32(SLOT_STEERING_CURVE) : 100;
    if (curve_pct < 50 || curve_pct > 250)
        curve_pct = 100;
    s_last_curve_pct = curve_pct;
    host_pad_set_stick_curve((float)curve_pct * 0.01f);

    fprintf(stderr,
            "[redux] ExtraOptions applied: Heat=%d..%d CarLimit=%d SB=(%.1f,%.1f,%.1f) "
            "GameSpeed=%.2f Rain=%.2f/%.2f Deadzone=%d%% Rumble=%d UnlockAll=%d\n",
            min_heat, max_heat, car_limit, cfg->eo_sb_recharge_time, cfg->eo_sb_recharge_speed,
            cfg->eo_sb_mass_mult, cfg->eo_game_speed, cfg->eo_rain_amount, cfg->eo_rain_intensity,
            dz_pct, rumble_on, cfg->eo_unlock_all);
}

void redux_extra_options_tick(X86 *c) {
    const ReduxConfig *cfg = redux_config_get();

    /* Live deadzone sync when adjusted in F10 overlay. */
    uint32_t flags = rd32(SLOT_REDUX_FLAGS);
    if (flags & REDUX_FLAG_MOD_OVERRIDE) {
        int dz_pct = clamp_int((int)rd32(SLOT_DEADZONE_PCT), 0, 50);
        if (dz_pct != s_last_deadzone_pct) {
            s_last_deadzone_pct = dz_pct;
            host_pad_set_deadzone((float)dz_pct * 0.01f);
        }
        int curve_pct = clamp_int((int)rd32(SLOT_STEERING_CURVE), 50, 250);
        if (curve_pct != s_last_curve_pct) {
            s_last_curve_pct = curve_pct;
            host_pad_set_stick_curve((float)curve_pct * 0.01f);
        }
        int mute_unf = rd32(SLOT_MUTE_UNFOCUSED) != 0u ? 1 : 0;
        if (mute_unf != s_last_mute_unfocused) {
            s_last_mute_unfocused = mute_unf;
            host_audio_set_mute_on_unfocus(mute_unf);
        }
    }

    /* Live rumble enable sync when toggled in F10 overlay. */
    uint32_t eo_flags = rd32(SLOT_EO_FLAGS);
    if (eo_flags & REDUX_EO_FLAG_MOD_OVERRIDE) {
        int rumble_on = (eo_flags & REDUX_EO_FLAG_RUMBLE) != 0u;
        if (rumble_on != s_last_rumble_on) {
            s_last_rumble_on = rumble_on;
            host_pad_set_rumble_enabled(rumble_on);
        }
    }

    /* Ignore hotkeys while the window is unfocused. */
    if (rd8(EO_ADDR_UNFOCUSED) != 0u)
        return;

    /* Global hotkeys (active in menus and races). */
    int in_race = (rd32(EO_ADDR_GAME_FLOW_STATE) == 6u);
    update_pad_led(in_race);

    /* Photo mode HUD toggle (F9, or H while FreezeCamera is active). */
    {
        int hud_key = recomp_host_key_down(0x78u); /* VK_F9 */
        if (!hud_key && in_race && rd8(EO_ADDR_FREEZE_CAMERA))
            hud_key = recomp_host_key_down(0x48u); /* 'H' */
        if (hud_key && !s_last_hide_hud_key) {
            uint32_t next = rd32(SLOT_HIDE_HUD) ? 0u : 1u;
            wr32(SLOT_HIDE_HUD, next);
            fprintf(stderr, "[redux] PhotoMode HUD=%s\n", next ? "HIDDEN" : "SHOWN");
        }
        s_last_hide_hud_key = hud_key;
    }

    /* Gamepad quick-action combos (edge-triggered via host_pad_state). */
    {
        HostPadState pad;
        memset(&pad, 0, sizeof pad);
        host_pad_state(&pad);
        const int l1 = (pad.buttons & (1u << 4)) != 0u;
        const int l3 = (pad.buttons & (1u << 8)) != 0u;
        const int r3 = (pad.buttons & (1u << 9)) != 0u;
        const int sel = (pad.buttons & (1u << 10)) != 0u;
        const int d_right = (pad.hat & 2u) != 0u;
        const int d_left = (pad.hat & 8u) != 0u;

        int c_cam = in_race && l3 && r3;
        if (c_cam && !s_last_pad_combo_cam) {
            uint8_t next = rd8(EO_ADDR_FREEZE_CAMERA) ? 0u : 1u;
            wr8(EO_ADDR_FREEZE_CAMERA, next);
            fprintf(stderr, "[redux] Gamepad: FreezeCamera=%u\n", (unsigned)next);
        }
        s_last_pad_combo_cam = c_cam;

        int c_hud = in_race && rd8(EO_ADDR_FREEZE_CAMERA) && sel && !l1;
        if (c_hud && !s_last_pad_combo_hud) {
            uint32_t next = rd32(SLOT_HIDE_HUD) ? 0u : 1u;
            wr32(SLOT_HIDE_HUD, next);
            fprintf(stderr, "[redux] Gamepad: HUD=%s\n", next ? "HIDDEN" : "SHOWN");
        }
        s_last_pad_combo_hud = c_hud;

        int c_vt = l1 && d_right;
        if (c_vt && !s_last_pad_combo_vt) {
            uint32_t fl = rd32(SLOT_REDUX_FLAGS);
            fl ^= REDUX_FLAG_VISUAL_TREATMENT;
            wr32(SLOT_REDUX_FLAGS, fl);
            fprintf(stderr, "[redux] Gamepad: VisualTreatment=%s\n",
                    (fl & REDUX_FLAG_VISUAL_TREATMENT) ? "ON" : "OFF");
        }
        s_last_pad_combo_vt = c_vt;

        int c_tod = l1 && d_left;
        if (c_tod && !s_last_pad_combo_tod) {
            static const float kTodPresets[5] = {-1.0f, 0.22f, 0.50f, 0.78f, 0.90f};
            s_tod_preset_idx = (s_tod_preset_idx + 1u) % 5u;
            redux_wr_f32(SLOT_TIME_OF_DAY, kTodPresets[s_tod_preset_idx]);
            fprintf(stderr, "[redux] Gamepad: TimeOfDay=%.2f\n", kTodPresets[s_tod_preset_idx]);
        }
        s_last_pad_combo_tod = c_tod;

        int c_shot = l1 && sel;
        if (c_shot && !s_last_pad_combo_shot)
            host_request_screenshot();
        s_last_pad_combo_shot = c_shot;
    }
    if (key_edge(cfg->eo_vk_unlock_all, &s_last_unlock_key)) {
        uint8_t next = rd8(EO_ADDR_UNLOCK_ALL) ? 0u : 1u;
        wr8(EO_ADDR_UNLOCK_ALL, next);
        fprintf(stderr, "[redux] ExtraOptions: UnlockAllThings=%u\n", (unsigned)next);
    }

    if (key_edge(cfg->eo_vk_heat_hack, &s_last_heat_hack_key) && in_race) {
        s_heat_hack_on = !s_heat_hack_on;
        int max_heat = clamp_int(cfg->eo_max_heat, 5, 10);
        int min_heat = clamp_int(cfg->eo_min_heat, 1, max_heat);
        if (s_heat_hack_on) {
            redux_wr_f32(SLOT_MAX_HEAT, (float)max_heat);
            redux_wr_f32(SLOT_MIN_HEAT, (float)min_heat);
            s_cur_heat = min_heat - 1; /* first PageUp wraps to min_heat */
        } else if (!cfg->eo_heat_override) {
            redux_wr_f32(SLOT_MAX_HEAT, 5.0f);
            redux_wr_f32(SLOT_MIN_HEAT, 1.0f);
        }
        fprintf(stderr, "[redux] ExtraOptions: HeatLevelHack=%s (range=%d..%d)\n",
                s_heat_hack_on ? "ON" : "OFF", min_heat, max_heat);
    }

    if (key_edge(cfg->eo_vk_change_heat, &s_last_change_heat_key) && in_race) {
        int max_heat = clamp_int((int)(redux_rd_f32(SLOT_MAX_HEAT) + 0.5f), 5, 10);
        int min_heat = clamp_int((int)(redux_rd_f32(SLOT_MIN_HEAT) + 0.5f), 1, max_heat);
        if (!s_heat_hack_on) {
            s_heat_hack_on = 1;
            s_cur_heat = min_heat - 1;
        }
        int span = max_heat - min_heat + 1;
        if (span < 1)
            span = 1;
        int next_i = (s_cur_heat - min_heat + 1) % span;
        if (next_i < 0)
            next_i += span;
        s_cur_heat = next_i + min_heat;
        call_cdecl1(c, FN_SET_HEAT_LEVEL, redux_f32_bits((float)s_cur_heat));
        fprintf(stderr, "[redux] ExtraOptions: HeatLevel=%d/%d (applied via 0x00612660)\n",
                s_cur_heat, max_heat);
    }

    /* In-race hotkeys (GameFlowState == 6). */
    if (!in_race) {
        s_player_light_iface = 0u;
        s_headlights_on = 1;
        s_cop_lights_on = 0;
    }
    if (key_edge(cfg->eo_vk_freeze_cam, &s_last_freeze_cam_key) && in_race) {
        uint8_t next = rd8(EO_ADDR_FREEZE_CAMERA) ? 0u : 1u;
        wr8(EO_ADDR_FREEZE_CAMERA, next);
        fprintf(stderr, "[redux] ExtraOptions: FreezeCamera=%u\n", (unsigned)next);
    }
    if (key_edge(cfg->eo_vk_freeze_car, &s_last_freeze_car_key) && in_race) {
        uint8_t next = rd8(EO_ADDR_FREEZE_CAR) ? 0u : 1u;
        wr8(EO_ADDR_FREEZE_CAR, next);
        fprintf(stderr, "[redux] ExtraOptions: FreezeCar=%u\n", (unsigned)next);
    }
    if (key_edge(cfg->eo_vk_autodrive, &s_last_autodrive_key) && in_race) {
        uint8_t next = rd8(EO_ADDR_AUTO_DRIVE) ? 0u : 1u;
        wr8(EO_ADDR_AUTO_DRIVE, next);
        fprintf(stderr, "[redux] ExtraOptions: AutoDrive=%u\n", (unsigned)next);
    }
    if (key_edge(cfg->eo_vk_toggle_cops, &s_last_toggle_cops_key) && in_race) {
        uint8_t next = rd8(EO_ADDR_SHOW_PURSUIT_COPS) ? 0u : 1u;
        wr8(EO_ADDR_SHOW_PURSUIT_COPS, next);
        wr8(EO_ADDR_SHOW_NONP_COPS, next);
        call_cdecl1(c, FN_TOGGLE_COPS, next);
        fprintf(stderr, "[redux] ExtraOptions: ToggleCops=%u\n", (unsigned)next);
    }
    if (key_edge(cfg->eo_vk_cop_lights, &s_last_cop_lights_key) && in_race) {
        s_cop_lights_on = !s_cop_lights_on;
        uint32_t iface = find_player_light_iface(c);
        s_player_light_iface = iface;
        if (iface > 0x10000u && iface + EO_LIGHT_MASK_OFF + 4u < GUEST_SIZE) {
            uint32_t cur = rd32(iface + EO_LIGHT_MASK_OFF);
            wr32(iface + EO_LIGHT_MASK_OFF,
                 s_cop_lights_on ? (cur | 0x7000u) : (cur & ~0x7000u));
        }
        fprintf(stderr, "[redux] ExtraOptions: CopLights=%d (iface=0x%08x)\n", s_cop_lights_on,
                iface);
    }
    if (key_edge(cfg->eo_vk_headlights, &s_last_headlights_key) && in_race) {
        s_headlights_on = !s_headlights_on;
        uint32_t iface = find_player_light_iface(c);
        s_player_light_iface = iface;
        if (iface > 0x10000u && iface + EO_LIGHT_MASK_OFF + 4u < GUEST_SIZE) {
            uint32_t cur = rd32(iface + EO_LIGHT_MASK_OFF);
            wr32(iface + EO_LIGHT_MASK_OFF, s_headlights_on ? (cur | 7u) : (cur & ~7u));
        }
        fprintf(stderr, "[redux] ExtraOptions: Headlights=%d (iface=0x%08x)\n", s_headlights_on,
                iface);
    }
}
