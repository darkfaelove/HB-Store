#!/usr/bin/env bash
set -euo pipefail
: "${VITASDK:?Set VITASDK to an installed hard-float VitaSDK}"
export PATH="$VITASDK/bin:$PATH"
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
command -v arm-vita-eabi-g++ >/dev/null
command -v vita-elf-create >/dev/null
cmake -S "$root" -B "$root/build-vitasdk" -DCMAKE_BUILD_TYPE=Release "$@"
cmake --build "$root/build-vitasdk" --parallel "${JOBS:-2}"
python3 "$root/tools/verify-vita-elf.py" "$root/build-vitasdk/native"
python3 "$root/tools/verify-vpk.py" "$root/build-vitasdk/native/HBStore-0.2.0-alpha.vpk"
sha256sum "$root/build-vitasdk/native/HBStore-0.2.0-alpha.vpk"
