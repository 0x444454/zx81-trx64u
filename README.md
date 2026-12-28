# ZX80/ZX81 for TRX64U MultiCore

An implementation of the Sinclair ZX80 and ZX81 architecture for the **C64 Ultimate** FPGA,
Derived from the [MiSTer ZX81 core](https://github.com/MiSTer-devel/ZX81_MiSTer), and adapted to [TRX64U-MultiCore](https://github.com/Jondalar/TRX64U-MultiCore).

![screenshot](media/3DMM.png)


## Repository layout

| Location | Contents |
| --- | --- |
| [sources/](sources/) | Complete core/build project: FPGA RTL, application, tests, build scripts and SDK pin. |
| [release/](release/) | Location for the tested `zx81.cor` core package and accompanying release notices. |
| [docs/](docs/) | Build instructions, features, revision notes, credits, provenance and licensing information. |

## Features

- Machines: ZX80 and ZX81.
- RAM: Up to 48 KB (Main) + 8 KB (Low).
- ROM: Selectable per machine.
- Video: Selectable 50 or 60 Hz.
- Support joysticks and controllers.
- Direct loading and execution of most formats.
- PSD audio with configurable stereo mix.
- CHROMA80 and CHROMA81 color extensions (with autoload of .col file).
- CHR$128/UDG
- Quicksilva Character Board (with autoload of .chr file).
- ZX keyboard remapped to C64.
- Output scaling mods: Integer (pixel-perfect); Fit (maximized with original aspect ratio); Fill (full-screen stretch).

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

## Keyboard mapping

ZX80/ZX81 has less keys than the C64, and some symbols are actually missing (e.g. the exclamation mark) !  
Make sure you check the [keyboard translation map](docs/KeyMap.md).  

## Build from sources

See [sources](sources/README.md). 


## Credits, licensing and source availability

The ZX80/ZX81 machine implementation is derived from the
[MiSTer ZX81 core](https://github.com/MiSTer-devel/ZX81_MiSTer), based on
the MiST ZX81 replica by **Szombathelyi Gyorgy**. This port also uses the T80
Z80-compatible CPU core, the YM2149 sound core and TRX64 framework components.
See [PROVENANCE.md](docs/licenses/PROVENANCE.md) for source origins, upstream
commits and port changes.

**The source tree has mixed licenses.** The framework's
[GPLv3 license](sources/LICENSE) does not relicense imported files. The
applicable notices and license texts are described in
[LICENSING.md](docs/licenses/LICENSING.md).

This is an independent community port, without an endorsement claim by the
upstream authors. Applicable warranty disclaimers remain in the license texts.
