# Arquitetura — NFSMW-Redux-Recomp (Linux x86_64, SDL3 + Vulkan)

## 1. Visão Geral e Objetivo

O **NFSMW-Redux-Recomp** é uma recompilação estática nativa para Linux (`x86_64`, **SDL3 + Vulkan**) de *Need for Speed: Most Wanted (2005)* PC v1.3 (`speed.exe`), com suporte nativo aos assets, limites expandidos, funcionalidades dos plugins `.asi` (reimplementados em C/C++ nativo) e pipeline gráfico do modpack **Redux**.

Na máquina local foi identificada uma instalação completa do modpack em `/mnt/Dados-SSD/Games/NFSMW-Redux` (**12 GB**, **167 pastas** em `CARS/`, **69 arquivos** em `scripts/UnlimiterData/`, **688 arquivos** em `NEXTGENGRAPHICS/TexturePacks/` e **14 plugins `.asi`** além de `dinput8.dll` e `fmt.dll`).

> **Nota legal:** nenhum executável, textura, áudio, vídeo, arquivo `.bin`/`.bun`/`.lzc` ou código C gerado a partir de `speed.exe` será versionado neste repositório. O projeto consome exclusivamente a instalação local do usuário em tempo de build e execução.

---

## 2. Avaliação Comparativa das Bases Open-Source

| Projeto | Alvo / Binário | Licença | Atividade / Popularidade | Stack Gráfica & Host | Veredito |
| --- | --- | --- | --- | --- | --- |
| **`veritr1x/nfsmw-recomp` + `veritr1x/recomp-kit`** | **PC 2005 Black Edition (`speed.exe` 1.3 x86)** — SHA-256 `80774c2e...` | **MIT** | Ativo até nov/2026 (52★ / 35★) | AOT x86 → C (Ghidra + tradutor Python), preset **Linux (`clang` + `Ninja`)**, **SDL3**, **Vulkan** (+ Metal/WebGPU), tradutor D3D9 bytecode SM 1.x/2.0/3.0 → GLSL/SPIR-V, DirectSound/OpenAL + `.abk`, DirectInput | **Base principal recomendada** |
| **`codepdbh/nfsmwpc-recompiled`** | **PC `speed.exe` 1.3** — mesmo SHA-256 `80774c2e...` | Sem SPDX explícito | Ativo até dez/2026 (191★) | Lifting via `pcrecomp` (41.262 funções, 0 falhas), Windows MSVC x86 + Android ARM64/ARMv7 via **DXVK**, módulos lifted (`d3dx9_26.dll`, `.abk`, `server.dll`); overlay `mods/` só para dados | **Referência técnica** (seeds, pacing/threads, fallback DXVK para SM3) |
| **`DEBARSHI-SARKAR/nfsmw-recomp-android`** | Fork de `veritr1x/nfsmw-recomp` (PC `speed.exe`) | Derivado | Pin antigo (out/2026, 14★) | Foco em Android ARM64 | Superado pelo upstream |
| **`Katon17/nfsmw-linux`** | **Xbox Original (`.xbe`)** via `XboxXBE-Recomp` | GPL-3.0 | Ativo até dez/2026 (31★) | Linux x86_64 nativo, SDL3 + Vulkan 1.1 + ImGui (F10) | **Incompatível como base** (binário, offsets, VLT e mods do Redux são PC); referência de UX Linux |
| **`SpeedBreakerProject/speedbreaker`** / **`madelrandel-blip/NFSMW-Recompiled`** | **Xbox 360 (PowerPC `.xex`)** via `XenonRecomp` | GPL-3.0 / C | 779★ / 275★ | Linux/macOS/Steam Deck/Windows | **Incompatível como base** (outra arquitetura e formato de assets) |
| **Do zero** | PC `speed.exe` 1.3 | Própria | — | — | **Inviável como caminho crítico** (~41k funções x86, 300 imports Win32 de 14 DLLs, D3D9 + 32 `.fx`, `.abk`, DirectInput) |

### Por que `veritr1x/nfsmw-recomp` + `recomp-kit`?
- Já targets o **mesmo executável PC (`speed.exe` 1.3)** e possui preset Linux nativo com `clang`, `Ninja`, **SDL3** e **Vulkan**.
- O `recomp-kit` já decodifica bytecode **D3D9 SM 1.x, 2.0 e 3.0** (`dx/d3d9_shader.h`, `dx/d3d9_shadergen.cpp`), essencial para os `.fx` do jogo e do Redux (`IDI_VISUALTREATMENT_FX` usa `ps_3_0`).
- Possui infraestrutura pronta de patching para recompilação estática: `game.toml` com `operand_redirects`, patches de instruções em tempo de tradução, `native/*.c` overrides, arena configurável (`guest_size = 0x18000000` = 384 MB, facilmente expansível) e API de mods C (`mods/core/nfsmw/nfsmw.c`) que já porta grande parte do **Widescreen Fix** e simulação a **120 Hz**.
- Licença **MIT** limpa.

### Riscos conhecidos da base escolhida
1. **Hang intermitente no carregamento de corrida**: reportado no README do upstream no macOS no pin atual (`adfd434`, nov/2026); Windows passou duas corridas limpas e Linux renderizou corrida em pin anterior (ainda não revalidado no pin mais recente). Mitigação: usar `codepdbh/nfsmwpc-recompiled` como referência para sincronização de threads, `forced_seeds` e pacing.
2. **Diferença de SHA-256 / `.rsrc` no `speed.exe` local**: detalhada na Seção 4 abaixo.

---

## 3. Arquitetura em Camadas do `nfsmw-redux-recomp`

```mermaid
flowchart TD
    subgraph L1["Camada 1: Guest Recompilado (AOT x86 -> C)"]
        EXE["speed.exe 1.3 (traduzido via Ghidra + recomp-kit)"]
        ARENA["Arena Guest Expandida (512 MB - 1 GB)\n+ Pools internos do Unlimiter"]
    end

    subgraph L2["Camada 2: Runtime Win32 / DirectX (recomp-kit)"]
        WIN32["KERNEL32 (157) / USER32 (41) / ADVAPI32 / SHFOLDER"]
        AUDIO["DSOUND / WINMM -> OpenAL + interpretador .abk (recomp_run_thunk_quiet)"]
        INPUT["DINPUT8 -> SDL3 Gamepad / Keyboard + Force Feedback (IDirectInputEffect)"]
        D3D9["Shims d3d9 / d3dx9_26 + D3DX Effects (.fx)"]
        VFS["VFS case-insensitive sobre /mnt/Dados-SSD/Games/NFSMW-Redux"]
    end

    subgraph L3["Camada 3: Hooks e Mods Nativos (native/ + mods/core/nfsmw/ + game.toml)"]
        CORE["Core & Limits:\nredux_config.{h,c} (15 INIs + UnlimiterData, resolver CI Linux),\nredux_fixes.c (SpeedReflect, HDContentSupport, XenonEffects,\nCARS\\BRAKES\\GEOMETRY.BIN, botões Xbox/PS, null-check 0x00501640),\nredux_unlimiter.c (Manufs, ReplacementModel, ForceLODA,\nRimBrands, BonusCars, CopsDamageFix, ForceStockAI),\nredux_race_fixes.c (ModeSelect, ícones/labels, 9 modos)"]
        QOL["QoL / Input / HUD:\nmods/core/nfsmw (WidescreenFix, 120 Hz, 12 opções F10 Redux),\nredux_extra_options.c (ExtraOptions, CarLimit=25, Heat 1..10,\nShowSpecialVinyls, 9 hotkeys), SDL3 deadzone + FFB rumble"]
        VIS["Visual / Graphics / Video:\nredux_visuals.c (NFSMWGraphics, Bloom 2x, MotionBlur,\nHDReflections 960x540/768x380, ForceEnableMirror,\n4096² Shadow + 0x006c86b0/c0 + WSF ShadowsFix/LOD/bias),\nredux_textures.c (Retouch Graphics v9 DDS/PNG,\nGenericTextures, NextGenShaderValues, TimeOfDay),\nredux_video.c (FFmpeg VP6 1440p + YUV420->BGRA direto)"]
    end

    subgraph L4["Camada 4: Backend Nativo Linux x86_64"]
        SDL["SDL3 (Janela --fullscreen/--borderless/--windowed,\nEventos, Gamepad, Deadzone, FFmpeg vp6/vp6f)"]
        VK["Vulkan 1.4 (RADV / RX 6750 XT)\nSM 1.1/1.4/2.0/3.0 + bool regs b0..b15 -> GLSL/SPIR-V\nShadow 4096² D24S8, Reflexos HD, Bloom 2x\nd3d9_create_host_texture_2d() em VRAM 64-bit\nRenderThread producer_m_ + shutdown limpo"]
    end

    EXE <--> ARENA
    EXE --> WIN32
    EXE --> AUDIO
    EXE --> INPUT
    EXE --> D3D9
    WIN32 --> VFS
    L3 -. "hooks / operand_redirects / overrides" .-> L1
    L3 -. "intercepta D3DX / texturas / RTs" .-> D3D9
    AUDIO --> SDL
    INPUT --> SDL
    D3D9 --> VK
    VIS --> VK
```

### Vantagem arquitetural crítica (64-bit Host vs OOM 32-bit do Windows)
No log local `/mnt/Dados-SSD/Games/NFSMW-Redux/scripts/NextGenGraphics.MostWanted.log`, o Windows x86-32 registra falhas reais de falta de memória (`Dx9TextureManager: Failed to load texture ... hresult=0x8007000e` = `E_OUTOFMEMORY`) ao carregar texturas `.dds` do pacote de gráficos dentro do espaço de endereçamento de 32 bits.

No **NFSMW-Redux-Recomp (`x86_64`)**:
- O guest `speed.exe` recebe uma arena isolada expandida (**512 MB a 1 GB**, acima dos 256/384 MB padrão do upstream) para acomodar `GlobalB.lzc` (149 MB), `InGameA.bun` (107 MB), 167 pastas de `CARS/` e pools do Unlimiter.
- As texturas de substituição do **NextGenGraphics (`Retouch Graphics v9`)** e os render targets de alta resolução (shadow maps 4096², reflexos HD de carro/estrada/espelho, bloom) vivem **fora da arena guest 32-bit**, diretamente em memória host 64-bit e VRAM Vulkan via `VkImage`, eliminando completamente o gargalo de OOM.

---

## 4. Inventário Técnico de Fase 0 (Instalação Local)

Caminho encontrado: `/mnt/Dados-SSD/Games/NFSMW-Redux` (**12 GB**).

### 4.1 Comparação de binários (`speed.exe` vs `speed.exe.bak` vs Upstream)

| Atributo | `speed.exe` (local) | `speed.exe.bak` (local) | Upstream (`veritr1x` / `codepdbh`) |
| --- | --- | --- | --- |
| Tamanho | `5.926.912` bytes | `5.926.912` bytes | `6.029.312` bytes |
| SHA-256 | `46f2b6818397caeb320d778c51325cb6954742370e905d8941667c27e7f373f3` | `0c5675a08cd71fd6d31ca87e992a915054bd8b80d268bff0561d7ecc2067e342` | `80774c2e5d619b4f120b48d4462896fd504c263399d203a238769cffde1d253c` |
| `ImageBase` / `EntryVA` | `0x00400000` / `0x007c4040` | `0x00400000` / `0x007c4040` | `0x00400000` / `0x007c4040` |
| `TimeDateStamp` | `0x438e4c8c` (2005-12-01) | `0x438e4c8c` (2005-12-01) | `0x438e4c8c` (2005-12-01) |
| `.text` | `VA 0x401000`, `VSize 0x48e2a5`, `Raw 0x48f000` | idêntico | idêntico |
| `.rdata` | `VA 0x890000`, `VSize 0x5971d` | idêntico | idêntico |
| `.data` | `VA 0x8ea000`, `VSize 0xdce10` | idêntico | idêntico |
| `.rsrc` | `VA 0x9c7000`, `VSize 0x57004` (32 `RT_RCDATA`) | idêntico | `VA 0x9c7000`, `VSize 0x7064e` |
| 5ª seção (sem nome) | `VA 0xa1f000`, `VSize 0x40e4e` | idêntico | `VA 0xa38000`, `VSize 0x40e4e` |
| Imports | 300 funções em 14 DLLs | 300 funções em 14 DLLs | 300 funções em 14 DLLs |

- **Diff exato `speed.exe` vs `speed.exe.bak`:** apenas **20 bytes** em `0x00501640..0x00501646` e `0x00501671..0x0050167d` — um patch de segurança adicionando verificação `test ecx, ecx; je 0x50166e` usando o padding `int3` adjacente para evitar dereferência de `this == NULL` antes de `mov ecx, [ecx+0xc]`.
- **Diferença para o binário do upstream:** `102.400` bytes (`0x19000`), concentrados na seção `.rsrc` (`0x57004` local vs `0x7064e` upstream), o que desloca a 5ª seção sem nome de `0x00a38000` para `0x00a1f000`.
- **Implicações práticas se usarmos `speed.exe.bak` local diretamente:**
  1. Validar byte-a-byte se `.text`, `.rdata` e `.data` coincidem com os endereços referenciados em `game.toml` do upstream.
  2. Realocar os slots de scratchpad/padding usados pelos hooks de `0x00a37700..0x00a37fff` para o padding pós-`.rsrc` local (`0x00a1e000..0x00a1efff`).
  3. Incorporar nativamente o null-check de `0x00501640` nos overrides/patches do `game.toml`.

### 4.2 Inventário dos plugins `.asi`, DLLs e assets ativos no Redux

| Arquivo | Versão / Tam. | Referência Open-Source (Licença) | Papel no Redux | Prioridade / Fase |
| --- | --- | --- | --- | --- |
| `dinput8.dll` | `1.0.0.0` (2,2 MB) | Ultimate ASI Loader | Carregador de `.asi` em Windows | Substituído pela camada nativa |
| `NFSMWUnlimiter.asi` | `3.3.1.1338` (284 KB) | `nlgxzef/NFSMWUnlimiter` (sem SPDX) | Pools de memória, 167 `CARS/`, 69 INIs em `UnlimiterData/` (`_General.ini`, `_CarManufacturers.ini`, `_BonusCars.ini`, `_FNGFixes.ini`, `_CopDestroyedStrings.ini`, INIs por carro), customização extra, fixes de rodas/pintura/FNG | **Crítico (Fase 2)** |
| `SpeedReflect.asi` | `1.2.0.0` (80 KB) | `SpeedReflect/SpeedReflect` (MIT) | Extensão do Binary para anexar `.bin` customizados e destravar tabelas de vinis/limites | **Crítico (Fase 2)** |
| `NFSMWHDContentSupport.asi` | `2.0.0.0` (200 KB) | `AeroWidescreen/NFSHDContentSupport` (GPL-3.0) | Suporte a texturas/modelos HD e pools maiores | **Alto (Fase 2)** |
| `NFSMWRaceFixes.asi` | `1.2.0.1337` (217 KB) | Sem repo público óbvio (RE + `.ini`) | Correções de corridas/eventos (`NFSMWRaceFixesSettings.ini`) | **Médio (Fase 2/3)** |
| `NFSMostWanted.WidescreenFix.asi` | `1.0.0.0` (386 KB) | `ThirteenAG/WidescreenFixesPack` (GPL-3.0) | Resolução, FOV Hor+ (`Scaling=1`), HUD, FMV (`FMVWidescreenMode=2`), `ShadowsRes=4096`, `SimRate=-1`, `SAVE/`, `buttons-*.tpk` | **Alto (Fase 3)** *(parcial em `core.nfsmw`)* |
| `NFSMWExtraOptions.asi` | `10.0.1.1337` (278 KB) | `ExOptsTeam/NFSMWExOpts` (GPL-3.0) | Desbloqueios, opções de corrida/Heat Level/Cop Density, câmera, garagem e hotkeys | **Alto (Fase 3)** |
| `NFSMWGraphics.asi` | — (111 KB) | Fechado (RE trivial + `.ini`) | Visual Treatment RGB (`0.75/0.7/0.55`), ColorBloom (`0.8`), Saturation (`0.9`), BlackBloom (`0.7`), `UnderCarShadowDarkness=90`, hotkeys | **Médio (Fase 4)** |
| `NFSMWHDReflections.asi` | `2.5.0.0` (239 KB) | `AeroWidescreen/NFSHDReflections` (GPL-3.0) | Reflexos HD de veículo/estrada/retrovisor, LOD, `ExpandMemoryPools`, `DisableBackFaceCulling`, `RestoreWaterReflections` | **Alto (Fase 4)** |
| `NFSMWFEShadows.asi` | `2.1.0.0` (201 KB) | `AeroWidescreen/NFSMWFEShadows` (GPL-3.0) | Sombras de mundo e carro no Front-End (estilo Xbox 360) | **Médio (Fase 4)** |
| `BloomResIncreaser.asi` | `1.0.0.0` (75 KB) | Fechado (RE trivial / nativo Vulkan) | Aumenta resolução do render target de bloom | **Baixo/Médio (Fase 4)** |
| `NFSMWMotionBlurController.asi` | `1.0.0.1337` (239 KB) | `nlgxzef/NFSMWMotionBlurController` (sem SPDX) | Intensidade (`0.5`) e velocidade mínima (`25.0`) do motion blur | **Médio (Fase 4)** |
| `NFSMW_XenonEffects.asi` | — (60 KB) | `xan1242/NFSMW_XenonEffects` (MIT) | Contrails, faíscas e partículas Xbox 360 via `GLOBAL/XenonEffects.tpk` (`MaxParticles=10000`, `NGEffectListSize=500`) | **Médio (Fase 4)** |
| `XNFS-ShaderLoader-MW.asi` | — (12,8 KB) | Variante MW de `xan1242/xnfs-shaderloader-carbon` (MIT) | Carrega `IDI_VISUALTREATMENT_FX` externo (10.944 B, bytecode FX compilado com **`ps_3_0`**) | **Alto (Fase 4)** |
| `NextGenGraphics.MostWanted.asi` + `fmt.dll` | — (1,2 MB + 112 KB) | Fechado (`osdever`; extração parcial em `Sh2dow/NextGenGraphics.MostUnWanted`) | 5 módulos (via log): *Custom Texture Loader* (`Retouch Graphics v9` — 688 arquivos + `GenericTextures/`), *Next Gen Shader Values*, *Next Gen Motion Blur*, *Front End Shadows*, *Time of Day Slider* | **Alto (Fase 4)** |

- **Observação de Input:** `GLOBAL/XtendedInputButtons.tpk` está presente no Redux (embora `NFSXtendedInput.asi` não esteja em `scripts/`). O repositório `xan1242/NFS-XtendedInput` (MIT) servirá como referência para suporte nativo completo via SDL3 Gamepad API na Fase 3.
- **Diretórios de destaque no Redux:** `CARS/` (167 pastas), `GLOBAL/` (`GlobalB.lzc` 149 MB, `InGameA.bun` 107 MB, `HUDS_Custom_00..10.bin`, `XenonEffects.tpk`, `XtendedInputButtons.tpk`), `NEXTGENGRAPHICS/TexturePacks/Retouch Graphics v9/` (688 arquivos), `NEXTGENGRAPHICS/GenericTextures/` (`SFX_WAVES_NORM.dds`, `2DNOISE.png`, `WATER_R0_NORMAL.png`), `scripts/UnlimiterData/` (69 arquivos), `IDI_VISUALTREATMENT_FX` (10.944 B na raiz).

### 4.3 Nota sobre licenças
`veritr1x/nfsmw-recomp` e `recomp-kit` são **MIT**, enquanto diversos `.asi` de referência (`WidescreenFixesPack`, `NFSMWExOpts`, `NFSHDReflections`, `NFSMWFEShadows`, `NFSHDContentSupport`) são **GPL-3.0**. Para manter a higiene de licenciamento, cada módulo nativo deverá optar explicitamente entre:
- **Reimplementação clean-room** em C/C++ nativo usando apenas endereços públicos do `speed.exe` e a especificação dos arquivos `.ini`; ou
- **Licenciamento GPL-3.0** para módulos que derivem diretamente de código GPL-3.0 (isolados claramente do runtime MIT).

---

## 5. Diagnóstico do Ambiente Local

- **Sistema / Hardware:** CachyOS Linux (`7.3.9-1-cachyos`, `x86_64`), 16 threads, 31 GiB RAM, **AMD Radeon RX 6750 XT (Navi 22)** com **Vulkan 1.4** (`vulkan-radeon` / RADV).
- **Toolchain instalado e em uso:** `gcc 16.2.1`, `clang 23.1.7`, `lld`, `cmake 4.5.1`, `ninja 1.13.2`, `ccache 4.14.1`, `vulkan-headers`, `vulkan-validation-layers`, `wayland-protocols`, `ghidra 12.2`, `sdl3 3.4.22`, `shaderc 2026.5`, `glslang`, `spirv-tools`, `openal 1.25.2`, `python` (`.venv` 3.12 via `uv`).
- **Status:** todas as dependências estão instaladas; `SpeedRecomp` e `pop_smoke` compilam via `tools/build.py` e rodam com `0` erros `VUID-`.
