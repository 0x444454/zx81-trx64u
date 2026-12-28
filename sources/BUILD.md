# Build and test

**v0.1.4 patch 06 (includes patches 01–05):** extract over the existing
checkout and run the outer `./build.sh` wrapper. Fresh FPGA synthesis is
required (mailbox revision 0x85) for the ZX80 keyboard overlay. Do not
use a pre-patch-06 bitstream or checkpoint. Packaging still prepares a private
hash-checked SDK build copy; the original SDK is untouched.

From the project root (Ubuntu or WSL):

```bash
python3 tools/trx64cfg.py check
python3 tools/layer2_ports.py check zx81
python3 tests/check_zx81.py
./cores/zx81/build.sh --synth-only
```

The last command requires native Vivado 2024.1. Set VIVADO_BIN if needed.
First inspect build/zx81/runs/run-*/utilization_synth.rpt for LUT/BRAM fit.
If synthesis succeeded and HDL/configuration has not changed:

```bash
./cores/zx81/build.sh --resume --pack
```

Or launch a clean full build:

```bash
./cores/zx81/build.sh --pack
```

The pack script uses the pinned SDK 0.6.3 from Jondalar/TRX64U MultiCore.
For the existing native toolchain, use `ZX81_PACK_DOCKER=0`; the outer
project's build.sh wrapper already sets it and the toolchain PATH.
Internet access is required on first SDK fetch. The optional Docker workflow
remains available but is not required on the native setup.

For v0.1.4, unzip the archive from the outer zx81-trx64u directory and run
`./build.sh`. Fresh synthesis is mandatory: the FPGA mailbox has changed
to revision 0x85 in patch 06. Do not use the earlier bitstream or a checkpoint.

No GitHub credentials or remote writes are needed. Do not resume a checkpoint
after changing HDL. No machine ROM is needed to synthesize the hardware.