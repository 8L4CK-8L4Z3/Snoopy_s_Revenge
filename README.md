# Snoopy's Revenge  (ASCII, C99)

A beige 90s PC boots in your terminal (ENSET BIOS + Arch Linux), then shows
the game menu on its CRT. Pick a game and the camera zooms into the screen:
the game then fills the whole terminal, still with the CRT look (phosphor glow,
scanlines, flicker, afterimages). Pause, quit or finish and it zooms back out. In SETTINGS you can choose
*windowed* play instead: the game then stays small, inside the PC's monitor.
Beat the last level and the credits roll (also in the menu: CREDITS).

## Build and run
    cd snoopy
    make            (or ./build.sh, or build.bat on Windows with MinGW gcc)
    ./snoopy        (--skip-intro goes straight to the menu)

See [docs/docs.md](docs/docs.md) for the full architecture, file format specs, API reference, and complete function index.

Use a **dark terminal theme with 256 colours** (Windows Terminal, macOS
Terminal/iTerm, any Linux terminal). The program asks for a 112x38 window (wide
enough for full-size board sprites and 2-to-4-player LAN races).
The board scales to the window, so everyone sees the same picture:

| window at least | board art       |
|-----------------|-----------------|
| 164 x 47        | 8x4 per cell    |
| 124 x 37        | 6x3 per cell    |
| 84 x 27         | 4x2 per cell    |
| 44 x 17         | 2x1 (compact)   |

## Menu
Main menu: PLAY (new game, endless mode once unlocked, load game, level password, import level, multiplayer LAN),
EDITOR & SHARE (level editor, export pack, import level), RECORDS & RULES (high scores, best times,
how to play, credits), SETTINGS (colour palette / phosphor / colour-blind / light theme, display mode, sound,
difficulty, reset hints), QUIT. Numbers, WASD/arrows+ENTER, ESC (back) work; letter keys work in upper or lower case.

## Controls
WASD (or the arrows) walk (and navigate menus) - SPACE (or B) breaks the block you face without
interrupting held movement on Kitty-protocol terminals and Windows - H shows, pages, or hides the
hint bar (A/D, arrows, N, or Tab flip hint pages) - M sound on/off - CTRL+S quick-save (keyboard mode) - P pause menu (resume, save
game, difficulty, sound, colour, quit) - C change colour theme - ESC menu. On-screen key hints automatically adapt to whichever device
(keyboard or controller) you used last.

## Controller
A game controller (Xbox-style layout) works everywhere in the game, menus included. It is
turned into the same keys as the keyboard, so keyboard and controller can be mixed.

| controller | does |
|---|---|
| D-pad or left stick | walk / move in menus (hold to repeat) |
| A | break a block / select |
| B | back / open the menu (answers NO in a question) |
| X or BACK | show or hide the hint bar |
| Y | sound on/off |
| START | pause |

In a question box ("QUIT TO THE MENU?") A answers yes and B answers no.
Saving, passwords, and score names automatically show an on-screen letter picker when using a
controller (D-pad/stick + A), and switch to a compact direct-typing box as soon as any keyboard key is pressed.
- **Windows:** XInput (Xbox 360/One/Series pads and anything that works as one), up to 4 pads,
  the first one found is used. Loaded when the game starts, so `build.bat` is unchanged.
- **Linux:** the joystick device `/dev/input/js0` (set `SNOOPY_JOYSTICK=/dev/input/js1` to use
  another one). Button numbers follow the Xbox layout (PlayStation pads work as well:
  cross = A, circle = B, triangle = X, square = Y, OPTIONS = START). A pad plugged in later is
  found by itself within 2 seconds.
- **macOS:** no controller support (its controller API needs Objective-C); the keyboard works.
- The controller is read even when the terminal window is not in front, like on a console.
- Code: `src/plat/pad.c` (called by `plat_key` when the keyboard has nothing).

## Hints pop-up
When a level has something you have not met yet (a new block, a new danger, or a
twist such as fog or reversed controls), a centred pop-up opens at the start of
the level (can be toggled in SETTINGS). It lists **only the new things**, each
with its picture and a short explanation, and closes automatically after 10
seconds (or on ENTER/SPACE/ESC). `H` opens or hides it at any time; `N` / Tab /
arrows flip pages.
- Remembered hints are stored in `userdata/hints_seen.txt` (resettable in SETTINGS).
  Several pieces of one family (teleporters A/B/C, lasers, patrols) count as one hint.
- The texts are in `src/core/hints.c`; the drawing is `render_hints` in `src/ui/render.c`.

## Sound
Simple sound effects, no music: break, push, bird rescued, item, teleporter, hit, death,
level won, game over, and menu ticks. Switch them off with `M` in the game or in
SETTINGS (saved). The sounds are the WAV files in `sounds/`, played with what the
system already has, so there is nothing to install or link:
- Windows: built-in winmm `PlaySound`. macOS: `afplay`. Linux: the first of `paplay`,
  `pw-play`, `aplay`, `play` found on the PATH.
- With no player (or no `sounds/` folder) the game is silent, except that the terminal
  bell rings for the main events, as in the old version.
- `python3 ../tools/make_sounds.py` (from `snoopy/`) regenerates the files; edit the recipes in it, or just
  replace a WAV with your own (same name).

## Share a level with a friend
In the level editor press `E` (it checks solvability with the built-in solver and warns if a level
cannot be completed). The game writes `shared/<PASSWORD>.snoopy` (a normal level file) and shows
a one-line **code** (`SNP1-...`, 50 to 250 characters, with a checksum so a damaged copy is detected).
You can also paste a `SNP1-...` code directly into the editor with `I`, or bundle up to 8 levels
into a `SNPK1-...` pack code via `EDITOR & SHARE > EXPORT PACK`. It also asks the terminal to copy
the code to the clipboard (many terminals allow it; some ignore it silently, then use the file or select the code).
Send the file or the code to your friend. They choose PLAY > IMPORT LEVEL and paste the
code, or type the file name (files are looked for as typed, then in `shared/`).
Then they pick PLAY IT NOW (one try, nothing saved or scored) or ADD TO THE GAME (it
becomes the last level; if its password is already used, a number is added to it).
Everything that comes from outside is checked like a level made in the editor
(1 Snoopy, 4 birds, <= 2 balls, sane modifiers...), so a broken code cannot break the game.

## Rules as implemented
- 4 birds per level, 120 s per level (the frame around the board is the clock:
  60 segments of 2 s), 3 lives. Time out or a ball/trap touch = lose a life.
- Score of a level = seconds left x 100; scores add up. Top 10 in `scores.txt`.
- Balls move diagonally at a fixed speed, bounce only on the walls of the board
  and pass through everything. Up to 2 balls.
- Block codes (digits in the level files):
  0 empty - 1 breakable - 2 arrow block (pushed once, slides until an obstacle)
  - 3 trap (deadly) - 4 indestructible - 5 appears/disappears every 2 s
  - 6 crate (moves one cell, once per direction, never out of the board)
  - 7 Snoopy - 8 ball - 9 bird.
- Save files (`<name>.sav`, text) hold Snoopy, balls, all remaining blocks and
  birds, time left, lives and score.

Interpretation notes (easy to change): code 4 "bloc invincible" is an
indestructible wall; the arrow block slides in the direction it is pushed.

## Levels
`levels/levelN.txt`: line 1 = password, line 2 = title, then 10 lines of 20
digits. `#` lines are comments. Add `level11.txt` and it is part of the game.
The 10 shipped levels form a learning curve: each one introduces one mechanic
and keeps all the previous ones. A solver confirmed every level is winnable
and that each mechanic is really needed. Difficulty rises through deeper
combinations (guarded gates, a second ball from level 7, a fortress at 10);
the solution lengths (50 to 100 moves) are only a rough guide.
Levels 11-26 add the second wave of mechanics below. Honest note: the solver
proves they can be finished with the puzzle rules only (it ignores balls, patrols,
lasers and the clock), so how fair the hazards feel is not machine-checked.
Solutions are 45-100 moves; 17 and 22 are the shortest.

| level | password   | title          | new in this level |
|-------|------------|----------------|-------------------|
| 1  | WOODSTOCK  | Warm Up        | walls, birds, 1 bouncing ball |
| 2  | LUCY       | Break Time     | breakable blocks |
| 3  | LINUS      | Crate Escape   | pushable crates |
| 4  | SCHROEDER  | Ice Slide      | sliding arrow blocks |
| 5  | PEPPERMINT | Danger Zone    | traps |
| 6  | BEAGLE     | Now You See Me | blinking blocks |
| 7  | MARCIE     | Double Trouble | 2 balls, guarded gates |
| 8  | SALLY      | Chain Reaction | chained mechanics |
| 9  | FRANKLIN   | Locked Doors   | every mechanic behind locked doors |
| 10 | CHARLIE    | The Fortress   | start inside a fortress |
| 11 | # Level 11: Tough Love   | SHERMY | tough blocks (2 hits) |
| 12 | # Level 12: Watch Your Step   | PIGPEN | pits (fill with a block), thin-floor edges |
| 13 | # Level 13: Lock and Key   | RERUN | keys and locks |
| 14 | # Level 14: Pressure   | FRIEDA | pressure plates and doors |
| 15 | # Level 15: Slippery Slope   | VIOLET | ice floor (no steering) |
| 16 | # Level 16: Thin Floor   | EUDORA | crumbling floor |
| 17 | # Level 17: Beam Me Up   | SPIKE | teleporters |
| 18 | # Level 18: Bounce House   | OLAF | iron (solid) balls |
| 19 | # Level 19: Red Baron   | ANDY | patrolling Red Baron |
| 20 | # Level 20: Laser Tag   | MOLLY | lasers with a warning |
| 21 | # Level 21: Hide and Seek   | TRUFFLES | wild bird hopping between nests |
| 22 | # Level 22: Risky Business   | ROY | power-ups guarded by traps and lasers |
| 23 | # Level 23: Lights Out   | LILA | FOG (@fog 3) |
| 24 | # Level 24: Speed Run   | RAYMOND | speed run (@time, faster threats) |
| 25 | # Level 25: Upside Down   | PATTY | reversed controls |
| 26 | # Level 26: Snoopy's Revenge   | SNOOPY | everything, fog 4 |

C cycles the colour theme: full colour palette (default), green, amber, white
phosphor, colour-blind, and light theme. Bigger terminals get richer sprites, bevelled blocks, a walking
Snoopy and side decorations.

## New mechanics (levels 11+)
Level file extras: after the title, optional lines `@fog N` (sight radius),
`@time S`, `@ballspeed MS`, `@blink MS`, `@patrol MS`, `@reverse 1`.
Letters in the grid: `a` tough block - `f` crumbling floor - `p` pit - `i` ice -
`k` key - `l` lock - `w` plate - `d` door - `e` inverse door - `A B C` teleporter
pairs - `s` iron ball - `j` / `q` patrol left-right / up-down - `U R D L` laser
emitters - `m` + `n` wild bird and its other spot - `c` clock (+20 s) - `H` heart
(+1 life, max 5) - `S` shield (absorbs one hit). Power-ups are meant to be hard
and risky to reach (trap rings, laser lanes, one-way floors); the levels place them so.
Checks: 1 Snoopy, 4 birds (9 + m), <=2 balls, <=2 iron balls, <=4 patrols, each
teleporter letter exactly twice, locks <= keys, doors need plates.

## Settings (main menu, saved in settings.txt)
- COLOUR: colour theme used at start (palette, green, amber, white, colour-blind, light theme).
- DISPLAY: FULL SCREEN (zoom in, whole terminal) or WINDOWED (small, in the monitor).
- SOUND: ON or OFF.
- DIFFICULTY: NORMAL or EASY (40% slower balls, patrols & blinking blocks for speed levels).
- HINTS: reset remembered hints so tutorials show again.

## Endless Mode & Debug Menu
- **Endless Mode:** Unlocked automatically when the end-of-game winner animation starts (after beating level 26), or toggled from the Debug Menu. Generates infinite, solver-verified levels with increasing difficulty and saves your best wave/score in `endless.txt`.
- **Debug Menu:** Enter `hakuna matata` in `PLAY > LEVEL PASSWORD` to unlock `NO-HIT MODE` (invincibility), `WIN KEY K`, `ENDLESS` unlock toggle, `WIN BASE GAME`, `WINNER ANIMATION`, and `JUMP TO LEVEL` (plus in-game Pause Menu cheats).

## Level editor (EDITOR & SHARE menu)
Draws with the real sprites. ARROWS move, `0`-`9` place a block, `P` or TAB opens
the palette (BLOCKS / PUZZLE / THREATS / BIRDS & ITEMS, with a preview and help
text), `M` edits the level modifiers (fog, time, speeds, reversed controls), SPACE repeats
the brush, X erases, `T` test-plays the level, `E` shares it (checks solvability first),
`I` imports a `SNP1-` code or `shared/` file into the editor, `S` saves (password + title,
written to `levels/levelN.txt`), `L` loads a level to edit, `N` starts a new one, ESC leaves.
A level needs 1 Snoopy, 4 birds, at most 2 balls.

## Tools (../tools/)
Run from inside `snoopy/`:
    make check      A* solver (../tools/solve.c) on the real src/core/game.c rules:
                    proves each level winnable; options --path --ablate --grab
    make test       unit checks: the rules (../tools/test_rules.c, 251) and sharing,
                    scores, hints, endless, save, settings & 2-4P LAN (../tools/test_extra.c, 860)
    make clean      removes object files and binaries (keeps userdata/)
    make distclean  clean plus generated game state (userdata/ and shared/)
Run `make check` after editing a level. It ignores balls, patrols, lasers and the clock.
`python3 tools/generator/newlevels.py [--tune]` regenerates levels 11-26.
`tools/generator/` holds the scripts that produced the shipped levels (not needed to play).

## Source map (src/)
| layer / module | role |
|----------------|------|
| `src/main.c` | entry point (`--skip-intro`, boot, menu, shutdown) |
| `src/core/` | pure rules & data (`game`, `level`, `cells`, `solver`, `endless`, `hints`, `share`, `scores`, `save`, `settings`) |
| `src/ui/`   | CRT rendering & screens (`canvas`, `crt`, `sprites`, `room`, `ui`, `render`, `intro`, `menu`, `picker`, `editor`, `session`) |
| `src/plat/` | OS drivers (`platform`, `pad`, `sfx`, `net` for 2-to-4-player LAN race) |
| `userdata/` | runtime saves, scores, best times, endless record, settings, seen hints |

Scores: a player name is kept once; a new score **replaces** the old one of the same
name (names are not case sensitive). To keep the higher one instead, set
`SCORES_KEEP_BEST` to 1 in `src/core/scores.h`.

Tweak balance (times, lives, speeds) at the top of `src/core/game.h`; edit the
credits at the top of `src/ui/intro.c`.
