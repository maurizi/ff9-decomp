# Versions

One source tree builds every version: `make VERSION=us` (the default), `es`, `it`, `de`, `fr`, `en` or `jp`. The C is shared; where a
version's code differs, the source says so with `#if VERSION_ES` (the Makefile defines `VERSION_<VER>=1`).

| VERSION | release | exe | status |
|---|---|---|---|
| `us` | NTSC-U 1.0 (SLUS-01251/01295/01296/01297) and 1.1 (Greatest Hits) | `SLUS_012.51` | all 20 binaries match |
| `es` | PAL Spanish (SLES-02969/12969/22969/32969) | `SLES_029.69` | all 20 binaries match |
| `it` | PAL Italian (SLES-02968/12968/22968/32968) | `SLES_029.68` | all 20 binaries match |
| `de` | PAL German (SLES-02967/12967/22967/32967) | `SLES_029.67` | all 20 binaries match |
| `fr` | PAL French (SLES-02966/12966/22966/32966) | `SLES_029.66` | all 20 binaries match |
| `en` | PAL English (SLES-02965/12965/22965/32965) | `SLES_029.65` | all 20 binaries match |
| `jp` | Japanese (SLPS-02000/02001/02002/02003) | `SLPS_020.00` | all 20 binaries match, every function from C (`docs/jp-build.md`) |

US 1.1's executable and code overlays are 1.0's byte for byte; its FF9.IMG differs in one picture (dir 1,
file 0x2718), so it needs nothing here. The PAL Italian release (SLES-02968) is a separate link of the same code as
the Spanish one, with a few functions of its own; German, French and English are too. The Japanese release is compared
in `docs/jp-build.md`.

## English (en) differences

Mapped from Spanish like French (disc 4's exe and FF9.IMG suffice: the exe and the code overlays are the same on the
four discs; `disks/en/SLES_029.65` is disc 4's `SLES_329.65`). English keeps much of NTSC-U where the other PAL builds
translate: the disc change window's title, the NTSC battle banner width, the battle pause's "Disc Cover Open", the
status command-name pool's size, and NTSC Tetra Master (literal Stock / Type / WIN LOSE DRAW, the NTSC badges, results
and record panel, the NTSC over-100 window): `VERSION_PAL && !VERSION_EN` there. Its result banners are NTSC's places
drawn with the other PAL builds' two-sprite macro (`TM_RESULT_SPRT`). Its own: "/DISC" and the disc number
offset in the save list, the slot name box (at its own place) with the Spanish slot cursor. As French, ovl_39's header
word starts ovl_39.c's rodata.

## French (fr) differences

Mapped from Spanish (`vermap.py fr --base es`, `gen_version.py fr --base es`). French shares German's Status screen
layout, battle side-command window (4 / 6 px steps, 0x46 wide) and save-screen access text; Spanish's taller Tetra
Master discard window, slot cursor and button-map label place; Italian's wider select mark, COMBO label width, word
order ("Carte" before the card's or ability's name) and ATE prompt (nothing after SELECT). Its own: "/DISQUE" in the
save list, the disc-cover message in ovl_0b's header object (as Italian's), nothing after the Detect item's name, the
"LEVEL UP" picture 0x50 x 0x10, the Tetra Master stock labels and titles, result banners and record frame, and a quit
window set over the NTSC place. ovl_39's header word starts ovl_39.c's rodata (gen_version.py YAML_EDITS): split off
on its own, a jump table's `.align 3` padded where the original link did not.

## Disc files

Like `disks/us/`, nothing under `disks/<VER>/` is committed:

| path | what |
|---|---|
| `disks/es/SLES_029.69` | boot exe (identical on the four discs) |
| `disks/es/disc1/FF9.IMG` | disc 1's FF9.IMG |
| `disks/es/ovl/XX.bin` | `tools/ff9img.py disks/es/disc1/FF9.IMG extract-dir 0 disks/es/ovl` |

## Making a version's configs

The configs of a version other than `us` are generated, never edited by hand:

For another PAL language, map from the Spanish build: `tools/vermap.py it --base es` and `tools/gen_version.py it
--base es` (its configs are the template, so what Spanish needed carries over).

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

## Conventions for versions

- `#if PAL_TV` for the PAL TV and timing (50 Hz clocks, fades and ATB steps, movie pacing, the 288-line picture,
  SetVideoMode); it defaults to VERSION_PAL, and a port running PAL content at 60 Hz defines `PAL_TV 0`.
- `#if VERSION_PAL` for what every PAL build shares (LibCrypt, 50 Hz timing, the 288-line picture, the PAL label
  font, layout for longer words); `#if VERSION_ES` / `_IT` / `_DE` for one language (its strings, a position).
- While a function's C has the version's effect but not its instruction order, it can stay asm for that version:
  `#if VERSION_ES && !defined(NON_MATCHING)` + `INCLUDE_ASM(...)` / `#else` + the C / `#endif` (ports define
  `NON_MATCHING`). None is left: every version's functions match in C. `tools/progress.py` counts only what the us
  build sees.
  What made such functions match so far: an extra store of the same constant (it raises that constant's register
  priority: tm_drawCombo's PAL shadow width), setSprt + setSemiTrans for a code byte (one register for 0x66 shared with
  an x of 0x66: tm_drawResult), a constant held in a local set inside the loop (JP menuEquip_drawEquipment), a
  sum taken into a local before the base is subtracted (JP text_buildBlock), a statement moved before the version's
  own ones (PAL mbg_play), a global's address taken into a pointer before a call (JP fld_endFrame), a
  `do { } while (0)` around a stretch that uses one variable much more than a competing long-lived value (a use counts
  once more per loop it is in, so global-alloc ranks the variable higher: JP opening_movieThenTitle's timer over
  g_movieFlags' high half), a field's store repeated (Spanish tm_taskPlayerSelect's label height: cse gives both
  stores one register, which then holds the 8 from before the second width, and the first store keeps the dead first
  width; reload's cse drops the repeat), a constant's second store given an earlier first one (Italian and French
  tm_drawCards' mark height, setWH twice: sched's first pass puts a register set once with a constant just above its
  first use, so the earlier store places the 16's load where the original has it; reload's cse drops the second).
  `tools/permute.py --version VER` runs the permuter against that version's asm.
- `tools/maspsx_ff9.py` replaces maspsx in the Makefile: one ASPSX hazard rule maspsx lacks (Spanish
  btl_setUnitFade).
