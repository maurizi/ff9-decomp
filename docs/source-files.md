# Source files (translation units)

Square compiled the boot exe and every overlay from many C files (and a few hand-written asm
files), linked with PsyQ's `psylink`. This page records the translation-unit (TU) boundaries
recovered from the binaries and how `src/` is split along them. All 20 binaries have been
analysed. Split into several files: `main`, `ovl_0a`, `ovl_0b`, `ovl_0c`, `ovl_0d`, `ovl_14`,
`ovl_15`, `ovl_33`, `ovl_64`, `ovl_65`. Kept as one C file, because the evidence shows a single
game TU or supports no cut: `ovl_32`, `ovl_34`, `ovl_36`, `ovl_37`, `ovl_38`, `ovl_39`,
`ovl_3a`, `ovl_3b`, `ovl_3c`, `ovl_3e` (see "The other overlays: one TU each").

## How the boundaries were found

None of these leave padding in `.text`: psylink packed every object's sections at 4 bytes and
gcc 2.8.1 aligns functions to 4, so there is no zero word at any function boundary (checked for
all four binaries). The evidence instead comes from:

1. **Library placement (main and ovl_64, strong).** PsyQ library objects (signature-identified,
   `config/symbols.psyq.us.txt`) are interleaved with game code because psylink pulls a library
   module in right after the first object that references it. Every run of library code is
   therefore its own object, and the object ending just before it is the TU that contains the
   first caller. Example: `GetClut` (libgpu P01.OBJ) sits at 0x80028D90 and its first caller in
   address order is 0x80028204, so the TU before it runs at least from 0x80028204 to 0x80028D90 —
   it can't be cut in between. This both places boundaries and forbids them (`NOCUT` ranges).
2. **Hand-written asm modules (strong).** Functions listed as hand-written asm in
   `config/library_funcs.us.txt` (no ABI, global registers, data words in `.text`) are separate
   objects; their edges are TU edges.
3. **Jump-table parity (strong for "a boundary exists here").** gcc emits `.align 3` before
   each jump table, relative to its object's `.rodata`, but psylink placed objects at 4. So all
   jump tables of one TU share the same address mod 8, and two consecutive tables with different
   parity have a TU boundary between their functions. splat's own "file split suggestions" (main
   rodata 0x1110, 0x14F4, 0x28C0, 0x2E8C) are this signal; all four coincide with TUs below.
4. **`.rodata` ownership (strong for rodata placement).** Each TU's rodata is contiguous and in
   TU order. Within a TU it is not always in function order (e.g. main 0x80010BD0 belongs to
   `func_80028DB0` but follows the tables of 0x80029FE4/0x8002A730; ovl_0c's w_frame strings
   are 114, 121, 115, 122, 123, 118), which ties those functions into one TU.
5. **`.data`/`.bss` order (medium).** Each object's initialized data and its static bss are
   contiguous and in link order. For a candidate cut, every data item used only by functions
   below it must sit below every item used only by functions above it (items used across more
   than 40 functions, and outliers, are ignored). Cuts that violate this are excluded; cuts
   that satisfy it with data on both sides are candidates. main: `.data` 0x800665E0-0x8006FE18,
   `.bss` 0x80071E30-0x80083F40 (static bss; the later zero areas are common symbols).
6. **Call-graph cuts (weak).** Few or no calls crossing a candidate cut.
7. **Names (weak to medium).** Prefix families applied by the naming work (`akao_`, `win_`,
   `chr_`, `btlfx_`, `btlui_`…) and Square's own names from strings (`Hi_*`, `w_frame*`,
   `w_memoryman*`, `w_readtx*`, `w_frmbuf*`, `w_music*`, `w_movement*`).
8. **Compiler flags.** ovl_0b 0x800C2DF4-0x800C58E4 is `-O1` (`btlcam_o1.c`).
9. **Copies of the same helpers (medium).** The overlays carry several byte-identical copies
   of small helpers that reference the same symbols, e.g. the "clear this frame's OT" function
   (`ClearOTagR(g_gameState->unk1C->unk10[unk8], 0x1000)`, 4 copies in ovl_14, 3 in ovl_15).
   One file can't define two functions that are the same `static` helper, so the copies sit in
   different TUs. Copy-pasted code inside one file is possible too, so this counts only when the
   copies fall into separate call clusters. When the order of tables or data ties the copies
   together, it doesn't count (ovl_3c). The same run of functions in two overlays (module "W" in
   ovl_14 and ovl_15) is one source file linked into both.
10. **Overlay header word.** The first `.rodata` word of every overlay except ovl_64 (the
    overlay id) is an object of its own (`[0x0, rodata]`). ovl_34, ovl_39 and ovl_3a prove it:
    their jump tables are at address mod 8 = 4, which a single C object only produces when its
    rodata starts at offset 4.

**Check that the split is right:** with the TU split, the binaries now build without the
`.align 3 -> .align 2` rewrite and without the 16 hand-placed `.word 0` / `.align 3` rodata
padding statements the merged files needed (Makefile `TU_SPLIT`). gcc's own jump-table
alignment inside each object, with objects linked at 4 (`subalign: 4`), reproduces every
original padding word, in all 20 binaries (`TU_SPLIT` now lists every one). A TU that started
at the wrong rodata parity would misplace its jump tables and fail `make verify`.

Strength in the tables: **strong** = library/asm object edge, `NOCUT` constraint, or
jump-table parity plus rodata ownership; **medium** = a data-order cut in a narrow window,
usually with a call-graph cut or a name change; **weak** = the boundary exists (parity flip or
data cut) but its exact function is a guess from names/call graph, or only names support it.
Files named `tu_XXXXXXXX.c` (start address) have no evidence-backed subsystem name yet. Library
runs are `psyq_XXXXXXXX.c`, hand-written asm `*_asm.c`; both stay `INCLUDE_ASM` and are not
decompiled.

The analysis scripts were throwaway (build/tu/an.py in the worktrees that did this: a full
asm split of each binary into build/tu/out using copies of the yamls, then per-function
references, jump-table parity, the rodata/data/bss order check for every candidate cut, crossing
calls and duplicate functions). The reasoning above is enough to redo any of it.

## main (SLUS_012.51): 81 files

Game TUs (start - end, function count, evidence for the start / end edges):

| file | range | funcs | start | end | notes |
|---|---|---|---|---|---|
| main.c | 800127A0-80012B68 | 4 | strong (.text start) | strong (SNMAIN pulled by `__main` call in `game_main`) | rodata 80010000-80010060; `func_80012AD4` (SN boot helper) stays INCLUDE_ASM here |
| init.c | 800169B8-80016BB8 | 3 | strong | strong (libgte/libspu/libcard first called from `game_initLibraries`) | |
| pad.c | 80018F20-80019798 | 8 | strong | strong (libpad first called from `pad_update`) | |
| db.c | 8001C6F8-8001CB08 | 8 | strong | strong (JP links gamestate.c elsewhere) | rodata 80010380-800103A0 (db_lookup table, parity 0); `db_*` (JP: after memset, in another order) |
| gamestate.c | 8001CB08-8001D0F8 | 7 | strong (JP: linked after the PsyQ start-up code, apart from db.c) | strong (memmove/SetDefDrawEnv first callers 0x8001CD04/0x8001CFB4) | `game_*State`, `game_setScreenHeight`, `game_freezeScreen` |
| gamedata.c | 8001D268-8001D898 | 8 | strong | strong (memset first caller 0x8001D3C4) | rodata 800103A0-800103F0; `game_*Data`, common db/images/AKAO (was tu_8001D268.c) |
| file.c | 8001D8A8-8001E3C0 | 18 | strong | strong (CdSearchFile first caller 0x8001DCB8) | rodata 800103F0-8001040C; `file_find`, `game_setNextScene` |
| tu_80021640.c | 80021640-8002177C | 7 | strong (libcd) | strong (JP links it before cd.c, apart from cdread.c) | `evt_setNextLocation`, `evt_setNextBattle`, `mbg_resetState` |
| cdread.c | 8002177C-80021938 | 3 | strong (JP: after libcd, apart from tu_80021640.c) | weak (names; 0x80021938.. only called from the preload code) | `cdRead_*` |
| preload.c | 80021938-8002267C | 28 | weak | weak (`cd_*` names from 0x8002267C) | rodata 800108CC-800108F8 (jump table parity 4) |
| cd.c | 8002267C-80023634 | 34 | weak | strong (CdReset/CdSetDebug first called from `cd_init`/`cd_resetState`: NOCUT 0x80022AC4-0x80023634) | rodata 800108F8-80010910 ("Cannot find file. (%s)") |
| tu_800236C4.c | 800236C4-8002420C | 25 | strong | strong (SetDrawTPage first caller 0x80023A6C) | `game_*PlayTime`; weak internal candidate 0x800239D0-0x80023A6C |
| ui.c | 8002423C-80028D90 | 72 | strong | strong (GetClut first caller 0x80028204) | `win_build*`, `ui_draw*`, `item_*`; data interleaves all through, no internal cut |
| text.c | 80028DB0-8002BEEC | 38 | strong | medium (data cut must lie in 0x8002BEA4-0x8002C158) | rodata 80010910-80010CD0 = splat suggestion 0x1110, parity 0 |
| tu_8002BEEC.c | 8002BEEC-8002C9B0 | 29 | medium | weak (data allows any cut up to `win_init`; `win_` names from 0x8002C9B0) | `gfx_selectBuffer` |
| window.c | 8002C9B0-8002EB64 | 42 | weak | strong (SystemError first caller `win_get`) | rodata 80010CD0-80010CF4 (owned out of function order by 602 and 575: one TU) |
| menulist.c | 8002EB74-8002F7E8 | 18 | strong | medium (data cut 0x8002F6C8-0x8002F800) | `menuList_*`, `snd_playSe` |
| fade.c | 8002F7E8-80030824 | 43 | medium | strong (libgpu/libgte run first called from 0x800302D0) | `fade_*` (was tu_8002F7E8.c). `fade_update` (0x8002F6C8) and the fade-reversal helper 0x8002F5A0 sit at the end of menulist.c; the data cut (>= 0x8002F6C8) keeps 0x8002F5A0 there, so moving the edge to 0x8002F6C8 would not gather all fade code and was not done |
| tu_80030AF4.c | 80030AF4-80032058 | 16 | strong | strong (SetTile first caller 0x80031ED8) | |
| menu.c | 80032078-80032B08 | 29 | strong | medium (data cut 0x80032A34-0x80032B08) | `menu_open`, `menu_doOpen` |
| chr.c | 80032B08-80035108 | 52 | medium | medium (data cut 0x80033E84-0x80035108, no call crosses 0x80035108) | rodata 80010CF4-80010E48 = splat suggestion 0x14F4, parity 4; `chr_*`, `party_*` |
| help.c | 80035108-8003575C | 19 | medium | strong (hand-written text asm) | rodata 80010E48-80011078; `help_*`, `g_menuHelp` (was tu_80035108.c) |
| spr_anim.c | 800357E0-80035D3C | 8 | strong | medium (data cut must lie in 0x800357E0-0x80035D3C) | `sprAnim_*` (was tu_800357E0.c) |
| menu_screen.c | 80035D3C-80036650 | 19 | medium | medium (no call crosses 0x80036650, data cut) | rodata 80011078-800112A4 holds "path=%s" and the assert path "f:/code/dms/loc_us/ff9db.h": Square's db code; `menuScreen_*` (was tu_80035D3C.c) |
| evt_object.c | 80036650-80037D6C | 11 | medium | medium (data cut 0x800378C4-0x80037D6C) | rodata 800112A4-80011594; `evt_allocObject`, `evt_createObject`, per-unit expression ops (was tu_80036650.c) |
| event.c | 80037D6C-8004BB7C | 62 | medium | strong (math asm) | rodata 80011594-80011A6C; `evt_execInstr`, `evt_init`, `evt_getArg*` |
| evt_main.c | 8004BBF0-8004BC90 | 2 | strong | strong (libapi COUNTER first caller here) | `evt_initSystem`, `evt_update` (was tu_8004BBF0.c) |
| rand.c | 8004BE00-8004BF20 | 1 | strong | strong | `rand_init`; the asm `rand_refill` follows |
| msg.c | 8004BFB0-80050CF8 | 60 | strong | strong (GetTPage first caller 0x80050BE0) | rodata 80011A6C-80012090; `msg_open`, `evt_clearGlobalVars`; weak internal candidate at 0x80050044 |
| tu_80050D38.c | 80050D38-80050F4C | 3 | strong | strong | |
| tu_80053924.c | 80053924-80054888 | 9 | strong | strong (SetDrawMove first caller 0x80053A10) | |
| vib.c | 80054A28-800551F0 | 16 | strong | medium (bss 0x8007BD38-0x8007BD44 used only by 0x80054A28-0x800551D4; akao state from 0x80055230) | `vib_*` pad vibration player (was tu_80054A28.c) |
| akao_api.c | 800551F0-8005650C | 69 | medium | strong (CdMix first caller 0x80055E14) | small exported wrappers, `akao_*CdVolume*` |
| akao_init.c | 8005658C-80056CAC | 12 | strong | strong | `akao_initState`, `akao_init`, `akao_quit` |
| akao_voice.c | 8005715C-800592CC | 41 | strong | strong | `akao_keyOn` .. `akao_flushVoice` |
| tu_8005936C.c | 8005936C-80059504 | 3 | strong | strong | |
| akao_cmd.c | 80059548-8005CC14 | 66 | strong | strong (SpuSetReverbModeType first caller `akao_setReverbMode`) | `akao_cmd*`, `akao_command` |
| akao.c | 8005CDE4-80062304 | 147 | strong | strong (SpuSetIRQAddr first caller 0x80060ED8) | rodata 800120C0-800121C0 = splat suggestion 0x28C0, parity 0; weak internal candidates at 0x8005FCEC and 0x80060784 (no calls cross) |
| card.c | 80062344-80062B3C | 24 | strong | strong | rodata 800121C0-80012578; `card_*` (was tu_80062344.c) |
| dep.c | 80062E3C-800630E8 | 2 | strong | strong | `dep_find` |
| tween.c, tu_800633E4.c, gfx_prim.c, tu_80063830.c, newgame.c | | 3, 4, 6, 1, 1 | strong | strong | small objects between library modules (tween.c, gfx_prim.c, newgame.c were tu_80063118.c, tu_80063580.c, tu_800651D8.c) |
| tu_80064BE4.c | 80064BE4-80064D78 | 6 | strong | strong | rodata 80012658-8001266C; `func_80064C24` (INCLUDE_ASM) is game code |
| item_use.c | 800654F8-80065E60 | 20 | strong | strong | rodata 8001268C-800127A0 = splat suggestion 0x2E8C, parity 4; `item_useOnMember`, `fieldCalc_*` (was tu_800654F8.c) |

Library and asm files (INCLUDE_ASM only, apart from a few decompiled unsigned library helpers):

| file | contents |
|---|---|
| psyq_80012B68.c | libsn SNMAIN, BIOS stubs, libgpu SYS (+ internals), libetc VSYNC/INTR/INTR_VB/INTR_DMA/VMODE, libc A63, libapi C114 (rodata 80010060-80010330 from `$Id: sys.c`) |
| psyq_80016BB8.c | libgte MSC00/REG12/PATCHGTE, libspu S_I..S_CRWA, libcard INIT/PATCH/END, libapi PAD/PATCH/CHCLRPAD (rodata 80010330-80010380) |
| psyq_80019798.c | libpad PDCMD1..PDRESRES and internals |
| psyq_8001D0F8.c, psyq_8001D898.c | memmove, libgpu E03/E04; memset |
| psyq_8001E3C0.c | libcd ISO9660 .. S_023 and the CD_* internals (rodata 8001040C-800108CC) |
| psyq_80023634.c, psyq_8002420C.c, psyq_80028D90.c, psyq_8002EB64.c, psyq_80030824.c, psyq_80032058.c | CdReset/CdSetDebug; SetDrawTPage; GetClut; SystemError; libgpu P10/P18 + libgte; SetTile |
| psyq_8004BC90.c, psyq_80050CF8.c, psyq_80053204.c, psyq_80054888.c | libapi COUNTER; GetTPage; ratan2; SetDrawMove/ScaleMatrix |
| psyq_8005650C.c, psyq_80056CAC.c, psyq_800592CC.c, psyq_80059504.c, psyq_8005CC14.c, psyq_80062304.c | libcd S_020 + libspu (rodata 80012090-800120C0 in psyq_80056CAC) |
| psyq_80062B3C.c .. psyq_80065E60.c (8 files) | the late libgpu/libgte/libc/libcd/libcard runs (sprintf rodata 80012578-80012658, CdGetDiskType 8001266C-8001268C) |
| text_asm.c, math_asm.c, rand_asm.c | `text_setBank`..`text_getFrom`; `math_cos`/`math_sin` table code; `rand_refill` |
| evt_expr_asm.c | the event-expression asm module 0x80050F4C-0x80053204 (plus the empty C stub `func_80051274`) |
| asm_80053384.c | empty C stub `func_80053384` and the asm module 0x8005338C-0x80053924 |

## ovl_0b (battle): 28 files

Jump-table parities in rodata order: 21-50 → 4, 64/66 → 0, 81-118 → 4, 181 → 0, 189 → 4,
210-213 → 0, 217 → 4, 266 → 0 | 298/299 → 0, 303 → 4 | 475 → 4, 588 → 0, 663-759 → 4
(function index in address order). Every flip is a boundary; where a flip window spans several
functions the cut is at the function with fewest crossing calls (weak position).

| file | range | funcs | evidence |
|---|---|---|---|
| btl_main.c | 800A859C-800AF2E0 | 64 | start strong; end: parity flip 50→64, cut at `btl_update` (fewest crossing calls) — weak position |
| btl_update.c | 800AF2E0-800B03B0 | 5 | parity 0 (`btl_update`, `btl_victory`); end in the 66→81 flip window, cut at `btl_startBattle` — weak position |
| btl_cmd.c | 800B03B0-800BAFEC | 106 | parity 4 (`btl_setCmd`, `btl_execCmd`, `btl_calcCmd`, `btl_setPhysParams`); end in 118→181 window, cut at `btl_initParty` (data cut allowed) |
| btl_init.c | 800BAFEC-800BC0D0 | 7 | parity 0 (`btl_initWeapon`); end in 181→189 window — weak position |
| btl_unit.c | 800BC0D0-800BD414 | 9 | parity 4 (`btl_updateKo`); end in 189→210 window — weak position |
| btl_attr.c | 800BD414-800BEC64 | 23 | parity 0 (`btl_get/setUnitAttr`, `btl_get/setBattleVar`); end in 213→217 window (one function wide) — medium |
| btl_status.c | 800BEC64-800C23C8 | 49 | parity 4 (`btl_addStatus`); end in 217→266 window — weak position |
| btl_cmdfx.c | 800C23C8-800C2DF4 | 4 | parity 0 (`btl_startCmdEffect`); end strong (-O1 range) |
| btlcam_o1.c | 800C2DF4-800C58E4 | 24 | strong: compiled with -O1 (was ovl_0b_o1.c) |
| btl_mesh.c | 800C58E4-800C8BE0 | 9 | strong edges (was ovl_0b_4.c); holds asm `btl_drawMesh`, `btl_calcBoneMatrices` and 7 C functions — kept together, see below |
| btl_model.c | 800C8BE0-800CA3CC | 18 | start strong (was ovl_0b_3.c); parity 4 (`btl_setModelAbr`); end weak (names: `btlseq_*` from 0x800CA3CC) |
| btlseq.c | 800CA3CC-800CC044 | 43 | weak edges (names; calls barely cross 0x800CC044) |
| btl_popup.c | 800CC044-800CE05C | 24 | weak start; end medium (data cut exactly at `btlbg_init`) |
| btlbg.c | 800CE05C-800CEED4 | 11 | medium start; end strong (asm) |
| btlbg_asm.c, btlbg_asm_b.c, btlbg_asm_c.c | 800CEED4-800CFA80 | 18 | strong: one hand-written asm module (btlbg draw, btlfx math helpers); its two data words `g_btlbgBrightness` (800CF588) and `g_btlbgOtShift` (800CF5A0) are `textbin` subsegments, which splits it into three files; the `textbin` table 800CFA80-800CFC0C follows (docs/text-data.md) |
| btlfx.c | 800CFC0C-800D3ED4 | 36 | strong edges (textbin, asm) |
| btlfx_emit_asm.c | 800D3ED4-800D616C | 16 | strong: hand-written asm emitters |
| btlfx_script.c | 800D616C-800DA0FC | 101 | start strong; parity 4 (`btlfx_runScript`); end in 475→588 window, cut before the pool functions (one crossing call) — medium |
| btlfx_pool.c | 800DA0FC-800DB424 | 20 | parity 0 (`btlfx_updateLoader`); end: rodata of the `Hi_*` functions starts the next TU — medium |
| hi_model.c | 800DB424-800DD27C | 52 | Square's `Hi_*` names with their own error strings; rodata 800A7D00-800A81D0; end strong (asm) |
| btl_mesh_asm.c | 800DD27C-800DF508 | 4 | strong: asm `btl_drawMeshOffset`, `btlfx_projectSliceMesh`, `btlfx_projectMorphMesh` around the compiled-C `btlfx_drawSliceMesh` (was func_800DE11C) |
| hi_vertex.c | 800DF508-800DFE4C | 11 | strong edges (asm both sides); `Hi_SplitMdlVertex` .. |
| btlfx_particle_asm.c | 800DFE4C-800E00DC | 5 | strong: asm particle steppers |
| btlfx_heap.c | 800E00DC-800E3EEC | 23 | strong edges; parity 4 (`func_800E0168`..`func_800E2F84`); `btlfx_heap*` |
| btlfx_runframe_asm.c | 800E3EEC-800E4098 | 1 | strong: asm `btlfx_runFrame` |
| btlfx_op.c | 800E4098-800E9A74 | 118 | start strong; end medium (no call crosses `btlui_vsync`, data cut) |
| btlui.c | 800E9A74-800F4A00 | 250 | medium start; end weak (no call crosses 0x800F4A00, data cut window 0x800F3DE0-0x800F4DFC); internal candidates not taken |
| btlui_frame.c | 800F4A00-800F51E8 | 17 | `btlui_submitOt`, `btlui_beginFrame`, `btl_drawBanner`, `btl_buildBanner*` |

## ovl_0a (field): 11 files

Parities: 2/19 → 4, 50/62/64 → 0, 80 → 4. Asm: 0x800B5958, 0x800C1DC4-0x800C1E14, 0x800C9AB8.

| file | range | funcs | evidence |
|---|---|---|---|
| fld_main.c | 800A7A48-800AA3F4 | 38 | parity 4 (`fld_main`, `fld_exit`); `fld_load`, `fld_depFind*`; end in the 19→50 window, cut at the fewest crossing calls — weak position |
| fld_movie.c | 800AA3F4-800B0124 | 42 | parity 0 (`fld_movie*`); end in the 64→80 window — weak position |
| tu_800B0124.c | 800B0124-800B5004 | 47 | parity 4; end: data cut 0x800B3ACC-0x800B5004 and a single crossing call — medium |
| fld_disc.c | 800B5004-800B5958 | 28 | disc-change screen (event opcode 0xAC, "DISC CHANGE"); rodata 800A7170-800A71F4 owned out of order by 0x800B5660/0x800B54FC; end strong (asm) |
| fldmdl_draw_asm.c | 800B5958-800B61A4 | 1 | `fldmdl_drawMesh`; strong: hand-written asm |
| tu_800B61A4.c | 800B61A4-800C1DC4 | 92 | strong edges; internal cuts possible (no calls cross 0x800BA190-0x800BD130; data cuts at 0x800BDC44, 0x800C1A4C) but not placed |
| fld_fixed_asm.c | 800C1DC4-800C1E14 | 4 | fixed-point helpers (`fld_fixMul` ..); strong: hand-written asm |
| bgi_move.c | 800C1E14-800C4B30 | 19 | walkmesh actor movement/collision (`bgi_*`); strong start; end: data cut 0x800C3E18-0x800C4B30 — weak position |
| bgi.c | 800C4B30-800C8124 | 58 | `bgi_dumpText` and its debug strings (rodata 800A71F4-800A7860); end: no call crosses, data cut — medium |
| menu_main.c | 800C8124-800C9AB8 | 27 | main-menu command screen (`menuMain_*`, runtime) and the 3D-sprite helpers; rodata 800A7860-800A7A48; end strong (asm) |
| fld_sprite_asm.c | 800C9AB8-800C9CCC | 1 | `fld_emitSprite3D`; strong: hand-written asm |

## ovl_0c (world map): 14 files

Parities: 35 → 4, 68-169 → 0, 237-259 → 4. The `w_*` names are Square's (from strings) and
look like module prefixes; the boundaries below fall exactly where both the data order and the
call graph cut between them.

| file | range | funcs | evidence |
|---|---|---|---|
| wm_main.c | 800A8860-800AD204 | 52 | parity 4; `wm_loadFile`, `wm_depFind*`; end medium (data cut 0x800ACEEC-0x800AD204, fewest crossing calls) |
| w_movement.c | 800AD204-800B3844 | 46 | parity 0; `w_movementChange*` and their strings; end strong (asm) |
| wm_mesh_asm.c | 800B3844-800B6908 | 14 | strong: hand-written mesh vertex/face emitters |
| w_frame.c | 800B6908-800B88C0 | 32 | `w_frame*` (strings owned out of order: one TU); end medium (data cut exactly at `w_memorymanHeapAlloc`) |
| w_memoryman.c | 800B88C0-800BA528 | 20 | `w_memoryman*`; end weak (fewest crossing calls) |
| tu_800BA528.c | 800BA528-800C1DA4 | 52 | `wm_applyEncounterEvents`, `wm_getEncounterEntry`; end medium (`w_readtxRequest`, call cut) |
| w_readtx.c | 800C1DA4-800C2230 | 7 | `w_readtx*`; end medium |
| w_frmbuf.c | 800C2230-800C3EAC | 13 | `w_frmbuf*`; end: parity flip 169→237 and fewest crossing calls at `w_musicUpdate` — medium |
| w_music.c | 800C3EAC-800C4A5C | 17 | parity 4 (`w_musicGetID`, `w_musicRequestSend`); end medium (data cut 0x800C497C-0x800C4A5C) |
| wm_effect.c | 800C4A5C-800C709C | 8 | effect sprites (`wm_*Effect*`); parity 4; end strong (asm) |
| wm_model_asm.c | 800C709C-800C7914 | 1 | `wm_drawMesh`; strong: hand-written asm |
| wm_model.c | 800C7914-800CB1EC | 12 | model code shared with ovl_0a (`wm_projectMesh` ..); strong edges |
| wm_sprite_asm.c | 800CB1EC-800CB434 | 1 | `wm_emitSprite3D`; strong: hand-written asm |
| menu_main.c | 800CB434-800CCA10 | 24 | copy of ovl_0a menu_main.c (`menuMain_*`); strong start; rodata 800A8678-800A8860 |

In each of the three overlays the first word of `.rodata` (the overlay id) is an object of its own
(`[0x0, rodata]` in the yaml).

## ovl_0d (Tetra Master): 2 files

| file | range | funcs | evidence |
|---|---|---|---|
| tm_main.c | 800A752C-800A7E10 | 10 | rodata 800A7004-800A7050 (two jump tables of `func_800A78EC`, parity 4); defines `D_800B365C`, its `.data`, which psylink put at the start of `.data`, right after `.text` (yaml `[0xC65C, .data, tm_main]`); end strong: parity flip between the adjacent functions 0x800A78EC (4) and 0x800A7E10 (0) |
| tm_game.c | 800A7E10-800B365C | 122 | parity 0: rodata 800A7050-800A752C, the task-state debug names ("ENEMY CARD SELECT", "PLAYER CARD SELECT"…) and the jump table of the dispatcher `func_800A7E10`; at least 15 calls (up to 100) cross every internal cut the data order allows, so there is no candidate |

## ovl_14 (opening / logo sequencer): 8 files

Parities: f0 → 4, f14 → 0, f70 → 4 (f = function index). Exact copies of the OT-clear helper
at f1, f72, f78 and f83, and of `func_800AA9D8` at f79/f84, put those functions in four
different TUs.

| file | range | funcs | evidence |
|---|---|---|---|
| opening.c | 800A7088-800A7578 | 5 | parity 4 (rodata 800A7004-800A7020, jump table of the main loop `func_800A7088`); like ovl_15's first file it starts with main, OT clear and frame swap (`func_800A72C0` = ovl_15 `func_800A7280`); end weak (fewest crossing calls before the parity-0 TU) |
| opening_setup.c | 800A7578-800A7FF0 | 12 | parity 0 (rodata 800A7020-800A706C, two jump tables of `func_800A799C`); end medium (module W) |
| scene.c | 800A7FF0-800A833C | 11 | module W: the same 11 functions as ovl_15's scene.c (6 byte-identical modulo relocations, the rest close in size), with its own state struct `D_800AB308` (+0/+3 fields) — medium |
| opening_scenes.c | 800A833C-800A8574 | 15 | state callbacks (`D_800AB310`, `D_800AB318`); edges set by the modules on both sides — weak |
| title_menu.c | 800A8574-800A9220 | 27 | a window module like ovl_15's X/Y/Z (state struct `D_800AB320`; `func_800A859C` is its open function) — medium start; end strong (parity) |
| opening_movie.c | 800A9220-800A9E14 | 5 | parity 4 (rodata 800A706C-800A7088); OT-clear copy 0x800A9B14; end medium (0x800A9E14 and its callees form the next cluster) |
| opening_attract.c | 800A9E14-800AAADC | 5 | OT-clear copy 0x800AA994, `func_800AA9D8` — medium |
| opening_boot.c | 800AAADC-800AB230 | 7 | OT-clear copy 0x800AB09C, `func_800AB0E0` (copy of `func_800AA9D8`) — medium |

## ovl_15 (ending + blackjack): 8 files

Parities: f0 → 4, f20/f43 → 0, f88 → 4. The OT-clear copies (f1, f5, f41) and the pair
`func_800AAFFC` / `func_800AC494` separate their files. The three window modules X, Y and Z
come from one template. Each has its own state struct and byte-identical helpers:
0x800AB160/0x800AD194/0x800AD4AC, 0x800AB198/0x800AD1CC/0x800AD4E4 (`func_8002C4B0(0)`),
0x800AB34C/0x800AD308, 0x800AB37C/0x800AD338/0x800AD624 and 0x800AB39C/0x800AD358.

| file | range | funcs | evidence |
|---|---|---|---|
| ending.c | 800A713C-800A7378 | 3 | parity 4 (rodata 800A7004-800A7018, jump table of `func_800A713C`); main, OT clear, frame swap; end medium (0x800A7378 calls 0x800A766C-0x800A7A84, which hold the second OT-clear copy) |
| blackjack.c | 800A7378-800AB100 | 22 | parity 0 (rodata 800A7018-800A7088: strings and the jump table of the blackjack loop `func_800A9488`); the data order forbids every cut from 0x800A8528 to 0x800AAD24; end medium (module X) |
| bj_action.c | 800AB100-800AB490 | 13 | window module X, state `D_800B0F50` — medium |
| the_end.c | 800AB490-800ACE1C | 10 | parity 0 (rodata 800A7088-800A70D4, two jump tables of `func_800AC598`); third OT-clear copy, `func_800AC494` — medium |
| scene.c | 800ACE1C-800AD138 | 11 | module W (see ovl_14), state `D_800B0FD8` — medium |
| bj_wager.c | 800AD138-800AD44C | 13 | window module Y, state `D_800B0FE0` — medium |
| ending_menu.c | 800AD44C-800AD7DC | 16 | window module Z, state `D_800B0FF0` — medium |
| ending_messages.c | 800AD7DC-800AE0E0 | 8 | parity 4 (rodata 800A70D4-800A713C); one call crosses its start — strong |

## ovl_33 (equip / abilities menu): 2 files

| file | range | funcs | evidence |
|---|---|---|---|
| menu_ability.c | 801EE7C0-801F1150 | 41 | rodata 801EDF04-801EE644; end medium: no call crosses 0x801F1150, and the rodata, data and bss order each allow the cut with items on both sides (the window is 0x801F0FA4-0x801F1150) |
| menu_equip.c | 801F1150-801F33A8 | 32 | rodata 801EE644-801EE7C0; each half has its own screen-init triple (0x801F05FC / 0x801F2C0C, the same shape) |

## ovl_64 (movie player): 5 files

| file | range | funcs | evidence |
|---|---|---|---|
| mbg.c | 801990A0-8019AE44 | 24 | rodata 80198700-80199050 (movie path table, the `MBG_init()` warning, "Using scratchpad"); `MBG_init`, `mbg_play`, `mbg_update`…; end strong (asm) |
| mbg_vlc_asm.c | 8019AE44-8019B7C4 | 6 | strong: hand-written asm (`mbg_vlc*`, `mbg_applyMask`; config/library_funcs.us.txt) |
| mbg_stream.c | 8019B7C4-8019CD60 | 24 | strong edges (asm before, library after); `mbg_stream*` |
| psyq_8019CD60.c | 8019CD60-8019D3F0 | 16 | strong: libpress LIBPRESS.OBJ. Its PsyQ 4.6/4.7 signature is 0x690 bytes long and covers `DecDCTReset` .. `DecDCToutCallback`, the `MDEC_*` internals and `func_8019D36C`; `func_8019D354` (its `text_5F4`) is decompiled C here. Rodata 80199050-801990A0 (MDEC strings) |
| psyq_8019D3F0.c | 8019D3F0-8019D3FC | 1 | strong: libpress DCT002.OBJ, i.e. `DecDCTBufSize` (`lhu v0,0(a0); jr ra; nop`, the 12-byte PsyQ 4.6/4.7 signature), exactly where LIBPRESS.OBJ ends |

The two bytes `A3 25` at 8019904E (inside `D_8019903C`) are the pad between mbg.c's rodata
and LIBPRESS.OBJ's, garbage left by the linker. ovl_64 has no overlay header word.
`func_8019D354` and `func_8019D3F0` are library code but are still counted as game functions,
because they aren't in `config/symbols.psyq.ovl_64.us.txt`. Listing them there (as
`DecDCTBufSize` for the second) would drop 2 functions from the game totals.

## ovl_65 (battle end / game over): 2 files

| file | range | funcs | evidence |
|---|---|---|---|
| battle_end.c | 801EF284-801F3488 | 87 | rodata 801EDF04-801EF260 (`g_rewardsText`, two tables of `func_801F2D74`); `battleEnd_main`, `battleEnd_init`, `rewards_update` |
| gameover.c | 801F3488-801F3B88 | 4 | strong: the jump table at 801EF268 has parity 0 while the binary's C rodata starts at parity 4, so an object starts at 801EF260 (`D_801EF260`, the only item edge that fits). The data order forbids every cut from 0x801F2E24 to 0x801F347C, which leaves exactly `gameover_main`. Holds `gameover_main` and `battleEnd_update` |

## The other overlays: one TU each

None of these has a jump-table parity flip, library or asm code, a zero-crossing cut with data
on both sides, or helper copies in separate call clusters, so each keeps `ovl_XX.c`. With the
header word as its own object they build without the alignment rewrite, so their jump tables
(if any) agree with a single TU starting at offset 4.

| binary | funcs | evidence |
|---|---|---|
| ovl_32 (Chocograph) | 29 | no jump tables; the only data-allowed cuts with ≤ 3 crossing calls (before 0x801F9660 and 0x801F9668) have data on one side only |
| ovl_34 (config) | 53 | one jump table (parity 4, `func_801EF50C`). 4 functions are byte-identical to ovl_39 ones (0x801EFC20 = 0x801F7FD4, 0x801F02CC/0x801F0380/0x801F043C = 0x801F8C34/0x801F8CE8/0x801F8BD4), but in a different order, so they are shared code, not a shared object |
| ovl_36 (card ranks) | 43 | no jump tables; the copies 0x801F23DC/0x801F2548 are a function and its own callee |
| ovl_37 (items) | 47 | no jump tables, no candidate |
| ovl_38 (status) | 24 | no jump tables; the data-allowed cuts at 0x801EFAF8/0x801EFB08 would only split off the last 2 functions, which the first calls |
| ovl_39 (save / load) | 187 | two jump tables, both parity 4. It holds no library code: no PsyQ signature matches, and the libcard calls go to main's `_card_*`. The memory-card wrappers 0x801FA0C8-0x801FAF74 (all the `_card_*` callers, the "bu00:" strings, the last .data/.bss items) could be a file of their own. The data order allows a cut anywhere in 0x801F94D0-0x801FA21C, but 34+ calls cross each position and nothing else marks one, so it isn't split |
| ovl_3a (name entry) | 20 | one jump table, parity 4 |
| ovl_3b (party select) | 20 | no candidate |
| ovl_3c | 90 | the screen-module copies (0x801F4C68.. / 0x801F60A8.., more at 0x801F832C..) look like separate files, but the rodata tables are ordered by user 0x801F4B48, 0x801F5F88, 0x801F7770, 0x801F51B8, 0x801F6714, interleaving the copies, and the data/bss order forbids nearly every cut: one TU |
| ovl_3e | 21 | no jump tables; the copies (0x801F66AC/0x801F66F4, 0x801F689C/0x801F68D8) are adjacent |

## What was not split, and why

- **`.data` stays one asm file per binary.** Only one C file defines data (ovl_0d's
  `D_800B365C`, given a `.data` subsegment of its own). Otherwise a data split would only move
  `.s` files, so the data ranges above are evidence, not subsegments.
- **Cuts placed by call clusters only.** ovl_14's first cut (0x800A7578) and the start of its
  opening_scenes.c are positioned by call clusters alone. In ovl_15, 0x800A7378-0x800A7ABC could be
  a file of its own (the data allows a cut before 0x800A7ABC), but nothing else marks it.
- **btl_mesh.c (ovl_0b 0x800C58E4-0x800C8BE0)** mixes two hand-written asm functions with C.
  CLAUDE.md notes 0x800C7730-0x800C8BE0 may use other compiler flags. It probably holds 3-4
  objects, but with no rodata or flag evidence for the cuts it stays one file.
- **Compiled C inside asm runs.** `func_80051274` and `func_80053384` (main, `jr ra; nop`) and
  `btlfx_drawSliceMesh` (ovl_0b, 0x1040 bytes) sit between hand-written asm functions. They may be
  objects of their own; they stay in the asm files.
- **Big single files with weak internal candidates** (ui.c, akao.c, event.c, msg.c, btlui.c,
  btl_cmd.c, tu_800B61A4.c): the data interleaves, or the only candidates are call-graph cuts,
  so no boundary was placed.
- **`static`.** Functions called only inside their file could be made `static`. A test
  (`func_80021938` in preload.c) still matches. It wasn't applied in general because it changes
  symbol binding, which matters for the port's link data and for overlays that reach main
  functions by address.

## Build and tool changes

- `config/slus_012.51.yaml`: `subalign: 4`, `ld_align_section_vram_end: false`,
  `ld_align_segment_vram_end: false` (as the overlays have), 81 C subsegments + 24 `.rodata`.
- `Makefile`: `TU_SPLIT := src/main $(foreach o,$(OVLS),src/ovl_$(o))` skips the `.align 3 → 2`
  rewrite for every binary (only the effect modules still get it). The 16 rodata padding
  `__asm__` statements are gone (the other overlays had none). `ccprobe` and `permute` still
  rewrite the alignment; it doesn't matter for single functions.
- Overlay yamls: `[0x0, rodata]` header word in all but ovl_64; C and `.rodata` subsegments
  for the files above; ovl_0d's `[0xC65C, .data, tm_main]`.
- `tools/resplit.py`: (1) INCLUDE lines that move to another file get that file's asm path;
  (2) a rodata symbol that a new subsegment boundary splits off an old INCLUDE_RODATA keeps
  its slot (it used to be dropped as "now emitted by C"); (3) an INCLUDE_RODATA line only
  travels with the item below it when both end up in the same file; (4) a new file that takes
  over the first item of an old file that disappeared gets that file's whole preamble (without
  this, ovl_0d's `D_800B365C` definition was silently lost), and the other new files get the
  `#include` lines of their binary's old files instead of splat's `#include "common.h"`. When a
  removed file's preamble held more than includes and can't be carried over, it prints a
  warning. Re-running it on the pre-split single files reproduces the committed split exactly.
- `tools/integrate.py`: the default target is now `src/main` (a directory). Each function goes
  to whichever C file of the binary has its `INCLUDE_ASM`. `--into` takes a directory or a file.
- Unchanged, already glob `src/<bin>/*.c`: `progress.py`, `rename.py`, `void_returns.py`,
  `arg_check.py`, `fxmod_void_returns.py` (all still report 0 / the same totals).

## For the ff9-ds port

The port globs `src/<bin>/*.c` (`src_of` in its Makefile), so it picks up the new files. These
need updating there:

- `config/patches.txt` line 177 names `src/ovl_65/ovl_65.c`. Its pattern
  (`DrawOTagEnv(cur->unk70, &cur->draw);`, ×1) is now in `src/ovl_65/gameover.c`. No other
  port file names a file of ovl_0d/14/15/33/64, whose `ovl_XX.c` files are gone. The single-TU
  overlays keep `ovl_XX.c`.
- `config/patches.txt` names files that no longer exist (`src/main/main.c`,
  `src/ovl_0a/ovl_0a.c`, `src/ovl_0b/ovl_0b{,_2,_3,_o1}.c`, `src/ovl_0c/ovl_0c.c`). Where each
  pattern is now (line numbers of patches.txt as of 2026-10-24; a pattern found in several files lists
  each with its count):

| line | old file | now in |
|---|---|---|
| 8 | main.c | main.c (×1) |
| 9 | main.c | main.c (×1) |
| 10 | main.c | evt_main.c (×1) |
| 12 | ovl_0a.c | fld_main.c (×1) |
| 14 | main.c | cd.c (×1) |
| 15 | main.c | preload.c (×2) |
| 17 | ovl_0b.c | btl_update.c (×1) |
| 20 | ovl_0b_2.c | btlfx_pool.c (×1) |
| 21 | ovl_0b_2.c | btlfx_pool.c (×1) |
| 22 | ovl_0b_2.c | btlfx_script.c (×1) |
| 23 | ovl_0b_2.c | btlfx_script.c (×1) |
| 24 | ovl_0b_2.c | btlfx_script.c (×1) |
| 27 | ovl_0b_2.c | btlfx_heap.c (×1) |
| 28 | ovl_0b_2.c | btlfx_heap.c (×1) |
| 31 | ovl_0b_2.c | btlfx_heap.c (×6) |
| 32 | ovl_0b_2.c | btlfx_heap.c (×1) |
| 33 | ovl_0b_2.c | btlfx_heap.c (×1) |
| 35 | ovl_0b_2.c | btlfx.c (×1) |
| 37 | ovl_0b_2.c | btlfx_heap.c (×1) |
| 38 | ovl_0b_2.c | btlfx_heap.c (×1) |
| 40 | ovl_0b_2.c | btlfx_pool.c (×1) |
| 41 | ovl_0b_2.c | btlfx_pool.c (×1) |
| 42 | ovl_0b_2.c | btlfx_heap.c (×1) |
| 45 | ovl_0b_2.c | btlfx_op.c (×1) |
| 48 | ovl_0b_2.c | hi_vertex.c (×1) |
| 49 | ovl_0b_2.c | hi_vertex.c (×1) |
| 52 | ovl_0b_2.c | hi_model.c (×1) |
| 53 | ovl_0b_2.c | hi_model.c (×1) |
| 54 | ovl_0b_2.c | hi_model.c (×1) |
| 55 | ovl_0b_2.c | hi_model.c (×1) |
| 60 | ovl_0b_2.c | btlfx_op.c (×1) |
| 70 | main.c | evt_object.c (×2) |
| 74 | ovl_0a.c | tu_800B61A4.c (×1) |
| 75 | ovl_0b_3.c | btl_model.c (×1) |
| 83 | ovl_0b_2.c | btlfx_heap.c (×16) |
| 84 | ovl_0b_2.c | btlfx_heap.c (×5) |
| 87 | ovl_0b_o1.c | btl_cmd.c (×1), btlcam_o1.c (×1), btlfx_op.c (×2) — check counts |
| 88 | ovl_0b_2.c | btl_cmd.c (×1), btlcam_o1.c (×1), btlfx_op.c (×2) — check counts |
| 89 | ovl_0b.c | btl_cmd.c (×1), btlcam_o1.c (×1), btlfx_op.c (×2) — check counts |
| 90 | ovl_0b.c | btl_init.c (×2), btl_popup.c (×1), btl_unit.c (×2) — check counts |
| 91 | ovl_0b_3.c | btl_init.c (×2), btl_popup.c (×1), btl_unit.c (×2) — check counts |
| 94 | ovl_0b_2.c | hi_model.c (×4) |
| 96 | main.c | akao_voice.c (×1) |
| 97 | main.c | akao_voice.c (×1) |
| 98 | main.c | akao_voice.c (×1) |
| 102 | ovl_0a.c | fld_movie.c (×3) |
| 111 | ovl_0a.c | fld_movie.c (×1) |
| 112 | ovl_0a.c | fld_movie.c (×3) |
| 115 | main.c | event.c (×7) |
| 118 | main.c | tu_80021640.c (×1) |
| 119 | main.c | tu_80021640.c (×1) |
| 127 | ovl_0a.c | tu_800B0124.c (×1) |
| 128 | ovl_0a.c | tu_800B0124.c (×1) |
| 136 | main.c | main.c (×1) |
| 140 | ovl_0b_2.c | btlui.c (×1) |
| 146 | ovl_0b.c | btl_attr.c (×11), btl_init.c (×3) — check counts |
| 147 | ovl_0b.c | btl_status.c (×2), btlfx_op.c (×7) — check counts |
| 148 | ovl_0b.c | btl_status.c (×1) |
| 149 | ovl_0b_2.c | btl_status.c (×2), btlfx_op.c (×7) — check counts |
| 150 | ovl_0b_2.c | hi_model.c (×4) |
| 151 | ovl_0b_2.c | hi_model.c (×1) |
| 152 | ovl_0b_3.c | btlseq.c (×6) |
| 153 | ovl_0b_3.c | btlseq.c (×1) |
| 157 | ovl_0b.c | btl_main.c (×1) |
| 161 | ovl_0b.c | btl_status.c (×1) |
| 162 | ovl_0b.c | btl_unit.c (×1) |
| 163 | ovl_0b.c | btl_unit.c (×1) |
| 164 | ovl_0b.c | btl_unit.c (×1) |
| 168 | ovl_0b.c | btl_cmd.c (×2) |
| 169 | ovl_0b.c | btl_cmd.c (×1) |
| 173 | ovl_0b_2.c | btlui_frame.c (×1) |
| 175 | ovl_0b_2.c | btlfx.c (×1) |
| 182 | main.c | akao.c (×3) |
| 187 | main.c | event.c (×1) |
| 191 | ovl_0c.c | w_frame.c (×1) |
| 192 | ovl_0c.c | w_frame.c (×1) |

  Lines 87-91 and 146-149 match in several files both before and after the split, so their
  per-file counts need checking.
- The port Makefile's `akao_pitch` test fixture depends on `build/portified/src/main/main.c`;
  `akao_calcPitch` and its callers are now in `src/main/akao.c`.
- `tools/test_battle_pan.py` reads `build/portified/src/ovl_0b/ovl_0b_2.c`; those functions
  are now spread over `btlfx*.c`, `hi_*.c` and `btlui*.c`.
- `portify.py` strips MIPS padding statements. There are none left in the four split binaries.
- Removed `INCLUDE_RODATA(.., D_800A7000)` in ovl_0a/0b/0c (overlay header word, now an asm
  rodata object).
