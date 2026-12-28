# ZX80/ZX81 for TRX64U MultiCore

**Development candidate**. v0.1.2 built successfully and ZX81 Inject and run,
CHROMA81 native colour and PSG audio were tested by the user on hardware.
v0.1.4 patch 06 changes both RTL and the application (mailbox revision 0x85).
A fresh FPGA synthesis and package are required. Board validation is pending.
One core, two selectable Sinclair models. Based on the combined MiSTer ZX80/ZX81
machine at commit `9b24af6d924f9032ddd4a7dee9cd52ba97d41bd2`.

Target: C64 Ultimate, Artix-7 XC7A50T-FGG484-1, TRX64U MultiCore layer2 contract v2.

## Run

Place the .cor and legal ROM images on your TRX64 storage media:

```
cores/
  zx81.cor
  zx81/
    roms/
      zx80.rom       (4096 or 8192 bytes)
      zx81.rom       (8192 bytes)
```

Only the selected model's ROM is required.  
ROMs must be raw uncompressed images.  **no ROM is included in this project**.  
ZX80 and ZX81 remember their ROM selections independently; Default means zx80.rom or zx81.rom respectively.  

Choose "Reset (Hard)" to apply a ROM choice.  

For ZX80, an 8 KB ZX81-compatible upgrade ROM uses ZX81 BASIC, keyboard and tape conventions while retaining ZX80 display/NMI hardware (no SLOW-mode hardware is added).  
For ZX81, any of the three original Sinclair 8 KiB ROM revisions can be used via the ROM selector (Default is `zx81.rom`).

**Note:** Some scene demos will display artifacts if not used with a particular ROM revision.

[Licensing](LICENSING.md) · [Provenance](PROVENANCE.md) · [Changelog](CHANGELOG.md)
