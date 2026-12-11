# Snoopy's Revenge — Technical Documentation

Comprehensive architecture, module reference, file formats, and developer guide for **Snoopy's Revenge** (ANSI/xterm-256 terminal C99 game).

---

## 1. Project Layout

The repository is split cleanly between the playable game (`snoopy/`) and development/offline tooling at the project root:

```text
.
├── README.md               # Quick-start user guide
├── docs.md                 # This technical documentation
├── tools/                  # Offline tools & test suites (not needed to run the game)
│   ├── solve.c             # CLI A* solvability checker (make check)
│   ├── test_rules.c        # 251 unit tests for core game rules (make test)
│   ├── test_extra.c        # 890+ unit tests for share, scores, hints, endless, save, settings & 2-4P LAN
│   ├── make_sounds.py      # Procedural WAV generator for snoopy/sounds/*.wav
│   ├── astar.py            # Offline Python A* prototype
│   ├── solver_path.py      # Offline Python BFS prototype
│   └── generator/          # Level-generation & tuning scripts for levels 1–26
└── snoopy/                 # Self-contained game directory
    ├── Makefile            # Primary build, test, check, and clean targets
    ├── build.sh            # Standalone POSIX build script
    ├── build.bat           # Standalone Windows (MinGW) build script
    ├── levels/             # Shipped levels (level1.txt .. level26.txt)
    ├── sounds/             # Retro WAV sound effects (14 files)
    ├── userdata/           # Runtime saves, scores, times, settings, seen hints (auto-created)
    └── src/
        ├── main.c          # Entry point (--skip-intro, boot, menu, shutdown)
        ├── core/           # Pure rules, data models, solver, persistence
        ├── plat/           # OS abstractions (terminal, gamepad, audio, TCP LAN)
        └── ui/             # Canvas diffing, CRT renderer, sprites, screens
```

---

## 2. Build, Run & Verification

All commands are run from inside `snoopy/`:

| Command | Description |
|---------|-------------|
| `make` / `make all` | Compiles `snoopy` (`snoopy.exe` with `-lws2_32` on Windows/MinGW, `-lm` on POSIX). |
| `make run` | Builds and launches `./snoopy`. |
| `./build.sh` / `build.bat` | One-shot build without `make` (Linux/macOS or MinGW Windows). |
| `./snoopy` | Runs the full 90s PC boot intro (ENSET BIOS + Arch Linux terminal) and game menu. |
| `./snoopy --skip-intro` | Skips directly to the main menu on the CRT monitor. |
| `make test` | Builds and runs `../tools/test_rules.c` (251 checks) and `../tools/test_extra.c` (900+ checks). |
| `make check` | Builds and runs `../tools/solve.c` (A* solver) to prove all shipped levels are winnable. |
| `make clean` | Removes build objects and binaries (`snoopy`, `../tools/*_bin`), preserving `userdata/`. |
| `make distclean` | Runs `clean` and also removes `userdata/` and `shared/`. |

---

## 3. Architecture & Layer Boundaries

The codebase is organized into three strict layers:

1. **`src/core/` (Pure Rules & Data):** Zero dependency on UI or rendering (`crt.h`, `canvas.h`, `ui.h`). Can be compiled and unit-tested standalone (`RULES`, `SOLVE`, and `EXTRA` link groups in `Makefile`).
2. **`src/plat/` (OS Drivers):** Encapsulates all `#ifdef _WIN32` / POSIX / Linux / macOS differences (raw terminal I/O, monotonic clock, directory creation, XInput / `/dev/input/js0` controller polling, WAV playback, and non-blocking TCP sockets).
3. **`src/ui/` (Presentation & Screens):** Double-buffered diffed terminal canvas (`canvas.c`), phosphor CRT post-processing (`crt.c`), 4-scale ASCII sprites (`sprites.c`), 90s PC desk scene (`room.c`), and interactive screens (`intro`, `menu`, `picker`, `editor`, `session`, `render`).

---

## 4. Module & API Reference

### 4.1 Entry Point

| File | Responsibility |
|------|----------------|
| `src/main.c` | Parses `--skip-intro`, seeds PRNG, initializes terminal (`plat_init(112, 38)`), audio (`sfx_init`), loads `settings_load()` and applies theme/sound, runs `intro_boot()` → `menu_run()` → `intro_shutdown()`. |

### 4.2 Core Layer (`src/core/`)

| Module | Key Types & Constants | Public API |
|--------|-----------------------|------------|
| `cells.h/.c` | `C_EMPTY`..`C_SHIELD`, `C_FILE_COUNT`, `C_CRACKED` | `cell_from_char(c)`, `cell_to_char(kind)`, `cell_name(kind)` |
| `level.h/.c` | `LV_W` (20), `LV_H` (10), `MAX_LEVELS` (99), `Mods`, `LevelData` | `level_count()`, `level_load(n, ld)`, `level_load_file(path, ld)`, `level K_ESC)_find_password(pw)`, `level_check(ld, msg, size)`, `level_save(n, ld)`, `level_write(path, ld, comment)`, `level_password_taken(pw, except)`, `level_error()` |
| `game.h/.c` | `Game`, `Ball`, `Slide`, `Patrol`, `MBird`, `Crumb`, `MAX_BALLS` (4), `MAX_PATROLS` (4), `MAX_SLIDES` (8), `GS_*`, `EV_*`, `F_*`, `LS_*` | `game_start_level(g, level, ld, lives, score)`, `game_move(g, dir)`, `game_break(g)`, `game_plate_pressed(g)`, `game_door_open(g, x, y)`, `game_laser_state(g, x, y)`, `game_laser_beam(g, x, y, dir, xs, ys)`, `game_reveal(g)`, `game_fogged(g, x, y)`, `game_update(g, dt)`, `game_front(g, x, y)`, `game_sliding_dir(g, x, y)` |
| `solver.h/.c` | `SOLVER_PATH_MAX` (1024) | `solver_solve(ld, path, expanded, node_limit, need_items)`, `solver_verify(ld, path, len)` |
| `endless.h/.c` | 6 arena archetypes × 4 mirror orientations (24 layouts), 6 wave modes (`[SPEED]`, `[IRON]`, `[FOG]`, `[MIRROR]`, `[CHAOS]`), 3-tier risky power-up vaults | `endless_generate(wave, seed, ld)` — generates and solver-verifies an Endless wave with wave-scaled minimum depth |
| `hints.h/.c` | `HINT_MAX` (36), `HINT_OPEN_MS` (10000), `HintEntry`, `Hints` | `hints_build(h, level, ld)`, `hints_build_seen(h, ld)`, `hints_build_full(h, ld)`, `hints_mark_seen(h)`, `hints_seen_reset()`, `hints_open(h)`, `hints_next_page(h)`, `hints_prev_page(h)`, `hints_toggle(h)`, `hints_update(h, dt)` |
| `share.h/.c` | `SHARE_PREFIX` (`SNP1-`), `SHARE_PACK_PREFIX` (`SNPK1-`), `SHARE_PACK_MAX_LEVELS` (8) | `share_encode`, `share_decode`, `share_export`, `share_import`, `share_add`, `share_copy`, `share_pack_encode`, `share_pack_decode` |
| `save.h/.c` | `SNOOPYSAVE 2` text save format | `save_game(g, name)`, `load_game(g, name)`, `save_error()` |
| `scores.h/.c` | `MAX_SCORES` (10), `SCORES_KEEP_BEST`, `ScoreEntry` | `scores_load(table)`, `scores_add(name, score)`, `scores_best_time(level)`, `scores_record_time(level, clear_ms)`, `scores_endless_load(w, s)`, `scores_endless_record(w, s)` |
| `settings.h/.c` | `Settings` (`theme`, `windowed`, `sound`, `easy_speed`, `endless_unlocked`, `show_hints`) | `settings_load()`, `settings_save()` |

### 4.3 Platform Layer (`src/plat/`)

| Module | Key Types & Constants | Public API |
|--------|-----------------------|------------|
| `platform.h/.c` | `K_NONE`, `K_BACK`, `K_TAB`, `K_ENTER`, `K_ESC`, `K_UP..K_RIGHT`, `K_OTHER` | `plat_init(w, h)`, `plat_size(c, r)`, `plat_sleep(ms)`, `plat_now()`, `plat_key()`, `plat_interrupted()`, `plat_write(buf, n)`, `plat_beep()`, `plat_mkdir(path)` |
| `pad.h/.c` | Xbox/PS gamepad mapped onto keyboard key codes (XInput on Windows, `/dev/input/js0` or `SNOOPY_JOYSTICK` on Linux) | `pad_init()`, `pad_key()`, `pad_connected()`, `pad_yesno(on)` |
| `sfx.h/.c` | `SFX_TICK`..`SFX_OVER`, `SFX_COUNT` (14) | `sfx_init()`, `sfx_play(id)`, `sfx_set_enabled(on)`, `sfx_enabled()`, `sfx_available()` |
| `net.h/.c` | `NET_PORT` (7777), `NET_MAX_PLAYERS` (4), `NetConn` (host star relay + per-peer RX buffers), `NetSnap` (`"SNPN"` magic, `htonl`/`ntohl` timers) | `net_close`, `net_host_start`, `net_host_poll`, `net_host_broadcast_level`, `net_local_ip`, `net_join` (3s timeout), `net_send_level`, `net_recv_level`, `net_pack_game`, `net_unpack_game`, `net_send_snap`, `net_send_snap_reliable`, `net_recv_snap`, `net_poll_snaps` |

### 4.4 UI Layer (`src/ui/`)

| Module | Key Types & Constants | Public API |
|--------|-----------------------|------------|
| `canvas.h/.c` | `CV_MAXW` (240), `CV_MAXH` (70); cell-diffed ANSI emitter | `cv_begin()`, `cv_w()`, `cv_h()`, `cv_origin(ox, oy)`, `cv_ink`, `cv_text`, `cv_art`, `cv_fill`, `cv_flip()` |
| `crt.h/.c` | `SCR_W` (230), `SCR_H` (66), `Screen`, `CrtFx`, `CL_*` colour classes, 5 themes | `scr_clear`, `scr_set`, `scr_text`, `scr_art`, `scr_center`, `scr_box`, `scr_pen`, `crt_next_phosphor`, `crt_set_theme`, `crt_get_theme`, `crt_theme_name`, `crt_color`, `crt_reset`, `crt_wobble`, `crt_draw` |
| `sprites.h/.c` | `NSIZES` (4: 2×1, 4×2, 6×3, 8×4), `SP_*`, `CELL_W`, `CELL_H` | `sprite_draw(s, y, x, size, id, frame, lv)`, `sprite_draw_cl(s, y, x, size, id, frame, lv, cls)`, `sprite_of_cell(kind)` |
| `room.h/.c` | `ROOM_W` (80), `ROOM_H` (37), `MON_X/Y/W/H` (54×16 glass), `RoomState` | `room_draw(height)`, `room_tap(key)` |
| `ui.h/.c` | `UI_STEP` (10ms), `UI_TICK` (50ms), `ui_skipping`, `ui_quit`, `ui_can_skip` | `ui_mon()`, `ui_present()`, `ui_frame(ms)`, `ui_key()`, `ui_zoom(dir)` |
| `render.h/.c` | `View` (auto-scaled board geometry, 2P side-by-side & 3–4P 2×2 quad grid) | `view_fit(v, w, h)`, `render_game(s, g, v, title, tick)`, `render_hints(s, v, h, tick)`, `render_banner(s, n, lines)`, `render_versus(s, games, nplayers, my_id, title, tick)` |
| `picker.h/.c` | `Picker` (keyboard + controller on-screen letter grid, title punctuation support) | `picker_init(p, spaces, first)`, `picker_key(p, k, buf, max)`, `picker_draw(p, s, head, buf, tick)` |
| `intro.h/.c` | Boot BIOS + Arch Linux terminal (`scene_arch`), victory fireworks, `TH3C0D1NGT34M` credits, CRT shutdown | `intro_boot()`, `intro_win()`, `intro_credits()`, `intro_shutdown()` |
| `menu.h/.c` | Main menu, Play, Editor & Share, Records & Rules, Settings, 2–4P LAN Lobby & Debug submenus | `menu_run()` |
| `editor.h/.c` | Full-terminal sprite editor with board-matched preview palette, modifiers, controller-only Editor Menu (`H`/`X`), test-play, share & multi-line paste import | `editor_run()` |
| `session.h/.c` | Campaign, Resume, Test-play, Single-level, Endless, and 2–4P LAN Versus loops + 32-step undo + full `H` hints & controls | `session_new(level)`, `session_resume(g)`, `session_test(n, ld)`, `session_play_one(ld)`, `session_endless()`, `session_versus(nc, ld)`, `session_win_base_game()`, `session_debug_unlock()`, `session_debug_set_god(on)`, `session_debug_god()`, `session_debug_set_win_key(on)`, `session_debug_win_key()` |

---

## 5. File Formats & Protocols

### 5.1 Level Files (`snoopy/levels/levelN.txt`)
Plain text, `#` lines are comments, blank lines ignored:
1. **Password** (up to 15 chars, uppercased on load)
2. **Title** (up to 39 printable chars)
3. **Optional `@` modifiers:** `@fog N` (0–9), `@time S` (0–999), `@ballspeed MS` (40–5000), `@blink MS` (200–20000), `@patrol MS` (40–5000), `@reverse 1`
4. **Grid:** 10 lines of 20 characters mapped via `cells.c`:
   - Original: `0` empty, `1` breakable, `2` arrow block, `3` trap, `4` wall, `5` blinking block, `6` crate, `7` Snoopy, `8` ball, `9` bird
   - Puzzle: `a` tough block, `f` crumbling floor, `p` pit, `i` ice, `k` key, `l` lock, `w` plate, `d` door, `e` inverse door, `A`/`B`/`C` teleporter pairs
   - Threats & Items: `s` iron ball, `j`/`q` H/V patrol, `U`/`R`/`D`/`L` laser emitters, `m`/`n` wild bird & nest, `c` clock (+20s), `H` heart (+1 life, max 5), `S` shield

Validation rules enforced by `level_check()`:
- Exactly 1 Snoopy and 4 birds (`9` + `m`)
- At most 2 balls, 2 iron balls, 4 patrols, 1 wild bird (`m` requires matching `n`)
- Each teleporter letter (`A`/`B`/`C`) appears 0 or 2 times
- `locks <= keys`; doors (`d`/`e`) require at least one plate (`w`) and vice versa

### 5.2 Save Files (`snoopy/userdata/<name>.sav`)
Versioned text format (`SNOOPYSAVE 2`) storing scalars (level, lives, score, timers, Snoopy, inventory, modifiers), dynamic entities (balls, patrols, wild bird), and four 10×20 base-36 grids (`cell`, `floor`, `pushed`, `seen`).

### 5.3 Share Codes (`SNP1-` and `SNPK1-`)
- **Single level (`SNP1-...`):** Modifier bitmask + big-endian modifier values + length-prefixed password & title + RLE-compressed 200-cell board (runs ≥ 3 encoded as `kind | 0x80, count`) + CRC-16/CCITT checksum, URL-safe Base64 encoded.
- **Level pack (`SNPK1-...`):** 1–8 `SNP1-` payloads (prefix stripped) joined by `.`.
- **Clipboard:** Emits OSC 52 (`\x1b]52;c;<std-b64>\x07`) via `share_copy()`.

### 5.4 LAN Race Protocol (`src/plat/net.c`)
- **Topology & Capacity:** Host acts as a star relay supporting **2 to 4 players** (`NET_MAX_PLAYERS = 4`, host + up to 3 clients) over TCP port `7777` (`TCP_NODELAY`, non-blocking sockets, `SIGPIPE` ignored on POSIX, 3s connect timeout).
- **Lobby & Handshake:** Host displays `PLAYERS IN LOBBY: X / 4` and starts the race when ≥ 2 players are connected. Host broadcasts `NP <nplayers> <slot> <SNP1-...>\n` to each client; clients decode the level and learn their player slot (`P2`..`P4`).
- **Ready Sync & Race Loop:** All players ready up simultaneously (`ENTER`/`A`), then exchange binary `NetSnap` structs (~50 ms cadence, `htonl`/`ntohl` timers, `"SNPN"` framing with automatic resync). Host relays every client's snapshots to all other clients. 2-player races render side-by-side; 3–4-player races render in a 2×2 quad grid.

---

## 6. Runtime Data (`snoopy/userdata/`)

| File | Contents |
|------|----------|
| `settings.txt` | Key-value settings (`theme`, `windowed`, `sound`, `easy_speed`, `endless_unlocked`, `show_hints`) |
| `scores.txt` | Top 10 campaign high scores (`NAME SCORE`) |
| `times.txt` | Per-level fastest clear time in milliseconds (`LEVEL MS`) |
| `endless.txt` | Best Endless Mode wave and score (`WAVE SCORE`) |
| `hints_seen.txt` | Seen hint group indices (`HG_*`), resettable in Settings |
| `<name>.sav` | Saved in-progress campaign games |
