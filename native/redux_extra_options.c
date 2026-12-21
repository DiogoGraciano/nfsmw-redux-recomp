/* redux_extra_options.c - verified NFSMWExtraOptions globals, hotkeys, and
 * WidescreenFix gamepad deadzone sync. */
#include "redux_config.h"

#include <stdio.h>

/* Verified directly in speed.exe.bak (see docs/analysis.md). */
#define EO_ADDR_SB_RECHARGE_TIME  0x00901ae4u /* float, default 25.0 */
#define EO_ADDR_SB_RECHARGE_SPEED 0x00901ae8u /* float, default 100.0 */
#define EO_ADDR_SB_MASS_MULT      0x00901aecu /* float, default 2.0 */
#define EO_ADDR_FORCE_CAR_LOD     0x00903384u /* int32, default -1 */
#define EO_ADDR_FORCE_TIRE_LOD    0x00903388u /* int32, default -1 */
#define EO_ADDR_RAIN_AMOUNT       0x00904a14u /* float, default 1.0 */
#define EO_ADDR_RAIN_CROSSING     0x00904a24u /* float, default 0.02 */
#define EO_ADDR_RAIN_SPEED        0x00904a28u /* float, default 0.03 */
#define EO_ADDR_RAIN_GRAVITY      0x00904a2cu /* float, default 0.35 */
#define EO_ADDR_RAIN_SIZE         0x00904a90u /* float, default 0.01 */
#define EO_ADDR_RAIN_INTENSITY    0x00904a94u /* float, default 0.45 */
#define EO_ADDR_WORLD_ANIM_SPEED  0x00904aecu /* float, default 45.0 */
#define EO_ADDR_ROAD_REFL_AMOUNT  0x00904b38u /* float, default 1.0 */
#define EO_ADDR_STEER_ANGLE       0x00905e20u /* float, default 21.6723 */
#define EO_ADDR_UNLOCK_ALL        0x00926124u /* uint8 */

static int s_last_unlock_key = 0;
static int s_last_deadzone_pct = -1;

void redux_extra_options_apply_startup(void) {
    const ReduxConfig *cfg = redux_config_get();

    redux_wr_f32(EO_ADDR_SB_RECHARGE_TIME, cfg->eo_sb_recharge_time);
    redux_wr_f32(EO_ADDR_SB_RECHARGE_SPEED, cfg->eo_sb_recharge_speed);
    redux_wr_f32(EO_ADDR_SB_MASS_MULT, cfg->eo_sb_mass_mult);
    redux_wr_f32(EO_ADDR_WORLD_ANIM_SPEED, cfg->eo_world_anim_speed);
    redux_wr_f32(EO_ADDR_STEER_ANGLE, cfg->eo_car_select_steer_angle);

    redux_wr_f32(EO_ADDR_RAIN_AMOUNT, cfg->eo_rain_amount);
    redux_wr_f32(EO_ADDR_RAIN_CROSSING, cfg->eo_rain_crossing);
    redux_wr_f32(EO_ADDR_RAIN_SPEED, cfg->eo_rain_speed);
    redux_wr_f32(EO_ADDR_RAIN_GRAVITY, cfg->eo_rain_gravity);
    redux_wr_f32(EO_ADDR_RAIN_SIZE, cfg->eo_rain_size);
    redux_wr_f32(EO_ADDR_RAIN_INTENSITY, cfg->eo_rain_intensity);
    redux_wr_f32(EO_ADDR_ROAD_REFL_AMOUNT, cfg->eo_road_refl_amount);

    if (cfg->eo_force_car_lod >= 0)
        wr32(EO_ADDR_FORCE_CAR_LOD, (uint32_t)cfg->eo_force_car_lod);
    if (cfg->eo_force_tire_lod >= 0)
        wr32(EO_ADDR_FORCE_TIRE_LOD, (uint32_t)cfg->eo_force_tire_lod);
    if (cfg->eo_unlock_all)
        wr8(EO_ADDR_UNLOCK_ALL, 1u);

    /* Apply initial gamepad stick deadzone from WidescreenFix INI or F10 mod. */
    uint32_t flags = rd32(SLOT_REDUX_FLAGS);
    int dz_pct = (flags & REDUX_FLAG_MOD_OVERRIDE) ? (int)rd32(SLOT_DEADZONE_PCT)
                                                   : (int)(cfg->wsf_left_stick_deadzone + 0.5f);
    if (dz_pct < 0)
        dz_pct = 0;
    if (dz_pct > 50)
        dz_pct = 50;
    s_last_deadzone_pct = dz_pct;
    host_pad_set_deadzone((float)dz_pct * 0.01f);

    fprintf(stderr,
            "[redux] ExtraOptions applied: SB=(%.1f,%.1f,%.1f) Rain=%.2f/%.2f Deadzone=%d%% "
            "UnlockAll=%d\n",
            cfg->eo_sb_recharge_time, cfg->eo_sb_recharge_speed, cfg->eo_sb_mass_mult,
            cfg->eo_rain_amount, cfg->eo_rain_intensity, dz_pct, cfg->eo_unlock_all);
}

void redux_extra_options_tick(X86 *c) {
    (void)c;
    const ReduxConfig *cfg = redux_config_get();

    /* Live deadzone sync when adjusted in F10 overlay. */
    uint32_t flags = rd32(SLOT_REDUX_FLAGS);
    if (flags & REDUX_FLAG_MOD_OVERRIDE) {
        int dz_pct = (int)rd32(SLOT_DEADZONE_PCT);
        if (dz_pct < 0)
            dz_pct = 0;
        if (dz_pct > 50)
            dz_pct = 50;
        if (dz_pct != s_last_deadzone_pct) {
            s_last_deadzone_pct = dz_pct;
            host_pad_set_deadzone((float)dz_pct * 0.01f);
        }
    }

    /* Edge-detected UnlockAllThings hotkey (default F5 = VK 116). */
    if (cfg->eo_vk_unlock_all > 0 && cfg->eo_vk_unlock_all < 256) {
        int down = recomp_host_key_down((uint32_t)cfg->eo_vk_unlock_all);
        if (down && !s_last_unlock_key) {
            uint8_t next = rd8(EO_ADDR_UNLOCK_ALL) ? 0u : 1u;
            wr8(EO_ADDR_UNLOCK_ALL, next);
            fprintf(stderr, "[redux] ExtraOptions: UnlockAllThings=%u\n", (unsigned)next);
        }
        s_last_unlock_key = down;
    }
}
