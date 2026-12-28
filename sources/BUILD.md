# Build and test

This guide uses the native toolchain on Ubuntu or WSL.
Vivado 2024.1 and a RV32/Newlib toolchain are required for a full build and package.  
Adjust the paths below to match your installation:

```bash
export VIVADO_BIN="$HOME/Xilinx/Vivado/2024.1/bin/vivado"
export PATH="$HOME/opt/trx64-toolchain/bin:$PATH"
```

The toolchain must provide `riscv32-unknown-elf-g++`. Native packaging is the
default (`ZX81_PACK_DOCKER=0`); Docker is optional. The pinned SDK is fetched
on first use, which requires internet access.

## Check and build

From the `sources/` directory:

```bash
python3 tools/trx64cfg.py check
python3 tools/layer2_ports.py check zx81
python3 tests/check_zx81.py
./cores/zx81/build.sh --synth-only
```

Inspect `build/zx81/runs/run-*/utilization_synth.rpt` for LUT and BRAM fit.
If synthesis succeeded and the HDL and configuration have not changed, resume
and package:

```bash
./cores/zx81/build.sh --resume --pack
```

Alternatively, run a fresh full build and package:

```bash
./cores/zx81/build.sh --pack
```

Do not resume a checkpoint after changing HDL. The v0.1.4 patch 06 ZX80
keyboard overlay requires a fresh FPGA build with mailbox revision `0x85`;
do not use an earlier bitstream or checkpoint. No machine ROM is needed to
synthesize the hardware.

## Package an existing bitstream

For application-only changes, reuse the matching full bitstream from a
successful build. Vivado does not need to run again. From the repository root:

```bash
./sources/cores/zx81/pack.sh sources/build/zx81/runs/run-XXXXXXXX/zx81.bit
```

Replace `run-XXXXXXXX` with the actual build directory. The packer writes
`zx81.cor` beside the bitstream and copies it to `sources/release/zx81.cor`.
A full build with `--pack` also runs the packer.

To update the repository's root release folder:

```bash
mkdir -p release
cp sources/release/zx81.cor release/zx81.cor
```

The SDK application build is incremental. If source files were extracted from
an archive with old timestamps, remove the generated application directory
before running the pack command:

```bash
rm -rf sources/build/zx81/app
```

After FPGA RTL or interface changes, perform a fresh FPGA build and use its
matching bitstream. Do not mix incompatible application and FPGA revisions.

Packaging prepares a private, hash-checked SDK build copy and leaves the
original SDK untouched. Neither a build nor packaging requires GitHub
credentials or writes to a remote repository.
