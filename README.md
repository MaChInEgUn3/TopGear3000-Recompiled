<p align="center"><img src="docs/img/banner.svg" alt="Top Gear 3000: Recompiled" width="100%"></p>

<p align="center">
  <a href="https://github.com/MaChInEgUn3/TopGear3000-Recompiled/actions/workflows/build.yml"><img src="https://github.com/MaChInEgUn3/TopGear3000-Recompiled/actions/workflows/build.yml/badge.svg" alt="Build"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-GPL--3.0--or--later-blue.svg" alt="License: GPL-3.0-or-later"></a>
  <img src="https://img.shields.io/badge/platforms-Linux%20%7C%20Windows-8b5cf6.svg" alt="Platforms: Linux | Windows">
  <img src="https://img.shields.io/badge/status-beta-orange.svg" alt="Status: beta">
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
  [docs/releases-jp-eu.md](docs/releases-jp-eu.md). Measured on both cartridges (2026-12-04): the
  European one plays the intro, the title, the demos and the first race (its ticker the USA's
  picture); the Japanese one plays to and through the first race too, but its menus, intro, shop
  and ticker are not drawn yet (black: their graphics are the Japanese cartridge's own); its races are
  drawn since 2026-12-08.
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
* [3D race (experimental)](#3d-race-experimental)
* [Very Hard (a mod)](#very-hard-a-mod)
* [RetroArch shader presets](#retroarch-shader-presets-librashader)
* [In-game menu](#in-game-menu)
* [Building](#building)
* [Project Layout](#project-layout)
* [Contributing](#contributing)
* [Libraries Used and Special Thanks](#libraries-used-and-special-thanks)
* [Legal](#legal)

## Status

The project is currently at **step 4 of 4** (beta). **The current version, for Windows and Linux, is in [Releases](https://github.com/MaChInEgUn3/TopGear3000-Recompiled/releases/latest).** The executable builds on Linux and Windows x86-64 and verifies your ROM (size and SHA-1). It runs the whole game from the decomp's C at the console's frame rate, with native sound (music, effects, the race's engine and echo) and keyboard and gamepad input. The one-player championship can be played: title, menus, passwords, shop, races, results and the championship screens. The port may stop with a message where something is not checked yet.

The DSP-4 is done: every command the game sends to it is native C from the decomp, checked against the real chip; no firmware and no chip model. Known limits (the decomp's `src/dsp4.h`): a few answers that depend on the chip's history, and the second road's command in rare cases (one line value; 3 of about 5,000 runs on one track), which the decomp is still fitting.

Drawn natively, and checked pixel for pixel against the original:
- the intro (the stars, the typed text and the zoom), the title, the menus, the options, the password screens, the VS screen;
- the shop (one and two players), the ticker, the results, the championship screens and the championship lost (FAILED TO QUALIFY);
- the one-player race (road, scenery, cars and objects, HUD, pause) on all 47 tracks;
- the split-screen race (1 PLAYER SPLIT and two players), pixel-exact against the original;
- the VS race (four views, the panels and the progress bars), pixel-exact against the original;
- the game's ending (all three parts, the hard level's included) and its credits, pixel-exact against the original.

Wherever the port meets something not yet checked against the original, it stops with a message instead of guessing.

An **experimental 3D race** is in (off by default; see [3D race](#3d-race-experimental)). No
widescreen exists yet; quick save states do (F5 / F9, ten slots, kept after the game quits,
see [Quick save states](#quick-save-states-f5--f9)), and optional mods (off by default), the
largest of them **[Very Hard](#very-hard-a-mod)**, a fourth difficulty where all twenty cars race by your rules. Settings and key mapping: see [Settings](#settings).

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

The items below are **goals, not promises**:

* More quality-of-life options: an experimental 60 pictures a second in races, a higher internal
  resolution (the ones already in: the smoother split race,
  the secret-bonus helper, the picture filters, quick save states kept after the game quits, the password
  vault, track records, speed units for both players and separate music and effects volumes, all
  optional, with the original experience the default)
* The 3D race's next phase (five are in, experimental, on all three cartridges): a camera that
  leans with the car

## FAQ

#### Is this a static recompilation?
No — despite the name. "Recompiled" names the kind of native PC port. Nothing is statically recompiled from the ROM; the game logic is hand-written, readable C from [tg3000-decomp](https://github.com/MaChInEgUn3/tg3000-decomp) verified routine by routine against the original.

#### How is this related to the decompilation project?
This repository consumes [tg3000-decomp](https://github.com/MaChInEgUn3/tg3000-decomp) as a read-only git submodule pinned at a named commit in `extern/tg3000-decomp/`.

#### Is it an emulator?
No. There is no 65816 CPU, PPU, SPC700/S-DSP, or DSP-4 emulation in the port. See [Not Even 1% Emulator](#not-even-1-emulator).

#### Is the 3D race an emulator?
No. It builds its scene only from Top Gear 3000's own race numbers (the road's rows the game
computes, and its own tables of the cars and the track's objects, read by the port's race code,
which runs only in a TG3000 race) and the pictures the port already drew; its shaders take points
and colours, no tiles, maps, palettes or video memory. See docs/DECISIONS.md, "3D mode
(experimental)" and "3D mode, phase 2" to "3D mode, phase 5: hardening".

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
whiteout_mod=false
race_top5=false
race_map5=false
race_percent=false
menu_language=auto
picture_filter=sharp
crt_curvature=false
renderer=auto
internal_scale=1
speed_units=game

[video]
race_3d=off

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

[pad_alt]
up=lefty-
down=lefty+
left=leftx-
right=leftx+
a=none
...

[pad2]
...

[pad2_alt]
...

[pad3]
...

[pad3_alt]
...

[pad4]
...

[pad4_alt]
...

[players]
controller1=auto
controller2=auto
controller3=auto
controller4=auto
```

* `[game]`: `split_smooth` is the same as `--split-smooth`, `race_refreshes` is `--race-refreshes`
  (2 or 3), `race_60` is `--race-60` (experimental, `true` or `false`), `window_scale` makes the
  window 256x224 times that (1 to 8), `fullscreen` is `true` or `false`, `show_menu` shows the
  in-game menu's bar above the picture (`true` or `false`),
  `bonus_helper` shows the secret bonuses on that bar during a race (`true` or `false`),
  `bonus_b_mod` turns on a **mod, not in the original game** (`false` by default; see
  [Secret bonuses](#secret-bonuses)),
  `whiteout_mod` turns on another **mod** (`false` by default): White out, the item the original left
  unfinished, sold (180,000) after Infra-red, or at once with the shop unlock cheat; the cars just
  ahead pull over, and a second player's view goes white for a moment (docs/DECISIONS.md, "White
  out, a mod"),
  `very_hard_mod` turns on a third **mod** (`false` by default): **Very Hard**, a fourth DIFFICULTY after
  HARD in the game's OPTIONS, where all twenty cars race with your own rules, earn and buy parts, each driver in its own style; its
  championship is saved by itself in `saves/very_hard.sav` (see [Very Hard](#very-hard-a-mod)),
  `race_top5` writes the first five drivers' names on a one-player race, `race_map5` marks the first
  five cars on the race's map (the leader yellow, the others white; one or two players) and
  `race_percent` writes the fuel and the car's protection as percentages (all `false` by default),
  `menu_language` (the same as `--menu-language`) is the language of the menu and of the port's own
  messages: `auto` (the default: Portuguese where the system's first language is Portuguese, else
  English), `en` or `pt`; the game's own texts stay the cartridge's,
  `picture_filter` is how the picture is shown: `sharp` (the original), `smooth`, `scanlines` or
  `crt` (scanlines, a phosphor mask and a faint glow); it only changes the presentation.
  `crt_curvature` (`true` or `false`) bends the CRT filter's glass like a tube (GPU renderer).
  `renderer` (the same as `--renderer`, at the next start) is what draws the window: `auto` (the
  default: SDL's GPU renderer, Vulkan or Direct3D 12, with the picture filters as shaders on the
  graphics card, and, at an internal resolution of 2 or more, the one-player race's road drawn by a
  shader on the graphics card too, which takes most of that work off the processor; if it cannot
  start, the classic one), `gpu` (the same) or `classic` (SDL's default renderer, the filters and
  the larger road drawn as before). The game's picture is the same either way.
  `internal_scale` (1 to 8, the same as `--internal-scale`) draws every race's road (one player, the
  split screen, VS) and the Mode 7 pictures (the title and its launch, the intro's zoom, the ticker
  and its zoom-in) at that many times the lines and columns, up to the window's own scale: curves,
  the road's edges and its stripes, turned and scaled pictures come out smooth (1, the original, is
  the default). `speed_units` is the race's speed for both players: `game` (each player's own SPEED
  choice, the original), `kph` or `mph` (also `--speed-units`).
* `[video]`: `race_3d` (`on` or `off`, the default; the same as `--race-3d`) is the
  **experimental** [3D race](#3d-race-experimental).
* `[sound]`: `music` and `effects` are the volumes, 0 to 100 (the effects include the race's
  engine); `mute_unfocused` (`true` or `false`) silences the game while its window is not in front.
* `[keys]` takes [SDL's key names](https://wiki.libsdl.org/SDL3/SDL_Scancode) (`Space`,
  `Left Shift`, `Keypad 8`, ...), in any case, or `none` (no key).
* `[pad]` takes SDL's button names, which name the face buttons by their place on an Xbox
  controller: `a` bottom, `b` right, `x` left, `y` top. The SNES B is the bottom button, so the
  default is `b=a`. Other names: `back`, `start`, `guide`, `leftshoulder`, `rightshoulder`,
  `leftstick`, `rightstick`, `dpup`, `dpdown`, `dpleft`, `dpright`; stick directions `leftx-`,
  `leftx+`, `lefty-` (up), `lefty+` (down), `rightx-`, `rightx+`, `righty-`, `righty+`; the
  triggers `lefttrigger` and `righttrigger` (as buttons: on past a third of their travel); `none`.
* `[pad_alt]` is a second binding for each button (either one holds it); by default the left
  stick is the d-pad there. `[pad2]` and `[pad2_alt]` are player 2's, `[pad3]`/`[pad3_alt]` and
  `[pad4]`/`[pad4_alt]` players 3's and 4's (a file without them gives that player the `[pad]` and
  `[pad_alt]` ones, so an older file loads as before).
* `[players]`: `controller1` to `controller4` say which controller plays as each player: `auto`
  (the first connected one no other player has, players in order; a player keeps its controller
  while it stays connected; the default), `none`, or one the in-game menu chose (its SDL GUID,
  then its name). The keyboard is always player 1's; players 3 and 4 play on controllers only.
* **Players 3 and 4:** the game's VS MODE takes up to four players through the SNES multitap. The
  port plugs a multitap into the second port whenever player 3 or 4 has a controller (with neither,
  port 2 holds player 2's controller alone, as before); the VS menu lights one count per pad
  plugged in, up to 4 PLAYERS (the game dims the others). Tested with scripted presses only: no real third and fourth controllers have been tried
  yet.
* Comments are whole lines starting with `;` or `#` (not after a value: key names may hold
  those characters). A line the port does not understand is reported when the game is started from a terminal
  (with its line number) and that setting keeps its default.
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

* `--race-3d on|off` (**experimental**, off by default; `race_3d` in `tg3000.ini`): the
  [3D race](#3d-race-experimental).

* `--debug-report`: for testers. Each session creates `reports/<date_time>/` next to the program:
  - `inputs.txt`: every controller change, by frame, players 2 to 4 as `2:`, `3:` and `4:` lines
    (replay it with `--movie inputs.txt` and the options its header lists: the session's settings
    are written there; players 3 and 4 are replayed when they were plugged in at the start);
  - on a stop: `stop.txt` (the message and the frame) and `wram_stop.bin` (the game's memory);
  - F12 marks a moment (a line in `inputs.txt` and the game's memory at that frame);
  - with the 3D race on, a `# 3d:` line in `inputs.txt` each time a race picture is shown in 2D
    instead, with the reason, and when 3D draws again.

  Nothing is sent anywhere; the folder stays on your computer.

## 3D race (experimental)

**Off by default; in the downloads since v0.2.0-beta.** Video > **3D race (experimental)** (or `[video] race_3d=on`, or `--race-3d
on`) draws the race as a real 3D scene instead of the SNES's flat road picture, seen from behind
and a little above the car (behind and above the game's own camera, looking slightly down on the
road; since 2026-12-10 closer than before, so the car is bigger). The
one-player race, the split race (1 PLAYER SPLIT and the two-player race) and the VS race (VS MODE,
1 to 4 players: always four views) are drawn this way; in the split race each half, and in the VS race
each of the four views, is its own 3D scene, from that player's own road and cars:

* **The road** is built every frame from the road's rows the game itself computes for its own
  picture (where the road is, how high and how far, 27 rows ahead), and 32 more rows past them
  worked out from the same track data (a few moments later the game computes those rows itself, and
  a test checks they are the same): its lanes, edges and stripes in the game's colours, the second
  road (forks, coloured lanes, the finish line), and the ground out to the sides.
* **The cars, the roadside objects and the scenery** stand in the scene as flat cards made from the
  game's own pictures (the ones the port already draws from your cartridge). Each car and each
  roadside object is its own card, whole, at its own distance, taken from the game's own tables
  of the cars and the track's objects: a car behind another stays behind it, even when the camera
  sees both.
* **The sky and the HUD** are the game's own, as in the normal picture.

The game itself does not change: the same race, timing, sound and controls; only the picture is
different (a test checks the game's memory is byte for byte the same with 3D on and off). It needs
the **GPU renderer** (Vulkan or Direct3D 12). Everything it cannot draw yet shows the original
picture: the classic renderer, for one. The European and Japanese cartridges are drawn in 3D too
(their races measured the same as the USA's). Right after a quick save is
loaded in the split race or the VS race, a view can show the original picture for a moment, until
the game draws it again. The race's messages ("7TH", "RECHARGE!") are the game's HUD text and
stay flat on the picture like the rest of the HUD. With `--debug-report` the report says when and
why (`# 3d:` lines).

**The camera** is yours to choose: Video > **3D camera** (or `[video] race_3d_camera=`, or
`--race-3d-camera`): **Chase** (behind and above the car, the default), **Low chase** (closer and
lower), **High** (far above, the road's bends seen from the air) or **Original view** (`game`:
the game's own camera; the 3D picture then lies over the original one, and the road ends where the
game's does). With the others the road, with its roadside objects and cars, goes on about twice as
far as in the game's own picture. Far away the stripes of the road and the grass blend into their
mean colour, so they do not shimmer.

The cards are still flat pictures (a car seen from a higher camera shows the same side the game
draws). How it works, what is exact and what is approximated, and why it is not an emulator:
docs/DECISIONS.md, "3D mode (experimental)" and "3D mode, phase 2" to "3D mode, phase 5: hardening".

## Very Hard (a mod)

**Not in the original game, off by default.** A fourth difficulty after HARD, made to be hard without
cheating: all twenty cars race by the same rules, yours included. The same parts give the same speed,
theirs and yours, and nobody is faster by name.

**How to play it**
1. In the menu above the picture, turn on **Race > Very Hard mod** (or `very_hard_mod=true` in `tg3000.ini`).
2. In the game's OPTIONS, press DIFFICULTY past HARD until it says **VERY HARD**.
3. Start a championship. It is saved by itself after each race, in `saves/very_hard.sav`: there are no
   passwords here, and the menu's PASSWORD becomes **CONTINUE**. When you update the port, copy the
   `saves` folder next to the new program.

Finish a race out of the first ten and CONTINUE takes you back to that race; end a system out of the
first five and it takes you back to where that system began.

**The rivals**
* Nineteen drivers with careers: all begin with your car, win prizes and secret bonuses, and buy parts
  and items at your prices. Some spend at once, others save for a bigger part.
* Each name has a style of its own, the same in every championship: what it buys, how it starts, when it
  burns its nitros.
* They need what you need: they use the fuel and repair lanes, run dry, miss bends, and hit signs and trees.

**The race**
* Twice the laps of Hard (at most 8), on the same 47 tracks. You start the first race last; the rivals'
  places in it are drawn by lot.
* **The shield matters.** Every fifth of it lost takes a tenth of the speed. At half, the nitro and every
  item fail until it is repaired. In a bump, the car with the worse shield loses more.

**The money**
* No prize is under 30,000, for any of the twenty.
* Money you find on the road is paid to every rival too.
* An old part is worth half its price towards the next one.
* At a system's end, the ten last get some help, never as much as the tenth won.

**The shop**
* The **Infra-red** is sold early, with the Jump, for 40,000.
* The **Fuel pump** is the item the cartridge left unfinished ("White out"), sold with the Jump for
  180,000. Its owner gets twice the fuel from a fuel lane, but half the repair from a repair lane. It works
  by itself, and stops while half the shield or more is gone. (The European and Japanese cartridges keep
  the name "White out".)

A tip: do not hold the throttle during the countdown. Press it when the light says GO, or the car stands
still for a moment. The whole design, with the measurements: docs/DECISIONS.md, "Very Hard, a mod".

## RetroArch shader presets (librashader)

Off by default: the finished picture can be drawn through a RetroArch shader preset (`.slangp`)
by [librashader](https://github.com/SnowflakePowered/librashader). It works out of the box: the
program ships with the library beside it (`librashader.dll` next to `tg3000.exe`; on Linux
`librashader.so` beside the program or wherever the system looks) and a small set of CRT presets in
the `shaders/` folder next to it.

To pick one: open the menu, Video > Picture filter, and click one of the seven by name (CRT Geom,
CRT Lottes, CRT Easymode, CRT Aperture, CRT Hyllian, CRT Pi, zfast CRT); "Other RetroArch preset..."
opens the file dialog for a preset of your own. The same can be done without the menu: set
`[game] slang_preset=` in `tg3000.ini` to a preset file (a path relative to the program, such as
`shaders/crt/crt-lottes.slangp`, is found beside it), or give `--slang-preset FILE`. More presets come from the RetroArch slang-shader collections (for example
[slang-shaders](https://github.com/libretro/slang-shaders)); what is shipped is listed in
`shaders/README.md`. If the library or the preset is missing or fails, the game goes on with its
own filters, and says why once. A preset replaces the picture filter; choosing a filter turns it
off.

## In-game menu

A menu bar sits above the game's picture: **Game**, **Video**, **Sound**, **Race**, **Extras**,
**Controls**, **Help**. The window is taller by the bar's height, so the picture is never covered
or squeezed by it. It looks and works like the menu of the owner's Yu-Gi-Oh! Forbidden Memories
port: a flat dark bar, the open menu in blue, square dropdowns with check boxes, radio buttons,
values and shortcuts in grey, sub-menus beside them, and the row under the cursor in blue. Every
setting is a row of a dropdown; a row's longer explanation shows beside it when the mouse rests on
the row a moment, or at once when the keyboard or controller cursor is on it. One row is lit at a
time: the one under the mouse, or the cursor's after a key or the d-pad. A click on the bar works
even while another window is in front. There is no settings panel: only the controls editor, the
track records and About open a box of their own.

* **Opening it:** the mouse; **F1**; or on a controller the **Guide** button, or **Back + Start**
  together. Then the arrows or the d-pad move through the dropdowns and their sub-menus, Enter or A
  chooses, Esc or B goes back. **F10** hides and shows the bar (remembered as `show_menu`); F1 and
  the controller still open the menus while it is hidden. **Alt+Enter** switches fullscreen at any
  time.
* With only the bar shown, the keyboard and the controller play the game as usual; the bar only
  takes the mouse. While a dropdown or a box is open (or the game is paused), the keyboard and the
  controller work the menu and the game sees no buttons. Keys still held when the menu lets go stay
  ignored by the game until you release them.
* **Game:** pause (the bar then shows PAUSED and a Resume button; Esc resumes too); save and load a
  state (F5 / F9) in the current slot, the current slot (F6 / F7), save to or load from any of the
  ten slots (each shows the screen and the game time it holds); reset; the **language** of the menu
  (English or Brazilian Portuguese); quit.
* **Video:** window scale (1x to 8x), fullscreen, the menu bar, the picture filter, the CRT's
  curvature, the internal resolution, the experimental 3D race and its camera, and the renderer (Auto, GPU, Classic: next start; the
  sub-menu says which one draws now). Applied at once and saved to `tg3000.ini`.
* **Sound:** the music's and the effects' volume (0 to 100%, in tens), and mute while the window
  is not in front.
* **Race:** the secret bonuses on the bar; the Bonus B, White out and Very Hard mods (not in the original
  game); the top 5 on the picture and on the map; fuel and protection in %; speed units
  for both players (from the next race); and the pacing, which waits for the **next start** (marked so): the smoother split race, the race
  pacing (2 or 3 refreshes a step) and the experimental 60 pictures a second. The last row says
  what is in effect now.
* **Extras:** the secret bonuses' rules and amounts (and this race's state), the game's own codes
  and the passwords the game showed (newest first; also in `passwords.txt`; a click copies one,
  or, on the game's PASSWORD screen, types it in for you, as does **Ctrl+V** the clipboard's: the
  port presses the controller's buttons over the letters, so the game checks it as if you typed it;
  any key stops it; USA and European cartridges),
  the track records (a box: player 1's best lap and race on each track, by the game's own race
  clock; kept in `records.txt`, one table per pacing), and the cheats (the game's track select,
  never failing to qualify, money; this session only, noted in a debug report; and the
  whole shop unlocked: from the next shop on, every part and upgrade a championship ever offers,
  at its normal price, your progress unchanged; kept in `tg3000.ini`, `[cheats] shop_unlock`, off
  by default).
* **Controls:** the controls editor, and both kinds of bindings back to the defaults.
* **Help:** the keys, and About (version, licence).
* **Esc:** closes a dropdown or a box, or ends a pause; with nothing open it quits, as before.

### Controls editor

**Controls > Keyboard and controllers...** opens it, after the Forbidden Memories port's controls
window:

* **Keyboard** and **Controller** tabs and a **Player 1 | 2 | 3 | 4** switch at the top ("Unsaved
  changes" shows there too; in a narrow window the switch takes a line of its own, and reads P1 to
  P4 when even that is too narrow). The keyboard always plays as player 1.
* **Controller:** which one plays as this player: *Automatic* (the first connected one no other
  player has; a player keeps its controller while it stays connected), *None*, or one
  of the connected controllers by name; its state at the right (Connected, Not connected, No
  controller found).
* The bindings grouped as D-pad, face buttons, shoulders and system. A controller binding has a
  **main** and an **alternate** input, so the d-pad and the left stick (the default alternate) can
  both drive a direction; stick directions and the triggers can be bound as buttons. An input held
  now shows green. A large window also shows a SNES pad whose buttons can be clicked.
* **Rebind:** double-click a cell, or select it and press Enter / A or Rebind. Release everything,
  then press the new key or input within 10 seconds; Esc, a click, the window losing focus or the
  controller going away cancel. F1, F5, F9, F10, F12, Esc, a modifier alone and key combinations
  are refused. An input another button already has asks first: **Move binding** or Cancel.
* **Clear** (or Delete) empties a slot; **Restore defaults** asks first; nothing is saved until
  **Apply** or **OK**; **Cancel** or Esc with unsaved changes asks whether to keep editing, discard
  or apply.

### Quick save states (F5 / F9)

**F5** saves the game as it is at that moment to the current slot, **F9** goes back to it;
**F6** / **F7** choose the previous / next of ten slots. What is saved is the port's own program as
it runs: the game's memory, the port's screens and sound player, and where the game's C code is in
its own calls, copied between two frames. Nothing is emulated (docs/DECISIONS.md, "Save states
(in-session)", "Save states, phase 1.5" and "Save states, phase 2"). Every screen can be saved,
the championship, the shop and the ticker included.

* The slots are **kept after the game quits**: each is a file of about 3.7 MB in a `states`
  folder next to `tg3000.ini` (`slot1.tgstate` ... `slot10.tgstate`, and a `key` file), loaded
  back in the next session. A state is the program's memory, so it only works with **the very
  same program file and cartridge**: after an update (or another build, or another cartridge)
  the old slots are refused with a notice ("Slot 3 was saved by a different build") and nothing
  changes; save again. A file copied from another computer or changed by hand is refused too
  ("Slot 3 is damaged (or was made on another computer)"): never load a state someone else made.
* To keep a state in the same place in every run, the program turns off Windows' and Linux's
  address randomisation for itself (a protection against exploits); a build with
  `-DTG3000_STATE_FILES=OFF` keeps it, and its slots last only while the game runs.
* a notice on the picture says what happened ("Saved to slot 3", "Loaded slot 3", "Nothing in slot
  3", "Slot 4: Race, 0:12:34"), also in fullscreen with the bar hidden; the menu's **Game**
  dropdown lists the slots with the screen and the game time when each was saved, and saves or loads;
* with `--debug-report` each save and load is a line in `inputs.txt` (a session with loads cannot
  be replayed);
* loaded while the game is paused from the menu, the picture changes when the game resumes.
* F5, F6, F7 and F9 are the port's own keys: the controls editor refuses them for a game button.
* **Game > Reset game** starts the game over from its first screen, like the console's reset
  button (one more click confirms). Your settings and the ten slots stay; progress not kept in a
  password goes (docs/DECISIONS.md, "Reset"). The reset's own snapshot is never written to disk.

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
normal, fewer on easy). The in-game menu's **Extras > Codes** lists the game's own secret codes, read
from your cartridge, with what each does. The helper only reads the game's memory: it never changes what the game does.

Every change is saved to `tg3000.ini` at once (the menu rewrites the whole file, so comments you
added by hand are not kept). With `--debug-report`, each change is also noted in `inputs.txt`
(`# menu: ... at frame N`). The menu is never started in tests or replays (`--frames`, `--movie`)
nor without a real window, and there the window keeps its old size.

## Building

Ready-made programs are in [Releases](https://github.com/MaChInEgUn3/TopGear3000-Recompiled/releases/latest). To build it (Linux or Windows MSYS2 UCRT64):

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
port/third_party/       third-party files kept in git (librashader's C headers; slang-shaders:
                        the RetroArch presets shipped, copied to shaders/ next to the program)
deps/                   fetched dependencies (SDL3, librashader, git-ignored) and Dear ImGui
                        (deps/imgui, vendored: the in-game menu)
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
