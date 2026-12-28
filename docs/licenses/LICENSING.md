# Licensing

The TRX64 framework and new adaptation files are GPL-3.0-or-later except
where their original notices say otherwise. [LICENSE](LICENSE) is GPLv3.
The original ZX80/ZX81 machine is GPL-2.0-or-later, which permits distribution
under GPLv3; the modified module retains its original header.

| Files | Terms |
|---|---|
| cores/zx81/rtl/zx81_machine.sv | MiSTer port by Sorgelig; MiST replica by Szombathelyi Gyorgy, GPL-2.0-or-later |
| cores/zx81/rtl/upstream/T80/*.vhd | Original permissive BSD-style notices (retain source and synthesized-form notices) |
| cores/zx81/rtl/upstream/ym2149.sv | MikeJ and Sorgelig, BSD-style terms |
| new guest adapter, loader, BRAM, keyboard, application | GPL-3.0-or-later |
| blocks/gideon | GPL-3.0, original Gideon notices |
| blocks/host/hdmi_enc, blocks/icepi | MIT / Apache-2.0 where stated |
| host/template/build framework | GPL-3.0, original notices retained |

The original MiSTer keyboard module restricts use to non-commercial purposes.
It has **not** been included or modified: a new C64-to-Sinclair matrix mapping
is used in its place. No ZX80/ZX81 ROM dumps, upstream ROM MIF, game files,
MiSTer binary or proprietary core bitstream are included. User supplies ROMs.

This is a development source snapshot, not a legal certification of binary
distribution. When distributing synthesized forms, retain the full T80 and
YM2149 copyright, conditions and disclaimer notices, and comply with the GPL
for corresponding source and any other dependencies. Host source provenance is
unchanged; see each block's FROM file and embedded notices. Technical and
license review should precede public registry release.
