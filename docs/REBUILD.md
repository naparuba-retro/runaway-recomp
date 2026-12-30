# Rebuilding the port from the game folder alone

Needs: the game folder as installed by GOG (Runaway.exe, binkw32.dll, data), Ghidra 12.1.3 + JDK 21 (paths are parameters of the script),
Visual Studio 2022 Build Tools (x86), Python 3 with `pefile` and `capstone`, git.

1. Ghidra (about 40 minutes, unattended), in a NEW empty work folder:
   `powershell -File tools\rebuild\ghidra_chain.ps1 -Exe "<game>\Runaway.exe" -Work C:\path\to\work`
   (import and analysis, C export, label functions from `seed/lab_addrs.txt`, parameter identification, hand signatures `ghidra/sigs.txt` + `ghidra/retint.txt`, global pointers).
2. `python -I tools/rebuild/rebuild.py --game "<game folder>" --ghidra C:\path\to\work\out` in a clone of this repository.
   It rebuilds `data/` and `build/`, runs `gen/gen_native.py` and `native/build_native.py`.
3. Copy `build/runaway_native.exe` and `build/native_game.dll` next to the game's own files (also on the Steam Deck; under Wine the touch layer and
   the screen scaling switch on by themselves).

What is regenerated and what is kept:
- Regenerated from the exe: the whole decompiled text (Ghidra), `funcs.c`, `types.h`, `fn/*.c`, the globals table.
- Kept as data in the repository:
  `seed/` = address and type tables (`extra.h`, `globals_overrides.txt`, `lab_addrs.txt`, `x87_types.json`, `state_functions.txt`, small lists) and
  `hand_fixes.json` (the functions corrected by hand in Ghidra's text, as a delta: positions to copy from the text Ghidra produces on the user's machine,
  plus the characters we wrote: `tools/rebuild/pidtext.py`). No decompiled file is needed any more.
- A Ghidra update can change its text; `pidtext.py apply` then refuses a correction that no longer fits instead of guessing.
