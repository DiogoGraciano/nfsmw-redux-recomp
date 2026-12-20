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

## Fase 1 — Base MW 1.3 Compilando e Bootando Nativo no Linux (SDL3 + Vulkan) *(em andamento — primeiro boot validado)*

### Concluído
- `tools/analyze.py` ajustado para aceitar Ghidra `12.2` e criar projeto temporário em `/tmp` (evitando erro do Ghidra com `.t3` no caminho).
- Análise headless Ghidra 12.2 concluída em `3m51s`: **`25.765 / 25.765`** funções exportadas em `analysis/decompiled/speed.exe.bak/functions.tsv`.
- Tradução estática e build nativo Linux concluídos (`tools/build.py --regenerate --jobs 16`):
  - **`36.382 / 36.389`** funções traduzidas (`41.903` entry points, `183` chunks C, `505/506` jump tables decodificadas, `0` falhas de tradução, `0` instruções não modeladas, `0` `table_gaps`, `0` erros de recuperação).
  - Executável gerado: `build/recomp/SpeedRecomp` / `build/package/SpeedRecomp/SpeedRecomp` (ELF x86_64 dinâmico com `libavformat.so.61`, `libavcodec.so.61`, `libavutil.so.59`).
- **Primeiro boot probe (`build/phase1-probe.log`, RX 6700 XT / Vulkan 1.4 RADV):**
  - Swapchain Vulkan `mailbox` `1280x960` a `199.92 Hz`, `core.nfsmw 1.0.0` carregado (120 Hz, widescreen ativo), áudio OpenAL/SDL3 `48000 Hz` stereo + streaming ativos.
  - `Direct3DCreate9` → Vulkan ativo; `IDI_FILTER_FX`, `IDI_VISUALTREATMENT_FX` (**`ps_3_0`**, 14 constantes vinculadas, 0 não casadas) e `IDI_FE_FX` compilaram e emitiram os draws 1–8 no back buffer.
  - **Bloqueio encontrado (confirmando a previsão da Fase 2):** ao ler `GLOBAL/GlobalB.lzc` (149 MB) do Redux, o jogo requisitou `184.320.208` B (~176 MB) contíguos no heap guest, mas o maior bloco livre na arena padrão de `384 MB` (`guest_size = 0x18000000`) era `181.550.992` B (~173 MB), causando `out of guest heap` → `INT 03` em `0x004655c7` → `SIGSEGV` em `0x00464535`.
  - Nota adicional do log: `NISActivity::OnTask hook at 006f58d0 not installed` e `guest pointer unavailable (vtable-mismatch)` no ponteiro DInput8 ainda em sentinela.

### Pendente para encerrar a Fase 1
- Expandir `guest_size` em `game.toml` (ex.: `0x40000000` = 1 GB) e retestar o boot do Redux até menus/Quick Race/Career.
- Verificar por que o hook `NISActivity::OnTask` (`0x006f58d0`) não foi instalado nesta análise Ghidra 12.2 (adicionar em `entry_points` se necessário).
- Incorporar o null-check de `0x00501640` nos patches/overrides nativos.
- Investigar e resolver eventual hang intermitente no carregamento de corrida reportado no upstream, usando `codepdbh/nfsmwpc-recompiled` como referência para sincronização de threads, `forced_seeds` e pacing/clock.

### Critério de saída
- **5/5 execuções consecutivas** entrando nos menus, iniciando Quick Race e Career, sustentando **60/120 FPS** estáveis no Linux com Vulkan + SDL3, áudio funcionando e encerrando com `exit code 0`.

---

## Fase 2 — Suporte Nativo a Limit Adjuster / Unlimiter e Assets Completos do Redux

### Entregas
- Expandir a arena de memória guest (`guest_size` de `384 MB` para **512 MB–1 GB**) e os memory pools internos do motor (`ExpandMemoryPools`).
- Implementar em `mods/redux/unlimiter/` (C/C++ nativo):
  - **`NFSMWUnlimiter` (v3.3.1):** parser de `scripts/NFSMWUnlimiterSettings.ini` e dos 69 arquivos em `scripts/UnlimiterData/` (`_General.ini`, `_CarManufacturers.ini`, `_BonusCars.ini`, `_CopDestroyedStrings.ini`, `_FNGFixes.ini` e `<CAR>.ini`), `ReplacementModel`, `TrafficCarCount`, hooks de fabricantes/customização extra/random parts/bonus cars e correções (`DisappearingWheelsFix`, `SecondaryLogoFix`, `AddOnCopsDamageFix`, `ChallengeSeriesOpponentNameFix`, `PaintMenuFix`, `FNGFix`, `MyCarsBackroom`).
  - **`SpeedReflect` (v1.2):** anexação de `.bin` customizados (`HUDS_Custom_*.bin`, etc.) e desbloqueio de tabelas de vinis/limites do Binary.
  - **`NFSMWHDContentSupport` (v2.0):** suporte aos limites de geometria/texturas HD (`GlobalB.lzc` 149 MB, `InGameA.bun` 107 MB, 167 pastas em `CARS/`).
  - **`NFSMWRaceFixes` (v1.2):** portar as correções ativas em `NFSMWRaceFixesSettings.ini`.

### Critério de saída
- Carregar a instalação completa de `/mnt/Dados-SSD/Games/NFSMW-Redux` sem crashes no showroom, na garagem (incluindo carros add-on e customização), em Free Roam e em corridas com tráfego e polícia.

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

### Estágio 4C — Shaders Externos (`ps_3_0`) e Efeitos Xenon
- `XNFS-ShaderLoader-MW`: interceptar `D3DXCreateEffectFromResourceA` para carregar `IDI_VISUALTREATMENT_FX` externo do disco; validar e estender `dx/d3d9_shader.cpp` e `d3d9_shadergen.cpp` do `recomp-kit` para compilar todas as instruções `ps_3_0` desse efeito para SPIR-V sem artefatos.
- `NFSMW_XenonEffects`: carregar `GLOBAL/XenonEffects.tpk`, contrails acima de `44.0 m/s`, faíscas e limite de `10000` partículas (`NGEffectListSize = 500`).

### Estágio 4D — `NextGenGraphics` (`Retouch Graphics v9`) Nativo em Vulkan 64-bit
- Implementar `CustomTextureLoader` nativo lendo `NEXTGENGRAPHICS/TexturePacks/Retouch Graphics v9/TexturePackInfo.json` (688 arquivos `.dds`) e `NEXTGENGRAPHICS/GenericTextures/` (`SFX_WAVES_NORM.dds`, `2DNOISE.png`, `WATER_R0_NORMAL.png`), enviando as texturas diretamente para `VkImage` em memória host 64-bit / VRAM (eliminando os erros `0x8007000e E_OUTOFMEMORY` do Windows 32-bit).
- Replicar `Next Gen Shader Values` e `Time of Day Slider` diretamente no hook de constantes D3DX/Vulkan.

### Critério de saída
- Paridade visual com o Redux no Windows (reflexos HD, sombras FE/in-game, visual treatment `ps_3_0`, texturas `Retouch Graphics v9` sem OOM e efeitos Xenon) mantendo **>= 60 FPS estáveis** em 1080p/1440p na RX 6700 XT sob Vulkan nativo com validation layers limpas.
