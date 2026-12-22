# Roadmap — NFSMW-Redux-Recomp

Plano incremental em cinco fases para levar *Need for Speed: Most Wanted (2005) — Redux* a um executável nativo Linux (`x86_64`, SDL3 + Vulkan).

---

## Fase 0 — Inventário do Binário, Plugins e Assets do Redux *(concluída)*

### Concluído
- Instalação local localizada em `/mnt/Dados-SSD/Games/NFSMW-Redux` (12 GB) e confirmada como alvo principal.
- Metadados PE e SHA-256 extraídos para `speed.exe` (`46f2b681...`, 5.926.912 B) e `speed.exe.bak` (`0c5675a0...`, 5.926.912 B).
- Diff exato de **20 bytes** identificado em `0x00501640..0x00501646` e `0x00501671..0x0050167d` (null-check de `ecx`).
- Mapeados os **14 `.asi`** + `dinput8.dll` + `fmt.dll`, 69 configs em `scripts/UnlimiterData/`, 167 pastas em `CARS/`, `IDI_VISUALTREATMENT_FX` (`ps_3_0`), `GLOBAL/XenonEffects.tpk`, `GLOBAL/XtendedInputButtons.tpk` e `Retouch Graphics v9` (688 arquivos).
- Base `veritr1x/nfsmw-recomp` + submódulo `kit/` (`veritr1x/recomp-kit`) integrada; virtualenv Python 3.12 criado via `uv` com `kit/requirements.lock`.
- Pacotes instalados no CachyOS: `cmake 4.5.1`, `ninja 1.13.2`, `vulkan-headers`, `vulkan-validation-layers`, `ccache 4.14.1`, `wayland-protocols` e `ghidra 12.2`.
- Endereços de `.rdata` e `.text` do `speed.exe.bak` local validados contra `game.toml`; slots de scratchpad/sentinelas realocados de `0x00a37...` para o padding zerado pós-`.rsrc` local (`0x00a1e...`); `10/10` testes em `tests/` passando.
- Build `--stub` Linux (`SDL3 + Vulkan + glslang + FFmpeg`) concluído em `build/stub/recomp/SpeedRecomp` (após definir `_POSIX_C_SOURCE 200809L` em `mods/core/nfsmw/nfsmw.c` para `clock_gettime`).

### Pendente (movido para execução incremental nas Fases 2–4)
- ✅ Concluído nas Fases 2–4: endereços/globals de `LoadSettings` (`0x006c1c00`), `CreateShadowMap` (`0x006c8770`), `NFSMWGraphics`, `BloomResIncreaser`, `MotionBlurController`, `HDReflections`, `XenonEffects` e `Retouch Graphics v9` verificados em `speed.exe.bak`.

### Critério de saída
- ✅ Manifesto de Fase 0 fechado e `tools/build.py --stub` compilando com sucesso no Linux (`clang` + `Ninja`).

---

## Fase 1 — Base MW 1.3 Compilando e Bootando Nativo no Linux (SDL3 + Vulkan) *(concluída)*

### Concluído
- `tools/analyze.py` ajustado para aceitar Ghidra `12.2` e criar projeto temporário em `/tmp` (evitando erro do Ghidra com `.t3` no caminho).
- Análise headless Ghidra 12.2 concluída em `3m51s`: **`25.765 / 25.765`** funções exportadas em `analysis/decompiled/speed.exe.bak/functions.tsv`.
- Tradução estática e build nativo Linux concluídos (`tools/build.py --jobs 16` e `--target smoke --jobs 16`):
  - **`36.384 / 36.391`** funções traduzidas (`41.905` entry points, `505/506` jump tables decodificadas, `0` erros de recuperação).
  - Executáveis gerados: `build/package/SpeedRecomp/SpeedRecomp` (via `./run-redux.sh`) e `build/recomp/pop_smoke`.
- **Correções de bring-up no `game.toml`, `native/redux_fixes.c` e `kit/`:**
  - `guest_size = 0x60000000` (1,5 GB, abaixo de `0x80000000`) eliminando o OOM ao ler `GLOBAL/GlobalB.lzc` (149 MB).
  - `entry_points` adicionou `0x006f58d0` (`NISActivity::OnTask`), `0x007398a0` e `0x007515d0`.
  - `native_00501640` (`eModel::ReplaceLightMaterial` null-`ECX` guard, espelhando o diff de 20 bytes do `speed.exe` local).
  - Expansão do ring buffer `STRM` para FMVs 4K VP6 (`0x00517528`, `0x0055975c`: `640 KB → 8 MB`).
  - `kit/host/gpu/vulkan/d3d9_vulkan.cpp`: `barrier_after_pass()` e `barrier_after_transfer()` + correção de `make_image()`/`placeholder*()` + destrutor `~VkRenderer()`.
  - `kit/dx/d3dx9.cpp`: parser/execução de `PRES` (`0x46580201`) + `PRSI` e opcodes FXLC (`rcp`, `exp2`, `rsq`, `dot`), carregamento externo de `.fx` (`XNFS-ShaderLoader-MW`), e save/restore de render states em `ID3DXEffect::Begin`/`End`.
  - **Encerramento limpo e concorrência no `kit/`:** `imports_cs_shutdown()` antes de `host_d9_shutdown()` (`smoke_main.cpp`, `sdl/main.cpp`), `imports_cs_drain()` em `write_dump()` e `d3d9_create_host_texture_2d()` / `d3d9_release_host_texture()`, serialização de produtores via `producer_m_` em `RenderThread` (`d3d9_host.cpp`), e `PerformanceOverlay::release()` / `controls::Overlay::release()` em `host_present_stop()` antes de `g_gpu.reset()`.
- **Verificação end-to-end e estabilidade (AMD Radeon RX 6750 XT, RADV Vulkan 1.4):**
  - `pytest -q tests`: **`10 passed`**; `tools/test.py`: **`693 passed, 3 skipped`** (`31.07s`).
  - Testes C++ nativos (`ctest`): `pad_tests` (**pass**, incluindo `joystick force feedback`), `dx_tests` (**pass**), `controls_tests` (**pass**), `keypad_tests` (**pass**). Nota: `host_tests` falha apenas em 12 checks do SoundFont MIDI opcional `GeneralUser-GS.sf2`; `hardening_tests` tem lacuna pré-existente de link em `librecomp_gen.a` (`recomp_dx`/`miniz`/`host_present_display_sync`).
  - **5/5 execuções consecutivas** de `smoke/quick-race.script` pós-correções (`build/verify-5x-all/`): todas `RC=0`, `41/41` passos, `presented 1.000`, `faults=0`, `guest exit code: 0`, `undeliverable calls: none`, **`0` `guest thunk ... stopped`**, **`0` substituições falsas de `ReplacementModel`**, `ForceLODA=1 active` confirmado em `ESTILO` (Runs 1, 2 e 5) e `INTEGRA00` (Run 4); 10/10 capturas PNG conferidas sem carroceria ausente. Na execução 5 (`RECOMP_D3D9_STATS=1`, `20.799` frames): **`116.5–120.0 FPS`**, `gpu 4.90–5.35 ms/frame`, `game thread 5.47–6.09 ms/frame`, `waited 0.00 ms/frame`, `19.47M+` draw calls.
  - `RECOMP_GPU_VALIDATE=1` em `smoke/quick-race.script` (`build/verify-val-all/`): `VAL_RC=0`, **`0` erros `VUID-`**, `0` `guest thunk ... stopped`, `0` `ReplacementModel`, `ForceLODA=1 active` para `COBALTSS`, `41/41` passos, `12.144` frames, `presented 1.000`, `faults=0`, `undeliverable calls: none`.
  - Novos smoke scripts e gamepad (executados sobre a build anterior às duas correções de `redux_config.c`/`ForceLODA` em `redux_unlimiter.c`): `smoke/career-garage.script` (`54/54`, `11.975` frames, `faults=0`, `THUNKS=0`, showroom 108 carros) e `RECOMP_GPU_VALIDATE=1` (`11.968` frames, **`0` `VUID-`**, `THUNKS=0`); `smoke/challenge-pursuit.script` (`75/75`, `14.809` frames, `faults=0`, `THUNKS=0`, desafio `4/70` Bounty, Busted NIS 3D, hotkeys `F5`/`F7`/`PageUp`/`Pause`/`V`/`F10`); `smoke/pad-race.script` (`58/58`, `19.110` frames, `17.758` audio plays, `faults=0`, `THUNKS=0`).
  - Execução ao vivo em janela `./run-redux.sh` (`build/verify-live-all.log`, `SIGTERM` após 15s, binário final pós-`ForceLODA`): **`LIVE_RC=0`**, sem `SIGSEGV`/backtrace, `0` `guest thunk ... stopped`, swapchain `1280x960` (`199.92 Hz`), `guest exit code: 0`, `undeliverable calls: none`, áudio `688 pulls, 0 late, 0 starved, max gap 21.5 ms, 0 stream gaps`.

### Critério de saída
- ✅ Build nativo Linux compilando, encerrando sem crashes/hangs (`LIVE_RC=0`), validação Vulkan limpa (`0` `VUID-`) e **5/5** corridas 3D consecutivas verificadas.

---

## Fase 2 — Suporte Nativo a Limit Adjuster / Unlimiter e Assets Completos do Redux *(concluída)*

### Concluído
- Arena guest expandida para `1.5 GB` (`guest_size = 0x60000000`) e `ExpandMemoryPools` (`game.toml`: `0x2c8000`, `0xfa000`, `0x8000`, `FEngMemoryPoolSize=0xbe6e0`, `CarLoaderPoolSizes=0x1cc00`).
- **Parser nativo de configuração e tabelas (`native/redux_config.h`, `native/redux_config.c`):** lê **15 arquivos INI** do Redux (10 INIs de plugins, incluindo `NFSMWRaceFixesSettings.ini` e `NFSMW_XenonEffects.ini`, + 5 tabelas em `scripts/UnlimiterData/`: `Manufs=190`, `CopStr=11`, `Bonus=31`, `FNG=14`, `Rims=31`, além de `_General.ini` herdado por `redux_get_car_ini()`). Inclui resolução case-insensitive no Linux (`resolve_ci_rel_path()`), `redux_attrib_hash32()` (Jenkins lookup2) e helper `redux_com_call()` (`__stdcall` COM).
- **Car Type Unlimiter (`game.toml` + `native/redux_fixes.c` + `native/redux_unlimiter.c`):** `LoaderCarInfo` (`0x00756a90`) dinâmico (`CarCount=160`, `0x8200` B), `DisappearingWheelsFix`, `ManufacturerHook`, `ReplacementModel`, `RimBrands` (`GetRimBrandIndex` corrigido `i=0`/`i+2`, `MaxRimCat=0x720`), `BonusCarsHook` completo (5 funções + dedup + `BonusCar-1` + `0x007bf7e5`/`0x007bf95b`), `PaintMenuFix`, `FNGFix` (`children[16]`), `CopDestroyedStringHook` + `HelicopterBountyFix`, `AddOnCopsDamageFix`, `EngineType`, `RacerNameCount` (`150` nomes), `RandomPartsHook`, `SecondaryLogoFix`, `ChallengeSeriesOpponentNameFix`, `ForceLODA`, `MyCarsBackroom` completo (`FN_007a65c0`..`FN_007bfd30`), `ExtraCustomization` completo (15 hooks + correção de ícones/cabeçalhos `self+0x1b0`/`0x14c` e `0xe032d89e`), `ForceStockAI`, `TrafficCount=10` e `CARS\BRAKES\GEOMETRY.BIN`.
- **`NFSMWRaceFixes` (`native/redux_race_fixes.c`):** `DefaultQuickRaceOptions` corrigido (`0x0058fea0`), `QuickRaceModeSelectHook` real (`0x007aa900`), ícones/rótulos de modos 6..10 (`0x0056e090`), `TrackOptions` com widgets `CopDensity`/`StartingPursuitCondition` em vtable guest `0x008b78c8`, `ChallengeFixes`, `LANFixes`, `ShowCashbagMessage`, `0x0061dc9d NOP` (IA em Tollbooth) e `0x0058c7b4 NOP` (HUD customizado em Challenge Series), `ModesShown=6/9` e `PursuitCond=1..5`.
- **`SpeedReflect` (`native/redux_fixes.c`, `0x00503380`):** registro automático de `CARS\WHEELS5..9\{TEXTURES,GEOMETRY}.BIN` (5 packs extras de textura e 5 de geometria carregados).
- **`NFSMWHDContentSupport` (`game.toml` + `native/redux_fixes.c`):** `HDFMVSupport` (`1024x512` lógico), `HDCursorSupport` (`16x16`) e `HDFontSupport` (`0x00585d60` / `0x006d1260`).
- **`NextGenGraphics` (`Next Gen Shader Values`, `native/redux_textures.c`, `0x006d6cf0`):** constantes Preetham fog, `STANDARD_BRIGHTNESS`, `SKYFOGPOS`, `SURFACE_REFLECTION`, `RAIN_INTENSITY`, `CARSHADOWCOLOUR`, `METALLICSCALE`, `TEXTUREANIMOFFSET`, `g_fShadowMapBias`, `SHADOWMAP_ENABLED`, `SHADOWMAP_CAR_SHADOW_ENABLED` e `COLORWRITEMODE = 7` (`brightness=7 fog_c1=8 cw_mode=21 shaders bound`).

### Critério de saída
- ✅ 160 carros, 15 arquivos INI/`UnlimiterData` (com resolução case-insensitive Linux), `Unlimiter` (incluindo `ForceLODA` e `CARS\BRAKES\GEOMETRY.BIN`), `RaceFixes` e packs `WHEELS5..9` carregados nativamente, com carrocerias 100% íntegras nas 5/5 corridas 3D.

---

## Fase 3 — Widescreen Fix Completo, Extra Options, ExtendedInput (SDL3) e HUD/Câmera *(concluída)*

### Concluído
- **`mods/core/nfsmw/mod.toml` + `mods/core/nfsmw/nfsmw.c`:** suporte estendido a `FMVWidescreenMode` (0/1/2), simulação a 120 Hz, widescreen Hor+, defaults de perfil limpo (`g_ShadowDetail=2`, `g_RoadReflectionEnable=3`, `g_CarEnvironmentMapEnable=1`), e **12 configurações Redux no menu F10** (incluindo `redux_max_heat` 5..10 e `redux_rumble`) sincronizadas ao vivo nos slots de scratchpad `0x00a1ed8c..0x00a1edcc`.
- **`native/redux_extra_options.c` + `game.toml`:** paridade completa de `NFSMWExtraOptionsSettings.ini` (globals, `ShowSpecialVinyls`, `PurchasedCarLimit=25`, `HeatLevelOverride` 1..10 em todos os sites, `ForceBlackEdition`, `AllowLongerProfileNames`, `UnlockBurgerKingChallenge`, `EnableMaxPerformanceOnShop`, `BetterHandlingWithFlatTires=2`, `BetterRandomRaces`, `LapControllers`/`OpponentControllers`, `WorldMapAnywhere`/`SkipTrackAnywhere`, `ShowPercentOn1LapRaces`, `UnfreezeKO`, `NoRevLimiter` nativo, `StartingCash`/`AwardedCash`, `ZeroBountyFix`/`HelicopterBountyFix`, `BustedNISFix`, `ImmobileCollisionsFix`, `0x005acbfa NOP` para bypass de hash de save `FEPlayerCarDB`, e hotkeys `F5`, `F7`, `PageUp`, `Pause`, `F4`, `F6`, `ScrollLock`, `O`, `H`). Removidos patches `RemoveNeonBarriers` e `ReplayBlacklistRaces` que estavam ativos por engano (`= 0` no INI do Redux).
- **Gamepad SDL3 + Force Feedback + deadzone + ícones (`kit/dx/dinput.cpp`, `kit/dx/dinput_joystick.*`, `kit/host/controls/vpad.*`, `kit/dx/host_api.*`, `native/redux_fixes.c`):** `IDirectInputEffect` completo (vtable de 13 métodos, 12 GUIDs padrão, `DIPROP_FFGAIN`/`DIPROP_AUTOCENTER`, mixagem dual-motor para `host_pad_rumble()` / `SDL_RumbleGamepad` e `host_pad_set_rumble_enabled()`), `Vpad::set_deadzone()` / `host_pad_set_deadzone()` sincronizado ao vivo com F10/`ExtraOptions`, registro automático de `scripts\buttons-xbox.tpk` / `buttons-playstation.tpk`, verificado com `pad_tests` (`ok   joystick force feedback`) e `smoke/pad-race.script` (`PAD_RC=0`, `58/58` passos, `19.110` frames, `17.758` audio plays, `faults=0`, `THUNKS=0`).

### Critério de saída
- ✅ Widescreen/FMV, ExtraOptions, menu F10 Redux, e gamepad SDL3 com deadzone e ícones Xbox/PS verificados sem falhas.

---

## Fase 4 — Pipeline Visual Vulkan Completo do Redux *(concluída)*

### Estágio 4A — Parâmetros e Pós-Processamento *(concluído)*
- `native/redux_visuals.c` + `game.toml`: `NFSMWGraphics` (globals verificados de `LoadSettings 0x006c1c00`, override de `VisualTreatment` em `0x00982af0`, `UnderCarShadowDarkness=90.0`, hotkeys `V`/reload), `MotionBlurController` (`0.50` / `25.0`) e `BloomResIncreaser` (`2x`, `320x240`).

### Estágio 4B — Sombras e Reflexos HD *(concluído)*
- `native/redux_visuals.c` (`FN_006c8770` `CreateShadowMap`, `FN_006c86b0`/`FN_006c86c0` `GetShadowMapWidth/Height`, `FN_006bd7c0` `CreateRenderTargets`): shadow map nativo **`4096x4096`** (`D24S8`, `depth mode=1 fmt=0x4b`), viewport/texel scale corrigido (antes `1024`), WidescreenFix `ShadowsFix` (`0x006de377/79`), `ImproveShadowLOD` (`0x006e5173`, `0x006bff1f/a1` `PUSH 0x6102`) e depth-bias escalonado (`0x006e54e1` via `SLOT_SHADOW_DEPTH_BIAS=0x00a1edd0` e `0x00901abc`).
- `NFSMWHDReflections` com `BACKBUF_W/H` corrigido (`0x00982be4`/`0x00982be8` -> **`road=960x540 veh=512 mirror=540x180`** em 1080p, proporção `3:1` igual ao `NFSMWHDReflections.asi`), viewports de reflexo de estrada (`0x006bd17a/81`, `0x006cfc23/2a`), `ForceEnableMirror = 1` em todas as câmeras (`0x006cfb72`, `0x006cfbc5`, `0x00595ddd JMP 0x00595df3`, default ON em `PlayerSettings+0x39`), `mirror_half = 130.0f` em `mods/core/nfsmw/nfsmw.c` (idêntico ao `NFSMostWanted.WidescreenFix.asi`) + `0x006e710e` (`MOV EDX,0x3` para cor de vértice neutra `0xFF808080` no `ps_1_1` `2x` de `IDI_FE_FX`) + `native_006e6e40` (`RestoreVisualTreatment` com scratch RT ping-pong + `reapply_mirror_alpha_mask` de `0x00982b4c` em `COLORWRITEMODE=8`) + `native_00750b10` (`RestoreDetails` envolvendo `0x00503d00` no shader de partículas `0x0093dec0`), `RestoreWaterReflections` (`0x006bfef7`, `0x006de508`) e `VehicleReflectionBrightness` (`0x006db5ab`).
- **Vídeos VP6 HD nativos (`kit/dx/vp6.{h,cpp}` + `native/redux_video.c`):** FFmpeg compilado com `vp6`/`vp6f` (`libavcodec.so.61`), hooks em `0x007fbbe7`/`0x007fbca3`/`0x007fc55d`/`0x007fc574`/`0x007f9fc2`/`0x007f95c3`/`0x006caec0`, flip vertical bottom-up, clear preto de estúdio e conversão direta BT.601 YUV420p→BGRA para a textura D3D9 (31/32 FMVs `2560x1440` decodificados via FFmpeg; fallback para o decoder EA + upload YUV→BGRA nativo em `ealogo_english_ntsc.vp6` `3840x2160` cujo AC stream falha no FFmpeg).
- **Tela cheia por padrão (`kit/host/sdl/main.cpp` + `kit/mods/display_settings.{h,cpp}` + `run-redux.sh` + Heroic):** flags `--fullscreen`/`--borderless`/`--windowed` e `RECOMP_WINDOW_MODE`; `run-redux.sh` inicia em `--fullscreen` (`NFSMW_WINDOW_MODE`) e `launchFullScreen: true` no atalho do Heroic (`NFSMWReduxRecompLinux`).
- **Paridade completa nos plugins residuais:**
  - `native/redux_visuals.c`: `RestoreBackfaceCulling` (`FN_006e2f50`), `RemoveLastGenEffects >= 1` (`FN_00503830`), `OptimizeRenderDistance` (`FN_006cf400`/`FN_006db310`), `FixNOSTrailLength/Position` (`FN_00742950`), `RainDropletsScale` (`FN_006d4620` + `1/aspect`), `0x004fae9a`/`0x004faeb0`, `0x007293d9` (`TEST AH,0x6`) e `SLOT_VEH_REFL_BRIGHT_HALF/FULL` (corrigindo shrink do sky-dome em `0x008f935c`).
  - `native/redux_fe_shadows.c` (`NFSMWFEShadows`): todos os 8 hooks nativos (`FN_00723fa0`, `FN_0074e160` + `0x0074e367`, `FN_0050d320`, `FN_006e0ab0`, `FN_006e54e0`, `FN_006c8000`, `FN_006c68b0`, `0x006dabb5`).
  - `native/redux_xenon.c` (`NFSMW_XenonEffects`): carga permanente de `GLOBAL\XenonEffects.tpk`, VB dinâmico / IB estático D3D9, faíscas/contrails com colisão parabólica + bounce + `[Elasticity]`, `LimitContrailRate`/`LimitSparkRate` e os 6 hooks (`FN_00508c30`, `FN_006bd620`, `FN_00503d00`, `FN_00509b30`, `FN_00750e20`, `FN_00745f20`).
  - Dois itens intencionalmente **não** portados: `NFSMWHDReflections` `DisableBackFaceCulling = 1` (`0x008fae44 = 0`, anula `RestoreBackfaceCulling`, dobra overdraw e degrada sombras 4096²) e `WidescreenFix` `FixResolutionText = 1` (substituído pelo menu interativo de 40 resoluções em `core.nfsmw`).

### Estágio 4C — Shaders Externos (`ps_3_0`) e Efeitos Xenon *(concluído)*
- `XNFS-ShaderLoader-MW` em `kit/dx/d3dx9.cpp` (`IDI_VISUALTREATMENT_FX` externo 10.944 B, `PRES`/`PRSI`, FXLC `rcp`/`exp2`/`rsq`/`dot`, save/restore de render states em `Begin`/`End`).
- **Registradores booleanos (`b0..b15`)** em `kit/dx/` e `kit/host/gpu/vulkan/d3d9_vulkan.cpp` + `d3d9_shadergen.cpp` (GLSL/MSL/WGSL com cast `u32()`), habilitando `visualtreatment_branching`.
- `NFSMW_XenonEffects` (`native/redux_xenon.c` + `game.toml`): carga permanente de `GLOBAL\XenonEffects.tpk`, renderizador D3D9 VB/IB nativo, `Attrib::Instance`/`EmitterData` corrigidos, faíscas com colisão e contrails verificados visualmente.

### Estágio 4D — `NextGenGraphics` (`Retouch Graphics v9`) Nativo em Vulkan 64-bit *(concluído)*
- API de textura host 64-bit em `kit/dx/d3d9.cpp` (`d3d9_create_host_texture_2d()`, `d3d9_release_host_texture()`, `d9_host_owned`, com `imports_cs_drain()`).
- `native/redux_textures.c`: indexa **644 `gameId`s únicos** de `TexturePackInfo.json` (tabela hash 2048 buckets), decoder puro-C para `.dds` (`DXT1/3/5/BGRA/RGBA/RGB24`, geração de cadeia completa de mipmaps 2x2 ponderada por alfa para os `146/674` DDS com 1 mip e correção `alpha=255` em RGB sem `DDPF_ALPHAPIXELS`) e `.png` (via `mz_uncompress` / `recomp_miniz`), upload de **100+ texturas HD DDS** + `GenericTextures` (`SFX_WAVES_NORM.dds`, `2DNOISE.png`, `WATER_R0_NORMAL.png` — 3/3 `ok`), bindings `Diffuse`/`Normal`/`Height` (`0x00982cbc -> +0x844`)/`Specular` + `SetTexture(0)` no caminho fixed-function, hooks `FN_006c6cc0` / `FN_006c6d10`, e `FN_006d6cf0` (`NextGenShaderValues` + `TimeOfDaySlider`).
- **Filtragem anisotrópica e defaults Redux (`kit/` + `mods/core/nfsmw/nfsmw.c` + `native/redux_visuals.c`):** `host_d9_set_filtering()` sincronizado com `mods_display_filtering()` em `kit/host/gpu/vulkan/d3d9_vulkan.cpp` (trilinear / 4x / 8x / 16x anisotrópico + `D3DSAMP_MIPMAPLODBIAS` limitado a `maxSamplerLodBias`) e defaults de `Settings.ini` em perfis limpos (`g_TextureFiltering=2`, `g_WorldLodLevel=3`, `g_CarEnvironmentMapEnable=3`, `g_CarEnvironmentMapUpdateData=3`, `g_OverBrightEnable=1`).

### Critério de saída
- ✅ Todas as fases (0–4) e as correções visuais de sombras (`ps_1_x` clamp + `SLOT_SHADOW_DEPTH_BIAS` + `CLAMP_TO_BORDER`), reflexos/retrovisor (`RestoreShaders` + `REFLECTEDTEX` guard + máscara alfa VT-off), `d3dx9` sampler clobber e texturas HD implementadas e verificadas na RX 6750 XT sob Vulkan nativo: `build/package/SpeedRecomp/SpeedRecomp` empacotado (`--regenerate` exit `0`), `pytest` `10/10`, `ctest` `4/4` (`d3d9_raster_tests`, `pad_tests`, `keypad_tests`, `controls_tests`), `pop_smoke` limpo em `g_ShadowDetail=1` (Runs 1 e 3: `(4,4,5)` caiu de 59k–178k para `6–102` pixels, `0` `watersea`/`world_fixed` em `rt 149`/`136`/`154`) e `g_ShadowDetail=2` VT ON/OFF (`RECOMP_GPU_VALIDATE=1`, `0` erros `VUID-`, `faults=0`, `(26,14,7)=0`, sombras dinâmicas nítidas e retrovisor arredondado nos dois modos).
- ✅ Faróis dianteiros (`0x00751b89`/`0x00751b8f` -> slots `0x1f`/`0x1d`, sincronização de peças pareadas em `native_00756e90`, teclas reais `H`/`O` em `redux_extra_options.c` + `0x006703b0`) e otimização de quedas de FPS na destruição de cenário (fatias transitórias no `cur_->ring` para VB/IB dinâmicos, `VkPipelineCache` persistente em `<profile>/d3d9-vk-pipeline.cache`, occlusion queries não-bloqueantes no desktop `2.00 -> 1.00 sync/frame`, gating de partículas no retrovisor `RestoreDetails >= 2`, e deduplicação/pré-aquecimento de DDS `/EFFECTS/`): `0` erros `VUID-`, showroom Corolla/Punto/Civic validado visualmente, queda de colisão reduzida de `-34.1 fps` (`+1.90 ms` game / `+0.96 ms` gpu / `2.09 ms` sync) para `-6.8 fps` (`+0.60 ms` game / `+0.30 ms` gpu / `0.26–0.49 ms` sync, `120.0 fps` em `1784 draws/frame`).
- ✅ Paridade completa dos 14 plugins `.asi` do Redux verificada na build final (`--regenerate` `36384/36391`, `0` erros, `0` warnings; `pop_smoke` + `SpeedRecomp` empacotados; `pytest` `10 passed in 0.05s`; `tools/test.py` `693 passed, 3 skipped in 30.83s`; smokes `My Cars`, `Quick Race` Tollbooth/Xenon sparks e `Quick Race Mode Select` em `1280x720` com `RECOMP_GPU_VALIDATE=1`, `0` `VUID-`, `0` thunks, `faults=0`, save `Diogo` carregando sem erro).
