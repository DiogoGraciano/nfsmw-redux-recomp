#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BIN="$SCRIPT_DIR/build/package/SpeedRecomp/SpeedRecomp"
NFSMW_DIR="${NFSMW_DIR:-/mnt/Dados-SSD/Games/NFSMW-Redux}"
EXE_PATH="${NFSMW_EXE:-$NFSMW_DIR/speed.exe.bak}"
NFSMW_WINDOW_MODE="${NFSMW_WINDOW_MODE:-fullscreen}"

if [[ ! -x "$BIN" ]]; then
    echo "Erro: executável não encontrado em $BIN" >&2
    echo "Compile primeiro com: .venv/bin/python tools/build.py --jobs $(nproc)" >&2
    exit 1
fi

if [[ ! -f "$EXE_PATH" ]]; then
    echo "Erro: speed.exe.bak não encontrado em $EXE_PATH" >&2
    echo "Defina NFSMW_DIR=/caminho/para/NFSMW-Redux (ou NFSMW_EXE=...)" >&2
    exit 1
fi

WIN_ARGS=()
HAS_WIN_FLAG=0
for arg in "$@"; do
    case "$arg" in
        --fullscreen|--borderless|--windowed)
            HAS_WIN_FLAG=1
            break
            ;;
    esac
done
if [[ "$HAS_WIN_FLAG" -eq 0 ]]; then
    case "$NFSMW_WINDOW_MODE" in
        fullscreen|borderless|windowed)
            WIN_ARGS=("--$NFSMW_WINDOW_MODE")
            ;;
    esac
fi

# SDL3 falls back from Wayland to XWayland on compositors without fifo-v1
# (like niri), where xwayland-satellite can drop startup fullscreen requests.
# The Vulkan presenter uses mailbox, so native Wayland works directly.
if [[ -z "${SDL_VIDEO_DRIVER:-}" && -z "${SDL_VIDEODRIVER:-}" ]] && \
   [[ -n "${WAYLAND_DISPLAY:-}" || "${XDG_SESSION_TYPE:-}" == "wayland" ]]; then
    export SDL_VIDEO_DRIVER=wayland
fi

exec "$BIN" --exe "$EXE_PATH" "${WIN_ARGS[@]}" "$@"
