#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Native Ubuntu/Vivado launcher. No host .dcp, SSH or publishing.
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd -P)
stop=route
pack=0
resume=0
resume_path=''
usage() {
    printf 'Usage: %s [--synth-only | --pack | --resume [DCP] [--pack]]\n' "$0" >&2
}
case ${1:-} in
  --synth-only) stop=synth; shift ;;
  --pack) pack=1; shift ;;
  --resume)
      resume=1; shift
      if (( $# )) && [[ $1 != --* ]]; then resume_path=$1; shift; fi
      if [[ ${1:-} == --pack ]]; then pack=1; shift; fi
      ;;
  '') ;;
  *) usage; exit 2 ;;
esac
if (( $# )); then usage; exit 2; fi
# Explicit paths are relative to the caller, not the staged host directory.
if [[ -n $resume_path ]]; then
    resume_path=$(realpath -e -- "$resume_path") || exit 1
fi
vivado=${VIVADO_BIN:-}
if [[ -z $vivado ]]; then vivado=$(command -v vivado || true); fi
if [[ -z $vivado ]]; then
    for p in /tools/Xilinx/Vivado/2024.1/bin/vivado /opt/Xilinx/Vivado/2024.1/bin/vivado /opt/AMD/Vivado/2024.1/bin/vivado; do
        if [[ -x $p ]]; then vivado=$p; break; fi
    done
fi
[[ -n $vivado ]] || { echo 'Set VIVADO_BIN to Vivado 2024.1/bin/vivado' >&2; exit 1; }
vivado=$(command -v -- "$vivado")
version=$("$vivado" -version 2>&1)
grep -Eiq 'vivado v2024[.]1([[:space:]]|$)' <<< "$version" || { printf 'Expected Vivado 2024.1. Found: %s\n' "$version" >&2; exit 1; }
mkdir -p "$root/build/zx81/runs"
exec 9>"$root/build/zx81/build.lock"
flock -n 9 || { echo 'A ZX80/ZX81 build is already running in this tree' >&2; exit 1; }
cd -- "$root"
# Only resume from checkpoints whose build phase is known. Search persistent
# run directories and the legacy Patch 03 location in stage/host.
if (( resume )); then
    if [[ -z $resume_path ]]; then
        resume_path=$(python3 - <<'PYSELECT'
from pathlib import Path
base = Path('build/zx81')
files = [p for name in ('zx81_post_synth_raw.dcp', 'opt.dcp')
         for p in (base / 'runs').glob('run-*/' + name)]
files.append(base / 'stage/host/zx81_post_synth_raw.dcp')
files = [p for p in files if p.is_file() and p.stat().st_size > 0]
if files:
    print(max(files, key=lambda p: (p.stat().st_mtime_ns, p.name == 'opt.dcp')).resolve())
PYSELECT
)
    fi
    if [[ -z $resume_path || ! -s $resume_path || ! -f $resume_path ]]; then
        echo 'No usable synthesis/optimization checkpoint found. Run --synth-only or a full build first.' >&2
        exit 1
    fi
    case ${resume_path##*/} in
        zx81_post_synth_raw.dcp) resume_phase=synth ;;
        opt.dcp) resume_phase=opt ;;
        *) echo 'Resume requires zx81_post_synth_raw.dcp or opt.dcp (known build phase).' >&2; exit 2 ;;
    esac
    printf 'Resume from: %s (%s)\n' "$resume_path" "$resume_phase"
    echo 'Resume assumes unchanged HDL, ROMs, IP, constraints and target.'
fi
# Preserve a copy outside the regenerated stage before staging sources.
out=$(mktemp -d "$root/build/zx81/runs/run-XXXXXXXX")
export ZX81_RESUME_DCP='' ZX81_RESUME_PHASE=''
if (( resume )); then
    cp --reflink=auto -- "$resume_path" "$out/${resume_path##*/}"
    export ZX81_RESUME_DCP="$out/${resume_path##*/}" ZX81_RESUME_PHASE="$resume_phase"
fi
tools/build_core.sh zx81 --stage-only
if (( resume )) && [[ ! -s $ZX81_RESUME_DCP ]]; then
    echo 'Resume checkpoint disappeared during staging; aborting.' >&2; exit 1
fi
export TRX_CORE=zx81 TRX_BUILD="$out" TRX_STOP="$stop"
export TRX_CACHE="${TRX_CACHE:-$root/.cache}"
export TRX_IP_CACHE="${TRX_IP_CACHE:-$TRX_CACHE}"
export TRX_RTL=$(python3 -c 'import tomllib; print(" ".join(tomllib.load(open("cores/zx81/core.toml","rb"))["rtl"]))')
export TRX_FEATURES=jtag TRX_DEFS=''
cat > "$out/run.tcl" <<'TCL'
if {[catch {
    source ../cores/zx81/build.tcl
    if {$::env(TRX_STOP) eq "route"} {
        set bit [file join $::env(TRX_BUILD) zx81.bit]
        if {![file exists $bit] || [file size $bit] == 0} { error "No full bitstream produced" }
    }
} message options]} {
    puts stderr "ZX80/ZX81 BUILD FAILED: $message"
    if {[dict exists $options -errorinfo]} { puts stderr [dict get $options -errorinfo] }
    exit 1
}
exit 0
TCL
(
    cd -- "$root/build/zx81/stage/host"
    "$vivado" -mode batch -nojournal -log "$out/vivado.log" -source "$out/run.tcl"
)
printf '\nBuild outputs: %s\n' "$out"
if [[ $stop == route ]]; then
    [[ -s $out/zx81.bit ]] || { echo 'Missing full bitstream' >&2; exit 1; }
    printf 'Full core: %s/zx81.bit\n' "$out"
    if (( pack )); then
        "$root/cores/zx81/pack.sh" "$out/zx81.bit"
    fi
fi
