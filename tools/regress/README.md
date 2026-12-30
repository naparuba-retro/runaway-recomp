# Regression run: the port against the recording of the original

Goal: the same inputs, the same time axis, and the screen, the state and the pointer compared with what the original game did,
from the new game (the narration of room 2010) to the start of chapter 2.

## What is replayed
- `recordings/chapitre1/state.jsonl.gz` holds, every 40 ms, the pointer position and buttons of the player, the game's variables
  (room, hero, camera, held item, cursor, inventory, story flags). `make_timeline.py` turns the pointer part into `build/timeline.txt`
  (`ms x y left right`, ms counted from the start of the narration, recording time 22.1 s).
- The port is started with `--newgame --timeline ...`. It injects those events as real SDL mouse events **in real time**, so the same
  code paths run as for a player: hover cursor, left click with the verb under the pointer, right click cycling the verbs (rules read
  from FUN_00433740 / FUN_00411d..), clicks eaten by speech, inventory screen, options.
- Nothing is skipped: speech, videos, music and effects play as for a player (no audio track exists in the recording, so sound is only
  logged, not compared).

## What is recorded
- `build/run_state.jsonl`: every 40 ms the same fields as the recording (room, hero x/y/heading/frame/scale, camera, cursor, held,
  inventory, flags), plus the subtitle and `ev` lines for every voice clip / music / effect started.
- `build/run.mp4`: the window at 5 frames per second (`--capture`).

## Commands
```
python -I tools/regress/run.py            # about 25 minutes, up to the start of chapter 2 (do not touch the mouse meanwhile)
python -I tools/regress/run.py 300        # only the first 300 s
python -I tools/regress/compare.py        # writes docs/COMPARISON.md and build/compare/diff_*.png
```
The port must be built first (`python -I gen/build_and_prune.py`). `ffmpeg` must be on the PATH.

## Reading the result
`docs/COMPARISON.md`: screen similarity (mean error of 128x96 grey frames, original `screen.mp4` against `run.mp4`), room timeline,
hero position/heading, pointer picture, inventory, story flags, per minute, and the six 30 s stretches that differ most with a
side-by-side picture.
A divergence early in the run cascades (a different action leads to a different state later); the per-minute table shows where the
first one happens.

## Jumping to a scene (no need to replay what is already right)
`python -I tools/regress/watch.py --from 530` runs the first 530 s of game time on a virtual clock (`--ffwd`, a few seconds: no drawing, no waiting),
then continues in real time with pictures and stops at the first divergence after that point (state is compared from the start, pictures from 530 s).
Use it while working on one scene; run the whole thing (`watch.py`, then `run.py` + `compare.py`) once before each commit as the non-regression test.
Related: `--fast` (virtual clock for the whole run, no pictures: `tools/regress/fit_phase.py` uses it), `build/timeline.txt.pauses` (periods where the recorded original was
paused, e.g. the alt-tab at 408-416 s).
