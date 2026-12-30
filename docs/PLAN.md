# Plan to reach "iso" between the new game and the start of chapter 2

Based on what was measured and read so far (`docs/STATUS.md`, `docs/COMPARISON.md`). Each step names the code to read in the
original (decomp.c, function names are the Ghidra ones), what to change in the port, how it is checked, and when it is done.
Rule for every step: read the original first, change the port second, run the check, commit.

Order matters: an early difference cascades, so the run is fixed from the beginning to the end.

## Step 0 - make the test able to see what it must see (DONE 2026-11-30, except the resync mode which is moved to step 6)
Why: two of the differences found cannot be seen by the current metrics.
- Pointer: compute "pointer visible" from the picture (the cursor sprite sheet is known: Resource.000 entries 112-117, 60x60 cells;
  template-match around the recorded mouse position in both videos) instead of the cursor index, which counts "0" as "none" while the
  port draws a crosshair for it.
- Subtitles: extract the intervals where a subtitle is on screen (bottom band, threshold on bright pixels, done once by hand in this
  session: original lines at 1.8-2.6, 2.8-6.8, 7.8-9.2 s ...) for both videos, and print them line by line with the difference of start
  and of duration. This is the tool for steps 3 and 4.
- Flags: print, for the first frame, the list of bytes of 0x9d4400-ff that differ (address, original value, port value). Used by step 5.
- Optional "resync" mode: restart the recorded clock of each segment when the port enters the same room as the original did, so that a
  late room does not make every later click land on the wrong thing. Needed to judge steps 6-8 independently of step 3.
Done when: `compare.py` reports pointer visibility, a subtitle table and the flag differences.

## Step 1 - no pointer, no top bar in cutscenes (DONE 2026-11-30, to be confirmed by the next full run)
Read: DAT_00892714 is 1 during the cutscene functions (FUN_0043e160 intro, chapter intros 38079-38967, FUN_0044fa50 title) and 0 after.
Checked on frames of the recording at 25 s, 393 s, 510 s, 1477 s: no pointer, no bar, whatever the mouse does.
Change: `g_cutscene` in game_test.c set when `start_cb`, `enter_cb` or a chained room function starts a job, cleared when the chain
ends (step_cb, where `g_chain = 0`). frontend_sdl.c: skip `draw_cursor`, `draw_topicons`, the top-bar clicks and the right click while
it is set.
Unknown to settle on the recording: whether the pointer shows during a script spoken by the hero inside a playable room (look at
the frames with a subtitle in room 2021 and compare).
Done when: pointer visibility agrees in 100 % of the seconds of the first 9 minutes.

## Step 2 - lips (DONE 2026-11-30: the game's own recorded mouth shapes)
Result: the original does not build the shapes from the text when RESOURCE.004 is present (DAT_006db2c0 = 1 at init, FUN_00590140 opens it): FUN_00413650 reads, for the voice clip number, the shapes recorded for it (index of 6000 {offset, size}, then one shape per tick). The port loads that file, calls FUN_00413650 when a line starts, runs the real FUN_0043d280 each tick (DAT_00892720 = 2) and a shim of FUN_00416e00 (the decompiler lost its return value). Checked on frames: same shapes as the original, timing follows step 3.

Original notes: FUN_00413720 (builds the sequence of mouth shapes: one per character of the text, at DAT_00ac59e0 + line * 100, from the text in
DAT_005ffca0 + index * 0x141; with the voice mode DAT_00a35fa3 >= 2 the duration constants are not needed), its classifiers
FUN_00413210 / 00413290 / 00413380 / 00413470, FUN_00416e00 (next shape: DAT_00ac5b70[DAT_0095203e]), FUN_0043d280 (each tick picks the
shape through the tables at 0x5a66fc / 0x5a6710 / 0x5a6724 and sets DAT_005d4f91 and the redraw flag DAT_005d4f84), FUN_0043d460
(expressions, DAT_005d4f90), FUN_0043cef0 which already draws with DAT_005d4f91 in our shim.
Change: the say shim (FUN_00414110 / FUN_004139b0 in game_test.c) puts the text where the original expects it and calls the real
FUN_00413720; drop the stand-in `FUN_0043d280 { DAT_005ffbe0 = 0; }` and give the real one the counters it needs (DAT_00a0dbb6 /
DAT_00a83c14 advance one per game tick while our speech sequencer is playing the line).
Also check the other speakers (Gina, Dr, etc.): they use the same mechanism in playable rooms.
Done when: crops of Brian's mouth over a line show the same shapes as the original (the comparison done by hand this session, 6 frames
per line, becomes a script).

## Step 3 - timing of a spoken line (PARTLY DONE: timer, pacing of the narration; missing flashback lines found, see STATUS.md)
Measured: the original leaves the narration at 307.6 s, the port at 435.6 s; lines differ from the first one (original 0.8 s then
4.0 s, port 5.0 s then 6.0 s).
Read: FUN_00414110 (the line set-up: duration constants DAT_005c32d1 / DAT_005c32d2 from the text length, the floats lost by the
decompiler are in the executable: _DAT_005a6668, _DAT_005a6660), FUN_00413720 (the part with `DAT_00a35fa3 < 2`), FUN_00412000 (per tick
progress: when a line ends, the 0xf-tick tail after a skip DAT_005c32d1 = 0xf), FUN_0043d830 / 0043d860 / 0043d8e0 (the waiting
loops of the intro), FUN_004397b0 (what ends a line).
Questions to answer from the code, not by guessing: does a line last as long as the voice, as long as the text (characters x rate), or
the longer of the two; what is the pause between two lines; what does a click do exactly (ends the voice, shortens the text, adds the
0xf ticks).
Change: our speech sequencer (`sq_frame`, `set_subtitle_for`, `fe_speech_busy` in frontend_sdl.c) follows that rule.
Done when: the subtitle table of step 0 agrees within 0.2 s for every line of room 2010, with the recorded clicks replayed.

## Step 4 - the entry cutscene of room 2020 (+29 s) and the chapter page (+7 s)
Same tools as step 3, per segment: the videos (frame counts of each Bink file against the time they stay on screen), the waits written
as `DAT_00a35fa4` loops, the title sequence. Compare segment by segment with the table of step 0 and the room timeline.
Done when: the hero is under control at 558.5 s (recording time) +- 1 s and room 2080 is entered within 1 s of the original.

## Step 5 - starting state (inventory, flags)
Measured: the port holds items in minutes 2-4 of the intro where the original has none; story flags differ from the first frame.
Read: the chapter start (`g_chapter_start[1]`, FUN_0040f0d0 and the other chapter init functions), the new-game path of the main loop
(the call order the original uses), the flag bytes listed by step 0.
Change: run the original's initialisation in its order and at its time (the starting items arrive when the game proper starts, not
when the narration does); no direct memory poking left in `newgame_job` that the original does not do.
Done when: inventory and the flags 0x9d4420-ff agree in every second of the first 9 minutes.

## Step 6 - the first playable rooms (2020, 2021, 2080)
Re-measure with the resync mode of step 0. Candidates already known: clicks swallowed by speech (done), verbs and right click (done
in iso mode), hero routes and turns (done), held-item clicks (done); open: clicks queued during a hero gesture (FUN_00433740: DAT_008fe9e1
and DAT_00a8596e defer the click instead of dropping it), the hover verb table when an item is held, the exit arrows direction table.
Done when: per minute, hero position within 30 px >= 90 %, heading >= 90 %, inventory 100 %, pointer picture >= 95 %.

## Step 7 - the rest of chapter 1 (2060, 2022, 2023) and the start of chapter 2 (4000, 4010, 4060, 4050)
Run the whole window again after steps 1-6. Rooms 2022, 2023 and the chapter 2 introduction have never been compared: expect new
differences (new handlers, videos, the chapter 2 narration). Same method: first difference in the per-minute table, read the code,
fix, re-run.
Done when: the room timeline matches within 1 s from the start to room 4010 and the screen is within 6/255 for 90 % of the frames.

## Step 8 - make it a regression test
- `tools/regress/run.py` + `compare.py` stay as they are; add thresholds in compare.py (exit code != 0 below the "done" numbers of
  each step) and store the last accepted numbers in `docs/COMPARISON.md`.
- A short version (first 300 s, first 9 minutes) for quick checks after a change, the full 25 minutes before a release.
- Keep the recording and `state.jsonl.gz` in the repository (the lossless `screen.mp4`, 413 MB, stays local; `screen_small.mp4` is
  enough for a coarser check).
- Not covered and to add later if wanted: sound (no audio in the recording: a new recording with audio would allow an event-by-event
  comparison; until then the logged `ev` lines are reviewed by hand), the launcher (first 22 s), the keyboard.

## Open questions
- Whether the first click at 32 ms of the timeline is a real "skip" in the original (it falls on the first line, which lasted 0.8 s
  in the original).
- Whether any unknown randomness in the original (the mouth shapes use `_rand`, hero idle animations) needs a fixed seed to compare
  frames; the metrics must tolerate it (mouth region, tiny idle movements).
