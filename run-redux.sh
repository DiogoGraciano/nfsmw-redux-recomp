#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BIN="$SCRIPT_DIR/build/package/SpeedRecomp/SpeedRecomp"
NFSMW_DIR="${NFSMW_DIR:-/mnt/Dados-SSD/Games/NFSMW-Redux}"
EXE_PATH="${NFSMW_EXE:-$NFSMW_DIR/speed.exe.bak}"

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

exec "$BIN" --exe "$EXE_PATH" "$@"
