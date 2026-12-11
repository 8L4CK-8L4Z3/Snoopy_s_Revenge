# Snoopy's Revenge — Technical Documentation

Comprehensive architecture, module reference, file formats, and developer guide for **Snoopy's Revenge** (ANSI/xterm-256 terminal C99 game).

---

## 1. Project Layout

The repository is split cleanly between the playable game (`snoopy/`) and development/offline tooling at the project root:

```text
.
├── README.md               # Quick-start user guide
├── docs/                   # Technical documentation & project report
│   ├── docs.md             # This technical documentation & function index
│   └── project_report.tex  # LaTeX project report
├── tools/                  # Offline tools & test suites (not needed to run the game)
│   ├── solve.c             # CLI A* solvability checker (make check)
│   ├── test_rules.c        # 251 unit tests for core game rules (make test)
│   ├── test_extra.c        # 860 unit tests for share, scores, hints, endless, save, settings & 2-4P LAN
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
| `make test` | Builds and runs `../tools/test_rules.c` (251 checks) and `../tools/test_extra.c` (860 checks). |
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
| `level.h/.c` | `LV_W` (20), `LV_H` (10), `MAX_LEVELS` (99), `Mods`, `LevelData` | `level_count()`, `level_load(n, ld)`, `level_load_file(path, ld)`, `level_find_password(pw)`, `level_check(ld, msg, size)`, `level_save(n, ld)`, `level_write(path, ld, comment)`, `level_password_taken(pw, except)`, `level_error()` |
| `game.h/.c` | `Game`, `Ball`, `Slide`, `Patrol`, `MBird`, `Crumb`, `MAX_BALLS` (4), `MAX_PATROLS` (4), `MAX_SLIDES` (8), `GS_*`, `EV_*`, `F_*`, `LS_*` | `game_start_level(g, level, ld, lives, score)`, `game_move(g, dir)`, `game_break(g)`, `game_plate_pressed(g)`, `game_door_open(g, x, y)`, `game_laser_state(g, x, y)`, `game_laser_beam(g, x, y, dir, xs, ys)`, `game_reveal(g)`, `game_fogged(g, x, y)`, `game_update(g, dt)`, `game_front(g, x, y)`, `game_sliding_dir(g, x, y)` |
| `solver.h/.c` | `SOLVER_PATH_MAX` (1024) | `solver_solve(ld, path, expanded, node_limit, need_items)`, `solver_verify(ld, path, len)` |
| `endless.h/.c` | 6 arena archetypes × 4 mirror orientations (24 layouts), 6 wave modes (`[SPEED]`, `[IRON]`, `[FOG]`, `[MIRROR]`, `[CHAOS]`), 3-tier risky power-up vaults | `endless_generate(wave, seed, ld)` — generates and solver-verifies an Endless wave with wave-scaled minimum depth |
| `hints.h/.c` | `HINT_MAX` (36), `HINT_OPEN_MS` (10000), `HintEntry`, `Hints` (dynamically filters keyboard vs controller cards via `plat_using_pad()`) | `hints_build(h, level, ld)`, `hints_build_seen(h, ld)`, `hints_build_full(h, ld)`, `hints_mark_seen(h)`, `hints_seen_reset()`, `hints_open(h)`, `hints_next_page(h)`, `hints_prev_page(h)`, `hints_toggle(h)`, `hints_update(h, dt)` |
| `share.h/.c` | `SHARE_PREFIX` (`SNP1-`), `SHARE_PACK_PREFIX` (`SNPK1-`), `SHARE_PACK_MAX_LEVELS` (8) | `share_encode`, `share_decode`, `share_export`, `share_import`, `share_add`, `share_copy`, `share_pack_encode`, `share_pack_decode` |
| `save.h/.c` | `SNOOPYSAVE 2` text save format | `save_game(g, name)`, `load_game(g, name)`, `save_error()` |
| `scores.h/.c` | `MAX_SCORES` (10), `SCORES_KEEP_BEST`, `ScoreEntry` | `scores_load(table)`, `scores_add(name, score)`, `scores_best_time(level)`, `scores_record_time(level, clear_ms)`, `scores_endless_load(w, s)`, `scores_endless_record(w, s)` |
| `settings.h/.c` | `Settings` (`theme`, `windowed`, `sound`, `easy_speed`, `endless_unlocked`, `show_hints`) | `settings_load()`, `settings_save()` |

### 4.3 Platform Layer (`src/plat/`)

| Module | Key Types & Constants | Public API |
|--------|-----------------------|------------|
| `platform.h/.c` | `K_NONE`, `K_BACK`, `K_TAB`, `K_ENTER`, `K_ESC`, `K_UP..K_RIGHT`, `K_CTRL_S`, `K_OTHER`; Kitty keyboard protocol (`CSI > 27 u`) / Windows `ReadConsoleInputA` held-key repeat (`KB_FIRST_MS`/`KB_REPEAT_MS`), `Ctrl+S` quick-save key (`IXON` disabled under POSIX), & focus-out clearing | `plat_init(w, h)`, `plat_size(c, r)`, `plat_sleep(ms)`, `plat_now()`, `plat_key()`, `plat_using_pad()`, `plat_interrupted()`, `plat_write(buf, n)`, `plat_beep()`, `plat_mkdir(path)` |
| `pad.h/.c` | Xbox/PS gamepad mapped onto keyboard key codes (XInput on Windows, `/dev/input/js0` or `SNOOPY_JOYSTICK` on Linux) | `pad_init()`, `pad_key()`, `pad_connected()`, `pad_yesno(on)` |
| `sfx.h/.c` | `SFX_TICK`..`SFX_OVER`, `SFX_COUNT` (14) | `sfx_init()`, `sfx_play(id)`, `sfx_set_enabled(on)`, `sfx_enabled()`, `sfx_available()` |
| `net.h/.c` | `NET_PORT` (7777), `NET_MAX_PLAYERS` (4), `NetConn` (host star relay + per-peer RX buffers), `NetSnap` (`"SNPN"` magic, `htonl`/`ntohl` timers) | `net_close`, `net_host_start`, `net_host_poll`, `net_host_broadcast_level`, `net_local_ip`, `net_join` (3s timeout), `net_send_level`, `net_recv_level`, `net_pack_game`, `net_unpack_game`, `net_send_snap`, `net_send_snap_reliable`, `net_recv_snap`, `net_poll_snaps` |

### 4.4 UI Layer (`src/ui/`)

| Module | Key Types & Constants | Public API |
|--------|-----------------------|------------|
| `canvas.h/.c` | `CV_MAXW` (240), `CV_MAXH` (70); cell-diffed ANSI emitter with optional background colour | `cv_begin()`, `cv_w()`, `cv_h()`, `cv_origin(ox, oy)`, `cv_ink`, `cv_text`, `cv_art`, `cv_fill`, `cv_bg(bg)`, `cv_flip()` |
| `crt.h/.c` | `SCR_W` (230), `SCR_H` (66), `Screen`, `CrtFx`, `CL_*` colour classes, 6 themes (including light theme) | `scr_clear`, `scr_set`, `scr_text`, `scr_art`, `scr_center`, `scr_box`, `scr_pen`, `crt_next_phosphor`, `crt_set_theme`, `crt_get_theme`, `crt_theme_name`, `crt_color`, `crt_reset`, `crt_wobble`, `crt_draw` |
| `sprites.h/.c` | `NSIZES` (4: 2×1, 4×2, 6×3, 8×4), `SP_*`, `CELL_W`, `CELL_H` | `sprite_draw(s, y, x, size, id, frame, lv)`, `sprite_draw_cl(s, y, x, size, id, frame, lv, cls)`, `sprite_of_cell(kind)` |
| `room.h/.c` | `ROOM_W` (80), `ROOM_H` (37), `MON_X/Y/W/H` (54×16 glass), `RoomState` | `room_draw(height)`, `room_tap(key)` |
| `ui.h/.c` | `UI_STEP` (10ms), `UI_TICK` (50ms), `ui_skipping`, `ui_quit`, `ui_can_skip` | `ui_mon()`, `ui_present()`, `ui_frame(ms)`, `ui_key()`, `ui_zoom(dir)` |
| `render.h/.c` | `View` (auto-scaled board geometry, 2P side-by-side & 3–4P 2×2 quad grid, device-aware HUD & hints footers) | `view_fit(v, w, h)`, `render_game(s, g, v, title, tick)`, `render_hints(s, v, h, tick)`, `render_banner(s, n, lines)`, `render_versus(s, games, nplayers, my_id, title, tick)` |
| `picker.h/.c` | `Picker` (adaptive text entry: shows on-screen letter grid only when `plat_using_pad()` is active; compact direct-typing box on keyboard) | `picker_init(p, spaces, first)`, `picker_key(p, k, buf, max)`, `picker_draw(p, s, head, buf, tick)` |
| `intro.h/.c` | Boot BIOS + Arch Linux terminal (`scene_arch`), victory fireworks, `TH3C0D1NGT34M` credits, CRT shutdown | `intro_boot()`, `intro_win()`, `intro_credits()`, `intro_shutdown()` |
| `menu.h/.c` | Main menu, Play, Editor & Share, Records & Rules, Settings, 2–4P LAN Lobby & Debug submenus (`WASD` + Arrows navigation, device-aware prompts) | `menu_run()` |
| `editor.h/.c` | Full-terminal sprite editor with board-matched preview palette, modifiers, Editor Menu (`H`/`X`), `WASD` + Arrows in menus, test-play, share & multi-line paste import | `editor_run()` |
| `session.h/.c` | Campaign, Resume, Test-play, Single-level, Endless, and 2–4P LAN Versus loops + full `H` hints & controls | `session_new(level)`, `session_resume(g)`, `session_test(n, ld)`, `session_play_one(ld)`, `session_endless()`, `session_versus(nc, ld)`, `session_win_base_game()`, `session_debug_unlock()`, `session_debug_set_god(on)`, `session_debug_god()`, `session_debug_set_win_key(on)`, `session_debug_win_key()` |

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

### 5.5 Input Handling & Device Detection (`src/plat/platform.c`)
- **Non-Interrupting Held Movement:** Pressing action keys (`Space`, `B`, `Enter`) while holding `WASD` or arrow keys no longer cancels movement repeat. `platform.c` tracks held movement bits (`KB_UP..KB_D`) with its own repeat timer (`KB_FIRST_MS = 220`, `KB_REPEAT_MS = 90`), falling back to any other still-held direction on release.
- **POSIX Terminals:** `probe_kitty_kb()` sends `\x1b[?u\x1b[c` at startup and `plat_init()` disables `IXON`/`IXOFF` flow control so `Ctrl+S` (`K_CTRL_S`) works for direct quick-save without freezing output. Terminals supporting the Kitty keyboard protocol (Kitty, Ghostty, Foot, Alacritty, WezTerm, Konsole, iTerm2, etc.) enable `\x1b[>27u` (flags `1|2|8|16`: disambiguate, event types, all keys as CSI, associated text) and focus reporting `\x1b[?1004h`, restoring both (`\x1b[<u\x1b[?1004l`) on exit. Unsupported terminals fall back transparently to standard raw input.
- **Windows:** Uses `ReadConsoleInputA` to read `KEY_EVENT` press/release records and `FOCUS_EVENT` directly across cmd, PowerShell, and Windows Terminal.
- **Dynamic Input-Source Detection (`plat_using_pad()`):** Defaults to `pad_connected()` at launch, flips to `0` on any keyboard input and `1` on any controller input, and returns `0` immediately if the controller is unplugged. All UI prompts, HUD bars, hints popups, and `picker.c` (hiding the on-screen keyboard in keyboard mode) adapt live.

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

---

## 7. Complete Function Index (`snoopy/src/`)

All 355 functions across the 26 source files (public API and `static` helpers, with starting line numbers):

### 7.1 Entry Point
- **`src/main.c`**
  - *Public (1):* `main` (L25)

### 7.2 Core Layer (`src/core/`)
- **`src/core/cells.c`**
  - *Public (3):* `cell_from_char` (L16), `cell_to_char` (L24), `cell_name` (L29)
- **`src/core/endless.c`**
  - *Public (1):* `endless_generate` (L653)
  - *Static (16):* `rng_next` (L44), `rng_range` (L55), `clamp_i` (L61), `put_cell` (L67), `place_mid` (L74), `mirror_board` (L91), `place_risky_powerup` (L121), `build_vault` (L145), `build_cross` (L234), `build_tiers` (L287), `build_courtyards` (L332), `build_sanctum` (L390), `build_islands` (L446), `choose_quizzes` (L494), `choose_mode` (L523), `build_structured` (L539)
- **`src/core/game.c`**
  - *Public (12):* `game_start_level` (L13), `game_reveal` (L76), `game_fogged` (L87), `game_front` (L93), `game_sliding_dir` (L99), `game_plate_pressed` (L110), `game_door_open` (L122), `game_laser_state` (L151), `game_laser_beam` (L161), `game_move` (L366), `game_break` (L373), `game_update` (L553)
  - *Static (20):* `inside` (L9), `hard_cell` (L130), `laser_phase_at` (L145), `patrol_at` (L179), `mbird_at` (L188), `free_for_block` (L194), `hurt` (L203), `check_win` (L217), `check_hits` (L226), `tele_partner` (L244), `step_snoopy` (L261), `step_slides` (L405), `step_ice` (L432), `ball_blocked` (L439), `step_balls` (L445), `patrol_blocked` (L475), `step_patrols` (L482), `step_mbird` (L502), `check_lasers` (L526), `step_blink` (L545)
- **`src/core/hints.c`**
  - *Public (10):* `hints_build` (L198), `hints_build_seen` (L223), `hints_build_full` (L230), `hints_mark_seen` (L237), `hints_seen_reset` (L256), `hints_open` (L261), `hints_next_page` (L268), `hints_prev_page` (L283), `hints_toggle` (L296), `hints_update` (L309)
  - *Static (4):* `group_of` (L96), `mark` (L130), `fill_hints` (L155), `load_seen` (L211)
- **`src/core/level.c`**
  - *Public (9):* `level_error` (L10), `level_count` (L27), `level_load` (L124), `level_load_file` (L138), `level_find_password` (L152), `level_check` (L157), `level_write` (L207), `level_save` (L221), `level_password_taken` (L235)
  - *Static (5):* `open_level` (L13), `same_text` (L40), `read_modifier` (L48), `parse_level` (L66), `write_body` (L190)
- **`src/core/save.c`**
  - *Public (3):* `save_error` (L9), `save_game` (L39), `load_game` (L103)
  - *Static (4):* `file_name` (L14), `write_grid` (L30), `read_grid` (L79), `bad` (L96)
- **`src/core/scores.c`**
  - *Public (6):* `scores_load` (L11), `scores_add` (L32), `scores_best_time` (L87), `scores_record_time` (L95), `scores_endless_load` (L116), `scores_endless_record` (L130)
  - *Static (2):* `same_name` (L25), `load_times` (L74)
- **`src/core/settings.c`**
  - *Public (2):* `settings_load` (L11), `settings_save` (L42)
- **`src/core/share.c`**
  - *Public (8):* `share_encode` (L103), `share_decode` (L175), `share_export` (L259), `share_import` (L288), `share_add` (L317), `share_copy` (L337), `share_pack_encode` (L348), `share_pack_decode` (L369)
  - *Static (8):* `crc16` (L18), `b64_encode` (L41), `b64_value` (L60), `b64_decode` (L67), `mod_value` (L91), `fail` (L153), `clean_text` (L161), `exists` (L281)
- **`src/core/solver.c`**
  - *Public (2):* `solver_solve` (L191), `solver_verify` (L267)
  - *Static (10):* `settle` (L26), `make_start` (L38), `apply` (L52), `hash_state` (L73), `mark_seen` (L94), `items_left` (L108), `heuristic` (L119), `heap_push` (L138), `heap_pop` (L157), `rebuild` (L178)

### 7.3 Platform Layer (`src/plat/`)
- **`src/plat/net.c`**
  - *Public (14):* `net_close` (L67), `net_host_start` (L84), `net_host_poll` (L111), `net_local_ip` (L137), `net_join` (L159), `net_send_level` (L256), `net_host_broadcast_level` (L268), `net_recv_level` (L291), `net_pack_game` (L316), `net_unpack_game` (L350), `net_send_snap` (L399), `net_send_snap_reliable` (L415), `net_recv_snap` (L470), `net_poll_snaps` (L476)
  - *Static (5):* `net_init` (L55), `send_all` (L209), `recv_line` (L231), `send_snap_sock` (L386), `recv_snaps_sock` (L433)
- **`src/plat/pad.c`**
  - *Public (4):* `pad_yesno` (L92), `pad_connected` (L93), `pad_init` (L151/L232/L242 per OS), `pad_key` (L246)
  - *Static (7):* `push` (L38), `dir_key` (L44), `set_dirs` (L50), `button` (L69), `dirs_from` (L81), `backend` (L108/L190/L241 per OS), `open_device` (L177, Linux)
- **`src/plat/platform.c`**
  - *Public (10):* `plat_sleep` (L125), `plat_now` (L137), `plat_size` (L148), `plat_init` (L342), `plat_using_pad` (L374), `plat_interrupted` (L376), `plat_write` (L378), `plat_beep` (L384), `plat_mkdir` (L390), `plat_key` (L561)
  - *Static (15):* `kb_dir_bit` (L58), `kb_bit_key` (L74), `kb_on_press` (L90), `kb_on_release` (L99), `kb_repeat_key` (L113), `set_console_size` (L174, Win32), `request_size` (L190), `read_byte` (L224, POSIX), `probe_kitty_kb` (L242, POSIX), `parse_int` (L273, POSIX), `skip_subparams` (L285, POSIX), `parse_kitty_params` (L291, POSIX), `restore_terminal` (L317), `on_sigint` (L340), `plat_key_kb` (L400)
- **`src/plat/sfx.c`**
  - *Public (5):* `sfx_init` (L104), `sfx_set_enabled` (L142), `sfx_enabled` (L143), `sfx_available` (L144), `sfx_play` (L146)
  - *Static (3):* `on_path` (L46), `find_player` (L64), `spawn` (L84)

### 7.4 UI Layer (`src/ui/`)
- **`src/ui/canvas.c`**
  - *Public (10):* `cv_bg` (L16), `cv_begin` (L24), `cv_w` (L46), `cv_h` (L47), `cv_origin` (L49), `cv_ink` (L51), `cv_text` (L61), `cv_art` (L66), `cv_fill` (L72), `cv_flip` (L83)
  - *Static (1):* `same` (L78)
- **`src/ui/crt.c`**
  - *Public (15):* `scr_clear` (L76), `scr_set` (L86), `scr_text` (L95), `scr_art` (L100), `scr_center` (L106), `scr_box` (L111), `crt_set_theme` (L125), `crt_get_theme` (L130), `crt_theme_name` (L131), `scr_pen` (L139), `crt_next_phosphor` (L141), `crt_color` (L154), `crt_reset` (L160), `crt_wobble` (L161), `crt_draw` (L182)
  - *Static (2):* `crt_color_cl` (L144), `draw_ring` (L164)
- **`src/ui/editor.c`**
  - *Public (1):* `editor_run` (L701)
  - *Static (19):* `limit_of` (L88), `say` (L99), `blank` (L106), `count_of` (L121), `draw_ex` (L132), `draw` (L217), `wait_key` (L222), `prompt` (L243), `palette` (L266), `step_value` (L350), `modifiers` (L358), `place` (L419), `do_save` (L456), `do_share` (L486), `do_load` (L527), `do_import_code` (L545), `may_discard` (L596), `do_test` (L607), `editor_menu` (L624)
- **`src/ui/intro.c`**
  - *Public (4):* `intro_win` (L244), `intro_credits` (L315), `intro_boot` (L345), `intro_shutdown` (L359)
  - *Static (11):* `cls` (L44), `put` (L45), `put_hi` (L46), `center` (L47), `center_hi` (L48), `beep` (L51), `type_text` (L57), `noise` (L74), `scene_power_on` (L88), `scene_bios` (L138), `scene_arch` (L192)
- **`src/ui/menu.c`**
  - *Public (1):* `menu_run` (L869)
  - *Static (23):* `scr` (L29), `draw_logo` (L32), `notice` (L56), `ask_ex` (L76), `ask` (L102), `show_rules` (L108), `show_scores` (L199), `show_best_times` (L233), `show_settings` (L271), `do_load` (L344), `choose_difficulty` (L358), `same_ci` (L374), `debug_menu` (L382), `do_password` (L434), `pick` (L459), `ask_long` (L511), `try_read_pack_file` (L558), `do_import` (L584), `do_multiplayer` (L652), `play_menu` (L745), `do_export_pack` (L789), `editor_share_menu` (L825), `records_menu` (L846)
- **`src/ui/picker.c`**
  - *Public (3):* `picker_init` (L31), `picker_key` (L54), `picker_draw` (L109)
  - *Static (3):* `row_len` (L15), `row_char` (L23), `append_ch` (L40)
- **`src/ui/render.c`**
  - *Public (5):* `view_fit` (L17), `render_game` (L264), `render_hints` (L367), `render_banner` (L468), `render_versus` (L494)
  - *Static (10):* `draw_timer_frame` (L40), `draw_floor` (L73), `put` (L86), `draw_ground` (L95), `draw_cell` (L112), `draw_beam` (L158), `draw_status` (L183), `draw_panels` (L240), `wrap_text` (L340), `blit_screen` (L482)
- **`src/ui/room.c`**
  - *Public (2):* `room_tap` (L21), `room_draw` (L234)
  - *Static (8):* `slab` (L28), `room_dark_glass` (L36), `draw_decor` (L54), `draw_monitor` (L88), `draw_case` (L128), `key_is_lit` (L164), `key_row` (L183), `draw_keyboard` (L205)
- **`src/ui/session.c`**
  - *Public (12):* `session_debug_unlock` (L39), `session_debug_set_god` (L40), `session_debug_god` (L41), `session_debug_set_win_key` (L42), `session_debug_win_key` (L43), `session_new` (L608), `session_resume` (L619), `session_test` (L625), `session_play_one` (L651), `session_win_base_game` (L695), `session_endless` (L701), `session_versus` (L808)
  - *Static (23):* `windowed` (L46), `getkey` (L49), `draw_frame_ex` (L52), `draw_frame` (L86), `show_hints_popup` (L95), `hints_auto_open` (L134), `play_events` (L141), `banner_wait_` (L160), `banner_wait` (L180), `prompt_text` (L194), `record_score` (L214), `apply_easy_speed` (L225), `toggle_sound` (L243), `toggle_theme` (L252), `toggle_speed` (L260), `format_mods` (L269), `show_life_lost` (L288), `handle_play_key` (L302), `do_save_game` (L322), `pause_menu` (L338), `play_level` (L430), `run` (L506), `draw_versus_frame` (L792)
- **`src/ui/sprites.c`**
  - *Public (3):* `sprite_draw_cl` (L319), `sprite_draw` (L325), `sprite_of_cell` (L330)
  - *Static (2):* `mirror` (L265), `draw_sprite_tinted` (L290)
- **`src/ui/ui.c`**
  - *Public (5):* `ui_mon` (L13), `ui_present` (L33), `ui_key` (L56), `ui_frame` (L63), `ui_zoom` (L112)
  - *Static (3):* `room_height` (L16), `draw_room_scene` (L22), `zoom_frame` (L85)
