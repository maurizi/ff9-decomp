# Versions

One source tree builds every version: `make VERSION=us` (the default) or `make VERSION=es`. The C is shared; where a
version's code differs, the source says so with `#if VERSION_ES` (the Makefile defines `VERSION_<VER>=1`).

| VERSION | release | exe | status |
|---|---|---|---|
| `us` | NTSC-U 1.0 (SLUS-01251/01295/01296/01297) and 1.1 (Greatest Hits) | `SLUS_012.51` | all 20 binaries match |
| `es` | PAL Spanish (SLES-02969/12969/22969/32969) | `SLES_029.69` | in progress (overlays: `make verify VERSION=es`) |

US 1.1's executable and code overlays are 1.0's byte for byte; its FF9.IMG differs in one picture (dir 1,
file 0x2718), so it needs nothing here. The PAL Italian release (SLES-02968) is a separate link of the same code as
the Spanish one, with a few functions of its own; the English, French and German PAL releases are expected to be
the same, each needing its own exe to map. The Japanese release is compared in `docs/jp-build.md`.

## Disc files

Like `disks/us/`, nothing under `disks/<VER>/` is committed:

| path | what |
|---|---|
| `disks/es/SLES_029.69` | boot exe (identical on the four discs) |
| `disks/es/disc1/FF9.IMG` | disc 1's FF9.IMG |
| `disks/es/ovl/XX.bin` | `tools/ff9img.py disks/es/disc1/FF9.IMG extract-dir 0 disks/es/ovl` |

## Making a version's configs

The configs of a version other than `us` are generated, never edited by hand:

1. `python3 tools/vermap.py VER` (host, needs a built US tree for `build/us/*.elf`) maps every symbol of the US
   build to its address in VER: functions by their words with relocatable fields masked, then the addresses the
   aligned instructions use (jal targets, lui-based addresses), then data by its neighbours. Output:
   `build/vermap.VER.txt`, one line per symbol with how it was placed.
2. `python3 tools/gen_version.py VER` writes the version's yamls, symbol files, `xrefs`, `overlays`, `checksums`
   and `aliases` (linker-only names: the US asm's names for places inside other symbols, and VER addresses its data
   points into the middle of a blob). Every US symbol keeps its US name at its VER address, so the shared C links
   against either version, and splat's own names for VER addresses get a `_VER` suffix so they never collide with
   US address names (`D_80012118` vs `D_80012118_es`). What the mapping can't find goes in the script's `FIXUPS`
   (a table that moved as a whole), `FIXED` (one symbol's address), `DROPS` (a US symbol VER doesn't have) and
   `ALIASES`, so a rerun keeps it.
3. `tools/docker.sh make split VERSION=VER`, then `tools/docker.sh make build VERSION=VER` / `verify`.

The C names US asm paths (`INCLUDE_ASM("asm/us/...")`); for another version the Makefile rewrites them to
`asm/VER/` in the preprocessed file. The 380 effect modules are the same in every version and are built with `us`.

## Spanish (es) differences found so far

- `FILE_BOOT_SCREEN` / `BOOT_SCREEN_TIM`: the boot screen is the next file of dir 1 (0x2719, image 20401).
- One "TRANCE" string (`g_btluiHighlightLabel`) serves both battle UI uses; NTSC-U has a second copy in rodata.
- The rewards' learn window takes its title from the main label table (`g_winLabelStrings.labelLearned`).
- Layout: the equipment window's title one layer nearer, the button-map "New" label at the title x.
- The label table `g_winLabelStrings` holds the same 54 entries, translated, at another address.
