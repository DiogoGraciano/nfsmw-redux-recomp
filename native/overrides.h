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
#define FN_00662b30 native_00662b30 /* WidescreenFix: load gamepad button icons TPK before GLOBALA */
#define FN_00585d60 native_00585d60 /* NFSMWHDContentSupport: HDFontSupport (text) */
#define FN_006d1260 native_006d1260 /* NFSMWHDContentSupport: HDFontSupport (quad UV) */
#define FN_006c8770 native_006c8770 /* CreateShadowMap: scalable 512..8192 (4096^2 default) */
#define FN_006c86b0 native_006c86b0 /* GetShadowMapWidth: match allocated shadow map res */
#define FN_006c86c0 native_006c86c0 /* GetShadowMapHeight: match allocated shadow map res */
#define FN_006bd7c0 native_006bd7c0 /* CreateRenderTargets: apply HD dims before alloc */
#define FN_006d71f0 native_006d71f0 /* HDReflections: null REFLECTEDTEX on non-main views */
#define FN_006e6e40 native_006e6e40 /* HDReflections: mirror RestoreVisualTreatment */
#define FN_00750b10 native_00750b10 /* HDReflections: mirror RestoreDetails */
#define FN_006e2f50 native_006e2f50 /* HDReflections: RestoreBackfaceCulling */
#define FN_00503830 native_00503830 /* HDReflections: RemoveLastGenEffects sun flare */
#define FN_006cf400 native_006cf400 /* HDReflections: OptimizeRenderDistance far clip */
#define FN_006db310 native_006db310 /* HDReflections: OptimizeRenderDistance sky scale */
#define FN_00742950 native_00742950 /* WidescreenFix: FixNOSTrailLength/Position */
#define FN_006d4620 native_006d4620 /* WidescreenFix: RainDropletsScale + aspect */
#define FN_00723fa0 native_00723fa0 /* FEShadows #1: render FE world/cars into shadow map */
#define FN_0074e160 native_0074e160 /* FEShadows #2: suppress FE car shading in shadow pass */
#define FN_0050d320 native_0050d320 /* FEShadows #3: skip effect tick in shadow pass */
#define FN_006e0ab0 native_006e0ab0 /* FEShadows #4: enable shadow receive on FE surfaces */
#define FN_006e54e0 native_006e54e0 /* FEShadows #5/#8: FE slope bias & world shadow shader */
#define FN_006c8000 native_006c8000 /* FEShadows #6: DisableShadowsOnCars in FE */
#define FN_006c68b0 native_006c68b0 /* FEShadows #7: RestoreShadows ZWRITE on FE platform */
#define FN_00508c30 native_00508c30 /* XenonEffects #1: capture particle dt */
#define FN_006bd620 native_006bd620 /* XenonEffects #4: release dynamic VB/IB */
#define FN_00503d00 native_00503d00 /* XenonEffects #6: update & render (main view only) */
#define FN_00509b30 native_00509b30 /* XenonEffects #7: spark emitter trigger */
#define FN_00750e20 native_00750e20 /* XenonEffects #8: contrail trigger */
#define FN_00745f20 native_00745f20 /* XenonEffects #9: CarRenderConn contrail flag */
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
#define FN_007a6490 native_007a6490 /* Unlimiter: RimBrands hash lookup (i+2) */
#define FN_00751540 native_00751540 /* Unlimiter: ForceLODA override */
#define FN_00756e90 native_00756e90 /* Unlimiter: paired parts (0x00/17/18/1d/1f/21) */
#define FN_007b27e0 native_007b27e0 /* Unlimiter: PaintMenuFix */
#define FN_005bc4d0 native_005bc4d0 /* Unlimiter: FNGFix */
#define FN_00595af0 native_00595af0 /* Unlimiter: CopDestroyedStringHook */
#define FN_0075f5d0 native_0075f5d0 /* Unlimiter: AddOnCopsDamageFix */
#define FN_007a5750 native_007a5750 /* Unlimiter: EngineType IsCastrol */
#define FN_007a5770 native_007a5770 /* Unlimiter: EngineType IsRotary */
#define FN_006cba50 native_006cba50 /* Unlimiter: dynamic RACERNAME count */
#define FN_0075b220 native_0075b220 /* Unlimiter: RandomPartsHook */
#define FN_00590d40 native_00590d40 /* Unlimiter: BonusCars create */
#define FN_0058a0d0 native_0058a0d0 /* Unlimiter: BonusCars IsCarUnlocked */
#define FN_00576ad0 native_00576ad0 /* Unlimiter: BonusCars IsCEOnly */
#define FN_007a3c00 native_007a3c00 /* Unlimiter: BonusCars GetBlacklist */
#define FN_007a3c70 native_007a3c70 /* Unlimiter: BonusCars GetUnlockMsg */
#define FN_006e9e40 native_006e9e40 /* Unlimiter: null guard */
#define FN_007a65c0 native_007a65c0 /* Unlimiter: MyCarsBackroom FNG names */
#define FN_007a60e0 native_007a60e0 /* Unlimiter: MyCarsBackroom exit top */
#define FN_007b1210 native_007b1210 /* Unlimiter: MyCarsBackroom prompt */
#define FN_007bfc50 native_007bfc50 /* Unlimiter: MyCarsBackroom toggle */
#define FN_007bfd30 native_007bfd30 /* Unlimiter: MyCarsBackroom back key */
#define FN_007bcdb0 native_007bcdb0 /* Unlimiter: ExtraCust SetupCategories */
#define FN_007bfbd0 native_007bfbd0 /* Unlimiter: ExtraCust CustomizeSub::Setup */
#define FN_007bc3c0 native_007bc3c0 /* Unlimiter: ExtraCust SetupRimBrands */
#define FN_007a6e50 native_007a6e50 /* Unlimiter: ExtraCust GetSelectedBrandHash */
#define FN_007b26e0 native_007b26e0 /* Unlimiter: ExtraCust Rims RefreshHeader */
#define FN_007a5f40 native_007a5f40 /* Unlimiter: ExtraCust GetPartCategoryNameHash */
#define FN_007a7030 native_007a7030 /* Unlimiter: ExtraCust GetDecalSlot */
#define FN_007b63a0 native_007b63a0 /* Unlimiter: ExtraCust ShoppingCart SetPartName */
#define FN_007a50e0 native_007a50e0 /* Unlimiter: ExtraCust IsCategoryLocked */
#define FN_00737d70 native_00737d70 /* Unlimiter: ExtraCust InitTextureTable */
#define FN_00751860 native_00751860 /* Unlimiter: ExtraCust CreateUsedCarTextureInfo */
#define FN_0074d780 native_0074d780 /* Unlimiter: ExtraCust UpdateWheelYRenderOffset */
#define FN_007bd060 native_007bd060 /* Unlimiter: ExtraCust CustomizeParts::Setup */
#define FN_007b7380 native_007b7380 /* Unlimiter: ExtraCust Attachment back key */
#define FN_007b7dd0 native_007b7dd0 /* Unlimiter: ExtraCust NoRimSize BuildRimList */
#define FN_006703b0 native_006703b0 /* ExtraOptions: player Headlights H toggle */
#define FN_007b1070 native_007b1070 /* ExtraOptions: EnableMaxPerformanceOnShop pos */
#define FN_006a05e0 native_006a05e0 /* ExtraOptions: NoRevLimiter (EngineRacer) */
#define FN_006b3d20 native_006b3d20 /* ExtraOptions: NoRevLimiter (EngineDrag) */
#define FN_0056d7c0 native_0056d7c0 /* ExtraOptions: StartingCash + AwardedCash */
#define FN_00418f30 native_00418f30 /* ExtraOptions: ZeroBountyFix + HelicopterBountyFix */
#define FN_005dca70 native_005dca70 /* ExtraOptions: DDayFix */
#define FN_005ac950 native_005ac950 /* CareerProfile::Load: recover inactive bin milestones */
#define FN_0058fea0 native_0058fea0 /* RaceFixes: DefaultQuickRaceOptions */
#define FN_007aa900 native_007aa900 /* RaceFixes: QuickRaceModeSelectHook */
#define FN_0056e090 native_0056e090 /* RaceFixes: extra mode icon hashes (incl 9/10) */
#define FN_0056e010 native_0056e010 /* RaceFixes: extra mode label hashes */
#define FN_0056dd20 native_0056dd20 /* RaceFixes: ApplyTrackOptionsToRaceParams */
#define FN_007ba7c0 native_007ba7c0 /* RaceFixes: QuickRaceTrackOptions::Setup */
#define FN_007ac4f0 native_007ac4f0 /* RaceFixes: custom widget Act (CopDensity/PursuitCond) */
#define FN_007ac580 native_007ac580 /* RaceFixes: custom widget Draw */
#define FN_007ae8a0 native_007ae8a0 /* RaceFixes: ChallengeSeriesFixes icon */
#define FN_007aa8b0 native_007aa8b0 /* RaceFixes: LANFixes clamp */
#define FN_0060e030 native_0060e030 /* RaceFixes: ShowCashbagMessage */
#define FN_0063cd80 native_0063cd80 /* Gamepad: SetJoystickDefaults (modern Xbox/PS layout) */
#define FN_006280c0 native_006280c0 /* Gamepad: GetBindingName (friendly Xbox/PS labels) */

#endif
