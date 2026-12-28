# Provenance

* MiSTer ZX81 (combined ZX80/ZX81): https://github.com/MiSTer-devel/ZX81_MiSTer
  commit 9b24af6d924f9032ddd4a7dee9cd52ba97d41bd2.
  The original machine HDL is adapted in rtl/zx81_machine.sv. The original
  T80 and YM2149 retain their copyright headers. VHDL instance bindings are
  made explicit; YM2149 lookup table is a constant for Vivado. T80s is retained
  as upstream source but not instantiated. T80.vhd uses an explicit 9-bit
  mask of value 7 for Vivado-compatible block I/O parity calculation.
* The TRX64 layer2 contract, host blocks, SDK scripts and example writer/registers
  come from the previously used CBM-II v0.1.9 source baseline,
  itself based on Jondalar/TRX64U-MC-CoreExample
  https://github.com/Jondalar/TRX64U-MC-CoreExample (351c032421b55586a56571007950be952472fefd).
  Each block's FROM records its exact MultiCore source commit
  (f598d1f3baf9a6aadff3e106cd68b59fd2707c36).
  The native full-device build and checkpoint scripts are adapted from CBM-II;
  no CBM-II machine, CRTC, 6509, SID or IEEE-drive RTL is included.
* SDK: sdk-0.6.3-3b30599c from https://github.com/Jondalar/trx64mc-builds;
  see sdk.pin for checksums. No derived CBM-II SDK patch is used.
* Native keyboard bridge, BRAM, byte-transfer mailbox, capture, core app and
  icon were added for this port. No ZX80 or ZX81 ROM bytes included.
* Automatic-load editor entry/decoded-key addresses were checked against
  the standard Sinclair ZX80 and ZX81 ROM listings. This port implements a
  new keyboard sequencer; no ROM instruction bytes from those listings
  are bundled. Reference:
  https://k1.spdns.de/Vintage/Sinclair/80/Sinclair%20ZX80/ROMs/zx80%20rom%20source.htm
  https://k1.spdns.de/Vintage/Sinclair/80/Sinclair%20ZX81/ROMs/zx81%20version%202%20%27improved%27%20rom%20disassembly%20%28Logan%2C%20O%27Hara%29.html
* The program image header parser is new code for this port.
  .p81 uses a ZX81 character filename, last character has bit 7 set;
  .80/.81 are aliases for .o/.p. The icon uses rendered Sinclair glyphs,
  as documented in cores/zx81/logo/README.md.

## SDK menu patch (v0.1.4 patch 02)

The two-hunk locked-setting dimming patch in cores/zx81/tools/sdk-0.6.3-lock-dim.patch
uses the same MenuCtl adjustment as the TRX64 CBM-II core. prepare_sdk.py
checks the original SDK revision and source/archive hashes and applies it to a
separate build copy. No SDK binary archive or public ABI is changed.
