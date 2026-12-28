#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Package an existing full bitstream; application-only changes need no Vivado.
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd -P)
[[ $# == 1 && -s $1 ]] || { echo 'Usage: cores/zx81/pack.sh /path/to/zx81.bit' >&2; exit 2; }
bit=$(realpath -e -- "$1")
out=$(dirname -- "$bit")
cd -- "$root"
# Native RV32/Newlib is the default; opt in to Docker only when requested.
if [[ ${ZX81_PACK_DOCKER:-0} == 0 ]]; then
    command -v riscv32-unknown-elf-g++ >/dev/null || { echo 'Native packaging requires the original RV32/Newlib toolchain' >&2; exit 1; }
    printf '#include <stdio.h>\n#include <reent.h>\n' | riscv32-unknown-elf-g++ -E -x c++ - >/dev/null
    tools/pack_core.sh zx81 --app-only
else
    source ci/images.env
    command -v docker >/dev/null 2>&1 || { echo 'Packaging requires Docker' >&2; exit 1; }
    docker run --rm -u "$(id -u):$(id -g)" -v "$root:$root" -w "$root" "$BUILD_IMAGE" \
        bash tools/pack_core.sh zx81 --app-only
fi
version=$(python3 -c 'import tomllib; print(tomllib.load(open("cores/zx81/core.toml", "rb"))["version"])')
sdk=$(python3 tools/sdk_pin.py --path)
python3 "$sdk/tools/cor_pack.py" pack-large -o "$out/zx81.cor" --id zx81 --name "ZX80/ZX81" --version "$version" \
    --bit "$bit" --app build/zx81/app/app.bin --heap 0 \
    --sizes cores/zx81/app/sdk.toml --desc cores/zx81/app/desc.toml --toml-a cores/zx81/app/gateware.toml \
    --icon cores/zx81/logo/icon.rgb565 --short ZX81
python3 "$sdk/tools/cor_pack.py" check "$out/zx81.cor"
mkdir -p "$root/release"
cp -- "$out/zx81.cor" "$root/release/zx81.cor"
printf 'Core package: %s/zx81.cor\n' "$out"
