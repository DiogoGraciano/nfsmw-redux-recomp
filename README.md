<img src="assets/icon.svg" width="64" height="64" alt="">

# NFSMW-Redux-Recomp

Recompilação estática nativa para Linux (`x86_64`, **SDL3 + Vulkan**) de *Need for Speed: Most Wanted (2005)* PC v1.3 (`speed.exe`) com suporte aos assets, limites expandidos, funcionalidades de plugins `.asi` (reimplementados em C/C++ nativo) e pipeline gráfico do modpack **Redux**.

Este repositório é baseado em [`veritr1x/nfsmw-recomp`](https://github.com/veritr1x/nfsmw-recomp) e [`veritr1x/recomp-kit`](https://github.com/veritr1x/recomp-kit) (submódulo `kit/`, licença MIT). Veja [NOTICE](NOTICE) e [LICENSE](LICENSE) para créditos e termos de licença.

## Documentação

- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) — avaliação das bases open-source, arquitetura em camadas e inventário de Fase 0 do modpack Redux local.
- [docs/ROADMAP.md](docs/ROADMAP.md) — plano incremental de Fases 0 a 4 e critérios de saída.
- [docs/analysis.md](docs/analysis.md) — notas originais de análise do executável do upstream.
- [CONTRIBUTING.md](CONTRIBUTING.md) · [docs/testing.md](docs/testing.md) · [docs/web.md](docs/web.md)

## Requisitos de arquivos do jogo

Nenhum executável, textura, áudio, vídeo, arquivo `.bin`/`.bun`/`.lzc` ou código C gerado é incluído neste repositório. É necessário fornecer sua própria instalação local do jogo (alvo principal configurado em `game.toml`: `speed.exe.bak` local da instalação Redux, SHA-256 `0c5675a08cd71fd6d31ca87e992a915054bd8b80d268bff0561d7ecc2067e342`).
