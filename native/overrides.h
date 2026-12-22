/* overrides.h - native replacements for hot game functions.
 *
 * Included by the generated funcs.h (game.toml [translate] native): each
 * FN_<addr> below sends every direct call to that address to the C function
 * named. The translated fn_<addr> still exists; each replacement falls back to
 * it when RECOMP_NATIVE=0, and RECOMP_NATIVE_SELFTEST=1 checks the two
 * against each other on random input at start-up. */
#ifndef NFSMW_NATIVE_OVERRIDES_H
#define NFSMW_NATIVE_OVERRIDES_H

#define FN_006c9440 native_006c9440 /* clip a segment against one plane */
#define FN_006c9510 native_006c9510 /* sphere inside all six frustum planes */
#define FN_006c9570 native_006c9570 /* swept sphere against the frustum */
#define FN_006be800 native_006be800 /* a box through a matrix, as a box */
#define FN_006cf2b0 native_006cf2b0 /* a box against the frustum */
#define FN_007c4b80 native_007c4b80 /* _ftol2: ST(0) to EDX:EAX, toward zero */

/* Not hot: frame pacing and the streaming hints (native/pacing.c). Each
 * calls the translation and adds to it; RECOMP_NATIVE does not switch them
 * (core.nfsmw frame_pacing and RECOMP_NFSMW_PACING do). */
#define FN_0064cf00 native_0064cf00 /* bThreadYield: the scheduler's limiter */
#define FN_006e7220 native_006e7220 /* the frame's Present */

/* Redux native fixes, limits, visuals, and 64-bit texture loader (native/redux_*.c). */
#define FN_00501640 native_00501640 /* eModel::ReplaceLightMaterial null-this guard */
#define FN_00756a90 native_00756a90 /* LoaderCarInfo: dynamic CarCount for Unlimiter */
#define FN_00503380 native_00503380 /* SpeedReflect + Redux startup + extra TPKs */
#define FN_00585d60 native_00585d60 /* NFSMWHDContentSupport: HDFontSupport (text) */
#define FN_006d1260 native_006d1260 /* NFSMWHDContentSupport: HDFontSupport (quad UV) */
#define FN_006c8770 native_006c8770 /* CreateShadowMap: scalable 512..8192 (4096^2 default) */
#define FN_006c86b0 native_006c86b0 /* GetShadowMapWidth: match allocated shadow map res */
#define FN_006c86c0 native_006c86c0 /* GetShadowMapHeight: match allocated shadow map res */
#define FN_006bd7c0 native_006bd7c0 /* CreateRenderTargets: apply HD dims before alloc */
#define FN_006d71f0 native_006d71f0 /* HDReflections: null REFLECTEDTEX on non-main views */
#define FN_006e6e40 native_006e6e40 /* HDReflections: mirror RestoreVisualTreatment */
#define FN_00750b10 native_00750b10 /* HDReflections: mirror RestoreDetails */
#define FN_006c6cc0 native_006c6cc0 /* RetouchGraphics v9 diffuse texture bind */
#define FN_006c6d10 native_006c6d10 /* RetouchGraphics v9 multi-slot texture bind */
#define FN_006d6cf0 native_006d6cf0 /* NextGenShaderValues + GenericTextures + frame ticks */
#define FN_007fbbe7 native_007fbbe7 /* VP6_InitDecoder: native FFmpeg AV_CODEC_ID_VP6 */
#define FN_007fbca3 native_007fbca3 /* VP6_SetPostProc: no-op for native VP6 handle */
#define FN_007fc55d native_007fc55d /* VP6_DecodeFrame: feed skipped frames to FFmpeg */
#define FN_007fc574 native_007fc574 /* VP6_DestroyDecoder: close FFmpeg VP6 handle */
#define FN_007f9fc2 native_007f9fc2 /* VP6_CODEC_INTERNAL::DecodeFrame: native FFmpeg */
#define FN_007f95c3 native_007f95c3 /* YUV420_to_RGB: fast native BT.601 LUT */
#define FN_006caec0 native_006caec0 /* MoviePlayer::UploadFrame: direct YUV->BGRA lock */
#define FN_00581790 native_00581790 /* Unlimiter: ManufacturerHook */
#define FN_0075c6c0 native_0075c6c0 /* Unlimiter: ReplacementModel fallback */
#define FN_007a6490 native_007a6490 /* Unlimiter: RimBrands hash lookup */
#define FN_0058a9f0 native_0058a9f0 /* Unlimiter: BonusCarsHook */
#define FN_00751540 native_00751540 /* Unlimiter: RandomPartsHook guard */
#define FN_00756e90 native_00756e90 /* Unlimiter: AddOnCopsDamageFix guard + paired parts */
#define FN_006703b0 native_006703b0 /* ExtraOptions: player Headlights H toggle */
#define FN_0058fea0 native_0058fea0 /* RaceFixes: QuickRaceModeSelectMenuHook */
#define FN_0056e090 native_0056e090 /* RaceFixes: extra mode icon hashes */
#define FN_0056e010 native_0056e010 /* RaceFixes: extra mode label hashes */

#endif
