# runaway-recomp

Native, touch-friendly rebuilds of Pendulo Studios' three *Runaway* adventure games, with a built-in hint notebook, made from **your own**
installed copy of each game. Windows, and Steam Deck through Proton.

| Game | How it is rebuilt | Build time | State |
|---|---|---|---|
| Runaway: A Road Adventure | decompiled with Ghidra on your PC, then recompiled | about 20 minutes the first time | finished end to end; touch works on the Steam Deck |
| Runaway 2: The Dream of the Turtle | static translation of the program | a few minutes | finished end to end on PC; starts on the Steam Deck |
| Runaway 3: A Twist of Fate | static translation of the program | a few minutes | trial version: unexplained block in chapter 4 (pool); stays on a white screen on the Steam Deck |

## Screenshots

The builder, with the three games:

![The Runaway Builder showing the three games, all built](docs/images/builder.jpg)

Touch controls (Runaway 1): hold a finger on an object to choose an action, or tap the eye to see everything you can act on.

| Hold on an object | The eye button |
|---|---|
| ![Action labels above an object held with a finger](docs/images/touch-actions.jpg) | ![Markers on every usable object of a scene](docs/images/touch-highlight.jpg) |

The hint notebook: it knows where you are and helps in three steps, from a nudge to the full solution (texts in French for now).

![The hint notebook open beside the scene](docs/images/hint-notebook.jpg)

## Use

1. Install the games (GOG releases; developed and tested with the French ones).
2. Run `start.bat`. A local web page opens: point it at each game folder and click build, then install.

Nothing is installed on the system. The builder downloads what it needs (Python, Java, Ghidra, the Microsoft C++ compiler, a DirectX
library) from their official sites into its own folder, under their respective licences; about 15 GB of free space is recommended.

## RecompLauncher

`recomplauncher.json` lets [RecompLauncher](https://recomplauncher.com) set up and start the games: you point it at your installed folders and accept
the Microsoft compiler licence. It builds from a copy of each game kept in its `recompdata` folder (about 15 GB for the tools, plus 5 to 8 GB per
game); your own install is only read. Pushing a `v*` tag publishes the release zip (`tools/release.py`). Not tried with the launcher itself, on a fresh PC
or under Proton.

## Steam Deck

Build on the Windows PC, then send the result to the Deck: at the end of the builder, give the Deck's address and SSH key or password
(SSH must be enabled on the Deck), or copy to a USB drive. On the Deck, add the `*_native.exe` as a non-Steam game, force Proton, and play in
Game Mode (that is where touch works). Building on the Deck itself has never been tried.

## What is in this repository

No game program, data, video or decompiled listing: those are read from your installed copy when you build (the game artwork in the
screenshots above belongs to its owners). The one exception is
`fixes/`, the publisher's own data fix for a crash in chapter 6 of the French Runaway 2, applied by the builder to that exact broken file.

| Folder | Content |
|---|---|
| `app/`, `games/`, `start.bat` | the builder |
| `ghidra/`, `gen/`, `native/`, `seed/`, `src/` | Runaway 1 (and the shared Ghidra route): export scripts, generators, hand-written replacements, touch layer, address tables |
| `lift/`, `r3/` | Runaway 2 and 3: translators and runtime |
| `carnet/`, `astuces/` | the hint notebook and its texts |
| `tools/`, `docs/` | development and test tools, notes (partly in French, some describe earlier stages) |

## Legal

Unofficial fan project, not affiliated with or endorsed by Pendulo Studios or the publishers. *Runaway* and its content belong to their owners.
You need to own the games. The licence in `LICENSE` covers this project's own code and texts, not anything belonging to the games.
