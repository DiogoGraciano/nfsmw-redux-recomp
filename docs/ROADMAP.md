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
  - `pytest -q tests`: **`10 passed`** (`0.04s`); `tools/test.py`: **`693 passed, 3 skipped`** (`31.12s`).
  - **5/5 execuções consecutivas** de `smoke/quick-race.script` (`build/verify-5x-final/`): todas `RC=0`, `41/41` passos, `presented 1.000`, `faults=0`, `guest exit code: 0`, `undeliverable calls: none`. Na execução 5 (`RECOMP_D3D9_STATS=1`): **`118.0–120.2 FPS`**, `gpu 5.02–5.95 ms/frame`, `game thread 4.87–5.60 ms/frame`, `waited 0.00 ms/frame`, `19.6M+` draw calls.
  - `RECOMP_GPU_VALIDATE=1` em `smoke/quick-race.script` (`build/verify-val-final/`): `VAL_RC=0`, **`0` erros `VUID-`**, `41/41` passos, `14.668` frames, `presented 1.000`, `faults=0`, `undeliverable calls: none`.
  - `RECOMP_GPU_VALIDATE=1` em `smoke/title-to-menu.script` (`build/verify-teardown-val/`): `TTM_VAL_RC=0`, **`0` erros `VUID-`**, `guest exit code: 0`, `all expectations met`.
  - Execução ao vivo em janela `./run-redux.sh` (`build/verify-live-final.log`, `SIGTERM` após 15s): **`LIVE_RC=0`**, sem `SIGSEGV`/backtrace, swapchain `1280x960` (`199.92 Hz`), `guest exit code: 0`, `undeliverable calls: none`, áudio `693 pulls, 0 late, 0 starved, max gap 21.4 ms, 0 stream gaps`.

### Critério de saída
- ✅ Build nativo Linux compilando, encerrando sem crashes/hangs (`LIVE_RC=0`), validação Vulkan limpa (`0` `VUID-`) e **5/5** corridas 3D consecutivas verificadas.

---

## Fase 2 — Suporte Nativo a Limit Adjuster / Unlimiter e Assets Completos do Redux *(concluída)*

### Concluído
- Arena guest expandida para `1.5 GB` (`guest_size = 0x60000000`) e `ExpandMemoryPools` (`game.toml`: `0x2c8000`, `0xfa000`, `0x8000`, `FEngMemoryPoolSize=0xbe6e0`, `CarLoaderPoolSizes=0x1cc00`).
- **Parser nativo de configuração e tabelas (`native/redux_config.h`, `native/redux_config.c`):** lê **14 arquivos INI** do Redux (9 INIs de plugins + 5 tabelas em `scripts/UnlimiterData/`: `Manufs=128`, `CopStr=11`, `Bonus=30`, `FNG=14`, `Rims=31`).
- **Car Type Unlimiter (`game.toml` + `native/redux_fixes.c`):** `LoaderCarInfo` (`0x00756a90`) dinâmico (`CarCount=160`, `0x8200` B) com 10 sites patchados (`SLOT_CAR_COUNT=0x00a1ed80`, `SLOT_CAR_ARRAY_BYTES=0x00a1ed84`) e `DisappearingWheelsFix` (`0x00742519`).
- **`SpeedReflect` (`native/redux_fixes.c`, `0x00503380`):** registro automático de `CARS\WHEELS5..9\{TEXTURES,GEOMETRY}.BIN` (5 packs extras de textura e 5 de geometria carregados).
- **`NFSMWHDContentSupport` (`game.toml` + `native/redux_fixes.c`):** `HDFMVSupport` (`1024x512` lógico), `HDCursorSupport` (`16x16`) e `HDFontSupport` (`0x00585d60` / `0x006d1260`).
- **`NextGenGraphics` (`Next Gen Shader Values`, `native/redux_textures.c`, `0x006d6cf0`):** constantes Preetham fog, `STANDARD_BRIGHTNESS`, `SKYFOGPOS`, `SURFACE_REFLECTION`, `RAIN_INTENSITY`, `CARSHADOWCOLOUR`, `METALLICSCALE`, `TEXTUREANIMOFFSET`, `g_fShadowMapBias`, `SHADOWMAP_ENABLED`, `SHADOWMAP_CAR_SHADOW_ENABLED` e `COLORWRITEMODE = 7` (`brightness=7 fog_c1=8 cw_mode=21 shaders bound`).

### Critério de saída
- ✅ 160 carros e 14 arquivos INI/`UnlimiterData` carregados nativamente, packs `WHEELS5..9` registrados, carros add-on renderizados em corrida 3D (ex.: Toyota Corolla GT-S AE86, Lancia Delta HF Integrale).

---

## Fase 3 — Widescreen Fix Completo, Extra Options, ExtendedInput (SDL3) e HUD/Câmera *(concluída)*

### Concluído
- **`mods/core/nfsmw/mod.toml` + `mods/core/nfsmw/nfsmw.c`:** suporte estendido a `FMVWidescreenMode` (0/1/2), simulação a 120 Hz, widescreen Hor+, defaults de perfil limpo (`g_ShadowDetail=2`, `g_RoadReflectionEnable=3`, `g_CarEnvironmentMapEnable=1`), e **10 configurações Redux no menu F10** sincronizadas ao vivo nos slots de scratchpad `0x00a1ed8c..0x00a1edbc`.
- **`native/redux_extra_options.c`:** aplica `NFSMWExtraOptionsSettings.ini` nos globals verificados (`0x00901ae4..0x00905e20`, `0x00903384/88`, hotkey `F5` em `0x00926124`), ex.: `SB=(25.0,100.0,2.0)`, `Rain=1.00/0.45`, `Deadzone=10%`, `UnlockAll=0`.
- **Gamepad SDL3 + deadzone + ícones (`kit/host/controls/vpad.*`, `kit/dx/host_api.*`, `native/redux_fixes.c`):** `Vpad::set_deadzone()` / `host_pad_set_deadzone()` sincronizado ao vivo com `ExtraOptions`, registro automático de `scripts\buttons-xbox.tpk` / `buttons-playstation.tpk`, verificado com `smoke/pad-race.script` (`PAD_RC=0`, `58/58` passos, `17.574` frames, `17.819` audio plays, `faults=0`).

### Critério de saída
- ✅ Widescreen/FMV, ExtraOptions, menu F10 Redux, e gamepad SDL3 com deadzone e ícones Xbox/PS verificados sem falhas.

---

## Fase 4 — Pipeline Visual Vulkan Completo do Redux *(concluída)*

### Estágio 4A — Parâmetros e Pós-Processamento *(concluído)*
- `native/redux_visuals.c` + `game.toml`: `NFSMWGraphics` (globals verificados de `LoadSettings 0x006c1c00`, override de `VisualTreatment` em `0x00982af0`, `UnderCarShadowDarkness=90.0`, hotkeys `V`/reload), `MotionBlurController` (`0.50` / `25.0`) e `BloomResIncreaser` (`2x`, `320x240`).

### Estágio 4B — Sombras e Reflexos HD *(concluído)*
- `native/redux_visuals.c` (`FN_006c8770` `CreateShadowMap`): shadow map nativo **`4096x4096`** (`D24S8`, `depth mode=1 fmt=0x4b`).
- `NFSMWHDReflections` (`road=640x360`, `veh=256`, `mirror=512x252`) e `NFSMWFEShadows` (`1`) ativos em showroom e corrida.

### Estágio 4C — Shaders Externos (`ps_3_0`) e Efeitos Xenon *(concluído)*
- `XNFS-ShaderLoader-MW` em `kit/dx/d3dx9.cpp` (`IDI_VISUALTREATMENT_FX` externo 10.944 B, `PRES`/`PRSI`, FXLC `rcp`/`exp2`/`rsq`/`dot`, save/restore de render states em `Begin`/`End`).
- **Registradores booleanos (`b0..b15`)** em `kit/dx/` e `kit/host/gpu/vulkan/d3d9_vulkan.cpp` + `d3d9_shadergen.cpp` (GLSL/MSL/WGSL com cast `u32()`), habilitando `visualtreatment_branching`.
- `NFSMW_XenonEffects` (`native/redux_fixes.c` + `game.toml`): `GLOBAL\XenonEffects.tpk` registrado e patches verificados de partículas/contrails.

### Estágio 4D — `NextGenGraphics` (`Retouch Graphics v9`) Nativo em Vulkan 64-bit *(concluído)*
- API de textura host 64-bit em `kit/dx/d3d9.cpp` (`d3d9_create_host_texture_2d()`, `d3d9_release_host_texture()`, `d9_host_owned`, com `imports_cs_drain()`).
- `native/redux_textures.c`: indexa **644 `gameId`s únicos** de `TexturePackInfo.json` (tabela hash 2048 buckets), decoder puro-C para `.dds` (`DXT1/3/5/BGRA/RGBA/RGB24`) e `.png` (via `mz_uncompress` / `recomp_miniz`), upload de **100+ texturas HD DDS** + `GenericTextures` (`SFX_WAVES_NORM.dds`, `2DNOISE.png`, `WATER_R0_NORMAL.png` — 3/3 `ok`), hooks `FN_006c6cc0` / `FN_006c6d10`, e `FN_006d6cf0` (`NextGenShaderValues` + `TimeOfDaySlider`).

### Critério de saída
- ✅ Todas as fases (0–4) implementadas e verificadas na RX 6750 XT sob Vulkan nativo com `0` erros `VUID-`, **5/5** corridas `quick-race.script` (`118.0–120.2 FPS`, `gpu 5.02–5.95 ms/frame`), `pad-race.script` (`58/58`) e `./run-redux.sh` encerrando limpo (`LIVE_RC=0`).
