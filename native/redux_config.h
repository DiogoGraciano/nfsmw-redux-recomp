/* redux_config.h - shared configuration, scratchpad slots, and guest helpers
 * for NFSMW Redux native C modules.
 *
 * All scratchpad addresses live strictly inside 0x00a1ed80..0x00a1eeff
 * (verified zero-filled .rsrc padding after STREAM_RING and before the
 * animation_counter sentinel at 0x00a1ef00). */
#ifndef NFSMW_REDUX_CONFIG_H
#define NFSMW_REDUX_CONFIG_H

#include "funcs.h"

#include <stddef.h>
#include <stdint.h>

/* ---- Scratchpad slots (0x00a1ed80..0x00a1eeff) --------------------------- */
#define SLOT_CAR_COUNT       0x00a1ed80u /* u32: CarTypeInfo entry count (default 84) */
#define SLOT_CAR_ARRAY_BYTES 0x00a1ed84u /* u32: CarCount * 0xD0 (default 0x4440) */
#define SLOT_MOTION_BLUR_AMT 0x00a1ed88u /* f32: MotionBlurAmount (default 0.5) */
#define SLOT_REDUX_FLAGS     0x00a1ed8cu /* u32: bitmask synced with core.nfsmw */
#define SLOT_SHADOW_RES      0x00a1ed90u /* u32: shadow map dimension (default 4096) */
#define SLOT_TIME_OF_DAY     0x00a1ed94u /* f32: -1 = game default, 0..1 override */
#define SLOT_GAMEPAD_ICONS   0x00a1ed98u /* u32: 0=none, 1=xbox, 2=playstation */
#define SLOT_RAIN_SCALE      0x00a1ed9cu /* f32: RainDropletsScale (default 0.5) */
#define SLOT_NOS_TRAIL_LEN   0x00a1eda0u /* f32: CustomNOSTrailLength (default 0.25) */
#define SLOT_NOS_TRAIL_POS   0x00a1eda4u /* f32: NOSTrailPositionScalar (default 0.3) */
#define SLOT_REFL_ROAD_W     0x00a1eda8u /* u32: road reflection width */
#define SLOT_REFL_ROAD_H     0x00a1edacu /* u32: road reflection height */
#define SLOT_REFL_VEH_RES    0x00a1edb0u /* u32: vehicle reflection size */
#define SLOT_REFL_MIRROR_W   0x00a1edb4u /* u32: rearview mirror width */
#define SLOT_REFL_MIRROR_H   0x00a1edb8u /* u32: rearview mirror height */
#define SLOT_DEADZONE_PCT    0x00a1edbcu /* u32: left stick deadzone % (0..50) */
#define SLOT_MAX_HEAT        0x00a1edc0u /* f32: HeatLevelOverride max (5.0..10.0) */
#define SLOT_CAR_LIMIT       0x00a1edc4u /* u32: PurchasedCarLimit (default 25) */
#define SLOT_MIN_HEAT        0x00a1edc8u /* f32: HeatLevelOverride min (1.0..10.0) */
#define SLOT_EO_FLAGS        0x00a1edccu /* u32: EO runtime flags synced with core.nfsmw */
/* 0x00a1edd0..0x00a1edff is reserved for SLOT_MANUF_STR in redux_unlimiter.c */
#define SLOT_STR_SCRATCH            0x00a1ee00u /* 128-byte guest string scratch */
#define SLOT_VEC_SCRATCH            0x00a1ee80u /* 16-byte guest D3DXVECTOR4 scratch */
#define SLOT_SHADOW_DEPTH_BIAS      0x00a1ee90u /* f32: WSF scaled D3DRS_DEPTHBIAS numerator */
#define SLOT_VEH_REFL_BRIGHT_HALF   0x00a1ee94u /* f32: 0.5 * VehicleReflectionBrightness */
#define SLOT_VEH_REFL_BRIGHT_FULL   0x00a1ee98u /* f32: 1.0 * VehicleReflectionBrightness */
#define SLOT_FLAT_TIRE_MULT         0x00a1ee9cu /* f32: BetterHandlingWithFlatTires mult */
#define SLOT_MAT_SCRATCH            0x00a1eea0u /* 64-byte matrix scratch (0x00a1eea0..0x00a1eedf) */
#define SLOT_FE_CAR_SHADING         0x00a1eee0u /* u32: FEShadows #2 GameFlowState override */
#define SLOT_FE_SHADOW_WORLD_SHADER 0x00a1eee4u /* u32: FEShadows #8 WorldShader ptr */
#define SLOT_MAX_RIM_CAT            0x00a1eee8u /* u32: 0x702 + rim_brand_count (default 0x720) */
#define SLOT_RACER_NAME_COUNT       0x00a1eeecu /* u32: dynamic RACERNAME_%03d count (default 0x96) */
#define SLOT_TMP_STR_NUMBERS        0x00a1eef0u /* 16-byte "Numbers.fng\0" scratch */
/* Free padding 0x00a1eb80..0x00a1ebfc (between STREAM_RING_TAIL and STREAM_RING). */
#define SLOT_SHADOW_SOFTNESS        0x00a1eb80u /* u32: 0=off, 1=soft, 2=medium, 3=ultra */
#define SLOT_STEERING_CURVE         0x00a1eb84u /* u32: stick response curve % (50..250) */
#define SLOT_HIDE_HUD               0x00a1eb88u /* u32: 1 hides racing HUD (photo mode) */
#define SLOT_MUTE_UNFOCUSED         0x00a1eb8cu /* u32: 1 mutes audio while unfocused */

#define REDUX_EO_FLAG_HEAT_OVERRIDE (1u << 0)
#define REDUX_EO_FLAG_RUMBLE        (1u << 1)
#define REDUX_EO_FLAG_MOD_OVERRIDE  (1u << 2)

#define REDUX_FLAG_HD_REFLECTIONS   (1u << 0)
#define REDUX_FLAG_FE_SHADOWS       (1u << 1)
#define REDUX_FLAG_HD_TEXTURES      (1u << 2)
#define REDUX_FLAG_VISUAL_TREATMENT (1u << 3)
#define REDUX_FLAG_XENON_EFFECTS    (1u << 4)
#define REDUX_FLAG_FMV_STRETCH      (1u << 5)
#define REDUX_FLAG_MOD_OVERRIDE     (1u << 6)

/* ---- Verified game globals / vtable offsets ------------------------------ */
#define REDUX_D3D_DEVICE_PTR     0x00982bdcu
#define REDUX_CURRENT_SHADER_PTR 0x00982c80u
#define REDUX_SHADER_LIST_ADDR   0x0093de78u
#define REDUX_SHADER_LIST_COUNT  31u
#define REDUX_SHADER_TABLE_OFF   0x44u
#define REDUX_SHADER_EFFECT_OFF  0x48u
#define REDUX_RET_SITE           0x006de3cbu

#define FX_VT_GET_PARAM_BY_NAME 0x24u
#define FX_VT_GET_PARAM_BY_SEM  0x28u
#define FX_VT_SET_INT           0x68u
#define FX_VT_SET_FLOAT         0x78u
#define FX_VT_SET_VECTOR        0x88u
#define FX_VT_SET_TEXTURE       0xd0u

/* ---- Kit runtime/GPU exports --------------------------------------------- */
extern const char *recomp_game_dir(void);
extern int recomp_host_key_down(uint32_t vk);
extern void host_pad_set_deadzone(float dz);
extern void host_pad_set_stick_curve(float exp);
extern void host_pad_set_rumble_enabled(int enabled);
extern int host_pad_controller_kind(void);
extern void host_pad_set_led(uint8_t r, uint8_t g, uint8_t b);
extern void host_d9_set_shadow_softness(float radius);
extern void host_request_screenshot(void);
extern void host_audio_set_mute_on_unfocus(int enabled);
extern uint32_t d3d9_create_host_texture_2d(uint32_t dev_guest_ptr, uint32_t width,
                                            uint32_t height, uint32_t levels, uint32_t d3dfmt,
                                            const uint8_t *const *mip_bytes,
                                            const uint32_t *mip_pitches,
                                            const uint32_t *mip_sizes);
extern void d3d9_release_host_texture(uint32_t tex_guest_ptr);

/* ---- UnlimiterData sub-tables -------------------------------------------- */
#define REDUX_MAX_MANUF       256
#define REDUX_MAX_COP_STR     64
#define REDUX_MAX_BONUS_CARS  64
#define REDUX_MAX_FNG_FIXES   32
#define REDUX_MAX_RIM_BRANDS  64
#define REDUX_MAX_CAR_INIS    192
#define REDUX_MAX_ELASTICITY  32
#define REDUX_RF_MODE_COUNT   9

typedef struct {
    uint32_t hash;
    float value;
} ReduxXenonElasticity;

typedef struct {
    int show_in_menu;
    int cop_density;
    int num_opponents;
    int traffic_level;
    int starting_pursuit_cond;
} ReduxRaceModeCfg;

typedef struct {
    char car_name[32];
    int valid;
    int force_lod_a;
    int engine_type;
    /* [Parts] */
    int body_kits;
    int spoilers;
    int rims;
    int hoods;
    int roof_scoops;
    int interior;
    int roof;
    int brakes;
    int headlights;
    int taillights;
    int mirrors;
    int attachments;
    /* [Visual] */
    int paint;
    int vinyls;
    int rim_paint;
    int window_tint;
    int decals;
    int decals_windshield;
    int decals_rear_window;
    int decals_left_door;
    int decals_right_door;
    int decals_left_quarter;
    int decals_right_quarter;
    int numbers;
    int custom_gauges;
    int driver;
    int license_plate;
    int tires;
    /* [RandomParts] */
    int random_force_level;
    int custom_random_parts;
    int rp_body_kits;
    int rp_spoilers;
    int rp_rims;
    int rp_hoods;
    int rp_roof_scoops;
    int rp_interior;
    int rp_roof;
    int rp_brakes;
    int rp_headlights;
    int rp_taillights;
    int rp_mirrors;
    int rp_att[10];
    int rp_paint;
    int rp_vinyls;
    int rp_rim_paint;
    int rp_window_tint;
    int rp_decals_ws[8];
    int rp_decals_rw[8];
    int rp_decals_ld[8];
    int rp_decals_rd[8];
    int rp_decals_lq[8];
    int rp_decals_rq[8];
    int rp_driver;
    int rp_license_plate;
    int rp_tires;
} ReduxCarIni;

typedef struct {
    int id;
    char name[48];
} ReduxManufEntry;

typedef struct {
    char pvehicle[32];
    char string_label[48];
    uint32_t pvehicle_hash;
} ReduxCopStrEntry;

typedef struct {
    int bonus_id;
    char preset[48];
    uint32_t car_record_id;
    uint32_t category;
    int ce_only;
    int unlock_type;
    int blacklist;
    char unlock_string[64];
} ReduxBonusCarEntry;

typedef struct {
    char fng_name[48];
    char prefix[32];
    int count;
    char children[16][32];
} ReduxFngFixEntry;

typedef struct {
    char brand[32];
    char string_label[48];
    char texture[48];
    int no_rim_size;
} ReduxRimBrandEntry;

typedef struct {
    int loaded;
    int generation;

    /* NFSMostWanted.WidescreenFix.ini */
    int wsf_fmv_mode;
    int wsf_improve_gamepad;
    float wsf_left_stick_deadzone;
    int wsf_force_high_spec_audio;
    int wsf_shadows_res;
    int wsf_shadows_fix;
    int wsf_improve_shadow_lod;
    int wsf_auto_scale_shadows;
    float wsf_rain_droplets_scale;
    int wsf_disable_motion_blur;
    int wsf_fix_nos_trail_len;
    float wsf_nos_trail_len;
    int wsf_fix_nos_trail_pos;
    float wsf_nos_trail_pos;

    /* NFSMWUnlimiterSettings.ini */
    int unl_replacement_model;
    int unl_traffic_car_count;
    int unl_manufacturer_hook;
    int unl_extra_customization;
    int unl_my_cars_backroom;
    int unl_cop_destroyed_hook;
    int unl_random_parts_hook;
    int unl_bonus_cars_hook;
    int unl_disappearing_wheels_fix;
    int unl_secondary_logo_fix;
    int unl_addon_cops_damage_fix;
    int unl_cs_opponent_name_fix;
    int unl_paint_menu_fix;
    int unl_fng_fix;
    int unl_expand_memory_pools;
    int unl_force_stock_parts_ai;
    int unl_disable_tex_replacement;

    /* NFSMWGraphicsSettings.ini */
    int gfx_override_settings;
    int gfx_override_vt;
    int gfx_override_other;
    int gfx_vk_toggle_vt;
    int gfx_vk_reload;
    int gfx_tex_filtering;
    int gfx_vsync;
    int gfx_world_lod;
    int gfx_road_refl_detail;
    int gfx_shadow_detail;
    int gfx_car_geo_detail;
    int gfx_car_refl_detail;
    int gfx_car_refl_update_rate;
    int gfx_rain_effect;
    int gfx_overbright;
    int gfx_visual_treatment;
    float gfx_vt_red;
    float gfx_vt_green;
    float gfx_vt_blue;
    float gfx_vt_color_bloom;
    float gfx_vt_saturation;
    float gfx_vt_black_bloom;
    float gfx_undercar_shadow_darkness;

    /* NFSMWMotionBlurControllerSettings.ini */
    float mb_amount;
    float mb_min_speed;

    /* NFSMWHDReflections.ini */
    int refl_hd;
    int refl_old_gpu;
    float refl_vehicle_scale;
    float refl_road_scale;
    float refl_mirror_scale;
    int refl_improve_lod;
    int refl_force_mirror;
    int refl_restore_vt;
    int refl_restore_shaders;
    int refl_restore_shadows;
    int refl_restore_details;
    int refl_restore_bfc;
    int refl_restore_water;
    int refl_remove_lastgen;
    int refl_optimize_dist;
    float refl_vehicle_brightness;
    int refl_disable_bfc;

    /* NFSMWFEShadows.ini */
    int fe_render_world_shadows;
    int fe_render_car_shadows;
    int fe_disable_shadows_on_cars;
    int fe_restore_shadows;

    /* NFSMW_XenonEffects.ini */
    char xenon_texture_pack[128];
    int xenon_use_d3d_tex;
    int xenon_contrails;
    int xenon_nis_contrails;
    int xenon_pass_shadow_map;
    int xenon_use_cg_style;
    float xenon_contrail_speed;
    int xenon_limit_contrail_rate;
    int xenon_limit_spark_rate;
    float xenon_contrail_target_fps;
    float xenon_spark_target_fps;
    float xenon_contrail_min_intensity;
    float xenon_contrail_max_intensity;
    float xenon_spark_intensity;
    int xenon_max_particles;
    int xenon_effect_list_size;
    int xenon_elasticity_count;
    ReduxXenonElasticity xenon_elasticity[REDUX_MAX_ELASTICITY];

    /* NFSMWExtraOptionsSettings.ini */
    int eo_vk_heat_hack;
    int eo_vk_change_heat;
    int eo_vk_toggle_cops;
    int eo_vk_cop_lights;
    int eo_vk_headlights;
    int eo_vk_freeze_car;
    int eo_vk_freeze_cam;
    int eo_vk_unlock_all;
    int eo_vk_autodrive;
    int eo_unlock_all;
    int eo_heat_override;
    int eo_min_heat;
    int eo_max_heat;
    int eo_force_black_edition;
    int eo_unlock_burger_king;
    int eo_no_rev_limiter;
    int eo_purchased_car_limit;
    int eo_force_car_lod;
    int eo_force_tire_lod;
    int eo_show_special_vinyls;
    float eo_sb_recharge_time;
    float eo_sb_recharge_speed;
    float eo_sb_mass_mult;
    float eo_world_anim_speed;
    float eo_car_select_steer_angle;
    float eo_rain_amount;
    float eo_road_refl_amount;
    float eo_rain_size;
    float eo_rain_intensity;
    float eo_rain_crossing;
    float eo_rain_speed;
    float eo_rain_gravity;
    float eo_game_speed;
    int eo_nos_trail_repeat;
    int eo_show_pursuit_cops;
    int eo_show_non_pursuit_cops;
    float eo_speeding_limit;
    float eo_excessive_speeding_limit;
    float eo_reckless_driving_limit;
    int eo_always_rain;
    int eo_skip_movies;
    int eo_skip_niss;
    int eo_enable_sound;
    int eo_enable_music;
    int eo_force_max_fsaa;
    int eo_allow_longer_profile_names;
    int eo_world_map_anywhere;
    int eo_skip_track_anywhere;
    int eo_show_percent_1lap;
    int eo_unfreeze_ko;
    int eo_busted_nis_fix;
    int eo_immobile_collisions_fix;
    int eo_enable_max_perf_shop;
    int eo_better_flat_tires;
    int eo_better_random_races;
    int eo_starting_cash;
    int eo_awarded_cash;
    int eo_lap_min;
    int eo_lap_max;
    int eo_lap_random;
    int eo_opp_min;
    int eo_opp_max;
    int eo_opp_random;
    int eo_traffic_low;
    int eo_traffic_med;
    int eo_traffic_high;
    int eo_helicopter_bounty_fix;
    int eo_zero_bounty_fix;
    int eo_car_skin_fix;
    int eo_dday_fix;
    int eo_show_lang_select;

    /* NFSMWRaceFixesSettings.ini */
    int rf_mode_select_hook;
    int rf_track_options_hook;
    int rf_challenge_series_fixes;
    int rf_lan_fixes;
    int rf_show_cashbag_message;
    int rf_min_pursuit_cond;
    int rf_max_pursuit_cond;
    ReduxRaceModeCfg rf_modes[REDUX_RF_MODE_COUNT];

    /* UnlimiterData counts and tables */
    ReduxCarIni general_car_ini;
    int manuf_count;
    ReduxManufEntry manufs[REDUX_MAX_MANUF];
    int cop_str_count;
    ReduxCopStrEntry cop_strs[REDUX_MAX_COP_STR];
    int bonus_car_count;
    ReduxBonusCarEntry bonus_cars[REDUX_MAX_BONUS_CARS];
    int fng_fix_count;
    ReduxFngFixEntry fng_fixes[REDUX_MAX_FNG_FIXES];
    int rim_brand_count;
    ReduxRimBrandEntry rim_brands[REDUX_MAX_RIM_BRANDS];
    int car_ini_count;
} ReduxConfig;

typedef struct {
    uint32_t r[8];
    uint32_t eip;
    uint32_t flags[7];
} ReduxCpuState;

const ReduxConfig *redux_config_get(void);
void redux_config_reload(void);
int redux_flag_enabled(uint32_t bit, int ini_default);
int redux_path_join(char *out, size_t out_sz, const char *base, const char *rel);
int redux_host_file_exists(const char *rel_win_path);
const ReduxCarIni *redux_get_car_ini(const char *car_name);

/* Pure C11 string/memory/hash helpers */
int redux_ieq(const char *a, const char *b);
uint32_t redux_bstring_hash(const char *s);
uint32_t redux_attrib_hash32(const char *s);
void redux_write_guest_cstr(uint32_t addr, const char *s, size_t max_len);
void redux_read_guest_cstr(uint32_t addr, char *out, size_t max_len);
float redux_rd_f32(uint32_t addr);
void redux_wr_f32(uint32_t addr, float v);
uint32_t redux_f32_bits(float v);

/* Guest CPU save/restore and call wrappers */
void redux_save_cpu(const X86 *c, ReduxCpuState *s);
void redux_restore_cpu(X86 *c, const ReduxCpuState *s);
void redux_call_cdecl4(X86 *c, uint32_t fn_addr, uint32_t ret_site, const char *path);
uint32_t redux_call_cdecl(X86 *c, uint32_t fn_addr, int argc, const uint32_t *args);
uint32_t redux_call_thiscall(X86 *c, uint32_t fn_addr, uint32_t this_ptr, int argc,
                             const uint32_t *args);
uint32_t redux_vcall(X86 *c, uint32_t obj, uint32_t vt_off, int argc, const uint32_t *args);
uint32_t redux_com_call(X86 *c, uint32_t obj, uint32_t vt_off, int argc, const uint32_t *args);

uint32_t redux_fx_get_param(X86 *c, uint32_t fx, uint32_t vt_off, const char *name);
void redux_fx_set_int(X86 *c, uint32_t fx, uint32_t handle, uint32_t val);
void redux_fx_set_float(X86 *c, uint32_t fx, uint32_t handle, float val);
void redux_fx_set_vec4(X86 *c, uint32_t fx, uint32_t handle, const float v[4]);
void redux_fx_set_texture(X86 *c, uint32_t fx, uint32_t handle, uint32_t tex_guest_ptr);

/* Subsystem entry points wired from redux_fixes.c / redux_textures.c */
void redux_unlimiter_apply_startup(void);
void redux_race_fixes_apply_startup(void);
void redux_extra_options_apply_startup(void);
void redux_extra_options_tick(X86 *c);
void redux_visuals_apply_startup(void);
void redux_visuals_frame_tick(X86 *c);
void redux_fe_shadows_apply_startup(void);
void redux_fe_shadows_tick(void);
void redux_xenon_init_pack(X86 *c);
void redux_xenon_apply_startup(void);
void redux_textures_init(void);

#endif
