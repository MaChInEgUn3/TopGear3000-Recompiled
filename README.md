<p align="center"><img src="docs/img/banner.svg" alt="Top Gear 3000: Recompiled" width="100%"></p>

<p align="center">
  <a href="https://github.com/MaChInEgUn3/TopGear3000-Recompiled/actions/workflows/build.yml"><img src="https://github.com/MaChInEgUn3/TopGear3000-Recompiled/actions/workflows/build.yml/badge.svg" alt="Build"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-GPL--3.0--or--later-blue.svg" alt="License: GPL-3.0-or-later"></a>
  <img src="https://img.shields.io/badge/platforms-Linux%20%7C%20Windows-8b5cf6.svg" alt="Platforms: Linux | Windows">
  <img src="https://img.shields.io/badge/status-pre--alpha-orange.svg" alt="Status: pre-alpha">
</p>

**English** · [Português (BR)](README.pt-br.md)

# Top Gear 3000: Recompiled

Top Gear 3000: Recompiled is an early-stage native PC port (Linux and Windows x86-64) of the SNES game **Top Gear 3000**, built on top of the readable, verified C game logic from [tg3000-decomp](https://github.com/MaChInEgUn3/tg3000-decomp) and using SDL3 for windowing, input, and audio.

### **This repository and its releases do not contain game assets. The original game is required to run this project.**

You must provide your own legally obtained copy of **Top Gear 3000 (USA)**:
* Exact size: `1,048,576` bytes (a 512-byte copier header in front is accepted and dropped)
* SHA-1: `058aadf1ee719cb9e0c7333e665797f990a6381d`
* **JP/EU: experimental.** The Japanese (header title `PLANETS CHAMP TG3000`, SHA-1
  `3e7f10e13065424a28c93871b4a1e458817d754c`) and European (header title `TOP GEAR 3000`, SHA-1
  `777d8732023a300a2c566f2d48bc354e0aa1da7e`, without its copier header) cartridges are accepted
  too, through the decomp's maps of those ROMs and its first per-release code. Some screens those
  releases changed are still drawn as the USA version's (the Japanese text screens and menus,
  among others), and a few helpers are off there: see
  [docs/releases-jp-eu.md](docs/releases-jp-eu.md). First runs on both cartridges (2026-12-04): the
  Japanese one does not open yet (it stops on its first menu screen); the European one plays the
  intro, the title and the demos, then stops in the first race.
* Place it at `input/TG3000.sfc` (git-ignored) or pass its path on the command line. Or just
  start the game: when it finds no cartridge it asks for the file once (an open-file window),
  checks it, and remembers it in `tg3000.ini` (`[game] rom`).
* The DSP-4 firmware (`dsp4.rom`) is **not** needed.

## Screenshots

The port running natively (each of these screens is checked pixel for pixel against the original):

| | |
|---|---|
| ![Title menu](docs/img/screens/title.png) | ![The one-player race](docs/img/screens/race.png) |
| ![Final lap](docs/img/screens/final_lap.png) | ![A race won: the ticker's zoom-in](docs/img/screens/podium.png) |

## Table of Contents
* [Screenshots](#screenshots)
* [Status](#status)
* [Not Even 1% Emulator](#not-even-1-emulator)
* [System Requirements](#system-requirements)
* [Planned](#planned)
* [FAQ](#faq)
* [Settings](#settings)
* [In-game menu](#in-game-menu)
* [Building](#building)
* [Project Layout](#project-layout)
* [Contributing](#contributing)
* [Libraries Used and Special Thanks](#libraries-used-and-special-thanks)
* [Legal](#legal)

## Status

The project is currently at **step 4 of 4** (pre-alpha). **No releases exist yet.** The executable builds on Linux and Windows x86-64 and verifies your ROM (size and SHA-1). It runs the whole game from the decomp's C at the console's frame rate, with native sound (music, effects, the race's engine and echo) and keyboard and gamepad input. The one-player championship can be played: title, menus, passwords, shop, races, results and the championship screens. Some screens are still black (below), and the port may stop with a message where something is not checked yet.

The DSP-4 is done: every command the game sends to it is native C from the decomp, checked against the real chip; no firmware and no chip model. Known limits (the decomp's `src/dsp4.h`): a few answers that depend on the chip's history, and the second road's command in rare cases (one line value; 3 of about 5,000 runs on one track), which the decomp is still fitting.

Drawn natively, and checked pixel for pixel against the original:
- the intro (the stars, the typed text and the zoom), the title, the menus, the options, the password screens, the VS screen;
- the shop (one and two players), the ticker, the results, the championship screens and the championship lost (FAILED TO QUALIFY);
- the one-player race (road, scenery, cars and objects, HUD, pause) on all 47 tracks;
- the split-screen race (1 PLAYER SPLIT and two players), pixel-exact against the original;
- the VS race (four views, the panels and the progress bars), pixel-exact against the original;
- the game's ending (all three parts, the hard level's included) and its credits, pixel-exact against the original.

Wherever the port meets something not yet checked against the original, it stops with a message instead of guessing.

No save files or widescreen exist yet; quick save states inside one session do (F5 / F9, ten
slots, see [Quick save states](#quick-save-states-f5--f9)), and one optional mod (off by default:
[Bonus B](#secret-bonuses)). Settings and key mapping: see [Settings](#settings).

| Step | Milestone | State |
|---|---|---|
| 1 | Skeleton (CMake, SDL3 fetch, ROM SHA-1 check, empty window, CI) | ✅ Done |
| 2 | Platform layer (frame loop, input; [design](docs/proposals/video-layer.md)) | ✅ Done |
| 3 | Native sound ([design](docs/proposals/sound.md); every set's music, the menus' effects, and the race's engine, effects and echo) | ✅ Done |
| 4 | Every screen drawn natively, pixel-exact (all above: every screen is drawn; left: a few known small differences, listed in docs/DECISIONS.md) | ⏳ Almost done |

## Not Even 1% Emulator

The shipped game contains **no** model of the SNES CPU (65816), video chip (PPU), sound processor (SPC700/S-DSP), or DSP-4 coprocessor.

* **Game logic:** comes from the readable C in [tg3000-decomp](https://github.com/MaChInEgUn3/tg3000-decomp), where every ported routine is proven against the original ROM in a differential test.
* **Video and sound:** rewritten natively, drawing each screen and playing audio directly from the game-level data the logic builds in memory (tile maps, sprite lists, palettes, per-line road tables).
* **DSP-4:** coprocessor commands become native C functions.

**The litmus test:** if the video or sound code could display or play *another* SNES game given its memory, it is an emulator and is not allowed here.

## System Requirements

* **OS:** Windows 10 or later (x86-64) or Linux (x86-64)
* **Hardware:** nothing exotic — the port uses SDL3 for windowing, input, and audio.

## Planned

The items below are **goals, not promises** — none of them are implemented yet:

* More quality-of-life options: an experimental 60 pictures a second in races, a higher internal
  resolution, save states kept after the game quits (the ones already in: the smoother split race,
  the secret-bonus helper, the picture filters, quick save states inside one session, the password
  vault, track records, speed units for both players and separate music and effects volumes, all
  optional, with the original experience the default)
* An experimental 3D mode, after the first release: the race drawn as a real 3D road from the
  track and car positions the game already computes (the game itself unchanged, the cars as the
  game's own pictures standing in the scene; a renderer for TG3000 only, no emulation)
* Saves
* Prebuilt releases for Linux and Windows x86-64

## FAQ

#### Is this a static recompilation?
No — despite the name. "Recompiled" names the kind of native PC port. Nothing is statically recompiled from the ROM; the game logic is hand-written, readable C from [tg3000-decomp](https://github.com/MaChInEgUn3/tg3000-decomp) verified routine by routine against the original.

#### How is this related to the decompilation project?
This repository consumes [tg3000-decomp](https://github.com/MaChInEgUn3/tg3000-decomp) as a read-only git submodule pinned at a named commit in `extern/tg3000-decomp/`.

#### Is it an emulator?
No. There is no 65816 CPU, PPU, SPC700/S-DSP, or DSP-4 emulation in the port. See [Not Even 1% Emulator](#not-even-1-emulator).

#### Why is MSVC not supported?
The decompilation C code uses GCC/Clang builtins (such as `__builtin_trap()`). Use GCC or Clang (on Windows, MinGW-w64 UCRT via MSYS2 or WinLibs).

#### Does it need the DSP-4 firmware?
No. `dsp4.rom` is never needed: every DSP-4 command the game uses is already a native C function (from the decomp, each checked against the real chip).

## Settings

Settings live in `tg3000.ini`, next to the program. It is written with the defaults the first
time the game starts; edit it with any text editor (delete it to get the defaults back).

```ini
[game]
split_smooth=false
race_refreshes=2
race_60=false
window_scale=3
fullscreen=false
show_menu=true
bonus_helper=true
bonus_b_mod=false
picture_filter=sharp
crt_curvature=false
renderer=auto
internal_scale=1
speed_units=game

[sound]
music=100
effects=100
mute_unfocused=false

[keys]
up=Up
down=Down
left=Left
right=Right
a=X
b=Z
x=S
y=A
l=Q
r=W
start=Return
select=Right Shift

[pad]
up=dpup
down=dpdown
left=dpleft
right=dpright
a=b
b=a
x=y
y=x
l=leftshoulder
r=rightshoulder
start=start
select=back
```

* `[game]`: `split_smooth` is the same as `--split-smooth`, `race_refreshes` is `--race-refreshes`
  (2 or 3), `race_60` is `--race-60` (experimental, `true` or `false`), `window_scale` makes the
  window 256x224 times that (1 to 8), `fullscreen` is `true` or `false`, `show_menu` shows the
  in-game menu's bar above the picture (`true` or `false`),
  `bonus_helper` shows the secret bonuses on that bar during a race (`true` or `false`),
  `bonus_b_mod` turns on a **mod, not in the original game** (`false` by default; see
  [Secret bonuses](#secret-bonuses)),
  `picture_filter` is how the picture is shown: `sharp` (the original), `smooth`, `scanlines` or
  `crt` (scanlines, a phosphor mask and a faint glow); it only changes the presentation.
  `crt_curvature` (`true` or `false`) bends the CRT filter's glass like a tube (GPU renderer).
  `renderer` (the same as `--renderer`, at the next start) is what draws the window: `auto` (the
  default: SDL's GPU renderer, Vulkan or Direct3D 12, with the picture filters as shaders on the
  graphics card; if it cannot start, the classic one), `gpu` (the same) or `classic` (SDL's default
  renderer, the filters drawn as before). The game's picture is the same either way.
  `internal_scale` (1 to 8, the same as `--internal-scale`) draws every race's road (one player, the
  split screen, VS) and the Mode 7 pictures (the title and its launch, the intro's zoom, the ticker
  and its zoom-in) at that many times the lines and columns, up to the window's own scale: curves,
  the road's edges and its stripes, turned and scaled pictures come out smooth (1, the original, is
  the default). `speed_units` is the race's speed for both players: `game` (each player's own SPEED
  choice, the original), `kph` or `mph` (also `--speed-units`).
* `[sound]`: `music` and `effects` are the volumes, 0 to 100 (the effects include the race's
  engine); `mute_unfocused` (`true` or `false`) silences the game while its window is not in front.
* `[keys]` takes [SDL's key names](https://wiki.libsdl.org/SDL3/SDL_Scancode) (`Space`,
  `Left Shift`, `Keypad 8`, ...), in any case.
* `[pad]` takes SDL's button names, which name the face buttons by their place on an Xbox
  controller: `a` bottom, `b` right, `x` left, `y` top. The SNES B is the bottom button, so the
  default is `b=a`. Other names: `back`, `start`, `guide`, `leftshoulder`, `rightshoulder`,
  `leftstick`, `rightstick`, `dpup`, `dpdown`, `dpleft`, `dpright`. The left stick always works as
  the d-pad too.
* Comments are whole lines starting with `;` or `#` (not after a value: key names may hold
  those characters). A line the port does not understand is reported in the console (with its
  line number) and that setting keeps its default.
* Command-line options win over the file. Runs with `--frames` or `--movie` (tests and replays)
  do not read the file: they use the defaults and their own options.

Command-line options:

* `--split-smooth`: a quality-of-life option for the split race (1 PLAYER SPLIT and two players): each half is redrawn about 30 times a second instead of about 15 (the console's about 12), with the cars' speed unchanged. Off by default: the original pacing.
* `--race-refreshes 2|3`: screen refreshes per race step. On the console the race runs slower
  than the screen: each step of the race takes 2 to 4 screen refreshes, depending on how much
  the console has to compute (2 in light scenes, 3 in most of the race), and the game moves
  everything by the number of refreshes the step took.
  * `2` (default): the game as written, without the console's slowdown (its light-scene rate,
    about 30 pictures a second).
  * `3`: the console's heavy-scene rate (about 20 pictures a second), closer to how the original
    feels.

  It applies to both races: the one-player race and the split-screen one (1 PLAYER SPLIT and the
  two-player race), where the console is slower still (4 to 7 refreshes a step).

  Other values are refused. One refresh a step is the experimental `--race-60` below.

* `--race-60` (**experimental**, off by default; `race_60` in `tg3000.ini`): the race runs one step
  per screen refresh, 60 pictures a second, the HUD redrawn every step. The game moves everything
  by the refreshes it counts, so the speed stays about the game's, but the console never ran a
  step that short and it is **not** an exact match: measured against the default, the car ends
  up about two frames of travel behind (1-4% of the distance in the seconds after
  the start, still 0.5% at 20 seconds; the 3-refresh setting differs about twice as much, ahead),
  and steering taps come out differently (as they do between 2 and 3); the message strip flashes
  twice as fast. The split race (1 PLAYER SPLIT, two players) runs as with `--split-smooth`; the
  VS race is unchanged. Details: docs/DECISIONS.md, "Experimental: 60
  pictures a second in the race".

* `--debug-report`: for testers. Each session creates `reports/<date_time>/` next to the program:
  - `inputs.txt`: every controller change, by frame (replay it with `--movie inputs.txt` and the
    options its header lists: the session's settings are written there);
  - on a stop: `stop.txt` (the message and the frame) and `wram_stop.bin` (the game's memory);
  - F12 marks a moment (a line in `inputs.txt` and the game's memory at that frame).

  Nothing is sent anywhere; the folder stays on your computer.

## In-game menu

A menu bar sits above the game's picture: **View**, **Game**, **Controls**, **Help**. The window is
taller by the bar's height, so the picture is never covered or squeezed by it. It looks like the
menu of the owner's Yu-Gi-Oh! Forbidden Memories port: a flat dark bar, the open menu in blue,
square dropdowns with check boxes, radio buttons, shortcuts in grey and sub-menus beside them, the
row under the cursor in blue. **F10** hides and shows the bar (also View > Hide menu bar;
remembered in `tg3000.ini` as `show_menu`). **F1** opens the settings panel, a framed box over the
dimmed game: its sections down the left (Video, Game, Sound, Controls, Save states, Bonus, Records, Passwords,
Codes, Cheats, About) and the open one beside them, one setting per row with its value at the
right (a check box for on / off, else the value between two small arrows; a click, Enter / A, or
Left / Right changes it). Its text grows with the window, long lines wrap, a long section scrolls,
and a narrow window shows the sections as a list first; the dropdowns' "... settings" items open
it too. **Alt+Enter** switches fullscreen at any time.

* With only the bar shown, the keyboard and the controller play the game as usual; the bar only
  takes the mouse. While a dropdown or the panel is open (or the game is paused), the keyboard and
  the controller work the menu and the game sees no buttons. Keys still held when the menu lets go
  stay ignored by the game until you release them.
* The game keeps running behind the menu unless you pick **Game > Pause game** (the bar then shows
  PAUSED and a Resume button; Esc resumes too).
* **Video:** window scale (1x to 8x), fullscreen, the menu bar, the picture filter (also View >
  Picture filter) and the CRT's curvature; applied at once. Scanlines and CRT look best at 3x or
  more. The renderer (Auto, GPU, Classic; the row also says which one draws now) applies at the
  next start.
* **Game:** pause; `split_smooth` and `race_refreshes` (see above). These two change the game's
  pacing, so they are saved and take effect the **next time the game starts**. The experimental
  `race_60` has no control here: set it in `tg3000.ini` (the menu keeps it). **Speed units:** both
  players' speed in KPH or in MPH (the game's own choice is per player, and the split race's second
  view stays MPH); set from the next race.
* **Sound:** the music's and the effects' volume (0-100%), and mute while the window is not in
  front; applied at once.
* **Controls:** change the key and the controller button for each SNES button: click it, then
  press the new key or button (Esc cancels; F1, F5, F6, F7, F9, F10 and F12 are kept for the port). Applied at
  once. A key already in use moves to the button you took it from. The panel's sections change
  with L1/R1 on a controller or Ctrl+PgUp/PgDn.
* **Save states:** the ten slots (empty, or the screen and the game time when saved), the current
  slot, Save and Load (see below).
* **Bonus:** the secret bonuses (see below); show or hide them on the bar; the Bonus B mod.
* **Records:** player 1's best lap and best race on each track, timed by the game's own race clock
  (this race's laps too); kept in `records.txt` next to the program, one table per race pacing.
* **Passwords:** every password the game shows (at the end of each system), newest first, with the
  date, where it continues, the money and the difficulty; click one to copy it. Kept in
  `passwords.txt` next to the program, so a password is never lost. On the game's PASSWORD screen,
  **Type in** enters one for you (and **Ctrl+V** the clipboard's): the port presses the controller's
  buttons over the letters, so the game checks it exactly as if you typed it; any key stops it
  (USA and European cartridges).
* **Cheats:** the game's own track select (Select in a race) and never failing to qualify, the
  switches its secret codes set, and money; for the session only, and noted in a debug report.
* **About:** version, licence.
* **Esc:** closes a dropdown or the panel, or ends a pause; with nothing open it quits, as before.

### Quick save states (F5 / F9)

**F5** saves the game as it is at that moment to the current slot, **F9** goes back to it;
**F6** / **F7** choose the previous / next of ten slots. What is saved is the port's own program as
it runs: the game's memory, the port's screens and sound player, and where the game's C code is in
its own calls, copied between two frames. Nothing is emulated (docs/DECISIONS.md, "Save states
(in-session)" and "Save states, phase 1.5"). Every screen can be saved, the championship, the shop
and the ticker included. For now:

* the states live in memory only (about 3.7 MB each): they are gone when the game quits (no save
  file yet);
* a notice on the picture says what happened ("Saved to slot 3", "Loaded slot 3", "Nothing in slot
  3", "Slot 4: Race, 0:12:34"), also in fullscreen with the bar hidden; the menu's **Save states**
  section lists the slots with the screen and the game time when each was saved, and saves or loads;
* with `--debug-report` each save and load is a line in `inputs.txt` (a session with loads cannot
  be replayed);
* loaded while the game is paused from the menu, the picture changes when the game resumes.

### Secret bonuses

After every race the game pays the place prize, then a few hidden bonuses that it never explains.
During a race the bar shows each one: **green** still yours, **red** lost for this race, **yellow**
a nitro burning on the last lap (cross the line now), and what they pay as they stand. Point at a
name for its rule. The rules, read from the game's code (the amounts come from your cartridge):

| Bonus | Credits | How to keep it |
|---|---|---|
| NITRO | 30,000 | Cross the line of the last lap with a nitro still burning |
| CARS | 70,000 | Never run into another car from behind (being hit or rubbing side by side does not cost it) |
| OBJECTS | 40,000 | Never hit an object beside the track |
| ROAD | 20,000 | Never leave the road |

They are paid whatever your place. A fifth entry of the prize table (50,000, bonus B) is never
awarded by anything in the game.

**Bonus B, a mod (not in the original game; off by default).** `bonus_b_mod=true` in
`tg3000.ini`, or the Bonus section's "Bonus B for a jump or a warp": the unused bonus B is won like
the nitro's, by crossing the last lap's line with a **JUMP** or a **WARP** active; the game's own
prize code then pays its 50,000. The bar shows it as JUMP/WARP (B with two players) only while the
mod is on. It writes one bit of the game's memory, between two frames; a debug report notes it,
and a replay of a session that used it will not match. Details: docs/DECISIONS.md, "Bonus B, a mod". **Star codes:** a star's name on the password screen takes you straight to
that star's system, and when the championship starts both players get 75,000 credits for each
race skipped (every track before that system on the difficulty's list: 31 for the last star on
normal, fewer on easy). The in-game menu's **Codes** section lists the game's own secret codes, read
from your cartridge, with what each does. The helper only reads the game's memory: it never changes what the game does.

Every change is saved to `tg3000.ini` at once (the menu rewrites the whole file, so comments you
added by hand are not kept). With `--debug-report`, each change is also noted in `inputs.txt`
(`# menu: ... at frame N`). The menu is never started in tests or replays (`--frames`, `--movie`)
nor without a real window, and there the window keeps its old size.

## Building

No prebuilt releases exist yet. Quick start (Linux or Windows MSYS2 UCRT64):

```bash
git clone --recursive https://github.com/MaChInEgUn3/TopGear3000-Recompiled.git
cd TopGear3000-Recompiled
cmake -P tools/fetch_deps.cmake
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build && ctest --test-dir build --output-on-failure
```

See [BUILDING.md](BUILDING.md) for full prerequisites, Ubuntu 20.04 notes, Windows toolchain setup, system SDL3 usage, and test commands.

## Project Layout

```text
extern/tg3000-decomp/   read-only submodule with verified C game logic
port/                   native PC port code (main.c, rom.c, sha1.c)
port/platform/          the port's side of the game's platform calls (frame loop, input, sound,
                        the tester's report)
port/screens/           each screen drawn natively from the game's memory
port/video/             the game's graphics recognised as it sends them, colours, conversion
port/sound/             the native sound player
tests/movies/           button recordings the tests replay (no game data)
tools/                  helper scripts (fetch_deps.cmake, reference memory recorder, shaders.sh)
docs/                   decisions (DECISIONS.md) and accepted design proposals (proposals/)
deps/                   fetched dependencies (SDL3, git-ignored) and Dear ImGui (deps/imgui,
                        vendored: the in-game menu)
input/                  default user ROM location (TG3000.sfc, git-ignored)
build/                  out-of-source build directory (git-ignored)
```

## Contributing

Pull requests are welcome. Never include ROM data, extracted assets, firmware, or screenshots in commits or PRs (the README's own pictures in `docs/img/screens/` are the maintainers' only exception).

Changes to the game logic itself belong in [tg3000-decomp](https://github.com/MaChInEgUn3/tg3000-decomp), not here.

## Libraries Used and Special Thanks

* [SDL3](https://github.com/libsdl-org/SDL) (zlib license) for cross-platform windowing, input, and audio
* [Dear ImGui](https://github.com/ocornut/imgui) (MIT license) for the in-game menu; a copy is in
  `deps/imgui` with its `LICENSE.txt`
* [Roboto](https://fonts.google.com/specimen/Roboto) (Apache License 2.0), the in-game menu's font
  (`deps/imgui/fonts`, with `LICENSE-Roboto.txt`)
* [tg3000-decomp](https://github.com/MaChInEgUn3/tg3000-decomp) (GPL-3.0-or-later) for the verified C decompilation of the game logic

## Legal

Licensed under **GPL-3.0-or-later** — see [LICENSE](LICENSE).

Top Gear 3000 is © 1994 Kemco / Gremlin Graphics. This is an unofficial fan project, not affiliated with or endorsed by them or Nintendo.
