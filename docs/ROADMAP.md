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
- Catalogar os endereços/hooks de `NFSMWRaceFixes.asi`, `NFSMWGraphics.asi` e `BloomResIncreaser.asi` via análise estática.

### Critério de saída
- ✅ Manifesto de Fase 0 fechado e `tools/build.py --stub` compilando com sucesso no Linux (`clang` + `Ninja`).

---

## Fase 1 — Base MW 1.3 Compilando e Bootando Nativo no Linux (SDL3 + Vulkan) *(concluída — corrida 3D verificada)*

### Concluído
- `tools/analyze.py` ajustado para aceitar Ghidra `12.2` e criar projeto temporário em `/tmp` (evitando erro do Ghidra com `.t3` no caminho).
- Análise headless Ghidra 12.2 concluída em `3m51s`: **`25.765 / 25.765`** funções exportadas em `analysis/decompiled/speed.exe.bak/functions.tsv`.
- Tradução estática e build nativo Linux concluídos (`tools/build.py --jobs 16` e `--target smoke --jobs 16`):
  - **`36.382 / 36.389`** funções traduzidas (`41.903` entry points, `183` chunks C, `505/506` jump tables decodificadas, `0` falhas de tradução, `0` instruções não modeladas, `0` `table_gaps`, `0` erros de recuperação).
  - Executáveis gerados: `build/package/SpeedRecomp/SpeedRecomp` (via `./run-redux.sh`) e `build/recomp/pop_smoke`.
- **Correções de bring-up no `game.toml`, `native/redux_fixes.c` e `kit/`:**
  - `guest_size = 0x60000000` (1,5 GB, abaixo de `0x80000000`) eliminando o OOM ao ler `GLOBAL/GlobalB.lzc` (149 MB).
  - `entry_points` adicionou `0x006f58d0` (`NISActivity::OnTask`), `0x007398a0` e `0x007515d0`.
  - `native_00501640` (`eModel::ReplaceLightMaterial` null-`ECX` guard, espelhando o diff de 20 bytes do `speed.exe` local).
  - Expansão do ring buffer `STRM` para FMVs 4K VP6 (`0x00517528`, `0x0055975c`: `640 KB → 8 MB`).
  - `kit/host/gpu/vulkan/d3d9_vulkan.cpp`: `barrier_after_pass()` e `barrier_after_transfer()` + correção de `make_image()`/`placeholder*()` eliminando frames pretos e blits quebrados no RADV (`VK_LAYER_KHRONOS_validation` com 0 erros em runtime).
  - `kit/dx/d3dx9.cpp`: parser/execução de `PRES` (`0x46580201`) + `PRSI` e opcodes FXLC (`rcp`, `exp2`, `rsq`, `dot`), carregamento externo de `.fx` (`XNFS-ShaderLoader-MW`), e save/restore de render states em `ID3DXEffect::Begin`/`End` (corrigindo vazamento de `ALPHABLENDENABLE` que deixava o céu preto na corrida).
- **Verificação end-to-end e visual (AMD Radeon RX 6750 XT, RADV Vulkan 1.4):**
  - Execução em janela `./run-redux.sh` (`build/verify-app/`): swapchain Vulkan `mailbox` `1280x960`, `199,92 Hz`, `core.nfsmw` (120 Hz, widescreen), `IDI_VISUALTREATMENT_FX` externo (10.944 B), 160 carros, áudio 48 kHz stereo, FMVs 4K reproduzidos sem travar.
  - Smoke test `smoke/quick-race.script` (`build/verify-race-sky/`): **`41/41` passos**, `20.917` frames apresentados, `19.255` áudio plays, `non-black: presented 0.963`, **`faults=0`**, **`guest exit code: 0`**, **`undeliverable calls: none`**.
  - Frames PNG inspecionados visualmente: tela de título `MOST WANTED REDUX V3`, showroom 3D iluminado com BMW M3 GTR, Quick Play Brief e corrida 3D completa com Toyota Corolla GT-S (AE86), rivais, tráfego, prédios, sombras, céu nublado com brilho solar e montanhas, HUD/minimapa/velocímetro (`62 MPH`, progresso `0% → 5%`).
  - Suítes automatizadas: `pytest -q tests` (`10 passed`), `tools/test.py` (`693 passed, 3 skipped`).

### Pendências conhecidas / próximas melhorias
- Hang no teardown de `pop_smoke` dentro de `~VulkanDevice()` após `guest exit code: 0` (emite `VUID-vkDestroyDevice-device-05137` na saída do harness; `SpeedRecomp` real encerra via `platform_ui_process_exit(0)` sem travar).
- Investigar os `guest thunk ... stopped` reportados no log (ex.: `0x008196c2`) durante carregamento de áudio/corrida.
- Validar 5/5 execuções consecutivas e fluxo de Career além do Quick Race.
- `run-redux.sh` adicionado para execução direta no Linux com `NFSMW_DIR` / `NFSMW_EXE` configuráveis.

### Critério de saída
- ✅ Build nativo Linux compilando, executando em janela Vulkan, menus + showroom 3D + corrida 3D com céu/iluminação/carros add-on/HUD/áudio verificados visualmente (`41/41` passos, `faults=0`, `exit code 0`).

---

## Fase 2 — Suporte Nativo a Limit Adjuster / Unlimiter e Assets Completos do Redux *(núcleo funcional concluído)*

### Concluído
- Arena guest expandida para `1.5 GB` (`guest_size = 0x60000000`) e `ExpandMemoryPools` (`game.toml`: `0x2c8000`, `0xfa000`, `0x8000`, `FEngMemoryPoolSize=0xbe6e0`, `CarLoaderPoolSizes=0x1cc00`).
- **Car Type Unlimiter** (`game.toml` + `native/redux_fixes.c`): `LoaderCarInfo` (`0x00756a90`) dinâmico (`CarCount=160`, `0x8200` B) com 10 sites patchados (`SLOT_CAR_COUNT=0x00a1ed80`, `SLOT_CAR_ARRAY_BYTES=0x00a1ed84`) e `DisappearingWheelsFix` (`0x00742519`).
- **`SpeedReflect` núcleo** (`native/redux_fixes.c`, `0x00503380`): registro automático de `CARS\WHEELS5..9\{TEXTURES,GEOMETRY}.BIN` (5 packs extras de textura e 5 de geometria carregados).
- **`NFSMWHDContentSupport` núcleo** (`game.toml` + `native/redux_fixes.c`): `HDFMVSupport` (`1024x512` lógico), `HDCursorSupport` (`16x16`) e `HDFontSupport` (`0x00585d60` / `0x006d1260` para os 6 hashes de fonte HD).
- **`NextGenGraphics` (`Next Gen Shader Values`)** (`native/redux_fixes.c`, `0x006d6cf0`): publica `STANDARD_BRIGHTNESS`, constantes de neblina Preetham (`FOG_BR_PLUS_BM`, `FOG_ONE_OVER_BRBM`, `FOG_CONST1..3`, `FOGVALUE`), `SKYFOGPOS`, `SURFACE_REFLECTION`, `RAIN_INTENSITY`, `CARSHADOWCOLOUR`, `METALLICSCALE`, `TEXTUREANIMOFFSET`, `g_fShadowMapBias`, `SHADOWMAP_ENABLED`, `SHADOWMAP_CAR_SHADOW_ENABLED` e sincroniza `COLORWRITEMODE = 7` nos efeitos FXC 10.1 (`brightness=7 fog_c1=8 cw_mode=21 shaders bound`).

### Pendente
- Parser nativo completo de `scripts/NFSMWUnlimiterSettings.ini` e dos 69 arquivos em `scripts/UnlimiterData/` (`_General.ini`, `_CarManufacturers.ini`, `_BonusCars.ini`, `_CopDestroyedStrings.ini`, `_FNGFixes.ini`, `<CAR>.ini`), `ReplacementModel`, `TrafficCarCount`, customização extra e correções restantes (`SecondaryLogoFix`, `AddOnCopsDamageFix`, `ChallengeSeriesOpponentNameFix`, `PaintMenuFix`, `FNGFix`, `MyCarsBackroom`).
- Portar `NFSMWRaceFixes` (`NFSMWRaceFixesSettings.ini`) e demais recursos de `SpeedReflect` (ex.: `HUDS_Custom_*.bin`).
- Testar todos os carros add-on em Free Roam, garagem e corridas com polícia/tráfego.

---

## Fase 3 — Widescreen Fix Completo, Extra Options, ExtendedInput (SDL3) e HUD/Câmera

### Entregas
- Estender `mods/core/nfsmw/nfsmw.c` para cobrir as opções de `NFSMostWanted.WidescreenFix.ini`: `Scaling = 1` (Xbox 360 FOV), `HUDWidescreenMode`, `FMVWidescreenMode = 2`, `AutoFitFE`, `AutoFitFMV`, `CustomUserFilesDirectoryInGameDir = SAVE`, `WriteSettingsToFile`, `SimRate = -1`, `ForceHighSpecAudio = 1`, `ShadowsRes = 4096`, `ShadowsFix`, `ImproveShadowLOD` e `RainDropletsScale = 0.5`.
- Portar `NFSMWExtraOptions` (v10.0.1) lendo `NFSMWExtraOptionsSettings.ini` (desbloqueios, opções de corrida/Heat Level/Cop Density, câmera, garagem, debug e hotkeys).
- Implementar camada moderna de entrada via **SDL3 Gamepad API**: hotplug, gatilhos analógicos independentes, deadzone configurável, rumble e remapeamento inspirado em `xan1242/NFS-XtendedInput`, com ícones Xbox/PlayStation (`buttons-xbox.tpk`, `buttons-playstation.tpk`, `GLOBAL/XtendedInputButtons.tpk`).
- Adicionar overlay leve opcional (ex.: Dear ImGui sobre SDL3/Vulkan) para ajustes em tempo real no Linux (resolução, modo de janela, perfil gráfico Redux e remapeamento de controles).

### Critério de saída
- Gameplay completo em 16:9 / ultrawide com HUD e FMVs corretos, opções do Extra Options funcionais, teclado e gamepad USB/Bluetooth com ícones corretos e saves persistindo em `SAVE/`.

---

## Fase 4 — Pipeline Visual Vulkan Completo do Redux

### Estágio 4A — Parâmetros e Pós-Processamento
- `NFSMWGraphics`: override de `VisualTreatment` (RGB, ColorBloom, Saturation, BlackBloom), `UnderCarShadowDarkness` e hotkeys (`V` / reload).
- `NFSMWMotionBlurController`: `MotionBlurAmount = 0.5`, `MotionBlurMinEffectiveSpeed = 25.0`.
- `BloomResIncreaser`: escalonamento dos render targets de bloom no backend Vulkan.

### Estágio 4B — Sombras e Reflexos HD
- `NFSMWHDReflections` (v2.5): render targets escaláveis em VRAM host Vulkan para reflexos de carro (`VehicleScale`), estrada (`RoadScale`) e retrovisor (`MirrorScale`), `ImproveReflectionLOD`, `ForceEnableMirror`, `RestoreShaders`, `RestoreDetails`, `RestoreVisualTreatment`, `RestoreWaterReflections` e `DisableBackFaceCulling`.
- `NFSMWFEShadows` (v2.1): sombras de mundo e carro no Front-End (`RenderWorldShadows`, `RenderCarShadows`, `DisableShadowsOnCars`).
- Shadow maps em alta resolução (**4096²**) usando formato depth nativo em Vulkan (sem limitações de `INTZ`/`DF24` do D3D9).

### Estágio 4C — Shaders Externos (`ps_3_0`) e Efeitos Xenon *(loader externo + PRES/PRSI + Begin/End concluídos)*
- `XNFS-ShaderLoader-MW`: implementado em `kit/dx/d3dx9.cpp` (`X_D3DXCreateEffectFromResourceA` carrega `.fx` externos como `IDI_VISUALTREATMENT_FX` 10.944 B do diretório do jogo, com proteção contra path traversal); adicionados parser/execução de `PRES` (`0x46580201`) + `PRSI`, opcodes FXLC (`rcp`, `exp2`, `rsq`, `dot`) e save/restore de render states em `ID3DXEffect::Begin`/`End`.
- Pendente: `NFSMW_XenonEffects` (`GLOBAL/XenonEffects.tpk`, contrails acima de `44.0 m/s`, faíscas, limite de `10000` partículas), além de suporte a bool registers (`bDepthOfFieldEnabled`, `bHDREnabled`) na técnica alternativa `visualtreatment_branching`.

### Estágio 4D — `NextGenGraphics` (`Retouch Graphics v9`) Nativo em Vulkan 64-bit
- Implementar `CustomTextureLoader` nativo lendo `NEXTGENGRAPHICS/TexturePacks/Retouch Graphics v9/TexturePackInfo.json` (688 arquivos `.dds`) e `NEXTGENGRAPHICS/GenericTextures/` (`SFX_WAVES_NORM.dds`, `2DNOISE.png`, `WATER_R0_NORMAL.png`), enviando as texturas diretamente para `VkImage` em memória host 64-bit / VRAM (eliminando os erros `0x8007000e E_OUTOFMEMORY` do Windows 32-bit).
- Replicar `Next Gen Shader Values` e `Time of Day Slider` diretamente no hook de constantes D3DX/Vulkan.

### Critério de saída
- Paridade visual com o Redux no Windows (reflexos HD, sombras FE/in-game, visual treatment `ps_3_0`, texturas `Retouch Graphics v9` sem OOM e efeitos Xenon) mantendo **>= 60 FPS estáveis** em 1080p/1440p na RX 6700 XT sob Vulkan nativo com validation layers limpas.
