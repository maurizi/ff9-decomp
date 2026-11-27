# The Japanese build as a second evidence source

The Japanese release (*Final Fantasy IX (Japan, Asia)*, 4 discs, boot exe `SLPS_020.00` .. `SLPS_020.03`) was
compiled from the same sources a few months before the US build. Comparing the two shows code the US build compiled
out and data it stopped using. Names taken from it are tagged `[jp]` (docs/naming.md).

## Files

Nothing from the JP discs is committed. Layout in the main checkout's gitignored `disks/jp/`:

| path | what |
|---|---|
| `raw/Final Fantasy IX (Japan, Asia) (Disc N).bin/.cue` | raw 2352-byte images (unzipped from the user's dumps) |
| `SLPS_020.00` .. `SLPS_020.03` | boot exe (`SYSTEM.CNF`: `BOOT=cdrom:\SLPS_020.00;1` on disc 1); the four are byte-identical (sha1 `8ba95c45…a906`) |
| `discN/FF9.IMG` | `tools/extract_disc.py IMAGE disks/jp/discN FF9.IMG` |
| `ovl/XX.bin` | `tools/ff9img.py disks/jp/disc1/FF9.IMG extract-dir 0 disks/jp/ovl`; dir 0 is identical on all four discs |
| `fxmod/` | `tools/effect_modules.py --disks disks/jp extract disks/jp/fxmod` |

The JP exe has the same size as the US one (0x1DE000 bytes of text+data, vram 0x80010000) but a different entry
point (0x80012C40) and link order (below). FF9.IMG has the same 15 directories; dir 0 holds the same 19 code
overlays; the menu overlays (32-3e, 65) and the movie player (64) load where US's do, but the game-mode overlays (0a,
0b, 0c, 0d, 14, 15) load at 0x800A9800, 0x2800 higher (the JP main's `g_modeOverlayAddrs`). JP overlays 0b, 14, 32,
33, 37, 3c and 64 are smaller than their US versions, the rest have the same sector-rounded size.

**All 380 battle effect modules are byte-identical** to the US ones, so nothing below concerns them.

## The JP build (`make VERSION=jp`)

All 20 binaries build byte for byte. The configs come from `tools/vermap.py jp` and `tools/gen_version.py jp` like
the PAL ones, with three JP modes in gen_version.py:

- `OVL_VRAM`: the mode overlays' load address (0x800A9800; vermap.py has the same table).
- `CODE_SEARCH`: every US function is also looked for by its code (jump targets and 16-bit immediates masked; a
  changed function by its first 32 bytes); a unique match overrides vermap's placements by references or by a fuzzy
  match, which the JP link order misleads (db_lookup was placed inside gamedata).
- `OBJECT_LAYOUT`: the JP objects are not the US ones in another order only, some are composed otherwise (US db.c's
  db_* functions come after gamedata in JP, its game_*State before it; JP has no opening_boot). So a US object stays C
  for JP only where its whole code (masked) and rodata (pointer words masked, jump tables pointing to the same places
  in its code) are found in the JP binary; the stretches between those objects are `asm` (code) and `rodata` (data)
  subsegments of their own (`# jp: changed objects` in the yamls). A changed object's C is not built for JP.

`build/jp/asm_functions.txt` (written by the session that made the build) lists the functions of those changed
objects: about 2700, of which about 2100 have NTSC-U's code (they sit in an object that changed elsewhere) and about
600 changed or could not be located (two-byte text, the kanji font, JP strings in place of the label table). Making
JP C of them (per function: `#if VERSION_JP`, or the US C where it matches) is the next step; a changed object can
come back as C once its functions all match.

Shared-C differences found while building, all `#if VERSION_JP`: confirm is Circle and cancel Cross
(`BTN_CONFIRM` / `PAD_CONFIRM` in ff9.h, used where minigames, the title and the attract images name the button),
`game_initGfx`'s second packet buffer 0x3000 in (US 0x4000), the battle banner text at y 4 (as PAL),
`tm_copyDataFile`'s copy 0x2800 lower (as the overlays are higher).

## Phase B: JP objects back to C

The goal: every JP binary built from C (ports compile `src/` with `NON_MATCHING`, so a JP object kept as asm is code
a port does not have). Done: every binary's objects are C for JP and match, every function included (the last,
`opening_movieThenTitle` in ovl_14, with a `do { } while (0)` matching aid, `docs/versions.md`).

### The mechanism

- `config/jp_objects.<bin>.txt`, one file per binary (so agents on different binaries never edit the same file), read
  by `tools/gen_version.py` (`forced_objects`, `forced_syms`):
  - `text OFFSET OBJECT` / `rodata OFFSET OBJECT`: build OBJECT from C for JP with its code / rodata at that yaml
    offset (file offset; main: of the exe), although the code search did not find it unchanged. Each forced item runs
    to the next item of its section, so JP's sizes need not be given. An object whose JP code is in another place
    than the code search found, or composed of other functions (JP's opening_boot is only the two world camera
    setters), is forced the same way: its C then has `#if VERSION_JP` around what JP lacks.
  - `sym NAME ADDRESS` (or `none`): a US symbol's JP address, as FIXED / DROPS do (`none`: JP has no such symbol).
    `sym main:NAME ADDRESS` in an overlay's file gives a main symbol that only that overlay's code uses (so the
    agent on the overlay need not edit main's file).
  - `new NAME ADDRESS ATTRS`: a symbol JP has and US does not (a JP-only string or table), written to the JP symbol
    file with splat's attributes as given (`force_not_migration:True [string]`, ...); text after a comma is a note.
    The data symbols that only the changed (formerly asm) code referenced usually need these: vermap could not place
    them, or placed them on a neighbour (JP's opening data is in another order: the movie object's data comes after
    the attract one's).
- The C: the shared file with `#if VERSION_JP` where JP differs (`#if !VERSION_JP` around what JP lacks; JP-only
  functions in `#if VERSION_JP`). While a function has JP's effect but not its registers or instruction order, it can
  stay asm for JP only (none is left; docs/versions.md lists what made the last ones match): `#if VERSION_JP && !defined(NON_MATCHING)` + `INCLUDE_ASM(...)` / `#else` + the C / `#endif`
  (splat writes its `asm/jp/<bin>/nonmatchings/<object>/<func>.s` because the C names it). Check its effect with
  `tools/vercmp/opdiff.py` first: no difference left but register names.

### Per-object loop

```
# (once per agent) a worktree of its own, with the gitignored disc files and split from the main checkout
git -C ~/src/ff9-decomp worktree add ~/src/ff9-decomp-jp-<name> -b jp-<name>
cd ~/src/ff9-decomp-jp-<name>
cp -al ~/src/ff9-decomp/disks disks && cp -al ~/src/ff9-decomp/asm asm && cp -a ~/src/ff9-decomp/assets assets
# (assets/ a copy, never hard links: splat rewrites its files in place, which would change the main checkout's)
tools/docker.sh make -j16 build VERSION=us          # build/us/*.map: gen_version reads the US link
python3 tools/vermap.py jp                          # build/vermap.jp.txt

# 1. place the object: its JP code / rodata starts (asm/jp/<bin>/*.s: the glabels of the asm stretch; the rodata
#    stretch's dlabels / jump tables), into config/jp_objects.<bin>.txt
python3 tools/gen_version.py jp                     # the configs (config/*.jp.*)
rm -rf asm/jp/<bin> && tools/docker.sh sh -c "python3 -m splat split config/<bin>.jp.yaml >/dev/null; python3 tools/gen_version.py jp --provide"
rm -rf build/jp/src/<bin> && tools/docker.sh make -j16 build VERSION=jp
# 2. compare and fix until 0 words differ
python3 tools/vercmp/bdiff.py jp <bin>              # size, differing words, the first differing symbols
python3 tools/vercmp/drift.py jp <bin>              # the first function whose built address differs (size change)
tools/docker.sh python3 tools/vercmp/opdiff.py jp <bin> <func> [DISC_END]   # shape: inserted / removed code
tools/docker.sh python3 tools/vercmp/fdiff.py jp <bin> <func>               # word by word
tools/docker.sh python3 tools/vercmp/rdis.py disks/jp/ovl/<xx>.bin <vram> <start> <end>   # the disc's code
python3 tools/vercmp/refpair.py <us bin> <us vram> <lo> <hi> <jp bin> <jp vram> <lo> <hi>    # data addresses, paired
# 3. once it matches: the symbol files must agree with the map (the port takes its addresses from them)
python3 tools/vercmp/symcheck.py jp <bin> >> config/jp_objects.<bin>.txt   # then rerun 1.
# 4. every version still matches
for v in jp us es it de fr en; do tools/docker.sh make -j16 build VERSION=$v && tools/docker.sh make verify VERSION=$v; done
```

Merging back: commit in the worktree (its `config/jp_objects.<bin>.txt`, the regenerated `config/*.jp.*`, the C and
headers it changed), then in the main checkout `git merge jp-<name>`; generated configs that conflict are
regenerated there (`python3 tools/gen_version.py jp`, then split, build and verify every version). Headers shared
by several binaries (ff9.h, res_ids.h) are where conflicts are likely: keep such edits small and separate.

### Facts found (for the other objects)

- JP's mode overlays sit 0x2800 higher (g_loadAreaEnd 0x800A9800), so an offset from `g_loadAreaEnd` to a fixed
  address is 0x2800 smaller: `LOAD_AREA_JP_DELTA` (res_ids.h; `LOAD_MOVIE_OVL` and opening_findSceneSectors' directory
  lists use it). Expect it wherever the C adds a large constant to g_loadAreaEnd.
- JP has no boot screen (opening_main starts with the movie; `OPENING_BOOT` and its data are absent).
- The opening movie: skippable with Start or Circle (`PAD_CONFIRM`) until its very end, and the black frame after a
  frame not decoded is not tied to skipping. The ending movie paces itself: 4 VBlanks a frame, 3 every 50th
  (ending_movieSwap).
- main: JP links US db.c's `game_*State` and tu_80021640.c's `cdRead_*` apart, so they are TUs of their own in every
  version (gamestate.c, cdread.c). The GameState block is at 0x8008F800 (`RAM_GAME_STATE`), the common db is file
  0x2710, the packet buffers 0x3000 bytes each. Two-byte text: `text_buildBlock` and `msg_init` use
  `GameData.kanjiFont` (codes from its `codeBase` high byte index its glyphs from `codeBase`); message lines are 16
  high (`MSG_LINE_H`); there are no capitalised names. Buttons: `BTN_CONFIRM` / `BTN_CANCEL` (ff9.h) in msg_input,
  the player's talk and run buttons; the controller icons in text are drawn from their slots unswapped.
- `text|rodata OFFSET -` in config/jp_objects.<bin>.txt ends a forced object where its neighbour is not C yet.
- `vermap.py` places data by its neighbours: in an object JP reordered, check data addresses with refpair.py.
- `drift.py` and `fdiff.py` read the JP symbol files: an address there may be off (two identical small functions,
  e.g. empty scene hooks); `symcheck.py` after a match fixes them.

### Pitfalls

- Splat writes a function's `nonmatchings` file only when the C names it in an `INCLUDE_ASM`; after adding one,
  resplit the binary.
- A forced object needs its rodata forced too when it has some, else `.rodata` stays in the `rodata` stretch and the
  C's literals come out twice.
- Regenerating a PAL version: `gen_version.py es` (from us), `it|de|fr|en --base es`.
- A worktree's `asm/` is hard links into the main checkout's: delete a binary's directory before splatting it
  (`rm -rf asm/jp/<bin>`, as above), never let splat rewrite those files in place, or the main checkout's change too.

## Method (function mapping)

Scratch scripts, run in Docker, under `build/jp/` of the worktree that did this work (not committed):

1. For every US function in `config/functions.us.txt`, mask its words: `j`/`jal` targets, and the 16-bit immediate
   of `lui`, `addiu`/`ori`/`slti`/..., and every load/store (addresses and struct offsets). Branches and R-type
   instructions stay. Find the masked byte string in the masked JP binary.
2. Functions of 16+ bytes with a single hit are candidate anchors; the longest increasing subsequence of
   (US order, JP offset) keeps the ones in the same order. Functions with several hits take the one between their
   neighbouring anchors.
3. Between consecutive anchors, `difflib.SequenceMatcher` aligns the masked US and JP spans and places each
   remaining function, with a score = fraction of its words aligned.
4. Functions still unplaced (code that moved) are found by voting 5-word masked k-grams over the whole JP binary.
5. Pairing the `jal` targets and `lui`-based addresses of aligned instructions gives a JP→US address map
   (6550 addresses), used to annotate JP disassembly (rabbitizer) with US names and to find globals' JP addresses.

## Match rates

`same` = raw bytes identical; `exact` = identical with immediates/targets masked; `moved` = exact but out of
order; `close` = aligned with score ≥ 0.9; `fuzzy` = 0.3-0.9 (changed function); `missing` = no counterpart.

| binary | functions | same | exact | moved | close | fuzzy | missing | exact+moved+same |
|---|---|---|---|---|---|---|---|---|
| main | 1579 | 182 | 1006 | 124 | 248 | 19 | 0 | 83.1% |
| ovl_0a | 357 | 19 | 291 | 8 | 37 | 2 | 0 | 89.1% |
| ovl_0b | 1068 | 115 | 866 | 0 | 72 | 15 | 0 | 91.9% |
| ovl_0c | 299 | 24 | 238 | 0 | 34 | 3 | 0 | 87.6% |
| ovl_0d | 132 | 17 | 101 | 0 | 9 | 5 | 0 | 89.4% |
| ovl_14 | 87 | 6 | 66 | 6 | 5 | 4 | 0 | 89.7% |
| ovl_15 | 96 | 10 | 76 | 0 | 10 | 0 | 0 | 89.6% |
| ovl_32 | 29 | 2 | 20 | 0 | 4 | 3 | 0 | 75.9% |
| ovl_33 | 73 | 1 | 61 | 0 | 5 | 6 | 0 | 84.9% |
| ovl_34 | 53 | 0 | 34 | 0 | 12 | 7 | 0 | 64.2% |
| ovl_36 | 43 | 1 | 36 | 0 | 4 | 2 | 0 | 86.0% |
| ovl_37 | 47 | 1 | 35 | 0 | 5 | 6 | 0 | 76.6% |
| ovl_38 | 24 | 0 | 19 | 0 | 1 | 4 | 0 | 79.2% |
| ovl_39 | 187 | 4 | 156 | 0 | 19 | 7 | 1 | 85.6% |
| ovl_3a | 20 | 0 | 12 | 1 | 3 | 4 | 0 | 65.0% |
| ovl_3b | 20 | 0 | 17 | 0 | 3 | 0 | 0 | 85.0% |
| ovl_3c | 90 | 1 | 67 | 0 | 9 | 13 | 0 | 75.6% |
| ovl_3e | 21 | 0 | 16 | 0 | 5 | 0 | 0 | 76.2% |
| ovl_64 | 71 | 2 | 60 | 0 | 5 | 4 | 0 | 87.3% |
| ovl_65 | 91 | 4 | 73 | 0 | 7 | 7 | 0 | 84.6% |
| **all** | **4387** | **389** | **3250** | **139** | **497** | **111** | **1** | **86.1%** |

Every US function has a counterpart except ovl_39 `menuSave_getDiscBit` (the JP save header code around it is
0x12C bytes larger). A few low-scoring `fuzzy` placements are not real counterparts: ovl_14 `opening_bootScreen` and
`opening_bootScreenLoad` (the JP opening has no reference to their TIM 0x44FB0 at all: the boot notice screen is
US-only) and the placeholder slot of `btl_loadKanjiFont` (its real JP body is at 0x800A8FB0, below).

Where the two builds differ, the differences are almost all about text: JP draws its UI labels from halfwidth-katakana
/ ASCII strings in each overlay's rodata where US uses the FF9-encoded text banks, JP text is two-byte (kanji), and US
names and strings are longer. The menu overlays (ovl_32-3c, 65) have the lowest exact rates for that reason.

### Link order of the main exe

The JP exe starts with the `db_*` / `game_initState` .. `game_freezeScreen` / `game_initData` .. `file_find` /
`CD_*` and libcd / `cdRead_*` / `preload_*` code (US 0x8001C6F8-0x80022680) at 0x80012C40, i.e. that block of
object files was linked first in JP and after the PsyQ libgpu/libetc/libspu objects in US. 124 main functions are
`moved` for that reason; the code itself is identical.

## Stubs

Checked: every US function under 0x10 bytes, all `*Nop*` / `*_on<Phase>` names, and every name in the
"weak-name redo" and "R38 game" sections of `docs/wip/names_from_port.txt` (the BtlfxExports nop slots, the fldbg/bgi
`nopOk` functions, `btlui_perfMark`, `btlui_termHeap`, `btl_termBanner`, `help_onDraw`, `msg_onTextEnd`,
`game_onReset`, `fade_nop1/2`, `pen_nop`, the menu `on*` hooks, ...). For each, the span between its nearest exactly
matched neighbours was compared in both builds.

**All of them are empty (or the same constant return) in JP too, except two:**

### ovl_0b `btl_onInitMode` (US 0x800A8F10) → `btl_loadKanjiFont`, JP 0x800A8FB0

```
addiu a0,zero,4 ; addiu a1,zero,0x16 ; jal db_lookupRegistered ; a2 = 0
addiu a0,zero,4 ; addiu a1,zero,0x15 ; a2 = 0
lw v1,g_gameState ; lw v1,0x1C(v1)              ; ->gameData
jal db_lookupRegistered ; sw v0,0x84C(v1)       ; gameData->kanjiFont = item 4/0x16
jal file_loadTim ; a0 = item 4/0x15             ; its glyph texture
jal DrawSync(0) ; return 0
```

Same slot in `btl_initMode` (after `btl_loadCommonData`, before `btl_loadResidentMusic`). The field and the world map
do the same per area in their area loaders, inline (no stub left in US): JP `fld_findAreaItem` (0x800A8718, +0x6C
bytes) sets `kanjiFont` from the area bundle's dependency item `(9, 0x60000|area, 0xD0000)` and loads TIM
`(9, ..., 0x40000)`; JP `wm_findAreaData` (+0x6C) the same for world areas. `game_loadCommonImages` loads six more
common TIMs in JP (+0x84 bytes). In the US build `GameData.kanjiFont` (0x84C) is only ever cleared (`game_resetData`,
`fld_init`, `btl_initMode`, `wm_init`, `opening_init`), and the JP stores above are the only other writers.

### ovl_37 `menuItem_onExit` (US 0x801F2F30) → `menuItem_restoreVram`, JP 0x801F2EE8

JP `menuItem_loadImages` (0x801F2E78) loads the key-item CLUT, then `StoreImage((0,256,44,128), 0x801FB2C0)` saves
that VRAM block before `LoadImage`-ing the key-item image into it. The JP function in the `menuItem_onExit` slot
(called from the same two places: `menuItem_exit` and the `menuItem_stepKweh` exit path) is

```
LoadImage(&(RECT){0,256,44,128}, 0x801FB2C0); DrawSync(0);
```

US loads the image to (896,384), which nothing else uses, so the save/restore was dropped and only the empty call
remained.

## Globals the US build writes but never reads

For each US data symbol, JP addresses come from the address map; accesses were counted in every JP binary
(`lui`-based loads/stores; pointer-relative accesses are invisible to this, as in US).

No US symbol that has zero loads in US has a load in JP (all symbols checked, not only the commented ones). The
commented write-only globals are write-only in JP too:

| US symbol | US | JP | JP accesses |
|---|---|---|---|
| `g_msgFontGlyphCount` | 0x8007B94C | 0x8007AE0C | store in `msg_init` only |
| `g_msgPadCopyDst` | 0x8007B998 | 0x8007AE58 | store in `msg_update` only |
| `g_msgDrawBufMode`, `g_msgDrawPktStart` | 0x8007B9A0/A4 | 0x8007AE60/64 | stores only |
| `g_akaoInitDone`, `g_akaoChannelsPtr` | 0x8007F8E0, 0x800809EC | 0x8007EDA0, 0x8007FEAC | `akao_init` stores only |
| `g_worldCameraInitFlag`, `g_worldMoveInitWord`, `g_worldDataArea`, `g_worldSysInitFlag`, `g_worldGetoffSearching` | ovl_0c 0x800CE1E1 ... | +0x2698 | stores only |
| `g_worldEffectPos`, `g_worldEffectRot` | ovl_0c 0x800D4960/49F0 | 0x800D6FF8/7088 | `wm_initEffects` only |
| `g_theEndInitWord`, `g_messagesFrameWord` | ovl_15 0x800AE430/A8 | 0x800B0C9C/0D14 | stores only |

`g_btlfxCommonInit` (ovl_0b) and `g_fieldBgClutRows` (ovl_0a) were not located (no mapped neighbour).

One US global is *read* but never *set* in US and is set in JP: **`D_8007BBD0` → `g_penKanjiGlyphs`**. JP
`msg_init` (0x8004C1F0, +0x5C bytes):

```
if (mode == FIELD || mode == WORLD || mode == BATTLE_END) {
    Font *k = gameData->kanjiFont;
    g_penKanjiGlyphs = (u32 *)k + 3;        /* k + 0xC, like g_penGlyphs = font + 0xC */
    g_penGlyphDecode.kanjiCode = *(u32 *)k;
} else
    g_penGlyphDecode.kanjiCode = -1;        /* the only case US kept */
```

`pen_getGlyph` reads `g_penKanjiGlyphs[code - kanjiCode]` for codes at or above `kanjiCode`, which US never reaches.

## Strings

Strings (ASCII or Shift-JIS, word-aligned, outside code) present in JP and absent in US, per binary: main 3
(the `\SLPS_020.01;1` .. `.03` disc names), ovl_0a 2, ovl_0b 16, ovl_0c 3, ovl_0d 3, ovl_15 0, ovl_32 7, ovl_33 26,
ovl_34 36, ovl_36 10, ovl_37 1, ovl_38 16, ovl_39 11, ovl_3a 1, ovl_3b 3, ovl_3c 33, ovl_3e 0, ovl_64 0, ovl_65 8.

All of them are UI labels: window titles in ASCII (`"COMMAND"`, `"ABILITY"`, `"CHOCOGRAPH"`, `"CARD INFO"`,
`"GET ABILITY"`, ...) and halfwidth-katakana labels with `@` as a spacer (`"@ﾐﾂｹﾀ@ﾎﾟｲﾝﾄ   :"`, the Config option
names), referenced by the same draw functions that read text-bank strings in US (`menuChocograph_drawCounts`,
`menuCard_drawInfo`, `rewards_drawAp`, ...). The JP save header strings are `"BISLPS-02000"` and a full-width
`ＦＦ９／ファイル００／…` title (`menuSave_getFilePrefix`, `menuSave_buildCardHeader`).

**There are no debug or error strings with function names in JP that US lacks.** The reverse exists: US
`menuScreen_init` prints `"path=%s\n"` with `"f:/code/dms/loc_us/ff9db.h"` (the US localisation's db header path),
which JP doesn't have.

## Other differences

- `file_initImg` is 0x94 bytes larger in JP and reads `g_gameState` four more times; US calls `cd_getState` twice
  where JP doesn't (disc detection; the JP exe's data has `\SLPS_020.00;1` .. `.03`).
- ovl_15 `ending_movieSwap` (+0x6C): while the ending movie plays, JP sets `GameState.vsyncMode` to 4, and to 3 on
  every 50th movie frame, 0 when it stops (frame pacing). US has no such code.
- ovl_0b `btl_updateScan` (+0x2C) composes the scan message from `btl_getElementName` / `text_copy` /
  `text_getFrom` / `text_append`, `btl_updateDetect` is shorter in JP (no item suffix); `btlui_drawThrowRow` draws
  an item icon (`ui_drawItemIcon`) in JP.
- ovl_14: the US-only boot notice screen (`opening_bootScreen`, TIM 0x44FB0); the JP opening movie functions
  (`opening_movieInit` .. `opening_movieOnEnd`) sit after the attract-mode code instead of before it.
- ovl_0d (Tetra Master): JP has fewer `text_get` / `text_measureWidth` calls (fixed-width JP strings).

## Names applied

| US symbol | binary | new name | evidence |
|---|---|---|---|
| `btl_onInitMode` | ovl_0b | `btl_loadKanjiFont` | [jp] JP body loads the battle kanji font and its TIM |
| `menuItem_onExit` | ovl_37 | `menuItem_restoreVram` | [jp] JP body restores the VRAM block saved by `menuItem_loadImages` |
| `D_8007BBD0` | main | `g_penKanjiGlyphs` | [jp] JP `msg_init` points it at `kanjiFont + 0xC` |

No other placeholder or stub name gained evidence: every other stub is empty in JP as well, and the only
`func_`/`D_` placeholders left in main are library code (`exact` in JP).
