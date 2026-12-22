/* redux_extra_options.c - verified NFSMWExtraOptions globals, heat/car limits,
 * edge-detected hotkeys, and WidescreenFix gamepad deadzone/rumble sync. */
#include "redux_config.h"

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
#define EO_ADDR_GAME_FLOW_STATE   0x00925e90u /* uint32 (6 = in race) */
#define EO_ADDR_SKIP_MOVIES       0x009260a4u /* uint8 */
#define EO_ADDR_UNLOCK_ALL        0x00926124u /* uint8 */
#define EO_ADDR_SHOW_PURSUIT_COPS 0x00926125u /* uint8 */
#define EO_ADDR_SHOW_NONP_COPS    0x00926126u /* uint8 */
#define EO_ADDR_SKIP_NISS         0x00926140u /* uint8 */
#define EO_ADDR_ALWAYS_RAIN       0x00926144u /* uint8 */
#define EO_ADDR_UNFOCUSED         0x00982c50u /* uint8 (0 = focused) */
#define EO_ADDR_VEHICLE_COUNT     0x0092cd24u /* int32 active vehicle count */
#define EO_ADDR_RENDERABLE_ARR    0x0092cd28u /* array of PVehicle light interfaces (pv + 0xac) */
#define EO_ADDR_LOCAL_PLAYER      0x0092d888u /* IPlayer* */
#define EO_LIGHT_MASK_OFF         0x9cu       /* 0x7 = headlights, 0x7000 = cop lights */
#define FN_TOGGLE_COPS            0x00604f40u /* cdecl (int on) */

void native_006703b0(X86 *c);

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
static int s_last_rumble_on = -1;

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
    if (key_edge(cfg->eo_vk_unlock_all, &s_last_unlock_key)) {
        uint8_t next = rd8(EO_ADDR_UNLOCK_ALL) ? 0u : 1u;
        wr8(EO_ADDR_UNLOCK_ALL, next);
        fprintf(stderr, "[redux] ExtraOptions: UnlockAllThings=%u\n", (unsigned)next);
    }

    if (key_edge(cfg->eo_vk_heat_hack, &s_last_heat_hack_key)) {
        s_heat_hack_on = !s_heat_hack_on;
        int max_heat = clamp_int((int)(redux_rd_f32(SLOT_MAX_HEAT) + 0.5f), 5, 10);
        int min_heat = clamp_int((int)(redux_rd_f32(SLOT_MIN_HEAT) + 0.5f), 1, max_heat);
        s_cur_heat = clamp_int(s_cur_heat, min_heat, max_heat);
        fprintf(stderr, "[redux] ExtraOptions: HeatLevelHack=%s (target=%d, range=%d..%d)\n",
                s_heat_hack_on ? "ON" : "OFF", s_cur_heat, min_heat, max_heat);
    }

    if (key_edge(cfg->eo_vk_change_heat, &s_last_change_heat_key)) {
        int max_heat = clamp_int((int)(redux_rd_f32(SLOT_MAX_HEAT) + 0.5f), 5, 10);
        int min_heat = clamp_int((int)(redux_rd_f32(SLOT_MIN_HEAT) + 0.5f), 1, max_heat);
        if (!s_heat_hack_on)
            s_heat_hack_on = 1;
        s_cur_heat = (s_cur_heat >= max_heat) ? min_heat : (s_cur_heat + 1);
        fprintf(stderr, "[redux] ExtraOptions: HeatLevel=%d/%d\n", s_cur_heat, max_heat);
    }

    /* In-race hotkeys (GameFlowState == 6). */
    int in_race = (rd32(EO_ADDR_GAME_FLOW_STATE) == 6u);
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
