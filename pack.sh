#!/usr/bin/env bash
set -e

source ./env.sh

BIT=$(ls -t sources/build/zx81/runs/run-*/zx81.bit | head -n 1)
[[ -s "$BIT" ]] || { echo "No bitstream found"; exit 1; }

./sources/cores/zx81/pack.sh "$BIT"