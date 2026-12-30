# Native recompilation mode

The game's own decompiled code (Ghidra, `data/pid/` = signatures committed by `ghidra/ExportDecompPid.java`) compiled to `build/native_game.dll`, run by the tiny
`build/runaway_native.exe` (no C runtime; linked at 0x400000 so the original image range is ours) against the real DirectDraw/Bink DLLs of the game folder.

Build: `python -I gen/gen_native.py` (generates `build/native_all.inc`), `python -I native/auto_fail.py` (functions that do not compile become logging stubs, list in
`native/failing.txt`), `python -I native/build_native.py`. Run `build/runaway_native.exe` (its folder does not matter; it sets the game folder itself).
Hand-written parts: `native/native_hand.c` (CRT/stdio mapping, silent fake DirectSound, gamma fades, Bink loops, file opener...), fixes of decompiler artifacts in
`gen/gen_native.py` (FIXUPS / FUNCFIX / GLOBALFIX, stack locals packed in one struct in Ghidra's order, float arguments as bits...).

## Differential tests against the original machine code
`NATIVE_DIFF=1` (set it for both gen_native and build_native): every "pure" function (no API/COM/file calls) gets a wrapper that, for its first 2 calls, runs the
recompiled version and then the original bytes (mapped from the exe, entered through a stub) from the same memory snapshot, and prints `same FUN_x` or `DIFF ...`
(bytes written, return value; timer-updated counters and function-pointer values are normalised).  Tools: `tools/experiments/errmap.py` (compile errors ->
functions), `mapaddr.py` (crash address -> function), `raw2png.py`/`raw32png.py` (the game's own screen dumps, see watcher in native_main.c).

State: logo video, menu, intro start run; ~40 functions verified identical, 1 width bug fixed; text rendering (intro text band) and the menu texts still wrong
(to be found with the diff tool on the text functions), sound is silent (fake DirectSound), sound functions FUN_00409070/409690/409b60/40a430/40a500 are stubs.

## Porting the code that still runs as original machine code (2026-12-12)
`native/original.txt` + the `__ftol()` functions + the sound module (0x409000-0x40bc00) still run from the exe's bytes. Their decompilation is the obstacle.
- **x87 (`__ftol()`)**: Ghidra drops the floating point computation that feeds each `__ftol()` because the C runtime takes its argument in ST0.
  `ghidra/ExportDecompX87.java` gives `__ftol` an ST0 parameter (custom storage), runs the parameter identification and re-decompiles the named functions:
  `analyzeHeadless <proj> runaway -process Runaway.exe -noanalysis -readOnly -scriptPath ghidra -postScript ExportDecompX87.java out.c FUN_x ...` (env `X87_NOFTOL=1` reproduces the old text).
  The result is pasted over the function in `data/pid/decomp.c` / `decomp_labs.c` (`data/` is not in git: `data/pid/decomp_x87.c` keeps the new texts, `x87_clean.txt` the list); the generator maps `__ftol(expr)` to `native_ftolv(expr)`.
  Still open: after a `__ftol()` Ghidra reads ST0 as `extraout_ST0` (the next value on the x87 stack; it does not model the pop): those functions (0040cf90, 0042e750, 0042f800, 00430cd0, 00436300, ...) need a hand fix.
- **Self test**: put the functions in `native/original.txt` (so both versions exist), write `build/x87test.inc` (see `native/native_selftest.c`) and run with `RUNAWAY_X87TEST=1`:
  prints `X87RESULT ... differ` for random arguments. 14 functions (the `(short,short)` coordinate mappers) pass 42000 calls with no difference and run natively now.
- **Inline `__ftol`** (`X87_INLINE=1` in ExportDecompX87.java): marking `__ftol` inline lets the decompiler see its `fistp` pop; the text then has `(longlong)ROUND(expr)` (`ROUND(x)` = x, `SQRT` = native_sqrt) and no `extraout_ST0`. Used for 12 more functions (`decomp_x87_inline.c`).
- **Gotchas found by the self test**: (1) Ghidra types the constants the exe reads with x87 loads as `undefined4` (an int): `gen_native.py` now retypes them via `data/pid/x87_types.json` (scan of fmul/fadd/... with absolute operands) to `float`/`double`. The first 14 ported functions had been tested with zeroed globals (vacuous); retested with seeded floats: all 26 identical (78000 calls). (2) `__fastcall` guesses by Ghidra are wrong for the coordinate mappers: they read their args from the stack (`esp+4`, `esp+8`), so the signature is `(short,short)` with the unused one kept. (3) These functions return only 16 bits in `ax`; the test compares the low 16.
- Still original (text exists, not verified, in `original.txt`): 0042e750, 00416e90, 0042f800, 00430cd0, 00436300, 00440f90. Not testable with random arguments (callbacks, drawing): verify by replaying chapters.
- 0042e750 is hand-written (native_hand.c: Ghidra lost the 2nd call's arguments and the float store); 00436300 and 00440f90 (colour tables) compared byte for byte with the original; 00416e90 (text): 46 calls identical in the diff build; 0042f800 (sprite blend): 38 of 44 calls identical, the other 6 differ only in 6 bytes at 0x67c03c-47 (scratch the original leaves behind); 00430cd0: scene screenshots within run-to-run noise.
- **Pitfall** in pasted Ghidra text: `(&DAT_x)[i]` and `&DAT_x + i` scale by the size of the global's type in globals.h (undefined4 for byte tables): patch them to `((unsigned char*)&DAT_x)[i]` / `(unsigned char*)&DAT_x + i` (the 0042f800 diff went 213062 -> 6 bytes).
- Diff test for a function with side effects: add it to `FORCE` in gen/gen_diff.py, remove it from original.txt, build with `NATIVE_DIFF=1` (gen and build), play, grep `DIFF`/`same` in build/play.log.
- 0042b8d0 (hit test with an ellipse through the CRT `pow(v, 2.0)`): `native_sq`; checked by moving the mouse over a grid in room 4050 on both builds: cursor type identical at the 116 common points. The only pow caller. The CRT pow itself (FUN_00592ba0/bc2) stays the exe's.
- 0040e050: the alpha table loop is `native_alpha_table()` in native_hand.c (x87 value kept at 80 bits, `__ftol` called at 0x592af8); 0040cf90/00413720 use `native_rnd`/`native_floor` for the "floor, compare with 0.5, ceil" idiom.
- **Stack-array group (2026-12-12)**: 24 functions ported (00420370 via `_chmod` hand version, 00439ce0, 0047e0f0, 0057b710 with its 20-byte table, and 20 scene functions) by generic text cleanups (tools/patchtxt.py): `FUN_00408e70(&stack0x..,` -> `native_vtmp`, `CONCAT22(&stack0x>>16, v)` and `CONCAT31(extraout_var, v)` -> zero-extended `v`. Verified only by the chapter 2 replay up to the safe (8 marks, same room/held/inventory as the earlier port run; the replay then hit the 25-minute timeout, not a failure).


## State of the originals (2026-12-13, updated)

No generated function calls the original machine code any more: `grep -c "native_orig_call(" build/native_all.inc` gives 0.
All real game functions are compiled from the decomp or hand-ported (sound module, Bink, clipped sprite 00434ed0, path step 0042e860 with its
x87 loop written out by hand). The names left in `native/failing.txt` are label fragments (jump targets inside compiled functions) and
the inside of the sound pump 0040a500. `native_orig_call` stays only for the NATIVE_DIFF harness (native_diff.c).
Nothing of this has been run yet: one big validation run is planned (see the memory notes).
