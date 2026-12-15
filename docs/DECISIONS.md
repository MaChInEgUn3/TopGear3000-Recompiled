# Decisions & confirmed facts

Single source of truth for the port's scope and decisions. Dates are absolute.

## Scope (2026-11-24)

- **Separate repository from the decomp.** `extern/tg3000-decomp` is read-only here, pinned as a submodule at a named commit (currently `7bf46c9`; earlier `b0299fe`, earlier `b0c341a`, earlier `14af9dd`, earlier `bdd54f6`, earlier `2a2adcb`, earlier `285154e`, earlier `19a0c85`, earlier `abd0622`, earlier `e2bc2a0`, earlier `8538b38`, earlier `7dcb1ec`, earlier `5d5c653`, earlier `c41cc43`, earlier `21ab269`, earlier `122b88d`, earlier `8b444c4`, earlier `809e143`, earlier `27aa5bd`, earlier `172b5a2`, earlier `83bd0bb`, earlier `d6beefc`, earlier `5a81f9b`, earlier `6558276`, earlier `3e9e6d3`, earlier `e597971`, earlier `5859e51`, earlier `91f7745`, earlier `2f71089`, earlier `f8256cd`, earlier `1b9e6aa`, earlier `20a8d34`, earlier `38186d4`, earlier `2053ba1`, earlier `3644e2c`, earlier `99dd5a6`, earlier `e106256`, earlier `fb43adc`, earlier `148a49d`, earlier `081081d`, earlier `8d66b47`, earlier `17ee1d6`, earlier `17dab56`, earlier `e152ffc`, earlier `6c6bd22`, earlier `6ec8da5`, earlier `ca47c97`, earlier `0aa501a`, earlier `7f1daa4`, earlier `0e2a6af`, earlier `edddd50`, earlier `416560f`, earlier `d0eaf01`, earlier `9bc4a9a`, earlier `d92e6e6`, earlier `506cc7d`, earlier `6755322`, earlier `23be63d`, earlier `63e1df5`, earlier `f3f7d5a`, `372d471`, `b284d72`, `e45e619`, `b67f44e`, `2d72646`, `e966da4`, `92d4d5a`, `77b8ebd`, `49b5583`, `2ade543`, `f84afeb`, `8238cd1`, `75e8d14`) and bumped explicitly. Requests for changes in the decomp go to the list `tg3000-port-requests` in the claude-mem work state, and the owner is told; never direct edits in `extern/`.
- **"Not even 1% emulator" in the shipped game.** No CPU (65816), PPU (video chip), SPC700/S-DSP (sound), or DSP-4 model in the port. Video and sound are drawn and played natively from the data the game builds in RAM, with per-screen drawing code. The DSP-4 math becomes native C.
  - **Litmus test:** if the video or sound code could show or play *another* SNES game given its memory, it is an emulator and forbidden.
  - **Allowed:** converting cartridge graphics/colours to ordinary images, drawing from game-built RAM data (tile maps, sprite list, palette, the per-line road table) with own drawing code per screen type.
  - **Forbidden:** code that takes video register, VRAM, or HDMA-channel writes and reproduces the chip.
  - **Grey zone (owner decides when reached):** per-line effects.
  - **Sound:** same rule — nothing runs the sound CPU program; music and sound effects are rewritten natively.
- **No game data in git.** No ROM, no extracted graphics or sounds, no firmware, no screenshots (one exception, the owner's decision of 2026-12-02: a few pictures of the port itself running, for the README, in `docs/img/screens/` only). Pictures that are not the game's are allowed where they belong: the port's own icon art (`port/res/`) and the colour lookup pictures of the vendored RetroArch presets (`port/third_party/slang-shaders/`); the CI's game-data check skips those three folders. The port reads the user's legally obtained ROM at run time (`1048576` bytes, no copier header, SHA-1 `058aadf1ee719cb9e0c7333e665797f990a6381d`). `dsp4.rom` is never needed.
- **Licence:** GPL-3.0-or-later.

## Build and toolchain (2026-11-24)

- **CMake + SDL3 (`release-3.4.16`, pinned).** Fetched into `deps/SDL3` by `cmake -P tools/fetch_deps.cmake` (a permanent ignored folder), or provided by the system via `-DTG3000_SYSTEM_SDL=ON`.
- **Why SDL3:** current major version of SDL (SDL2 is in maintenance); provides one thin cross-platform layer for windowing, input, and audio streams. Built from source in `deps/SDL3` so the build does not depend on distros shipping SDL3 packages (the Ubuntu 20.04 used for the Linux check has no SDL3 package), and linked statically so the Windows `.exe` is self-contained.
- **Compilers:** GCC or Clang only (C11). MSVC is explicitly rejected in `CMakeLists.txt` because the decomp C uses `__builtin_trap()`. On Windows, the supported toolchain is MinGW-w64 UCRT (`-static` link flags so `tg3000.exe` runs standalone).
- **Decomp compile check:** `extern/tg3000-decomp/src/*.c` is built as a static library `tg3000_logic` (with `-Wall -Wextra`, without `-Werror`) and not yet linked into `tg3000`, proving the pinned C compiles cleanly on both Linux and Windows.

- **Checked (2026-11-24), decomp at `2ade543`, then again at `f84afeb`:** Windows 11 with WinLibs MinGW-w64 GCC 16
  (UCRT), and Linux in WSL Ubuntu 20.04 with GCC 9 and CMake 4.5 from Kitware: all of
  `tg3000_logic` and `tg3000` build without warnings, `ctest` passes and `--check-rom` accepts the
  ROM. The Windows `.exe` imports only system DLLs. The CI workflow's first run (push of
  `69adbec`, run 45504114049) passed on both jobs, Linux (ubuntu-latest) and Windows (MSYS2
  UCRT64).

## Platform layer: proposed, then accepted (2026-11-24)

- `docs/proposals/video-layer.md` (PROPOSED). Measured first: the decomp's screens run on the
  PC from zeroed memory (`title_card_show` returns by itself at frame 240); screens block inside
  `platform_wait_vblank`, so the game owns the loop and the port lives at that frame boundary;
  the menus' graphics arrive as whole decompressed blocks or direct ROM addresses.
- Requests filed for the decomp (claude-mem list `tg3000-port-requests`, owner told):
  1 the boot and top-level dispatcher in C; 2 `tg3000_unported` passing its name to the
  platform; 3 (enhancement) the ROM source of decompressed uploads.

## Platform layer: background (2026-11-24)

- The decomp's `src/platform.h` is shaped like the SNES chips on purpose so its verification bench can compare against the original ROM.
- The port needs a higher-level platform layer above it at the level of game data (not SNES MMIO/VRAM). That design will be proposed to the owner before it is written (Step 2).

## Name, visibility and inputs (2026-11-24, owner's decisions)

- **Repository:** `github.com/MaChInEgUn3/TopGear3000-Recompiled`, public (the owner picked
  the name; public like the decomp). "Recompiled" names the kind of port, not the technique:
  nothing is recompiled from the ROM; the logic is the decomp's readable C, and video and
  sound are rewritten natively. The README says so.
- **Inputs:** the user's ROM goes in `input/TG3000.sfc` (ignored); the port looks there
  first. `dsp4.rom`, when present, sits in `input/` too and is never read by the port.
- **Commit identity:** the account's GitHub noreply address, as in the decomp.
- **READMEs (owner, 2026-11-24):** `README.md` in English, the universal default, with
  `README.pt-br.md` as its Portuguese twin and a language switch, like the decomp. Structure
  follows the best-known native PC ports (Zelda64Recomp): no-assets notice, contents, status,
  system requirements, planned (goals only), FAQ, building (full guide in `BUILDING.md`, English),
  credits, legal. Only what exists today is claimed. The banner (`docs/img/banner.svg`) is
  original drawing and text, no game art.
- **Local notes:** `notes/` (excluded through `.git/info/exclude`) holds unverified research
  summaries; facts move into this file only once checked against the source.

## Video layer: the owner's answers (2026-11-24)

`docs/proposals/video-layer.md` is accepted. Its three questions, answered by the owner:

1. **Per-line effects.** Owner, verbatim: "chama o advisor e vá pelo melhor caminho seguindo a
   regra de sem emular nada". **Delegated under the rule**, read with the owner's own criterion
   ("drawing each line from a table the game computed is the game's effect; a general per-line
   register mechanism is the chip"), case by case:
   - the screen's code is written against the format the game's own routine writes into RAM
     for that table, never against the chip's general table grammar;
   - test: if the code would still work pointed at another table or another target, it is the
     general mechanism and is not allowed;
   - which layer scrolls and how the colour combines are written in that screen's code (the
     register calls stay ignored);
   - if an effect can only be done by implementing the general format, stop and report;
   - every per-line effect done is listed in the step's report, so the owner can veto it.
2. **The per-screen graphics table.** Owner, verbatim: "é 0% emulado sem trapacear". Read as
   the yardstick, not a blank cheque: the drawing code understands only what this game's
   routines write. So: nothing indexed by a video-memory address (named roles: background, text
   drawings, object drawings); one function per kind of screen, with no mode or layer
   parameters; pictures converted from the cartridge blocks at start-up, never decoded from the
   uploaded bytes; the text map read only through the fields the game's text routine uses
   (anything else stops with a message); objects from the game's object table where it exists,
   rather than its chip-format copy; the ignored platform functions all in one file with empty
   bodies, so review is trivial. Screens that share the background still get one table each
   (their drawings and objects differ).
3. **Picture size.** Owner: no preference. Chosen: the original 256x224, scaled to the window.

## The frame boundary in code (step 2, 2026-11-24)

- **Decomp bumped to `8238cd1`** (from `f84afeb`): composed rows (screens whole) and DSP-4
  measurements; nothing in `platform.h` changed.
- **`port/platform/`** answers all 71 `platform.h` functions as the accepted proposal says:
  `ignored.c` (register-style and per-line calls, empty bodies, one file), `video_events.c`
  (graphics and palette uploads, empty until step 4), `input.c`, `frame.c`.
- **`platform_wait_vblank`** pumps SDL events first (so the game's frame code reads this
  frame's input), then runs the game's frame code (the JML at `$0000`, then `nmi_prologue` and
  the word at `$0008` through a fixed table; the two-task menus' target, the race's handler and
  anything unknown stop with a message), presents a black frame, and paces at 60.0988 frames
  per second. Quit is a long jump back to `port_run`.
- **Pacing uses `SDL_DelayPrecise`.** Measured inside the frame boundary on Windows (240-frame
  windows, 1,200 frames): both delays keep the average at 16.639-16.641 ms per frame, but with
  `SDL_DelayNS` single frames ranged 11-22 ms in a quiet window, and with `SDL_DelayPrecise`
  16.1-17.2 ms. Both runs had one system stall (a 48-60 ms frame, made up by the next ones).
- **Known difference from the console:** the game's frame code runs only at the game's frame
  waits. On the console the NMI can land mid-routine; the decomp records one case (glue-3: an
  NMI during the VS screen's graphics unpacking, with the menus' target still live). The port
  does not reproduce that preemption; the decomp's bench still replays the original
  interrupts for composed rows, so it gives no C-only frame order to copy.
- **Controls:** arrows, Z/X/A/S = B/A/Y/X, Q/W = L/R, Enter = Start, Right Shift = Select,
  Esc = quit; the first gamepad by SNES button positions (left stick as D-pad, half dead zone).
  No multitap: the game reads pads 2-5 as absent (since 2026-12-05, "Players 3 and 4 (the multitap)": a
  multitap when player 3 or 4 is plugged in). The path from controller 1 into the game is
  tested with a scripted press (`--press`): the password display, which waits for any button,
  returns at frame 181 after a press at frame 120, and does not return without it. Real keys
  and gamepads are wired but not yet exercised (nothing is visible to press against).
- **Until the decomp's boot and dispatcher are C** (request 1), `--screen` picks which screen
  function runs from zeroed memory plus `interrupt_vectors_init()`.
- **Checked:** Windows (GCC 16) and Linux (WSL Ubuntu 20.04, GCC 9): no warnings in `port/`;
  `ctest` passes. Its game tests (`game_smoke_title_card`: the title card must return by
  itself, and does at frame 240 as the throwaway recorder measured; `game_smoke_password_press`)
  run only where a ROM is present: CI reports them skipped. VS and options run 240-360 frames
  and quit cleanly; a bad screen name stops with its message. On Windows, `--check-rom` takes
  about 0.8 s and reaching the first frame about 2.8 s: about 2 s go to starting SDL, the window
  and the renderer, not broken down further.

## Sound: proposed, then accepted (step 3, 2026-11-24)

- `docs/proposals/sound.md` (PROPOSED). Part A, the loading interface, asked of the decomp as
  request 4 (three calls at the level each assembly routine already has in hand, so its bench
  can check them; the port names blocks by a fixed table of destinations and stops on anything
  else). Part B, the native player, waits for one owner ruling: how close the mixer may follow
  the sound chip (options a/b/c; recommended b).
- Request 5: a bench measurement of the driver's output per voice (note, pitch, volume per
  tick), the reference for the native sequencer.
- Until request 4 is done, no screen of the port loads sound: the loading routines are assembly.
- Driver tables and game sound data are never reproduced in the repository (source or docs);
  the port reads them from the cartridge. The research notes and tools stay in `notes/sound/`.

## Sound: the owner's questions (2026-11-24)

The mixer question of `docs/proposals/sound.md` went back and forth; the owner's words, verbatim:
"Qual a melhor decisão seguindo a regra do 0% emulado?", then "Qual a opção que deixa perfeito
com o original mas sem emular?", then "é que a gente tava fazendo o desasembly do chip DSP-4, não
rola de fazer parecido?", "e porque não?", and "porque não fazemos o desasembly do S-DSP igual
estamos fazendo com o DSP-4?".

- **Answered:** the sound driver (the Gremlin program the game sends to the sound processor) is
  the DSP-4's counterpart: game-specific logic, read from the cartridge and rewritten in C, checked
  against the original on the bench (request 5). The S-DSP is the console's fixed mixing circuit,
  the PPU's counterpart: it has no program to disassemble, and C that reproduces its behaviour
  exactly is a model of the sound chip, which the Scope rule forbids. Bit-identical sound without
  that is not possible; indistinguishable by ear is the aim.
- **The rule, kept for now:** at load, the cartridge's sound data become ordinary units (PCM audio,
  envelope times and levels, frequencies, echo delay in ms; the few format constants these
  conversions need sit in one file); while playing, our own mixer with our own interpolation,
  envelope curves and echo, tuned against recordings of the original made on the bench until no
  difference can be heard; only the envelope shapes the game's instruments use, anything else
  stops with a message.
- **To revisit after listening:** when the menus' music plays, the owner compares it with the
  original. If the owner hears a difference they do not accept, the exception for the mixer is decided
  then (swapping the mixer is cheap: the sequencer and conversions are shared by both options).

## The title card drawn natively (step 4, 2026-11-24)

- **The first screen the port draws:** the title card (`title_card_show`: KEMCO logo, "presents",
  the TOP GEAR 3000 logo, the copyright lines). It matches the original **pixel for pixel**: the
  port's frame 119 of the screen against frame 180 of the decomp bench's `explore_options.txt`
  movie (the title card runs there from frame 61 to 300), 0 of 57,344 pixels different.
- **How, under the rule:**
  - `port/video/convert.c`: every format conversion (planar tiles to colour numbers, the game's
    BGR555 colours to RGBA), in one file;
  - `port/video/assets.c`: a catalogue of named cartridge blocks, unpacked at start-up with the
    decomp's own `decompress` and recognised by content (hash) or ROM address when the game
    uploads them; nothing is kept by video address (two exceptions since 2026-11-30: the
    race's objects' drawings, "The race's objects drawn", words `$0000-$1FFF`, `$0000-$2FFF` in
    mode 1 since 2026-12-01, and the race HUD's tile `$157`, "The race HUD's left-over tile"); the game's "clear all graphics" (a 64 KB
    fill) unloads them;
  - `port/video/palette.c`: the screen's 256 colours as the game sets them (named palette blocks
    and the colours it writes one by one; the title card zeroes 48 colours its background
    picture uses, which is why the picture has black parts);
  - `port/screens/title_card.c`: one function for this screen. Background picture (drawings
    `$96:EE52` + arrangement `$85:FA8B`, built once as a 256x256 colour-number image; the
    arrangement's rows 27-31 do not exist and are entry 0, as on the console after the game
    clears video memory), then the text from the game's map at `$7F:0000` (tiles 128-166 of
    `$87:F861`; all entries "in front"), then the objects from the game's object table (16x16,
    `$87:F5BC`, priority 2). Anything else stops with a message.
- **Positions:** the background sits 64 lines down and 4 pixels right: the screen set-up at
  `$8A:C4B0` scrolls it by -4 horizontally and `title_card_show` by -65 vertically, and the
  game's convention puts a vertical scroll of -1 at the top line (its text layer). Objects at
  their table's Y. Found by comparing pictures, region by region.
- **Brightness** (`$019B`, 0-15, the game's fade): linear, `c * b * 17 / 256`. During fades the
  bench's picture differs by at most 1 in 255 per colour channel (cause not established).
  Timing, measured: the game's brightness value steps on the same frames in both (it is the
  game's own C); the bench's picture of step n shows the value the game held at step n-2, the
  port's picture shows the value of its current frame. So the port's fade can appear up to 2
  frames earlier than the bench's picture. Whether that is the bench's dump timing or a real
  display latency of the console is not established.
- **Regression test:** `game_picture_title_card` checks the fingerprint (FNV-1a 64 of the RGB
  picture) of that frame; only the hash is in the repository. `--shot F PATH` (PATH `-` = no
  file) prints it and saves a BMP for local comparison (pictures stay outside the repo, under
  the excluded `notes/`).
- **The window:** the picture is scaled with nearest-pixel sampling (SDL3's default is
  linear); `--shot` also reads the window back and checks each game pixel is a solid block:
  768x672 at (0,0), 0 mismatched pixels, with the real Windows video driver and the dummy one.
- **The screen's colours** are the one table the port keeps that the chip also keeps. It holds
  only named cartridge palettes (catalogue checked by address and size; an unknown one stops),
  plus single colours the game writes; uploads from game RAM are ignored (screens that keep
  their colours in RAM are drawn by reading that RAM). Owner told; the owner's call.
- **Which screen is drawn** comes from roles: background drawings, background arrangement,
  text drawings, object drawings each hold the block the game uploaded last; the title card is
  drawn while its four blocks hold them. Test `game_screen_sequence`: title card then password
  display in one run; once the password display loads its own blocks the port stops drawing the
  title card. Its other screens still show black.
- **Per-line effects done:** none (the title card has none).

## The password display drawn natively (step 4, 2026-11-25)

- **The second screen, identical to the original pixel for pixel:** the player's password shown
  (`password_show`), frame 137 of the screen against the decomp bench's picture of step 41208 of
  `autopilot_60k.txt`: 0 of 57,344 pixels different.
- **Same game state as the original:** the shown password depends on the player's progress, so
  the port starts from the original's own game memory, saved on the bench at the end of step
  41070 (the original enters `$8A:BE2E` at step 41071, found by the WRAM stream and by a
  one-off program-counter print in a separate local copy of the bench, reverted afterwards).
  New test option `--wram FILE` (a 128 KB memory image; local, never in git; tests using it are
  skipped where it is absent).
- **What the screen uses (measured):** the menus' common background picture, unshifted
  vertically (scrolls -4 / -1) and with its whole palette (the stars and nebula the title card
  blacks out); text drawings `$88:8601` (186 tiles, first tile number 256), palettes `$8A:C658`
  and `$85:FA37`; text entries all in front, some flipped horizontally or vertically; no
  objects (the sparkles are part of the picture); no per-line effects.
- **One function for both screens:** `port/screens/menu_screen.c`, "the menus' text screens",
  with one table of measured facts per screen (blocks per role, picture shift, text tile range,
  blank entry, flips allowed, objects or none). Anything a table does not allow stops.
- **Known difference, measured:** the screen comes up about 10 frames earlier in the port (its
  first per-frame text map upload at frame 36 of the call against 46 steps on the bench).
  Hypothesis, not measured: the port unpacks the graphics at once where the console spends
  frames on it. The pictures once lit are identical.
- **Test:** `game_picture_password_show` (fingerprint of frame 137 from the saved memory).
- **Per-line effects done:** none.

## The options menu drawn natively (step 4, 2026-11-25)

- **The third screen, identical to the original pixel for pixel, glow included:** the main
  options menu (CHAMPIONSHIP / VS MODE, `options_screens(0)`), started from the original's memory
  saved at the end of step 2955 of `explore_options.txt` (entry at step 2956, found by the WRAM
  stream and a one-off program-counter print in the separate bench copy, reverted). Frames 132
  and 133 of the call match the bench's pictures of steps 3100 and 3101 with 0 of 57,344 pixels
  different each (the item under the cursor pulses every frame).
- **What it uses (measured):** the menus' picture (scrolls -4/-1); text drawings `$88:FEC3`
  (first tile 128, not visible here) and `$88:F87F` (first tile 256), all text palette 7 and in
  front; the cursor box: 30 objects, 8x8, priority 3, drawn with 97 words the game writes one by
  one from ROM `$8A:C8E4` (`text_tiles_put_0`), recognised by content (the run's length and hash)
  like the blocks; the whole palette `$8A:C658`.
- **Text drawings now have two roles,** by the tile number their block starts at (128 or 256):
  the menus load two text blocks at once. This "tile range -> block" mapping is the point closest
  to the line; only measured ranges are accepted.
- **The first per-line effects (listed for the owner's veto), both on the text layer only, in
  one options-only function:**
  1. **Item centring:** the game's table at `$0D00` (76 lines, then 7 bands of 24 lines) holds
     one horizontal offset per band, written by `func_8AB700` (4 when the item's name has an odd
     number of letters, else 0); the port moves that band's text left by it.
  2. **Item glow:** the game's table at `$0D20` (same bands) holds one colour byte per band,
     written by `func_8AA32B` (the item under the cursor pulses through a 32-step ROM table, the
     other items hold a fixed value); the port adds its intensity to each colour channel of that
     band's text, clamped, as the measured picture shows (background and objects unchanged).
  Both read the game's own values at fixed addresses with this menu's fixed band geometry and
  stop on any other count or colour-plane value: pointed at another table or target, the code
  would not work.
- **Test:** `game_picture_options` (fingerprint of frame 132 from the saved memory).

## The VS screen drawn natively, reached through the game's own code (step 4, 2026-11-25)

- **Reached the way the original does:** the VS screen reuses graphics the options menu loaded,
  so it has no clean entry. The port starts from the original's memory saved before the intro
  (`explore_options.txt`, end of step 367; entry of `intro_screen` at step 368), runs the boot
  path in C (`--screen intro,options`: `intro_screen`, `results_init`, `options_screens(0)`; the
  original runs nothing else between them) and replays the bench movie `vs_race.txt`'s buttons
  (`--movie`, `--movie-offset 403`: aligned on the intro's first fade-in step, measured on both
  sides; "nothing else runs between the screens" comes from a subagent's reading of the
  assembly, and the memory comparison supports it for this movie only). At the VS screen's entry
  the port's memory first differed from the original's in 17 bytes outside the stack, most of
  them because the port declared port 2 empty while the bench has a standard controller there.
  **Controller 2 (2026-11-25):** the port now answers the game's port-2 reads as a standard
  controller (first pair: its 16 bits, plugged; second pair: lines high, nothing plugged) when a
  second gamepad is connected, or during a bench movie replay (the bench has a pad there); the
  multitap (players 3-5) is not supported yet (since 2026-12-05 it is for players 3 and 4: "Players 3
  and 4 (the multitap)"). With it, only these remain: the frame counter
  `$0024`, the stack, and the sound state `$045B-$045E`, `$0463`, `$046D-$046E` (the sound sets
  are not loaded in the port: their loader is still assembly, decomp request 4).
- **First try from the options menu's own entry failed, measured:** the title screen's "skip the
  pads" flag (`$0026` bit 2) is cleared by the title screen's last instructions, in the same step
  the options menu starts; memory saved at the end of the previous step still has it, so the
  menu never read the pads. Not patched by hand: started one screen earlier instead.
- **Identical to the original pixel for pixel, animation included:** frames 3788 and 3789 match
  the bench's pictures of steps 4200 and 4201 (0 of 57,344 pixels different each).
- **What it uses (measured):** a mode-1 screen: its own background picture from drawings
  `$8D:F696` and the panels' arrangement the game writes word by word (1024 words of its fill
  `$0023`, then 896 words built by `vs_graphics_load`); the port keeps those 896 words as the
  game hands them over, named by that write pattern while the VS drawings are current, and never
  recomputes them. **This bends the recorded reading of the owner's answer 2** ("pictures
  converted from the cartridge blocks, never decoded from the uploaded bytes"): this one
  arrangement is built by game code at run time, so the only sources are the words the game
  sends or a port-side copy of that game logic (tried, rejected: game logic belongs to the
  decomp). Owner told. Decomp request 6 asks for the game to hand it over by name. Text from the menus' text drawings A (still loaded: the VS screen does not
  clear video memory), tile 189 drawn as nothing (no block covers it); objects from the cursor
  drawings and text drawings A; colours `$8A:C5D8` plus those the menu left.
- **New test options:** `--movie FILE --movie-offset N` (bench input movies), `--wram-out F PATH`
  (save game memory at a frame), `--fast` (no pacing). Test `game_picture_vs`.
- **Per-line effects done:** none here.

## The password entry drawn natively (step 4, 2026-11-25)

- **The fifth screen, identical to the original pixel for pixel, blinking caret included:** the
  password entry (`password_screen_open` then `password_entry`), reached like the VS screen
  through the game's own code (`--screen intro,options`, movie `explore_pw.txt`, which is
  identical to `explore_options.txt` before step 368, offset 403). Frames 3132 and 3133 match the
  bench's pictures of steps 3550 and 3551 (0 of 57,344 pixels different each).
- **What it uses (measured):** the menus' picture, the password text drawings `$88:8601`
  (tiles 266-434, palettes 6 and 7, in front, some flipped), the cursor box and the caret from
  the cursor drawings the options menu wrote (8x8, priority 3), and the menus' two band tables.
  Here both tables are neutral (glow intensity 0, no offset); the measured picture agrees.
  The options-only per-line function now serves the menus' band tables (options and password
  entry), with the same strict checks. No new kind of per-line effect.
- **Test:** `game_picture_password_entry`.

## Decomp at 49b5583: four new platform calls (2026-11-25)

- The decomp reached 92.40% of the game's code in verified C (754 routines), mostly the VS race,
  and added four platform calls. `video_set_m7_vofs` and `dma_stream_set_source` are ignored like
  the other screen-register and per-line calls. **`video_read_vram_word`** (the game reads video
  memory back) and **`dma_hdma_get_table`** (it reads back an HDMA slot's table address) stop
  with a message: answering them would need the port to keep chip state (a copy of video memory,
  a slot's table address), which the rule forbids. Both are used only by the VS race so far; the
  owner will be asked when the race is reached.

## The OPTIONS submenu drawn natively (step 4, 2026-11-25)

- **The sixth screen, identical to the original pixel for pixel:** the options menu's OPTIONS
  submenu (1 PLAYER FULL, 1 PLAYER SPLIT, 2 PLAYERS, PASSWORD, EXIT), drawn by the options table
  as is. Frames 2775 and 2776 match the bench's pictures of steps 3190 and 3191 of
  `explore_options.txt` (0 of 57,344 pixels different each).
- **A first comparison seemed to show a 10-frame phase** between the box that slides to the
  title and the title's glow. Measured, it was the test: the movie's buttons were aligned only
  on the intro, but the options menu comes up about 10 frames earlier in the port, so the
  button-driven box and the menu's own glow clock drifted apart. A player presses on what they
  see, so there is no phase to keep. New test option `--movie-offset-from FRAME N` adds a second
  anchor (the menu's first fully lit frame: port 2598, bench 3011, N = 413). The owner had been
  asked whether to simulate load time; owner, verbatim: "Chama o Advisor e vá pelo melhor
  caminho" — delegated: the port keeps loading faster than the console (cause still a
  hypothesis); to be revisited when sound plays.
- **Test:** `game_picture_options_submenu`.
- Also: the title card's and password display's text palettes are checked again against the
  measured ones (6 and 7); the two new platform calls that stop (`video_read_vram_word`,
  `dma_hdma_get_table`) are called only by `vs_hud_draw` and `irq_vs_split` (the VS race).

## The results screen drawn natively (step 4, 2026-11-25)

- **The seventh screen, identical to the original pixel for pixel, animation included:** the
  results screen (`results_screen_run`), from the original's memory saved at the end of step
  16489 of `autopilot_60k.txt` (entry at 16490; `tools/make_reference_memory.sh` regenerates
  it). Port frames 73 and 74 match the bench's pictures of steps 16580 and 16581 (0 of 57,344
  pixels different each). A new kind of screen, `port/screens/results_screen.c`.
- **What it uses (measured):** mode 1; no background picture (its layer is blank); the text
  from the game's map at `$7F:0000` (vertical scroll 8) drawn with three drawings sources by
  tile range (`$87:F861` from 128, the cursor word run from 256 over the start of `$88:8601`,
  then `$88:8601`), palettes 0, 1, 6, 7; 128 stars drawn from the game's sprite table at `$0900`
  (computed by the game's 3D star code; no 2D object table exists here), drawings `$91:AADF`,
  priority 0, between the text's two priorities; four named colour blocks.
- **Per-line effect (listed for the owner's veto): the results' text fade.** The game's table
  at `$0D00` (54 lines, then 21 bands of 8 lines) holds one byte per band, stepped by
  `hdma_table_0d00_settle`; the screen subtracts its intensity from each colour channel of the
  text on those lines (the screen set-up's colour math subtracts on that layer only). Read at
  fixed addresses with this screen's fixed bands; any other count or plane value stops.
- **Temporary bridge (removed 2026-11-26: the decomp's verified `nmi_target_80FC14()`, commit
  `92d4d5a`, replaced it; the picture test still passes):** the screen's frame code `$80:FC14` was assembly in the
  decomp; three lines of it are translated by hand in `port/platform/frame.c` (marked), not
  verified by the decomp's differential test. Decomp request 8 asks for it in C.
- **Test:** `game_picture_results`.

## The ticker screen: measured, blocked (step 4, 2026-11-25)

(Unblocked by the two-task kernel and the Mode 7 answer; drawn natively since 2026-11-26, below.)

- Measured (`autopilot_60k.txt`, entry at step 15858; memory saved for later in
  `tools/make_reference_memory.sh`): the ticker is a **two-task screen** (`$0008` = `$B97B`, the
  menus' NMI frame with a line interrupt at line 108), so it waits on decomp request 7 like the
  championship and the shop; and its top region is **Mode 7**: a 128x128 picture rotated and
  scaled line by line from matrix tables the game computes (channels 1-4 to the Mode 7
  registers, from WRAM `$012E-$013B`), with the scrolling ticker text as objects; the bottom
  region is blanked.
- **Owner's ruling needed before any code:** drawing a Mode 7 picture means mapping every
  screen pixel through the game's per-line matrix, the closest any screen comes to the chip.
  The title screen and the intro use Mode 7 too.

## Mode 7: the owner's answer (2026-11-25)

Asked whether a screen may draw its Mode 7 picture with its own code that reads the matrix
tables the game computed and applies them line by line to the picture converted from the
cartridge. Owner, verbatim: "Pode fazer da melhor forma possível contanto que não quebre a regra
do 0% emulado". **Delegated under the rule**, with the same safeguards as the per-line effects:
- one function per screen, reading only that screen's tables at their fixed addresses, in the
  format the game's own routine writes, with that screen's fixed line geometry; no interface
  shaped like the Mode 7 registers, nothing generic that another table or target could drive;
- the picture (128x128 map and its drawings) converted once from the named cartridge blocks;
- every value checked against what was measured for that screen; anything else stops;
- each Mode 7 use listed in the step's report, so the owner can veto it.

## The intro: measured, an open question before code (step 4, 2026-11-25)

- Measured (`explore_options.txt` steps 368-2955; port frame + 402 = bench step): about 30
  phases (`$013E` 0-32): a Mode 7 picture zooming in with 128 3D stars, a title logo built in
  slices (`$91:AB17` unpacked to `$7E:2000`, uploaded in 1,556-byte slices), a curved window
  (`$1500`/`$1540`), typed text, a colour cycle; per-band mode and layer switches by static
  tables in ROM (`$81:D712`-`$81:D74C`); window tables in RAM that change per frame.
- **Open question:** in the measured moments the Mode 7 matrix is not a table in RAM: the game
  computes it (`mode7_view`, `mode7_zoom_view`) and writes it straight to the Mode 7 registers
  (`video_set_m7a-d`, ignored by the port). The owner's Mode 7 permission covers "reading the
  matrix table the game computed"; keeping register values would be chip state. To be settled
  before any intro code.
- **Settled under the rule (2026-11-25; the owner asked not to be brought options):** in the
  zoom phases the matrix is only "scale the picture by a factor about a centre" (`mode7_zoom_view`:
  A = D = scale, B = C = 0, the centre put at screen point ($80, $6F)), and the factor and centre
  are game variables in RAM. The intro's screen code reads those variables and draws the picture
  scaled about that centre; the `video_set_m7*` calls stay ignored (they also serve the stars'
  and tables' multiplications, so a "last value written" would not even be the matrix).
- **Plan, sliced:** first the zoom phase with stars at its first measured moment (bench steps
  700/701 = port frames 298/299), the phase taken from the game's `$013E`; the ROM band tables
  become a fixed layout per phase. Before the spec: how the Mode 7 picture reaches the port (its
  uploads go through the stream calls the port ignores; the map is built in the scratch area,
  like the VS panels), whether the sliced logo's RAM buffer stays intact while shown, and the
  first colours that come from game RAM (the copy at `$81:0500`) and their cycling. Scaling
  needs rounding: do the plain fixed-point maths and measure; if only copying the chip's
  truncations would match, stop and report. Guard for every subagent spec and a grep: the port
  never writes game RAM nor calls decomp routines outside the frame dispatch.



## The intro's zoom phase drawn natively, Mode 7 included (step 4, 2026-11-25)

- **Identical to the original pixel for pixel:** the intro's first phase (`$013E` = 0: the
  Mode 7 picture zooming in, 128 stars, typed text below), port frames 295 and 296 against the
  bench's pictures of steps 700 and 701 (0 of 57,344 pixels different each). First Mode 7 use,
  listed for the owner's veto.
- **How, under the rule:** `port/screens/intro_screen.c`. The Mode 7 picture's drawings
  (`$94:8020`) and map (`$90:C343`) reach the chip through stream calls the port ignores; the
  port converts them from the cartridge at start-up (catalogue by ROM address). The map's layout
  is a measured fact (an 8x10 block at column 11, row 10 of the 128x128 map, the rest empty).
  The picture is drawn scaled by the game's own zoom variable about the game's centre variables
  (plain fixed-point, nearest pixel: it matched with no chip rounding copied), on the lines the
  intro's fixed band layout gives to Mode 7 (0-183); the typed text below from `$7F:0000`.
  Colours are read from the game's RAM copy at `$0500` (stable during the phase; the first
  screen whose colours come from game RAM). Stars from the game's sprite table, as on the
  results screen. No game RAM written, no game routine called, no game maths copied.
- **Test:** `game_picture_intro_zoom`. The intro's later phases (logo slices, curved window,
  colour cycle) are not drawn yet.

## The intro's phases 1-4 drawn natively (step 4, 2026-11-25)

- Phases 1-4 (stars spreading, the picture panning and cycling, then settling): port frames
  1315/1316 against the bench's steps 1720/1721 differ by **1 pixel each**, in the Mode 7
  picture (scaling rounding). Not copied from the chip (the rule); a known difference.
  Everything else (stars, text, window edges) matches.
- **Per-line effect (listed for the owner's veto): the intro's window.** The game's two window
  tables (`$0D00`/`$0E00` and `$0D40`/`$0E40`, from the offset in `$0136`, rebuilt every frame)
  cut the Mode 7 picture line by line; the screen reads them at their fixed addresses in the
  format the game writes and masks the picture as the screen set-up says (both windows,
  combined XOR, on that layer). Strict checks as elsewhere.
- **Test:** `game_regression_intro_settle` locks the port's own output (not exactness).

## The intro's phases 5-32 drawn natively (step 4, 2026-11-25)

- **Identical to the original pixel for pixel at the lit title logo (`$013E` = 30):** port
  frames 2298 and 2299 match the bench's pictures of steps 2700 and 2701 (`frame_02701.png`
  and `frame_02702.png`) with 0 of 57,344 pixels different each.
- **How, under the rule:** `port/screens/intro_screen.c`.
  - **Logo buffer (`$7E:2000..$7E:C765`, unpacked from `$91:AB17`):** stays intact in game RAM
    throughout the intro. When `video_upload_vram` sends a piece from `$7E:2000..`,
    `port/video/assets.c` recognises it by its WRAM source address and size (never by VRAM
    destination) and marks that named piece sent (`INTRO_PIECE_BG1_A`/`B`, `SLICE_0..15`,
    `FRAME_0..3`; cleared by the 64 KB clear). `intro_screen.c` maps BG1 (`0..89`) and
    subscreen BG2 (`0..777`) tile numbers to those pieces by fixed per-tile-range tables,
    drawing a tile only if its piece has been sent and stopping on any out-of-range tile.
  - **Colour cycle (`palette_fade_60`):** writes the cycled 16 colours of palette 6
    (`0x60..0x6F`) into `$0500..$051E` and uploads them to CGRAM `0x60..0x6F`; CGRAM `1..15`
    remain at `$89:84F2`.
  - **Per-line effect (listed for the owner's veto): the intro's curved window.** From
    `title_frame_tail` (`$0140 >= 0x015C`, `$0136 == 0x0800`), the repeat HDMA table at `$1500`
    (`window_curve_build`) masks BG1 and main-screen OBJ while leaving subscreen BG2 and OBJ
    unmasked, combined by additive colour math (`CGWSEL = 0x02`, `CGADSUB = 0x25`).
  - **Stars:** from `title_mode7_setup` (`$013E >= 7`), `stars_draw` sets OBJ priority 2
    (behind BG1/BG2 priority 1, in front of BG1/BG2 priority 0).
- **Test:** `game_picture_intro_logo`.

## The title screen drawn natively (step 4, 2026-11-25)

- **Identical to the original pixel for pixel at both moments:**
  started from `notes/title/wram_before_title_screen.bin` (`autopilot_60k.txt` step 16662,
  entry of `title_screen_run(0)` at step 16663), port frame 40 matches `frame_16752.png`
  (moving moment) and port frames 155..164 match `frame_16867.png` / `frame_16868.png`
  (settled moment) with 0 of 57,344 pixels different each. Priority-0 objects are drawn
  behind non-transparent Mode 7 pixels (and priorities 1..3 in front), while preserving
  OAM `127..0` sprite-vs-sprite order.
- **How, under the rule:** `port/screens/title_screen.c`, `--screen title` ->
  `title_screen_run(0)`.
  - **Assets (`port/video/assets.c`):** `$9A:EB44` is unpacked at start-up to extract the
    Mode 7 tiles (`$7E:8633` 4608 B, `$7E:9833` 1728 B), Mode 7 base map (`$7E:80BA` 90 B),
    and four OBJ blocks (`$7E:8256`, `$7E:B385`, `$7E:9F07` recognised by size+hash from
    `$7F:0000`, and `$7E:A071` recognised by WRAM source+hash). Mode 2 BG1 horizon map and
    tiles (`$7F:6460`, `$7F:6660`, `$7F:6860`) and palettes (`$7E:8114`, `$7E:81E2`,
    `$7E:8202`, `$7E:8132`, `$7F:6440`) are read from intact game RAM.
  - **Fixed region layout (from ROM HDMA tables `$8A:88DE`..`$8A:88F9`):** lines 0..167 are
    Mode 7; lines 168..223 are Mode 2 (BG1 horizon; BG2 empty; Mode 2 per-tile offset unused).
  - **Mode 7 use (listed for the owner's veto):** lines 0..167 draw the 128x128 Mode 7 map
    (with `tile_anim_step` patch from `$7E:8000..$7E:809B` when `$0142 != 0`) using matrix
    `DP+VIEW_MATRIX` (`$0114..$011B`), fixed centre `(128, 64)`, wraparound (`M7SEL=0`), and
    plain fixed-point math (`floor_div256`).
  - **Per-line effects (listed for the owner's veto):**
    1. **Sky gradient (`$7E:2C00` -> `$7E:2800` / `$7E:2A00`):** lines 0..126 read
       `$7E:2800 + 4*y` and lines 127..223 read `$7E:2A00 + 4*(y-127)` for the per-line
       backdrop colour (CGRAM 0), with strict checks on the table header and CGADD=0.
    2. **Mode 7 / Mode 2 scroll tables (`$0D00` M7VOFS/BG1VOFS, `$0D20` M7HOFS/BG1HOFS):**
       read at fixed addresses with the screen's fixed band counts (`1, 127, 40, 1, 0`) written
       by `mode7_view`.
- **Tests:** `game_picture_title_screen`, `game_picture_title_settled`.

- **Measured (2026-11-25):** the port's game state matches the bench's frame by frame (port
  frame F = bench step F + 16707: the slide `$0136`, objects, scroll tables). The moving
  moment's second picture pairs that step's scroll table with the previous step's objects:
  the bench's picture timing, not a port difference. At the settled moment 35 pixels differ
  where object 8 (priority 0) overlaps the Mode 7 picture: drawing priority-0 objects behind
  the picture fixes those lines but breaks lines 160-167 (objects 0-2), so the ordering rule
  there is not established; left as a known difference. `game_picture_title_screen` locks the
  exact frame 40.

## Decomp requests 8 and 2 delivered (2026-11-26)

- Decomp `92d4d5a`: `nmi_target_80FC14()` (request 8) replaces the port's hand-translated bridge;
  `platform_unported(const char* what)` (request 2) is called by `tg3000_unported` before its
  trap, and the port stops with "the game reached code not converted to C yet: <what>".

## Sound request 4, step 1: the driver's start-up (2026-11-26)

- Decomp `e966da4`: the driver's start-up upload is C (`sound_boot`, `sound_boot_upload`) on
  four platform calls, different in shape from the proposal's single `sound_driver_boot`:
  `sound_boot_begin`, `sound_boot_block(spc_dest, src, size)` (one per driver block),
  `sound_boot_start(spc_entry)`, `sound_clear_ports`. All carry the sound CPU's program, which
  the port never runs: they are ignored (in `port/platform/ignored.c`). The scene loader's
  calls (songs, instruments, samples) come next from the decomp.

## Sound request 4, step 2: the scene sets (2026-11-26)

- Decomp `2d72646`: the set loader `sound_load_set` ($86:DDEF) is C on four calls:
  `sound_upload_begin`/`_end` around each upload; `sound_upload_block(spc_dest, src, size)` (a
  block unpacked into game RAM; the destination names its role: the songs, the instruments and
  settings, or last the sample directory); `sound_upload_sample(slot, spc_dest, src, size,
  spc_loop)` (BRR bytes from the cartridge; the loop as an absolute address).
- `port/platform/sound_sets.c` keeps the current set by role: songs, instruments, and samples
  by slot with their loop as an offset; the directory is ignored (redundant); any other
  destination, a slot past 31, or a loop outside its sample stops. Nothing of the sound CPU's
  memory is modelled. The callers of the loader (the scene changes) are still assembly in the
  decomp, so no screen loads a set yet; the native player (step 3) reads these.

## Native sound player, step 1: a set loaded and converted (2026-11-26)

- Test scaffold `--screen sound_menu` calls the game's own `sound_load_menu(DP, 1)` (as the top
  loop does after the shop) so the menus' set reaches the port at run time: songs (2,512
  bytes), instruments and settings (1,066 bytes), 9 samples in slots 0-7 and 16, as measured.
- `port/sound/convert_audio.c`: the one conversion file for sound: each sample's BRR bytes
  become 16-bit PCM with its loop point when received (two samples do not loop). Test
  `sound_set_menu`. No sequencer or mixer yet.

## The DSP-4: no chip-protocol model in the port (2026-11-26)

- Decomp `13e8350` offered `Dsp4Chip` (reset/write/read/lost, native maths behind a byte
  protocol that reproduces the chip's quirks) to put behind `dsp4_port_write16/read16`.
  Decided under the rule (the owner asked for decisions under "0% emulated", not options): not
  in the port. A byte-level interface with the chip's behaviour is a model of the DSP-4. The
  port needs the race's C to call native command functions directly (as `dsp4_edges`,
  `dsp4_row`, `dsp4_sprite` already are); `Dsp4Chip` stays a bench tool. The decomp agreed:
  `e45e619` moved it to `tools/bench/` and plans one native function per streamed command
  (`$01`, `$09`, `$06`, `$0D`), called directly by the race's C. Asked of the decomp
  (`docs/decomp-requests.md`, A). The port's `dsp4_port_*` keep stopping with a message.

## The game's own start-up (decomp request C, step 1; 2026-11-26)

- Decomp `b284d72`: `game_boot()` (reset path, WRAM clear keeping the save areas, start screen
  registers, `sound_boot`, vectors, `save_data_check`). Two new platform waits,
  `platform_wait_vblank_start` and `platform_wait_dsp4_start`, return at once in the port.
  `--screen boot` calls it. From zeroed memory, `--screen boot,intro` reaches the intro's zoom
  picture that matched the original pixel for pixel (same fingerprint as from the bench's saved
  memory): test `game_boot_intro`, which needs no saved memory. The top loop comes next.

## The whole game runs from the game's own top loop (2026-11-26)

- Decomp `f3f7d5a`: `game_main()` (boot, title card, sound set 0, intro, then the main menu and
  the championship loop). It is now the port's default (`--screen game`). With no input the port
  runs boot, title card, intro and the options menu, all drawn natively (test
  `game_main_to_options`: frame 3300 is the options menu's picture that matched the original).
  It stops at the championship screen until decomp request D (the two-task kernel) lands.
  `--screen` lists stay as test scaffolding.

## Two tasks (decomp request D, step 1) (2026-11-26)

- Decomp `63e1df5`: `platform_task_split(task)` and `platform_task_join()`, plus the split
  frame handlers (`irq_menu_frame`, `irq_menu_frame_tail`, `nmi_menu_frame`,
  `nmi_menu_frame_tail`, `nmi_tail`).
- Implemented in `port/platform/frame.c` using a second SDL thread (`SDL_CreateThread`) and
  two SDL semaphores (`SDL_Semaphore`) for strict one-thread-at-a-time hand-off. Task 2 starts
  blocked until task 1's next `platform_wait_vblank`, which runs: SDL events/input,
  `irq_menu_frame()`, `irq_menu_frame_tail()`, task 2's turn (until its `platform_wait_vblank`
  or return), draw + present, `nmi_menu_frame()`, `nmi_menu_frame_tail()`, `nmi_tail()`, and
  pacing. `platform_task_join()` and quit paths signal task 2 to exit cleanly via `longjmp`
  and join the thread. Nested splits call `port_fatal`.
- `--screen ticker` runs `ticker_screen()`. Test `game_ticker_runs` verifies it returns
  cleanly from `notes/tick/wram_before_tick.bin` (at frame 3, game frame counter 7957; picture
  not drawn yet).

- **Fixed (2026-11-26):** the ticker returned after 3 frames because, with a split active, the
  port called `nmi_menu_frame()` without `nmi_prologue()` first (every NMI starts with it: the
  brightness fade lives there), so the screen never lit and its loop ended at once. With it,
  the ticker runs 625 frames from the saved memory, as long as the original's (lit about 560).
  The decomp's `platform.h` contract text omits `nmi_prologue()`; told the decomp.

- **Fixed (2026-11-26): the whole game runs into the championship.** With
  `autopilot_60k.txt` (offset 150) the port stopped at frame 3173: the menu screens' recogniser
  matched the championship (NMI target `$B97B`) because the menu roles stay loaded after the
  options screen. The menu screens all run with NMI target `$FC5F`, so the recogniser now also
  needs `$0008 = $FC5F` (measured at frames 3165-3175 and 4322); the checks on lit menu frames
  are unchanged. Test `game_main_movie_to_champ` (championship lit at frame 3200, not drawn yet).

## The championship drawn natively (step 4, 2026-11-26)

- **The first two-task split screen (`$0008` = `$B97B`), reached from `game_main()` with
  `autopilot_60k.txt` (offset 150):**
  - **Moment 1 (settled menu, `NAME` / `CONTROL` / `SPEED` / `RACE`):** port frame 4067 matches
    `frame_04365.png` (`0` of `57,344` pixels different) and port frame 4215 (4214 before each
    half was taken at its interrupt, below) matches
    `frame_04366.png` (`0` of `57,344` pixels different). Before the `Down` press at movie step
    4360 (port frame 4212), the console's unthrottled `$80:C2BB` menu loop runs ~3 passes per
    display frame while the decomp's `champ_menu` runs one pass per frame (`platform_wait_vblank`
    at the end of each pass), so the 16-step cursor colour cycle (`dp+$1E`) advances at 1x speed
    in the port until `Down` resets `dp+$1E = 0` on both sides.
  - **Moment 0 (opening slide, no objects):** since each half is taken at its interrupt (below),
    every frame of the fade-in and the slide matches the bench half by half, `0` pixels each:
    the top half (lines `0..107`) at port frame N = bench `frame_(N+177).png` (3173..3204), the
    bottom half (lines `116..223`, plus the 8-line blanked split gap `108..115`) at N =
    bench `frame_(N+176).png` (3173..3195). Once task 2's bar has closed (port 3196 on), the
    bottom half stands still and whole frames match: port 3196..3204 = `frame_03373..03381.png`,
    `0` of `57,344` pixels different. The remaining one frame between the halves is the
    console's CPU time in the load (below).
- **How, under the rule (`port/screens/champ_screen.c`, `port/video/assets.c`):**
  - **Screen recognition:** `$0008 == 0xB97B`, `port_split_active()`, and both halves have noted
    all five unpacked ROM streams and captured their initial BG1 map, BG2 map, and fire band
    frame. Any non-championship stream noted via `video_note_source` (or the 64 KB clear) clears
    the championship state, so the shop and ticker (`$0008 == 0xB97B`) are not taken for it
    (the shop is drawn by its own screen since 2026-11-26, below).
  - **Unpacked ROM streams (`video_note_source`, moved from `ignored.c` to `video_events.c`):**
    `$87:8190` (80 4bpp OBJ font tiles `256..335`), `$90:C320` (3 4bpp OBJ bar tiles `336..338`),
    `$87:86BE` (160 4bpp OBJ tiles `340..499`), `$8F:83CC` (30 4bpp BG tiles `0..29`), and
    `$98:8000` (319 4bpp tiles: BG tiles `32..350`, with the last 95 tiles at byte offset 7168
    also serving OBJ tiles `0..94`) are unpacked and converted once at start-up, and marked
    loaded per half by which task thread is running (`port_current_task_half()`), ignoring the
    VRAM word.
  - **Captured game-built `$7F` pieces per half (by offset from the task's `$7F` base
    `$0000`/`$8000` and byte size, never read live from `$7F` at draw time):**
    1. `bg1_map`: 2048 B from `base + $0000` (32x32 map).
    2. `bg2_map`: 2048 B from `base + $0800` (32x32 map).
    3. `fire_band`: 512 B from `base + $11C0 + k*$0200` (`k = 0..8`), patching rows `3..10` of
       the half's BG1 map (tiles `256..350`, palette 2, priority 0).
    4. `bg2_panel_rows`: 896 B from `base + $0800` (`champ_big_panel`), updating rows `0..13` of
       the half's BG2 map.
    5. `noise_tiles`: 512 B from `base + $0000` (`champ_noise_panels`), converted as 16 4bpp
       BG2 noise tiles `352..367` (palette 3, priority 0).
  - **Per-half layout, palettes, brightness, and objects:** top half (task 1, `DP = $0100`,
    lines `0..107`) and bottom half (task 2, `DP = $0200`, lines `116..223`), separated by the
    8-line blanked IRQ split gap (`lines 108..115`, forced blank during `irq_menu_frame`). Each
    half validates its shadow register block (`$019C-$01C1` / `$029C-$02C1`: Mode 1, 8x8,
    `TM = 0x13`, fixed map/tile bases, no windows, no colour math), reads its BG1 vertical
    scroll (`$019E` top, `$029E - 0x74` bottom), reads its 256 colours from `$81:0500` (top) or
    `$81:0700` (bottom), scales its band by its own brightness (`$019B` top, `$029B` bottom), and
    draws its 8x8 priority-0 objects from its own OAM pointer (`$016E` in `{$0900, $0D00}` top,
    `$026E` in `{$1100, $1500}` bottom), clipped to its band in Mode 1 priority order
    (`backdrop -> BG2 prio 0 -> BG1 prio 0 -> OBJ prio 0 -> BG2 prio 1`).
  - **Per-line effect (listed for the owner's veto): the championship BG2 panel shift
    (`$81:1B00`).** The 22-byte table at `$81:1B00` holds two 3-entry direct 16-bit vertical
    offset sub-tables (`$1B00..$1B08` for lines `0..107`, `$1B0C..$1B14` for lines `116..223`,
    separated by the fixed 8-line gap `$1B09..$1B0B = 08 20 00` and terminated by `$1B15 = 00`),
    stepped by `menu_bar_lines` and `menu_bar_lines_end`. When a bar is opening or closing,
    `menu_bar_lines` writes entries 1 and 2 with the current frame's height `l`, then steps `l`
    by `+/-4` before `menu_bar_lines_end` writes entry 0 for the next frame (so the three line
    counts in RAM sum to `112` or `104`); `champ_screen.c` recovers the active frame's entry 0
    (`cnt0 -/+ 4`, `val0 +/- 4`) so the three segments sum to the half's 108 lines.
- **Tests:** `game_main_movie_to_champ` (moment 0, port frame 3196 = `frame_03373.png`; was 3191,
  which matched no single bench frame), `game_picture_champ_slide` (port 3191, both halves
  moving: top = `frame_03368.png`, bottom = `frame_03367.png`, 0 pixels each),
  `game_picture_champ_menu` (moment 1, port frame 4215; was
  4214, same picture hash), `game_picture_champ_name` (`explore_menu.txt` offset 150, NAME
  entry `$80:C6D4`, port frame 4648 against `frame_04801.png`, `0` of `57,344` pixels different;
  port frame 4348 against `frame_04501.png` and port frame 4649 against `frame_04802.png` also
  `0` of `57,344` pixels different), `game_picture_champ_controls` (`explore_menu.txt` offset 150,
  CONTROL submenu `$80:CB4A`, port frame 5033 against `frame_05186.png`, `0` of `57,344` pixels
  different).
- **Submenus (`champ_name_entry` `$80:C6D4`, `champ_controls` `$80:CB4A`, `champ_gears` `$80:CEE2`,
  and `champ_menu_back` `$80:C506`):**
  - Four additional cartridge blocks are unpacked and converted once at start-up and recognised by
    content hash when queued from `$7F:(base + $2000)` / `$2800` / `$4000`:
    `$8C:8000` (`CHAMP_NAME_BG_TILES`, 173 4bpp BG tiles `32..204`),
    `$9F:8000` (`CHAMP_CTRL_BG_TILES`, 207 4bpp BG tiles `32..238`),
    `$8C:8B54` (`CHAMP_GEARS_BG_TILES`, 166 4bpp BG tiles `32..197`), and
    `$87:898E` (`CHAMP_GEARS_OBJ_TILES`, 48 4bpp OBJ tiles `208..255`).
  - The 512-byte BG2 panel patch from `$7F:(base + $08C4)` updates byte offset `$00C4` (rows
    `3..10`, cols `2..29`) of the half's BG2 map; in NAME entry and SPEED/GEARS, `TM = 0x12`
    disables BG1; in CONTROL (`TM = 0x13`), the 512-byte upload from `$7F:(base + $11C0)` sets
    BG1 rows `3..10` to tiles `172..238` (palette 0).
  - Submenu objects use 8x8 and 16x16 (`is_large`) sprites in palettes `0..2` with priorities `2`
    and `3` (drawn in front of BG2 priority-1 shutter tiles).
- **Open:** the cursor glow before the first key press cycles slower than on the console (the
  console's menu loop runs several passes per frame); only the 4 letters of the lit item differ.
  The halves' remaining one frame during the opening: see "The championship's halves, each as
  its interrupt sends it".

## The championship's halves, each as its interrupt sends it (2026-11-26)

- **Was:** during the opening slide the bottom half ran 2 frames behind the top half compared
  with the original (each half alone exact). Measured per frame, port and bench (game memory at
  every step, `notes/champ/slide/`: `trace_bench.sh`, `match.py`), it is two things of one frame
  each:
  1. **The draw point (fixed).** On the console the top half's registers, colours and sprite
     table go out in the NMI (`nmi_menu_frame`, from `$0100`'s block, `$0500` and the table at
     `$016E`) and task 1 runs right after it; the bottom half's go out in the line interrupt
     (`irq_menu_frame`, from `$0200`'s block, `$0700`, `$026E`) and task 2 runs right after it.
     The port draws after task 2's turn and after task 1's, so it read both tasks' latest
     writes one picture early. In the fade only the NMI changes anything (no effect); in the
     slide task 1 moves `$019E` itself, so the top half came one frame early: the top matched
     bench N+177 in the fade but N+178 in the slide, the bottom N+176 throughout.
  2. **The console's CPU time in the load (not imitated).** Both tasks unpack the same five
     streams (`queue_unpacked_upload`). On the bench the first four uploads come out at the same
     steps for both tasks (3315, 3316, 3321, 3323), but task 1 finishes the large `$98:8000`
     one later in real time (task 2 queues it at step 3334, task 1 in the next frame's top half),
     so task 2 starts its fade one frame period (`$0024`) earlier: `$029A` at step 3344, `$019A`
     at 3345; task 2's bar hook at counter `$0CEE`, task 1's first slide step at `$0CF0`. In the
     port the tasks unpack instantly, are in step, and both fade in the same frame. Matching
     it would need the console's CPU speed per task (a CPU model), like the intro's 35 load
     frames ("The native sound player: the race sets"); not imitated. Under the agreed order
     the hand-off has nothing to change: each task's turn, slot drain (`upload_slot_drain`,
     NMI for task 1, IRQ tail for task 2) and hook come in the same order on both sides.
- **How (listed for the veto):** `champ_screen_note_nmi()` (after `nmi_prologue`, just before
  `nmi_menu_frame`) and `champ_screen_note_irq()` (just before `irq_menu_frame`) take, for
  their half, the tasks' direct pages `$0100..$02FF`, the half's 256 colours and its sprite
  table at the pointer, which is what each handler sends; `champ_screen.c` draws from those
  (registers, scroll, colours, objects, brightness). The per-line table `$1B00` stays read at
  the draw point (each half's hook writes it right after the interrupt, for the same picture).
  Like the ticker's view block (taken when the NMI runs). No game RAM written, no counter
  stepped, no routine retyped. `platform_task_split` clears what was taken.
- **Checked:** every fade and slide frame matches per half (above); moment 1, NAME, CONTROL:
  0 pixels at port 4067, 4215, 4348, 4648, 4649, 5033 (4214 became 4215, same picture). The
  bottom half's taking at the IRQ is not yet told apart from a read at the draw point by any
  compared frame (task 2 changes nothing it draws in them); it follows the same order as the
  top's. The shop and the ticker do not use it; all tests pass.
- **For the decomp:** the question whether the original gives task 2 a head start (or it is only
  CPU time) is filed as `docs/decomp-requests.md`, L.
- **Open:**
  - the halves' one frame (above), unless the decomp's answer to L shows an order to follow;
  - the first lit frame: the bench lights the bottom half at brightness 1 in `frame_03348.png`
    and the top in `frame_03349.png`; the port draws nothing at brightness 1 (port 3172: the
    halves' pieces are not all in yet, the screen is not recognised) and starts at brightness 2
    (port 3173). What the bench's brightness-1 pictures show was not compared.

## Decomp at 416560f: requests J and C's top loop delivered (2026-11-26)

- **J:** `video_note_vs_panels(vram_word, rows)` names the VS panels before the game writes them.
  The port now builds the arrangement from the 14 WRAM rows it names, as the decomp's
  `platform.h` describes it (two halves, each row twice, ORed with $0000/$0400 and $0800/$0C00);
  the earlier capture by write pattern (the recorded bend of the rule) is removed. The VS picture
  test is unchanged (same picture hash).
- **C, the top loop's ends (`ecb9653`):** end of the championship, last track, not in the top
  five, the two-player loop. No change needed in the port. The traps left are named one level
  down; the port reports which ones its full runs reach.
- **A, `416560f`:** the DSP-4 road command ($01) is being measured again (not waiting on the
  owner any more); nothing to adopt yet.

## The native sound player (set 1) (step 3, 2026-11-26)

The menus' music and their three effects play natively, under the rule "nem 1% emulador": no
sound-CPU program runs, and no model of the SPC700 or of the S-DSP exists in the port. Spec:
the local `notes/sound/SEQUENCER.md` (the driver's song format and timing, read from its code
and checked on the decomp's bench).

- **The sequencer (`port/sound/sequencer.c`)** is a rewrite against the game's song format,
  with named state:
  - per channel: order list, pattern position, wait, instrument, volume;
  - per voice: note pitch, tune, hold, volume, effect owner, and the two per-step pitch tables
    (offset sequence, sweep).
  - **Clock:** one step per game message (`sound_send_frame`), as the driver takes one. Each
    step runs in the driver's order: the message (volumes, music request, effect request), a
    song start, each voice's output, the pitch tables, the pending note starts, then the song's
    ticks. Ticks come from a tempo accumulator: tempo/197 a step at 60 Hz.
  - **Notes:** a note read in a tick cuts its voice at once and starts on the next step. A note
    is held for its instrument's hold time, or until a let-go event (`$E8`). Once let go, it
    falls at the instrument's sustain rate.
  - **Effects:** effect N plays instrument N-1 at the effect note, on the voice (of those the
    request allows) whose hold runs out first. Music notes skip that voice until the effect's
    hold has run out.
  - **Volume:** the music volume reaches a channel at its volume commands and at each pattern
    start, as in the original.
  - **Output:** the sequencer calls the mixer's own interface (start with sample, Hz,
    left/right gain and envelope; pitch; volume; let go; cut). It never builds register values.
- **What stops with a message (`port_fatal`):** only things no song or menu effect of the
  game uses:
  - any song command other than notes, rest, drum, instrument, volume, `$E8` and `$FF`;
  - an instrument with noise or the chip's direct gain, when it is keyed;
  - an effect request carrying its own note, and the second effect request;
  - 50 Hz timing, and the "tick every step" setting.
  - (Echo and the engine sound stopped here too until the race sets: see "The native sound
    player: the race sets".)

  Without a loaded set or a started driver (tests that start from saved memory), nothing plays.
- **Read from the cartridge, never copied into source:**
  - songs, instruments and the two pitch tables, from the set's blocks as the game sends them;
  - the volume-step table, from the same blocks;
  - the driver's left/right balance table, read out of the driver's start-up upload
    (`sound_boot_block`, now in `port/platform/sound_sets.c`). Every note of the game plays
    at its centre entries, which sit slightly left.
  - The driver's 192-step pitch octave is computed (it equals `round(16384*2^(r/192))`,
    measured).
- **Converted at load, in one file (`port/sound/convert_audio.c`):**
  - each sample's BRR to PCM (15-bit, given a gain to full scale);
  - each instrument's ADSR codes to seconds and levels: a linear attack time, a time constant
    for the fall to the sustain level, the sustain level in eighths, a time constant for the
    fall once let go (none when its code is 0), and an 8 ms cut;
  - the driver's pitch value to Hz;
  - the chip's volume scale (127 = full) to a gain.

  The chip's envelope rate codes and these scales sit only there.
- **The mixer (`port/sound/mixer.c`), ours:**
  - 8 voices;
  - 4-point cubic Hermite (Catmull-Rom) interpolation, not the chip's Gaussian filter;
  - smooth exponential envelope curves through the converted times (the chip steps in
    integers): the timing is the original's, the curve is ours;
  - no echo for sets 0-1 (none of their instruments asks for it; the echo came with the race
    sets);
  - 48 kHz stereo float, rendered one game frame at a time from the main thread at the frame
    boundary. It is pushed to an SDL3 audio stream (`SDL_OpenAudioDeviceStream`), which starts
    with 3 frames of silence queued against jitter; frames are dropped when more than 6 are
    queued (fast runs).
  - With `TG3000_HEADLESS` set, no device is opened.
- **Test options:**
  - `--sound-events FILE`: the player's calls to the mixer, with frame and step, plus a
    fingerprint printed at exit;
  - `--sound-wav FILE`: the mixer's output (git-ignored paths only);
  - `--sound-effect FRAME ID`: an effect request written as the menu code writes it.
- **`--screen sound_menu`** now runs the driver start-up first, then the set. It also fades the
  master volume up, as the game does after loading the set.
- **Checked against the bench (`voices_15790_22000`, song start at bench frame 15861 = step 0;
  port: `--screen boot,sound_menu`, song start at port frame 12):**
  - Every voice's key-on (step, sample, pitch, left/right volume), cut, let-go and pitch change
    is identical over all 1,597 steps of the bench run: 838 of 838 events.
  - The run includes 8 menu effects (`$13` at steps 1251 and 1492; `$11` at 1342, 1362, 1382,
    1402, 1422 and 1442), asked at the same steps. The voice each one took and its pitch tables
    (32 pitch changes) match.
  - `$12` has no bench reference; it plays without error.
  - Tests: `sound_menu_events` (the fingerprint of that run) and `sound_menu_wav` (the mixer,
    headless).
- **Set 0 through the whole game (`game_main`, `autopilot_60k.txt`, offset 150):**
  - The intro's song starts at port frame 253; the bench has it at frame 369 (bench minus
    port: 116, not the movie's 150).
  - The first menu effect the game itself asks for comes at port frame 3011 (song step 2758);
    the bench's at frame 3163 (step 2793): bench minus port 152, the movie's 150 within 2.
  - Both sides send one message per frame in between. So at the menus the port's song is
    about 35 steps (0.6 s) behind the original's relative to the game's frames. Where the
    35 frames go (the port's intro or the frames before the song) is not located yet; the
    player only counts the messages it gets.
  - Up to step 2747 (before the first effect) every music event is identical: 2,273 of 2,273.
    The effects after it fall on other steps and voices than on the bench, because of that
    shift, so they are not compared.
  - Test `sound_set0_events_game_main`.
- **Open:**
  - The owner listens to the menus' music (a local WAV, never in git) against the original.
    The mixer's curves, interpolation and output level are tuned by ear from there.
  - Done (2026-11-26, "The mixer's output level"): the output level was the converted samples'
    scale alone and clipped (12 of about 3 million samples in the 31 s menu WAV); now one fixed
    headroom gain, measured, and nothing clips.
  - The set-0 shift of about 35 frames between the song and the game's frames: located (see
    "The native sound player: the race sets", set 0).
  - Live playback through the audio device runs (checked with SDL's dummy audio driver); its
    smoothness on real hardware (queue underruns with frame jitter) is not measured.
  - Echo and the engine sound: done with the race sets. Noise: no set uses it.
- **Decided (2026-11-26, under the rule): the format constants in the player.** `sequencer.c`
  names a few numbers of the song format (the command ranges, the instrument block's layout, the
  NTSC tempo divisor 197, the drum pitch, the effect note) and `sound_sets.c` the place of the
  balance table in the driver's start-up upload. They describe the game's data, like a picture's
  layout, and are read against the cartridge's own blocks; no table of the driver is copied
  (the pitch table is computed, the volume steps and balance are read from the set and the
  start-up upload). Allowed; any new one goes into the same named lists.
- **Open:** in the whole game, the intro's song (set 0) starts about 35 steps later than on the
  bench relative to the game's own timing; located since (the next section). Nobody has listened
  yet: the owner has the menus' recording to compare by ear.

## The native sound player: the race sets (step 3, 2026-11-26)

- **Set 0's 35 steps: the original's intro load, not the sound.** Measured on the bench
  (`autopilot_60k.txt`, marks on routine entries, below):
  - The set-0 loader (`$86:DDEF`) runs from bench frame 300 to 367: 13 uploads (the songs, the
    instruments, 10 samples, the directory), one message each. In the port each upload costs one frame (the loader waits for one), so the port's load
    is shorter; that is before the song and inside the 150-frame anchor.
  - The song request (`top_volumes`, `$80:89EB`) and `intro_screen` (`$80:EE56`) come at 368.
    The intro's load (five decompressions, the mode 7 map, the clears) reaches its first wait
    (`$80:F115`) at 403: 35 frames of the console's CPU time.
  - During those 35 frames the console's NMI keeps sending one message a frame (logged:
    368-403). So the original's song is already 35 steps in when the intro starts fading in. In
    the port the load takes no frame, and the song starts with the intro's first wait, at port
    frame 253 (= 403 - 150).
  - Not the ready handshake (the port answers "ready" at once, and the bench sent a message every
    frame here), and not the message order (on both sides the song request goes out with the
    first message after the load).
  - **Not fixed in the port.** Matching it would need the port to know how long the console's
    CPU took for the intro's load (a model of the 65816's speed), or to skip the song's first
    0.6 s.
  - **Decided (2026-11-26, under the rule):** not imitated. Making the port wait the console's
    35 load frames would copy the 65816's speed, a piece of CPU model; the port loads instantly
    everywhere else too. Accepted as a known difference.
  - So, from the intro on, the port's song runs 35 steps (0.58 s) behind the original's
    relative to the pictures. The effects the game asks for land on the right frames, and every
    new set restarts its song, so the shift does not carry past the set.
- **The original's messages, measured:** the local bench clone (`notes/sound/seq_tools/bench`,
  not the decomp) logs every port write by the game's message sender (`$86:DFFB`) and marks
  chosen routine entries (`BENCH_MSG_LOG`, `BENCH_PC_MARKS`; local tool `msgs.py`).
  - `autopilot_60k.txt` over 60,000 frames reaches set 3 (frame 7981), set 4 (17461), set 5
    (30188), set 6 (41859) and set 3 again (54200), with set 1 between the races.
  - Set 7 (the VS race) needs the DSP-4's firmware on this bench, which was not available when
    this was measured (it is now, `input/dsp4.rom`); set 7 is not measured yet.
  - Set 2 is reached by no bench movie; the code that loads it is not located.
- **What the race messages use** (all five races):
  - the engine flag on every race step, always on voice 6;
  - race effects `$12` (the engine itself, volume 0, voice 6), `$14`, `$19`, `$1D`, `$1E`,
    `$20`, `$21`, `$22`, `$24`, `$26`, each on one of voices 5-7;
  - no second effect request, and no effect gives its own note;
  - music volume `$7F`, and the master volume fading out at the race's end.
  - Effects never take the songs' voices: the race songs have 4 channels (voices 0-3).
- **Implemented:**
  - **The engine (`sequencer.c`):** at each step with the engine flag, the engine byte's voice
    plays at that byte's volume (its top 5 bits), and the two pitch bytes are added after the
    pitch table (`convert_pitch_hz` already took that offset). A song start clears it with the
    song's voices.
  - **Echo, the sequencer's side:**
    - Each instrument's echo bit goes with its notes to the mixer (`mixer_start(..., echo)`;
      event `on ... echo`).
    - The set's echo settings come from the instruments-and-settings block (offsets
      `$400`-`$402`: volume, feedback, delay). Measured: sets 2-7 ask for a 32 ms delay with no
      feedback; sets 0-1 for no delay (and none of their instruments uses the echo).
    - Each step, the echo volume is scaled by the music and master volumes (both doubled) as
      the driver scales it: `((v*music + $80) >> 8) * master + $80) >> 8`. The mixer is told
      when it changes. The event `echo delay_ms= feedback= vol=` is written only for sets with
      a delay, so the earlier fingerprints did not change.
    - `convert_audio.c`: a delay unit is 16 ms (512 stereo frames of the chip's echo memory at
      32 kHz); the gains on the chip's scale /128. A delay beyond the chip's range, or an echo
      volume that would not stay positive, stops with a message.
  - **The mixer's echo, ours:**
    - one stereo delay line (up to 240 ms), fed by the echo voices after their left/right
      gains;
    - output = dry sound × master + delayed sound × echo volume; the feedback (0 in every set)
      sends the delayed sound round again;
    - no filter: the driver's start-up sets the chip's echo filter to pass the sound through
      unchanged and never changes it (measured on the bench). The chip's filter is not
      reproduced;
    - a new set or a new delay starts from silence.
  - **Test options:**
    - `--screen sound_setN`: the game's loader for set N after the driver's start-up, song 1
      asked for, the volumes full;
    - `--sound-replay FILE`: from the port's first request for song 1, each message is replaced
      by the next one the original sent. The files are local (`notes/sound/seq_tools/replay/`,
      made by `msgs.py`); without them the tests skip.
- **Checked against the bench** (`voices_60000`). A local tool, `bench_events.py`, turns the
  voice report into the port's event words pass by pass. It was checked first on the earlier
  runs: set 1 gave 854 of 855 (the one left is the stray key-on left by the previous set at the
  song's start, section 6.5 of the spec) and set 0 gave 2,289 of 2,289.

  | Race | Set | Steps | Identical events |
  |---|---:|---:|---:|
  | 1 | 3 | 7,700 | 7,440 of 7,440 |
  | 2 | 4 | 10,950 | 10,986 of 10,986 |
  | 3 | 5 | 9,662 | 11,047 of 11,047 |
  | 4 | 6 | 10,581 | 11,262 of 11,262 |
  | 5 | 3 | 5,688 | 5,934 of 5,934 |

  - Every key-on (sample, Hz, left/right, echo), cut, let-go, pitch change (the engine's
    included), volume change (the engine's) and echo setting (through the end fade) is
    identical, step for step.
  - The scaffold's song alone (nothing replayed) gives the same music voices up to the race's
    end fade. Set 3: 3,558 of 3,561 over 7,640 steps (the 3 left are the fade's echo volume).
    Set 4: 4,531 of 4,531, set 5: 5,445 of 5,445, set 6: 4,266 of 4,266, each over 9,000
    steps.
  - Tests: `sound_set{2..7}_song_events` (ROM only, one loop of each song) and
    `sound_race_set{3..6}_replay` (skipped without the local recordings). Sets 2 and 7 are
    fingerprints only, not compared with the original (no movie reaches them on this bench);
    set 7's song is a single rest.
- **Still stops with a message:** noise, the chip's direct gain, an effect's own note, the second
  effect request, 50 Hz timing, "tick every step", and any song command not measured. No set's
  song and none of the races' messages uses any of them.
- **To listen (git-ignored):**
  - `notes/sound/race_set3_native.wav`: set 3's song alone, 151 s, one loop;
  - `notes/sound/race_set3_replay_native.wav`: the movie's first race, with the music, the
    engine and the effects, 129 s. It clipped (1,413 samples) because the engine and the effects
    play at full volume over the music; re-rendered with the headroom below, peak 0.741, none.
- **Open:**
  - the mixer's curves, by ear (the output level: below);
  - sets 2 and 7 against the original;
  - the race's sound in a running race (the port cannot run a race yet).

## The mixer's output level (2026-11-26)

- **Was:** the mix went out at the converted samples' scale (`convert_pcm_gain`, 15-bit to full
  scale) and was clamped, so the races clipped where the engine and the effects play over the
  music.
- **Measured** (the loudest sample of the mix before the clamp, full scale = 1; `--sound-wav`
  now prints it with the number of clamped samples):

  | Render | Peak | Clamped samples |
  |---|---:|---:|
  | menu song alone (`--screen boot,sound_menu --frames 1900`: `menu_set1_native.wav`, 31.6 s) | 1.089 | 12 |
  | menu song with the 8 effects of `sound_menu_events` (same, plus its `--sound-effect` list) | 1.405 | 72 |
  | race 1, set 3 (`race_set3_8094`, 7,740 frames) | 1.482 | 1,412 |
  | race 2, set 4 (`race_set4_17574`, 10,990) | 1.523 | 7,513 |
  | race 3, set 5 (`race_set5_30292`, 9,702) | 1.763 | 7,010 |
  | race 4, set 6 (`race_set6_41951`, 10,621) | 1.345 | 1,109 |
  | race 5, set 3 (`race_set3_54313`, 5,800) | 1.483 | 1,496 |

  (the races: `--screen boot,sound_setN --sound-replay notes/sound/seq_tools/replay/race_setN_FROM.txt`.)
- **Decided:** one fixed output gain, `OUTPUT_HEADROOM` = 0.5 (-6 dB) in `port/sound/mixer.c`,
  on the whole mix after the echo: the loudest measured (1.763) becomes 0.881, about 1.1 dB below
  full scale. No compressor or limiter: a fixed gain keeps every voice's level relative to the
  others as before, and nothing measured needs more. The clamp stays as a guard only.
- **After:** peaks 0.545 (menu song alone), 0.702 (with effects), 0.741, 0.761, 0.881, 0.672,
  0.742 (races 1-5); 0 samples clamped in all seven. Re-rendered (git-ignored):
  `notes/sound/menu_set1_native.wav` (the menu song alone, as before) and
  `notes/sound/race_set3_replay_native.wav` (race 1).
- **Tests:** no test hashed audio samples (the sound tests fingerprint the player's events,
  which the gain does not touch: all unchanged). `sound_menu_wav` now also requires `peak 0.x,
  clipped 0`.
- **Open:** the level by ear against the original (the owner); a set or race louder than these
  seven would clamp again (the WAV line shows it).

## The pre-race screen drawn natively (step 4, 2026-11-26)

- **Identical to the original pixel for pixel** (`explore_menu.txt`, offset 150; `RACE` chosen
  in the championship): the bar (`$E175`), port frames 6563 and 6568 against `frame_06716.png`
  and `frame_06721.png`; the closed shutter (`$D784`/`$8934`), port 6571/6573 against
  `frame_06734.png`/`frame_06735.png`; the course view opening (`$E28C`), port 6585 and 6586
  against `frame_06751.png` and `frame_06752.png`. 0 of 57,344 pixels different each. The
  console's load takes 13 frames longer than the port's, so for the open view the input is
  re-aligned (`--movie-offset-from 6571 163`); then port frame N matches bench `frame_0(N+166)`:
  N = 6583, 6590, 6595-6599, 0 pixels each (meter, planets' shadows, discs, scroll, objects);
  the glow frames 6622 and 6625 against `glow/frame_06788.png`/`06791.png`, 0 pixels (leader
  lines and their glow on screen, brightness 5 and 3); the other fade frames (6605-6628 against
  `frame_06771` and `glow/frame_06775..06794`) differ only by 1 level in some channels.
- **Where the picture is taken: before the NMI (listed for the veto).** On the console this
  screen's frame code, right after its wait, still lands in the picture the NMI has just
  started: it streams the planets' shadow frames, writes the meter's 10 words, and rewrites the
  window tables `$7F:0000`/`$7F:0100` before the beam reaches them. The port draws every other
  screen right after the NMI, before that code runs. So this screen alone is drawn at the start
  of the next frame wait, before the next NMI (`port/platform/frame.c`): then the frame code's
  output is in, and what the NMI itself sent is taken as it sent it (the sprite table, captured
  at its upload; the glow word `$017C`, read when the NMI target `$E28C` is dispatched). The
  phase is the NMI target the port last dispatched. The screen's pictures come one frame later
  than before (the bar's first frame is drawn right after its NMI and shown twice). No game
  counter is stepped and no game routine is retyped in the drawing.
- **How, under the rule (`port/screens/race_start_screen.c`, `port/video/assets.c`):**
  - One drawing function for the screen, three phases. No VRAM-shaped buffer: the shutter map
    (`$9C:8FC3`) and the course pictures (`$92:80B2`: BG tiles, object tiles, BG3 tiles; the
    sun's 16 frames too, not used yet) are unpacked and converted at start-up and recognised at
    upload by WRAM source and content hash; the six course maps (`$7F:AE50`, `$CB10`, `$B550`,
    `$2000`, `$BD10`, `$C410`) are captured when the game sends them, by WRAM source and size;
    the blank BG3 tiles (`$7F:D210`) are checked blank. Colours from `$0500`. The upload
    destinations are ignored.
  - **Handed over, not computed:** the sprite table as the NMI sends it (`video_upload_oam`,
    `$81:0900`, `$220` bytes); each planet's shadow frame as the frame code streams it (128
    bytes from `$7E:8000 + n*$800 + frame*$80`: the source names the planet and the frame); the
    meter's 10 words as `draw_meter` writes them (`video_write_vram_word`: once the course maps
    are in, `draw_meter` is the only caller; a run of 10 words is taken only if it reads full
    tiles, at most one part tile, then empty tiles). The meter capture is by call pattern (like
    the VS panels before request J); a named note is to be asked of the decomp.
  - The streamed uploads come as three calls (`dma_stream_setup`/`_size`/`_kick`); the port
    joins them into one (WRAM source, size) at the kick, ignoring mode, target register and
    destination (`port/platform/video_events.c`; listed for the veto).
  - Everything not measured stops with a message (band lists, window table layout, map entries,
    object attributes, more than 32 objects or 34 tile slices on a line, a see-through shutter
    pixel while it opens, an open viewport line before the viewport is on, an animated sun:
    `$0700` not 0, never compared with the original).
- **With the camera moving** (`explore_pw.txt`, offset 150; the same course): port frame N
  matches bench `pw/frame_0(N+166).png` for N = 6508, 6511, 6514 ... 6565 (every third frame),
  0 pixels each: the viewport scroll ($0120 from $2A to $B1), the leader lines sliding and the
  glow at full brightness.
- **Per-line effects (for the owner's veto):**
  - **The merging shutter (bar phase):** each line shows a row of the championship's BG2 map;
    the row offsets are read from the band list `nmi_target_80E175` writes at `$1B00` for the bar
    height h (h from its first band, checked against `$0114`/`$0116`; every other byte checked
    against the routine's layout for that h).
  - **The closed shutter:** the fixed list `$81:C207` at `$1B00` (checked): lines 0-113 from the
    shutter map's second half, 114-223 from its first.
  - **The shutter opening:** `$017A` (v) with the four lists `nmi_target_80E28C` writes in step
    (`$1B00` row offsets, `$0D00` mode, `$0D28` masked layers, `$0D14` BG2 scroll reset), all
    checked against the routine's layout for v: lines before v and from 228-v show the shutter,
    the lines between the course view.
  - **The leader lines and the glow (lines up to 126):** window table `$7F:0000` (window 1) masks
    every layer to colour 0 (`$1BE6`); inside window table `$7F:0100` (window 2) the fixed colour
    the NMI sent (`$017C`/`$017D`) is added to BG1-3 and objects of palettes 4-7. Tables read in
    the format `window_shape`/`func_80DC5A` write (header, optional vertical line, horizontal
    line, empty run, 52-line disc block, end), checked.
  - **The discs' rims (lines 127-179):** the disc blocks of the same two tables; where exactly
    one of the two discs covers a point, every layer is masked to colour 0 (`$7CC6`).
  - **The backdrop split:** colour 0 is `$1BE6` up to line 126, `$7CC6` from line 127.
  - **The viewport scroll:** BG1-3 move by `$0120` on lines 127-179 (0 elsewhere).
  - **The starlight (lines 127-179):** where the front pixel is BG1 or BG3 (the black and the
    planets' shadows), the front object pixel at the same point is added.
  - **The planets' shadows:** BG3 tiles 2.. (16 per planet), their second plane as streamed.
  - **The meter:** row 6, columns 2-11 of BG2, the 10 words `draw_meter` wrote.
- **Tests:** `game_picture_racestart_bar` (6563), `game_picture_racestart_opening` (6585),
  `game_picture_racestart_open` (6598, re-aligned input), `game_picture_racestart_camera`
  (`explore_pw.txt`, 6544).
- **Open:**
  - Closed 2026-11-27 ("Closing the unmeasured stops", below): the animated planet (`$0700`
    not 0, called "the sun" here before it was seen: it is scenery kind 2, a 6x6 turning planet)
    is drawn from its streamed frame and compared in all four systems that have one.
  - The meter's capture is by call pattern until the decomp names it.
  - Fixed (2026-11-26, the brightness rule measured, below): the fade frames differed by 1 level
    in some channels (e.g. port 6605 against `frame_06771.png`: 5,424 pixels); now 0.
  - Objects of palettes 0-3 are drawn without the glow (as the screen's colour set-up says);
    the glow frames match, but this case was not isolated.

## The shop drawn natively (step 4, 2026-11-26)

- **Identical to the original pixel for pixel** (`explore_shop.txt`, offset 150; port frame N =
  bench `frame_(N+169).png`): the list of upgrade kinds, port 6332-6334 against
  `frame_06501..06503.png`; the fade-in at brightness 3 and 5, port 5748 and 5750 against
  `frame_05917.png` and `frame_05919.png`. The console loads the item screens more slowly, so for
  them the input is re-aligned (`--movie-offset-from 5800 166`): the Engine list's item screen
  (picture, price, level marks, typed text), port 8331/8333/8335/8341 against
  `frame_08500/08502/08504/08510.png`; an item sliding out while its text is cleared, port
  8270-8278 (even frames) against `frame_08439..08447.png`. 0 of 57,344 pixels different each,
  both halves (the bottom half is dark in one-player games). Measurements:
  `notes/probe/SHOP.md`.
- **How, under the rule (`port/screens/shop_screen.c`, `port/video/assets.c`):**
  - One drawing function, the top half only: task 2 takes the early leave in one-player games
    and its half stays dark (`$029B` = 0 for the whole run); a lit bottom half stops the port.
  - The top half's shadow block is one fixed, measured block while lit; it is checked byte for
    byte and the screen draws what it sets as constants: Mode 1, BG1 scrolled (4, 5), BG2
    (0, -1), no colour maths, and two fixed windows for the whole half: BG1 hidden at x 0..15 and
    77..85, objects at x 0..15. No per-line table: no HDMA channel is on in the shop (bench
    report over the whole movie).
  - Cartridge blocks, unpacked and converted once at start-up: `$8D:8000` (BG 1..304),
    `$88:8000` (BG 305..439), `$87:8190` (objects 0..79), `$8D:895F` (objects 80..163), the BG2
    map `$87:8000`, and the six lists' picture blocks (`$8F:8000`, `$99:8000`, `$9D:8000`,
    `$9C:8040`, `$9E:8000`, `$9D:8F55`). The shop is recognised by its four streams in order
    (`video_note_source`) and `$87:8000` noted per half; any other stream ends it. The VRAM
    destinations are ignored.
  - Captured when the game sends them, by WRAM source and size: the BG1 panel map
    (`$7F:0000`, 960 bytes), the static's 16 tiles (`$7F:0700`, 512 bytes, BG 442..457), the
    sprite table (`$81:0900`/`$0D00`, `$220` bytes) and the 256 colours (`$81:0500`, 512 bytes).
    The colours and the sprite table are taken at their upload, not read from RAM at draw time:
    the panel's frame hook rewrites the icon's colours in `$0500` right after they are sent.
  - Item pictures: the game unpacks the list's block to `$7F:0900` with no platform call, then
    sends slices of it, sometimes split by the frame's upload budget. An upload from
    `$7F:0900+offset` is recognised by its bytes against the block at that offset, inside one of
    36 measured pictures (block, offset, size, first object drawing; read from the bench's
    upload queue in `explore_shop`, `explore_buy`, `explore_menu`, `explore_pw`, the first
    drawing derived from the measured upload destination); its drawings come from the converted
    block, never from the sent bytes. A later picture replaces the drawings it covers (the parts
    in place are kept by object-drawing range, trimmed or split). Anything else from there stops
    the port (lists 6-10, `$97:8000`, were never reached), and so does any other upload from
    `$7F` while the shop runs (a map or the static's tiles split by the upload budget would).
  - Objects 8x8 and 16x16 from the captured table, the lowest number in front, layers back to
    front: backdrop, objects 0, objects 1, BG2 low, BG1 low, objects 2, BG2 high, BG1 high,
    objects 3. Map entries, object attributes, more than 32 objects or 34 slices on a line:
    checked against what was measured, anything else stops.
  - Drawn at the existing two-task draw point (before the NMI): every piece is as the last NMI
    sent it; the brightness `$019B` changes only inside the NMI. No game RAM written, no game
    routine called, no game formula retyped.
- **Per-line effects:** none.
- **For the owner's veto:** (1) the item pictures' parts kept by object-drawing range, trimmed
  and split as new parts arrive: the closest this screen comes to a video-memory-shaped
  structure (it holds only named pictures of named blocks); (2) the first drawing of each
  picture, derived from the upload destinations measured on the bench (the port ignores them at
  run time); (3) the colours and the sprite table taken at their upload, where the championship
  reads them from RAM at draw time.
- **Coverage:** the port's own runs (explore_shop with both alignments, explore_menu,
  explore_pw, race1, autopilot_60k) draw the Paintshop picture and six of the Engine list's
  seven; Engine `+$2E40` and the Tires, Gearbox, Armor and Boost rows come from the bench's
  upload queue only and were never drawn or compared by the port.
- **Tests:** `game_picture_shop_list` (6333), `game_picture_shop_fade` (5750),
  `game_picture_shop_item` (8333, re-aligned), `game_picture_shop_slide` (8274, re-aligned).
- **Open:**
  - The panel's static differs from the original (port 8346 against `frame_08515.png`: 2,937
    pixels, all inside the static's square): the random state differs after the console's extra
    load frames; the drawing of the static's tiles and map is the same code path.
  - Fixed (2026-11-26, the brightness rule measured, below): the fade frames differed by 1 level
    in some channels; port 5747..5758 now 0 pixels.
  - **The first lit frame (brightness 1, port 5746 against `frame_05915.png`, 21,602 pixels):
    analysed 2026-11-26, not a draw-point or hand-off matter; kept black.** The traced words
    (frame counter, NMI target, both halves' brightness, fade, slots, hooks, queues) are the
    same on both sides, step for step (port frame N = bench step N+166): the NMI that starts the
    fade (`$019A` = `$0100`, port 5745, bench 5911) comes while task 1's queue still holds the
    panel's map (head `$018C` = 2, tail `$018E` = 0); the queue is sent at the next NMI (5746 /
    5912: head = tail = 4), from which on the port matches (5747 = `frame_05916.png`, 0 pixels).
    So the original's brightness-1 picture shows what the video memory still held: the shop's
    BG2 is right, but the BG1 panel shows a map left there from before (which screen's was not
    checked) read with the shop's tiles (stray letters in the list and price areas), and no
    objects (the list, the credits and the icon are absent: the sprite table at `$016E` holds no
    visible object at port 5745, 47 at 5746). Drawn from the later map, 2,718 pixels still
    differ, all in those areas. The
    port cannot draw the left-over video memory without a model of it (no VRAM-shaped buffer),
    so it keeps the frame black (the screen is recognised only once its pieces are in).
  - Lists 6-10, player 2's half and the two-player shop were never measured: they stop the port.
    Lists 6-8 closed 2026-11-27 ("Closing the unmeasured stops", below); list 9 waits on the
    decomp (request R; closed since `fb43adc`), list 10 never opens; the two-player shop is
    drawn since 2026-11-29 ("The two-player shop", below).

## The ticker drawn natively (step 4, 2026-11-26)

- **Identical to the original pixel for pixel on every frame** (`--screen ticker` from
  `notes/tick/wram_before_tick.bin`, `autopilot_60k.txt` step 15857; port frame F = bench
  `frame_(F+15868).png`): all 625 frames, 0 to 624, 0 of 57,344 pixels different each: the dark
  start, the fade-in (brightness 1..14), the lit run with the road stripes passing and the
  scrolling texts (the player's result, then the `$81` "SECRET BONUS" lines and the end marker),
  and the fade-out (14..1). Measurements: `notes/probe/TICKER.md`, section F (the earlier
  probe's object drawings and colour 0 were the bottom half's; corrected there).
- **How, under the rule (`port/screens/ticker_screen.c`, `port/video/assets.c`):**
  - One drawing function, the top half only: task 2 takes the one-player early leave and its
    half stays dark (`$029B` = 0 the whole run); a lit bottom half stops the port.
  - The top half's shadow block `$019C..$01C1` is one fixed block for the whole run, checked
    byte for byte: Mode 7, BG1 and objects on the main screen, objects 8x8/16x16 with their
    drawings at the font, no windows, no colour maths.
  - Cartridge blocks, unpacked and converted once at start-up: the Mode 7 drawings `$88:8C7D`
    (101 8bpp tiles), the Mode 7 map `$95:8000` (17x7 tiles at the map's top-left, tile 0
    elsewhere), the object drawings `$88:8601` (the font, 186 tiles, already a known block).
    The ticker is recognised by its load in order: `$88:8601` noted and sent, then three
    streamed uploads joined at their start (the tiles by size and content, the map cleared from
    `$81:CBF8`, its byte checked 0, then the map's 7 rows of 17 bytes, each compared with the
    block's row). Any other unpacked stream ends it. The VRAM destinations are ignored.
  - Captured when the NMI sends them: the top half's sprite table (`$81:0900`/`$0D00`, the last
    one sent) and its 256 colours (`$81:0500`).
  - Objects from the captured table, the lowest number in front; checked: drawings 0..185,
    priority 0, 1 or 3, at most 32 on a line. Priorities 1 and 3 in front of the picture.
- **Mode 7 use (listed for the owner's veto):** lines 0..107 show the 128x128 Mode 7 map
  through the game's own view block `$012E..$013D` (ticker_scene_step: two offsets, the matrix,
  the centre), read at that fixed address in the format the routine writes. In every measured
  frame (the pass after a race, `$03A8` = 5) the matrix is the identity and the centre (64, 28):
  the code checks those six words and draws the map moved by the two offsets (13-bit, wrapping
  at 1024); a turning or zooming view stops. Screen line y is the picture's line y + 1.
- **Line splits (listed for the veto):** (1) the split at line 108 (the menus' line interrupt):
  lines 108..223 black, the bottom half being dark; (2) the screen's four line tables
  (`$81:CBF9..$81:CC0E`, cartridge) hand the top's view block to lines 0..115 and the bottom's
  (`$022E..`) from line 116, which lies in the dark half: nothing of the second is drawn.
- **Where the view is taken: when the NMI runs (listed for the veto).** Task 1 writes the next
  view block right after the NMI, while the picture is being drawn, and the line tables take it
  at the picture's first line: the bench's picture after the NMI of step N shows step N-1's
  block with the sprite table that NMI sent. The port takes the block in the two-task branch of
  `platform_wait_vblank` just before `nmi_prologue` (`ticker_screen_note_nmi`), and draws at the
  existing two-task draw point. Read at the draw point instead, the Mode 7 picture was one
  step (3 pixels) off: port 142 against `frame_16010.png`, 144 pixels at x 253..255 (the box
  entering on the right); the objects, the road stripes among them, matched. No game counter is
  stepped, no routine retyped.
- **Per-line effects:** none besides the split above (the line tables carry one block a half).
- **Tests:** `game_picture_ticker_fade` (port 23, brightness 11, `frame_15891.png`),
  `game_picture_ticker` (port 142, `frame_16010.png`), `game_picture_ticker_bonus` (port 382, the
  `$81` text, `frame_16250.png`), all from the saved memory (skipped where absent).
- **Open:**
  - The zoom-in (`$03A8` = 0: the turning matrix and the sparks) was never reached in a bench
    movie: it stops. So do a priority-0 object over an opaque picture pixel (never happened;
    the title has them behind), a lit bottom half and priority 2.
  - In full runs the ticker follows a race, which the port cannot run yet (DSP-4).
  - The port's fade runs half a step out of phase with the bench's (`$019A` low byte `$00`
    against `$80`; the cause is not located, the port's load also takes 7 frames fewer); each
    drawn picture's brightness still matches.

## The brightness rule measured (2026-11-26)

- **The rule the bench's pictures follow at brightness 1..14:** each 8-bit channel c (the
  5-bit colour widened as `c5 << 3 | c5 >> 2`) becomes `(c * ((b << 16) / 15)) >> 16`, integer
  division first. Brightness 0 is black, 15 unchanged. The shared `screen_apply_brightness`
  (`port/screens/screens.h`) used `(c * b * 17) >> 8`, one level low in some channels at
  brightness 2, 4 and 6..14 (identical at 1, 3 and 5). `champ_screen.c` had its own copy for
  each half; it now calls the shared one (`screen_apply_brightness_lines`).
- **Checked:** every fade frame of the ticker's fade-in and fade-out (0 pixels; before, up to
  26,212 pixels a frame, all off by exactly one); the pre-race fade, port 6605, 6609,
  6612, 6614, 6616, 6619, 6622, 6625, 6628 against `frame_06771.png` and
  `glow/frame_06775..06794.png` (brightness 13 down to 2): 0 pixels each (before: e.g. 5,424 at
  6605); the shop's fade-in, port 5747..5758 against `frame_05916..05927.png` (brightness
  2..13): 0 pixels each. The ticker's colours rule out `c * b / 15` at every level. Port 5746
  (shop, brightness 1) still differs: the panel's map is not sent yet there; the original shows
  left-over video memory (analysed in the shop's section).
- **Tests:** all 35 earlier tests pass with their hashes unchanged, so nothing was re-pinned.
  The new `game_picture_ticker_fade` pins a fade frame at brightness 11.

## The race: measured (2026-11-26)

Measure only: nothing of the race is drawn. Full report in `notes/probe/RACE.md` (local); bench
with the firmware DSP-4 (`--dsp4-firmware`; bsnes v087 fetched by the decomp's
`tools/refbench/fetch.sh`), `autopilot_60k.txt` and `race1.txt`.

- **Pacing (for the owner; not decided here).** The race loop waits until the NMI has taken its
  last picture (`$00B8` bit 0), not a fixed number of vblanks. On the bench every loop step took
  2, 3 or 4 vblanks, never 1: `autopilot_60k.txt`'s first race, 3045 steps over 8151 NMIs (995
  of 2, 2042 of 3, 7 of 4; about 22 pictures a second); `race1.txt`, 1027 steps (692 of 2, 334 of
  3). The body alone takes 368-691 scan lines. The bench's firmware DSP-4 answers at once, so a
  console lags at least this much. Motion is scaled by the vblanks the step took (`$1E9E`); a
  few things are per step (the nitro shake's random draws, the automatic gear index). The HUD
  (`race_hud_draw`) is drawn only by NMIs that do not take a picture (3033 of them; 0 of 3045
  taking ones), so a port running one step per vblank would never redraw it. Whether the port
  runs one step per vblank or keeps 2-3, and how the HUD then gets drawn, is the owner's
  game-speed question (decided: "Race pacing", below).
- **Entry: `--screen race`** runs `race_wrapper()` from the original's WRAM at its first
  instruction (`$82:8342`, step 7903 line 10), `notes/race/wram_before_race.bin`. No step end is
  clean there (the end of step 7902 is before `top_race_prep`: `$0005`, `$0008`, `$0024`,
  `$03E0` still change), so `tools/make_reference_memory.sh` patches the bench for one run (a WRAM
  write at that PC) and restores it.
- **The race NMI in the port:** target `$85:8377` → `nmi_race_prologue`, then `$0008` = `$838A`
  (`nmi_race_tail`, during the load) or `$83CE` (`nmi_race_full`), as measured; anything else
  stops. The band IRQ `$85:87BA` is not run (it only sends the chip the band streams; its one
  WRAM word `$00BC` is the band cursor).
- **The load gets through:** `race_load`, `race_sound`, the track, the road's first frame; the
  port stops at port frame 89 at the first DSP-4 sprite command (`object_sprites_stream`, `$09`)
  in the first `race_frame_draw` (test `game_race_load_runs`).
- **`$8D:8B70` is not track-dependent** (the premise was wrong): `race_load` always sends those
  32 colours. Added to the palette catalogue as "race colours 0-31".
- **Track-dependent blocks: the game's own tables, enumerated at start-up.** The race's track
  pictures are unpacked by the game from tables indexed by the track (`$83:8410` → `$83:8447` →
  `$83:8585`/`$8597`: 9 packed tile sets; `$84:FD33`, `$84:FDA1`/`$FE0F`, `$84:FE7D`; the HUD's
  laps-total digit `$83:A484` by `$1F06` (first called a "sky row"; corrected by the race
  measurement, `notes/probe/RACE.md`); the objects' table `$86:AE36` → `$86:0000`). Chosen: the drawing run converts every
  entry these tables name at start-up (as the other screens' named blocks) and recognises each
  upload against that catalogue by WRAM source, size and content; the port never reads `$047B`
  to pick a block (that would retype the game's choice). Not cataloguing only the tracks the movies
  reach. Checked: from each race's wrapper memory, the port's WRAM after its own load (the C
  reading the same tables) equals the bench's at `race_track_start` for tracks `$00`, `$22` and
  `$0C`, except the pads and counters (`$000C-$0024`, `$00BA`), the stack, and `$045F` on track
  0 (a sound flag; port `$01`, bench `$FF`: a timing difference, not a port bug, see "Race
  pacing", check O).
- **Draw point: after the NMI** (the usual one, not the pre-race screen's). At three anchors no
  byte of a live table (windows, both scroll tables and their data, the band streams, band list,
  mode bytes, the live sprite table) changes between the picture's first band IRQ and the next
  NMI; the bench's HDMA report lists mid-picture writes into enabled tables only at
  `$0200-$0203` (134 of about 6,900 frames) and `$11B2-$11B5` (8), besides the first frame.
- **Not done here:** the sky/road/HUD band rows against pictures, the catalogue code, any drawing.

## Race pacing (2026-11-27)

**The owner (verbatim):** "é um port, então não se beneficiar de hardware infinitamente mais
potente é maluquice também, porém para quem quer uma opção mais próxima do original também
deveria ser possível". Under the rule "nem 1% emulador" (no CPU/PPU/sound/DSP-4 model; never
change or predict the game's logic in the port).

**Decided (with the advisor):** a port setting, "screen refreshes per race step",
`--race-refreshes N`: **2 by default** (the game as written with the console's slowdown
removed: the console's own light-scene rate, about 30 pictures a second), **3** allowed (the
console's heavy-scene rate, closer to the original), anything else refused at start-up. 1 is
not offered: the HUD would never be redrawn (only NMIs that do not take a picture draw it) and
the per-step logic (gear index, the nitro shake's random draws shared with the AI's route
choice) would run about 3x faster; it would need game-logic changes. A fixed count is a pacing
setting, not a CPU model: the console's count comes from its CPU and DSP-4 time, which the port
does not have and does not estimate. True 60 pictures a second (drawing interpolated between
steps) is parked for later. No settings file exists yet; the setting is a command-line option
(README, Settings).

- **Without pacing the port runs 1 refresh a step** (checked by reading the decomp at `0aa501a`):
  the loop `race_mode_one` is head, `race_frame_wait` (`while($00B8 & 1) platform_wait_vblank()`),
  body, `race_frame_rest`; the head and body never wait (every `platform_wait_vblank`,
  `wait_frames`, `wait_one_frame`, `wait_03e0` and `wait_flag_76` call in `src/` listed with its
  function: the one-player race's are `race_wrapper_head`/`_tail`, `race_sound` and its set
  loader, `race_track_start_head`/`_tail`, `race_frame_wait`, `race_pause` and `race_end`; the
  generic ones, `fade_out_wait`, `queue_unpacked_upload`, `wipe_columns`, have no caller in the
  race), so the port's wait sees exactly one
  race NMI (`$85:8377` → `$83CE`, `nmi_race_full`), which takes the frame (clears bit 0) and
  ends the wait. `nmi_race_tail` (every race NMI) sends the sound message (`sound_frame`), reads
  the pads (`pads_read_long_2`) and counts `$0024` and `$00BA`; `race_frame_rest` keeps `$00BA`
  in `$1E9E` (the step's refresh count, which scales the motion) and clears it.
- **Where the refreshes go:** `port/platform/frame.c`, `race_wait_refreshes()`, keyed on the
  race's NMI: vector `$85:8377`, `$0008` = `$83CE`, and the frame requested (`$00B8` bit 0) at
  the wait's entry. That wait gets N refreshes, each a whole `refresh()` as at any other wait:
  input pumped, the full NMI dispatch (the first takes the frame; the others are the HUD's NMIs,
  with their pads, sound message and `race_hud_draw` as the game has them), the picture
  presented, a frame of sound, pacing to 60.0988 Hz, the port's frame counter +1 (so `--movie`
  stays one line per refresh). Every other wait gets 1.
- **Waits excluded (frame waits):** `wait_frames` waits for `$0024` to reach an exact value, so
  several refreshes in one call would overshoot it and hang. With the frame requested these are
  the pause's (`$0026` bit 4, set by `race_pause`) and `race_end`'s (the loop over:
  `race_frame_rest`'s own end test, `$0146` = 0 and no brightness in `$014A & $0F00`, still
  holds, since no NMI runs between the rest and the next wait in the port). Before step 1 the
  only wait is `race_track_start_tail`'s frame wait (frame not requested), so **step 1 takes 1
  refresh** in the port (the console's step 1 counts from that frame wait: 3 in the recording).
- **Open point: where the HUD's NMIs fall.** On the console the NMIs that do not take a frame
  fire during the step's body (the body takes 368-691 scan lines); the port can only place them
  at its wait, right after the taking one, before the body. Same count and order relative to the
  taking NMI, different place relative to the body's writes (e.g. `race_hud_digits` sets
  `$00B8` bit 2 in the body: on the console the HUD NMI of the same step may already draw those
  digits; in the port they are drawn at the next step's wait). Measured on the bench (W lines of
  `notes/race/probe_autopilot_16300.log`): `$00B8` at the wait's entry is `0000` 1181 times,
  `0001` 1852, `0004` 12, never `0005`; in the port it will be `0005` at every step (the digits
  always pending when the HUD's NMI runs).
- **Open point: the step after a pause.** The pause's first frame wait takes the frame (its NMI
  clears bit 0), then `race_frame_rest` clears `$00BA`; the next step finds the frame not
  requested and does not wait, so its rest keeps `$1E9E` = 0 in the port, a value the console
  never produces (there NMIs fall during that step's head and body), and some motion code loops
  on it (`misc.c` near `$ED8A`, "one step per frame counted in `$1E9E`"). Not reachable yet; to
  be settled when the race runs.
- **Test only: `--race-refresh-replay FILE`** plays the refresh count the original took at each
  step, recorded on the decomp's bench with the DSP-4 firmware (`notes/race/race_refreshes.txt`,
  `DSP4_FIRMWARE=... tools/make_reference_memory.sh`: `$1E9E` at every loop head after the first
  and at `race_end`; 3045 steps of `autopilot_60k.txt`'s first race: 999 of 2, 2039 of 3, 7 of 4;
  counted between rests, so slightly different from the head-to-head 995/2042/7 above). Like
  `--movie`, it is a recording of the original, not a processor model; it never ships as a
  setting. Line 1 (step 1) is skipped (no wait to place it); the port's first race wait takes
  line 2; after the last line the setting applies.
- **Tested** (`ctest`; local files under `notes/race/`, skipped where absent):
  `port_race_refreshes_refuses_{1,4,2x}` (no ROM needed); `game_race_load_runs`,
  `game_race_load_runs_paced_3`, `game_race_load_runs_refresh_replay` (the load and the first
  frame reach the same stop, `object_sprites_stream` at port frame 89: step 1 is not paced);
  `game_race_wait_{default,3,replay}`: `--screen race_wait` runs the game's `race_frame_wait()`
  once from the original's WRAM at that wait with the frame requested
  (`notes/race/wram_race_wait.bin`: the first entry from loop step 300 on), giving 2 / 3 / 3
  (step 2's recorded count) refreshes, `$00BA` the same, `$00B8` 1 → 0, no stop. The replay was
  thus exercised at one wait only (its line 2, on a step-300 memory). By hand: the same dump
  with `$00B8` bit 2 set (the port's usual case, which the bench never shows at a wait), the
  second (non-taking) NMI ran `race_hud_draw` without a stop (bit 2 cleared).
- **Untested** (the race cannot run past port frame 89 until `$09` is native, request A): any
  step's body and rest after a paced wait (`$1E9E` = N reaching the motion code), the HUD drawn
  in a running race, the pause and `race_end` exclusions in a run, the replay past its first
  line in a run, a whole race at 2 or 3 against the original's timing, input feel.
- **Check O (`$045F` after the load), answered:** not a port bug. On the firmware bench
  (`autopilot_60k.txt`) `$045F` = `$01` at `race_track_build` (`$82:856D`, step 8093 line 220)
  and `$FF` at `race_track_start` (`$82:85D6`, 8110 line 253), with 18 race NMIs (`$838A`,
  `nmi_race_tail` → `sound_frame` → `sound_send_message`, which writes `$FF` after every message)
  in between: the console's load frames (the only writer of `$FF` in `src/` is
  `sound_send_message`; the others write `$00`/`$01`: `boot.c`, `race_sound`, the set loader,
  `sound_load_menu`, the VS sound). The port has no wait in `race_track_build`; its `$01`
  goes out with the first race NMI after it (`race_track_start_head`'s frame wait, port frame
  87 → `$FF` at 88).
- **Check N (the wrapper's mode 1), confirmed:** WRAM at the mode call (`$82:83B8`, every entry)
  on the firmware bench: `$03DC` = `$2001` (mode 1, `$82:89B5`) at steps 44736 (track `$14`)
  and 57099 (track `$13`), both with `$047C` = `$FF00`; the other entries mode 0 (7903, 23259,
  33079) or 2 (20362, 39876). Reported to the decomp (docs/decomp-requests.md, N).
- **Since then:** the race runs in tests with a recording of its DSP-4 sprite calls ("The DSP-4
  tape (tests only)", below): 911 refreshes from the loop's first head, every `$09`/`$06` call as
  recorded, `$1E9E` reaching the motion code at the recorded counts.

## The DSP-4 tape (tests only) (2026-11-27)

**REMOVED 2026-11-28 (decomp `e152ffc`: the one-player race's `$09`/`$06` native).** The file
`port/platform/test_dsp4_tape.c`, the flags `--dsp4-tape`/`--dsp4-tape-nmis`, `--screen
race_loop`, its tests and `record_race_tape` are gone; the race runs from `race_wrapper` to its
end with the native commands (tests `game_race_runs*`). Kept below as the record of what was
measured with it.

**Listed for the owner's veto: two test-only recordings, nothing in the shipped path.** Under the
rule "nem 1% emulador" no DSP-4 model goes into the port, not even in a dev build (the
byte-protocol model was refused: "The DSP-4: no chip-protocol model in the port"). A tape is a
recording, like `--movie` and `--race-refresh-replay`: values taken from one bench run, replayed
in order, nothing computed. It lets the one-player race run in tests while the decomp finishes the
native sprite commands (request A); it is deleted when the race's C calls them (the decomp has
`dsp4_list_*`, `dsp4_objects_*`, `dsp4_high_table` in its gate).

1. **`--dsp4-tape FILE`** (`port/platform/test_dsp4_tape.c`, the one place): `dsp4_port_read16`
   answers the next recorded read; `dsp4_port_write16` must equal the next recorded write, and
   any difference stops the port (`port_fatal`: the call's index, its bench step, expected and
   got, the port frame). Without the flag both calls stop the game with the old message.
2. **`--dsp4-tape-nmis`** (a second recording, vetoable on its own): the tape also says where the
   bench ran each race NMI between two of those calls (from loop step 1's head on); each is run
   there as one whole port refresh (input, the NMI dispatch, the picture, sound, pacing, frame
   counter), and each race-loop wait takes the next one instead of the pacing setting's count.
   `--race-refresh-replay` is then unused. Without it the tape's NMI lines are ignored.
3. **`--screen race_loop`** (frame.c, test scaffold): `race_mode_one`'s loop (head, wait, body,
   rest) and `race_end` retyped from the decomp's C, entered from the original's memory at the
   loop's first head. It does not follow the decomp by itself: if `race_mode_one` changes, this
   copy must be changed by hand (it goes with the tape).

- **Source (decomp `ca47c97`, bench clone `~/tg3000-decomp-bench` checked out there and
  rebuilt):** `tools/make_reference_memory.sh`, `record_race_tape`, one run of
  `autopilot_60k.txt` (its first race, track `$00`: `race_wrapper` at bench step 7903 to
  `race_end` at 15760). The bench's **default DSP-4**, not `--dsp4-firmware`: the port answers
  `$01`/`$07`/`$08` with `src/dsp4.c` as that bench does, and the firmware run takes another path
  from the race's first frames (a first-frame rounding `src/dsp4.c` does not model). So the
  `$09`/`$06` answers on the tape are the bench's clean-room stand-in's, **not the console's**.
  The bench's own formats are reused: `--dsp4-tape-out` (every data-port byte: PC label, value,
  read/write) and `--dsp4-report` (each PC label's command); a one-run patch of `bench.c`
  (restored with `git checkout`, as the script's other patches) adds the marks only. Kept: the
  bytes at the PC labels the report gives `$09` and `$06` (no such label is shared with a
  native command: checked), paired into words (both bytes of a word carry the same label).
  Checked: 2848 `$09` streams, each opening `0009 0080 00A9 0000 0000 0100 0004`, and 2848 `$06`
  loads, each one write and 16 reads: 4,727,876 calls, 2848 loop steps.
- **Files (local, `notes/race/`, never in git; `race_tape*.txt` also in `.gitignore`):**
  `race_tape.txt` (`W hhhh` / `R hhhh` a call each; `N S` a race NMI the bench ran before the
  next call, in bench step S; `P S` one after its step's last call and before its rest, run as
  that call returns; 7561 N, 86 P), `race_refreshes_tape.txt` (`$1E9E` per loop step, this run:
  904 of 2, 1937 of 3, 7 of 4; the firmware run's `race_refreshes.txt` stays for its tests),
  `race_tape_marks.txt` (every NMI, loop head, first wait entry, rest, with bench step, `$00B8`
  and the raw tape position), `wram_race_loop.bin` (WRAM at the loop's first head, `$82:8645`,
  bench step 8112), `tape_anchors/` (below).
- **Test scaffold `--screen race_loop`** (frame.c): `race_mode_one`'s loop and `race_end` as the
  game has them, from `wram_race_loop.bin`. Needed because of finding 1.

**Findings (measured, in order):**

1. **From `race_wrapper` (`--screen race`, the tape alone): stop at port frame 89, call 439**
   (bench step 8113), in step 1's first draw: `object_sprite_shadowed`'s bob height, read from
   the frame counter `$0024` through `$84:A200`: `FFC5` against `FFC7` (test
   `game_race_tape_wrapper_stop`; the same with the firmware run's `race_refreshes.txt`, whose
   lines are not used before frame 89). The counter differs by the load's length: from
   `race_wrapper` to the NMI before step 1's first draw the console ran 210 NMIs (one menu NMI and
   209 race NMIs, bench steps 7903-8112), the port 89 (its waits only; the rest is the console's
   CPU time, which the port has not and does not estimate). Measured: `$0024` = `$0058` in the
   port at frame 89 and `$00D1` in the original's memory at the loop's first head (121 apart),
   both just before the NMI of bench step 8113. With the tape's NMIs placed
   (`--dsp4-tape-nmis`) the same stop comes at frame 90: placement does not rescue this entry. Not pacing, not step 1's
   count (step 1 has no race wait in the port or on the bench: `$00B8` = 0 at its wait in both);
   not fixable in `frame.c` without a CPU model. Harmless for a player (an animation phase); for
   the tests the race is entered at the loop's first head instead.
2. **From the loop's head with the tape alone: stop at frame 0, call 439** (`FFC8` against
   `FFC7`): the bench's NMI of step 8113 fell in step 1's body before its stream, and the port
   runs NMIs only at its wait. Measured over the run: 2084 of 2848 steps have an NMI between two
   of their `$09`/`$06` calls, and 1039 of 2847 steps took their frame before the wait (in the
   rest or the head). Placing the HUD's NMIs at the wait (the "open point" of "Race pacing") cannot
   follow the tape past one step; hence `--dsp4-tape-nmis`.
3. **With `--dsp4-tape-nmis` and the movie's pads (`--movie-offset 8113`): 911 refreshes**, loop
   steps 1-389, bench steps 8113-9023 (about 15 s of race), every call as recorded, port frame F =
   bench step F + 8113 throughout (the tape checks it at every NMI). Tests `game_race_tape_runs`
   (900 refreshes, 530,261 calls) and `game_race_tape_stop`. Fixed on the way, in the tape's
   placement (port side): 86 NMIs fell after a step's last call and before its rest (the first at
   loop step 9, bench 8138); run at the next call they counted for the next step (`$1E9E` 2
   instead of 3 at step 9, stop at frame 28); now `P`, run as the call returns. Without the movie
   the run stops at frame 578 (the pads drive the car).
4. **The stop at frame 911, call 538280** (bench step 9023, loop step 389): `object_sprite_shadowed`
   again (`FFC1` against `FFC0`): the bench's NMI of step 9023 fell after call 538274 and before
   the object's `$0024` read; the port can place a recorded NMI only at a call, here 538275, after
   the read. The limit of a tape placed at DSP-4 calls. Checked: with that one NMI marked to run
   after call 538274 instead (a scratch copy of the tape), call 538280 passes and the run goes to
   frame 965 (bench step 9077, loop step 408), the next known stop: in step 407 (bench 9073) an
   NMI fell between `race_frame_rest`'s read of `$00BA` and its clear, counted by no step on the
   console; the port counts it for the next step. Running every mid-step NMI right after the
   previous call stops sooner (frame 670).
5. **WRAM at three anchors** (`tape_anchors/`: the bench's WRAM at the entry of the J-th taking
   race NMI, the first from about 1 s, 3 s and 10 s on that falls in the loop's wait, as the
   port's do; the bench's pictures of that step and the next, **mis-paired:** a bench
   `frame_N.png` shows step N-3's picture (the bench renderer's two alternating buffers), so port
   frame F pairs with `frame_(F+8117).png`, and the saved pictures are earlier ones (the WRAM
   comparison below is not affected). The port's by `--wram-out` at frame
   bench step - 8113; `notes/race/tape_anchor_diff.py`): takes 25 (bench 8171, port frame 58), 72
   (8271, 158) and 221 (8624, 511) **equal the bench's but for `$00BC`** (the band IRQ's cursor;
   the port does not run that IRQ) **and `$1FD5-$1FF3`** (the 65816 stack, which the C does not
   use): 31, 30 and 29 bytes. (Two takes during the head, 70 and 220, differ also in the head's
   work half done on the bench: scratch `$0114-$011E`, the race order `$1E6A-$1E90`, the cars at
   `$FAxx-$FCxx`; hence anchors at the wait.)

**Not done here:** no change to the shipped pacing; the `frame.c` edits are test hooks only (one
line in `race_wait_refreshes`, `port_refresh_once`, `race_loop`). The expected cause, step 1
taking 1 refresh where the console took 3, is not the first stop and stays open (with the NMI tape
its NMIs are placed; without it, the port's step 1 keeps `$1E9E` = 1). The anchors were chosen
again, at takes in the wait, after a first set (takes 25, 70, 220) caught the head half done.

**Since decomp `c38d5ee` (2026-11-27):** `oam_high_load` (`$06`) and the sprite list's opening
are native, the `$09` stream not yet; the native `$06` then lacks the stream's entries, so no
recording can match the bench in this half-wired state. `game_race_tape_runs` and
`game_race_tape_stop` are disabled until the stream lands (`game_race_tape_wrapper_stop` still
passes). **Open items:** the native `$09`/`$06` (request A), then this file and the flags go; the race
drawn (nothing of it is drawn yet); for the shipped pacing, the HUD's NMIs and the frame counter
advance at the wait in the port and during the body on the console (an animation phase of a
frame, not a game difference); the pause and `race_end`'s frame waits under the NMI tape
(untested: the run stops before them).

## Closing the unmeasured stops (2026-11-27)

Ordinary play reached states the port stopped on because they were never compared. New input
movies (the port's own, `notes/movies/`, local and git-ignored, the bench's text format; their
recipes below and in each file's header; the scripts that made and compared them in
`notes/movies/tools/`), run on the decomp's bench at the pinned `ca47c97` and in the port.

- **How the movies reach later championships: the password screen's star names.** The code table
  at `$8A:CDAB` (strings XOR `$9A`) holds 12 star names (`password_code_run`: `MERAK` track 0,
  `ZOSMAR` 3, `SARIN` 7, `ALDERAM` `$0B`, `KAJAM` `$0F`, `LESATH` `$14`, `MIRAM` `$18`, `SUBRAT`
  `$1C`, `TOYGETA` `$20`, `VEGA 5` `$23`, `NAOSPHEIN` `$27`, `KRAZ` `$2A`). Typed (the grid's
  taps as `tools/password_movie.py`, with the 60-step glide wait for every last-column key, SPACE
  included), they set `$0444`; then 1 PLAYER FULL starts the championship at that track and
  `top_tallies` opens the shop lists the earlier tracks would have (`result_tally`). The
  difficulty variant (`$03DC` bits 8-9) is OPTIONS > DIFFICULTY (once: variant 1 to 2). All
  measured on the bench: `$0444` = `$2A`, `$03DC` = `$1110` / `$1210`, the list counts at `$036E`.
- **Movies:** `star_<name>.txt` (12: `code_infodata.txt` to the password screen, the name typed
  from step 3700, its tail from 5100 to the track description); `shop_buy_jump.txt`,
  `shop_buy_attractor.txt`, `shop_buy_warp.txt`, `shop_buy_infrared.txt` (OPTIONS, DIFFICULTY
  once, PASSWORD, KRAZ, 1 PLAYER FULL, RACE, the track description; in the shop Down to the
  list, A, B: one item each, see request Q); probes `kraz_probe.txt`, `kraz_probe2.txt`,
  `hard_probe.txt`, `two_probe.txt` (2 PLAYERS; also a test movie), `split_probe.txt`. The bench
  pictures named below are kept in `notes/movies/ref/` (renamed by test).

**Closed, pixel for pixel against the bench (0 of 57,344 pixels):**

- **The pre-race screen's animated planet** (`scenery_build` kind 2: `$0700` = its step, a 6x6
  block of BG1 tiles 476..511 from map word `$11DC`, palette 4). In every frame the frame code
  sends its picture (a stream in the C until decomp `e106256`, a plain VRAM upload to `$2DC0`
  since, as the original does): `$480` bytes from `$7F:6640 + k*$480`, the unpacked `$92:80B2` at offset
  `$3F40 + k*$480` (frame k of 16; the block was already converted at start-up). The port takes
  k from the upload's source (as the planets' shadows from theirs), checks the bytes against the block, and
  draws the frame's tiles from the converted block; a planet tile on screen before any frame was
  streamed stops. Compared: KRAZ (track `$2A`), every port frame 6298..6720 against bench
  N+165, 422 frames (the shutter opening, the camera moving, the planet turning, at rest);
  SARIN, LESATH, VEGA 5 (the three other systems with one), every 15th frame 6290..6560 at lag
  164/165; the other 8 systems every 5th frame of the same window (54 each). No per-line effect
  added.
- **"More planets than measured"** is not reachable: `scenery_build` gives every system at most
  six records (ROM table `$81:C3D0` by `$84:A240`), the animated one not counted, so at most 6
  shadow slots; the guard stays.
- **Shop lists 6-8** (Jump, Attractor, Warp; `$97:8000`, now converted at start-up as
  `SHOP_LIST_SPECIAL`): the bench's upload queue (`notes/shop/scan_ring.sh` on the movies) gives
  each item's picture (`+$1F20`/`$E60` Jump, `+$0E60`/`$10C0` Attractor, `+$0000`/`$E60` Warp,
  `+$2D80`/`$EA0` Infra-Red; first object drawing 276, sent as `$840` bytes and the rest) and,
  once bought, its level picture (`+$4C80`, `+$4A40`, `+$47C0`, `+$4F00`, `$280` bytes, drawing
  256). Lists 6-8's rows added to the measured table (list 9's since decomp `fb43adc`, below);
  the item-picture cap rose to 134
  drawings (Attractor's). Compared: port 9296 = bench `frame_09475.png` for each (bought); Jump
  also at port 8984 (typed) and Warp at 9056. Other frames of the item screens match only in
  part (every 4th port frame 8600..9440 against every bench frame at lags 130..200: 36-46 of 211
  exact per list); the rest differ in small boxes (x 92..98, the caret's place; the turning icon
  at x 25..72, y 58..85; up to ~400 pixels while the text types). Not isolated; the console's
  longer loads put those animations in another phase is the likely cause (the item screens run
  at lag 152 before the text and 178..181 after it).
- **Shop list 9 (Infra-Red)**, since decomp `fb43adc` (request R: `shop_item_view_k`, its view)
  with its two rows (`+$2D80`/`$EA0`, bought `+$4F00`/`$280`) in the measured table. Every 4th
  port frame 8600..9440 against the bench (`shop_buy_infrared.txt`, bench window 8740..9599):
  the item picture's box (x 8..87, y 40..99) is exact in all 156 frames from 8800, at one lag
  (178); the whole frame differs only where lists 6-8's do (the caret's 42 pixels, the typing
  text; Warp's run gives the same kinds). Whole frames: port 8964 = `frame_09142.png` (before
  the purchase) and 9296 = `frame_09475.png` (bought), 0 pixels; after it, port 9448..9560 at
  lag 178 differ only by the caret's box. The race after the purchase (`infra_race.txt`, the
  decomp's check movie: this movie, then the bench's autopilot from step 9600; kept local) now
  runs in the port without a stop (port 9634 on: track `$2A`, the Infra-Red colours, decomp
  request X), once the track's tile set is told by its map slices (below, "The race's sky and
  HUD drawn"). Not compared with the bench yet: KRAZ's race and the Infra-Red colours need the
  firmware bench's hand-over (`--wram-at`), one at a time.
- **The two-player championship's opening, both halves lit** (2 PLAYERS, `two_probe.txt`): port
  frames 3248..3332 match the bench half by half (top at lag 170..177, bottom at 170..180,
  each half exact at every frame), with the bottom half's noise panels and fire band; whole
  frames port 3278 = `frame_03454.png` and 3320 = `frame_03497.png`, 0 pixels. No change was
  needed in `champ_screen.c` (its bottom-half path is the one-player one).

**Tests** (skipped where the movie is absent; a missing `--movie` file now exits 77 when
`--frames` is given): `game_picture_racestart_kraz_moving` (6340 = `frame_06505.png`),
`game_picture_racestart_kraz` (6600 = `frame_06765.png`), `game_picture_racestart_vega5` (6500 =
`frame_06665.png`), `game_picture_shop_jump`, `game_picture_shop_attractor`,
`game_picture_shop_warp` (9296 = `frame_09475.png`), `game_picture_shop_infrared_view` (8964 =
`frame_09142.png`), `game_picture_shop_infrared` (9296 = `frame_09475.png`),
`game_picture_champ_two_players` (3278 =
`frame_03454.png`), `game_picture_shop_two_players` (9040, both halves), `game_picture_ticker_two_players` (19580, both halves). Test option `--shots FIRST LAST EVERY DIR` writes the pictures of a range of
frames (comparisons only).

**Out of reach, and why:**

- **Shop list 9 (Infra-Red):** closed since decomp `fb43adc` (above). List 10 ('P'): its count
  stays 0 in every variant (ROM tally tables `$85:D501`/`D530`/`D55F`), it never opens (its view
  `$B048` is a trap in the C).
- **Back from an item screen to the list (blocks ordinary shop play):** observed: after Down on
  an item (row 0) the bench goes back to the list (`$014A` = `$E800`, the list slides in), the
  port stays on the item with its panel blank, for good. Inferred from the C: `shop_item_screen`
  loops for good and drops `shop_item_leave`'s result (request Q). So each movie sees one item.
- **The two-player championship's menus: compared again after S (decomp `38186d4`).** Port
  3290..4590 against bench 3440..4790 (`two_probe.txt`): the text, sprites and panels of both
  halves match; what differs is only the cursor's colour (its pulse) and the cursor's slide
  between rows. Cause in game memory, not the drawing: the original's menu loop has no wait
  and runs about three passes a frame (the bench: D+`$1E`, `$20` a pass), the C one pass a
  frame (`champ_menu`), so the port's pulse is about three times slower and both halves pulse
  in step. Decomp request Y, done in decomp `20a8d34` (the C now makes a measured fraction of
  passes per frame per task; the decomp says it is not frame-exact, within 2 passes).
- **The two-player shop (2026-11-29, decomp `38186d4`): both halves drawn, the lists verified.** The test
  movies take controller 2 now: a line `<step> 2:<buttons>` (the decomp bench's format since
  `2053ba1`), handed to the second pad's reading. With the decomp's check movie `two_race.txt`
  (offset 150), the port runs from the title through the two-player menus into the two-player
  shop. Measured on the bench, every lit frame: the bottom half's block `$029C..$02C1` is the
  top's but for its object drawings' gap (`$02AD` = `$19`) and its own maps (`$02B4`/`$02B5` =
  `$54`/`$50`), and `irq_menu_frame` sends its vertical scrolls less `$74`; the picture: lines
  108..115 black, the bottom half on lines 116..223. `shop_screen.c` draws each half with its own
  pieces (task 2's maps, colours, sprite table and item pictures, captured by source), its own
  brightness. Compared on decomp `20a8d34` (port 8900..10600 every 10, each half matched on its
  own): the top half exact in 157 of 171 frames, the bottom in 81; the others differ by the
  known 42-pixel caret box, but for three frames before the shop (8950..8970: the track
  description screen's lower part, not the shop; not traced). Only the lists are measured for
  player 2: the movie never opens an item on controller 2, so player 2's item pictures and the
  panel's static stop the port (the two halves share the BG drawings' base, `$02B8` = `$00`). Test `game_picture_shop_two_players` (port 9040: top = bench
  `frame_09209.png`, bottom = `frame_09210.png`, 0 pixels each). The championship menu's pinned
  picture moved with Y: port 4215 = bench `frame_04368.png`, 0 pixels. The two halves' best lags differ by one frame (169 and 170), so the
  selected item's glow is one frame apart between the halves in the original and in step in the
  port: the tasks' phase after a load, the class of request L (not traced further).
- The two-player pre-race and the two-player race: not compared (mode 1 is not drawn).
- **The two-player ticker (2026-11-29, decomp `e597971`): both halves drawn, verified.** With
  request AA done, `two_race.txt` (offset 150) runs through the race to its end and into the
  ticker. Measured on the bench, every ticker frame (bench steps 19564..19865): the bottom
  half's block `$029C..$02C1` is the top's own fixed block (Mode 7, OBJSEL `$02`); the line
  tables `$81:CBF9..` (read from the ROM: `$74` lines from `$0132`/`$0136`/`$013A`/`$012E`, then
  one line from `$0232`/...) hand the picture task 1's view block for lines 0..115 and task 2's
  (`$022E..`) from line 116; both views fixed through the run, the matrix the identity and the
  centre (64, 28), the offsets (`$FF96`, `$FFD2`) and (`$FF96`, `$FF5E`): the bottom's are the
  top's less 116 lines, the same picture. The halves fade together. `ticker_screen.c` draws each
  half with its own view, sprite table (task 2's `$81:1100`/`$1500`) and colours (`$81:0700`), as
  irq_menu_frame sends them, captured by source; lines 108..116 black (measured: line 116 stays
  black on this screen, one line more than the shop's), the bottom half on lines 117..223.
  Compared (port 19400..19720 every 4, each half on its own): all 81 frames exact in both
  halves. Test `game_picture_ticker_two_players`. The bottom's offsets were fixed through the
  run, so when task 2 writes them against the line table's read was never seen: any other pair
  stops. After the ticker the port and the bench diverge (the title menu's cursor on another
  line, then player 2 on the name entry where the bench's is on RACE; the best lags there 194..205
  against about 170 before the race): cause not traced, the input timing suspected. The port
  runs the movie to its end (21000) with no stop, but that is not coverage: the bench reaches
  the next two-player shop (about step 20981) and the port never does, so the shop after the race
  is still not exercised in the port.
- **1 PLAYER SPLIT** ran without a stop up to the shop (bottom half dark); not compared.
- **The ticker's and the championship's lit bottom half after a race, the zoom-in ticker:**
  only after a race, which the port cannot run (DSP-4 sprite commands, request A).
- **Pre-race and shop states after a race** (later tracks of a championship played through):
  reached here by the star names instead; the same screens.

## The race runs (2026-11-28)

Since decomp `e152ffc` (the one-player race's `$09`/`$06` native) and `17dab56` (the power-on
rounding), the whole one-player race runs in the port from `race_wrapper` to its return.
**What this proves:** the race runs to its end in the port. With no pads, the tests pin the
port against itself, not against the original. Nothing of the race was drawn then (since
2026-11-28 its sky and HUD: "The race's sky and HUD drawn", below).

- **Length by pacing** (no pads, the original's memory at `race_wrapper`): 8259 frames with 2
  refreshes a step (the default), 8095 with 3, and 8231 with the original's recorded counts.
  The game's physics take the refreshes a step took (`$00BA`), so the race's real-time length
  stays close at either setting. This is the first evidence that the pacing setting keeps
  real-time speed (tests `game_race_runs*`).
- **The frame counter `$0024` in the race** (checked in the C at `e152ffc`): it is read only by
  the objects' animation rows (`object_sprite_kind0`/`_raised`/`_shadowed`/`_hover`) and
  by `nmi_race_full`'s block cycling every 4 frames (`race_cycle_blocks`, WRAM
  `$2000-$213F`). Both are pictures, not gameplay, so the console's longer load (210
  NMIs against the port's 89) shifts animation phases only.
- **Whole-game movies:** `race1` and `explore_buy` now pass their race and stop at an unknown
  palette block `$8E:8000` (port frames 19137 and 16809, after the race). `autopilot_60k`
  stops at the race wrapper's mode 1 (`$82:89B5`, port frame 20214), which the decomp is porting.
  (Explained 2026-11-28, "After the race: the whole-game movies' next stops", below: all three
  are the title's VS demo race or a mis-aligned input.)
- **References:** until the decomp's chip matches the firmware everywhere, every race reference
  is the bench's stand-in DSP-4, not the console. Each race picture test says which.

## The race's sky and HUD measured (2026-11-27)

**For the owner's veto: the per-line effects the race's first slice will use.** Measured on the
bench at the tape's three anchors (`notes/probe/RACE.md` §12-20, local): a re-drawing from the
measured facts alone (every video word and colour from an upload the port makes, recognised by
its source; the per-line values from the game's WRAM tables) gives 0 of 57,344 pixels
different at all three. Nothing is drawn yet; this fixes what the draw function will rest on.

- **The sky** is colour 0 (`$7E:6A33`, set every NMI); the scroll table aims rows 4-106 at a
  transparent line. **The horizon** (rows 107-170) is BG1 (tiles from `$7F:6860`, map rows from
  `$7F:6460`/`$6660`, cut from the track's tile set); BG2 is a copy behind it that never wins a
  pixel there. **The HUD** is BG3 (map unpacked from `$87:8B3D`, font `$8F:85F5`, minimap tiles
  `$7E:230C`) plus sprites 0-1 (the minimap dots, after request A). No colour maths, no masking
  window at the anchors. **Mode 7: none** in the race (the load writes the identity matrix once).
- **Per-line effects the slice needs (each vetoable):**
  1. BG1's horizontal scroll per line (the game's HDMA 5; its table from the WRAM headers at
     `$06B3`/`$06D1`/`$06EF`, rows from `$83:A500`/`$83:A5DC` and WRAM `$1536`, `$1100-$15FF`);
  2. BG2's, the same (HDMA 6, `$072B`/`$0749`/`$0767`, `$1556`);
  3. the window edges per line (HDMA 4, `$7E:4CCC`, rows at `$7E:8AB7`, `$7E:2E2C`/`$318C`).
  Measured but for later slices: the band colour streams (`$21-$24` from `$7E:(00C8)`,
  `$31-$34` from `$7E:(00CC)`), the band BG mode byte (`$047E`/`$0480`) and the band line
  interrupts (`$0486`, masks `$0596`).
- **Bends still open:** the BG mode (request M), the HUD's words (request T: until named, a
  capture of `race_hud_draw`'s 52-word run by call pattern, like the pre-race meter), the scroll
  table in effect at non-taking refreshes (request U). Since 2026-11-28: U not needed, M guarded,
  T in use (below).

## The race against the bench, step by step (2026-11-28)

Measured (decomp `17dab56`, the bench's default DSP-4; `notes/probe/RACE.md` §21, local): the
port's race (`--screen race` from `race_wrapper`, `autopilot_60k.txt`'s pads, the recorded
refresh counts) against the bench's, WRAM at each loop step's wait entry (`$82:8656`: the port's
`--wram-out` saves before a refresh's NMI, which in the port always falls after the step's
head, so the head itself is not a comparable point). **The first gameplay difference is step 2
(port frames 89-91), from step 1:** step 1 has no race wait in the port and keeps `$1E9E` = 1
where the console counted 3 (the open pacing item), and the per-NMI accumulators lag by the two
NMIs (`$00D4` the horizon's scroll, the fade, `$0024`). From step 3 the speed, the road and the
cars differ and never re-converge. The matched prefix ends in forced blank: **no race picture can
be tested from the movie alone.** With the bench's memory handed over at step 2's wait (and the
pads re-aligned: port frame F = bench step F + 8026), the race is the bench's in gameplay through
step 406 (port frame 1045, about 16 s); only picture-side residue differs (the HUD's digits and
strip one HUD draw behind, objects' animation and the sprite list, the upload queue's split). At
step 407 one NMI the console counts for no step shifts the alignment by a frame (F + 8027 from
then on, the only shift in the whole race). Hence the race's picture tests hand the bench's
memory over at a wait (below).

**To the race's end (decomp `17ee1d6`, `notes/probe/RACE.md` §23, local; 2026-11-28).** One
hand-over at step 2's wait, run to the end: the first lasting difference is step 408 (the NMI
the console counts for no step: `$0024` and the race clock `$005A-$005C` stay 1 NMI behind; the
finishing time 1:55.74 on the bench, 1:55.72 in the port), and the first motion difference is
step 488: on the console the NMI that loads a new pad falls between step 487's rest and head
488, which counts it; the port runs the head before that refresh, so it reads the pad one frame
older (41 heads have this lag; the pad changes on that frame at 3 of them: 488, 2191, 2198).
With those three heads given the console's pad (a re-aligned scratch movie), the race matches
the bench at every wait to step 2848 but for NMI-timed and picture-side bytes. **The step-410
drift guessed earlier as the DSP-4's C state was this same pad lag: withdrawn.**
- **Decided: the three differences are one class and stay.** Step 1's count, the uncounted NMI
  at step 407 and the pad lag at the heads all come from where an NMI falls inside the console's
  CPU time. Placing them in the port would be a CPU-time model; the shipped race runs at 2 (or
  3) refreshes a step by the owner's choice ("Race pacing"). The game logic matches the
  console's to the end once timing comes from recordings; a console-exact race from pads alone
  is not possible under the rule. Tests keep using recordings (refresh counts, hand-over,
  re-aligned pads), listed as test-only.
- Also measured: the bench's stand-in DSP-4 and its firmware differ from step 55 in the sprite
  list only, and where the port's sprite tables differ from the stand-in's (steps 55-405), 4,708
  of 5,236 bytes equal the firmware's: object pictures must be pinned from the firmware run
  (its own refresh counts and hand-over: it splits at step 406).

## The race's sky and HUD drawn (step 4, 2026-11-28)

**Identical to the bench's pictures where drawn (the bench's stand-in DSP-4, not the console):**
the sky, the horizon and the HUD of the one-player race, `port/screens/race_screen.c`, drawn
after the NMI. **The road and the cars are not drawn yet: left black and marked not drawn**
(the screen's mask; a test compares only the drawn pixels and pins their count, so a blank never
passes as exact). Compared with `--compare` (below) at 6 frames, 0 differing pixels each: port
145 (brightness 6) against `frame_08175.png`, 400 / `frame_08430.png`, 800 / `frame_08830.png`
(hand-over at step 2), 1616 / `frame_09647.png` (a 19-row horizon on a hill; hand-over at step
600), 1651 / `frame_09682.png` (a sky past 127 rows, no horizon; step 612), 1885 /
`frame_09916.png` (rows from `$83:A968`; step 700): 35,396 to 44,042 pixels each. Scanned
(pictures 89-1045 after the step-2 hand-over, where the port's picture is not black): 657 equal;
231 differ only in HUD cells (the digits, the bar and the strip one HUD draw behind: the HUD's
NMIs placed at the wait, `$00B8` bit 2, `$4E4E`); 69 also elsewhere, which at frames 207 and 222
are bench object pixels (`render_check.py`'s layer map) of objects the port's sprite table
lacks (residue: `notes/probe/RACE.md` §21). At frame 400 the mask holds only bench backdrop,
BG1 (sky and horizon rows) and BG3 pixels (the layer map at `17dab56`). The pairing (port F = bench `frame_(F + 8030)`, 8031 from step 408) checked on two
fade frames.

- **How, under the rule:**
  - One draw function. Uploads recognised by source, in the load's order (`port/video/assets.c`,
    `race_pieces`): the track's tile set made planar (BG1/BG2 tiles `$2FE` on), its pixels equal
    to one of the **9 track tile sets unpacked at start-up** at the same offset (the game's own
    table, `$83:8585`/`$8597` by `$83:8447`; `$047B` never read); its four map slices (BG1 map rows
    24-31 left and right, then BG2's) checked against the set. More than one set can match the
    planar upload (KRAZ, track `$2A`: one tile at `$420`, the same in sets 0 and 6), so every
    matching set stays a candidate and each map slice keeps only the sets it matches; after the
    fourth, one set must be left (else the port stops); the HUD font `$8F:85F5` (noted);
    the HUD map, the unpacked `$87:8B3D` as sent (all but its 26 patched words checked against the
    block); the markers' 4 words. Each NMI: the minimap's tiles (`$7E:230C`), colours `$71-$EF`
    (`$7E:6A35`), the sprite table (`$81:1576`/`$1796`), the HUD's words and strips.
  - Read from WRAM at draw time (the port's draw point sees the NMI's values): the brightness
    `$014B`, the window and colour-maths bytes `$01B0-$01B2` (checked `C2 B0 A1`), the scroll
    tables at `$83:(1E46)`/`(1E48)`, the windows' table at `$7E:4CCC`, the first band line.
  - Static registers (the load's screen image `$83:96DD`) as measured: mode 1 with BG3 in front.
  - Stops (`port_fatal`) on anything not measured: a lit picture before the first take or after a
    non-`$83CE` NMI, the pause, other window/maths bytes, other table layouts, a horizon line
    outside BG1 rows 24-31, another BG1 palette than 7, BG2 not a copy of BG1, a masking window 1
    on a drawn row, HUD tiles never sent or of priority 0, a first band line outside 109-188.
  - BG3 tile `$157` is never sent in the race (left-over video memory, zero on the bench): its
    cells (the markers, the unlit lights) are not drawn.
- **For the owner's veto, the per-line effects used** (no Mode 7: the race has none):
  1. BG1's scroll per row (HDMA 5's table, read in `scroll_tables_build`'s layout, only the
     entries measured, in their order: 4 rows under the frame; the sky from ROM `$83:A5DC`, past
     127 rows continued at `$83:A7D8`; the horizon, one WRAM entry `$1536`/`$153A`; rows from ROM
     `$83:A968..`; the road; checked to sum to 216 rows). The sky and horizon rows are drawn;
     the rest is the road (not drawn). The first entry's pointer high byte is left over in memory
     (`A5`, `55`, `0A`, `02` seen): not checked, its 4 rows lie under the HUD's opaque frame
     (checked every pixel).
  2. BG2's table (HDMA 6): only checked to give BG1's rows (`$1556`/`$155A`), with BG2's map
     slices equal to BG1's, so BG2 is a hidden copy (it is not drawn).
  3. The windows' table (HDMA 4): read only to check window 1 empty on every drawn row (no
     masking, no colour maths); masking stops.
  4. The first band's line (`$0486` + `$00BE`): BG1 is drawn above it only (from it the band
     interrupt switches BG1 to 16x16 tiles and the road's colours).
- **Request U: not needed by the port.** The port runs no loop body between a step's NMIs, so at
  its draw point WRAM `$1E46`/`$1E48` always name the tables the last `dma_hdma_set_table` calls
  gave: checked with a logging build (`notes/race/sync/make_sync_port.py`, `UCHECK_LOG`) over
  three whole races (`autopilot_60k.txt` with the recorded counts, no pads at 2 and at 3
  refreshes a step; 8,132-8,270 race refreshes each): different only before the first take
  (port frames 1-88, forced blank). The draw reads WRAM; a lit picture before the first take
  stops. No shadow of the call's argument.
- **Request M:** `$09` and `$29` differ only in BG2's tile size (bit 5), so M does not touch BG1,
  BG3 or the backdrop; BG2 is a hidden copy only with 8x8 tiles. Guard (listed for the veto, a
  stop, not a mode choice): the first band line must lie within 109-188, the range lit pictures
  showed over the three races (the register-only `$29` is written for no band or one at line
  220 or lower: never lit). Left for the road slice.
- **Request T, the one real bend:** the HUD's 52 words are taken by call pattern: a run of
  exactly 52 `video_write_vram_word` calls, confirmed by the strip upload that follows it
  (`$7E:4E61` or `$83:A5A4`, `$1A` bytes), placed by `race_hud_draw`'s fixed order (a table of
  52 map cells; 8 words are BG3 tile `$15C`'s pixels); the markers' run of 4 `$0157` words
  likewise. Any other word run in the race stops. The VRAM addresses are ignored at run time.
- **Also for the veto (the shop's two analogues):** (1) constants taken from the game's fixed
  upload destinations, as facts of its routines, not read at run time: the track's tiles at BG
  tile `$2FE` (`tiles_planar_upload_5fe0`), the font at `$158` and the minimap at `$0F4`, the 52
  HUD cells, the strips' and the markers' cells; (2) the HUD's 32x28 word array built at each
  draw (the load's map, then the markers', the last HUD draw's words and strips): the closest
  this screen comes to a video-memory-shaped structure (it holds only that map's named words).
- **Also for the veto, a bend in the shipped path until the cars slice:** `race_screen_draw` reads
  the sprite table the NMI sent (`$81:1576`/`$1796`, in its 544-byte layout: 9-bit x, the size
  bit) only to mark where objects cover the picture as not drawn (the tests' mask). It draws
  nothing from it; it goes when the cars and scenery are drawn by name.
- **Test only, listed for the veto: `--wram-at F FILE`** hands the bench's memory to the port at
  refresh F (before its NMI; a recording, like `--wram`), and **`--compare F PNG`** counts the
  differing pixels against a bench picture where the screen drew (the whole picture for other
  screens). The hand-over memories and the six pictures are local files under
  `notes/race/handover/`: the bench's WRAM (decomp `17dab56`, default DSP-4,
  `autopilot_60k.txt`) at the first instruction of `$82:8656` in bench steps 8115, 9631, 9668 and
  9907 (loop steps 2, 600, 612, 700; port frames 89, 1604, 1641, 1880), and the bench's
  `frame_N.png` pictures of the same run (`notes/race/sync/bench_dumps.sh` and `bench_pics.sh`
  make them).
- **Tests:** `game_picture_race_{fade,lit,lit_later,hill,sky_long,crest}` (skipped where the
  local files are absent; re-pinned with the road and two of them moved to other frames on
  2026-11-28, "The race's road drawn"); `game_race_runs*` run the whole race with the draw (no stop). The
  whole-game movies draw their first race and stop where they did before (`race1` 19137,
  `explore_buy` 16809, `autopilot_60k` 20214); `autopilot_60k`'s first race from its wrapper runs
  to its end at 2 and 3 refreshes a step and with the recorded counts.
- **Open:** the road (slice 2; drawn since 2026-11-28, below) and the cars and objects (slice 3); M for the road; T until the
  decomp names the words; the pause and a lit `$29` never measured (they stop); a sky of exactly
  127 rows (no continuation entry) is drawn but was not met at a compared frame; measured on
  track `$00` only.

## After the race: the whole-game movies' next stops (2026-11-28)

What follows the one-player race in `race1`, `explore_buy` and `autopilot_60k`, measured on the
decomp's bench at `17dab56` **with the DSP-4 firmware** (`--dsp4-firmware input/dsp4.rom`):
the race's length, and so every later step, depends on the chip. With the bench's stand-in
chip the original's VS demo race below goes wrong (black from step 19451 of `race1`, the NMI
target 0 at 19547, `$03DC` and `$0446` overwritten at 19594), so no after-race reference uses
it. The scripts (`notes/movies/tools/`: `bench_trace.sh` runs a Python line on the bench's
memory at every step, `bench_window_any.sh` dumps a window of any movie, both taking
`BENCH_EXTRA` for the firmware) and pictures stay under `notes/movies/` (local).

- **The screens after a failed race** (all three movies fail to qualify): the ticker (two tasks,
  `$B97B`), then the championship is over (`top_after_ticker`), so the top loop's title
  (`options_entry(0)`, NMI `$FC5F`). Both are screens the port already draws:
  - **The ticker after the port's own race:** `race1`, port frames 16060..16370 (every 10th)
    against the bench at lag 329: 0 of 57,344 pixels each; 16060 (brightness 1) and 16080
    (brightness 11) each match one bench picture only (`frame_16389.png`, `frame_16409.png`).
  - **The title after the race:** 0 pixels from its settled phase on (port 16400..16690, every 10th). Its
    opening's odd frames differ by about 1,100 pixels in the highlighted entry (its colour one
    step off; port 16377..16398 against bench 16717..16737), **exactly as before the race**
    (port 2839..2851 against 3004..3013, `race1`): a difference of the menu screen's opening,
    not of the state after a race; not analysed here.
- **`race1`'s stop is the title's demo race, a VS race.** Left alone, the title picks a demo
  (`timer_0d7e_tick`, `$8A:9F76`: `$03DC` = `$2000` | a random draw & 3, 3 read as 2): bench
  `$03DC` = `$2002` at step 19412, `race_wrapper` at 19472 with `$03DC & 3` = 2, so
  `race_mode_vs`; port 19137, same `$03DC` (`$2002`) and track (`$047B` = 6). `vs_race_load`
  sends 32 colours from `$8E:8000`, now named in the palette catalogue
  (`PAL_SRC_VS_RACE_COLOURS_0_31`, nothing drawn). The next wait runs under the race wrapper's
  own NMI, `$83:8623` (`race_wrapper_head` sets it; `race_load` replaces it before any wait, so
  the one-player race never runs it; on the bench the VS load waits 97 frames under it, 19472 to
  19569). It exists only in `asm/bank_03.asm` (sound, pads, `$0024`++, `$00BA`++): the port
  stopped there by name (decomp request V). **Update (decomp `8d66b47`):** V is `nmi_race_wrapper`
  (`1ad12bb`), W the loop's way out (`156c0e0`: the idle demo's race runs out, `vs_race_end`),
  and the VS road's `$0D` is native; the port dispatches `$83:8623` and the VS NMI `$83:9721`
  (`$0008` = `$9777`, `nmi_vs_full`; nothing drawn) and now stops at the VS sprite lists' DSP-4
  commands (request A's rest), port 19142 of `race1` and 20098 of `autopilot_60k` replayed.
  **Update (decomp `9b02d0e`, request A done):** the game's C no longer calls the DSP-4 byte
  port, so the port no longer defines `dsp4_port_write16`/`dsp4_port_read16`. The VS demo runs
  whole (nothing drawn) and is left; `race1` then reaches the title's next demo, mode 1
  (`$82:89B5`, not C yet), at port 30046; `autopilot_60k` replayed runs to frame 62000 with no
  stop (checked once).
  Before V/W `race_mode_vs` looped for good in the C. On the bench the demo runs past step 26000 with no
  input; in `autopilot_60k`, which holds buttons, it is left after 11 frames (20454 to 20465;
  inferred, not hooked: the demo's end on a button and that way out). **Blocked by the decomp (VS).**
- **`autopilot_60k`'s stop (mode 1) is the same demo, picked differently.** The demo pick is a
  random draw (`$0110`/`$0112`), and the port's race is not the console's: other pacing (2
  refreshes a step) and the autopilot's driving inputs on other race steps (the console's load
  is longer: the race loop starts at bench 8111, port 7841 under offset 150). Run as the
  console ran it, with the original's refresh counts for that very race (`--race-refresh-replay
  notes/race/race_refreshes.txt`, test only) and the inputs re-aligned to the loop
  (`--movie-offset-from 7800 271`), the random state before the pick equals the bench's
  (`$0110` = `$2965`, `$0112` = `$EF30` at port 20031 and bench step 20301; `$52CA`/`$DE60`
  after it, port 20032 and bench 20302), the pick is the bench's VS race (`$03DC` = `$2002`),
  and the port stops at its load, port 20093 (bench 20362), as `race1` does. With the
  recorded counts alone the random state differs (`$9953`/`$48E6`) and the pick happens to be
  VS too; with neither, it is mode 1 (port 20214). Not the same race even so: the finishing
  order differs (`$0446..$0457`; port `$0308...`, bench `$0803...`), which this section does
  not follow (the race is not drawn). **Blocked by the decomp (VS);** mode 1 (`$82:89B5`) comes
  later on the bench's path (step 44736).
- **`explore_buy`'s stop was an input mis-alignment.** Its taps after the race (written for the
  console's longer race and loads) reached the port's title about 160 frames early and chose VS
  MODE (`$03DC` = `$0012`, port 16808). Re-aligned (`--movie-offset-from 16000 309`; the title
  starts at port 16385, bench 16694), the port follows the bench: difficulty 2 (`$03DC` =
  `$0210`, port 16732 = bench 17041), a new championship (port 17146 = bench 17454), its
  opening drawn as the bench's (port 17179..17215 every third frame, 0 pixels; 17179..17188
  each match one bench picture only). Then the movie's random taps diverge in the
  championship's menu (the port opens NAME, the bench CONTROL; from port 17218 / bench 17556);
  no second offset (306..327 from port 17100 or 17150) reaches the
  bench's track description (18652). The game state after the race also differs from the
  bench's (`$03AB`, `$03D7`, `$0366`, the race's own leftovers: the port's race is not the
  console's, with other pacing and the in-race inputs on other steps). **Out of reach for this
  movie;** the screens it would reach are covered by `race1_again` below.
- **A new port movie, `race1_again.txt`** (`notes/movies/`, local; the bench's text format):
  `race1.txt`, then its menu path once more after the race (its steps 3150..7876 shifted by
  +13730, the title's start after the race minus before it). Port: `--movie-offset 150
  --movie-offset-from 16000 325`. Bench and port go the same way, milestone for milestone
  (`$0008` changes): championship 17042 / port 16718, track description 18202 / 17877, shop
  19637 / 19297, race 2 21633 / 21309, race 2's end 29684 / 29321, its ticker 29788 / 29366,
  the title 30117 / 29685. Compared (bench windows from save states, every second port frame):
  - **The ticker after race 2:** all 161 frames of port 29360..29680, 0 pixels, lag 426 (the
    fade-in's frames each match one bench picture only).
  - **The second championship, track description and shop** (list and the way out), each
    frame against the same frame of the first visit (`race1_again`'s first half, bench windows
    3300.., 4310.., 5830.., 7640..; 650 frame pairs): the championship and the track
    description show no difference the first visit does not show too (the championship's
    first lit frames, 25,546 pixels in the top half, and the bar's first lines, 248..388, in
    both; 4 track-description frames differ by fewer pixels the second time, 72 frames differ
    only the first time). The shop shows one difference only after the race: its first lit
    frame (brightness 1, port 19301) is drawn and differs by 1,678 pixels in the panel
    (x 16..239, y 24..87), where the first visit's is black on both sides (the known
    first-lit-frame case, "The shop drawn natively"). The caret's box (42 pixels, x 92..98,
    y 27..32) differs in both visits, before the race already (from port 7498 on), at more
    frames the second time (169 against 107 of 307 compared frames: the second visit's list
    shows it from its opening on, the first's only near the way out); its cause is not traced.
    The shop's other differences (150..486 pixels in its lower rows while it opens) are the
    same in both visits. None of these is analysed further here.
  - **Race 2** runs to its end in the port (not drawn), as race 1 does.
- **Test option:** `--movie-offset-from FRAME N` may now be given up to 16 times; from each
  FRAME on its N applies (the latest FRAME not after the frame wins).
- **Per-line effects and Mode 7 uses added:** none.
- **Tests:** `game_picture_ticker_after_race` (`race1`, port 16080 = `frame_16409.png`),
  `game_picture_champ_after_race` (`explore_buy` re-aligned, port 17185 = `frame_17521.png`),
  `game_picture_ticker_after_race2` (`race1_again`, port 29390 = `frame_29816.png`), and the two
  stops pinned by name: `game_race1_stops_at_vs_demo` (port 19137) and
  `game_autopilot_stops_at_vs_demo` (port 20093; since decomp `9b02d0e` replaced by
  `game_race1_runs_title_demos`, no stop to 60000 (since decomp `27aa5bd`, requests AB..AE; the movie runs to 100000 with no stop; earlier `game_race1_stops_at_mode1_settle2`, port 38921 at `$82:F7A8`, since `172b5a2`; earlier `game_race1_stops_at_mode1_handler`, port 33380 at `$82:F42F`, since `83bd0bb`; earlier `game_race1_stops_at_mode1_shift2`, port 31786 at `$82:F65D`, since `d6beefc`; earlier `game_race1_stops_at_mode1_curve`, port 31722, since `5a81f9b`; earlier `game_race1_stops_at_mode1`, port 30046), and `game_autopilot_runs_vs_demo`, no stop; the recorded refresh counts and the race's
  inputs re-aligned). Skipped where a local file is absent. The pinned bench pictures are kept
  in `notes/movies/ref/` (renamed by test).
- **The bench** was only run here (`~/tg3000-decomp-bench`, HEAD `17dab56`, its binary built
  after its sources), not rebuilt; its working tree was not checked with git from this session.

## The race's road drawn (step 4, 2026-11-28)

**Identical to the bench's pictures where drawn (the bench's stand-in DSP-4, not the console):**
the road of the one-player race on track `$00`, `port/screens/race_screen.c`, drawn after the NMI
with the first slice: BG1's road rows with the band colours and the band's tile size, and the
second road (BG2) where the windows show it. **The cars and the objects are still not drawn**
(left black, marked not drawn, as before). Measured on the bench at the pin, `notes/probe/RACE.md`
§24 (local).

- **References re-made at the pin.** The bench (`~/tg3000-decomp-bench`) checked out at
  `8d66b47`, rebuilt, left clean there. Its pictures of bench steps 8100-15770 (default DSP-4,
  `autopilot_60k.txt`) and its memory at every loop wait of the race: pictures 8100-10400 are
  byte-equal to the `17dab56` ones; the refresh counts, the waits' bench steps and the hand-over
  memories of steps 2, 600, 612 and 700 are byte-equal; of the 106 older wait dumps 102 are
  equal and steps 5-8 differ in `$0E3E` only (as at `17ee1d6`).
- **Checked over the whole race** (one hand-over at step 2, the race run as the console ran it:
  RACE.md §23's run d, the bench's refresh counts, every picture from port frame 89 to 7734
  against the bench's, the port's layer per pixel from a scratch relink): frames 89-1200, 1,110
  pictures: 630 equal where drawn, 480 differ only in the HUD's cells (one HUD draw behind) or
  under objects of the bench's sprite table (the port's sprite list is its own), **0 in the
  road**. Frames 1200-7734: 274 pictures (from step 589 on) also differ, every one only in BG2
  pixels, the second road's colours (below). With the bench's memory handed over again at every
  wait whose first refresh takes the frame (scratch): 7,644 pictures, 1,947 equal where drawn,
  5,528 with HUD or object residue only, 169 with BG2 pixels different (tallied over all of
  them: only BG2, and every one at a step the console took in its head, not handed over again); hand-overs at steps 601, 663, 666 and 1171 give 0 road
  differences in the next 3 pictures. No stop in the whole race at 2 and 3 refreshes a step, with
  the recorded counts, in run d, and in every whole-game movie's race (`race1_again`'s race 2
  included).
- **New, for the owner: the second road's colours can be one step of their cycle off, in the
  shipped game too.** `road_rows_project2` copies each BG2 band's 8 colour bytes into
  `$284C-$2924` / `$294C-$2A24` (the stream-3 sets, `$7E:(00CC)`) from sources named at `$3FEC..`;
  on this track those point into the blocks `race_cycle_blocks` rotates every fourth NMI
  (`$2000-$213F`, by `$0024`: sources `$2007`, `$200F`, `$2014`.. seen). Inferred, not traced: on
  the console an NMI can rotate the blocks inside the body before the copy; in the port every NMI
  comes at the wait, so at some steps the port copies another phase of the same cycle (checked at
  port frame 1607: BG1's sets equal the bench's, BG2's shifted by one 4-colour group). It is the
  same cause as the three decided differences ("To the race's end": where an NMI falls in the
  console's CPU time) but a new, visible one: the second road's stripes, not a counter. Not
  placed in the port (that would be a CPU-time model); the draw reads WRAM, and with the bench's
  memory the pixels are equal. (RACE.md §23 called `$2840-$2A2B` "the road-object list": its
  `$284C-$2A24` part is these colour sets.)
- **How, under the rule:**
  - The road's block, unpacked at start-up: `$98:9FEB` whole (52,672 bytes: every track's road
    tiles and map rows, sliced by track through `$84:A66C`/`$85:A346..`, never read by the port).
    `track_backdrop_load`'s five uploads, the next after the HUD map, recognised by source and
    content in its order: the road's tiles (an upload from `$7F` equal to the block at that
    offset), BG1's map rows 0-23 left and right (equal to the block), BG2's two (the same words
    with priority cleared and palette + 1, the routine's own rewrite: checked word for word),
    kept as sent. On track `$00`: tiles `$9F00` (`$2EC0` bytes, BG tiles `$080-$1F5`), maps
    `$1800`/`$1E00`; every map word palette 2, priority 1; every road pixel colour 1-4.
  - Read from WRAM at draw time: the band list from `$00BE` (`$0486` lines, `$0596` masks), each
    band's 8 bytes of `$7E:(00C8)` (colours `$21-$24`) and of `$7E:(00CC)` (`$31-$34`), the mode
    byte (`$047E` or `$0480` by `$00B4`), the windows' rows (`$7E:4CCC`'s two pointers), both
    scroll tables, `$003A` (colour `$21` above the first band).
  - Per row: the table entry's H and V; above the first band 8x8 tiles (map rows 24-31 on the sky
    and horizon rows, map rows 0-23 on the `$A968` rows), from the first band the mode byte's
    16x16 tiles on the road entry's rows (map rows 0-23). Inside a road row's window span BG2
    from its own table row and maps, BG1 elsewhere. The band a row lies in gives its colours.
  - **Stops** (`port_fatal`) on anything not seen: a band mask other than `$8E` (first) / `$0E`
    (the rest; the two roads' line lists were equal at every wait of the race), a mode byte other
    than `$39`, bands out of line order; a horizon or sky row from the first band on (RACE.md
    §22 reported one at bench step 9652, from the bench's memory after the step, likely already
    the next picture's table; the port never met one at its draw point in four whole races); a
    16x16 row on map rows 24-31; window 1 above the first band or not equal to window 2; a road
    colour `$22-$24` above the first band (the last picture's); a road tile colour outside 1-4 or
    a palette other than 2 (BG1) / 3 (BG2); a see-through road pixel; rows 220-223 not covered by
    the HUD's frame; road tiles beyond the block or reaching the track's (`$2FE`).
- **For the owner's veto, the per-line effects the road adds** (no Mode 7: the race has none):
  1. BG1's scroll per row on the road rows: HDMA 5's road entry (WRAM rows the body writes) and
     its `$A968` rows (ROM `$83:A968..`, the road's map rows drawn with 8x8 tiles above the first
     band), in `scroll_tables_build`'s layout.
  2. BG2's scroll per row (HDMA 6's table, the same layout), used inside the windows.
  3. The windows per row on the road rows (HDMA 4's 216 rows from `$7E:(1E4E)`): a span where
     window 1 = window 2 masks BG1 and shows BG2. Colour maths: never (the colour window is the
     whole line with these windows); `$01B3-$01B5` not read.
  4. **Band (line-interrupt) effects:** the band lines (`$0486`); stream 1: 4 colours to
     `$21-$24` per band; stream 2: the fixed address `$31` (ROM `$83:8D35`), so stream 3: 4
     colours to `$31-$34` per band; stream 7: the BG mode byte at the first band (`$39`: BG1 and
     BG2 16x16 from the first band down). Each read in `bands_merge`'s layout, only the masks
     seen.
- **Also for the veto (bends and constants):** one pixel routine for both roads
  (`race_road_layer_pixel`, with `race_bg_word` and `race_bg_colour`) takes which road (BG1, the
  first; BG2, the second, inside the windows) and the row's tile size (8x8 above the first band,
  16x16 from it) as arguments: internal to this one screen and only over its named pieces (the
  road block's slices, the track's slices, the band sets), but a layer parameter all the same,
  against answer 2's "no mode or layer parameters" if read strictly (the alternative is two
  copies of the same routine); the 16x16 tiles drawn as the block's tiles `t`,
  `t+1`, `t+16`, `t+17` (how the road's map words name 16x16 tiles; checked by the pictures); the
  road's tiles placed at BG tile `$080` (VRAM `$3800`, `track_backdrop_load`'s fixed destination:
  a fact of its routine, not read at run time); the 8x8 reading of the road's map rows on the
  `$A968` rows. No new register-shaped call is read; no new request (the road's state all has
  WRAM homes; M stays a guard above the first band only). Request T and the objects' mask bend
  are unchanged.
- **Test only (unchanged flags):** `--wram-at` and `--compare`; new local hand-over memories
  (`notes/race/handover/wram_step{621,640,744,847,1644,2738}_wait.bin`, the bench's at the pin)
  and pictures. The scratch relinks and scans are in `notes/race/road/` (never shipped).
- **Tests:** `game_picture_race_*`, 0 differing pixels each, the drawn count pinned: `fade` 145
  (52,947 pixels, brightness 6), `lit` 400 (50,082), `lit_later` 800 (51,627: the second road's
  first row), `hill` 2009 (50,407: first band at 110, 28 bands, `$A968` rows; hand-over step
  744), `sky_long` 1677 (50,979: sky past 127 rows, no horizon, the second road; step 621),
  `crest` 1885 (52,468: `$A968` rows), and new `straight` 4506 (51,093: H 384 on every road row;
  step 1644), `curve` 2291 (52,135: road rows' H 144-369; step 847), `second_road` 7515
  (55,190: 23 whole rows of BG2; step 2738), `few_bands` 1722 (51,819: 4 bands from 186, a 19-row
  horizon under a long sky; step 640). The first slice's `hill` (1616) and `sky_long` (1651)
  frames now show residue on the road rows (16 pixels of a bench object; BG2 colours of another
  phase) and were moved to the frames above.
- **A second track: not reached cheaply.** `race1_again`'s race 2 is track `$00` again (drawn to
  its end, no stop); the title's demo race (track 6) is a VS race, not drawn. The road block's
  other slices (`$84:A66C` variants 0 and 1) and other track sets are not measured.
- **Open:** the cars and objects (slice 3); the pause and a lit `$29` (stop); M and T as before;
  tracks other than `$00`.

## The race's objects drawn (step 4, 2026-11-30)

The cars, the roadside objects and the minimap dots of the one-player race, `race_screen.c`
(third slice), on top of the sky, the HUD and the road. Measured first (notes/race/OBJECTS.md,
local): on the bench at decomp `27aa5bd`, `render_check.py` redrew busy race pictures (124 of
126 sprites on screen, bench steps 11249-11251 and 14799-14801) and pictures with more than 32
sprites on a line (8157, 8179, 9000) from the bench's own video state: 0 of 57,344 pixels off
each. (The dump tool's state after step S makes `frame_(S+4).png`; read as S+3 the busy frames
looked 186-1,329 pixels off: that was the pairing.)

- **The one thing kept by video address (veto list, first).** The sprite table names its
  drawings by their place in video memory, and the game moves the cars' and objects' drawings
  through slots it allocates (words `$1400-$1FFF`, 24 places over three races, 81 source/size
  pairs at `$1400` alone). So `assets.c` keeps, for the race only, the objects' region (words
  `$0000-$1FFF`, the two object tables of OBSEL `$00`) as recognised uploads fill it, and
  nothing else: the load's `$9D:9F2A` unpacked to `$0000` and `$99:B3D5` to `$0EE0` (both named
  by `video_note_source` first, bytes checked against the port's own unpack); words
  `$1000-$13FF` straight from the cartridge (the player's car's drawings from `$87`, `$88`,
  `$89`, `$8F`; `$9E`'s at `$1380`); words `$1400-$1FFF` from `$7F`, inside one of the object
  blocks the load unpacked (track_setup_load, `$82:A7F9`: the 77 entries of the `$86:AE36`
  table that name a ROM block are unpacked at start-up; the game's own `$7E:6591` table says
  where each went), bytes equal to that block's. Any other upload there stops, and a sprite
  whose drawing was never sent stops. `video_events.c`'s comment says the same. Keyed on the
  upload itself (the game's queue drains at later NMIs).
- **The rules, all measured (veto list):** 8x8 and 16x16; per line the first 32 sprites in
  table order show and the rest do not (common in the race: about 2,400 of 8,100 bench steps
  have a line with 33 or more; at step 8179 keeping all gives 6 pixels off, keeping the last 32
  gives 60, the first 32 gives 0); the lowest-numbered sprite's opaque pixel wins; more than 34
  eight-pixel slivers among the 32 was never seen and stops. Front to back: BG3 (priority 1),
  objects 3, BG1/BG2 priority 1, objects 2, BG1/BG2 priority 0, objects 1 and 0, the backdrop.
  No window masks objects (`$01B1` = `$B0`, checked) and no colour maths touches them (`$01B2`
  = `$A1`, checked); OBSEL `$00` is a constant in the race NMIs. Colours `$80-$EF` from
  `$7E:6A35` as sent; `$F1-$FF`, the player's car's, from `$7E:($024A)` as sent (now captured), or from
  `$93:801E` when a car takes a track object (request AF; the one ROM source the game writes there).
- **Against the bench's pictures (the ten hand-over tests):** the drawn pixels went from
  50,082-55,190 to 56,448-56,704 of 57,344 (only the BG3 cells never sent stay out). 8 of 10
  equal the bench to the pixel. At `curve` (36 pixels) and `hill` (22) the objects' drawings
  and colours equal the bench's video memory word for word, and the sprite table the game built
  does not: at curve a rival car one line lower and a shadow sprite more (from the first table
  the port builds after the hand-over, port 2288, with the player's place `$0204` and the cars'
  table `$FAxx` already different), at hill a shadow less. RACE.md section 21 found the same over
  the whole race: the sprite tables are mostly the bench's stand-in DSP-4's own (where the port
  differs from it, it mostly equals the firmware run), and the heads read some pads a frame
  apart. Pinned at their counts; not traced further here.
- **Through the port since (three more hand-over tests):** `many_sprites` (port frame 153,
  lines with 33 or more sprites) equals the bench to the pixel, and is 6 pixels off with the
  first-32 rule taken out. `busy` and `busy_later` (bench pictures 11254 and 14804, 124 of 126
  sprites on screen): the port's objects' drawings and colours equal the bench's video memory
  word for word (4,976 and 4,224 words checked with a temporary dump, removed) and its sprite
  table differs in 11 and 26 entries (rival cars and shadows elsewhere), the curve/hill cause;
  pinned at 177 and 41 pixels.
- **The other tracks, checked on the bench only:** `render_check.py` redrew six pictures of
  autopilot_60k.txt's races 2 and 3 (bench on the firmware, steps 24000, 25000, 26000, 34000,
  35500, 36500) from the bench's own video state with these rules: 0 of 57,344 pixels off each.
  Nothing there that race 1 lacks in the rules: every sprite priority 3, `$01B1` = `$B0`,
  `$01B2` = `$A1`; palettes 0-3 and flips appear and are drawn right.
- **A firmware reference does not make the tests exact either:** handing over the bench's
  firmware-run memory instead (same movie, its own refresh counts) gives 0 at step 2/frame 153
  and for two frames after step 847, then 137-314 pixels; at step 2453 thousands (not explained: the pairing there,
  offset 8031, was not checked). So "the stand-in's own tables" does not explain curve, hill and
  busy either: the cause is open (the hand-over carries game memory only, not the DSP-4 C
  state). The stand-in references stay.
- **Not covered yet:** other
  tracks' objects through the port: they run in `race1.txt` (no stop) and in `autopilot_60k.txt` (to 60000 since request AF; with the default pacing
  the title's demo after race 1 is mode 1, with the console's pacing the bench's VS race) but are not
  compared; the two-player race (mode 1) is not drawn.

## The race's pause drawn (2026-11-30)

race_quit.txt (decomp `5d5c653`) is the first movie to pause a one-player race. The pause
(`$0026` bit 4, race_pause) keeps the race NMI and shows "PAUSE" blinking on the HUD's text
line; L and R held fade the picture (`$0146` = `$FF00`, `$014B` stepping down) and leave the
race. Measured on the bench (notes/race/probe/ppu_pause, local): `render_check.py` redrew 3
paused states (steps 8310, 8340, 8370) and 2 fading ones (8402, 8410) with the race's rules, 0
of 57,344 pixels off each (against `frame_(S+4).png`). So `race_screen.c` drops its pause stop;
nothing new is drawn. Test `game_race_pause_quit` runs the movie past the quit with no stop.

## Mode 1's raster IRQs run (2026-12-01)

The port ran no raster IRQ in the races. Mode 1 needs its split (irq_mode1_split, `$85:9405`):
it sends the bottom view's sprite table and colours and puts `$02FD` back to `$215E` every frame
(notes/race/MODE1.md). frame.c now runs, after each full mode-1 NMI (`$8B49`), the chain the game
sets in its trampoline `$0005`: the top view's band IRQs (`$93A7`), the split once (on the load's
first frames its `$0036` names the split again: the next one belongs to the next frame), then
the bottom view's band IRQs (`$956B`) while the game leaves a line set (`platform_set_irq_v` now
kept). At no raster line: nothing of mode 1 is drawn yet. All 158 tests unchanged; two_race,
two_quit, split_infra, demo_mode1 and race1 run with no stop.

## Mode 1's pieces recognised; the race pacing in mode 1 (2026-12-01)

Mode 1 (1 PLAYER SPLIT and the two-player race, vector `$85:8AF2`) is still not drawn. Its
pieces are now recognised and checked the way the one-player race's are, so the drawing step can
read them (`assets.c`, `race2_note_upload`; `assets_race()` with `mode` 2). Upload log of
two_race.txt and race_debug_m1.txt (a logging build, not kept) confirmed the decomp's
mode1_load order before any code.

- **The load, in mode1_load's order** (not race_load's: the track's tiles come last): the font
  (its note starts the load), the objects' tiles, the HUD map, track_backdrop_load's five
  uploads, the two minimap copies from `$7E:217C` (not kept), the dots, then the track's tile set
  and its four map slices.
  - The HUD map is the unpacked `$8F:852E` (a new asset), 14 rows sent twice (`$7C00`, then
    `$7DC0`: one per view).
  - Each half is checked like the race's `$87:8B3D`, with the same two patches (the laps digit and
    the minimap block).
  - It is kept as the HUD map's rows 0-13 and 14-27.
- **The markers: one run with no note.** mode1_hud_markers writes both players' markers: player
  1's from `$0398`, then player 2's from `$03C7`, each with its badge when `$03A7`/`$03D6` is set.
  - The run is the first after the load, and it is checked against game memory at its end (8 words
    at a race's start).
  - The decomp's note would let the port read them at the run's start, as for one player:
    request AJ.
  - "race: mode 1's pieces loaded (load N)" is printed at that point.
- **The HUD: mode1_hud_draw.** Player 1's 52 words come first (the word at `$1E94`, then its
  own), with its strips (`$7E:4E61`/`$4E7B`). Then come player 2's 49 words and its strips
  (`$7E:4E95`/`$4EAF`); either pair is `$83:A5A4`/`$A5BE` while that player's message flashes.
  They are taken in that order; anything else stops.
- **The two views told apart.** frame.c tells assets.c when irq_mode1_split runs
  (`assets_race_set_view`), and goes back to the top view at each NMI.
  - The top view's sends: sprite table `$1576`/`$1796`; colours `$81` from `$6A55` plus `$71` from
    `$6A35` (together the race's `$71-$EF` but colour `$80`, an object row's
    transparent entry, which mode 1's NMI never sends: its two bytes stay 0); car colours `$F1` from `$7E:($024A)`.
  - The bottom view's (the split's): `$19B6`/`$1BD6`; `$71-$EF` from `$6B35`; `$F1` from
    `$7E:($02FD)` (or `$93:801E`).
  - The minimap is sent twice from `$7E:230C`: kept by its destination, `$57A0` for the top view
    and `$5930` for the bottom.
- **The objects' region grows to words `$0000-$2FFF` in mode 1** (the exception to "nothing kept
  by video address", line 177). The bottom view's second table (OBSEL `$08`) uses the same
  rules shifted by `$1000`:
  - `$2000-$23FF` from the cartridge (player 2's car; its item at `$2380`);
  - `$2400-$2FFF` from the unpacked objects (mode1_track_objects_stream2).
  - In the one-player race the region stays `$0000-$1FFF`.
- **The race pacing applies to mode 1** ("Race pacing" below; frame.c, `race_wait_refreshes`).
  - Without it, mode 1 ran 1 refresh a step. nmi_mode1_full draws the HUD only when no view took
    a transfer that frame, so the HUD never came.
  - Now the loop's first wait (mode1_frame_wait, top view requested) takes N refreshes. The first
    NMI takes both views; the others draw the HUD. The second wait finds the bottom view already
    taken.
  - Checked: `$1E9E` = 2 throughout two_race's race in the port.
  - The one-player replay file is not used in mode 1.
  - **Measured on the bench** (two_race.txt with the DSP-4 firmware,
    notes/movies/tools/m1_refresh.py): the console takes 4 to 7 refreshes a step in mode 1, mean
    4.86 (steps of 4: 465, of 5: 975, of 6: 230, of 7: 22; about 1706 steps over 8294 frames).
    Neither 2 nor 3 is close to that in mode 1. An "original-like" value for mode 1 is left to
    the owner.
  - The race's length in frames hardly depends on N, because the motion scales by `$1E9E`.
    two_race's race now ends 250 port frames earlier. The two-player ticker's picture is unchanged
    (port 19330 = bench frame_19773, 0 pixels; test re-pinned from 19580).
- **Tests.**
  - `game_race_two_view_loads`: two_race to 20000, load 1, no stop.
  - `game_race_debug_m1_reloads`: race_debug_m1.txt, decomp `14af9dd`. Its track select, then the
    second load is recognised (load 2).
  - `game_autopilot_runs_mode1_demo` now also requires mode 1's load (it runs 4).
  - 160/160 on Windows and Linux.

## Open: the last track's race ends differently from the bench (ending.txt, 2026-12-01)

Decomp `cbf3fc9` (not pinned yet) adds `ending.txt`, which reaches the game's ending on the bench
(`$8A:D017` at step 31632). It runs on the DSP-4 firmware and uses a password for the last track
`$2E`.

**In the port** (movie file taken from that commit, local tools in notes/movies/tools):
- The port reaches that race.
- Its race starts at port 6945, against bench 7227: the console's load is longer.
- With `--movie-offset-from 6930 282` and the bench's own refreshes per step replayed (10002
  steps, `race_pacing_any.sh`), the race still diverges: the player ends 5th in the port and
  3rd on the bench (`$03A8` `$FFFF` against 3), so the port takes "championship over".
- With the bench's memory handed over on the screen after the race (`--wram-at 31000`), the
  port reaches the ending's stop at port 31351 (= bench 31632).

**Cause not found.** A lead: the bench's native DSP-4 fails on this track's road (the decomp
says so), and the port runs that native C. Told to the decomp session.

**Decomp `b0c341a` (pinned, 2026-12-01)** replaces `ending.txt` with a medium-level run (no change
to the decomp's C since `14af9dd`). Through the port, with no offset:
- The race stopped at frame 26187 on an objects' upload not measured: the item's picture
  (`nmi_race_full`: the entry of the item table `$86:C8AC` that `$1F24` picks, sent to `$1380`).
  Of the table's 25 entries, item `$80` alone is `$120` bytes and runs 16 words past `$1400`.
  The port now takes the table's own entries at `$1380` (mode 1's bottom view: `$2380`) and
  nothing else (`race_item_upload`); test `game_race_item_80_picture`.
- Without the console's pacing the port's player loses that race (`$03A8` `$FFFF`): no ending
  in 34000 frames. The console's refreshes per step for it are recorded
  (`race_pacing_any.sh`, 7986 steps); the run with them is still to be done.
- `--race-refresh-replay` now feeds the first race either kind reaches (mode 1 too), and prints
  the frame where its step 2 starts, to line the port up with the bench.

## Open: the INFODATA debug track select (2026-12-01)

Decomp `bdd54f6` ports race_debug_select (`$82:878A`): with the INFODATA code on, Select in a
one-player race opens a track select (R/L step the track, X shows the number, Select restarts the
race there). It calls race_hud_digits once a frame outside the NMI's HUD draw, a run of 4 words
the port does not recognise: race_debug.txt stops the port at frame 11040 ("a run of video words
not measured in the race"). A debug feature reached only by typing INFODATA; not drawn yet.

## Open: the RELAX code's mosaic (2026-12-01)

Decomp `285154e` runs the password screen's RELAX code (`$8A:BD9D`): 9 steps of 6 frames with
the mosaic register `$2106` = (x << 4) | `$0F`, x = 8 down to 0, then a fade. The port ignores
the mosaic (`video_set_mosaic` in ignored.c), so for about 54 frames the screen shows without
it, then fades as the original. password_relax.txt runs with no stop. Drawing it would be a
screen effect for the veto list (the password screen's layers in blocks of x+1 pixels).

## Race pacing: the way-out test's hook (request AI, 2026-12-01)

Decomp `121b542` calls `platform_frame_overrun()` right before the race loops' way-out test
(race_frame_rest, mode1_frame_rest_at, vs_race_frame_body: `$0146` == 0 and `$014A`'s bits 8-11
clear). On the console a step's non-taking NMIs run after the frame tail's write of `$0146`; the
port runs a step's NMIs at its wait, before it. The fade steps per loop step are the same; the
one effect lost is a finished fade's `$0146` cleared again after the tail rewrote it, so a demo
left with a held button never ended (the console-paced autopilot ran the title's VS demo race
blank to about port 29000; the bench leaves it 11 steps in). The port's hook runs no NMI (one
would take the frame: `$00B8` is already set there, and every hand-over frame would shift) and
does not step the fade: platform code writing one game word, only where nmi_race_tail's step
cannot change the brightness: `$0146` non-zero and `$014A` == `$0148` clears `$0146`. A held
button now ends a demo at most one loop step later than on the console (the VS demo: the port
is back at the menu by 20300). Since then no movie takes a track object in mode 1: `$93:801E`
(request AF) is kept from the decomp's code but no test reaches it (checked with it removed:
autopilot_60k, race1, demo_mode1, two_race and the 12 star races run on). A lead, not chased:
the same NMI ordering may be why the heads read pads a frame apart (RACE.md section 21).

## The star-name track census (2026-12-01)

The one-player race had been drawn through the port on one track (`$00`). The password screen's
12 star names (`$8A:CDAB` XOR `$9A`: MERAK, ZOSMAR, SARIN, ALDERAM, KAJAM, LESATH, MIRAM, SUBRAT,
TOYGETA, VEGA 5, NAOSPHEIN, KRAZ) each start the first track of a system. For each, a movie
(`notes/movies/tools/star_census.py`: mkshop.sh's KRAZ prefix with the name typed, the tail
shifted by the typing) and the bench's autopilot from the shop recorded (`star_record.sh`,
firmware DSP-4) give a race; the port ran each about 6,300 frames past the shop.

- **Before:** 8 of 12 raced with no stop; ALDERAM and KAJAM stopped on the road's first band
  line (104/190: the guard allowed 109..188), SUBRAT and TOYGETA on "BG2 not a copy of BG1 on
  the sky and horizon rows".
- **The first band (request M's guard):** on the bench the 12 races show first bands 105..191
  (`band_range.py`); render_check.py redrew 105 and 191 (ALDERAM steps 10571, 10727, 11870) at 0
  pixels from the bench's per-line state. The rule above the first band is the race NMI's raster test
  (decomp `src/race_frame.c`: the band IRQ and BG mode `$09` while the first line - 4 is above
  `$D8`, else `$29`), the same for any line 1..219: the guard is now that range.
- **BG2 above the first band:** window 2 covers the whole line there (W2 0..255) and BG2 shows
  inside it (W12SEL `$C2`), behind BG1 by priority (BG1 1, BG2 1, BG1 0, BG2 0). On track `$00` BG2
  is BG1's copy, so it never showed; on SUBRAT and TOYGETA its horizon scroll differs (`$1556` =
  `$FF98` against `$1536` = `$DF71`). render_check.py (which draws BG2 by the windows) redrew
  SUBRAT steps 10500 and 12000 at 0 pixels. race_screen.c now draws BG2 there from its own rows
  (its horizon tiles palette 7, the same colours) instead of requiring a copy; the 14 race
  picture tests are unchanged.
- **After:** all 12 race with no stop (tests `game_star_race_*`, local movies); their tracks
  are 0, 3, 7, 11, 15, 20, 24, 28, 32, 35, 39 and 42 (`$0444`).
- **All 47 tracks.** The game has 47 (0..46: the championship lists at `$8A:CAC4`, `$CADE`,
  `$CB01` hold 25, 34 and 47 of them, by difficulty). The memory before the race with `$0444` and
  `$047B` set to each (notes/race/tracks_poke, local) and X held from frame 100: every track
  loads and draws 4,000 frames with no stop (tests `game_track_race_NN`). The car drives
  straight, so each run covers the track's start, not a lap.
- **The markers checked:** `notes/movies/engine_race.txt` (local: shop_engine_pw.txt, then the
  bench's autopilot from 10500 recorded) races on the password's track with three markers set:
  the marker cells (row 2, columns 23-26) equal the bench's picture (port 13900 against
  `frame_14050.png`), 0 of 256 pixels. explore_pw.txt now runs to 29,000 with no stop (test
  `game_explore_pw_runs`). Not compared
  pixel by pixel through the port (the port's race is not the bench's from boot); the classes
  were checked on the bench with render_check.py.

## A census of the gate movies through the port (2026-11-30)

Every movie in the decomp's `tools/bench/movies` run plainly in the port (offset 150, to its
"Run it for" count, at most 40000). Fixed on the port's side: `infra_race.txt` stopped in the
objects' code (frame 9634): race_load unpacks the cars' tiles from `$9D:9F2A`, `$9C:A04F` or
`$9C:9093` by the car (`$01E4`), and the port knew only the first (now all three; test
`game_infra_race_runs`). Sent to the decomp: AG (the VS race's pause, done in `015ebb8`) and AH
(the VS race's shaking own car, `$82:BFB1`), both reached by `explore_buy.txt`. `explore_pw.txt` run
plainly leaves the bench's path in the shop (the port's cursor a step ahead) and opened engine
pictures no measured run showed; they stopped the port, as they would for any player buying
engine levels. Measured with a port movie (`notes/movies/shop_engine_pw.txt`, local:
explore_pw.txt to its shop, then the engine list, each item shown and bought) on the bench: each
picture's bytes found in the bench's video memory (`notes/movies/ppu_engine`, object tiles from
word `$4000` = tile 256): `+$0260/$6A0` at tile 286 (as `+$0000`), `+$2040/$5E0` at 376 (sent as
`$1A0` + `$440`), the bought pictures `+$30C0/$280`, `+$3340/$300`, `+$3640/$3C0` at 256. With
them every port picture from 9796 to 10550 equals a bench picture (378 of 378; tests
`game_picture_shop_engine_item5` and `_bought5`). Item 5's picture puts more than 32 sprites on
some lines: the race's first-32 rule now also applies in the shop; more than 34 slivers there
show the same with either drop order or none, so no drop is applied (the stop removed: unmeasured,
invisible in the one case seen). Seen, not chased: before the list opens (port 9702-9794) the
panel's graph animation is a step ahead of the bench's (4-43 pixels).
The other lists the same way (shop_tires/gearbox/armor/boost_pw.txt, local, explore_pw's
password state): tires and gearbox opened no unknown picture; armor's bought `+$20A0/$240` and
boost's bought `+$2880/$280` and `+$2B00/$280` found at object tile 256 in the bench's video
memory. Every port picture after each list opens equals a bench picture (tests
`game_picture_shop_{tires,gearbox,armor,boost}_list`); before, the panel's graph and the typed
text's cursor colour cycle a step ahead of the bench's (up to 42 pixels). Recognising a picture now also needs the whole slice to equal this half's list at `$7F:0900`
(`$8900`): equal bytes of another list's block (a blank stretch) no longer match. Past the shop,
explore_pw.txt's port path races on the password's later track: hud_markers_put there wrote one
word (three markers set), where the port knew only the four of none set. The markers are now
read at its note (`HUD_RUN_MARKERS`: the clear bytes `$0398-$039B` get `$0157`, a set marker's
cell keeps the load's word, the badge's 4 words from `$83:A4FC` at `$7F45` when `$03A7`), the
words that follow checked against it. That race then stops at "BG2 not a copy of BG1 on the sky
and horizon rows" (port frame 17975): another track's sky, not measured (open; the bench's
explore_pw never leaves the shop).

## The race HUD's left-over tile (2026-11-30)

The race never sends BG3 tile `$157` (the markers' and unlit lights' cells); the port left its
cells black (not drawn), two black boxes a player saw in the HUD (by the minimap and the speed).
On the bench the tile is zero (see-through) in all 47 video dumps (races 1-3, the pause, mode 1),
but not because nothing wrote it: after the game's last 64 KB clear the championship's uploads
write over it (`$7F:8000` to `$5200`, port frame 3168; `$7F:BD10` to `$5800`, frame 4340, its
bytes there zero).

- **Kept by video address (veto list: the second exception, after the race's objects).**
  `video_events.c` keeps the tile's 16 bytes (words `$5AB8-$5ABF`) as the game last wrote them:
  the clear's fill byte, or each upload's, fill's or word write's bytes over it, taken from the
  source the write names, at the write. Unknown at boot, on a `--wram` start, after a partial
  write over an unknown tile, and after a stream into video memory (`$2118/$2119`) that may reach
  it: its start is a range from the address the game set (`video_set_vram_address`), moved on by
  half to all of each stream's size. Unknown: not drawn (as before); known: drawn from those
  bytes. Nothing else of video memory is kept.
- **Checked:** race_quit.txt from boot, paused at port 8180: 57,344 of 57,344 pixels drawn
  (before: 56,448); the HUD equals the bench's `frame_08314.png`; the 6,006 that differ are rows
  115-170, the backdrop (the horizon accumulator `$00D4-$00D6` counts NMIs: the console's longer
  load, RACE.md section 21, "Race pacing"; `$1536` = `$0092` against the bench's `$003D`): a
  visible difference of every race from boot. the 12 star-name races (from boot, through the
  championship's screens): 57,344 of 57,344 drawn at their last frame each. The 13 hand-over tests start from `--wram`: the tile stays unknown, counts
  unchanged. The title's demo races are VS or mode 1 (not drawn), so no other path was seen.
  Test `game_picture_race_paused_from_boot`.

## Open: one unexplained test crash (2026-11-30)

At decomp `83bd0bb`, `game_picture_shop_infrared` crashed once (a segmentation fault 27 s in,
Windows). That run overlapped two ctest batches (seven test processes at once, the machine low
on memory). Not reproduced: alone three times, six copies at once, the first 60 tests again,
and clean on Linux under the address and undefined-behaviour checkers (`build-asan`, linked
with `-ldl`). Headless runs open no sound device and the mixer is fed by the main thread (no
audio callback), so no second thread touches the game's state. Cause not found; left open.
Test batches are now run one at a time.

## Steps (2026-11-24)

1. **Skeleton (current):** CMake build, SDL3 dependency fetch, SHA-1 ROM verification, empty 768x672 SDL3 window, CI for Linux and Windows.
2. **Platform layer proposal:** design the game-data boundary above `platform.h` and get owner sign-off.
3. **Sound interface:** native music and SFX playback interface.
4. **Menus drawn natively:** first playable/navigable screens drawn natively from RAM data.

## The testers' report (--debug-report, 2026-12-02)

Free play met paths no movie had visited (the SPEED submenu, the ticker's 1st-place zoom), and
each stop had to be rebuilt by hand from a screenshot. `--debug-report` (port/platform/report.c)
records what is needed to replay a tester's session exactly:
- the buttons as the game reads them each frame (sampled after the frame's events, the only
  place the port reads the keyboard and controllers), written as a bench movie (`inputs.txt`;
  `# pad2: absent` makes the replay leave controller 2 out);
- on a stop, the message, the frame and the game's memory; F12 saves the memory at a frame.

Checked: a session recorded through `--movie` replays to the same stop at the same frame. The
shipped game is unchanged without the option (it still stops on anything not measured).

## The championship menu's layers, and the SPEED submenu (2026-12-02)

A tester stopped on opening SPEED (the speed unit): "champ: unexpected OAM sprite 15 in half 0
(tile 253 ...)". No movie had opened SPEED in the port (explore_menu.txt does on the bench, but
the menu's cursor pace, an approximation in the decomp, sends the port into CONTROL there).
- menu_gears_setup sets the panel's sprites (drawings 208..255) a few frames before the queue
  sends their drawings, while the window is still closed. The bench's dump of that frame: the
  sprites are in the table, and all 615 of their pixels are behind the closed window's bars
  (BG2 priority 1): the picture shows the bars only.
- The port drew priority-2 sprites in front of BG2 priority 1 and priority-0 sprites in front of
  BG2 priority 0. Mode 1's order, back to front, is now kept: priority-0 objects, BG2 priority
  0, BG1 (priority 0 only here), priority-2 objects, BG2 priority 1, priority-3 objects.
- A priority-2 sprite whose drawings are not known is allowed only if every pixel of it is
  behind a drawn BG priority-1 pixel; anything else still stops.
- Checked (tests/movies/champ_speed.txt: the menu, SPEED, down, up, B): every port frame from
  4950 to 5370 equals a bench frame (0 px): the opening, MPH/KPH both ways, the closing. Tests
  game_picture_champ_speed_opening and game_picture_champ_speed_kph. Every other champ picture
  test unchanged.
- **Open (timing, not drawing):** back in the menu, the port's window reopens about 7 frames
  before the console's (the menu's graphics are unpacked again: instant in the port, several
  frames on the console), and the cursor's colour cycles at the decomp's measured average pace
  (133 px on the cursor).

## The ticker's zoom-in after a race won (Mode 7, 2026-12-02)

A tester won a race in 1st and stopped on the ticker: "a turned or moved Mode 7 view (the
zoom-in?) not measured: $0132 + (0x2)". The decomp made `race_win.txt` for it (b0299fe, our
request AK): the password B7223C16TH89BR163WQ, the autopilot, the race won, the ticker's
zoom-in at bench steps 12013-12635.

**The bench's view block** ($012E-$013D, every step): from 12109 to 12146 the matrix turns the
picture (A = D, B = -C, A^2 + B^2 within 1/64 of 1.0: a rotation, no scaling) while the
centre's X walks from $40 to $66 (Y $1C); then it stays turned. **Veto list: a Mode 7 use.**
The ticker draws its own picture (its 128x128 map and 101 drawings) through that view with the
console's arithmetic (1/256 pixels, each line's start products rounded down to 1/4, A and C
added per column, 13-bit offsets and centre). Only the identity at (64, 28) and that rotation
shape are taken; anything else stops.

Two more things the zoom-in has that the pass never had:
- priority-0 objects over the picture's opaque pixels: behind them (as on the title);
- lines with more than 34 8-pixel object columns (the turning car): the console shows 34, taken
  from the highest-numbered object down, each one's columns left to right; columns wholly off
  the screen do not count. More than 32 objects on a line still stops.

**Checked:** with the bench's memory handed over at race loop step 1800 (the port's own race
diverges, below), every port ticker frame (576 of them) equals a bench picture; only the
screen after it arrives about 6 frames earlier in the port (its load). Tests
`game_picture_ticker_zoom_turning`, `_line_limit`, `_turned` (the reference memory made by
tools/make_reference_memory.sh, now also for race_win.txt with the bench's native DSP-4).

**The race's divergence, measured** (race_win.txt, the bench's refreshes per step replayed):
- The pacing must come from the same DSP-4 as the movie: with the firmware the race is 1871
  steps, natively 1855; race_win was recorded natively.
- The movie's offset in the race is not the one the first loop wait gives (270). The bench's
  video frame at every loop head (notes/movies/tools/race_pacing_heads.sh) against the port's
  frame for the same step gives 272/273 (where the head falls in the frame) up to step 918,
  then 273/274: one frame the console has more there. With `--movie-offset-from 6695 272
  --movie-offset-from 9151 273` and the bench's memory handed over at loop step 2, the port
  follows the bench through the whole race: it wins, and the ticker's zoom-in comes with the
  bench's last matrix. (A first reading with 270 parted at steps 241-251, where the autopilot
  steers, and was taken for the console reading its pads mid-step: wrong, it was the offset.)
- Without any hand-over the race still parts: the frame counter ($0024) and the words around
  it reach the race 122 frames later on the console (its longer load), and the race's course
  depends on them. A console movie replays through a race in the port only from the race's
  start memory.

## Decomp 7bf46c9: the game's ending in C (2026-12-02)

The ending ($8A:D017, ending_run) replaces the trap in game_ending. The port dispatches its three
NMI targets ($80:FCAD, $80:FCCB, $80:FCE9). The ending's screens are not drawn yet (they stay
black, like the split screen), and the port has not yet been run through it: the last race of
`ending.txt` must first be lined up with the bench as `race_win.txt` was (loop-head offsets and
the race's start memory). The ending waits for A, B, X or Y before its credits (easy and medium).
Request AJ (mode 1's marker notes, e2532ba) is in; mode 1's capture takes the run as before.

## The launch's climb (title_screen after a race, 2026-12-02)

A tester's session (`--debug-report`) stopped on "title: unexpected sky gradient HDMA table at
$7E:2C00": the launch after a race, left to run without a button. In its scene $843D the game
moves both halves of the sky gradient's table up by 4 bytes (a line) every other frame, the
second always the first + $200 (decomp misc.c). The title now takes that (the first from $2800
down to $2000, 4-byte steps), each line still checked. The session replays past it.

Its picture is not yet bench-exact. On race_win.txt with no button after the race (the bench's
pictures 12880-14400): with the Mode 7 picture now drawn with the console's arithmetic (as the
ticker's zoom-in; the title tests unchanged), 285 of 766 frames are equal; the rest differ in
small areas (a strip of the horizon at the scene's start, clouds, the turning car in the climb).
Open, with two more from testers: the launch's horizon map read from WRAM `$7F:6460` (a stop on
"unexpected Mode 2 BG1 entry 0xBBFB" as one launch fades in; and a striped ground on another
planet), and a shop item picture not in the catalogue (`$7F:2AC4`, 3072 bytes).
- (later the same day) The launch's horizon: track_preview_maybe ($8A:8768) sends it only when bit
  1 of the track's ($1536) entry at $8A:9351 is set, from offsets that follow the planet's handler
  ($8A:8BED + $0444 * 2: $8C5B tiles +$420 maps +0/+$200, $8C72 tiles +$820, $8C89 and the rest
  +$440 / +$20 / +$220); the port knew only $8C5B and read it always. It now follows both (title
  tests unchanged). The tester's striped ground was a launch with $0444 = 1 ($8C72); the decomp
  session never saw $0444 = 1 or 6 at a launch on the bench (passwords give 0, 2, 3, 4, 8), so that
  path is being replayed there. The upload is once, at the scene's start (decomp a0c3733's
  --vram-dma log), so reading WRAM later is safe while nothing overwrites $7F:6460-$7FFF.
- (later) Corrected: track_tiles_preview converts the horizon in place in the track's unpacked
  set at $7F:base (base = $83:84B1[k], k = $83:8410[$1536]): colours at base (CGRAM $70), tiles at
  base + o0 ($83:851B[k] bytes, to VRAM $6FE0 = tile 766), map halves at base + $20 + o1 / o2. The
  title now reads them there (the measured case is base $6440: unchanged). `--screen title` now
  passes $047B as game_main does (it passed 0). Checked on decomp's launch_1.txt (planet 1,
  handler $8C72, the bench's memory at step 29391): 73 of 161 frames equal, the ground equal in
  132; the scene's first ~80 frames still differ in the ground, and small spots elsewhere: open.

## The split screen drawn (mode 1, 2026-12-02)

1 PLAYER SPLIT and the two-player race (vector `$85:8AF2`) are drawn: race_screen.c draws each
view with the one-player race's rules (race_view_draw, a view on its rows), the top on rows 0-107,
the divider 108-114 black (irq_mode1_split's forced blank), the bottom on 115-223
(notes/race/MODE1.md has the measurements).
- **Each view's sources:** the top's as nmi_mode1_full sends them (sprite table, colours $71-$EF,
  colour 0 `$6A33`, colour 7 `$00A0`, `$21`/`$31` `$003A`, bands `$0486`/`$0596` from `$00BE`,
  window part `$4CD0`). The bottom's as irq_mode1_split does (sprite table `$19B6`/`$1BD6`,
  colours `$6B35`, colour 0 `$6B33`, colour 7 `$00A2`, `$21`/`$31` `$0038` then the streams' first
  chunks by `$0032`, bands `$050E`/`$061E` from `$00C4`, window part `$4CD6`, objects' second table
  at `$2000`). One HUD map for both (mode1_hud_draw's cells for each player's run, player 2's
  line on tile `$15D`, the two minimaps on tiles `$0F4`/`$126`).
- **The scroll tables:** one table covers both views (4 rows; per view an optional sky from ROM
  `$83:A5DC..` (any row of it), an optional horizon entry from `$1536-$157F`, optional rows from
  `$83:A968..`, the road, 104 rows; 8 rows between). Any other layout stops.
- **Listed for the owner's veto: each view's table pair.** The console's NMI names the top view's
  pair, then the bottom's, and the later serves the whole picture. On the bench the game asks for
  one view per NMI (`$00B8` 1 or 2 at `$85:8AF2`: 31 NMIs counted, never both), so the pair it named
  fits both views. In the port the loop's wait is reached with both views pending (the race
  pacing), so one NMI takes both and the bottom's pair would show the top view one step old: the
  port then draws each view from its own pair. Read from `$00B8` at the NMI's entry, no register.
- **Against the bench** (two_race.txt without firmware, memory handed over at the NMI's entry,
  notes/movies/tools/bench_nmi_wram.sh and m1_handover.sh): at a top-only NMI (step 13006) the
  port's picture equals the bench's 13010 but for the HUD's digits and 132 pixels of the bottom
  (pieces not redrawn since the hand-over); at a bottom-only one (13010), 13014 likewise (the top
  car's drawings from before the hand-over). Sky, mountains, road, the second road, the cars of the
  view taken, the minimaps and the divider equal. Then with the memory handed over at 17
  consecutive NMI entries (steps 13000-13016, `--wram-at` now repeatable): from the 6th on every
  picture equals the bench's, 0 pixels, both views, HUD and objects (frames 12806-12830).
- **The top view's flicker in the port's own runs (the owner, 1 PLAYER SPLIT): fixed** with decomp
  `fe48538` (request AM). The port ran NMIs only at the loop's waits, so one NMI took both views
  (`$00B8` 7; on the console 1 or 2) and mode1_view_scrolls wrote only the last view's horizon
  slots (`$00E2` = `$01DE`): the top view's buffer went stale every other step. The decomp now calls
  `platform_view_flagged(bit)` right after mode 1 flags a view; the port runs the race pacing's N
  refreshes there (the first NMI takes that view, the others draw the HUD), so each NMI takes one
  view as on the console. **Listed for veto: a mode 1 step now takes 2N refreshes (4 by default;
  the console 4 to 7)**; the speed is the game's own (it moves by the refreshes counted). The
  per-view table pair (above) no longer comes into play (no NMI takes both).
- The whole two_race runs drawn with no stop; 1 PLAYER SPLIT (split_probe) too. A lit picture
  before the full NMI took a view (the race's first frames; the title's mode 1 demo, race_debug_m1)
  was never measured: left black and marked not drawn, as before mode 1 was drawn (no stop).
- **Test:** `game_picture_two_view` (the chained hand-over, identical to the bench).

## Decomp fe48538 (2026-12-03)

Pin moved from 019ca35: request AM (platform_view_flagged, above), 79 routines renamed (the port
calls none by its old name), track 17's minimap and other movies. Both suites pass (174).

## The first QoL: `--split-smooth` (2026-12-03, the owner's request)

- **What the owner asked for:** the split race (mode 1) felt slower than the others. It is not:
  the cars' speed equals the bench's within 1% (above). But each half was redrawn about 15 times a
  second (the console's about 12), against the full screen's 30.
- **The owner's decision:** a QoL option, with the original's experience kept selectable.
- **`--split-smooth`:**
  - Each view flag takes one refresh. One more refresh after every fourth view flag lets the HUD
    be drawn (nmi_mode1_full draws it only when no view is pending).
  - The game moves everything by the refreshes it counts (`$1E9E`: 2 instead of 4), so the speed
    stays the game's.
- **Measured** (split_hold.txt; local tool split_smooth_check.sh):
  - Positions at 7500, 7800 and 8100 are within 0.5% of the original pacing's: player 1 10471,
    36167, 61403 against 10584, 36372, 61776.
  - Each half's picture changes 29-30 times in 60 frames, against 21-22.
  - The HUD rows change 10 times against 15.
- **The default stays the original's pacing** (the tests and the testers' replays follow it).
  The option is recorded in a `--debug-report` session's options line, so a replay uses it too.
- **Asked by the owner:** an unlocked frame rate. Noted as the next QoL to measure:
  - one refresh a step (more steps a second; the game never ran at a count of 1 on the console,
    so its physics must be measured first);
  - interpolated pictures not planned.

## The race after a pause: the step's count never 0 (2026-12-03)

- **The tester's report:** after a pause, the speed came back at 0 without the accelerator, or at
  its top with it held. So pausing after a crash restored the top speed.
- **Measured** (local movies pause_hold.txt and pause_release.txt: race1.txt, X held, Start at
  steps 9000 and 9300; tools bench_wram.sh, pause_port.sh):
  - On the bench, `$00BA` grows to 298 during the pause. The step after it counts `$1E9E` = 3 and
    the speed goes on: 71, 72, 73.
  - In the port it counted 0, and the speed jumped from 82 to 121.
- **The cause:**
  - race_frame_rest requests a frame (`$00B8` bit 0) before its Start test, and the pause's own
    NMIs take it. The count is cleared after the pause.
  - The next race_frame_wait then finds no frame pending. The port, which runs NMIs only at
    waits, ran none before the next rest read the count: 0.
  - The speed's loops take 0 as 65536.
  - On the console, the step's own work spans its NMIs.
- **The fix:** `platform_frame_overrun` (port request AI's hook, at the rest's end) now runs the
  race pacing's refreshes when no frame is pending and no NMI has run since the rest. That happens
  only after a pause: any other step's rest leaves its request pending there.
- **After it:** held, 82, 83, 85; released, 82, 80, 71.
- **Pacing class:** the race pacing; the console's count after a pause is its own (3 here), the
  port's the setting's (2).
- **Test:** `game_race_after_pause`.

## The shop's level pictures: every row of the lists' tables (2026-12-03)

- **The stops:** testers stopped four times on "shop: an item picture not measured".
  - The pictures were Tires at level 5 (`$7F:21E0`), and Gearbox, Armor and Boost at level 4.
  - Each is the bought level's picture (object tile 256 on). shop_item_icon_1-5 send it from
    their list's table of (offset, size) rows, one row a level 0-5:
    - `$81:BC16` Engine, `$BC3A` Tires, `$BC5E` Gearbox, `$BCA6` Armor, `$BC82` Boost;
    - decomp shop.c, shop_item_icon_from.
- **Why they stopped:** the port's slice table held only the rows the movies had shown, mostly up
  to level 3.
- **The fix:** it now holds every row of those five tables. The eleven new rows are Engine
  `$3A00`; Tires `$21E0`; Gearbox `$2C00`, `$2E40` and `$3080`; Armor `$17E0`, `$1D60` and
  `$22E0`; Boost `$2D80`, `$3000` and `$3280`.
- **Still checked:** each upload's bytes against the list's unpacked block, as before.
- **Tests:** `game_tester_shop_<report>`, three sessions run past their stops with the shop
  drawn. The Tires session (72,000 frames, about 6 minutes) was replayed once past its stop, not
  kept as a test.

## The credits drawn (2026-12-03)

The credits (ending_credits, `$8A:D8C5`) are drawn natively (`port/screens/credits_screen.c`).
They play after the DISPLAY CREDITS code (the decomp's credits.txt) and at the ending's end.
Before, the port stopped at their colours ("unknown palette block `$8A:F926`").

- **The pieces, recognised in ending_credits' order after its 64 KB clear** (`assets.c`,
  `credits_pieces`):
  - the galaxy's 8bpp tiles `$94:C36A` (at VRAM `$2000`) and its 32x28 map `$87:F367` (at
    `$1000`);
  - the font `$88:8601` (at 0), its tiles 0 and 1 then blanked by 32 zero words;
  - the text map at `$1800`, cleared by `$400` zero words.
  - Each block's upload is checked against the unpacked block; anything out of order stops.
  - From then on, the text map is kept as the game writes it: ending_text_char's two tiles a
    letter, and the rows cleared ahead.
  - A word written elsewhere ends the credits' pieces (another screen's).
  - Colours: `$8A:F926`, 128 colours, a new palette block.
- **Active** while those pieces are in, `$0008` = `$8934` (nmi_tail) and the game's own NMI
  vector `$80:8807`.
- **The picture** (ending_screen_setup and the screen table `$8A:DBA7`):
  - BG mode 3; BG1 the galaxy (8bpp, its colours direct, not scrolled); BG2 the text (4bpp,
    palette from the map word);
  - main screen BG1 and BG2, no sub screen, no colour math, no sprites;
  - mode 3's priorities: BG1 high, BG2 high, BG1 low, BG2 low;
  - the brightness `$019B`.
- **Listed for the owner's veto** (per-line and scroll, from the game's tables):
  - **BG2's vertical scroll** comes from the scroll counter D+`$78` (`$0178`). The loop writes the
    counter minus 2 and then steps it, so the scroll is `$0178` - 3 once the loop ran, and the
    table's -1 before.
  - **BG2's horizontal scroll per line** comes from the row table at `$0D00` (HDMA channel 7,
    mode 2): entries of a line count and a word from line 0, a count of 0 ending it. These are the
    rows' half-column centring, ending_text_line's `$0D2E`. A repeat-mode entry, or a table
    ending before line 224, stops.
  - The text's "!" pause (D+`$84`, never run) stops.
- **Against the bench** (credits.txt natively, offset 150; local tools `match_bench_lit.py`,
  `bench_pics.sh`): every port frame compared equals a bench picture, 0 pixels, at lag 319/320:
  - the fade-in (bench 5723-5763);
  - the text scrolling over two row changes, all 81 frames 6403-6483;
  - the last line and the fade-out (bench 9020-9200, all 32 lit frames).
- **Tests:** `game_picture_credits_fade_in` (port 5430) and `game_picture_credits_text` (6120, then
  on to 9400 with no stop).
- The ending's scenes before the credits: next section.

## The ending drawn (2026-12-03)

The game's ending (ending_run, `$8A:D017`) is drawn natively (`port/screens/ending_screen.c`).
That covers its first picture (NMI `$80:FCAD`: the mothership over the stars, its beam, the typed
text), its second (ending_scene1, NMI `$80:FCCB`: the platform, the beam's column, the player's
ship) and the hard level's third (ending_scene2, NMI `$80:FCE9`). Its credits follow (above).

- **The pieces, recognised in the load's order after the ending's 64 KB clear** (`assets.c`,
  `ending_pieces`), each checked against the unpacked blocks or the cartridge's bytes:
  - **BG3's tiles:** 240 words at `$0800`, the first 16 bytes of every 32 of `$88:FEC3`.
  - **The first picture:** its tiles `$8A:DBFF` (`$4000`), its BG1 map `$8A:F662` (`$2000`,
    7 rows), the beam's tiles `$9F:F422` (`$6000`, tile `$200` on).
  - **The sprites' tiles:** 81 words at 0 from `$8A:DB47`.
  - **BG2's map:** cleared, then ending_column_draw's words.
  - **The second picture:** its tiles `$8A:F1E8`, the ship's sprite tiles `$89:FAA9` (`$1000`),
    the beam's tiles again, and its BG1 and BG2 maps as new pieces (the `$0026` fills and
    ending_scene2_setup's words).
  - **Each frame, as sent:** the text map (`$3000` from `$7F:0000`), colours `$20-$2F` (from
    `$81:0D00`, rotated after the send), and the sprite table (from `$81:0900`).
  - **Latched at the NMI's entry** (ending_bg1_scroll's, register-only): BG1's scroll
    (`$013E` >> 4) and the fixed colour (`$015E`).
  - The ending's six colour blocks (previous section).
- **The picture** (the screen table `$8A:DBA7` and the scenes' settings):
  - **Layout:** BG mode 1 with BG3 in front. The first picture uses 16x16 tiles for BG1; the
    second (`$39`) for BG1 and BG2.
  - **Main screen, first picture:** BG1, BG2, BG3 and the sprites; no colour maths (a sprite of
    palettes 4-7 there stops).
  - **Second picture:** BG1, BG3 and the sprites on the main screen, BG2 on the sub screen. The
    backdrop and sprites of palettes 4-7 have the sub screen added (BG2, or the fixed colour where
    BG2 is clear).
  - **Tiles left as the 64 KB clear left them** (blank): BG3's tiles 21-`$FF` and past the font.
    Tiles the first picture's block left in the second, BG1's map past its fill, more than 32
    sprites on a line, and sprite tiles past those sent all stop.
- **Listed for the owner's veto:** the colour maths (the beam added to the backdrop and the ship,
  the fixed colour), mode 1's priorities with BG3 in front, and the per-frame colour rotation
  taken as sent.
- **Against the bench** (ending.txt with the firmware, from the scaffold below):
  - The bench's pictures are lit at steps 26918-27991 and 28003-29537.
  - **The port's own run:** the first picture matches 0 pixels at lag 26917 through step 27618.
    Then the text starts 3 frames early in the port: the typing runs in the ending's loop, and the
    console loses loop turns to its CPU time, the race's pacing class. The second picture's stars
    then differ by about 135 pixels.
  - **With the bench's memory handed over at every NMI entry (`$80:8807`)** (local
    `notes/movies/ending_nmi`, `ending_chain.sh`), every picture inside the chain equals the
    bench's, 0 pixels: the first picture at steps 27693-27740, all 46 frames; the second at
    28195-28245, all 51.
- **The scaffold:** `--screen ending` with the bench's memory at `$8A:D017` (step 26902) and
  ending.txt's presses at `--movie-offset 26917`; the console's load is 15 frames longer. It proves
  the drawing, not that a player's own last race reaches the ending in the port: the last race
  still parts from the bench's (an earlier section).
- **The owner's own run (2026-12-03):** a password to the last part of the game, every shop part
  at its top level. The owner finished it in the port: the ending and its credits came, all drawn,
  with no stop. In that run the Gearbox level 5 picture showed correctly (a scrambled picture seen
  once in a long session was not reproduced; its replay parted from the session, see the open
  item below).
- **Open:** a tester's 197,000-frame session replayed from its inputs parted from what was
  played (3 shop visits by frame 25,000 against a long championship). Ruled out: the replay's
  `--fast` (pacing only), the sound (it writes no game memory) and the input path (recorded and
  replayed at the same frame). Asked: any memory edit made from outside during the session.
- **The third picture** (ending_scene2, NMI `$80:FCE9`, the hard level's; the decomp's
  ending_hard.txt runs it at steps 29762-30149):
  - **Its pieces:** the ship's tiles `$8A:E7F0` (`$4000`, sent twice), its sprite tiles
    `$8A:F3F0` (VRAM word `$0040`: sprite tiles 4 on), and its BG1 map as a new piece (a `$0180`
    fill, then the text columns' words).
  - **Latched at the NMI:** BG1 at 0, and the fixed colour from D+`$88` >> 2
    (ending_bg1_scroll_clear).
  - **The picture:** BG mode `$09` (8x8 tiles); BG1, BG3 and the sprites on the main screen; the
    fixed colour added to BG1 only. Tile `$180` (the fill) lies past every block sent there, so it
    is blank as the 64 KB clear left it; tiles an earlier picture left there stop.
  - **Against the bench:** the scaffold from the bench's memory at `$8A:D017` (step 27394),
    presses at offset 27409, the memory handed over at every NMI entry (steps 29760-29830 at port
    2351-2421): all 66 pictures inside the chain equal the bench's, 0 pixels.
  - A later chain (30040-30110) stops at the port's sound check: the memory handed over in the
    middle of a sound set's load (a hand-over artefact; the port's own run passes there).
  - The port's own hard ending runs into its credits with no stop.
- **Tests:** `game_picture_ending_first` (port 813), `game_picture_ending_second` (1313),
  `game_ending_runs_to_credits` (3600, the credits drawn), `game_picture_ending_third` (2391),
  `game_ending_hard_runs_to_credits` (4000).

## The results screen only under the game's own NMI; the split's units (2026-12-03)

- **A tester's stop:** "results: unexpected backdrop colour 0x6520" at port 7829 (a race, its
  results, then a VS race).
  - The VS load's first frame runs under its own vector, `$83:8623`.
  - The results' pieces were still the current ones, and their brightness byte `$019B` had been
    rewritten (5), so the port drew the results screen over the VS load's palette.
  - `results_screen_active` now also requires the game's own NMI vector (`5C 80:8807`), the one
    in effect all through the results.
  - The session then runs into the VS race (to 9500, no stop). The results' picture is unchanged
    (port 7800, same hash).
  - Test `game_tester_results_to_vs` (local movie `results_6520.txt`).
- **The owner's question, settled: player 2's speed in MPH beside player 1's KPH.**
  - Local movie `kph_split.txt`: champ_speed.txt's way with 1 PLAYER SPLIT picked, SPEED set to
    KPH, the shop left by EXIT, X held.
  - On the bench (with the firmware), the top view shows KPH and the bottom view MPH, as in the
    port. The SPEED setting is player 1's alone; the computer's view keeps MPH.
  - So the computer's "190" was 190 mph (about 306 km/h), faster than the owner's 290 km/h.

## Decomp 7fe5708 (2026-12-03)

The pin moves from fe48538 (ten commits).
- **The C reorganised, no change in behaviour:** misc.c and misc.h split by topic (race, menus,
  road, mode1, title; `misc.h` includes the five new headers); a description line on every file;
  the VS race's road projection and sprites moved to vs.c/vs.h.
- **Six names corrected** (446b0c7). The port calls none of them.
- **The rest is notes and movies:**
  - the launch's dropped VRAM words (two-race-93; for the port, the launch's animated tiles are
    one frame early on that burst, already listed);
  - the second road's runs;
  - the object stream's samples;
  - three sprite holes no movie reaches.
- The port's CMake glob takes the new files. Both builds are clean, and both suites pass (178).

## The VS race drawn (2026-12-03)

The VS race (four players, vectors `$83:8623` for its load and `$83:9721` for the race, `$0008` =
`$9777`) is now drawn natively (`race_screen.c`, `race_screen_draw_vs`; map in the local
`notes/race/VS.md`). Before, it ran with the screen black, and the owner's four-player game stopped
at its load ("modo 4 player não carrega").

- **The load, recognised in vs_race_load's order** (`assets.c`, `race3_note_upload`; mode 3 of
  `assets_race()`):
  - the objects' tiles `$9B:8125` and `$87:8E04`;
  - the road, the track's maps and tile set (as the one-player race's);
  - 32 colours from `$8E:8000`;
  - the HUD map `$9B:8080` and its BG3 tiles `$87:8C10` (tiles `$F4-$14A`), each checked against
    the unpacked data.
  - Then per frame:
    - vs_hud_draw's 64 words, checked against its order (per player: bar, words, count, then the
      progress strip's word at the address in `$A4`/`$AC`/`$A6`/`$AE`);
    - the 8 message rows of `$1A` bytes (from `$7E:4E61..` or `$83:A3DD`/`$A3F7`);
    - the object slots `$1000-$2FFF` from the `$7F` object blocks.
  - Anything else stops.
- **Colours.**
  - `$71-$BF` come from `$7E:6A35` (79 colours) and colour 0 from `$6A33`.
  - `$C1-$FF` are vs_race_reset's: five rows of 15 colours from `$85:A118`, each row's 16th made
    of its last byte twice. They are read from the cartridge at draw time; nothing writes them
    later in the VS race.
- **The picture.**
  - The top pair (players 1 and 2) is on rows 4-107, as nmi_vs_full sends it:
    - sprite table `$1576`/`$1796`, second object table `$1000`;
    - bands from `$00BE`, streams `$00C8`/`$00CC`.
  - Rows 108-115 are black: irq_vs_split's forced blank.
  - The bottom pair (players 3 and 4) is on rows 116-219, as irq_vs_split sends it:
    - sprite table `$19B6`/`$1BD6`, second object table `$2000`;
    - bands from `$00C4`, streams `$00CA`/`$00CE` after its first chunk (`$0032`).
  - BG1 shows the left player on x 0-119 and BG2 the right player on x 136-255. The gap between
    them is black, BG3 is in front, and the sprites are hidden in the gap.
  - One BG3 map holds the HUD.
  - Each layer is drawn from its own scroll table, `($00D0)` and `($00D2)`, latched at the NMI
    that takes the frame (`$00B8` bit 0). In mode 1's layout the bottom part has 108 rows.
- **Each layer's own bands.**
  - bands_merge joins the left player's line list (BG1) and the right player's (BG2), so a band's
    mask names what it sends:
    - `$02`: BG1's colours only;
    - `$0C`: BG2's only;
    - `$0E`: both;
    - `$80`: a BG mode byte, on each layer's first band. It is one `$39` when both start on one
      line; else `$19` or `$29` for the first, then `$39`.
  - Each layer takes its colours from its own bands, and its tiles are 16x16 from its own first
    band.
  - Above that first band, `$21`/`$31` are `$0038`; the bottom's `$31` is the split's first chunk
    of stream 3 when `$0032` sends one.
  - The owner's session stopped on a `$82` mask (port 3987): fixed.
- **Against the bench** (the DSP-4 firmware, the bench's memory handed over at its NMI entries
  `$83:9721`, local tools `vs_chain.sh` and `vs_chain_hash.sh`):
  - race1's VS demo before the start: 0 pixels.
  - With the cars moving (steps 20150-20166 at port 19740-19756): 0 pixels in all 17 frames,
    covering all four views, the HUD, the gap's markers and the objects.
  - With different bands in a pair (masks `$82`/`$8C`/`$02`/`$0C`): the memory was handed over at
    every NMI from step 19700, so the objects' drawings the game sends follow the bench's. Port
    20258-20280 equal bench 20602-20623, 0 pixels.
  - A later single hand-over keeps two things from the port's own run (VS memory not handed
    over): object drawings and the gap's progress-bar rows. The game never clears the bars (they
    grow row by row, on the bench too).
- **Listed for the owner's veto** (per-line and split-screen effects, drawn from the game's tables):
  - the 2x2 split, rows 108-115 black;
  - each layer's own bands and tile size (8x8 above its first band, 16x16 from it);
  - the black gap with BG3 in front;
  - a sprite table per half;
  - the gap's progress strips, kept as the game writes them by address (as the race HUD's
    left-over tile).
- **The owner's question: 1 PLAYER SPLIT's speeds and pacing, measured.** A local movie, split_hold
  (split_infra's menus, then X held from step 7290), ran on the bench with the firmware and in the
  port.
  - **Steps:** the console counts mostly 4 refreshes a step (`$1E9E`: 4 1061 times, 3 403, 5 220);
    the port counts 4.
  - **Positions:** both cars match the bench within about 1% at equal times after the press. For
    example, port 7500 has player 1 at 10584 and player 2 at 23908; bench 8250 has 10883 and
    23337.
  - **The two halves:** each changes 30 to 31 times in 60 frames, alternating.
  - **Conclusion:** the computer's car pulling away at a lower shown speed is the game's own.
- **Also:** `--wram-at` now takes up to 2048 hand-overs, and `--wram-chain DIR S0 S1 F0` names a
  bench_nmi_wram.sh folder's steps S0..S1 at frames F0.. in one argument: the test's 919
  hand-overs passed one by one overran Windows' command line. The temporary upload log is
  removed.
- **Tests:**
  - `game_picture_vs_race` (moving cars, hand-over);
  - `game_picture_vs_race_bands` (different bands, hand-over every step; local memory files);
  - `game_tester_vs_race` (the owner's four-player session to 8000);
  - `game_tester_launch_track2` (below).

## The launch's horizon: an empty tile on palette 0 (2026-12-03)

The owner's session stopped at track 2's launch (planet handler 2, port 32939): "title: unexpected
Mode 2 BG1 entry 0x22FE". The pieces are the ones the game sent: in the right half, row 0,
column 29 is `$22FE`, its neighbours' `$1EFE` plus `$400` (tile 766, palette 0, priority 1).
Tile 766 has no pixel set, so it draws nothing whatever its palette and priority. title_screen.c
now skips a horizon tile with no pixel set on any palette; any other palette than 7 still stops.
Test `game_tester_launch_track2`: the session to 33000 with no stop.

## Decomp 019ca35: the DSP-4 window command's far-off edges (2026-12-02)

Pin moved from 71b1390 to 019ca35 (six commits): in the C only src/dsp4.c's window rows
($08: the old end wrapped to 16 bits, the difference doubled in 16 bits, the clamp to $FF for
$8000-$80FF), every $08 run on the decomp's firmware tapes now equal; the rest is the decomp's
movies and notes (the star-name SUBRAT race full and split, track 17 at the hard level). Still
open there: 3 of 4,945 second-road ($07) runs on race_track17 (one line word). Both suites pass
(173).

## FAILED TO QUALIFY drawn (2026-12-02)

The championship lost ($8A:C379, qualify_failed_screen) is one more of the menus' text screens:
their background ($96:EE52, $85:FA8B), the options menu's two fonts ($88:FEC3, $88:F87F) and two
centred lines, no objects. A row in menu_screen.c's table. Through the whole movie (race_lost.txt)
the port's race ends differently (the race pacing, without the bench's memory at its step 2), so
the screen was compared alone: `--screen lost` (options_entry(3)) from the bench's memory at step
20412 (notes/movies/lost). Port frames 9-229, the fade in step by step and the lit screen, each
equal to a bench picture. Tests: `game_picture_qualify_failed_fade`, `game_picture_qualify_failed`.

## Decomp 71b1390 (2026-12-02)

Pin moved from 7bf46c9 to 71b1390 (11 commits): the championship lost (FAILED TO QUALIFY, $8A:C379),
the code DISPLAY CREDITS (top_after_options now returns which way, the credits alone through the
ending's code), the console's reset ($80:8A04), the 50 Hz console's mode 1 budget, the shop's
four-piece ring and list 7 bought, the hard level's ending, and the launch movies (request AL).
No platform call changed; the port runs them through game_main, so nothing in the port needed to
change. Both suites pass (171). Not yet compared against the bench through the port: the FAILED TO
QUALIFY screen, the credits, the reset.

## The shop with a part past level 5 (2026-12-02)

A tester's password (every part at level 6; the shop never sells past 5) stopped on "shop: an item
picture not measured ($7F:2AC4, 3072 bytes)". shop_item_icon_from reads the level picture's
offset and size from row `level` of the list's table (`$81:BC16`, `BC3A`, `BC5E`, `BCA6`, `BC82`;
rows 0-5 are the measured slices), so at 6 it reads the next table's words and sends whatever the
list's area holds there (Engine: `$21C4`, `$22AE` bytes, in the NMI's `$0C00` pieces, from object
drawing 256). The original shows it: a blue grid under the item (decomp shop_parts6.txt).
- **Now:** such an upload (a row 6 or later of one of the five tables, its `$0C00` pieces) is kept
  as sent (the bytes at the upload) and drawn as object drawings 256-511. What lands past 511 goes
  to video memory the shop never shows (backgrounds at words 0-$1FFF, maps at $3000/$3400): not
  kept. The pinned decomp's routine is the same as the one with the movie (a0c3733).
- **Against the bench** (shop_parts6.txt, offset 167): the grid is identical; the frames differ
  only in the typed name ("Engi…"), a letter a frame early or late (the text's timing, open).
  Port frame 10735 is identical. The tester's session (user_093847) runs past the stop.
- Only Engine is compared; lists 2-5 at level 6 take the same path (their sizes reach past 511,
  not kept). Their icon sprites are also read past a table (game memory at `$7E:1B20` on): a
  sprite pointing at drawings not sent in this visit still stops ("unexpected object").
- **Test:** `game_picture_shop_level6`.
- (2026-12-03, a tester's session on list 5, Boost, at 6) **The item's panel picture past its
  table too:** shop_item_dispatch_panel takes the entry (D+`$4A` << 4) + `$81:A892`[D+`$48` * 2],
  its panel routine at `$81:A899` + entry and its pictures at `$81:A89B` + entry; each panel
  routine uploads the pairs at `$81:A892` + pictures + 0 / 4 to its own video word. An upload the
  slice table does not hold is now accepted when it is that pair (whole or an aligned part) and its
  bytes are the list block's there, and kept as sent (Boost at 6: `$1480`, the next picture after
  the measured `$0400`, `$0980`, `$0F00`). It was in fact list 5's fourth item (cursor row 3,
  `$1480`/`$600`), a normal picture no movie had shown; the rule covers every row. Not compared
  with the bench yet.
- (same day) **16x16 sprites at the end of a drawings row:** a sprite at drawing `$11F` (Boost's
  fourth item) takes `$110` for its right half: the column (low 4 bits) and the row (next 4) wrap
  each within their 16, in the same table (shop_screen.c, big_tile; it stopped before).
  **Sprites of priority 1** (Gearbox, another session): drawn in the measured layer order, behind
  both backgrounds (it stopped before). Both sessions now run with no stop. Listed for veto with
  the shop's other sprite rules.

## The launch's horizon kept as sent (2026-12-02)

A tester's launch on planet 3 (track 3, handler $8C5B; report 20261202_155709) stopped on
"title: unexpected Mode 2 BG1 entry 0x00FF": that track's set sits at `$7F:0F80`, and the game
reuses that area while the launch is still on screen, so the map read there later was other data.
The horizon's pieces (tiles, both map halves, the colours for $70) are now copied when the game
sends them (assets.c, title_horizon_note_upload and assets_note_cgram), recognised by the source
the game's tables give for $1536 and $0444, and the title draws from the copies; it stops if the
horizon is due but was never sent. The tester's session replays past the stop, and the ground and
horizon look whole (no bench picture of this launch yet). Test: `game_regression_launch_planet3`
(the old code stops at its frame 3).

## The intro on a real boot (2026-12-02)

The owner saw a black screen for the whole intro on a normal start (pressing a button to get to
the menu). The intro was only ever tested from `--screen intro`, where no background had been
loaded; on a real boot the menu background from the game's start-up stays the current one (the
intro never clears video memory), and the intro's check wanted "no background", so nothing was
drawn from frame 253 to 2806.
- **The check:** the intro's own Mode 7 pair is now recognised when the load streams it from
  `$7F:0000`: the drawings by their bytes (unpacked from `$94:8020`), then the whole $4000-byte
  map with the `$90:C343` block's rows at `$7F:050B` (assets.c, intro_note_m7_stream). The check
  asks for that pair, so both ways in behave the same, and the shop (which also uses `$8D:8000`)
  can't be taken for the intro.
- **Against the bench's idle boot** (notes/movies/intro_story; the console starts the intro at
  step 407 against the port's frame 253, the title card's slower load; bench step = port frame +
  152 or 153 after that): two more fixes in phases never measured before.
  - BG2's vertical scroll on lines 0-183 is `$017E`, not `$0182`: the band table at `$81:D738`
    (channel 4, indirect) points there, and title_zoom_drop moves it to sweep a green line down the
    picture (the port drew the line stuck). Lines 184 on take the table's own value (`$81:D74C`,
    `$FFFF`, as `$0182` in every moment seen). Both were `$FFFF` at the three measured moments.
  - The subscreen addition sums the game's 5-bit colours (capped at 31) and widens afterwards; the
    port summed the widened colours, one off in a channel.
  - Result (the committed build): 201 of 270 frames (every 10th, 200-2900) equal. The rest, open:
    - 1-3 pixels in the Mode 7 picture (phases 1-4, the known rounding), and 17 single pixels in
      it at 1630-1720 (likely the same, not shown);
    - 439 pixels of the typed text's green a shade lighter for ~15 frames at two moments
      (1109-1123, 1525-1532). A guess, not shown: the port takes the colour from the game's copy
      at `$0500` before the console shows it. The port's palette record does not get the intro's
      colour sends (using it made every frame wrong), so it can't be checked that way;
    - small spots in the middle at 1600 (40 pixels) and 2300 (54);
    - 2380-2410: the curved window's top rows (lines 5-22) open in the port where the console's
      are still black, 120-180 pixels; no neighbouring console frame matches.
- A button in the middle (X at frames 900 and 1800) fades out to the menu with no stop.
- **Tests:** `game_picture_intro_boot_700`, `_1790`, `_2500` (the real start, no `--screen`).

## Settings file and key remapping (2026-12-03)

- **The file:** `tg3000.ini` next to the program (`SDL_GetBasePath`), written with the defaults
  and short comments when missing. `[game]`: `split_smooth`, `race_refreshes` (2 or 3),
  `window_scale` (1-8: the window is 256x224 times it; 3 is the old fixed 768x672),
  `fullscreen`. `[keys]`: one SDL key name per SNES button (`SDL_GetScancodeFromName`).
  `[pad]`: one SDL gamepad button name per SNES button (`SDL_GetGamepadButtonFromString`). The
  defaults are built from the same constants input.c used before, so an untouched file plays
  exactly as before (checked: the written file read back gives the defaults). The left stick
  stays the d-pad, not remappable.
- **The reader** (port/platform/settings.c, no new library): sections, `key = value` split at
  the first `=`, whole-line comments only (`;` or `#`), ends trimmed, a UTF-8 mark skipped. SDL's
  key names hold spaces and punctuation (`Right Shift`, `=`, `;`), so a value is everything after
  the `=`. A line it does not take (unknown section, key or name, a value out of range) is
  printed with its line number and keeps the default; nothing in the file can stop the program.
- **Command line over the file:** `--race-refreshes` (and `--split-smooth`) win.
- **Tests and replays do not read it:** runs with `--frames` or `--movie` use the defaults and
  their own options, and never write the file. A player's file next to the build (the tests run
  the same program) could otherwise change the pacing under every pixel test, and a replay could
  not be forced back to the defaults (there is no option to turn `split_smooth` off).
- **Debug report:** `inputs.txt`'s header now also has `# settings: split_smooth=... race_refreshes=...`
  and `# replay options: --race-refreshes N [--split-smooth]`, the options that rebuild the
  session's settings for `--movie` (the `# options:` line still records argv as typed).
- **In git:** never; `.gitignore` has `/tg3000.ini` and `build*/tg3000.ini`.

## The in-game menu (F10) (2026-12-03)

- **What:** a menu drawn over the game's picture, the base for later QoL options, cheats and
  mods. Platform side only: no game logic, no screen drawing code changed; the game's picture
  (`g_fb`, the texture) is never touched, the menu is drawn on top just before the present.
- **Library:** Dear ImGui v1.93.1 (MIT), vendored in `deps/imgui` (`VERSION.txt` names the tag
  and commit): the core and the SDL3 + SDL_Renderer3 backends, unchanged, with `LICENSE.txt`.
  It is in git (unlike SDL3, which `tools/fetch_deps.cmake` downloads): `.gitignore` keeps
  `/deps/*` out but lets `deps/imgui/` in, and the CI caches only `deps/SDL3`, so a cache can
  never put an older copy over it. Built as its own library (`tg3000_imgui`) with the compiler's
  default warnings and no exceptions or RTTI; no `imgui.ini`, no demo window.
- **C++ only in `port/platform/overlay.cpp`;** the rest of the port stays C and calls a tiny C
  API (`overlay.h`): `overlay_init`, `overlay_event`, `overlay_sync`, `overlay_frame`,
  `overlay_open`, `overlay_paused`, `overlay_shutdown`. Nothing `longjmp`s through C++ frames
  (quitting stays in frame.c's event loop).
- **Never active in tests or replays:** main.c starts it only without `--frames` and `--movie`,
  without `TG3000_HEADLESS` and when SDL's video driver is not `dummy`. Otherwise no ImGui call is
  made at all, and every `overlay_*` call returns at once: every existing test runs as before.
- **Input:** F10 opens and closes it; Esc closes it (Esc still quits with the menu closed, on
  its first press only: a held Esc's repeats never quit, so holding the Esc that closed the menu
  does not go on to quit the game); Alt+Enter toggles fullscreen at any time. While the menu is
  open, the keyboard and the controllers work the menu and the game sees no button
  (`port_input_set_blocked`, input.c: the keyboard, both controllers and the multitap read). When
  the menu closes, the buttons held at that moment stay hidden from the game until released (the
  Return that chose a menu item is Start by default). After Alt+Enter, only the SNES buttons bound
  to that Return are hidden until released (`port_input_hide_key`; the accelerator held in a race
  is kept). F12 (the report's mark) keeps working with the menu open.
- **When the menu may change what the game reads:** only at the refresh's event poll
  (`poll_events` in frame.c: `overlay_event` per event, then `overlay_sync` once, then the input
  gate), before the debug report records the buttons and before the game's frame code reads them.
  `overlay_frame` runs while the picture is drawn, which on the pre-race screen and the two-task
  screens is before the frame code; so it only queues the player's choices for the next
  `overlay_sync`. The report's recorded buttons are therefore always the buttons the game read.
- **Pause:** "Pause game" (GAME) holds the loop at the start of the next refresh: no frame code,
  no sound frame, no frame counted, nothing recorded; the last picture and the menu are shown
  (about 60 times a second) until the player resumes or closes the menu (closing ends the pause).
  The pacing starts again from the resume.
- **Settings:** the menu edits the settings as the file holds them (`settings_file()`, a copy
  taken when tg3000.ini is read, before the command line changes the ones in effect), so an
  option typed on the command line is never written to the file. Each change is saved at once
  (`settings_save_file`: the whole file, same layout and comments as the defaults'; lines a
  player wrote by hand are not kept).
  - Applied at once (the game never sees them, only the buttons): window scale (1-8), fullscreen,
    the key and controller button of each SNES button. Rebinding is "press a key": Esc cancels,
    F10 and F12 are refused (since then also F1, and F5, F6, F7, F9 for the save states), and a key whose SDL name does not read back as the same key is
    refused (the file could not keep it). The key or button pressed goes to the capture alone:
    ImGui gets the releases (so the Enter that started a capture is not left held) and its
    controller navigation is off until the captured button is released (it reads the controller
    itself and would take the same press as "activate"). A key already used by another SNES button moves to the
    button it was taken from (no key does two).
  - Next start only: `split_smooth` and `race_refreshes` change the game's pacing, so the menu
    writes them to tg3000.ini and says so, and shows the values in effect; the running session
    keeps its own (the debug report's header stays true for the whole session).
- **Debug report:** each change is a line `# menu: <setting>=<value> at frame N` in `inputs.txt`
  (also `paused` / `resumed`); the movie reader skips `#` lines, so a replay is unchanged.
- **Version (HELP > About):** `git describe --tags --always --dirty` at configure time, else the
  first line of a `VERSION` file at the top of the repository, else "unknown".
- **Not checked by the agent that wrote it:** a real window (the menu's look, the mouse, a
  controller). The build, the tests named in the change and a headless run were checked.
- **Revised the same day (the owner tried it in a real window: too plain; then: always visible).**
  What changed, replacing the points above where they differ:
  - **A menu bar, always shown by default:** VIEW, GAME, CONTROLS, HELP above the picture. F10
    now hides and shows the bar (and VIEW > Hide menu bar); `[game] show_menu` (default `true`)
    keeps the choice. The window is taller by the bar's height (256x224 times the scale, plus
    the bar), and the picture is drawn below it: while the menu runs, it places the picture
    itself (`overlay_game_rect`: the largest whole scale that fits under the bar, centred) and the
    renderer's logical presentation is turned off. Without the menu (every test and replay) the
    logical presentation and the window size are as before.
  - **Who has the input:** with only the bar shown, the game keeps the keyboard and the
    controllers and the bar takes the mouse alone (ImGui gets only mouse events; its keyboard and
    controller navigation are off). A dropdown open, the panel open, a pause or a "press a key"
    give the menu the keyboard and the controllers (the old "menu open" gate, latched at
    `overlay_sync` as before: a dropdown opened by a click takes the input from the next refresh).
    Esc closes a dropdown or the panel, or ends a pause; with nothing open it still quits. A pause
    no longer ends when a dropdown closes: Resume (in the bar or GAME) or Esc ends it, and hiding
    the bar ends it too (no pause the player cannot see).
  - **The settings panel:** F1 (or the dropdowns' "... settings" items) opens a centred panel with
    tabs, Video, Game, Controls, About, about three quarters of the window, over the game dimmed by
    a translucent rectangle (drawn over its picture, which is not changed). The title line is
    "Top Gear 3000 Recompiled" with the version at the right; a footer has the keys and Close. The
    tabs change with L1/R1 or Ctrl+PgUp/PgDn.
  - **The look:** the game's own colours (the shop and the HUD): deep navy panels, neon green
    titles, lines and checks, the chosen option in yellow with dark text, a yellow navigation
    cursor; rounded corners and generous padding. Visual ideas (a dimmed backdrop, an undecorated
    centred panel, a title line with the version, a footer with the keys and the close button)
    were taken from the owner's other project's menu; no code or assets from it (another licence).
  - **The font:** Roboto Medium (Apache 2.0, from Dear ImGui's misc/fonts, with its licence in
    `deps/imgui/fonts/LICENSE-Roboto.txt`), built into the program (CMake writes it as a byte
    array at configure time). Its size follows the window: 10 + 3 x the game's whole scale pixels
    (13 at 1x, 19 at 3x, 34 at 8x, at most 36), and every padding and rounding follows the font;
    ImGui rasterises the font at the size used, so it is crisp at every scale and in fullscreen.
    The bar's height is the font plus its padding, so a window of scale s is
    256s x (224s + bar(s)) and the picture fills its part exactly.
  - **Checked** (offscreen driver, temporary probe code removed before the commit): at scale 3
    the window is 768x707 (a 35-pixel bar) and the picture 768x672 just below it; the menu has
    no input with only the bar shown and takes it with the panel open. A real window, the mouse,
    the dropdowns and a controller are not checked by the agent.

## The secret bonuses (QoL: the bonus helper, 2026-12-03)

**The rules, from the decomp** (pinned 7fe5708; asm and C):
- **The word:** each human car's `+$7C` (`$027C`, player 2 `$032F`; the car records are D = `$0200`
  and `$02B3`) is `$001C` at the race's start (`race_state_reset`). `race_wrapper_tail` copies it to
  `$03AB`/`$03DA`; `prize_money_award` ($84:A388) pays the place prize (`$84:A2B3` + place x 4,
  decimal) and then, for each bit i still set, `$84:A2DB` + 4i, **whatever the place**.
- **Bit 0 (30000): won** in `car_lap_check` ($83:F9D1) when the last lap is counted with `+$31` != 0.
  `+$31` is the nitro's timer: set from `$1EB6` when `$1E9C` bit 4 (the item button with the nitro
  chosen, `$86:DD59`/`$86:DD63`) finds it at 0 and a charge left (`+$4E`), counted down each step.
- **Bit 1 (50000): never set.** No write turns it on: the asm's every `$7C` write in the race banks
  (`trb` $83:F0A0 and $83:FE19, `ora` $83:F9ED), every `$027C`/`$032F`/`$03AB`/`$03DA` access, and no
  word write at `+$7B`. (`ldy #$027C` at $81:E9B2 is object 12's offset, 12 x $35, not this word.)
- **Bit 2 (70000): lost** in `car_pair_contact` ($81:F252) by the car in the `x` role, the one behind
  (`y` is at least $60 ahead in `$FAC1`), unless its `+$44` bit 2 is set. Beside each other (closer
  than $60) the car is pushed aside and keeps it; the car run into keeps it.
- **Bit 3 (40000): lost** in `track_object_hit` ($83:FD8A): a solid object beside the track.
- **Bit 4 (20000): lost** in the race step at $83:F05B when off the road's width (`$1F28`).
- **Star codes (75000 per race skipped, not per system: corrected below):** `password_code_track` sets `$0444` and D+$52; the options set
  `$03DC` bit 12; `championship` → `track_snap` calls `money_skip_bonus` ($8A:C355: ADC #$5000,
  ADC #$0007, decimal, both players) for each entry of the difficulty's list below `$0444`. Checked
  in the port: KRAZ on normal (31 entries below 42) gave 2,325,000 credits.

**The helper** (`port/platform/bonus_helper.c`, the bar and the Bonus tab in `overlay.cpp`): reads
`+$7C`, `+$35` (laps, `$FFFF` before the line), `$1F06`, `+$31`, `+$4E`, `+$44` bit 0, only in a
championship race (`race_screen_active` and not VS: VS clears both words and pays nothing); both
cars when the screen is split (`$03DC & 3` != 0, `contact_slot`'s test; the two-player championship
is mode 1 with `$03DC` = `$0131`). The amounts are read from the ROM (`$84:A2DB`, `$84:A2B3`, the
immediates at `$8A:C363`/`$8A:C36F`), never written in the port. It never writes game memory.
- **Shown:** on the bar's right end in a race (instead of the keys' hint): NITRO, CARS, OBJECTS,
  ROAD (P1/P2 and their letters when split), green kept, red lost, yellow a nitro burning on the
  last lap, grey the nitro not yet won; the total they pay as they stand; each name's rule on
  hover. `[game] bonus_helper` (default true; GAME menu or the Bonus tab), applied at once.
- **Measured:** `$027C` is cleared before the prize is paid (at the payment it reads 0), so
  `--bonus-trace` predicts from the bits as the race left them. Test `game_bonus_helper_prize`
  (local shop_lvl5.txt): bits `$0009` (nitro won, no object hit), 1st place, predicted 170000 =
  paid 170000 (player 2's unused record, bits `$001C`, place 10: 130000 = 130000).
- **Not checked on the console:** the 70000's "from behind" reading comes from the code alone.

## Picture filters (QoL, 2026-12-03)

`port/video/present_filter.c`, `[game] picture_filter` (sharp, smooth, scanlines, crt; default
sharp), VIEW > Picture filter and the Video tab; applied at once. **Presentation only:** the game's
256x224 picture is finished (and the tests' reads of it done) before a filter draws it, and only on
the path where the in-game menu runs (a player's window: `overlay_game_rect`, the picture at a
whole scale k in window pixels, logical presentation off). Tests and replays never start the menu,
so they never reach a filter. Plain SDL renderer calls, no shaders:
- **sharp:** nearest (the original); **smooth:** bilinear;
- **scanlines:** sharp, then a 1 x k pattern tiled over the picture: the lower third of each game
  line darkened up to 120/255 (a softer row above it from k = 4); nothing at k = 1;
- **crt:** sharp, the picture again bilinear and added at 56/255 (a faint glow), the scanlines at
  150/255, and from k = 3 a 3 x 1 red/green/blue mask multiplied over it.
Checked by window captures at 3x (offscreen driver, sound off, a temporary probe removed before
the commit). On the GPU renderer the same four filters are fragment shaders ("The GPU renderer and
the filters as shaders", below); this file's way stays the classic renderer's.

**Open (2026-12-03):** `game_tester_vs_race` crashed once (SegFault) in a full Windows run with 6
tests at once; it passed 3 times alone, 16 times as 8 copies at once on Windows, and 96 times as 8
at once on Linux. Its log was overwritten by the reruns; not reproduced yet.

## The game's codes (QoL: the Codes tab, 2026-12-03)

`port/platform/game_codes.c` reads the password screen's code table from the player's ROM at run
time (`$8A:CDAB`: a handler's address, the code's letters each XOR `$9A`, a 0; a handler of 0 ends
it: `password_code_find`); no code's text is in the port. 17 entries in the USA ROM:
- 12 star names: handlers `LDA #track` then `password_code_track` (tracks 0, 3, 7, ... 42: each
  system's first track), so the tab names the system by its order among them;
- `$8A:C004` the ending's credits (`$03DC` bit 15); `$8A:C01D` `$03E2` bit 0 (`top_after_title`
  skips the "not in the first five" end, `top_after_ticker` its reset); `$8A:C018` `$03E2` bit 1
  (`top_after_ticker` sets the shop's list 6-9 level bytes `$0398-$039A`, `$039C` and player 2's to
  1); `$8A:C013` `$03E2` bit 2 (Select in a race: `race_debug_select`); `$8A:BD9D` RELAX (a mosaic,
  the menu's music).
The tab only lists them and says what each handler does; the codes are typed on the game's own
PASSWORD screen. **Correction:** a star code pays 75000 for each entry of the difficulty's track
list before the star's track (`track_snap`: one `money_skip_bonus` per entry), i.e. per race
skipped, not per system: KRAZ (`$0444` = 42) on normal skips 31 races (2,325,000). The easy list
(`$8A:CAC4`) is shorter, so the same code pays less there.

## The settings panel redone: sections and rows (2026-12-04)

The owner found the panel still "super ugly", with text cut and little use. Seen at 512x471,
768x707 and 1920x1080 (`--menu-capture`, below): the bar's bonuses ran past the window at 2x, the
tabs were cut ("Contro...", "Abo"), the page showed four rows of Controls, and at 1080p the text
was small in a mostly empty panel. Redone after the layout of recomp-ui's in-game menu (MIT; the
library under the owner's other project's menu; ideas only, no code taken):
- **Sections down the left** (Video, Game, Controls, Bonus, Codes, About: tall rows, the open one
  marked in yellow), the open section's page beside them; L1/R1 or Ctrl+PgUp/PgDn step through
  them. A narrow panel (under 30 font heights) shows the sections as a list, then one section
  with "< Back".
- **One setting per row:** its name, a line under it (wrapped: the row grows), its value at the
  right as `< value >`; a click or Enter / A steps it forward, Left / Right either way. Lines to
  read (bonuses, codes) are the same rows without a value. A name too long for its room ends in
  "..." with the whole name on hover; nothing is drawn past an edge.
- **Sizes:** the panel's font is the area's height / 28 (14 to 30 px), its paddings follow it;
  at most 46 x 31 font sizes, centred. The footer shows as many of the keys as fit and a yellow
  **Back to game**.
- **The bar:** its right end (the pause, the bonuses or the keys) is drawn only as wide as the room
  left after the menus: the bonuses' names, else their letters, else the totals alone; the keys'
  hint shortened or dropped.
- **`--menu-capture DIR FRAME W H`** (developers): with a movie, starts the menu in a W x H window
  (sound off), and from FRAME saves the bar and every section as BMPs in DIR. The tests never use it.

## A crash's last words (2026-12-04)

Two Windows full runs (6 tests at once) each had one test end in a SegFault, a different test each
time (`game_tester_vs_race`, then `game_ending_runs_to_credits`); neither repeated alone, 12-16
times under load, nor 96 times on Linux. `port/platform/crash.c` (installed first thing in
`main`) now prints, on a fault, `FATAL (frame N): crash CODE at program+OFFSET (thread T)`, the
address read or written, and the program offsets found on the faulting thread's stack (Windows:
`SetUnhandledExceptionFilter`; Linux: `sigaction` with glibc's `backtrace`). The tests' FAIL
pattern already matches FATAL, so the next such run leaves the place in its log
(`addr2line -e tg3000.exe OFFSET` names the line). It changes nothing else.
- **Found (the same day):** the next full run's fault printed `crash C0000005 at
  ...\nvwgf2umx.dll+0x80e926` at frame 0: inside NVIDIA's Direct3D driver, while starting, not in
  the port. With the dummy video driver SDL still created its default (GPU) renderer; six runs
  starting the driver at once crashed in it now and then. Tests and headless runs
  (`TG3000_HEADLESS`, the dummy driver) now ask for SDL's `software` renderer: no GPU driver is
  loaded. Every test reads the game's own picture, which is drawn by the port before SDL, so no
  hash changes; a player's window still gets SDL's default renderer.

at once on Linux. Its log was overwritten by the reruns; not reproduced yet. Two more sightings
(2026-12-04, Windows, code without `--race-60`): `game_star_race_KAJAM` (SegFault in a full run, 6
tests at once; passed 3 times alone), and a track-46 run from `wram_track46.bin` with 12 runs at once
(exit 139 before any output; passed alone).

## Experimental: 60 pictures a second in the race (`--race-60`, 2026-12-03)

The owner's next QoL to measure ("The first QoL", above): an unlocked frame rate. Built as an
**experimental, opt-in** switch, **off by default**: `--race-60`, `[game] race_60=false` in
`tg3000.ini` (applied at the next start, like `race_refreshes`; the in-game menu has no control
for it and, by its code, keeps the value when it rewrites the file: it saves a whole copy of the
file's settings), recorded in the `--debug-report` header
(`# settings: ... race_60=` and `--race-60` in the replay options). With it off nothing changes:
every existing test passes with the same hashes.

**Pass rule, set before any measurement:** a run at one refresh a step passes if, at every game
second of the race (the game time the cars have moved by, `$1E9E` summed), the player's speed
(`$0212/$0214`), track position (`$0225/$0227`) and the race clock (`$5A-$5C`) are within 0.5% of
the same movie's run at 2 refreshes a step (the default). Anything counted per step instead of
scaled by `$1E9E` shows as about 2x and is reported, not patched: the port never changes the
game's logic to pass.

- **What it does (frame.c):**
  - The one-player race: the loop's wait takes 1 refresh (`race_wait_refreshes`), and so does the
    step after a pause (`platform_frame_overrun`). The game counts `$1E9E` = 1 and moves everything
    by one frame a step: 60 steps, 60 pictures a second. `--race-refreshes` is ignored while it is
    on (and 1 stays refused there: the `port_race_refreshes_refuses_1` test is unchanged).
  - **The HUD.** nmi_race_full draws the HUD only when its transfer budget is whole, i.e. on a
    refresh that took no frame. With one refresh a step every refresh takes one, so the HUD would
    never be redrawn, and race_hud_digits (run by the body only once the last HUD was drawn,
    `$00B8` bit 2) would stop too, with the minimap dot and the messages' timers it runs. Chosen:
    right after a frame-taking `$83CE` NMI, the port runs the part of the game's NMI that a
    refresh taking no frame would have run: `$00B8` bit 2 cleared and, if it was set, the game's
    own `race_hud_draw` (`race_60_hud`). No transfer budget and no hardware are modelled: the
    words and strips go to the native drawing exactly as the game's NMI sends them (the
    recogniser's order, 52 words then the two strips, holds; no stop on any movie). Rejected:
    the native drawing reading the HUD from game memory every refresh (a second HUD path that
    would retype race_hud_draw's tables, and race_hud_digits would still stop). Differences from
    the console, listed: the HUD is drawn after the clock's tick of that NMI instead of in a later
    one, and it is drawn once a step, i.e. 60 times a second instead of 30 (20 at 3 refreshes).
  - **The split race (mode 1: 1 PLAYER SPLIT, two players):** a step cannot take fewer than one
    refresh a view (each NMI takes one view: "The split screen drawn"), so `--race-60` there is
    `--split-smooth`'s pacing (one refresh a view, one more after every fourth view for the HUD;
    `$1E9E` 2 or 3). The one difference: the loop's first wait, which the pacing still gives N
    (step 1), takes 1. About 60 pictures a second, the halves alternating.
  - **The VS race:** unchanged. `race_wait_refreshes` never paced it: its loop already runs one
    refresh a step in the port (traced on vs_menu.txt: `$1E9E` = 1 at 4850 of 4851 steps; its NMI
    draws its HUD in the frame-taking NMI when $800 of its budget is left), identical with or
    without `--race-60`.
- **Test only: `--race-trace`** prints a line at every loop step's rest (platform_frame_overrun):
  the game time (1 + every count kept before), the NMIs counted, the port frame, the clock, the
  two players' records ($0200, $02B3: speed, position, sideways 32-bit, side speed) and the 20
  cars' progress
  (`$FAB5/$FAB7/$FAD3` + n*$35). Compared by a local script at equal game times (the test run
  interpolated between its steps where its counts differ), the player's distance unwrapped at the
  lap.
- **Measured** (1 = `--race-60`, 3 = `--race-refreshes 3`, each against 2; local movies):
  - **The metric, against the rule's wording:** the raw track position `$0225/$0227` wraps at the
    lap line (one run crossing it a step before the other reads as 5.7% at second 14), and from
    the trace's start it includes the 16256 units covered before the grid, which would shrink every
    percentage. So the distance is unwrapped at the lap and measured **from the grid** (the first
    step with the race clock running). The speed is compared where it is above 100000.
  - **Straight line, X held** (pause_hold.txt and the track census' hold_x.txt on tracks 0, 5,
    12, 22, 33 and 46; the same numbers on all seven to second 18, before any contact with a car):

    | game second | speed 1 vs 2 | distance from the grid, 2 / 1 | 1 vs 2 | speed 3 vs 2 | distance 3 | 3 vs 2 |
    |---|---|---|---|---|---|---|
    | 5-7 (grid, revving) | 1.28% | 0 / 0 | - | 1.28% | 0 | - |
    | 10 (the start) | 8.15% | - | - | 16.1% | - | - |
    | 11 | 1.83% | 608 / 570 | 6.3% | 3.55% | 668 | 9.9% |
    | 12 | 1.43% | 1864 / 1794 | 3.76% | 3.78% | 1991 | 6.81% |
    | 14 | 0.57% | 7571 / 7435 | 1.80% | 1.12% | 7819 | 3.28% |
    | 16 | 0.23% | 16223 / 16054 | 1.04% | 0.46% | 16529 | 1.89% |
    | 18 | 0.17% | 26173 / 25979 | 0.74% | 0.34% | 26523 | 1.34% |
    | 20 | 0.11-0.14% | about 37000, 200-220 behind | 0.55-0.58% | 0.21-0.30% | 370-390 ahead | 1.0% |

    (Second 20 on the five tracks without contact by then; on pause_hold and track 0 a gear change
    or a car comes at second 20, speed 1.73%.) The clock: identical at equal NMI counts (0.00% at
    every second; at 3 refreshes its 3-NMI rhythm is sampled one NMI apart). The gap is made at
    the grid and the start: the rev on the grid ends one increment apart (speed `$9BFFF` at 2
    refreshes, `$99FFF` at 3, `$9DFFF` at 1: an add, then a clamp, once a step) and the launch's
    first second follows. At one refresh the car is then about 140-210 units behind the default
    (about two frames of travel at that speed), the gap growing slowly (its speed 0.1-0.2% lower);
    at three, 250-400 units ahead. **Verdict against the rule: fails** (distance 1.0-3.8% from the
    grid in seconds 12-16 and above 0.5% to second 20, speed above 0.5% in the start's seconds 5-14).
    The accepted 3-refresh setting fails the same rule by about twice as much on the same runs.
  - **Steering taps.** Four 10-frame taps (L, R, L, R) at game seconds 14-19 on tracks 5, 22, 33
    and 46 (the same numbers on all four, no contact): the side speed a tap builds (`+$21`) peaks
    at 43 / 34 / 53 / 35 at one refresh, 45 / 38 / 52 / 44 at two, 53 / 41 / 50 / 61 at three
    (0-20% lower at one, up to 40% higher at three). The car only moves sideways once that speed
    passes a speed-dependent threshold, so the move (`+$04/+$06`, sideways units) is very
    sensitive to it: the first left tap -22348 at one refresh, -53796 at two, -297708 at three;
    the second left tap -53890 / -53990 / -48726; both right taps 0 at one and two, +136000 to
    +191000 at three. So a tap is not the same at any two counts, and one refresh is no worse here
    than three. Why the peak depends on the count (a guess, not tested: the side speed gets count
    x `$18` or `$FFE8` x a side factor a step, of which only the product's high word is kept, so
    the rounding differs by count) is left open. In steer_hold.txt (pause_hold without its pause,
    20-step taps every 200 steps) the first tap falls in the launch second, where the speeds
    differ by 8-16%, so its numbers (13 / 4 / 2 left, 2 / 7 / 15 right in `+$06`) are confounded.
  - **After a contact** (a car, the verge) every run diverges, at 3 refreshes as at 1: race_win.txt
    median distance difference 6.8% at 1 and 7.7% at 3; steer_hold 43% at 1 and 18% at 3 (its
    60-pictures car stays further left, down to the clamp -640, after the launch-confounded first
    tap); the track census after second 20 likewise. Those runs measure
    collisions, not the pacing.
  - **Per step, about 2x:** the HUD (60 draws a second against 30; measured: the HUD rows change in
    60 of 60 refreshes against 30); by the code, the flashing message strip's accumulator
    (`$7E:4E4E` += `$4E4D` at each HUD draw), so the strip flashes twice as fast (not measured);
    the grid's rev clamp above. Already listed per step ("Race pacing"): the automatic gear index
    and the nitro shake's random draws (shared with the computer cars' route choice). The other
    cars: their total distance within 0.1-0.8% of the default at the end of each run (the
    3-refresh setting 0.4-0.6%), single cars up to a few percent (their route choices differ).
  - **The split race:** split_hold.txt (X held, no steering): player 2 (the computer) within
    0.07% (median) of the default; player 1 diverges after contacts, at 3 refreshes too.
- **Traps:** every movie-based test but the bench hand-overs and refresh replays (122: the gate movies, the testers' sessions, the 12 star races,
  the 47 tracks' census, autopilot_60k and race1.txt to 60000, the ending to 26200, two_race,
  race_debug_m1) rerun with `--race-60` to its last frame: no stop
  (no FATAL, no unported, every run at its last frame, exit 0). Also with `--race-60`, no stop:
  race_lost.txt to 60000 (several races and the championship lost), the local race_lost.txt to
  40000, ending_hard.txt to 30000 (back at the options), steer_hold.txt to 16000. No branch the decomp
  marks "never run" stopped any of these runs (such a branch traps or stops with a message).
- **Not checked:** the bench (the console never ran a count of 1 after step 1, so there is no
  original to compare with); input feel by hand; a whole championship; the nitro and items in a
  run.
- **Tests:** `game_race_60_picture` (pause_hold, frame 8730, the HUD), `game_race_60_after_pause`
  (frame 9190, the step after the pause), `game_race_60_split_runs` (split_hold to 8200); pictures
  pinned, no stop; local movies (skipped where absent).
- **Kept experimental and off:** it fails the pass rule (1-4% in distance in the seconds after
  the start, steering taps different), as the accepted 3-refresh setting does by about twice as
  much; its differences are the game's own logic meeting a count it never had on the console, and
  the port does not change that logic.

## Internal resolution: the race's road at more lines (QoL, 2026-12-04)

**What was measured first** (one curve frame, shop_lvl5 frame 5000, every row's `race_row_scroll`
for both layers, the window, the band): from the first band down, the road picture's line goes
up by 0 to 4 a row (never back), BG1's horizontal scroll changes by -3 to +3 a row, the windows
stay put but at one row, and the bands (the stripes' colours) change on given rows. So the rows
continue one another: near the car the game shows one road-picture line in four.

**How it is drawn** (`race_screen_draw_hd`, the player's window only): the 256x224 picture is drawn
exactly as before (every test reads it); its pass records, per row, the road rows' scrolls,
window and band, and per pixel whether it is plain road (no HUD, no object over it). The larger
picture (256k x 224k, k = `[game] internal_scale` or `--internal-scale`, at most the window's whole
scale) takes, at sub-row s of row y, BG1's and BG2's scroll between rows y and y + 1: the
horizontal in 1/k pixels (the shortest way round the 1024-pixel map), the picture line as
`line(y) + (line(y+1) - line(y)) * s / k`; each column X reads the road at `(X + H) / k`. Rows that
do not continue one another (not both road rows, a window change, the line going back or more
than 8) keep row y. Everything else (the sky and horizon rows, the HUD, the objects, the windows'
edges, the bands) is the 256x224 picture's pixel, repeated. The road's colours go through the
same brightness rule. Sub-row 0 and sub-column 0 are the game's own row and column, so the
larger picture holds the 256x224 one exactly at every (k x, k y).
- **Tests:** `--hd-check K` draws every one-player race picture again at K and counts the
  pixels at (K x, K y) that differ: `game_race_hd_check_4` (pause_hold) and `_8` (shop_lvl5), 300
  race frames each, 0 pixels (also checked at 2x).
- **Cost** (3 runs at once, Windows): about 5 ms a picture at 4x, about 18 ms at 8x (to be made
  faster: the road pixel is looked up through the same per-pixel path as the 256x224 picture).
- **The split race** (1 PLAYER SPLIT, two players): each row also records its view (the top's or
  the bottom's), whose scrolls, bands and backdrop it takes; rows of different views are never
  joined, and the divider's rows are no road rows. `game_race_hd_check_split_4` (split_hold), and
  two_race.txt to 16000 at 4x: 0 pixels.
- **The VS race** (four views): per row, BG1's road left of column 120 and BG2's right of 136, each
  with its own line, bands (`race_vs_bands_read`, per pair) and road start; a half joins rows only
  where both are its road rows. `game_race_hd_check_vs_4` (vs_menu), and results_6520's VS race at
  8x: 0 pixels.
- **Not yet:** the Mode 7 screens (title, intro, ticker; a helper is on them), the stripes' rows
  (the band changes stay on the game's rows). The menu: Video > Internal resolution.

## Cheats in the menu, and why no save states (2026-12-04)

**Cheats** (`port/platform/cheats.c`, the menu's Cheats section): the game's own switches, the ones
its secret codes set (`$03E2` bit 2: Select in a race opens `race_debug_select`; bit 0: failing to
qualify never ends the championship), kept set at each `overlay_sync` while chosen (the game clears
`$03E2` when a new game starts), and money added to both players in the game's decimal form (at most
99,999,999). Only at the menu's sync point, between two refreshes, with the game waiting; never in
tests or replays (the menu does not run there). Session only; each use is a `# menu:` line in a
debug report, and a replay of such a session will not match (the replay has no cheats). (The
shop unlock, below, is the exception: a setting, applied where the game splits, in tests too.)

**Save states / rewind: not like an emulator's.** In the port the game is C code running on the
CPU: in the middle of a frame its state is in the C call stack (its own thread's), which cannot be
saved and restored portably. A save could only be taken where the game's code is at a known resume
point with nothing on its stack, which the decomp does not have yet. Not done; noted for later.

## The shop unlock cheat (2026-12-04)

**The request:** the shop offering every part and upgrade from the start, the ones it only adds
as the championship goes on; bought at their normal prices, the player's progress unchanged.

**Cartridges (added at the merge):** the shop's split is found by comparing `$1D9A` through
`code_us(0x80, ...)`, as the port's other code-address compares. The totals read the start counts
`$83:85B1` and `$85:D501-$85:D620` at their USA addresses, as the decomp does, so the cheat stays
off on the Japanese cartridge (its shop is not checked) and on Europe needs those bytes to be the
USA's where the map puts them (`rom_release_same_or_off`; noted once on stderr otherwise).

**How the shop decides (decomp, `src/shop.c`, `src/menus.c`, `src/boot.c`):**
- **One count byte per list, `$036E + list`** (list 0 Paintshop, 1-5 Engine, Tires, Gearbox,
  Armor, Boost, 6-10 Jump, Attractor, Warp, Infra-red, 'P'). `shop_list_label` ($80:B2F2) shows a
  list while its byte is not 0 and makes the first 0 one EXIT (D+$F0); `shop_item_down` ($80:8FA1)
  leaves a list past row count - 1; `shop_level_marks` ($80:9E49) draws that many marks. Nothing
  else in the decomp reads these bytes. Not money, not `$0444` directly, not the level bytes
  `$0393-$039C` (those are what is owned: `shop_buy_part`/`shop_buy_upgrade` write row | $80,
  or row + 1 | $80, and `shop_screen_close` clears bit 7).
- **Who writes them:** `results_init` ($84:A4ED) copies `$83:85AB` to `$0368-$037D` (the counts
  7, 4, 4, 4, 4, 4, then 0); `result_tally` ($84:A34B, from `championship` before each
  `shop_screen`, and `top_tallies` $80:8A9B for a password's earlier tracks) adds 1 to list
  `$85:D590[offset + $036C]` when the difficulty's results byte for track `$0444` is set
  (`$85:D501`, `$D530`, `$D55F` by `$03DC` bits 8-9; offsets 0, `$1C`, `$44`); `result_slot_step`
  ($84:A31B, after the shop) moves `$036C` on by 4. The track order is `track_next`'s ($84:A41B,
  `$8A:CAC4`, `$CADE`, `$CB01`, to `$FF`).
- **What a whole championship reaches** (walked from the ROM): easy 5 5 5 5 5 1 1 0 0 0 (lists
  1-10), medium 6 6 5 5 5 1 1 1 0 0, hard 6 6 6 6 6 1 1 1 1 0. List 10 ('P') opens on none:
  its entry is the hard table's 15th, which has 14 openings (`shop_buy_list10` is never run).
  The counts are also in the block `save_data_seal` ($80:8199) sums and copies to `$7E:FA3B`.

**The cheat (`port/platform/cheats.c`):** at `platform_task_split` (frame.c), when the split
is the shop's (`split_screen_setup` left task 2's return `$8C21` at `$1D9A`; the championship
screen's is `$E5F9`, the ticker's `$BF0E`/`$BEBD`) and `[cheats] shop_unlock` is on, lists 1-10's
bytes `$036F-$0378` become the largest of the three difficulties' totals (6 6 6 6 6 1 1 1 1 0;
never below the game's own), the real ones kept in cheats.c; at the join (`task_cleanup_split`:
both shop tasks ended, or a quit or a load ending task 2) the real ones are written back (only if
the bytes are still the ones given, a check). Why this is exactly the shop and nothing else:
`result_tally` runs before the split and `result_slot_step` after the join, no
`save_data_seal` runs between them, and nothing outside the shop reads the bytes; so the track
(`$0444`), the results slot (`$036C`), the difficulty, the password (`password_pack` holds
`$03DC`, `$0444`, `$0392-$039C`, the money) and the championship's order are never touched. The
totals are read from the ROM's tables (the walk above, read only), not computed by running the
game's routines on its memory. The hardest difficulty's totals on every difficulty: "the whole
shop" is every item the game ever sells; on easy and medium that includes lists the
difficulty itself never opens (easy: Warp and Infra-red, the sixth item of lists 1-5), with
their normal prices and their own code (the same rows the hard championship uses).
- **Save states** (phase 1.5 saves on the two-task screens too): cheats.c is a saved module
  (`savestate_pe.ld`, `savestate_elf.ld`; the trace switch `PORT_UNSAVED`), so a state taken in
  the shop holds the raised counts and, with them, the real ones and the raised flag; at that
  shop's join (after a load too) the real ones come back. A load on a two-task screen ends task 2
  first (`task_cleanup_split`: this shop's real counts back), then the state's memory and the
  cheat's bytes are written over them. Whether the cheat is on is a setting (not saved): a state
  taken in a raised shop keeps its raised lists until that shop ends even with the cheat off.
- **On and off:** `[cheats] shop_unlock=false` in tg3000.ini (default), `--cheat-shop-unlock`,
  the menu's Cheats section (one row; it writes the setting in effect and the file). Read at the
  split only: a change in the menu takes effect at the next shop, so a list never disappears under
  the cursor. The debug report's header has a `# cheats: shop_unlock=` line and the option in its
  replay options; a change in the menu is a `# menu:` line. `--cheat-trace` (tests) prints each
  shop's counts and the progress bytes at the split and at the join.
- **Tests:** `notes/movies/shop_unlock_buy.txt` (local): shop_lvl5.txt (medium) to its second
  shop (MERAK's second track, 170,000 won), Down held to EXIT in the first shop (past lists
  6-9), then Jump bought. `game_cheat_shop_unlock_buy`: counts 4 4 4 4 4 0 0 0 0 0 -> 6 6 6 6 6
  1 1 1 1 0 at frame 9220; at the join (11733) the counts, the track 1, the slot 0 and the mode
  `$0110` as before, money 170,000 -> 11,000 (Jump's 159,000), `$0398` = 1; the race then runs.
  The first race, run with the cheat, pays the same 170,000 at the same frame as without it.
  Pictures (`game_picture_shop_unlock_lists`, `_bought`, `_exit`), the off run's lists and
  picture (`game_cheat_shop_unlock_off`, the same hash with or without the trace),
  `game_cheat_shop_unlock_hard` (shop_buy_jump: KRAZ on hard, where the game's own counts are
  already 6 6 6 6 6 1 1 1 1 0: nothing changes, the picture is the existing test's), and three
  `--state-test` runs (loaded inside the shop; saved in the first race, loaded after the second
  shop; saved inside the raised shop, loaded in the race after it, the counts given back again). Also walked by hand (not a test): every item of lists 1-9 opened in that shop (each
  list's sixth item included), no stop; Infra-red bought there instead (160,000, `$039C` = 1)
  and its race (MERAK's second, medium) run about 3,200 frames, no stop. The whole game memory after
  the first shop (port 1500, the cheat's run against shop_lvl5.txt's) is the same in `$0366-$045A`
  and in the sealed copy `$7E:FA3B-$FAB4`; what differs is the shop's own scratch (its D page
  `$0148-$01F0`, the object buffers `$0900`/`$0D00`, `$1B24-$1B36`, `$0642`), the movies' first
  shop leaving from EXIT at row 10 instead of row 6.
- **Not checked:** the races with the items a difficulty never sells beyond that one (Warp on
  easy, Attractor and Jump in the first system's other tracks); their code is the hard
  championship's. The addresses (`$8C21`, the tables) are the USA cartridge's.

## The cartridge picked at the first start (2026-12-04)

A player's start (no `--frames`, no `--movie`, not headless, no path given) that finds no
cartridge at `input/TG3000.sfc` or `TG3000.sfc` tries `[game] rom` from `tg3000.ini`, then asks:
a message, then SDL's open-file window (`SDL_ShowOpenFileDialog`, filters .sfc/.smc). The file is
checked as always (`rom_load`, SHA-1), and only a good one is remembered (`[game] rom`). Tests and
replays never ask (they skip with 77 as before). Checked: a copy of the program alone in a folder
with `rom=` pointing at the cartridge starts the game; the window itself needs a person's click.

## The CARS bonus (70000), settled from the code (2026-12-04)

`race_cars_frame` ($81:E812) copies each car's position `$FAB5/$FAB7` to `$FAC1/$FAC3` (and its side
`$FABB` to `$FAD5`) before the car moves: `$FAC1` is where the car was when the frame began.
`car_contacts_chain` pairs each car x with the cars y less than $60 ahead now; `car_pair_contact`
needs them side by side within $40 and then looks at the frame's start: already less than $60
apart then (alongside, rubbing) x is only pushed beside y; more than that (x closed up on y this
frame) the two swap speeds, x drops behind y, and x alone loses bit 2 (unless its `+$44` bit 2).
So a human car loses CARS only by running into the back of a car ahead; being run into from
behind (it even takes the other car's speed) or rubbing side by side costs nothing. The common
description ("no collision with another car") is the simple form. Seen: shop_lvl5 frame 4009, the
player's car closing on the back of a blue car (--bonus-trace's change line, --shots). The owner's
clean race (first, no hit, on the road, nitro at the line) paid A, C, D and E and not the 50000:
no code sets that bit.

- **Not yet:** the split and VS races, the stripes' rows (the band changes stay on the game's
  rows). The menu: Video > Internal resolution.

**The Mode 7 screens (2026-12-04): the title, the intro's zoom, the ticker.** Measured first (the
views each picture took, logged per picture over title_22fe.txt to port frame 33000 and
race_win.txt to 12400): none of the three changes its view along the picture's lines. The title
takes one matrix and its scroll tables are checked uniform (any other stops); the intro one scale
and centre; the ticker one view per half. The only per-line thing is the line's start, its
products rounded down to 1/4 pixel. What moves is from picture to picture: the title is the
identity until a launch turns it (239, 92, -92, 239: 812 pictures from port frame 20970 in
title_22fe), the intro's scale is 10239 (1/40) in its window phases and shrinks to 256 (1370
pictures), the ticker is the identity in the pass and turns in the zoom-in (-237, -98, 98, -237:
524 pictures in race_win, 1252 in title_22fe). On an identity view the larger picture is the
repeated one (nothing to gain); on a turned or scaled one it is the picture at more points.
- **How** (`title_screen_draw_hd`, `intro_screen_draw_hd`, `ticker_screen_draw_hd`; the
  256x224 drawing unchanged, its pass also keeps, beside it, the view, the colours, the
  brightness and two per-pixel layers): output pixel (X, Y) at k is the map at screen position
  (X / k, Y / k), in 1/(256 k) pixels. Title and ticker: the line's start taken between lines y
  and y + 1 (`start(y) (k - s) + start(y + 1) s`, the same view, so they always continue one
  another), plus A (or C) per column of the larger picture; intro: `128 + scale (X - cx k) /
  (256 k)` and `112 + scale (Y - cy k) / (256 k)`, the same 0..1023 test. Positions are stepped
  (quotient and remainder), no division per pixel. Where the map's pixel is see-through, what is
  under the picture on that game pixel: the sky's line colour or a priority-0 sprite (title; also
  where the picture hid it), the backdrop (intro), the backdrop or a priority-0 object (ticker).
  Repeated from the 256x224 picture: sprites and objects in front of the picture, the intro's
  windows' masked pixels (decided per game column), the stars, the text, the title's horizon
  (Mode 2), the ticker's black lines and an unlit half. Brightness: screen_apply_brightness's rule
  (`screen_brightness_px`), each half of the ticker its own. Sub-row 0 and sub-column 0 are the
  game's arithmetic exactly (k times the same sum, divided by 256 k).
- **Tests:** `--hd-check K` checks the four screens (each its own count): `game_title_hd_check_4`
  (title_22fe, 2600 title pictures, the launches included; it also checks that run's ticker and
  race pictures), `game_intro_hd_check_8` (race_win to 1800, 1400 intro pictures),
  `game_ticker_hd_check_8` (race_win to 12400, 600 ticker pictures, the zoom-in included): 0
  pixels each (also run at 2x and 4x over the same movies). The check prints the time the larger
  pictures took (`hd check time:`).
- **Cost** (the averages `--hd-check` prints, one run of this port at a time, Windows, other
  programs busy beside it): at 4x the title about 4.3 ms a picture, the intro 2.7 ms, the ticker
  3.4 ms (9.6 ms in a second run: the machine's noise); at 8x the title 13.7 ms, the intro 12.1 ms,
  the ticker 20.6 ms (the race in the same runs: 3.7 ms and 19.1 ms). The colours are taken at
  the picture's brightness once a picture, not per pixel.
- **The Japanese release (Planet's Champ TG 3000) agrees** (the DSP-4 decomp session, 2026-12-04,
  static evidence from a USA->JP map of every executed USA instruction, JP not yet difftested):
  the prize table is the same 20 bytes at `$84:A2DB`; `prize_money_award`, `car_lap_check`,
  `car_pair_contact` and `race_wrapper_tail` are the same instructions (only ROM operands moved);
  `race_state_reset` still starts the word at `$001C`; a byte scan of the JP ROM for stores to `$7C`,
  `$027C`, `$032F`, `$03AB`, `$03DA` finds only USA-identical code, data, and one STZ that clears.
  Bonus B is dead in both releases.

(Later the same day: done for one session by copying that stack in place, at one known point, the
top of a refresh; see "Save states (in-session)" below. Rewind is still not done.)

## Save states (in-session) (2026-12-04)

**The question:** can the port save and load states with no emulation, by snapshotting its own C
program? **Yes, inside one session** (phase 1, built): F5 saves, F9 loads, one slot in memory.
Nothing of the SNES is modelled: what is copied is the port's process memory that holds the game.

**What a state is** (`port/platform/savestate.c`, `savestate.h`):
- **The game-state modules' globals.** The linker gathers their `.data` and `.bss` in two sections
  of their own, `.tgdata` and `.tgbss` (`port/platform/savestate_pe.ld` for Windows,
  `savestate_elf.ld` for Linux; added to the default script with `INSERT`, chosen by object file:
  `tools/savestate.cmake`). Saved: the decomp's library (the decomp unchanged: only where the
  linker puts its data), `port/screens`, `port/sound`, `port/video` but `present_filter.c`, and in
  `port/platform` `frame.c` (`g_ram`, the frame count, the movie's place, the NMI's state ...),
  `sound_sets.c`, `video_events.c`, `bonus_helper.c`, `cheats.c` (the shop unlock's kept counts,
  since 2026-12-04), `ignored.c`. Not saved: SDL, Dear ImGui, the
  C library, the menu, the settings, the input (controller handles), the debug report, `main.c`,
  `rom.c`, `crash.c`, `game_codes.c`, `present_filter.c`, `savestate.c`. Inside a saved
  module, `PORT_UNSAVED` (a section of its own, outside the two) keeps what a load must not touch:
  `frame.c`'s renderer and textures, the internal resolution's buffer, the pacing's deadline, the
  pacing settings (`--race-refreshes`, `--race-60`, `--split-smooth`), `--fast`, `--hd-check`;
  `mixer.c`'s audio device stream, `--sound-wav` file and its counters. Checked on the link map
  (Windows): `.tgdata` 4.5 KB and `.tgbss` 3.0 MB, only the listed objects in them (the decomp's 25
  KB, the screens' picture buffers, `g_ram`, the mixer's echo line ...), and of those objects
  only the `PORT_UNSAVED` variables outside. At start `savestate_init` checks that `g_ram` is in
  them, else save states stay off.
- **The rule for new code:** `port/screens/*` and `port/sound/*` are saved by wildcard, so a new
  file there is saved; anywhere else (`port/video`, `port/platform`) a new file is not saved unless
  both scripts list it (so a GPU renderer's `port/video/gpu_present.c` stays out on its own; a new
  game-state module there must be added). A new variable in a saved module (frame.c above all) that holds
  an SDL or GPU handle (device, texture, shader, render state), a presentation buffer, a setting or
  anything the pacing or the window owns must be `PORT_UNSAVED`, or a load brings back a stale handle.
- **The state heap**: an 8 MB arena in `savestate.c` (first fit), for the blocks the saved modules
  free and allocate again while playing: the sound sets' songs, instruments and samples
  (`sound_sets.c`, `convert_audio.c`) and the VS panels' arrangement (`assets.c`). Saved up to its
  last block, so a load brings back the blocks at the same addresses with the pointers to them.
  The port's other heap blocks are allocated once at start and never freed while playing (the
  assets `assets_init` unpacks, the ROM, a movie, the replays), so saved pointers to them stay good.
- **The stack.** The game's code runs on the main thread, called from `port_run`; the save point is
  the top of `refresh` (`state_point`, frame.c), where every frame wait of the game arrives
  (`platform_wait_vblank`, the race pacing's extra refreshes, `platform_view_flagged`,
  `platform_frame_overrun`). `savestate_save` does `__builtin_setjmp`, then copies the stack from
  its callee's frame up to `port_run`'s frame (`__builtin_frame_address(0)`, recorded by
  `savestate_init`). `savestate_load` moves the stack pointer 16 KB below the saved stack's lowest
  address (`alloca`), writes the stack, the globals and the heap back and `__builtin_longjmp`s:
  `savestate_save` returns a second time (1), in the saved refresh, which goes on. GCC saves every
  callee-saved register (on Windows also xmm6-xmm15) in the frame of the function that holds
  `__builtin_setjmp` (seen in its code), so they come back with the stack. The C library's
  `setjmp`/`longjmp` (`g_quit_jmp`, which on MinGW unwinds through the frames) work through the
  restored frames. Same process, same thread, same addresses: a state is good for that session
  only.
- **Taken where:** F5/F9 only set a request (`poll_events`); the next refresh's top takes it. The
  window's title says "state saved (F5)" / "state loaded (F9)" for about two seconds; stdout
  prints it with the state's size; a debug report gets a `# menu:` line.
- **Size** (Windows, measured): 3,028,736 bytes of globals, 127-203 KB of the state heap (a sound
  set's songs and samples), about 2 KB of stack: about 3.2 MB a state, copied each way with memcpy.

**Proven first on its own** (a small program at -O0, -O2 without frame pointer and -O3: a save
deep in recursive calls, a load from another depth, a C library `longjmp` across the restored
frames afterwards), then in the port.

**Two-task screens (the championship, the shop, the ticker after a race):** task 2 is its own SDL thread (another stack), not
saved: F5 is refused there ("no save on this screen (two tasks)"); F9 there first ends task 2 (a
saved state never has one) and loads. To save there later: run task 2 on a stack the port owns,
saved with the state (a context made once). (Done in phase 1.5, below: these screens save now.)

**Tests** (`--state-test SAVE LOAD`, test only): save at the top of refresh SAVE, load at the top
of LOAD; the refreshes SAVE..LOAD-1 then run again with the movie's same buttons and each one's
picture, game memory, sound message and mixer output (`--sound-wav` makes the mixer render) must be
the first run's; `state test: PASS` or `FAIL` with the first frame that differs. The test's records
live in `savestate.c`, which a load leaves alone. ctest (local movies, exit 77 without them or
without save states): `game_state_test_race` (pause_hold, 8500 -> 8800, a race),
`game_state_test_race_to_race` (shop_lvl5, 8000 -> 11800: the first race's end, the ticker, the
results, the pre-race screen, the shop, the next race's start: the sound sets, the assets and the
decomp's state change in between), `game_state_test_load_in_shop` (shop_lvl5, 1150 -> 1300: a load
on the shop's screen, task 2 ended first). All pass. Also run once (temporary scripted requests,
not kept): save, load, load again from the same slot, save again after the load, load: the picture
at a later frame was the same on all four passes. **The test can fail** (temporary builds, not
kept): without `port/sound` in the sections, 300 of 300 frames differ (sound); without the decomp's
library, 4 of 1050 frames over a race's end differ (game memory); without the heap written back,
FATAL "a song uses a command the game's songs never use" at the next sound set. Without
`port/screens` the windows still pass: the screens' state is rebuilt from game memory and the
NMI's notes every frame there (they stay saved all the same).

**Limits of phase 1** (phase 1.5 below lifts the slot, the two-task screens, the keys and the
notice): one slot, in memory, lost on quit; none on the two-task screens; the menu
(overlay.cpp, not changed here) does not reserve F5/F9 in its key capture and has no entry or
on-screen message for them (the window's title is not seen in fullscreen); a session with loads
cannot be replayed from its debug report; the audio device keeps the few frames already queued.
Linux: `savestate_elf.ld` is written the same way but was **not built or run** here;
`tools/savestate.cmake` first links and runs a small program with the same kind of script and, if
that fails, builds the port without save states (F5 then says so, the state tests skip).
A system that enforces shadow stacks on the program (Intel CET; neither the MinGW nor the Linux
build asks for it) would stop a load: the restored return addresses are not the shadow stack's.

**Phase 2 (a save file kept across runs), not built then: what it would need, and its risks.**
(Built 2026-12-05 along these lines: "Save states, phase 2" below. Since then the game's code runs
on a stack of the port's own and a load no longer jumps into restored frames.)
- The **same binary**: a state is raw memory full of addresses (return addresses and saved frame
  pointers on the stack, function pointers in the game's and the port's tables, pointers to the
  ROM, the assets, the heap). The file must carry the build's identity (a hash of the executable)
  and be refused by any other build: every rebuild makes every file useless.
- The **same addresses**: no address randomisation for the image (Windows: link without
  dynamic base, `--disable-dynamicbase`; Linux: `-no-pie`), and the stack at a fixed address: the
  main thread's stack moves from run to run (randomised on both systems), so the game would have to
  run on a stack the port owns at a fixed address (a context switch onto a buffer in `.bss`; on
  Windows the thread's stack limits in the TEB must follow, for MinGW's unwinding `longjmp` and the
  stack probes; Windows fibers cannot choose their stack's address). The two-task screens' task 2
  likewise.
- Everything saved memory points to must be at the same address in the new run: `g_rom` (the ROM
  is read into `malloc`ed memory by main.c), the blocks `assets_init` unpacks, a movie's events:
  move them to fixed storage (or into the state heap, filled the same way at start).
- No format, no versioning: any change to a saved module's variables changes the layout; old files
  cannot be read, only refused. A real format (each variable named and written) would need a list of
  every variable of every module, which this design avoids.
- Risks: a file from another build or edited by hand is not a game state but code addresses: it
  crashes or, crafted, runs arbitrary code (save files would have to be trusted, never shared);
  turning off address randomisation weakens the program's protection against exploits in general;
  a check that misses one difference corrupts silently instead of stopping.
- **The European release agrees too** (same session, 2026-12-04; headerless SHA-1 777d8732...): the
  same prize table at `$84:A2DB`, start value `$001C`, the four writers byte-identical; no release's
  text says how a bonus is earned (the results lines are "SECRET BONUS A-E"). Recorded in the
  decomp's docs/DECISIONS.md (jp-1).

## Save states, phase 1.5 (2026-12-04)

Phase 1 (above) gave one slot, refused the two-task screens and spoke only through the window's
title. Phase 1.5, still in memory and for the session only:

- **Ten slots** (`SAVESTATE_SLOTS`, savestate.c): F5 saves to the current slot, F9 loads it, **F6 /
  F7** step to the previous / next slot (free keys: no default binding, nothing in input.c or the
  menu used them; the Controls panel refuses them as it refuses F1, F5, F9, F10, F12). Each slot
  keeps its label: the screen the last picture showed (frame.c's `screen_label`: Race, Shop,
  Championship, Ticker, Results, Pre-race, Title, Intro, Credits, Ending, VS race, Menu) and the
  **game time**, the session's refresh count when it was saved shown as h:mm:ss at the console's
  60.0988 refreshes a second (the time since the program started, menus included; not the
  race's clock). The slots, the current slot and the labels are savestate.c's, which a load does
  not touch. About 3.7 MB a used slot (3,565,472 bytes of globals, the 128 KB task-2 stack
  included, plus the state heap's 127-203 KB and a few KB of stack).
- **A notice on the picture** (`overlay_toast`, overlay.cpp): "Saved to slot N", "Loaded slot N",
  "Nothing in slot N", "Cannot save on this screen (save states are off in this build / out of
  memory)", "Slot N: Race, 0:12:34" for F6 / F7; at the top of the game's picture for two seconds,
  then half a second fading, over everything, drawn even with the bar hidden (fullscreen):
  overlay_frame no longer skips its frame while a notice lives. The window's title, stdout and the
  debug report's `# menu:` line stay as in phase 1. Never in tests (the menu does not run there).
- **The menu's Save states section** (between Controls and Bonus): the current slot (Left / Right),
  "Save to slot N" and "Load slot N" (each with what the slot holds), then the ten slots, each
  with its label, one click making it the current one. Choices are queued in overlay_frame and
  handed over in overlay_sync (`savestate_request(what, slot)`), taken at the next save point.
  With the game paused from the menu, the pause loop (`hold_while_paused`, at the top of the
  refresh, the game waiting as at the save point) takes a pending request itself; the picture of
  a state loaded there shows when the game resumes (the paused picture is the texture, which a
  load does not touch).
- **The two-task screens save** (the championship, the shop, the ticker): task 2 no longer runs on
  an SDL thread. It runs on the main thread, on a 128 KB stack that is a frame.c global (so in
  `.tgbss`, saved and written back with every state), switched with GCC's `__builtin_setjmp` /
  `__builtin_longjmp` (`port/platform/coroutine.c`): task 1's refresh gives task 2 its turn
  (`task2_turn`), task 2's `platform_wait_vblank` gives it back (`task2_yield`), the two contexts
  are frame.c globals too. The first entry onto the new stack is two instructions of inline
  assembly (x86-64, x86, AArch64; another processor stops the build with a message). On Windows
  the thread's stack limits in the TEB follow each switch, as a fiber switch does. Every
  function that switches is `noipa`: proven on a small program first (-O0, -O2, -O3 without frame
  pointer, -O3 with LTO: 400 switches with deep recursion on the second stack, its stack and
  context copied and written back mid-way, the same results; the C library's `longjmp` on the
  main stack afterwards), where -O2 without it hung (GCC's `-fipa-ra` let a caller keep a value
  in a register that the other context's code changed). Strict one-at-a-time hand-off as before,
  so nothing the game sees changed (all tests keep their hashes). Ending a split (join, quit, a
  load) only clears flags: nothing to join or free. The deepest use of the stack measured over
  shop_lvl5's five two-task screens: 863 bytes; 128 KB leaves room for a fault or port_fatal's
  message box there; 16 guard words at its bottom are checked after each turn.
- **A fault on task 2's stack**: Windows' search for a handler cannot walk from that stack back to
  the thread's start, so the unhandled-exception filter (crash.c's last words) is never called
  there (seen on the small program); a vectored handler now reports faults whose stack pointer is
  in the coroutine's stack (`coro_on_own_stack`), and only those. Seen in the port: the test below
  with the stack left out of the state crashes at the load, and the crash line is printed.
- **Also run once (not kept as tests):** saved in the ticker (shop_lvl5 8500), loaded at 9300 on
  another two-task screen: PASS, 800 refreshes; saved in the championship (1050, its picture
  checked: `drawn champ`), loaded at 1300 in the shop: PASS, 250 refreshes.
- **Tests:** the four state tests pass: the three of phase 1 (`game_state_test_load_in_shop` still
  prints "loading on a two-task screen: its second task ended") and **`game_state_test_save_in_shop`**
  (shop_lvl5: saved at 1300 on the shop's two-task screen, loaded at 9100 in the race after it;
  the 7800 refreshes 1300..9099 run again with the same picture, game memory and sound). **The test
  can fail:** with the stack marked `PORT_UNSAVED` (temporary build), the same run crashes at the
  load (task 2 resumed on a stack other tasks had written since); a save and load inside the same
  shop (1300 -> 1500) still passed that way, since a task waiting in the same loop leaves the same
  frames, which is why the test loads after other two-task screens ran.
- **With main's QoL and GPU work (merged the same day):** none of their state is in a save. The
  password vault, the track records, the speed units and the game names are `port/platform` files
  the linker scripts do not list; `gpu_present.c` (port/video) is not listed either; the mixer's
  player volumes (`g_music_gain`, `g_effects_gain`, mixer.c is saved by wildcard) are now
  `PORT_UNSAVED`, so F9 never brings back an old volume. The records: a load ends the timing of
  the race running (`track_records_note_load`): the race is taken again from the loaded state
  and timed only from a start line crossed after it, so no lap or race time made across a load
  becomes a record (a save-state retry is not a record).
- **Not checked:** the Linux build (`savestate_elf.ld` lists bonus_mod.c like the PE script; the
  coroutine's x86-64 code is the same, the TEB part is Windows only), a real key press of F5-F9 and
  a menu click (the menu's capture, `--menu-capture` with a temporary build that saved at three
  frames, shows the section and the notice), AArch64 and x86 builds.

## Reset (2026-12-05)

The owner asked for a way to start the game over from the menu (a console's reset button), without
quitting. **Game > Reset game > Yes, start over** (a sub-menu, so one stray click cannot reset).

- **How:** at the first refresh's save point (frame.c, `state_point`) savestate.c takes one more
  snapshot, quietly, into a hidden slot after the ten (`BOOT_SLOT`); Reset loads it like a slot,
  through the same request path (`SAVESTATE_RESET`, taken at the next save point, also while
  paused). It is the port's own program state at its first refresh, copied by the save states'
  code: nothing is emulated, and nothing new is copied (the same sections, heap and stack as a
  save state).
- **Not a slot:** no entry in the slot lists, no F6 / F7 step, no "slot N" notice; the notice says
  "Game reset" and `savestate_loaded_slot()` reads -1 after it. About 3.7 MB, once per session.
- **What stays:** what a load leaves (the settings, the controls, the ten slots, the menu,
  `PORT_UNSAVED`). **What goes:** the game's progress since the start (passwords keep it, as on
  the console), credits added with the cheat, a password being typed in (cancelled), the track
  records' run in progress (no record across a reset, as across a load). The session's refresh
  count goes back with the state, as with a load.
- **Without save states in the build** (`TG3000_SAVE_STATES=OFF`, or the linker check failing)
  the item is greyed out with a tip saying why. No relaunch of the program as a fallback: the
  option is on by default on both systems.
- **Tests:** `--reset-test FRAME` asks for the reset at refresh FRAME, then every refresh from the
  first to FRAME-1 must run again exactly as the first time (picture, game memory, sound), the
  check --state-test makes. `game_reset_test_intro` (no input, reset at 1200) and
  `game_reset_test_race` (shop_lvl5.txt, reset at 9000 in the second race; the movie replays from
  its start). By hand, a reset in the first race at 8x with `--gpu-road-check 8` also replayed
  exactly, the road shader checked against the CPU after the reset too.

## Save states, phase 2: the slots kept on disk (2026-12-05)

**The question:** can the ten slots survive quitting the program, soundly? A slot is raw memory
(the saved modules' globals, the state heap, the game's stack): it is full of addresses (return
addresses, frame pointers, pointers to the ROM, the assets, the heap, function pointers). A state
read back by another process is only good if every one of those addresses means the same thing
there. Nothing is emulated either way: a state is the port's own program memory.

**The options weighed:**
- **Relocation by scanning** (find the words that look like pointers and move them): rejected. A
  number that happens to look like an address would be changed, a pointer that does not look like
  one (an offset, a mangled C library `jmp_buf`) would not: it fails silently.
- **Replay** (a state = the buttons since the start, played again fast at load, with a hash of the
  game memory to check the end): sound, since the hash catches any drift, and it would even survive
  a rebuild. Rejected: a load costs time in proportion to the play time (the port runs about 300
  refreshes a second here with no pacing, `--fast`: an hour of play, 216,000 refreshes, would take
  12 minutes to load), and every influence
  outside the buttons (the menu's cheats, the mod, resets, loads, password typing, pacing settings)
  would have to be logged too; one missing makes the state unloadable.
- **The same addresses in every run (chosen)**: the program at a fixed place (no address
  randomisation for the program image), the game's stack in the program's own memory, everything
  the saved memory points to at a fixed place with the same contents, and a file refused unless
  all of that is checked equal. Then a state is the same bytes at the same addresses, as an
  in-session load is. Cost: turning off image randomisation weakens the program's protection
  against exploits; any rebuild makes every file unloadable (refused, not crashed).

**Evidence first, on a small program** (as phases 1 and 1.5): a "game" on a stack in the program's
`.bss`, waiting at deep points of a recursion (locals, pointers to its arena, string tables and a
function pointer live across the wait), its globals and stack written to a file by process A
and loaded by process B at another frame, which then must print the uninterrupted run's values.
Windows (MinGW, `--disable-dynamicbase`) and Linux (Ubuntu GCC 15.2, `-no-pie
-fno-stack-protector`), each -O0, -O2, -O3 without frame pointer, 8 save points each: 48 of 48
loads matched. **Found on the way:** (1) Ubuntu's GCC turns on `-fstack-protector-strong` by
default: the canary is random per process, so 5 of 8 loads aborted ("stack smashing detected")
wherever a protected frame was waiting; the saved code must be built without it. (2) Ubuntu's GCC
builds position-independent by default: the file was refused (addresses differ). (3) On Windows a
randomised image keeps its address until the next reboot, so two runs agree and the bug would
show only after a reboot: hence the image must not be randomised, and the addresses are checked.
(4) GCC's `__builtin_setjmp` buffer is not laid out the same on the two systems (seen: the
stack pointer is the third word on Windows, the fourth on Ubuntu's GCC), so the coroutine records
its stack pointer itself. (5) The coroutine's first entry left the caller's callee-saved registers in the new
stack's first frame: now cleared before the call.

**The design (built):**
- **Only the game's code runs on a stack of the port's own** (`coroutine.c`, 1 MB in the program's
  `.bss`, at a fixed address; 16 guard words at its bottom checked at every refresh). Each refresh
  the game asks for (`platform_wait_vblank`, `platform_view_flagged`, `platform_frame_overrun`) is a
  switch back to `port_run`'s loop on the thread's own stack, where the refresh runs
  (`state_point`, the pause, events, the NMI, task 2's turn, drawing, sound, pacing), then back. So
  the saved stack holds only the game's frames and the wait's (measured: 960 bytes in the shop);
  SDL, the GPU drivers, the menu and the C library's `longjmp` (quit, Esc, the frame limit) never
  run on it, and nothing of the thread's own stack is in a state. A save copies the game's stack
  from where it waits (`coro_ctx.sp`) to its top; a load writes it back while the game waits and
  returns, and the refresh goes on from the loaded state: no jump into restored frames any more
  (also in-session and for Reset). Task 2 is unchanged (its stack is a saved global; the refresh's
  side hands it its turn as before). The entry onto a new stack clears the callee-saved registers.
- **Fixed addresses:** Windows links without dynamic base (`--disable-dynamicbase`, relocations
  kept with `--enable-reloc-section`, so a system that forces randomisation can still move it:
  savestate.c then sees the program away from the image base its file names, and the slots stay
  in memory for that run); Linux links `-no-pie` (the program file's type checked: `ET_EXEC`). The
  port, its ROM library and the decomp's library build with `-fno-stack-protector` (the flag from
  the port's CMake, the decomp unchanged). The ROM the game reads is copied into a static buffer
  (`rom_fixed_copy`, rom.c); the assets' once-only blocks come from a static 4 MB arena
  (`port_fixed_alloc`, savestate.c; 1.1 MB used on the USA cartridge), the C library's heap only
  past it (then no file is written). `CMake -DTG3000_STATE_FILES=OFF` keeps randomisation: slots
  for the session only.
- **Per-run values out of the saved modules** (`PORT_UNSAVED`, frame.c): the C library's jump
  buffers (`g_quit_jmp`, `g_screen_guard`; glibc mangles their pointers with a per-run key), the
  frame limit, every test option and its file names (`--shot`, `--wram-at`, `--compare` ...), the
  movie's events and its offsets (its place is saved), the sound and race-refresh replays' buffers
  (their places are saved), the test effects, the race trace switch, the refresh side's coroutine
  contexts. In-session nothing changes (they never changed while playing); across runs the old
  run's values would have come back.
- **The file** (`states/slotN.tgstate` next to tg3000.ini; tests: `--state-dir`): a header (format,
  the program file's SHA-1, every address the state depends on: image, saved sections, state heap,
  game stack, ROM buffer, fixed arena, with their sizes; the ROM's and the fixed arena's SHA-1; the
  label and frame), then the saved data, the saved bss, the state heap up to its top and the game's
  stack in use, then an HMAC-SHA-1 over all of it keyed with 32 random bytes kept in the folder
  (`key`, made at the first save). Written to a `.tmp` and renamed. At start the headers are listed
  (the menu shows each slot's screen and time; a refused one "file was saved by a different
  build"); F9 on a slot not in memory reads the whole file and checks everything, the extents
  included (the stack's part must end at the stack's top), before anything is touched. Notices:
  "Slot N was saved by a different build" (program digest, format, any address or size, the
  fixed arena), "Slot N was saved with another cartridge", "Slot N is damaged (or was made on
  another computer)" (digest, length), all four checked by hand too (the European cartridge, a
  file cut short, a folder without its `key`). A state is code addresses: a crafted file could run
  code. The key stops a lone file dropped into the folder (shared, or changed by hand); a whole
  `states` folder copied with its `key` still loads where the same program file runs, so states
  are to be trusted like the program itself. The Reset snapshot is never written.
- **When a file is not written** (the state stays in memory: "Saved to slot N, for this session
  only (why)"), the slot's old file is removed, so the next run cannot bring back an older state
  in its place.
- **A scan at save, tried and dropped:** flagging every pointer-sized word of a state that lands
  in memory outside the program's image found 2,116 such words in a shop state, nearly all pixel,
  sound and game data whose values happen to fall in the many low regions a Windows process maps,
  and one stale slot on the game's stack (a C library return address left in padding, never read).
  Not usable as a gate. **In its place, a two-run comparison test ("twin"):** a second process,
  its C library heap shifted by a 3 MB block kept from the start (so SDL's, the movie's and every
  later allocation move), runs to the same refresh, saves, and its state must be the first run's,
  byte for byte. Any byte that depends on where this run's heap, its thread's stack or its options
  are differs. Its limits: it sees only what is live at the refreshes it saves (the shop, a race),
  headless; and on Windows the system's libraries keep their addresses until a reboot, so a saved
  pointer into one would not differ there; on Linux they move with every process, so the Linux run
  of the same test does see those. **It can fail:** with `g_movie_events` saved again (temporary build), 3 bytes differ
  (the pointer, at `.tgbss` +0x30a770) and the load from disk replays wrongly (100 of 100 frames,
  game memory).
- **Tests** (`--state-dir DIR --state-file-test ...`, local movie shop_lvl5): `game_state_file_save_shop`
  (slot 1 saved to disk at 1300, on the shop's two-task screen with a sound set in the state heap,
  refreshes 1300-9099 recorded), `game_state_file_twin_shop` (another process, heap shifted: the
  same 3,683,248 bytes), `game_state_file_load_shop` (a third process loads the file at its own
  refresh 300, in the intro: refreshes 1300-9099, through the shop's two tasks, the ticker and the
  next race, are the first run's in picture, game memory and sound); the same three in the first
  race (`_race`: 5000, recorded to 5299, loaded at 200; a by-hand run of the load with the GPU
  renderer and `--gpu-road-check 8` also passed, the road shader drawing all 300 pictures and
  matching the CPU's to the pixel); `game_state_file_refuse_build` (the file's
  program digest changed and its HMAC made again: "Slot 1 was saved by a different build", the
  game goes on 60 refreshes) and `game_state_file_refuse_damage` (one bit of the memory: "Slot 1
  is damaged (or was made on another computer)"). The earlier save state tests (in-session and
  Reset) pass unchanged on the new stack layout. Full suites: Windows 246 of 246; Linux (Ubuntu,
  GCC 15.2, `ET_EXEC`) 244 of 246, the two GPU road checks skipped there as before (both run
  before the last two changes: the context check in a file's load and the race pair moved from
  8500, which was the ticker, to 5000; after them the 17 save state tests passed again on both).
  Built once each with `-DTG3000_STATE_FILES=OFF` (dynamic base back, the file tests skipped, the
  in-session ones passing) and `-DTG3000_SAVE_STATES=OFF` (all state tests skipped, the game's
  tests passing on the game's own stack). The player's folder (no `--state-dir`: `states/` next
  to the program) saved by one process and loaded by another, by hand. The menu (a capture with
  `--menu-capture` and a folder holding a good and a refused file) lists "Slot 1  Shop, 0:00:21"
  and "Slot 2  file was saved by a different build".
- **Not checked:** a real keyboard F5 / F9 across a quit and restart in a player's folder (the
  same code path as the tests, but its folder comes from `SDL_GetBasePath`); a reboot between save
  and load on Windows (a non-randomised image should not move; if it did, the load is refused);
  a system that forces image randomisation (Windows' "Mandatory ASLR"); Intel CET shadow stacks
  (would stop the coroutine's switches already, phase 1.5); x86 and AArch64 builds (the new
  register clearing written for them, not built); a folder on a read-only or full disk (the save
  then says "for this session only (its file could not be written)").

## Bonus B, a mod (2026-12-04)

**A MOD, not in the original game, off by default.** The prize table's bonus B (bit 1 of each
human car's bonus word `+$7C`, 50000 credits) is set by no code of the game (above, "The secret
bonuses"). The owner's design: won like bonus A (the nitro), by crossing the last lap's line with a
**JUMP** or a **WARP** active. `port/platform/bonus_mod.c`.

**The items' state, from the decomp** (pinned 7fe5708). The item button: `player_controls`
(race.c) ORs into `$1E9C` the word of `$86:DD59` (pressed) and `$86:DD63` (held) at the chosen
item (`$0397`/`$03C6`), read from the cartridge: item 0 `$0010` (nitro), 1 `$0020`, 2 `$0040`
(held too), 3 `$0080`, 4 `$0100`. The shop's lists 6-8 are Jump, Attractor, Warp (assets.c), and
the car's item counts at `+$4E..` (`$024E`) follow the same order: `+$4E` nitros, `+$50` the
attractor's charge, `+$51` warps.
- **JUMP: the car's `+$1A` = 1** (P1 `$021A`, P2 `$02CD`). `player_car_frame` ($83:EAC6): `$1E9C`
  bit 5 with `+$1A` = 0 sets `+$1A` = 1 and `+$7E` = 0 (sound `$FF1D`); no charge is used (the item
  is chosen only if carried, `+$4F`). `+$1A` is the car's pose state: at `$83:F423` its first
  step sets bit 15 and loads the pose from `$86:DCF7` (state 1: `$0700`), each step adds
  `$86:DD1B` x the step's refreshes (`$0030`) up to `$86:DD03` (`$1700`), then (`$86:DD0F` bit 0
  clear) back to 0: about 85 race steps in the air. While it is 1 the road's items under the car
  are not taken (`$83:F4F6`). `+$7E` counts the time since (the landing sounds at `$54` and `$58`)
  and is not reset after: not the jump's state. Other values: 2/3 bumped by a car (road.c,
  `track_object_hit`), 4 the warp's end, 5 the warp, 6 a hop on a roadside object
  (`track_object_bump`); only 1 is the JUMP item's.
- **WARP: the car's `+$44` bit 5** (`$0020`; P1 `$0244`, P2 `$02F7`). `$1E9C` bit 7 with `+$1A` =
  0 and a charge (`+$51`) uses one and sets `+$44` bits 5 and 8 (`$0120`), `+$1A` = 5 (the vanishing
  pose, held at its last frame: `$86:DD0F` bit 0 set), `+$5E` = `$20`, `+$70`/`+$72` = the speed
  (sound `$FF29`). `car_track_step` ($83:F7F9) flies the car while bit 5 is set (`+$5E` steps, then
  slowing from `+$70` to `+$72`) and ends it: `+$44` loses `$0120` and gains `$0080`, `+$1A` = 4,
  sound `$FF2A`. The track's own warp strips (`car_object_stop` $83:FD68: the road item 4) set bit 5
  alone and fly to the segment in `+$5E`; they count too ("a WARP active"). Once the car has
  finished (`+$44` bit 0) `car_track_step` no longer moves it.

**How** (`bonus_mod_sync`, called from frame.c's `poll_events` right after `overlay_sync`, the same
sync point as the cheats, the game waiting between two refreshes; tests have no menu, so the hook is
beside it, not inside it): in a championship or two-player race (`bonus_helper_read`: not VS, not
the title's demo), each human car's `+$44` bit 0 is watched; on the refresh it appears (the last lap
counted by `car_lap_check`, $83:F9D1, which sets it with bit 0 of `+$7C` for the nitro), if the
jump (`+$1A` = 1) or a warp (`+$44` bit 5) is active now **or was at the refresh before**, bit 1 of
that car's `+$7C` is set. The refresh before counts because the lap is counted inside a race step
and this looks once a refresh: a warp that ends in the step that counts the lap is cleared just
before the count (`car_track_step` ends it, then calls `car_lap_check`), and a jump may end in the
same step. So the rule is "at the line, give or take one refresh". Then `race_wrapper_tail`
($82:83BB) copies `+$7C` to `$03AB`/`$03DA` when the race loop ends, and `prize_money_award` pays
the 50000 with the other bits, whatever the place. No write touches bit 1 between (the game's
writers of `+$7C`: `|= 1` in car_lap_check, `& ~$10` at $83:F05B, `& ~$08` in track_object_hit, bit
2 in car_pair_contact). The window, measured (shop_lvl5, `--bonus-trace`): the last
lap counted at refresh 8096, the race left at 8368 (the copy), paid at 9037: 272 refreshes after
the refresh that sets the bit, so the mod's write is always in time. (`+$44` bit 0 is also set
before the start, the car held, `$FFFF` laps: the line is bit 0 with every lap run.)
- `[game] bonus_b_mod` (default `false`), the Bonus section's row "Bonus B for a jump or a warp" under
  the heading "Mod (not in the original game)", applied at once; `--bonus-b-mod` for tests. Tests
  and replays never read tg3000.ini, so it is never on there unless the option asks. The mod's on /
  off is `PORT_UNSAVED`; its watch (each car's finished flag and jump / warp at the last refresh)
  is in a saved module (bonus_mod.c in both linker scripts), so a load does not leave it stale.
- **Shown:** the bonus helper's bar gets a JUMP/WARP tag (B with two players) only while the mod
  is on: grey not yet, yellow a jump or a warp active on the last lap, green won, red lost at the
  line; its rule on hover says it is a mod. The Bonus section's "(unused)" row says the mod can
  pay it. Each award is a `# menu:`-style note in a debug report and a line on stdout ("bonus B
  mod: player 1 crossed the line with a jump active at frame N"); a replay of such a session will
  not match (the replay has no mod).
- **Tests:** `--bonus-trace` now also prints the line of the last lap with the jump and warp state
  (`bonus: line frame N player P jump J warp W (+$1A .... +$44 ....)`). Every local movie the tests
  use was run to its test's last frame with it (40 runs of the tests' movies and offsets, two at a
time; the trace then also printed the start of each race, since fixed): 30 line events, **none
with a jump or a warp active** (all `jump 0 warp 0`). The movies that buy the JUMP or the WARP
(shop_buy_jump, shop_leave_jump, shop_buy_warp) end in the shop. So the paying case has no test:
  `game_bonus_b_mod_no_jump`: shop_lvl5 with `--bonus-b-mod`, its first race's last lap counted
  with neither (jump 0 warp 0): paid 170000 = predicted, bits `0009`, and no award line.
- **The write path, checked once with a temporary build (not kept)** whose condition was forced
  true: shop_lvl5 with `--bonus-b-mod`, the mod set bit 1 at the refresh of the line (8096, bits
  `0008` -> `000B`), the race left with `000B` (8368) and the game paid it: `paid frame 9197 player 1
  place 1 bits 000B predicted 220000 paid 220000` (170000 + 50000; the results screen, showing one
  more bonus, paid 160 refreshes later than without). The local movies the tests do not use
  (tester sessions and probes, run with the offset their header names, else 150): 49 more movies, to their last step + 1500: 6 last-lap lines
  (two_shop_clock_bench, user_093045, user_093847, user_155709 among them), again none with a jump
  or a warp active. 89 runs in all: no local movie pays bonus B.
- **Not checked:** the paying case with a real jump or warp (no movie has one), the two-player
  race, the "refresh before" leniency on a real warp's end.

## The GPU renderer and the filters as shaders (QoL, 2026-12-04)

**The owner's goal:** the port must run on weak machines, so the graphics card should draw as much
as it can and the CPU only run the game. The 256x224 CPU picture stays the reference (every test
reads it) and the fallback. This step: phases 1 and 2 (the renderer, the filters as shaders); the
road drawn by a shader (phase 3) is not done.

- **The renderer** (`port/video/gpu_present.c`, `[game] renderer` = auto | gpu | classic, default
  auto, `--renderer`, Video > Renderer, applied at the next start, recorded in the `--debug-report`
  header as `# renderer: SETTING (in use: ...)`): a player's window asks for SDL's GPU renderer
  (`SDL_GPU_RENDERER`, saying our shaders come as SPIR-V and DXIL) and makes the four filters'
  shaders and render states at once, then **draws every filter once** into a 4x4 target and reads
  it back (sharp must give the texels back exactly, the others must draw): a shader the driver
  takes but cannot link fails only when its pipeline is made, at the first draw, and SDL then drops
  the draw silently (a black game), so this is where it is caught. Any failure (no renderer, no
  device, a shader or a state refused, a probe wrong) destroys it and makes SDL's default renderer,
  the **classic** one (Direct3D 11 on this PC), exactly as before, with present_filter.c's filters. Tests and headless runs
  (`TG3000_HEADLESS`, the dummy video driver) are untouched: SDL's software renderer, no GPU driver
  loaded ("A crash's last words"), so no hash changes. SDL picks the backend: Direct3D 12 first on
  Windows, then Vulkan (`SDL_GPU_DRIVER` chooses).
- **The menu** (Dear ImGui's SDL_Renderer backend) works unchanged on the GPU renderer: the custom
  state is set only around the game's draw (`SDL_SetGPURenderState(renderer, NULL)` right after),
  so everything else uses SDL's own shaders. Seen: the bar and all seven sections captured on both
  backends are identical, pixel for pixel, to the classic renderer's (768x760); the new rows (CRT
  curvature, Renderer with "Now: gpu (vulkan)") are below that page's fold, so they were seen by
  scrolling the page in a one-off capture (the text fits and wraps).
- **The shaders** (`port/video/shaders/present_filters.hlsl`, ours; SDL's sample was read for the
  API only): one entry point per filter, reading only the finished picture (256x224, or the
  internal resolution's 256k x 224k) and two uniforms (the texture's and the picture's sizes, k,
  the curvature):
  - **sharp:** each texel fetched whole (`Load`, no sampler): the same pixels as before;
  - **smooth:** the sampler's bilinear filtering;
  - **scanlines:** sharp, with present_filter.c's own pattern over each game line's k rows (the
    lower third darker down to 120/255, a quarter as dark above it from k = 4);
  - **crt:** the game's 224 lines as beams (a Gaussian per line, wider where the line is
    brighter, the two lines around each pixel added), columns kept crisp (soft only over the last
    window pixel of a texel), a soft glow (four bilinear taps 0.8 game pixel away, added at 0.16),
    an aperture mask (red, green, blue columns in window pixels, the other two colours at 0.72,
    from k = 3), the corners darker (`(16 x(1-x) y(1-y))^0.12`) and a gain of 1.22; the light mixed
    as squares of the colour values. `[game] crt_curvature` (off by default; Video > CRT curvature,
    applied at once) bends the glass (0.045), black outside. The scanlines follow the game's lines
    whatever the texture's size.
  No model of any chip: these only present the picture the port already drew.
- **Build:** DXC (Microsoft's DirectXShaderCompiler release, v1.10.2611 here) in the git-ignored
  `tools/dxc/`; `tools/shaders.sh` compiles each entry point to SPIR-V (`-spirv`, entry named main,
  interface kept) and DXIL (signed by `dxil.dll`, validator 1.0, Shader Model 6.0), written as C
  arrays to `port/video/shaders/present_filters_blobs.h` (in git: the build needs no DXC).
  **Found on the way:** SDL's own vertex shaders reach DXIL through SPIRV-Cross, which names every
  output `TEXCOORD<location>`; a pixel shader taking `COLOR0` does not link on Direct3D 12
  (`CreateGraphicsPipelineState` E_INVALIDARG, "Semantic COLOR not provided", read from the D3D12
  debug layer). Ours take the colour as `TEXCOORD0` and the position as `TEXCOORD1` (locations 0
  and 1 for Vulkan). SDL logs the failed pipeline only with `SDL_RENDER_GPU_DEBUG`; otherwise the
  draw is silently dropped (a black picture).
- **Checked** (shop_lvl5.txt, frame 5000, a race; 768x760 window, the picture at 3x;
  `--menu-capture` with `--shot` at the same frame):
  - sharp on Direct3D 12 and on Vulkan: the window's picture equals the 256x224 picture as 3x3
    blocks, 0 pixels differing; and the classic renderer's capture, 0 pixels;
  - with `--internal-scale 3` (the race's road at 3x): sharp on both backends equals the classic
    renderer's capture, 0 pixels (the larger picture is the one shown: it differs from the plain
    one in 2565 pixels);
  - smooth: 0 pixels against the classic one on both; scanlines: 5610 of 516096 pixels 1 level
    apart (the classic one blends a black texture, the shader multiplies);
  - crt, and crt with the curvature, looked at (the race and the HUD): Vulkan and Direct3D 12 give
    the same picture but for 3 pixels 1 level apart;
  - fallback: `SDL_GPU_DRIVER=nosuchdriver` with `auto` prints "GPU renderer unavailable ...; the
    classic renderer draws" and runs on Direct3D 11 with the classic filters; the filters' failure
    (forced once by a temporary switch) destroys the GPU renderer and the classic one on the same
    window shows the picture exactly (0 pixels); and blobs rebuilt with the old `COLOR0` input on
    Direct3D 12 print "the sharp filter does not draw on this device" and fall back the same way.
- **Captures:** `--menu-capture` now opens a hidden window. SDL's Vulkan backend draws nothing for a
  hidden window (no swapchain image; its read-back then fails: a crash in SDL's fence wait, seen),
  so on Vulkan the capture window is shown off every screen (-32000, -32000) instead, before the
  start-up probe reads back (gpu_present_create; a player's window is never hidden). Sound is off
  as before.
- **Measured** (`--present-timing 5000 250`: the main thread's wall time per picture in each part,
  and the process's CPU time per refresh over the same pictures; shop_lvl5 race frames 5000-5249,
  `--fast`, no vsync, a 2048x1900 window with the picture at 8x (measured: 2048 wide, 1792 tall),
  an RTX 3080, other programs running). The capture windows: hidden on Direct3D 11 and 12, shown
  off-screen on Vulkan. `--fast` with SDL GPU's one frame in flight makes `present` wait for the
  graphics card, so wall time there is partly waiting, not CPU. Three runs each (ranges):

  | internal 8x, sharp | upload | present | total (wall) | process CPU a refresh |
  |---|---|---|---|---|
  | classic (Direct3D 11) | 2.2-2.5 | 0.6-0.9 | 2.9-3.5 ms | 17.8-20.6 ms |
  | GPU, Direct3D 12 | 4.5-18.4 | 1.4-13.8 | 6.0-32.4 ms | 18.0-21.6 ms |
  | GPU, Vulkan | 3.5-4.0 | 1.3-3.6 | 4.9-7.6 ms | 19.4-21.5 ms |

  (draw and menu: 0.01 and 0.06-0.08 ms in all but one Direct3D 12 run.) One run each besides: 8x
  crt on Direct3D 12, total 9.0 ms, CPU 19.4 ms; 1x (no internal resolution, the 256x224 texture)
  crt in the same window, classic 0.61 ms and CPU 2.9 ms, Direct3D 12 1.09 ms and CPU 2.1 ms.

  So far the GPU renderer does **not** save CPU time: the CPU a refresh is about the same on all
  three (most of it the larger road drawn on the CPU, "Internal resolution": about 19 ms a picture
  at 8x), and the main thread spends longer in the present path (the 14 MB picture goes through SDL
  GPU's transfer buffer, a copy more than Direct3D 11's update, then waits for the previous frame);
  Direct3D 12's wall time varied fivefold between runs (its CPU time did not), so it is mostly
  waiting. The gain is for phase 3: the road drawn by a shader, no large upload (done 2026-12-05:
  "The race's road drawn by a shader", 2-4 ms a refresh at 8x).
- **Not checked:** a weak or integrated GPU, an old Windows 10's Direct3D 12, Linux (Vulkan there;
  gpu_present.c not yet compiled on Linux), a window that is minimised or resized while on the GPU
  renderer, the scanlines filter at k >= 4 against the classic one (seen at 3x only), a player's
  session by hand (input, sound, vsync-paced play) on the GPU renderer, why Direct3D 12's present
  path waits so long in some runs.

## The password vault (QoL, 2026-12-04)

The game has no save: at the end of each system it shows a password. The port keeps each one
(`port/platform/password_vault.c`), read from the game's memory; it never writes it.
- **Where the password is, from the decomp** (pinned 7fe5708): `password_show` ($8A:BE2E) opens
  with `$0008` = `$8934`; its text step (`password_show_text`) sets the menus' NMI (`$0008` =
  `$FC5F`), packs the progress (`password_pack`: the fields of `$8A:CF61`, which are `$03DC` bits
  0, 5 and 8-9, the parts `$0393-$039C` and their player-2 copies, 13 bits of the money, `$0444`),
  writes the letters at `$0D40` (`password_encode`, the 32-letter alphabet at `$8A:BC5F`) and a copy
  with a space after every fourth letter at `$0D60` (`string_space_fours`), which it prints. No
  frame passes between these writes.
- **When it counts:** `$0D40` is also the password entry's typed text and a race's line table
  (`LINES_B`), so a password is taken only while the port recognises the password display
  (`menu_screen_active` names it `password_show`, which needs `$0008` = `$FC5F`: after the text
  step) and only when `$0D60` is `$0D40` spaced, every letter from the alphabet read from the
  cartridge. Once per display.
- **Kept with it:** the date and time; where it continues: `$0444` (the top loop's `track_next` has
  run, so it is the next system's first track) and that track's system (`$84:A240` + track), both
  named from the cartridge (`port/platform/game_names.c`: `$86:CEA7` and `$86:CEBF`, the race's
  pre-start names); player 1's money as the display left it (`$038E/$0390`, decimal); the difficulty
  (`$03DC` bits 8-9: the OPTIONS screen's EASY, MEDIUM, HARD).
- **The file:** `passwords.txt` next to the program (UTF-8, `fopen_utf8`), one line per password
  appended (`date | password | where | money | difficulty`), read back at the start. Only a
  player's session (no `--frames`, no `--movie`) reads or writes it; git-ignored.
- **The menu:** a Passwords section, newest first; a click (Enter / A) copies the password, as
  shown, to the clipboard (`SDL_SetClipboardText`); "Type in" types it on the game's PASSWORD
  screen (below, "Typing a password in").
- **Tests:** `--password-trace` prints each password (no date, no file). `game_password_vault_session`
  (local `shop_2ae0.txt`, a tester's session on the hard level: MERAK's three races, then the
  password `CSY9 LFR1 ZH19 B6RZ L26` at port frame 33979 for ZOSMAR's HAAHE, the letters on the
  picture of frame 34060) and `game_password_vault_wram` (the original's memory before the
  display, as `game_picture_password_show`: `CSY9 LFR1 MH?J B6R1 V16`, MEDIUM, 380,000 credits).
- **The files checked** (a temporary probe turning the files on in a replay, removed): shop_2ae0
  to 34000 twice: the first run wrote passwords.txt and records.txt, the second read them back (no
  lap or race printed as a new best) and appended the password again (a line per display).
- **Not checked:** reading the clipboard itself (Ctrl+V's `SDL_GetClipboardText`); everything after
  it is the tests' path below.

### Typing a password in (2026-12-04)

The game has no paste: a password is 19 letters typed with the d-pad. The port types it for the
player (`port/platform/password_typer.c`), by **controller presses alone** (path (a) of the owner's
brief; no memory write, so the game's own code types, checks and refuses).
- **The entry screen, from the decomp** (src/password.c, `password_entry` $8A:B232): the typed text
  at `$0D40` (21 letters at most, `password_type_char` $8A:B403), its count at D+`$80` (`$0180`);
  the grid's cursor: its target `$0D88`/`$0D90` and where it is now `$0D80`/`$0D68`, gliding 2 pixels
  a frame (`sprite_frame` $8A:A0F9, D+`$7A`/`$7C`); the grid 12 letters a row from `$8A:C572` (4 rows,
  the last `. ? !`), x = `$FF8C` + 16 x column, y = `$64` + `$18` x row, and a 13th column (x =
  `$64`) of SPACE, DEL, EXIT. A d-pad move is taken only when that axis has arrived
  (`password_pad_right`..`down`; a held direction repeats at each arrival: the press word stays set
  while held, `pad_update`); A (`password_press_a` $8A:B339) types the letter under `$0D80` on row
  `$0D90`, or DEL/EXIT under `$0D80`/`$0D68` (`password_press_last_column`); right stops at `!`,
  down into the last row only from its three columns. Each game frame moves the cursor first, then
  reads A, then the d-pad (`password_entry_frame`, `password_entry_pads`). The typing loop runs
  once `password_entry_ready` ($8A:B28C) set D+`$7A`/`$7C`/`$7E` = 2; EXIT's `password_entry_check`
  ($8A:B2CE) sets 4/4/7, decodes (`password_decode`, the alphabet `$8A:BC5F`), checks the sum
  (`password_checksum_ok`) and unpacks a valid password into `$03DC`, the money and `$0444` (D+`$6C`
  + 1); otherwise the codes, then INVALID PASSWORD.
- **"On the PASSWORD screen":** `menu_screen_active` names `password_entry`, D+`$7A`/`$7C`/`$7E` =
  2/2/2, the count at most 21 and the cursor's target on the grid. The vault's **Type in** is
  enabled only then; Ctrl+V elsewhere shows "Not on the PASSWORD screen".
- **Cartridges:** USA and Europe only. The Japanese PASSWORD screen and alphabet differ and are not
  checked, so there the button stays disabled and Ctrl+V says so; on Europe the alphabet and the
  grid are read where the decomp's map puts them (`tg3000_rom`) and must be the USA's bytes
  (`rom_release_same_or_off`). Only the USA cartridge is tested.
- **What is typed:** the text without blanks, upper case, every letter from the alphabet read from
  the cartridge, 4 to 21 of them; otherwise "Not a password" (the notices are `savestate_notify`'s:
  on the picture and in the window's title for two seconds). The sum is the game's to check.
- **How:** each refresh, before the game's frame reads the pads, the typer reads the cursor and the
  text and chooses controller 1's buttons; every press lasts one refresh and is released at the
  next. Goal: DEL while the text typed is not the start of the password (a cancelled or loaded
  typing goes on from its letters), then the next letter, then EXIT. A move is pressed on each axis
  whose glide ends in this frame (the frame moves the cursor before reading the d-pad), never one
  the game would refuse; A when both axes are there, with the d-pad toward the next letter in the
  same frame (read after A). The refresh after EXIT reads the result: D+`$6C` moved = accepted.
  Nothing pressed for 120 refreshes (a glide is 20 at most) stops it.
- **Timing (measured):** a press every 8 refreshes on a row (a column's 16 pixels at 2 a frame),
  20 for the last column, 12 for a row change (in parallel with the columns). That is the game's
  own limit: a move before the glide ends is refused. `CSY9 LFR1 ZH19 B6RZ L26`: 849 refreshes
  (14.1 s), 110 presses, exactly the sum of the glides along its path. A first version that pressed
  only once a glide had ended took 1058.
- **While it types:** controller 1 is the typer's buttons alone; the player's keyboard and
  controllers (and a test movie's controller 1) are hidden from the game, and after it the buttons
  still held stay hidden until released (`port_input_set_typer`, as after the menu). Any key or
  button stops it (not F5, F9, F6/F7, F12 or a modifier alone; Esc only stops it, it does not
  quit).
- **Save states:** the typer is the port's input, in no saved module (`savestate_*.ld`): F5 while it
  types saves and it goes on; a load (F9 or the menu's Save states, any slot) stops it
  (`state_point`, the second return of `savestate_save`). The loaded state holds the letters it had; a new Type in / Ctrl+V goes on from
  them.
- **Tests** (`--password-type TEXT FRAME`, the same request as Ctrl+V, waiting from FRAME for the
  screen; the decomp's `password_del.txt` to the PASSWORD screen, cut at 3300 with
  `--movie-offset-from`): `game_password_type_accepted` (`CSY9 LFR1 ZH19 B6RZ L26`: accepted, track
  3, 176000, hard: the vault's values), `game_password_type_last_row` (`CSY9 LFR1 MH?J B6R1 V16`:
  track 3, 380000, medium), `game_password_type_wrong` (last letter changed, lower case: refused, the
  picture of frame 4158 the game's INVALID PASSWORD), `game_password_type_over_typed` (the movie's
  own `KRA` first: three DELs), `game_password_type_state_load` (saved at 3500 while typing, loaded
  at 3700: stopped; the state test's replay differs by design; a second request types on from the
  4 letters), `game_password_type_not_a_password` (`KRAZ`).
- **The menu** (`overlay.cpp`, Extras > Passwords): on the PASSWORD screen
  (`password_typer_screen_ready`) a kept password's click types it in (its hint says "type in") and
  resumes a pause; elsewhere the click copies it. Ctrl+V is frame.c's (`poll_events`, with F5/F9),
  not the menu's.

## Track records (QoL, 2026-12-04)

Player 1's best lap and best race per track (`port/platform/track_records.c`), timed by the game's
own race clock, read only.
- **The clock** (race_frame.c, `nmi_race_full`; mode 1 and VS the same on `$5A`): `$5A` hundredths
  and `$5B` seconds in decimal, `$5C` minutes (a plain byte, read alone: its word overlaps player 2's
  clock at `$5D`). The NMI adds 2, 2, 1 hundredths over three refreshes while the car's `$0244` bit 3
  is set and the race is not paused (`$0026` bit 4); `race_track_build` clears it; `car_lap_check`
  clears bit 3 at the finish, so the clock stops on the race's time. The HUD prints it.
- **The laps:** the game keeps no lap times. The car's `+$35` (`$0235`) is `$FFFF` before the start
  line and goes up by one at each line (`car_lap_check`); `$1F06` is the race's laps (`$83:9515` by
  track); `+$44` bit 0 is the finish. A lap's time is the clock when `+$35` reaches n less the clock
  when it reached n - 1, the first from the start line (`+$35` = 0), taken at the refresh the count
  changes; the race's time is the stopped clock, so it also holds the run from the grid to the start
  line (player 1 starts at the back: 3-5 seconds). Measured: shop_lvl5's first race, start line at
  0:05.14, laps 26.16 + 25.64 + 22.56 + 20.34, race 1:39.84, the HUD's 1'39"84 on the pictures.
  A count that does not step by one (the track select cheat) stops the timing of that race.
- **The track:** `$047B` (`top_race_prep`: the race's track). Only championship races (one view or
  the split screen); not VS (`assets_race_vs`), not the title's demo (`$03DC` bit 13).
- **Per pacing:** the clock is the game's, scaled by its own step time (`$1E9E`), but the drive is
  not exactly the same at every pacing ("Experimental: 60 pictures a second": 0.5-1% apart), so the
  records are kept per pacing: 2 or 3 refreshes a step, 60 pictures a second, the split race plain
  or smoother. The Records section shows the table of the pacing in effect.
- **The file:** `records.txt` next to the program, rewritten at each new record (`[track N]`,
  `lap.<pacing>=M:SS.hh date`, `race.<pacing>=...`); a player's session only; git-ignored.
- **The menu:** a Records section: this race's laps (a best in yellow) and the best times.
- **Tests:** `--records-trace` prints the start line, each lap and the finish. `game_track_records_race`
  (shop_lvl5.txt to 8200, the lines above).
- **Not done:** player 2's times (the split race's second car is the computer in 1 PLAYER SPLIT);
  a display on the bar (its right end is the bonuses' in a race).

## Speed units for both players (QoL, 2026-12-04)

The owner's question (player 2 in MPH beside player 1's KPH): the unit is one byte per player,
`$03A7` and `$03D6` (`$03A7` + the player's `$2F`, D+`$94`), non-zero for KPH. The championship
menu's SPEED panel writes it (menus.c, `menu_gears_frame`: down 1, up 0); the race reads it for the
speedometer's scale (`race_hud_digits`, `mode1_hud_digits`: `$4D3B` for KPH against `$3000`) and for
the KPH badge drawn with the HUD's markers at the race's start (`hud_markers_put`,
`mode1_hud_markers`). It is not in the password (`$8A:CF61`). VS does not read it. In 1 PLAYER SPLIT
the second view is player 2's record, whose byte nobody sets, so it stays MPH.
- `[game] speed_units` (`game`, the default: nothing written; `kph`; `mph`; also `--speed-units`),
  the Game section's "Speed units". `port/platform/speed_units.c` writes the two bytes (`wr8`: `$03A8`
  is the place word) only from `overlay_sync`, as the cheats, never in tests or replays; only
  outside a race (`race_screen_active`: the badge is drawn at the start, the digits every frame, so
  a change half way would mismatch them) and outside the championship menu (`champ_screen_active`:
  its SPEED panel shows the player's own choice); again at each sync while chosen (a new game or a
  reset rewrites them).
- **Checked** (`--menu-capture`, offscreen driver, silent; pictures: the captures' bar):
  kph_split.txt with `--speed-units kph`: in the split race both views read KPH, player 2's badge
  included (the decomp notes that badge as never run on the console; the port draws it with no
  stop); with `--speed-units mph`: both views MPH although player 1 chose KPH in the championship
  menu (a sync falls between that menu and the race's markers); shop_lvl5.txt with
  `--speed-units kph`: the one-view race in KPH with its badge.
- **Debug report:** the header has `# menu settings: speed_units=...`; a replay (`--movie`) runs no
  menu, so it shows the game's own units (the race itself is the same: only the HUD's digits and
  badge differ).

## Separate volumes (QoL, 2026-12-04)

`[sound] music` and `effects` (0 to 100, default 100) and `mute_unfocused` (default false), the
Sound section; applied at once.
- **The mixer** (`port/sound/mixer.c`): each voice is music or an effect, and each kind has its own
  gain, applied to the voice's output before the mix and the echo's send (so the echo follows the
  music). The sequencer says which at each step (`mixer_set_voice_effect`, after the step's starts):
  an effect's voice (`effect_start`), and the race's engine voice (the message's engine byte) as an
  effect too. At 100% (and in every test) the gain is not applied at all, and no sequencer event is
  added: the event fingerprints and the WAVs are unchanged.
- **Mute in the background:** SDL's window focus events (`overlay_event`), applied to the audio
  device's stream only (`SDL_SetAudioStreamGain`), never to a `--sound-wav` file.
- **Checked** (a temporary probe, removed): race_win.txt to 8500 into WAVs, RMS over the race
  (port 7000-8500): all 4004, music off 3041 (engine and effects), effects off 2587 (the music);
  the menus' clicks stay with the effects.

## The menu's look: the Forbidden Memories port's family (2026-12-04)

The owner found the menu "horrible and lazy" and asked for it to look like the in-game menu of
their other port, Yu-Gi-Oh! Forbidden Memories recompiled. That port is PolyForm Noncommercial and
ours is GPL-3.0-or-later, so it served as a **design reference only**: its code
(`src/pc/platform/menu.c`, `saves/save_menu.c`) was read, and its built program was run silently
to capture its menu. No code, asset or font was taken from it. Its metrics and colours are design
values, and every line of drawing here is our own (ImGui draw lists). **This replaces the look
described in "The settings panel redone" and the yellow-and-green look before it**; what the menu
does is unchanged.

What the reference does, and what we now do the same way (`port/platform/overlay.cpp`, "the look"):
- **Units.** Everything is in `ui` units: the font is 13, a row 26, a margin 12. Its menu bar's
  unit is 1 up to a 2x window, plus 0.25 for each scale above that, at most 2.5
  (`ui_for`/`font_px_for`): 13 px at 2x, 16 at 3x, 20 at 1080p. The bar is twice the font
  (`bar_height_for`, which the window size and `overlay_game_rect` follow).
- **The bar.** It is flat and dark (#1c1e24) with a 1 px darker line under it. Its labels are plain
  text in title case (View, Game, Controls, Help), each in a box 12 units wider on both sides. The
  open one is filled solid blue (#3b82f6) with white text, a hovered one grey. The pause shows as
  "PAUSED" in gold and a blue "Resume" box at the right end. The bonuses and the key hint keep
  their room-fitting rules from before.
- **Dropdowns.** They are square, #25282f, with a 1 px edge (#40444e) and a soft shadow 6 units to
  the right and below (`drop_shadow`: our own gradient strips). Rows are 26 units and touch each
  other. After a 12-unit margin comes a 22-unit column for marks: a 14-unit check box (filled blue
  with a white tick, or a grey outline), or a radio disc (blue with a white dot, or a grey ring).
  Then come the label, then the shortcut or hint right-aligned in grey, or a small triangle for a
  sub-menu. Groups are split by a thin line, 9 units tall. The row under the mouse or the cursor
  is filled blue with white text. Window scale and the picture filter are now radio sub-menus, and
  the checks show their state.
- **The panel**, after the reference's save menu. It is a box with a thin frame (#6078c0, 1 unit)
  on translucent navy, centred over the dimmed picture. The title is in gold (#ffd870) and the
  game's state is in grey on the right. The sections go down the left: the open one in a deeper
  blue (#3a5aa8), a hovered one darker, rows of 26 units that shrink to 17 when they would not all
  fit. A thin line separates them from the page. The keys run in grey along the bottom, next to a
  blue "Back to game". The panel's unit is the area's height / 440 (1 to 2.2). Its size limits are
  as before: 600 x 31 font heights at most, and a narrow panel shows the list first.
- **Rows.** `setting_row`: the name, then a grey line under it that wraps beside the value. The
  value is at the right: a check box when it is exactly "On" or "Off", otherwise the value between
  two small triangles. The row under the cursor is filled in the deeper blue, with white text.
  `info_row`, `para`: as before, in the new colours. `heading`: light blue, with a thin line
  running on to the edge. `bind_cell`: a grey box with a thin edge, blue under the cursor, gold
  while it waits. A page that scrolls fades out at the edge that has more beyond it. The page is
  nav-flattened, so the arrows and the d-pad go from row to row.
- **For the other helpers' code:** the page API is unchanged (`setting_row`, `info_row`, `para`,
  `heading`, `bind_cell`, `choice`, `green_text`, `TAB_*`, and the old colour names, now pointing
  at the new palette). In a dropdown, use `drop_item(label, hint, MARK_CHECK/MARK_RADIO, state)`,
  `drop_sub_begin`/`drop_sub_end`, `drop_separator` and `drop_note` instead of
  `ImGui::MenuItem`/`BeginMenu`/`Separator`. They are ImGui's own menus underneath, with every row
  drawn here.
- **Kept:** ImGui (its menus give the mouse, keyboard and controller handling, and sub-menus placed
  beside), the Roboto font, every item and setting, F1/F10/Esc/Alt+Enter, and what the menu takes
  from the game and when.
- **`--menu-capture`** now also saves each dropdown (View with its first sub-menu open; in Game the
  cursor moved down twice, through ImGui's own key events) and the bar while paused. In every
  other section the cursor is moved down twice before the capture, so the lit row shows. Checked
  at 512x471, 768x707 and 1920x1080 on `shop_lvl5.txt` frame 5000: nothing cut or past an edge,
  and long pages scroll. The tests never start the menu.

## Every option in the bar's dropdowns; the controls editor (2026-12-04)

The owner asked for every option to be in the bar's dropdowns, in the Forbidden Memories port's
style, and for the settings panel to go ("tirar esse menu de settings horroroso"). They also asked
for the controls editor to follow that port's controls window (`controls_window.c`,
`notes/controls-menu.md`; its design only, no code). **This replaces the settings panel of "The
settings panel redone" and of "The menu's look", and the remark in "Settings file and key
remapping" that the left stick stays the d-pad and cannot be remapped.**

- **The bar:** Game (pause, save / load a state, quit), Video (window scale, fullscreen, the menu
  bar, picture filter, CRT curvature, internal resolution, renderer), Sound (the two volumes, in
  tens; mute in the background), Race (the bonuses on the bar, speed units, then the pacing marked
  "next start", and a row saying what is in effect now), Extras (secret bonuses, codes,
  passwords, track records, cheats), Controls, Help (the keys, About). A check or a radio row
  keeps its dropdown open; an action closes it. A value shows in grey before a sub-menu's
  triangle. A row's longer explanation (what the panel used to show under it) shows beside the
  dropdown while the row is under the mouse or the cursor. A code or a password copies on a click.
  A row too long for the dropdown's width (at most 420 units, never wider than the window) ends in
  "...". A dropdown taller than the window scrolls. In a 1x window the labels' boxes narrow, then
  the labels shrink, so the bar is never cut.
- **Dialogs, only for what cannot be a row:** the controls editor, the track records' table and
  About. Each is a box in the reference's save-menu style.
- **Moving without the mouse:** Up / Down move through the rows. Right on a sub-menu's row opens
  it. Elsewhere Right goes to the bar's next menu, and Left closes an open sub-menu, else goes to
  the previous menu. Enter / A choose; Esc / B go back a level. Every connected controller works
  the menu (ImGui's SDL3 backend set to AutoAll), not only the first, since player 1 may use
  another. A dropdown whose bar goes (F10, Video > Menu bar unticked while it is open) closes, so
  the menu lets go of the keys. Checked by `--menu-capture`'s key scripts (`nav_*` pictures).
- **Opening without the mouse:** F1, the controller's Guide button, or Back + Start together open
  the bar's first dropdown with the keyboard and the d-pad on it. While the bar is hidden it is
  drawn over the picture for that time only. Back + Start reaches the game for the instant of the
  press, before the menu takes the controller. Esc goes back a level: the editor's own dialog,
  then listening, then the editor (asking about unsaved changes), then a dropdown, then the pause.
- **Save states** (phase 1.5's ten slots, merged): Game > Save state / Load state (the current
  slot, F5 / F9), Current slot (radio rows, F6 / F7), Save to slot and Load from slot (each slot
  showing what it holds; an empty one is grey). They call `savestate_ask_save` /
  `savestate_ask_load` at `overlay_sync`, as the keys do. The notice on the picture
  (`overlay_toast`) takes the menu's look. The editor refuses F6 / F7 too.
- **Bonus B mod:** Race > Bonus B mod (a check; its explanation beside it), and Extras > Secret
  bonuses lists B (unused) once.
- **The input model** (`settings.h`, `settings.c`, `input.c`; [keys] unchanged):
  - Each player has a table: `[pad]` and `[pad2]` for the main inputs, `[pad_alt]` and
    `[pad2_alt]` for the alternates.
  - An input is a controller button, a stick direction (`leftx-` ... `righty+`), a trigger
    (`lefttrigger`, `righttrigger`) or `none`.
  - Thresholds: a stick turns on past 16384 (the old dead zone) and a trigger past a third of its
    travel; both turn off below 80% of that.
  - `[players] controller1/2`: `auto`, `none`, or a device (its SDL GUID, then its name). Two
    identical controllers share a GUID, so the first one the other player does not hold is taken.
  - Assignment is sticky: a player keeps its controller while that controller stays connected,
    and `auto` takes the first free one. An explicit device is resolved before `auto`.
  - **Defaults reproduce the old behaviour:** both players use the old `[pad]`, and the left stick
    is the d-pad through the alternates. A file without the new sections gives player 2 `[pad]`.
    With no controller connected, the tests' path (`input_pad1`, `port_input_pad2_now`, the
    multitap) is unchanged.
  - `[keys]` writes a key cleared in the editor as `none` and reads `none` back as no key (it was
    written empty, which read back as the default). A scratch program (outside git) loaded an old
    file (a non-default `[pad]`, no new sections), then saved and reloaded the new sections, a
    device name with a space included: all equal.
  - New for the menu (`port.h`): `port_input_pad_count`, `port_input_pad_name`,
    `port_input_pad_guid`, `port_input_pad_id`, `port_input_player_pad_index`,
    `port_input_pad_input_down`.
- **The controls editor** (overlay.cpp, "the controls editor"):
  - **Head and choices:** Keyboard and Controller tabs, a Player 1 | Player 2 switch, and "Unsaved
    changes" at the top. The keyboard is player 1's only, so choosing player 2 takes the
    Controller tab. The controller's choice (Automatic, None, or a connected device by name) has
    its state in a pill: Connected, Not connected, No controller found, or Switched off.
  - **Table:** grouped as D-pad, face buttons, shoulders and system; one key column, or binding and
    alternate for the controller. Held inputs show green.
  - **Pad picture:** a SNES pad of plain shapes, beside the table in a large box and left out in a
    small one. Its buttons select a row on a click and rebind on a double click.
  - **Rebind:** double click, Enter / A or Rebind. It waits for everything to be released, then
    for one input for 10 seconds. Esc, a click, focus loss and a disconnection cancel it.
  - **Refused:** F1, F5, F9, F10, F12, modifiers alone (except Right Shift), and chords.
  - **Conflicts and buttons:** an input already in use asks "Move binding" or Cancel, and a move
    clears the other slot. Clear (or Delete), Restore defaults (it asks first), Cancel, Apply, OK.
  - **The copy:** the editor works on its own copy, and Apply writes it to the settings
    (`changed`, saved at `overlay_sync`). Closing with unsaved changes asks: Keep editing,
    Discard or Apply.
- **Not done:** a keyboard for player 2. Controllers do not drive the editor's own table
  differently from the rest of the menu (ImGui's navigation).
- **`--menu-capture`** saves the bar, every dropdown, each sub-menu (opened by path), the
  controls editor's states (controller tab, keyboard tab, listening, conflict, closing, defaults),
  the records, About, and the paused bar.
- **Removed from overlay.cpp** (a branch still using them needs rewriting to rows):
  `setting_row`, `row_box`, `key_left` / `key_right`, `TAB_*` / `k_tab_label`, `draw_sections`,
  `draw_panel`, the `page_*` functions, `open_panel` / `close_panel` (now `open_dialog` /
  `close_dialog`), `bind_key`, `bind_pad`, `pad_name`.
## The Japanese and European releases, experimental (2026-12-04)

**Decided:** the port accepts the three cartridges (USA, Japan, Europe) with one binary, through
the decomp's run-time map (jp-2..jp-5/eu-1, pin d6bd7e4 since jp-5 (was a974313): `src/release.c`, `map/jp_map.txt`,
`map/eu_map.txt`). Details and the list of what is off: docs/releases-jp-eu.md.
- **Loading** (`port/rom.c`, `port/rom_release.c`): the release by SHA-1; a 512-byte copier header
  dropped (size % 1024 == 512); the map built into the program at configure time (the decomp's
  text, so a packaged build needs no `extern/`), read strictly (order, overlap, bounds, the exact
  kind word), its `# fnv1a` checked against the ROM, the header's region byte as a cross-check;
  then `g_rom_pieces` / `g_release` set. The USA ROM sets nothing: every map function is the
  identity, so the USA game cannot change (the whole suite: 205/205 at 014e54f on the unmodified
  port; then the merged tree at a974313 with main's QoL, 213 tests).
- **One rule for the port's own ROM reads: mirror the decomp's routine that reads the same
  place.** A place the code names goes through `tg3000_rom(BASE)` and is then indexed; a pointer
  out of ROM or work RAM is used raw; a code word read back is compared through `code_us`. Where
  the decomp still uses a USA address (the same place in both maps), the port does too, so a
  helper never shows another number than the game uses.
- **Sources the decomp hands the platform** are the release's places; the catalogues stay keyed by
  USA places and match the key whose `tg3000_rom()` the source is, then a raw key, never the
  reverse map (`tg3000_rom_us` cannot undo the map's "nearest range below" guesses, and on JP the
  intro's `$8D:8000` lands on `$9E:8000`, the USA's armor list: a raw-first match would be wrong).
- **Where a source is not the USA's bytes**: read the release's own if the decomp does (blocks),
  else turn the feature off for that release and say so once on stderr (the Codes tab on JP, the
  skip bonus if its `ADC #` is gone, the intro band value on JP: the USA's `$FFFF`). USA-measured
  facts at start stop the port only on the USA ROM; on JP/EU they are noted and the port goes on
  where that stays memory-safe (the shop is then not drawn natively).
- **Experimental**, by the owner's word: neither cartridge was run here; the four release tests
  run where `input/TG3000_JP.sfc` / `input/TG3000_EU.sfc` exist and are skipped otherwise.

## JP/EU: the release tests pass; a screen not measured is skipped, not stopped (2026-12-04)

- **Europe, race 1:** not the inputs (race1.txt stays in step on the European cartridge: the same
  screens on the same frames), but the race's scroll tables, which point at bank `$83` rows the
  European ROM has one byte on. `race_screen.c` compares them with `tg3000_rom16($83:A5DC / A7D8 /
  A968)`, as the decomp's scroll_tables_build writes them. The ticker after race 1 is then the
  USA's picture, pixel for pixel.
- **Japan:** race1.txt starts a two-player race there (its championship submenu takes one Down
  less); `tests/movies/race1_jp.txt` is race1.txt without that Down, and reaches the USA's race 1.
- **The owner's rule for the Japanese screens:** only measurements on that cartridge, keyed by
  release; never a fallback that draws what the game uploaded (that would be a generic renderer).
  Until a screen is measured, on JP/EU a measured fact that misses while a native screen is picked
  or drawn skips that screen (black), noted once, and the game goes on (`frame.c`: `port_fatal`
  returns to the frame's screen pick by `longjmp`, only on JP/EU and only inside the pick and
  draw; it never unwinds the game's C). On the USA ROM the guard is never armed. Skipped on JP
  today: the menu screens, the intro, the shop, the race, the ticker (docs/releases-jp-eu.md).

## The race's road drawn by a shader (GPU phase 3, QoL, 2026-12-05)

**The goal:** at internal resolution 8x the CPU spent about 19 ms a picture on the larger road
(`race_screen_draw_hd`) and the 14 MB picture went up every refresh ("The GPU renderer and the
filters as shaders"). Phase 3 moves that drawing to the graphics card, for the one-player race on
the USA cartridge first. The 256x224 CPU picture is drawn exactly as before (every test reads it).

**Written before the code: the shader's inputs, all of them** (`port/video/shaders/race_road.hlsl`,
fed by `port/video/gpu_road.c` from `race_screen_gpu_facts`, which reads only what
`race_view_draw`'s pass for the 256x224 picture recorded, the same facts `race_screen_draw_hd`
uses):
1. **The 256x224 picture** the CPU drew (the texture every renderer shows already).
2. **The plain-road mask**, 256x224: 1 where that pass drew a road pixel with no HUD and no
   object over it (`g_hd_road`), else 0.
3. **The rows**, one entry per screen row (224): whether it is a road row (from the race's first
   band down); the second road's span on that row (window 1 = window 2, `wl..wr`: BG2's road
   inside, BG1's outside); for each of the two roads, the road picture's column (0..1023) and line
   (0..383) on that row, and, where the next row continues this one (both road rows, the same
   span, the line going on by 0 to 8), the steps to the next row's column (-512..511) and line
   (0..8); and the row's band colours: the four colours of each road from the band list
   (`race_bands_read`, `bands_merge`'s layout), converted to 24 bits and brightened by `$014B` on
   the CPU.
4. **The two road pictures**, 1024x384 each, of road colour numbers 1..4 (0: a cell the port does
   not draw this way), decoded on the CPU once per race load from the race's road map rows 0-23
   (track_backdrop_load's slices of `$98:9FEB`, captured by assets.c) and the road's tiles read
   from the player's ROM at run time (16x16 cells from tile `$080`; BG1's palette 2, BG2's
   palette 3). No map word, tile or palette goes to the graphics card.
5. **k** (2..8) and the target's size (256k, 224k), a uniform.

**What the shader does** (`race_screen_draw_hd`'s loop, line for line, integer maths, C's
truncating division): for the output pixel (X, Y), y = Y / k, s = Y % k, x = X / k; outside a road
row or the mask, the 256x224 picture's pixel; otherwise the road r = (x in wl..wr) ? the second :
the first, H = column * k + (continued ? step * s : 0), line = line + (continued ? dl * s / k : 0),
the colour number n = road picture r at (line, ((X + H) / k) & 1023), and the row's band colour n
of road r.

**Why it cannot draw another game** (the owner's rule: no model of the CPU, PPU, SPC700/S-DSP or
DSP-4; a renderer that would show another SNES game handed its memory is an emulator):
- It has no tile map, no tile graphics, no palette, no layers or priorities, no sprites, no
  windows, no colour maths, no Mode 7: none of a console's picture parts. Its only picture is two
  fixed 1024x384 pictures of four colour numbers, which the port builds only from TG3000's road
  (`race_build`'s road tiles and `assets.c`'s captured road map, recognised by the measured
  layouts), with the TG3000 sizes (1024 columns wrapping, 384 lines, two roads, one span a row,
  the join rule) fixed in the HLSL.
- Everything that is not plain road (the sky, the horizon, the HUD, the cars and objects, the
  rows above the first band, the split, the VS race) comes from the 256x224 picture drawn by
  `race_screen.c`, the port's TG3000-only race drawing: handed another game's memory it is never
  picked (`race_screen_active` needs the race NMI's vector `$85:8377` and the race's pieces from
  `assets.c`) or it stops (`race_stop`) on the first layout not measured. Without it the shader
  has no input at all.
- The rows are named race facts (the road entry of `scroll_tables_build`'s table, the second
  road's window span, the band list's colours) produced by that pass, not register values.
- **The resemblance left, for the owner's veto:** "a picture moved by an amount per row" is what
  any raster scroll effect is. What keeps it from being a general one is that the picture, its
  size and depth, the two roads, the span and the join rule are TG3000's road and nothing else:
  a general background would need the map, the tiles, the palettes, the priorities and the other
  layers, and none of them is an input.

**Falls back to the CPU road** (`race_screen_draw_hd`, as before) for that picture, never a stop:
the classic renderer; the GPU renderer's start failing, or the road shader failing its start-up
probe (drawn once, read back); internal resolution off (k < 2); the split race (mode 1) and the
VS race; the Japanese and European cartridges (no internal resolution there yet); a road row
above the first band; a road picture cell the port does not draw on a line a road row reaches in
that picture; any SDL call failing.

**The reference stays the CPU picture.** Acceptance: `--gpu-road-check K` draws every one-player
race picture both ways at K (the CPU's `race_screen_draw_hd` into memory, the shader into a
render target read back) and counts the pixels that differ (the tolerance: 0).

**Built** (2026-12-05): `race_screen_gpu_facts` (race_screen.c) gives the inputs above; the road
pictures are decoded again whenever the race load, the road tiles or the captured road map rows
change (compared byte for byte), and a line holding a cell not drawn this way is marked, so a
picture whose road rows reach one goes to the CPU. `gpu_road.c` sends the rows (16 texels a row:
flags and span, each road's column and line, steps, then the 4 + 4 colours), the mask and, when
they changed, the road pictures (one 1024x768 texture, 3 MB once per race) as ARGB8888 textures
bound as the render state's own samplers (slots 1-3 after the picture), draws the 256x224 picture
through `race_road.hlsl` into a 256k x 224k render target and hands that target to the filters
(unchanged). At the GPU renderer's start the shader draws made-up facts (no game data) at k = 3
and every pixel read back must equal the same rule worked out in C; a failure there prints "GPU
road: its probe failed" and the CPU road draws (the renderer stays). `--gpu-road off`
(developers) keeps the CPU road; the debug report's header records `gpu_road=on|off`.
- **Save states:** the road pictures are a cache of the presentation, not game state: kept out of
  the saved sections (`PORT_UNSAVED`, the 768 KB pictures allocated, so no slot carries them),
  keyed by the road map and road tiles they came from (compared byte for byte at each picture,
  so a load that brings back another race's road decodes again), and their id only counts up,
  so `gpu_road.c` never takes another race's pictures, already on the card, for the loaded ones.
  `gpu_road.c` is not a saved module (its textures and render target are SDL's).

**Checked: the shader against the CPU road** (`--gpu-road-check K`; tolerance 0; RTX 3080):

| movie | K | backend | race pictures | by the shader | pixels differing |
|---|---|---|---|---|---|
| shop_lvl5 (to 5300) | 8 | Direct3D 12 / Vulkan | 300 / 300 | all | 0 / 0 |
| pause_hold | 4 / 3 | Direct3D 12 / Vulkan | 300 / 300 | all | 0 / 0 |
| infra_race | 6 | Direct3D 12 | 1165 | all | 0 |
| shop_2ae0 (to 34000) | 4 | Vulkan | 24446 | all | 0 |
| race_lost (to 21000) | 3 | Direct3D 12 | 12684 | all | 0 |
| engine_race | 5 | Direct3D 12 | 5602 | all | 0 |
| autopilot_60k (to 30000) | 2 | Vulkan | 8154 | 8128 | 0 |

The 26 autopilot pictures not by the shader are a split-race (mode 1) demo: the CPU drew them, as
it does the whole of split_hold (300 of 300 at 4x) and the VS race (vs_menu, 300 of 300), each
compared at 0 pixels too. The star-name movies (star_*.txt) end before their race starts, so they
add nothing here. The two other declines (a road row above the first band, a row reaching a
road-picture cell not drawn this way) never happened in these pictures: those branches are not
exercised. Tests: `game_race_gpu_road_check_8` (shop_lvl5) and `_4` (pause_hold), 300
pictures each, all by the shader, 0 pixels; run one at a time (`RUN_SERIAL`), skipped (77) where
there is no video or no GPU renderer; a GPU renderer whose road shader does not start fails them.

**Measured** (the table's method in "The GPU renderer and the filters as shaders":
`--present-timing 5000 250`, shop_lvl5, `--fast`, a 2048x1900 window via `--menu-capture`, the
picture at 8x, sharp, RTX 3080, three runs each, other programs running; "upload" now also holds
the GPU road's facts, their upload and the draw queued):

| internal 8x, sharp | upload | present | total (wall) | process CPU a refresh |
|---|---|---|---|---|
| before: classic (Direct3D 11) | 1.5-2.3 | 0.6-0.9 | 2.2-3.2 ms | 14.7-18.4 ms |
| before: GPU, Direct3D 12 | 3.3-4.9 | 0.9-1.6 | 4.2-6.6 ms | 14.4-20.6 ms |
| before: GPU, Vulkan | 3.5-3.6 | 1.3-1.6 | 4.9-5.4 ms | 20.4-21.9 ms |
| after: classic (Direct3D 11, the CPU road) | 1.6-1.9 | 0.7 | 2.3-2.7 ms | 14.6-16.1 ms |
| **after: GPU road, Direct3D 12** | 0.9-1.2 | 0.8-1.0 | 1.7-2.2 ms | **1.9-2.9 ms** |
| **after: GPU road, Vulkan** | 0.7 | 0.9 | 1.7-1.8 ms | **3.5-3.9 ms** |

One run each besides: the GPU renderer with `--gpu-road off` at 8x, Direct3D 12 20.5 ms and Vulkan
22.4 ms a refresh (the old path); and 1x (no internal resolution), classic 2.7 ms, Direct3D 12
2.6 ms, Vulkan 3.0 ms. **It paid off:** on the GPU renderer the CPU time a refresh at 8x fell from
about 14-22 ms to about 2-4 ms, the 1x figure: the larger road and the 14 MB upload are gone from
the processor (the CPU still draws the 256x224 picture, as every test needs). The classic renderer
is unchanged (it never draws the road by shader).

**Checked besides:**
- **The window**, not only the render target (`--menu-capture` at frame 5000 of shop_lvl5, 2048x1900,
  8x): sharp on Direct3D 12 and on Vulkan with the GPU road against the classic renderer's capture
  (the CPU road), 0 of 3891200 pixels, both for the bar's capture and the Game menu's; smooth (the
  sampler reading the render target) the same, 0 pixels.
- **Save states:** `--state-test 8000 11800` (race to race) and `--state-test 1300 9100` (saved in
  the shop, loaded in the race after it) on shop_lvl5 with `--gpu-road-check 2`: PASS, and 7367 and
  13578 race pictures by the shader, 0 pixels.
- **The probe failing** (a temporary build that counted one pixel wrong, not committed): on Direct3D
  12 and on Vulkan it prints "GPU road: its probe failed", the renderer stays and the CPU road
  draws: the window's capture equals the classic one (0 pixels); `--gpu-road-check` then fails
  (exit 1, "the road shader did not start"). With no GPU renderer (`SDL_GPU_DRIVER=nosuchdriver`)
  `--gpu-road-check` exits 77 ("no GPU renderer here; skipped").

**Not checked:** a weak or integrated GPU (the goal's machines: measured only on an RTX 3080), an
old Windows 10's Direct3D 12, the GPU road on Linux's Vulkan (on the Linux test machine SDL's GPU
renderer does not start, the window falls back to the classic one, OpenGL there: "renderer opengl,
no GPU renderer here; skipped", its two checks skip), the split and VS races and the JP/EU
cartridges by shader (they fall back), a window resized or minimised while racing on the GPU road,
a player's session by hand (only movies), the scanlines and CRT filters reading the GPU road's
target (sharp and smooth only), the GPU's own time per picture (only the CPU's and the main
thread's wall time were measured).

## Players 3 and 4 (the multitap) (2026-12-05)

The game's VS MODE takes up to four players through the SNES multitap in port 2. The port now
feeds players 3 and 4 at the level it already fed controller 2: the pad values and presence the
decomp's C reads, nothing below that.

- **What the game reads** (decomp `src/pads.c`, `src/menus.c`, pin d6bd7e4):
  - `pads_read` ($83:86FF) keeps five (held, pressed) word pairs: `$000C` controller 1
    (`input_pad1`), then `input_multitap_pair(0)`'s first line to `$0010` (player 2), its second
    line to `$0014` (player 3), `input_multitap_pair(1)`'s first line to `$0018` (player 4) and
    its second to `$001C` (a fifth pad).
  - A pad is present when its low nibble is 0: `pads_read_pair` ORs into bit 0 the inverse of that
    line's 17th read (`tail`), which a plugged-in standard controller answers with 1. An absent pad
    reads held = pressed = `0001`. The C has no separate multitap detection.
  - `pads_present_count` ($8A:A005, every menu frame through `menu_vblank`) counts pads 1-4 (never
    `$001C`) into `$0158` and a mask into `$0156`; `menu_items_mask_apply` shows that many VS counts
    (1-4 PLAYERS: the others are dimmed and skipped); `vs_players_set` ($8A:A558) stores the chosen pads at bits 4-7 of `$03DC` with
    mode 2. The VS screen, the race and its pause read each player's own pad words
    (`$000E/$0012/$0016/$001A`, `$000C/$0010/$0014/$0018`).
- **What the port answers** (`input.c`, `input_multitap_pair`):
  - Neither player 3 nor 4 plugged in: the old answer byte for byte (pair 0: player 2's 16 bits,
    tail 1; pair 1: `$FFFF`, tail 0; all 0 without player 2), so every existing movie and memory
    comparison is unchanged.
  - Player 3 or 4 plugged in (a multitap): pair 0 is player 2 on line 1 and player 3 on line 2,
    tail = player 2 | player 3 << 1; pair 1 is player 4 on line 1, nothing on line 2, tail =
    player 4. A pad that is not plugged in reads 0 with tail bit 0, the encoding the port already
    used for an empty port. No latch or I/O-line state is modelled.
  - "Plugged in" is a player having a controller (`[players]`), or a test saying so.
- **Settings:** `SETTINGS_PLAYERS` is 4: `[pad3]`, `[pad3_alt]`, `[pad4]`, `[pad4_alt]` and
  `[players] controller3/4` (auto, none or a device). Players 3 and 4 have no keyboard. Assignment
  is unchanged: device choices first, then `auto` takes the first connected controller no other
  player holds, players in order; a player keeps its controller while it stays connected. A file
  without `[padN]` / `[padN_alt]` gives that player `[pad]` / `[pad_alt]` (the rule `[pad2]` already
  had). The `[players]` lines no longer also warn "unknown button" (a missing `continue`).
  - **Checked:** a scratch loader (outside git) built against HEAD's `settings.c` and the new one
    read two old files (a customised `[pad]`/`[pad2]` with device strings, and one without
    `[pad2]`): players 1-2 and every other setting equal; saved by the new code and reloaded: all
    four players equal.
- **The in-game menu:** a button held when the menu or the password typer lets go stays hidden
  for all four players. The controls editor's switch is Player 1 | 2 | 3 | 4: beside the tabs,
  narrower segments there while "Player 4" still fits, else on a line of its own, and "P1".."P4"
  when even that is too narrow (a fallback no captured size reached). A controller another player
  chose is marked with that player's number and refused. `--menu-capture` adds the editor with
  player 3 and player 4 selected; looked at in 512x471, 768x707 and 1920x1080 (one row beside the
  tabs), 400x380 and 256x250 (the switch on its own line), local scratch only.
- **Movies and reports:** `<step> 3:<buttons>` and `<step> 4:<buttons>` lines; `# pad3: present` /
  `# pad4: present` plug those players in for a replay (absent by default, unlike pad 2, which the
  bench always has). `--debug-report` writes `# pad2:`, `# pad3:`, `# pad4:` headers and `3:`/`4:`
  lines. `--pads-trace` (tests) prints the five held words and `$03DC` whenever they change.
  **Checked once by hand:** `vs_four_players.txt` run with `--debug-report`, its `inputs.txt`
  (`# pad3: present`, `# pad4: present`, the `2:`/`3:`/`4:` lines) replayed: the same pad words,
  `$03DC` = `$00F2` and the same picture hash at frame 1990.
- **Tests:** `tests/movies/vs_four_players.txt` / `vs_three_players.txt` (inputs only, in git):
  title, VS MODE, the counts list (1-4 PLAYERS lit), 4 (or 3) PLAYERS: `$03DC` = `$00F2` (`$0072`);
  every player confirms its name and car on its own pad (the held words show each one's X);
  in the race players 3 (and 4) alone hold X and their views move, players 1-2 stay at 0 (picture
  hashes at frame 1990). Negative control: the four-player movie without its two headers shows 3
  and 4 PLAYERS dimmed (`menu_item_colour_set`'s bit-7 colour; the cursor skips them), `$03DC`
  stays `$0100` and frame 1990 is the options screen (no match).
- **Not checked:** no real third and fourth controllers were connected (only scripted presses); the
  automatic assignment with four physical controllers, a controller plugged or pulled mid-race, and
  two players choosing identical controllers (one shared GUID) are untested. The race with four
  human players was not compared with the original (the bench has no multitap); its pictures are
  the port's own run.

## Menu review before the release (2026-12-05)

The owner approved the first release on one condition: a patient review of the menu at many
window sizes, because "it gets a bit glitchy when the mouse passes over the options, sometimes".
Done with `--menu-capture`'s new mouse scripts (below), at 256x250 (1x), 400x374, 512x474,
600x900, 768x704, 1024x936, 1280x720, 1700x500, 1920x1080, 2560x1440 and 3840x2160, each refresh
traced and the frames looked at as pictures; then the same scripts on a build of the menu before
this review (only the harness added), for comparison. The look is unchanged. **Found and fixed
(`port/platform/overlay.cpp`):**
- **Two rows lit, or a row the mouse never touched.** A row was lit when under the mouse *or*
  when it held ImGui's keyboard cursor (NavId), whether that cursor was shown or not. ImGui puts
  its cursor on a dropdown's first row when the dropdown opens and moves it only for some rows
  (not for sub-menu rows, not for disabled ones), so: the first row lit as soon as a dropdown
  opened with a click (Pause game, Secret bonuses with its explanation, About), the last row
  passed stayed lit while the mouse was on a separator, a note, a disabled row or a sub-menu row,
  a sub-menu's first row lit while the mouse was still in its dropdown, and moving down lit the
  old and the new row for a refresh. Now one rule (`row_hot_now`), decided once at the refresh's
  start: while ImGui shows its cursor (a key or the d-pad moved it), the cursor's row as the
  refresh began; otherwise only the row under the mouse. The mouse moving or clicking hides the
  cursor. F1 / Guide also tell ImGui to ignore a resting mouse until it moves (its stale position,
  now also refreshed when the menu starts drawing after being hidden, could open a sub-menu).
  A sub-menu's row stays lit while its sub-menu is open, in grey while the mouse is on another
  row of the same dropdown on its way there (ImGui keeps the sub-menu open meanwhile).
  In the controls editor the same rule for the tabs, the player switch and the cells, and the
  bar's Resume.
- **The explanations beside the rows** flashed on and off as the mouse crossed the rows (every
  row with one showed it at once), took their size a refresh late (ImGui tooltip windows measure
  themselves first; their wrap width was also not the one measured, so the box could run past the
  window's bottom), merged into one box when two rows asked in a refresh, and showed over an open
  sub-menu (a sibling row's box covered the sub-menu the mouse was going to). Now drawn by us,
  once a refresh, measured and wrapped the same way (`draw_tip`): beside the dropdown, else under
  or over the row (never on it); with the mouse after it rests on the row 0.4 s (0.15 s right after
  another explanation); at once for the keyboard's or the controller's cursor; never while a
  sub-menu of that dropdown is open. **This replaces** "a row's longer explanation shows beside the
  dropdown while the row is under the mouse or the cursor" ("Every option in the bar's dropdowns").
- **Sub-menus over their dropdown.** With no room on either side ImGui opens a sub-menu over its
  dropdown from the row's left: at 2x and 3x, Race > Speed units and Race pacing covered the rows
  under them (the mouse going down was caught in the sub-menu) and Extras > Secret bonuses covered
  all of Extras (161-266 pixels over, measured). A sub-menu's rows are now no wider than the
  larger side's room (cut with "..." as before), so it opens beside; only in a window too narrow for
  even 160 units (1x, up to about 400 wide) does it open over the dropdown, on its right part (the
  hints), so the labels stay in sight and under the mouse (ImGui's sub-menu overlap, its style's
  inner spacing, set for that one call). At 1x a sub-menu of a dropdown that itself reaches the
  window's right edge (Extras > Secret bonuses) still covers it: there is no room at all. Reset
  game's sub-menu now asks "Start the game over?" above "Yes, start over": at 1x, where it opens
  over the dropdown's right part and is pushed up a little to fit, most of the Reset row's height
  lands on the question, not on "Yes" (measured: Reset game 204-230, the question 194-220, Yes
  220-246, both only right of x 101), so a click on the right of "Reset game" seldom resets. The
  first time ever a sub-menu opens there, its first visible refresh is placed by an estimate of
  its width and moves about 20 pixels on the next.
- **A blank refresh when menus switch.** ImGui hides a menu the refresh it opens (to measure it),
  and going left along the bar it closed the open dropdown before drawing it: one or two refreshes
  with no dropdown (a flicker along the bar and between sub-menus), and the new menu could not be
  hovered until the refresh after. A menu shown before now opens at its last size, visible at once
  (`drop_size_before` / `_after`; ImGui fits it again from the next refresh), and a label left of
  the open one opens after the open dropdown has been drawn.
- **The bar's labels.** ImGui's hit box for a label was the text's height plus spacing (4-6 pixels
  dead at the top and bottom of the bar: the very top of a fullscreen window did nothing) and 12
  units each side even where a narrow window draws the boxes smaller (1x: the neighbour's label
  lit). The box is now the one drawn, the bar's whole height. A dropdown is wider than its label,
  so a mouse going from the label to a row on the right crossed the next labels and switched to
  them: while the mouse moves down toward the open dropdown the other labels are passed over, and
  with a dropdown open a label takes over only after two refreshes under the mouse (no flash of the
  dropdown of a label merely crossed; the price: going along the bar, each label lights and opens
  one refresh later, about 17 ms). With none open a click opens at once, as before.
- **Mouse events.** The mouse entering the window was not given to ImGui while only the bar is
  shown; the backend then dropped a mouse that left over the bar's top edge and came back in the
  same refresh (no label lit, a click lost until it moved). SDL drops the click that brings the
  window to the front (`SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH`, now on): a click on the bar of a window
  in the back did nothing the first time.
- **The first row and the second overlapped by half a pixel** with an odd font size (13: 1x and
  2x; 33: 8x and up): the dropdown's top padding was half a pixel off the rows' whole pixels, and
  on that line both rows lit. The padding is now whole pixels.
- **The controls editor:** a single click on a cell started listening for a key (ImGui reports the
  click on its release, when it is no longer "clicked", so it was taken as Enter); it now only
  selects, and a double click or Enter / A rebinds, as README says. The selection followed the
  mouse over the table (ImGui moves its cursor to the cell under the mouse); now only a click, a
  key or the d-pad selects. Delete clears the selected cell (not while a confirm box is up). Two
  neighbouring cells (and tabs, player buttons) lit with the mouse in the gap between them (ImGui
  pads each hit box by half the item spacing); their hit boxes are now the boxes drawn.
- **Looked at and fine:** the menu is drawn once every refresh (60 a second, the pause's loop
  included), after that refresh's events; the picture's redraw does not touch it; the window has
  no high pixel density (no `SDL_WINDOW_HIGH_PIXEL_DENSITY`), so window units are pixels; IDs of
  rows whose text changes are fixed (`##` ids or constant labels); dropdowns taller than the
  window scroll (1700x500).
- **Developers:** `--menu-capture`'s `mouse_*` steps move and click the mouse through SDL's own
  event queue, a refresh at a time (`mouse_script_tick`; commands in overlay.cpp, targets by the
  row's or label's name, so a script runs at every size), and write `DIR/trace.txt`: per refresh the
  mouse, the rows lit, every row's box, the explanation's box and the open menus.
  `TG3000_MENU_CAPTURE_ONLY=PREFIX` runs only the steps named so; the scripts go on while paused
  (frame.c's pause loop ticks them). Pictures and traces stay in a scratch folder, never in git.
- **Not checked:** a real mouse and its feel (only scripted moves, one position a refresh); a real
  high-density display; macOS; a touch screen or pen; the menu in a real fullscreen window (only
  windows of fullscreen sizes); a controller (scripted keys only). **From reading the code, not
  reproduced** (a hidden capture window cannot be behind another, and the scripts never put the
  mouse at y 0 or between two narrow labels): the click that brings the window to the front, the
  bar's top edge and the 1x labels' boxes, and the mouse position refreshed when F1 opens the menus
  with the bar hidden.

## 3D mode (experimental) (2026-12-07)

**The owner's wish:** the race seen as a real 3D scene instead of the SNES's flat road picture,
opt-in and off by default. This section was written before any code (step 1): what the game itself
computes each race frame that a 3D scene can be built from, what is exact and what is guessed, the
phase 1 scope, the approach, and why it cannot draw another game.

**What the game computes, from the decomp's C (pin `d6bd7e4`) and measured through the port**
(a temporary print in race_screen.c, removed: shop_lvl5 frame 5000, autopilot_60k's races to frame
40000, the `second_road` hand-over picture; the ROM table read from the player's cartridge):
1. **The road, already in the game camera's own space.** The race's road is not a stored map: each
   frame `road_rows_build` ($82:DFAD) keeps the rows the player is crossing (heights, curves and
   widths in `$7E:3AEC-$402C`, from the segment table at `$84:0000` and the track's row table), and
   `road_rows_project` ($85:B3D7, the DSP-4's road command, native C since `dsp4-01t`) walks 27
   rows ahead of the camera. Per row slot k (2, 4 .. `$0190`-2) it stores: `$34EC+k` x, the camera's
   sideways place from road 1's centre; `$36EC+k` e, the camera's height above the road there;
   `$38EC+k` h, the row's scale from the ROM table `$83:ACEC` by its distance; `$39EC+k` d, the
   distance (rows 128 apart, the first at 128 less the player's place in its row); `$35EC+k` and
   `$37EC+k` the projected x and line. The command's own maths (dsp4.c, `dsp4_road_row`): the
   sideways place x and the height e are second sums of the rows' curve (`$3AEE+t`) and slope
   (`$3B6E+t`) words, t the row's track index ((`$0226` x 2) & `$3E`, then 2 a row). **Measured:**
   the screen line of a row is 169 + e x h / 32768 (each row's band in the band list starts on that
   line: 4 of 4 and 12 of 12 rows in two pictures) and its road centre column is 128 - x x h /
   32768 (the road picture's centre column 511.5 shows at 128 + `$0180` - 384); the table h is
   4,983,000 / (d + 152) within 0.3% over its whole range (d 2 .. 3582). So a row is the camera-space
   point **(X, Y, Z) = (-x, -e, 152 x 32768 / h)** seen through a pinhole of focal length 152 pixels
   with its centre at column 128, line 169: the game's road is a true perspective of a 3D ribbon,
   and these three numbers per row are its centre line. The camera is 51 units above the road (e at
   the first row on the flat) and looks level.
2. **The second road** (`road_rows_project2`, DSP-4 `$07`): per slot `$356C+k` its x (road 1's plus
   the offset `$3DEC`), `$376C+k` its e (road 1's in every race: the window command stops on
   unequal lines, `tg3000_unported`), and its visible span, the window command's edge words
   `$3F6C+t` (left) and `$3C6C+t` (right) around its centre, in the same world units (dsp4.c,
   `dsp4_window_row`: window edges 127 - p2 + left x h / 32768 .. 129 - p2 + right x h / 32768).
   On track `$00` it shows in about two thirds of the pictures (autopilot_60k: 5,432 of 8,000), most
   of them as a zero-width span (edges 0 and 0: the window's two pixels at the road's centre).
3. **The colours per row:** a row that draws lines gives one band of the band list (`$00BE`,
   `$0486`), whose four colours are 8 bytes of bank `$90` named by `$3CEC+t` (road 2's by
   `$3FEE+t`, bank `$90` or `$7E` by its sign); the stripes are the rows' alternating pointers. With
   the Infra-Red item (`$01E4` not negative) they are blended toward one colour by the row's weight.
   `$014B` is the brightness.
4. **The road's width and lanes:** the road picture the port already decodes for GPU phase 3
   (`race_gpu_pictures`, from the race's road map rows and road tiles read from the player's ROM):
   1024 x 384 colour numbers, 1 grass, 2 the rumble edge, 3 asphalt, 4 lane lines. Lines 0-191 are
   a four-lane road, lines 192-383 a two-lane one, each line the same road at scale (line + 1) / 192
   around column 511.5 (measured: line 144's rumble edge 190 columns from the centre, line 96's 127,
   line 48's 64); lines 191 and 383 are scale 1, one column per world unit. A row's lines take the
   second road kind when its word `$3BEC+t` adds 192 (only 0 was seen on track `$00`).
5. **The cars and the roadside objects** are placed by the game in the same projection
   (`car_sprite_head`: the car's sideways place `$FAB4+car`, its row's line and scale; the objects
   from the track's object table `$7E:8CB3`, their x the top of a 12-bit value) and turned into
   sprite-table entries from DSP-4 parts lists. The port draws that sprite table already
   (race_screen.c), from drawings uploaded from the player's ROM.
6. **The sky and the horizon** are the rows above the first band: a sky colour, the track's horizon
   picture (its tile set from the ROM, scrolled by the game) and, between it and the road, grass
   rows; the CPU picture has all of it. Time of day: the track's palettes (`track_palettes_load`)
   and band colours, already in the colours above.
7. **Speed and steering** (`$020E/$0210`, the car's frame) are in game memory too; phase 1 does not
   need them (the camera follows the game's camera, which already follows the car).

**Known exactly:** the road's centre line, height and depth at 27 rows, road 2's centre and span,
each row's colours, the road's cross-section (lanes, edges, grass), the brightness, the camera's
focal length and centre. **Approximated:** between two rows the road is a flat quad (the game
interpolates lines linearly too); before the first row (under and behind the game's camera) the
first two rows' line continued straight; past the 27th row nothing (the sky picture); rows hidden
behind a crest are drawn with their own colours (in 2D they are hidden); road 2's span is taken in
world units without the window's extra 2 screen pixels, so a zero-width span draws nothing; the
cars and objects are flat cards at the depth of their bottom line on the road, made from the 2D
sprites (below); text drawn as sprites (none of the race's own messages was checked) would become
cards too.

**Phase 1 scope:** the one-player race only, the USA cartridge, the GPU renderer only; off by
default. Drawn: the road (both roads, lanes and edges, each row's colours), the ground (the road
picture's grass colour of the row, out to the screen's sides), the sky (the CPU picture's rows
above the road, behind everything), the player's car, the opponents and the roadside objects as
camera-facing cards, and the HUD on top in 2D as now. **The camera:** the game's own camera (focal
length, centre, height, sideways place, all from the rows) moved back and up and turned a little
down, a chase camera; at zero offset the 3D picture lies over the 2D one (a self-check).

**The approach:**
- `race_screen.c` gains `race_screen_3d_facts`: from the game memory of the last one-player
  picture (the same draw point, after the NMI) the rows above (points, colours, road kind, road 2's
  span), the first band's line, and three 256x224 layers of the picture it drew: the objects
  (sprite pixels that won, with their colours), the HUD (BG3 pixels and the minimap's two dots, the
  first two sprite entries of tile `$0FD`, minimap_car), and the background (what lies under the
  objects, recorded in the same pass; under HUD text the nearest background pixel of the row). The
  sprite table's entries on screen are grouped where their boxes touch; each group is one card: its
  box cut from the objects layer, placed at the depth where the road is on its bottom line (the rows'
  lines, 1/Z linear between them), its size the box's at that depth. It never stops the game: any
  state it does not know gives false and a reason.
- `port/video/gpu_race3d.c` draws them with SDL's GPU API on the GPU renderer's own device: a
  vertex and a fragment shader of our own (`shaders/race_3d.hlsl`, compiled by `tools/shaders.sh`
  to SPIR-V and DXIL, blobs in git), two pipelines (the scene with a depth buffer; the 2D sky and
  HUD without), our own command buffer (vertices and the layers uploaded, one render pass, 4x
  multisampled where the device can), into a 256k x 224k texture (k the window's whole scale) that
  the picture filters then show as any picture. The road is plain coloured triangles: per strip
  between two rows, one quad per run of equal colour numbers of the cross-section (about 20 runs),
  the row's colours; no texture of the road reaches the graphics card.
- `frame.c`: in a player's window, a one-player race picture with `[video] race_3d=on` asks
  gpu_race3d for its texture; NULL draws the picture as today.

**Why this cannot draw another SNES game** (the rule: no model of the CPU, PPU, SPC700/S-DSP or
DSP-4; video code that would show another game handed its memory is an emulator):
- The scene is built from TG3000's own race variables by name (`$34EC`-`$39EC`, `$356C`, `$376C`,
  `$3C6C`/`$3F6C`, `$3BEC`, `$3CEC`/`$3FEE` with bank `$90`, `$0190`, `$0226`, `$00BE`, `$014B`), the
  ones `road_rows_project` and `road_rows_project2` write, through race_screen.c, which runs only in
  a TG3000 race (`race_screen_active`: the race NMI's vector `$85:8377` and the race's pieces that
  assets.c recognised in this cartridge) and whose drawing stops on any layout it has not measured.
  Handed another game's memory nothing is picked; and if forced, the numbers would be meaningless
  there (no other game keeps a road's camera-space rows at these addresses).
- The 3D code has no tile map, tile, palette, layer, priority, window, colour maths, scroll register,
  sprite attribute table or VRAM among its inputs: it takes points, colours and three finished
  256x224 layers of the picture race_screen.c drew. The shaders take positions, colours and one
  texture of those layers; nothing in them knows a console.
- The DSP-4's projection is not run again or modelled: the game's own C ran it; the 3D side reads
  its results (the rows) and projects them with its own camera.
- **The resemblance left, for the owner's veto:** "points along a road, projected" is what any 3D
  racer does; what makes it TG3000's is where the points come from (the road command's answers at
  their addresses) and the constants (152, 169, 128, the road picture's 191/383 lines and centre
  511.5) fixed in the code.

**Falls back to the picture as today** (one line in the debug report with the reason, never a
FATAL), for that picture: the option off; the classic renderer or no GPU renderer; the GPU pipeline
failing at start; the split race (mode 1) and the VS race; the JP and EU cartridges; a picture
race_screen.c did not draw lit (forced blank: black as today; a fade is drawn in 3D at the game's
brightness); any row whose numbers fall outside what was measured (h 0, a row count other than 27
or 28, a line add other than 0 or 192, road 2's height unlike road 1's); any SDL call failing.

**The game is untouched:** nothing here writes game memory or changes when the game runs; the
3D draw happens in present_frame after the 2D picture, which is still drawn (every test and the
fallback need it). New state is the presentation's (outside the saved modules or `PORT_UNSAVED`).

**Tests planned:** every existing test with the option off (its default): pictures unchanged;
`--race-3d-check N` (a hidden window on the GPU renderer, the movie's race pictures drawn in 3D, a
pass line once N were, none fallen back; 77 where no GPU renderer starts, as the GPU road checks);
determinism: game memory at the end of a race movie with 3D on equal to the run without it.

**Built** (phase 1, 2026-12-07): `race_screen_3d_facts` and `race_screen_3d_record`
(race_screen.c: the pass records each pixel's kind, and the background under an object, only while
frame.c asks; the buffers allocated, their pointers `PORT_UNSAVED`), `port/video/gpu_race3d.c` and
`shaders/race_3d.hlsl` (`race3d_vs`, `race3d_ps`; `tools/shaders.sh` now compiles an entry point
named `*_vs` as a vertex shader, the other blobs came out byte for byte the same), frame.c's
`race_3d_picture` in `present_frame` (before the internal resolution and the GPU road, which it
replaces for that picture), `[video] race_3d` (settings.c; `--race-3d`), the Video dropdown's
**3D race (experimental)** row (overlay.cpp, applied at once), the debug report's
`# video: race_3d=` header line and its `# 3d:` lines (port_report_3d: once each time the reason
changes, "the race drawn in 3D" or "the race shown in 2D: <why>").
- **The camera (the default, "chase"):** the game's pinhole (152, 128, 169) with the camera 200
  units back, 100 up and turned 10.5 degrees down: the road seen from above, its curves and hills
  in perspective, the player's car near the bottom of the screen at about 0.45 of its size in the
  game's picture, the horizon about 28 lines higher. Near plane 4, far 40,000; the road continued
  straight to 1,500 units behind the game's camera. **A first default** (110 back, 31 up, level:
  the car kept its line on the screen at 0.62 of its size) was dropped after the owner saw its
  pictures: they looked practically the same as the 2D ones (the same horizon, the car in the
  same place), so 3D did not show. The game's own camera stays for the self-check:
  `--race-3d-camera game` (developers; `chase` is the default; there is no menu row for it yet).
- **Corrected while building** (the design above, written before the code, said otherwise):
  1. Road 2's span: `$3C6C+t` is the screen's **left** edge and `$3F6C+t` the **right** one
     (dsp4.c's "right" and "left" name the halves of its window word, left << 8 | right, and the
     window's bytes are read low byte first: race_view_draw's `w1l`, `w1r`). Measured at shop_lvl5
     frame 4700: 25 and 263 around road 2's centre, the 2D windows 112..250 on line 199.
  2. Equal edges (the window's own 3 pixels at road 2's centre) draw nothing in 3D: they are no
     width in world units.
  3. Below the first row (its line down to 219) road 2 is taken from the 2D picture's own window
     on each line, back to the road at that line's depth: the window command's lines there did not
     follow the rows' edge words (frame 4700: the rows' span 25..263, but no window below line 199;
     frame 8300: a finish line drawn as road 2, white, across the whole screen from line 205 down,
     none on row 0's line 196). A window touching the screen's side goes on past it.
  4. The sky's bottom is put on a whole line (the game's line is 169 + the floor of e h / 32768).
- **The self-check:** with `--race-3d-camera game` the 3D picture (512x448, its pixel at the
  centre of each 2x2 compared) against the 2D one of the same frame (`--shots`): shop_lvl5 frames
  1700 to 8300 every 600 (12 pictures, the first race), **92.6% to 98.1% of the pixels the same**
  and 95.9% to 99.5% within 24 of 255 a channel; shop_2ae0 frames 17500, 20000, 25000, 27500 (two
  more tracks, a desert and a dark one with a blue lane of road 2): 96.2% to 98.5% the same,
  98.4% to 99.2% within 24. What differs: the road's edges and stripes by a pixel here and there
  (the game's picture lines are its own rounding of the scale; the 3D road is the true
  perspective of a ribbon of one width), the lane dashes nearest the camera, the cards' edges
  where two objects overlap. So the facts are the game's picture, and the chase camera moves only
  the point of view.
- **Coverage** (`--race-3d-check`, Direct3D 12, RTX 3080): shop_lvl5's first race, 6,789 race
  pictures, all in 3D; shop_2ae0 to frame 34000 (three races, three tracks), 24,446, all in 3D;
  infra_race to 40000 (the Infra-Red item: the colour road), 13,530 in 3D and 18 in 2D ("the VS
  race", the title's demo); autopilot_60k to 60000, 8,128 in 3D and 119 in 2D (the split race and
  the VS race of the title's demos). No other reason to fall back was met; those branches (a row
  count, a scale, a road width word, road 2's height, the rows against the band list) are not
  exercised.
- **Vulkan:** `--race-3d-check 300` on shop_lvl5 with `SDL_GPU_DRIVER=vulkan`: the probe passes,
  3,725 race pictures, all in 3D. With no GPU renderer (`SDL_GPU_DRIVER=nosuchdriver`, or a
  headless run) the check says "no GPU renderer here; skipped" and exits 77.
- **Cost** (the facts, the vertices and the upload and draw queued, the main thread, `--race-3d-check`
  at k = 2): 0.4 to 2.4 ms a picture, 0.4 (Vulkan) to 1.4 (Direct3D 12) on average over a whole
  run, other programs running. In a window (`--menu-capture` 1024x940, the picture at 4x,
  `--present-timing 5000 250`, shop_lvl5, Direct3D 12, one run each): the process's CPU a refresh
  3.06 ms with 3D on against 1.69 ms off, the whole refresh 3.59 ms wall against 1.84 ms. The GPU's
  own time was not measured. Seen in that capture: the Video dropdown's new row fits and the 3D
  picture lies below the bar as the 2D one does.
- **Tests:** `game_race_3d_check` (shop_lvl5 to frame 5300: the pass line at 300 race pictures, all
  in 3D) and `game_race_3d_memory_on` / `_off` / `_same` (shop_lvl5 to 9100, 3D on and off, both
  in the hidden window on the GPU renderer, `--wram-out 9000`: the 131,072 bytes the same; the
  `on` run must also end with no picture shown in 2D); all skip (77) where no GPU renderer starts
  (`tools/compare_memory.cmake` skips when a file is missing), one at a time (`RUN_SERIAL`).
  Every other test runs with the option off (the default, and `--frames`/`--movie` runs never read
  `tg3000.ini`) and is unchanged.
- **The rule, as built (added to the veto list):** besides the rows, two of the facts are read
  from what race_screen.c's 2D drawing reads, in race_screen.c (TG3000's race code), not in the 3D
  code: (1) the cards come from the race's sprite table as the NMI sent it (each entry's place,
  size bits and tile, the first two of tile `$0FD` taken as the minimap's dots), grouped by their
  boxes; (2) road 2 below the first row comes from the 2D picture's window bytes on each line
  (HDMA 4's table, as race_view_draw reads it). Both are this game's tables in the layouts the 2D
  drawing already reads and stops on; gpu_race3d.c and the shaders still take only points, colours
  and the three finished layers.
- **Limits in the code, against the design text:** the row count accepted is 8 to 32 (27 and 28
  seen), the scale 256 to 32768 (1,333 to 32,341 in the ROM's table).
- **Also checked:** a run that reads `tg3000.ini` (a hidden `--menu-capture` from the boot) wrote
  `[video] race_3d=off`; set to `on`, the next run's Video dropdown showed the row ticked. A
  `--debug-report` run (autopilot_60k to 20600, `--race-3d on`) wrote `# video: race_3d=on` in the
  header and `# 3d: the race drawn in 3D at frame 8040`, `# 3d: the race shown in 2D: the split
  race (mode 1) at frame 20366`; replayed with `--movie inputs.txt`, picture 9000's hash equals the
  original movie's (the lines are skipped). The pixel kinds, the minimap boxes and the bands the
  facts use are presentation state, allocated or `PORT_UNSAVED`, outside the saved sections.
- **The suites:** Linux (the test machine, the tree of the phase 1 commit): 251 tests, 245 passed,
  the 6 GPU ones skipped (no GPU renderer there: the two GPU road checks and the four 3D tests).
  Windows: the full suite was stopped by the session's memory guard at 184 of 251, 184 passed and
  none failed (every `game_picture_race_*` test among them); the 67 not run (the 47 track races,
  six star races, the JP/EU release tests, the GPU road checks and the 3D tests) were not run again
  in that suite (they passed on Linux; the 3D tests and `game_race_3d_check` were run on Windows on
  their own, before and after the last change, and passed).
  With `--race-3d on` the menu's row shows the file's value (unticked) and any menu change writes
  it back, as for the other options the command line overrides.
- **Not checked:** a player's session by hand (only movies, in hidden windows); the classic
  renderer's and the JP/EU cartridges' fallback lines in a player's window (their branches are
  plain checks, not run); a weak or
  integrated graphics card (only an RTX 3080); Linux's Vulkan (the Linux test machine has no GPU
  renderer: the 3D tests skip there); a window resized or minimised while racing in 3D; the
  scanlines and CRT filters over the 3D picture (the picture goes to them as any 256k x 224k one);
  the GPU's own time a picture; the race's pause and the quit's fade by eye (they draw as race
  pictures; the pause's PAUSE line is the HUD's); the 47 tracks one by one (three were seen); the
  fallback branches named under Coverage.
- **For phase 2:** the cars and objects placed from their own numbers instead of their screen
  boxes (the car table at `$FAB4`/`$FAB6`, `car_sprite_head`'s row and height; the object table at
  `$7E:8CB3`, its x and kind), each drawn whole from its parts lists, so two that overlap on the
  screen keep their own depths; a camera the player can set (distance, height, a widescreen field
  of view) and one that leans with the car; the road past the 27th row; the split race (each view
  has the same rows, `$352C`/`$406C`) and then the VS race; the Japanese and European cartridges
  once their race is measured; the road 2 lines below the first row traced to the game's numbers.

## 3D mode, phase 2 (2026-12-07)

**Scope, in the order asked:** (1) each car and roadside object its own card, whole, at its own
depth from the game's own tables; (2) a camera the player chooses; (3) the road past the 27th row
only if the game's own track data gives it honestly, else a fade. Done: (1) and (2); (3) as a fade
(below). The split race, the VS race and the JP/EU cartridges stay for a later phase. Two phase 1
faults found on the way are fixed (below).

**Which picture the tables belong to (measured first).** The race loop (race.c) is head
(`player1_frame`, `race_cars_frame`), the wait, then the body (`player_segment_step`,
`road_rows_build`, ..., `race_frame_draw`, whose `object_sprites_stream` fills the sprite table).
The port draws picture N at the wait of loop N+1, so the head of N+1 has already run: the player's
position `$0225`-`$0227` (and so `$0226`) and every car's `$FAB5`/`$FABB` are the next picture's.
Measured (a temporary print, removed; shop_lvl5's first race): the player's car record was its
position + 64 in 474 of 481 pictures sampled (so both are N+1's), and `$0226` differed from the
segment the rows were built for in 5,156 of 6,789 pictures. What stays picture N's:
`race_cars_frame` copies each car's place word and side before moving it (`$FAC1` = `$FAB5`,
`$FAC3` = `$FAB7`, `$FAD5` = `$FABB`), and `road_rows_build` sets `$023E` = `$0226` (only
`player_segment_step`, in the body, changes it after). Phase 2 reads those.

**Fixed from phase 1:**
1. The rows' track index t (road 2's edge words `$3C6E`/`$3F6E`, the width word `$3BEC`, the hidden
   rows' colours `$3CEC`/`$3FEE`) was taken from `$0226`: one row off in those 5,156 pictures. Now
   `$023E`. The game camera's self-check did not move (shown rows take their colours from the band
   list); from the chase camera road 2's lane lost a stray white strip at its near end.
2. Road 2 below the first row: a 2D window reaching one side of the screen was carried on to 4,096
   units, which showed as a white band over the grass beside the road from the chase camera
   (shop_lvl5 frame 4506; in 2D that corner is road). Now only a window across the whole line (a
   finish line) goes on past the sides; one reaching one side stops there.

**1. Each car and roadside object its own card.** The race's sprite stream
(`object_sprites_stream_at`, `$82:CBD4`) walks the rows from the camera out, slot r = 0, 2, ... up
to `$0190`: at r its track object (the table at `$7E:8CB3`, 4 bytes a segment; the segment for slot
r is `$023E` + r/2 - 1, moved on by the armed jump `$1EDE`/`$1EE0` and by the segment's end, the
segment table `$84:0000` at `$019C` + `$1E5E`, +0 and +$10, as the stream moves), then each car
whose segment is that row's (the race order `$1E6A`, the car's `$FAB6`), the player's car (car 0,
unless `$0244` bit 0) by `player_car_sprites`, a rival by `rival_car_sprites`. Each one's sprites go
into the sprite table one after the other, so the table (after the minimap's two dots) is the
owners' sprites in that order. The game keeps no record of which entry is whose.
- **The owners** are listed in `race_screen.c` (`race_3d_owners`) from the same tables, in the same
  order: the object of each row (its kind's handler from the ROM table `$82:80CE`: none for `$EA80`,
  `$DA46` and 0; four places p, -p, -p - $80, p + $80 for the group handler `$DB87`, else one; p
  its byte 0 x 16, a signed 12-bit value, as the handlers take it) and the cars on each row (their
  copies `$FAC2` = the segment, `$FAC1`'s low byte = the place in the row; within a row, by the race
  order). The stream starts its cars at the player's place in the race order, so a car at or behind
  the camera's own place on the first row is not drawn; such a car's index into `$83:ACEC` (below)
  is negative, and it is left out (with it, its index wrapped and read outside the table).
- **Their depths, from the game's own numbers:** an object stands on its row, Z = 152 x 32768 /
  `$38EC`+r (the same as the row's); a car's scale is the ROM table `$83:ACEC` at the index the game
  itself uses for that car's sprites (((`$FAC1` >> 1) & $7E) + `$39EC`+r: its row's distance plus
  its place in the row), Z = 152 x 32768 / that.
- **The cut:** each owner is given where it stands on the screen, with this port's own pinhole
  (152, column 128, line 169) on the game's numbers: an object at the row's centre (128 - `$35EC`+r)
  plus each place times the row's scale, its foot on the row's line (169 + `$37EC`+r); a rival at its
  side (`$FAD5`) less the road's x between its two rows (`$34EC`, or `$356C` on the branch road
  `$FADE` & $22 = $20, at r and r + 2, by its place in the row), its foot on the height between the
  rows (`$36EC` or `$376C`); the player's car at column 128 (and its second picture at `$1F1C` when
  `$021A` is 0 and `$1F18` is not negative), its foot by `$0243`. The entries are cut into one run
  an owner, the owners in order, by the cheapest cut (a dynamic programme over at most 126 entries
  and 96 owners): an entry costs nothing inside the room its owner's sprites take (half width 64
  world units for an object, 56 for a rival, 64 for the player; up 320, 96, 100; down 128, 12, 24),
  then about one per 32 world units outside, the nearer place winning by a twentieth inside; and 3
  more for an entry not in its owner's colours (a rival's: its record's `$FAD1` bits 9-11; the
  player's: 7 for its body and marker, 0 for its bar and item, and its second picture's,
  ($0138 + `$1F34`) bits 9-11; the chip's crest mask, tile `$EE`, has none).
- **The pictures:** each owner's entries are drawn alone, the first opaque one winning, as the 2D
  pass draws the whole table (`race_3d_texel` is `race_obj_line`'s decode; the first 32 entries on a
  line only; a pixel the background's priority beats in 2D, recorded per pixel by the pass as
  `g_3d_bp`, left see-through, and the minimap's dots). Pieces of one owner whose boxes touch make
  one card each (a group of four poles: four cards at one depth). They go into an atlas, the layers
  texture's rows 672 to 1119 (two more 256x224 layers, a see-through texel around each card); a card
  that does not fit is cut from the objects layer as in phase 1. So a car behind another is whole
  in its own card, and the depth buffer, not the 2D picture, decides what hides what.
- **The place:** the card is its sprites' box on the screen taken back to the owner's depth through
  the game's pinhole, so from the game's own camera it lies exactly where the 2D picture has it.
  The table's place is a check: a car whose whole box is more than 40 world units x its scale + 8
  pixels (the player 96) from where the tables put it sideways, or whose bottom is more than 24 x
  its scale + 6 from its foot, and an object piece more than 96 x its scale + 8 from its nearest
  place, gets the depth of the road on its bottom line instead (phase 1's rule), counted as "own but
  by their box". Phase 1's grouping (`race_3d_cards_by_box`) is kept for a picture with no owner or
  no entry.
- **Measured** (`--race-3d-check`, the check's total line now counts the cards each way):
  shop_lvl5's first race, 6,789 pictures: 187,613 cards at their own depth, 185 by their box, none
  cut; shop_2ae0 to 34000, 24,446 pictures: 547,910 / 68 / 0; infra_race to 40000, 13,530: 157,442
  / 0 / 0; autopilot_60k to 60000, 8,128: 227,052 / 6 / 0. The same pictures in 3D and in 2D as
  phase 1 (the split and VS races only in 2D). **The game camera's self-check** (shop_lvl5 frames
  1700-8300 every 600): 92.6% to 97.7% of the pixels the same, 95.9% to 99.5% within 24, equal to
  phase 1's cards on the same build within 0.1 point (over the 12 pictures, 2 pixels worse and 11
  better than phase 1's cards); shop_2ae0 frames 17500, 20000, 25000, 27500: 96.2% to 98.5% the same,
  98.4% to 99.4% within 24 (phase 1: 96.2% to 98.5%, 98.4% to 99.2%).
  At shop_lvl5 frame 4506 (the player's car and a rival overlapping): 40 cards, all at their own
  depth, 62 pairs of them overlapping on the screen at different depths, one of them the two cars
  (phase 1: 9 cards, none). **What the self-check cannot see:** a card is its box taken back to
  any depth, so from the game's own camera it lies in place whatever depth it got; a wrong cut
  (an entry given to the wrong owner) shows only from another camera. The cut was looked at from
  the chase camera on the player with a rival beside it, the starting grid and two rivals
  overlapping (the shots of this phase), not measured over whole races.
- **The rule (every new input, for the owner's veto):** all of it is read in `race_screen.c`,
  TG3000's race code, which runs only in a TG3000 race; `gpu_race3d.c` and the shaders still take
  points, colours and finished pictures (the atlas is the port's own drawing of the sprites, as the
  objects layer was). The inputs are this game's race variables and ROM tables at their addresses
  (`$023E`, `$0190`, `$019A`, `$019C`, `$1E5E`, `$1E66`, `$1EDE`, `$1EE0`, `$7E:8CB3`, `$1E6A`,
  `$FAC1`-`$FAC3`, `$FAD1`, `$FAD5`, `$FADE`, `$0243`, `$0244`, `$021A`, `$1F18`, `$1F1C`, `$1F34`,
  the rows `$34EC`-`$39EC` and `$356C`/`$376C` at slots 0 to `$0190`, ROM `$84:0000`, `$82:80CE`,
  `$83:ACEC`), and the sprite table as phase 1 read it. Handed another game's memory, nothing here is
  picked, and the numbers would mean nothing. To flag:
  1. The walk is a copy of the stream's order (rows out from the camera, object then cars, the jump
     and the segment's end moving it): game logic mirrored in port code, presentation only.
  2. The cut puts each owner on the screen with a linear blend of its two rows by its place in the
     row: the same blend the DSP-4's car command makes of the same numbers. It is used only to decide
     which entries are whose; the cards' places come from the boxes the game's own C put in the
     sprite table, and their depths from the game's tables. Neither the chip's projection nor its
     clipping is redone.
  3. The cut is a judgement (where each owner stands, a rival's colours), not a record the game
     keeps. A wrong cut gives a card the wrong owner's depth; the check above catches a car whose box
     is far from its place.
  4. The ROM table `$83:ACEC` is read at the index the game reads for the car (the DSP-4 gets the
     value; nothing here models what the chip does with it).
  5. Each card's picture runs the 2D pass's sprite decode again on that owner's entries alone, with
     the 2D pass's rules (the first 32 entries on a line, the background's priority per pixel). The
     decode is phase 1's TG3000-specific race drawing (the race's sprite layout it already reads and
     stops on), not a new one; it is run once more a picture, per owner.

**2. The camera the player chooses.** Video > **3D camera** (a sub-menu under the 3D row; applied
at once), `[video] race_3d_camera=` in `tg3000.ini` (written with a comment), `--race-3d-camera`
over it, the debug report's `# video:` line. Fixed presets, each the game's camera moved back and up
and turned down: **Chase** (`chase`, the default, phase 1's: 200 back, 100 up, 10.5 degrees),
**Low chase** (`low`: 110, 40, 5), **High** (`high`: 420, 330, 24) and **Original view** (`game`:
the game's own camera; the self-check, kept for the tests). The ground's reach to the sides and the
road continued behind the camera (to 1,300 + back + 2 x up units) follow the camera chosen. The
menu's order is Chase, Low chase, High, Original view. A widescreen view and a camera that leans
with the car are not done.

**3. Past the 27th row: a fade, not more road.** The track's row words the road command sums
(`$3AEC` curve, `$3B6C` slope) are a ring of 32 entries filled to `$023E` + 32, so about five more
rows' words are in memory; but their places would need the road command's second sums of them (the
DSP-4's maths) redone in the port, which the rule does not allow, and nothing past them is in
memory at all. So the road ends at the 27th row, as the game's does, and from a camera above the
game's its end would show as an edge. Instead, **invented, not the game's:** from 0.45 of the
farthest row's depth the road's and the ground's colours go toward the average colour of the 2D
picture's horizon line just above the road, 70% of the way at the farthest row (per corner of the
strips, in `gpu_race3d.c`'s vertices). Not for the game's own camera (the self-check); the cards are
not faded.

**Tests added:** `game_race_3d_cards` (shop_lvl5 frame 4506: at least one pair of two cars' own
cards overlapping on the screen at different depths; the card carries whose sprites it has), `game_race_3d_state_test` (`--state-test 4400 4600` in the first
race with 3D on: PASS, all pictures in 3D) and `game_race_3d_reset_test` (`--reset-test 4600`, the
same), all on the GPU renderer in a hidden window (77 elsewhere); `settings_race_3d_camera_chase`,
`_low`, `_high`, `_game` and `settings_race_3d_defaults` (`--settings-check FILE`: the settings
from the command line written to FILE as `tg3000.ini` holds them and read back; no cartridge or
window, so they run on Linux too). The determinism tests (`game_race_3d_memory_*`) run with the
new cards: the game's memory is the same with 3D on and off.

**Cost:** the facts and the scene, 0.8 to 3.6 ms a picture on average over the runs above (the
same run varied by two times from one try to the next; phase 1: 0.4 to 1.4), Direct3D 12 and
Vulkan, other programs running: drawing each owner's sprites alone is the most of it. The layers' upload grew from 688 KB to 1.1 MB a picture.

**Still approximated:** the cards are flat pictures facing the camera, the game's own drawing of
each car (from a higher camera a car shows the side the game drew for its own); a part the chip
did not place (off the screen's edges, past the sliver budget, below a crest: the crest mask stays
in the owner's own card) is missing from the card; a card is cut at the screen's edges; a far
object's card is not faded; the cars' depth is the one the game drew them at (the copies), but
the race order within a row is the next picture's (two cars swapping places on one row in that
frame could be cut the wrong way); text the game draws as sprites (the "7TH" message) is a card at
the depth of the owner its entries were cut to (phase 3: not so, the "7TH" is BG3, already flat;
"3D mode, phase 3" below); the road's 27 rows and the fade (above).

**The suites** (the tree of commit 7524721, the one before this line): Windows, the whole suite
once at -j2: 259 tests, 259 passed. Linux (the test machine, its own folder): 259 tests, 250 passed,
the 9 GPU ones skipped (no GPU renderer there: the two GPU road checks and the seven 3D tests; the
five settings tests ran and passed).

**Also checked:** the Video menu's **3D camera** sub-menu in a hidden `--menu-capture` (1024x940,
the new `mouse_3d_camera` step: Video, 3D camera, High clicked, then Chase clicked back): it lists
Chase, Low chase, High and Original view, Chase marked; after High, `tg3000.ini` held
`race_3d_camera=high`, after Chase `chase` again (with `TG3000_MENU_CAPTURE_ONLY` the run goes on
playing after "menu capture: done", as for every step: stop it with `--frames`). Vulkan
(`SDL_GPU_DRIVER=vulkan`, shop_lvl5 to 5300): 3,725 race pictures in 3D, frame 4506's cards the same
as on Direct3D 12 (40, 62 overlapping pairs, one of two cars).

**Not checked:** a player's session by hand (only movies in hidden windows); the cut on the JP/EU
cartridges (3D is USA only); a frame where the OAM buffer fills (the stream ends early; the
owners past it then get no entries, which the cut allows; not met); the armed jump's and the
segment end's branches of the walk (no movie checked one in a 3D frame on purpose); the 47 tracks
one by one.

## 3D mode, phase 3 (2026-12-07)

**Scope, in the order asked:** (1) two faults the owner saw in phase 2's pictures: (a) the race's
messages ("7TH", "1ST", lap messages) standing in the scene as cards, (b) a thin diagonal sliver of
road 2 at the bottom right of some chase-camera pictures; (2) the split race (1 PLAYER SPLIT, two
players), each half its own 3D scene; (3) the VS race if time allows. The JP/EU cartridges stay out.

**1a. The "7TH" message is not a sprite: it is already flat (measured; nothing to change).**
- The game's code: the place message is a request (`race_message_request_0233`, message `$25` +
  the place `$0142`), and `race_message_update` ($82:B11F) writes it with `centred_line` into the
  13 + 13 words at `$7E:4E61`, which the race's HUD draw sends to BG3's map as its two strips (rows
  15-16, columns 9-21: `k_strip_cell` in race_screen.c, the screen's lines 120-135 and columns
  72-175). Every race message ("7TH", "RECHARGE!", the lap messages) goes this way. The race's
  sprites are only the minimap's two dots and the sprite stream's cars and roadside objects
  (`object_sprites_stream`; `race_hud_sprites`, the one routine that writes text as sprites, runs on
  the screen before the race, not in it).
- Measured: at shop_lvl5 frame 4506 (the "7TH" of phase 2's shots) the message line's 1,664
  pixels: 292 BG3 (the text: the HUD layer), 1,372 background, none an object's. (Over the first
  2,932 race pictures of that movie the line held 10,698 object pixels in all: cars and roadside
  objects seen between the letters; a BG3 pixel is always in front, race_view_draw, so a letter is
  never an object pixel.) From every camera the text keeps its place and size
  on the screen (phase 2's low and high shots), as the HUD does: it is drawn flat over the
  picture, never as a card. Phase 2's "Still approximated" line saying it was a card was a guess,
  not a measurement (corrected above). Where the text lies over the far end of the road (from the
  chase camera the road's far end rises behind it), it can read as standing on the road; it is
  where the game puts it on the screen.
- Test: `game_race_3d_message_sliver` (frame 4506: the message line's text pixels all in the HUD
  layer, none in the objects layer).

**1b. The sliver of road 2: the window command's own pixels at road 2's centre, cut by the
screen's side (fixed).**
- Measured (a temporary print, removed): at shop_lvl5 frame 4506 the 2D window on every line below
  the first row (lines 201-219) was one column, 255..255, while the rows' edge words gave road 2 no
  span (rows 0 and 1) and road 2's centre lay with road 1's ($3DEC 0), off the screen's right side
  at that depth (column 315 at line 215). With no span the window command still opens its own 3
  pixels at road 2's centre (`dsp4_window_row`: 127 - p2 .. 129 - p2), and the screen cuts them to
  its last column. Taken back to the road at each line's depth, those 19 one-column spans made a
  strip about 1.4 world units wide along the screen's edge: from the chase camera, a thin diagonal
  line over the road.
- The fix (race_screen.c, the near lines): a window of 3 pixels or less that sits on road 2's
  centre for that line (128 + x2 / s, within 2.5 pixels, the centre clamped to the screen) or
  touches a side of the screen is that marker, and gives no road 2, as phase 1 already did for the
  rows' equal edges. Counted over shop_lvl5's first race and shop_2ae0 to 34000 (31,235 pictures;
  the print's tallies every 5,000 windows, so the last few windows of each run are not in them):
  every window of 3 pixels or less below the first row lay at road 2's centre (28,894) or, its
  centre off the screen, at a side (736: 700 one column, 12 two, 24 three); none elsewhere. The
  70,370 wider windows are untouched (64,358 of them at a side: real road 2 cut by the screen,
  stopping there as in phase 2).
- From the game's own camera this draws road 1's colours on those 1 to 3 pixels of a line where the
  2D picture has road 2's (the same rule phase 1 took for the rows: no width in world units); at
  frame 4506 no pixel changed (road 2's colours there are road 1's: column 255 on lines 201-219 the
  same in 3D and 2D). The game camera's self-check over phase 2's frames (shop_lvl5 1700-8300 every
  600) after phase 3's changes: 92.6% to 97.7% of the pixels the same, 95.9% to 99.5% within 24,
  as in phase 2.
- Test: `game_race_3d_message_sliver` (frame 4506: road 2 on 0 lines below the first row).

**2. The split race: each half its own 3D scene (built).**
- **What the game keeps per view (the decomp's C, read first):** mode 1 (1 PLAYER SPLIT and the
  two-player race, `race_mode_1`) computes each view's road with road_rows_project's code on that
  view's own record and tables (`mode1_road_project_view1` / `_view2`, $83:D1C1 / $83:CD70, and the
  second roads $83:DA0A / $83:D612): the top view (player 1) writes its rows at `$34EC` with its
  tables at `$3AEC` and its record `$0200`, its count at D+$90 (`$0190`); the bottom view (player
  2) writes its rows at `$352C` (`$34EC` + `$40`: each column holds both views' 32 slots, the same
  six columns `+$100` apart, road 2's `+$80`) with its tables at `$406C` and its record `$02B3`, its
  count at D+$92 (`$0192`). Header words 3 and 5 are `$FFCB` and `$6C` / `$DC`: the camera's own
  line 108 for the top view and 220 for the bottom, so the pinhole's centre line is 57 for the top
  and 169 for the bottom (the streams' centre y `$39` / `$A9`), with the same focal length 152
  (the same ROM table `$83:ACEC`) and centre column 128. Each view's sprites come from its own
  stream (`object_sprites_stream_at($39, $6C)` for the top; `mode1_view2_sprites` for the bottom:
  its rows from slot `$40`, player 2's segment `$02D9`, its jump and segment words `$1EE2`/`$1EE4`/
  `$1E62`/`$1E68`, car `$35` as the player by `player_car_sprites_view2` and its second picture
  `$02CD`/`$1F1A`/`$1F1E`, every rival on road 1's rows); the bottom view's road 2 edges are
  `$41EC`/`$44EC` (`road_edge_rec2`), its colours `$426C`/`$456E`, its width words `$416C`; its
  Infra-Red word D+$E6; its segment copy `$02F1` (= `$02D9`, as `$023E` = `$0226`). The 2D picture
  already drew each view from its own sprite table, bands and windows (phase "mode 1").
- **Which picture the tables belong to.** The loop is head (both cars' frames, every car's move,
  both players' segments and track tables, then the bottom view drawn and flagged), the first wait,
  the top view drawn and flagged, the second wait. The port takes a refresh right after each flag
  (`platform_view_flagged`), whose NMI takes that view. So when the port draws, the view just taken
  is current, but the other one was drawn before the last head: the top view's rows were built
  with the track tables and car places the head has since replaced (phase 2's "one row off" in a
  new form; the game camera's self-check would not see it, shown rows taking their colours from
  the band list). **The rule:** each view's facts are read from a copy of the game memory (bank
  `$7E`, 64 KB, `race_3d_snap`) taken at the entry of the NMI that took that view (`$00B8` bit 0 the
  top, bit 1 the bottom: right after the game drew it), and only while the live memory still holds
  that view's rows (its 12 row columns compared, `race_3d_snap_current`); otherwise that view is
  shown flat from the 2D picture's layers, with a `# 3d:` reason ("the view's rows changed since the
  NMI took it (a state loaded)", "the view's game memory not taken with it yet"). The copies are
  the presentation's (allocated, `PORT_UNSAVED`, made only while 3D is asked for); the game's memory
  is never written. The cars' places are read as the view's stream read them (`$FAB5`, `$FAB6`,
  `$FABB` in that copy), not phase 2's next-picture copies (`$FAC1`/`$FAD5`, kept for the one-player
  race).
- **The drawing:** `race_3d_facts` now holds a list of views (`race_3d_view`: its pinhole's centre
  line, its rows `y0..y1` (4-107 and 116-219), its road rows, cards, owners and lines below the
  first row; the road pictures' runs and the layers stay shared); race_screen.c builds each from an
  `r3_src` (the addresses above) with the phase 1 and 2 code, now reading through the view's
  memory and rows; the pass records each split view's pixel kinds as the one-player race's, the
  divider rows 108-114 as HUD (black, in front of both). gpu_race3d.c draws each view in its own
  scissored half (the top's rows 0-107, the bottom's 108-223) with its own camera (the chosen
  camera's move on that view's pinhole) and fade, its sky from its own rows of the background
  layer, then the HUD over the whole; a view the facts cannot give is drawn flat from its background
  and objects layers. The cards' atlas is shared by the two views.
- **Measured** (`--race-3d-check`, Direct3D 12, RTX 3080): split_hold.txt (1 PLAYER SPLIT) to 8200,
  1,545 race pictures, all with both views in 3D (35,298 cards at their own depth, none by their
  box); the decomp's two_race.txt (two players) to 20000, 8,444 pictures, all with both views in 3D
  (456,283 cards at their own depth, 4 by their box); autopilot_60k to 60000, 8,180 pictures in 3D
  (52 of them the title's split demo, both views) and 27 in 2D (the VS demo). No view fell back to
  2D in these runs; after a state loaded (the state test below) one picture fell back whole and two
  had one view in 2D, then 3D again. **The game camera's self-check** (`--race-3d-camera game`
  against `--shots` of the same refresh, the 3D picture's pixel at each 2x2's centre, each view's
  rows): split_hold frames 6800-8000 every 200, the top view 93.8% to 98.5% of its pixels the same
  (98.4% to 99.6% within 24 of 255 a channel), the bottom 92.1% to 97.6% (96.9% to 98.9%);
  two_race frames 12000-18000 every 2000, the top 91.2% to 95.2% (97.1% to 99.0%), the bottom 90.9%
  to 96.1% (96.8% to 98.8%); the one-player race's was 92.6% to 98.1%. So each half's road lies where
  the game drew it (centre line, rows, colours), and the chase camera moves only the point of view.
- **Cost:** 1.2 to 2.3 ms a picture on average for the facts and both scenes (the runs above,
  other programs running), the two 64 KB copies at the NMIs that take a view.
- **The rule (every new input, for the owner's veto):** all of it is read in race_screen.c,
  TG3000's race code, which runs only in a TG3000 race (mode 1's NMI `$85:8AF2`/`$8B49` and the
  pieces assets.c recognised); gpu_race3d.c and the shaders still take points, colours and finished
  pictures. New inputs: the bottom view's rows `$352C`-`$3A2C` and road 2's `$35AC`/`$37AC` at its
  slots, its track tables `$406C` + `$100`/`$180`/`$200`/`$480`/`$502`, the counts `$0192`, the
  Infra-Red word `$01E6`, player 2's record `$02B3` (+`$3E` `$02F1`, +`$42` `$02F5`, +`$43`
  `$02F6`, +`$44` `$02F7`), `$02CD`, `$1F1A`, `$1F1E`, `$1EE2`, `$1EE4`, `$1E62`, `$1E68`, the cars'
  `$FAB5`/`$FAB6`/`$FABB`, and `$00B8` at the NMI's entry (which view it takes, as the 2D drawing
  already reads it); the constants 57 and `-53` (the top view's centre line and both views' top,
  the road command's header words); the same ROM tables. To flag:
  1. The copy of the game memory at the NMI is presentation state taken at a moment the game
     itself marks (the view flagged and taken); it is read, never written back, and dropped on any
     doubt (rows changed). It is not a model of anything: the same bytes the game left there.
  2. The bottom view's walk mirrors `mode1_view2_sprites` (its own start slot, jump and segment
     words, player 2 as the player, every rival on road 1's rows), as phase 2's mirrors the
     one-player stream: game logic in port code, presentation only.
  3. The top view's centre line 57 and the views' top -53 are the road command's header words as
     the game sends them for mode 1 (`mode1_road_project`), fixed in the code as 169 and -165 are
     for one player.
  4. The two 64 KB copies of bank `$7E` are made at every NMI that takes a split view while 3D is
     asked for (presentation memory, never saved, never written back).
  5. Item 1b removes from the scene the window command's own pixels on every near line where they
     are the no-span marker (about 29,600 lines over the two movies counted): a judgement on the
     game's window bytes (at road 2's centre or at a side, 3 pixels or less), as phase 1's on the
     rows' equal edges.
- **An NMI that takes both views at once** (`$00B8` & 3 = 3): the top view's copy is then not
  taken (it may hold the memory after the loop's head, which the top was not drawn from); the top
  view stays 2D until its own NMI. Never met: split_hold.txt (with the default pacing,
  `--split-smooth` and `--race-60`) and two_race.txt to 20000, every NMI that took a view took one
  (2,000 and 2,000 in two_race.txt).
- **The pacing options:** split_hold.txt to 8200 with `--split-smooth` and with `--race-60`: 1,545
  race pictures each, all with both views in 3D, no stop.
- **A view shown in 2D:** after the state test's load (frame 7001, the bottom view in 2D, the top
  in 3D), the bottom half of the 3D picture is the 2D picture's, 100.0% of its pixels the same.
- **Tests:** `game_race_3d_split_check` (split_hold.txt to 7410: the pass line at 300 race pictures,
  all with both views in 3D; frame 7400's cards from both views, with their owners),
  `game_race_3d_split_memory_on` / `_off` / `_same` (to 7500, `--wram-out 7400`: the game's memory
  the same with 3D on and off), `game_race_3d_split_state_test` (`--state-test 7000 7300` with 3D
  on: PASS) and `game_race_3d_split_reset_test` (`--reset-test 7300`: PASS); GPU only (77 elsewhere),
  one at a time.

**3. The VS race: not done in this phase (done in phase 4, below).** Its picture is four views of 120x104 (notes/race/VS.md,
the split geometry measured on the bench: x 0-119 and 136-255, y 4-107 and 116-219), BG1 the two
left views (players 1 and 3, records `$0200`, `$0262`) and BG2 the two right ones (players 2 and 4,
`$02B3`, `$0315`), each with its own road projection (vs.c, its own header words) and bands, drawn
in race_screen.c by `race_vs_half`: four pinholes off the screen's centre column and a layout of
the sources this phase did not read through (only the notes' map and the 2D drawing were looked
at). It stays 2D ("the VS race"): 27 pictures of autopilot_60k's VS demo above.

**Still approximated (new in phase 3):** the split views as phases 1 and 2 (flat cards, the 27 rows
and the fade); a split view right after a state is loaded is 2D until the game draws it again;
the sky of each view is its own rows of the 2D picture, stretched at its top and bottom as one
player's. **Not checked:** a player's session by hand (only movies in hidden windows); the
two-player race's pause and its quit's fade in 3D; the bottom view's branch road (its stream puts
every rival on road 1's rows, and so does the cut); a split view whose rows reach 32 slots (31 at
most accepted: none seen); the colour road (Infra-Red) in a split view. **Also checked:** Vulkan
(`SDL_GPU_DRIVER=vulkan`, split_hold.txt to 7410): 755 race pictures, all with both views in 3D,
frame 7400's 8 cards from the 8 owners of the two views.

## 3D mode, phase 4 (2026-12-08)

**Scope:** the VS race (VS MODE, 1 to 4 players: always four views of 120x104) in 3D, each player's
view its own 3D scene from that view's own rows and owners, as phase 3 did the split race, if the
game keeps per-view facts the port can read honestly; a view whose facts are missing or not
measured is shown in 2D with a `# 3d:` reason. The JP/EU cartridges stay out. **Result: it does,
and it is built.**

**What the game keeps per view (the decomp's C at the pin `47300f6`, vs.c, read first):**
- **The rows.** `vs_road_rows` ($82:DF91) runs one copy a player (`vs_road_rows_view0..3`,
  $85:BF78 / $C316 / $C6C2 / $CA18) with its own record and track tables: player 1 `$0200` and
  `$3AEC`, player 2 `$02B3` and `$406C`, player 3 `$0262` and `$3DEC`, player 4 `$0315` and
  `$436C` (curve `+$00`, slope `+$80`, width word `+$100`, colours' address `+$200`, each a ring of
  32 written twice). `vs_road_project` ($85:A471, DSP-4 command `$0D`, the same road answers as
  `$01`) runs one pass a player with its record and tables and writes each player's rows in the
  one-player race's six columns at its own 32 slots: `$34EC` + `$00` (player 1), `+$40` (2),
  `+$80` (3), `+$C0` (4) (x, projected x, e, line, h, d: `+$000` .. `+$500`), its count at D+`$90`
  / `$92` / `$94` / `$96`. Its header words: 3 `$FFCB` (the view's top, -53), 5 `$6C` / `$DC` (the
  camera's line 108 for players 1 and 2, 220 for 3 and 4: the pinhole's centre line 57 and 169, as
  mode 1's) and 8 `$01C4` / `$013C` (the road picture's centre column 511.5 shows at 512 - 452 =
  **60** for players 1 and 3, 512 - 316 = **196** for 2 and 4); the focal length is the one-player
  race's 152 (the same ROM table `$83:ACEC`). The sprite streams' heads say the same: centre x `$3C`
  / `$C4`, centre y `$39` / `$A9`.
- **No second road.** The VS race sends no `$07` and no window command: the one-player race's road
  2 columns (`$356C`, `$35AC`) are players 3 and 4's rows, and the edge words are never written.
- **Its table words one entry on.** `vs_proj_pass` reads a row's width word at `tab + $102 + k` and
  its colours' address at `tab + $200 + k + 2` (its D+`$16` already moved on), where
  `road_rows_project` and mode 1 read `+$100 + k` and `+$200 + k`; and its track index from the
  record's `+$26` (`vs_road_rows` has just made `+$3E` the same).
- **The sprites.** `vs_sprites` ($82:BE18 / $C170 / $C489 / $C7BA, one body) streams each view from
  its own slots and record: players 1 and 2 into the NMI's sprite table one after the other,
  players 3 and 4 into the split's. Its walk: the player's place in the race order (D+`$28`, from
  its record's `+$25` against the cars' `$FAB5` at `$1E70`..`$1E6A`), the cars of the first row,
  then per row its track object (`$7E:8CB3` from the record's `+$26` x 4, round `$019A` x 4; the VS
  handlers' table `$82:7FFE`: `$DD69` a group of four places, `$DD3B` and `$DCEC` one, `$DA46` none)
  and its cars (from D+`$28` while their `$FAB6` is the row's); no armed jump, no segment end, no
  branch road, no minimap. Its own car (`+$44` bit 0 clear, car `0` / `$35` / `$6A` / `$9F`) is
  sent with heights `$33` and its record's `+2` as both rows' place and its side (so at the view's
  centre), its colours its `$FAD1`.
- **The bands** are each player's (`$4CFD` / `$4D49` / `$4D95` / `$4DE1`), merged per pair; the 2D
  drawing already reads each layer's own bands (BG1 the left player's colours `$21-$24`, BG2 the
  right player's `$31-$34`).
- **One picture, all four views.** `vs_race_frame_body` moves every car, builds, projects and
  streams all four views, then flags the frame once (`$00B8` bit 0); one NMI (`$83:9777`) takes
  it. **Measured** (a temporary print, removed: vs_four_players.txt, 1,500 race pictures): when
  the port draws, the live memory against a copy taken at that NMI's entry differs only in the
  NMI's and the split's own words (`$00B4`-`$00E2`, `$0024`, `$005A`-`$0062`, `$0460`-`$0462`, now
  and then `$01D4`, `$154A`, `$156A`); the rows never (0 of 1,500). So the rows, the tables, the
  records and the cars are the picture's (no "next picture" problem as in phases 2 and 3).

**The rule kept (every new input, for the owner's veto):** all of it is read in race_screen.c,
TG3000's race code, which runs only in a TG3000 VS race (the VS NMI `$83:9777`, the VS pieces
assets.c recognised); gpu_race3d.c and the shaders still take points, colours and finished
pictures (no tile, map, palette, layer or VRAM: a view's road picture index says which of the two
decoded road pictures' runs of colour numbers to use, as phase 1's two roads). New inputs: the
three other players' rows at `$34EC` + `$40` / `$80` / `$C0` (six columns), their counts `$0192`
/ `$0194` / `$0196`, the tables `$3DEC` and `$436C` (`+$102`, `+$202`), the records `$0262` and
`$0315` (`+$25`-`$28`, `+$44`), the race order `$1E6A`-`$1E72`, the cars' `$FAB5`-`$FAB7`, `$FABB`,
`$FAD1`, the VS handlers' ROM table `$82:7FFE`, and `$00B8` at the VS NMI's entry; the constants
60 and 196 (header word 8 as the game sends it, fixed in the code as 128 is for one player), 57 /
169 and -53 (as phase 3's). To flag:
1. **One copy of bank `$7E` a frame** (64 KB), taken at the entry of the VS NMI that takes the
   frame, presentation only (allocated, `PORT_UNSAVED`, made only while 3D is asked for, never
   written back); a view is read from it only while the live memory still holds that view's rows
   (its six columns of `$40` bytes), else it is 2D ("the view's rows changed since the NMI took it
   (a state loaded)"). As phase 3's copies.
2. **The VS walk** (`race_3d_owners_vs`) mirrors `vs_sprites`' order: game logic in port code,
   presentation only, as phases 2 and 3's walks.
3. **A pair's sprite table is split by column.** The game keeps no record of where the left view's
   entries end and the right view's begin; the DSP-4's own clip on each stream (its words 3 and 4:
   `$0000`-`$0078` and `$0088`-`$0100`; `dsp4_objects_part` drops a part with x + size <= the left
   word or x > the right one) puts the left view's parts at x <= 120 and the right view's at x >= 121,
   so an entry's column says whose it is (`race_3d_vs_left`). A right part at x = 256 wraps to -256
   in the table's 9 bits, off the screen, and is dropped as the 2D pass never shows it. Counted (a
   temporary print, removed): over vs_four_players.txt's first 1,000 race pictures and
   vs_menu.txt's first 4,000 (547,628 entries on the screen) no left-column entry came after a
   right-column one in a table, so the column split is the table's own order. A judgement on the
   chip's clip, not a record.
4. **The cut** of each view's entries to its owners is phase 2's (the same costs and checks), with
   each owner placed by that view's pinhole (centre column 60 / 196): a judgement, as in phase 2.
   The VS player's car is placed at the view's centre with the game's fixed height `$33`, as the
   stream sends it.
5. **The right views' road** is drawn from BG2's road picture (the second of the two pictures GPU
   phase 3 already decodes; in the one-player race it is road 2's) with the right player's band
   colours (`$31-$34`, stream 3), as the 2D picture draws them.

**The drawing:** `race_3d_facts` holds up to four views; each view now has its columns (`x0`,
`x1`: 0-120 or 136-256), its pinhole's centre column (`cx`) and its road picture (`road`); phase 1
to 3's views are 0-256, 128 and picture 0 (unchanged). race_screen.c's VS pass (`race_vs_half`)
records each pixel's kind, the background under an object and its priority as `race_view_draw`
does, the gap (columns 120-135), the frame rows and the divider (rows 108-115) as HUD (black, in
front). gpu_race3d.c draws each view in its own scissored quarter with its own camera (the chosen
camera's move on its pinhole: the projection now has the centre column's term) and fade (the
horizon's colour averaged over the view's own columns), its sky from its own columns and rows of
the background layer, then the HUD over the whole.

**Fixed on the way:** the cards' colour check (a colour race_obj_colour would stop on: none) did not
know the VS race's colours `$C1-$FF` (vs_race_reset's rows, `vs_high`): every car card of the VS
race came out empty (seen in the first self-check: the player's car missing, 83% to 87% of the
pixels the same). Now it follows race_obj_colour.

**Measured** (`--race-3d-check`, Direct3D 12, RTX 3080): vs_four_players.txt to 2610 (four
players), 1,594 race pictures, all with the four views in 3D (56,395 cards at their own depth, none
by their box); vs_two_players.txt (new, two players; the other two views the computer's cars) to
2800, 1,785, all four views (74,868 cards at their own depth); vs_three_players.txt to 3000, 1,984;
notes/movies/vs_menu.txt (its VS race with `$03DC` = `$2002`: every car driven by the computer, as in the title's demo) to 8000, 4,851; the decomp's
vs_race.txt to 9000, 3,534, and vs_pause.txt (the pause, its resume and the quit's fade) to 8000,
1,499; race1.txt to 20700 (its races and the title's VS demo), 9,676 race pictures in 3D, 1,558 of
them VS with all four views; autopilot_60k.txt to 60000, 8,183 in 3D and none in 2D (52 split, 3
VS: its other 24 VS demo pictures are not lit or not taken yet, black as in 2D and not counted,
where phase 3 counted them as "the VS race" in 2D). No view fell back in any run. Vulkan
(`SDL_GPU_DRIVER=vulkan`, vs_four_players.txt to 1710): 300 pictures, all four views, frame 1700's
43 cards from 30 owners. **The game camera's self-check** (`--race-3d-camera game` against
`--shots` of the same refresh, the 3D picture's pixel at each 2x2's centre, each view's own
120x104): vs_four_players frames 1800-2600 every 200, 90.7% to 94.5% of the pixels the same (97.0%
to 98.7% within 24 of 255 a channel); vs_two_players frames 1800-2800 every 250, 88.7% to 95.5%
(95.4% to 99.2%); race1's VS demo frames 19800-20600 every 200, 87.5% to 98.8% (98.7% to 99.8%);
phase 3's split views were 90.9% to 98.5%. What differs: the road's edges and stripes by a pixel
(the game's own rounding of the scale against the true perspective), the cards' edges. So each
view's road lies where the game drew it and the chase camera moves only the point of view.

**Cost:** 1.0 to 2.2 ms a picture on average for the facts and the four scenes (the runs above,
other programs running), the 64 KB copy at each VS NMI that takes a frame.

**Tests:** `game_race_3d_vs_four_check` and `game_race_3d_vs_two_check` (tests/movies/
vs_four_players.txt and the new vs_two_players.txt to 1710: the pass line at 300 race pictures,
all with the four views in 3D; frame 1700's four views each with cards and owners),
`game_race_3d_vs_memory_on` / `_off` / `_same` (vs_four_players.txt to 1800, `--wram-out 1700`:
the game's memory the same with 3D on and off), `game_race_3d_vs_state_test` (`--state-test 1550
1700`) and `game_race_3d_vs_reset_test` (`--reset-test 1700`), both PASS with 3D on (and with 3D
off, checked first); GPU only (77 elsewhere), one at a time. The check's line gains "VS race: N
pictures with all four views in 3D, M views shown in 2D in pictures otherwise in 3D" at its end;
`--race-3d-cards F` prints each VS view's cards and owners too. (vs_two_players.txt's menu choice
checked with `--pads-trace`: `$03DC` = `$0032`, pads 1 and 2, 2 PLAYERS.)

**A VS view in 2D (forced once, a temporary hack, removed):** player 1's view declined at
vs_four_players.txt frame 2000: its quarter of the 3D picture is the 2D picture's, 100.0% of its
pixels the same, and so are all 7,424 pixels outside the four views (the HUD's rows, the gap, the
divider); the check counted 985 pictures in 3D with one view in 2D each, and the `# 3d:` line read
"the race drawn in 3D, the VS race's player 1's view in 2D: <why>" once. All four declined: the
picture shown in 2D, its line "the race shown in 2D: the VS race, all four views: <why>" (one
reason when the four are the same). **Fixed by it:** frame.c kept the last reason in 160
characters and compared the whole new one, so a reason longer than that (four views' reasons) was
noted again at every picture; it now keeps 400 and compares as far as it keeps.

**Pacing:** `--race-60` and `--race-refreshes 3` on vs_four_players.txt to 2600 gave the same 1,584
race pictures and cards as the default, all four views in 3D (they do not seem to change the VS
race's pacing); `--split-smooth` is the split race's only.

**Still approximated (new in phase 4):** the VS views as phases 1 and 2 (flat cards, the 27 rows,
the fade); each view's sky is its own columns and rows of the 2D picture, stretched at its top and
bottom; a view right after a state is loaded may be 2D until the game draws it again (not met in
the state test: the loaded state's rows were the copy's). **Not checked:** a player's session by
hand (only movies in hidden windows); the cut over whole races (looked at from the chase camera in
the shots of this phase: two to four cars and the roadside poles where the 2D picture has them);
the width word's and the hidden rows' colours' index one entry on (`+$102`, `+$202`): the game
camera's self-check cannot see it (the shown rows take the band list's colours, and only the width
word 0 was met); which VS tracks the movies cover (not counted one by one: another track's road
picture holding a cell not drawn this way sends the whole picture to 2D, a reason, never a stop);
the three-player race's self-check (only its coverage); the VS race's end (its fade-out after the
race, never run in the movies); the pause's PAUSE line by eye (it is the HUD's BG3 text); a VS view
whose rows reach 32 slots (31 at most accepted: 27 or 28 seen); the shaking own car's extra sprites
(`+$31`, cut to the own car by their place, not checked on purpose); Linux's Vulkan (no GPU
renderer on the test machine); the JP/EU cartridges (3D is USA only; phase 5 below measured them).

## 3D mode, phase 5: hardening (2026-12-08)

**Scope, before the owner plays the 3D race by hand on another PC:** (1) every VS track in 3D, and
the VS table words one entry on (`+$102` / `+$202`) met with a width word other than 0; (2) the
three-player VS race's game-camera self-check; (3) the Japanese and European cartridges measured
in 3D, and enabled where they match the USA's quality with the game's memory unchanged. 3D stays
off by default; the 2D path and the game's memory are unchanged (the memory tests).

**How every VS track was run.** VS MODE plays the eight VS tracks in order (`two_player_game`:
`$0444` 0 to 7, `top_race_prep` copies it to `$047B`, `vs_race_load` adds `$2F`); no movie finishes
a VS race to reach the next one, and no option picks the track. So, as the 47 track races of "The
star-name track census" were run: tests/movies/vs_four_players.txt's memory at frame 931 (after
`results_init` cleared `$0444`, before the race loads at 932; checked: frame 931 `$0444` = 0,
`$047B` = 0, frame 932 `$047B` = `$2F`), with `$0444` and `$047B` set to the track, handed back at
the same frame (`--wram-at 931`); the race then loads track `$2F` + n (checked: `$047B` = `$32` for
n = 3). A measuring tool only (the files are local); the game's own code does the rest. Two input
sets: the movie as it is (players 3 and 4 hold X, 1 and 2 stay on the grid) and a local copy with
players 1 and 2 holding X from frame 1500 too, so every view moves.

**1. The VS sweep (`--race-3d-check`, Direct3D 12, RTX 3080; the race from frame 1016):**

| VS track (`$047B`) | pictures, all four views in 3D (to frame 9000) | views shown in 2D | width word 192 met | cards at their own depth / by their box (all four moving) |
|---|---|---|---|---|
| 0 (`$2F`) | 7,984 of 7,984 | 0 | yes, all four views | 354,573 / 2 |
| 1 (`$30`) | 7,984 of 7,984 | 0 | yes, all four | 383,379 / 0 |
| 2 (`$31`) | 7,984 of 7,984 | 0 | yes, all four | 360,769 / 0 |
| 3 (`$32`) | 7,984 of 7,984 | 0 | yes, all four | 331,320 / 0 |
| 4 (`$33`) | 7,984 of 7,984 | 0 | yes, all four | 376,521 / 4 |
| 5 (`$34`) | 7,984 of 7,984 | 0 | yes, all four | 349,107 / 0 |
| 6 (`$35`) | 5,024 of 5,024 (to 6040) | 0 | yes, all four | 231,006 / 0 |
| 7 (`$36`) | 7,984 of 7,984 | 0 | never | 363,723 / 2 |

No view declined on any track, with either input set: no `# 3d:` line but "the race drawn in 3D".
**Track 6 stops in 2D, not in 3D:** at frame 6051 (6191 with every player moving) the port's 2D
drawing stops with `FATAL: race: an object's drawing never sent: tile (0x1FF)` (race_screen.c's
sprite pass), with 3D off as with it on (a headless run, `SDL_VIDEODRIVER=dummy`); in the hidden GPU
window of `--race-3d-check` the process did not exit after that FATAL (held 30 minutes, then
killed). That wait is port_fatal's error box, which waits for a click whenever
`TG3000_HEADLESS` is unset, as intended for a player. It is the 2D
race drawing, untouched by this phase. The cause: entry 76 (`E0 B0 EE 35`, 16x16 at tile `$1EE`)
reaches tile `$1FF`, video words `$1FF0`-`$1FFF`, which no VS upload writes. Every upload near
there ends at `$1FF0`, and no `clear_vram` runs on the VS path. Asked of the decomp as request AN
(docs/decomp-requests.md).

**The decomp's answer, and the rule (2026-12-08):**
- The patched state is a real seventh VS race. `top_race_prep` copies `$0444` into `$047B`, and
  vs_race_load adds `$2F`. Everything track-indexed is loaded after the patch frame.
- Tile `$1EE` is not a track object. It is the DSP-4's crest mask: `dsp4_objects_part` emits tile
  word `$00EE` first for any object part that the road's crest line cuts, 16x16 when the part list
  is the large one. So it can come on any track where a large part crosses a crest.
- On the decomp's bench (vs_race.txt, firmware DSP-4, `--vram-dma`), words `$1FF0`-`$1FFF` are last
  written by `clear_vram`'s fill with zeros, and by no DMA after it through the VS race.
- The mask's bottom-right quarter is therefore all zero pixels: transparent.

**The rule:** when the VS race's HUD tiles arrive (the end of its load, assets.c), the port marks
words `$1FF0`-`$1FFF` and `$2FF0`-`$2FFF` (tile `$1FF` of each pair's second table) as sent with
zeros, unless an upload already wrote them. This applies to the
VS race only, and to those 16 words only; any upload there still replaces them.
- **The bottom views too.** The stop at frame 6051 is in the bottom pair's table (y 176), whose
  second table is at word `$2000`, so the missing words are `$2FF0`-`$2FFF`. The VS uploads there
  mirror the top's at +`$1000` and also all end at `$2FF0`.
- The decomp measured that range as well (request AN, follow-up). On vs_race.txt it is covered by
  `clear_vram` at step 50, a menu upload at step 1891 (`$614` bytes to word `$2D96`), and
  `clear_vram` again at step 2956. Nothing writes it after that through the VS race (from about
  step 5533), so it holds zeros too.
- **The rule therefore covers both 16-word ranges,** `$1FF0`-`$1FFF` and `$2FF0`-`$2FFF`.
- Test: `game_vs_track6_crest_mask` reaches track 6 with `--wram-poke 931 0x444 6` and
  `--wram-poke 931 0x47B 6`, a new test-only option that writes a word of game memory at a
  refresh. The race passes frame 6051 with no stop.
- **Whole-race sweep (2026-12-08, with the rule):** every VS track 0-7 reached the same way.
  - Setup: `--wram-poke 931 0x444 t` and `0x47B t`, on vs_four_players.txt with players 1 and 2
    also holding X from frame 1500. Headless 2D, to frame 30000.
  - Result: every track draws through its race to the results screen (`--shot 29990`: "drawn
    results"), with no stop.
- **Measured entering the first VS race only.** A later VS race comes from the previous race's
  results screen (`results_screen_load_rest`: `clear_vram`, then its own uploads). Whether those
  uploads reach either range is asked (AN-a).
- **The one-player and split races have the same gap:** their object uploads near the top also
  end at `$1FF0`, and the split's bottom view's at `$2FF0` (traced on race1.txt and two_race.txt).
  The mask's tile `$1FF` would stop them too, though no movie has shown it (autopilot_60k
  included). The rule is not extended there until the decomp measures what those paths leave in
  the two ranges (AN-b): the shop and the menus may write there.
- **AN-a/AN-b answered (decomp bench, USA, general DMA only):**
  - **`$2FF0`-`$2FFF`:** always `clear_vram`'s zeros, on every path measured. This covers the
    first race and races 2-5 of autopilot_60k (each after a results screen and the shop), and the
    split race. Nothing writes it during any race. The VS bottom views' rule, which is the track 6
    stop, is right on every path known.
  - **`$1FF0`-`$1FFF`:** not zeros on the one-player and split paths. Before every race, the last
    writer is the menus' NMI upload queue (`$80:892D`): `$7F:3800`, `$1000` bytes, to word
    `$1C80`, covering `$1C80`-`$247F`. So a zero rule there would be wrong, and none is applied.
    The one-player and split races keep their stop if the mask ever reaches tile `$1FF`; no movie
    has shown it.
  - **A later VS race's top views (`$1FF0`):** not measured, because the bench has no movie with
    two VS races. If that path skips the menu queue upload, the results screen's `$80:BC44`
    (`$7F:0000` to word `$1200`, `$1C00` bytes) would be the last writer, not zeros.
  - **So the top views' zero rule is measured for the first VS race only.** A movie with two VS
    races is the next step, for the decomp to measure.
- This is a judgement on the cartridge's video memory, measured by the decomp, not a record the
  game keeps.
- On the paths the decomp measured, the last write is the menus' or the title's `clear_vram`.
- A path that DMAs over those words between the last clear and the race would differ. None is
  known. (Track 0, every player
moving, runs through the race's end to the results screen at frame 24990 with no stop.)

**The width word.** The VS tracks' row tables do hold 192 (the two-lane road picture) on tracks 0
to 6: in the runs with every player moving, 308 to 2,321 pictures per view and track had a row with
192, most of them on the nearest rows (row 0 to 3). Why phase 4 met only 0 is not established
(its own runs were not counted again; in its two VS movies to frame 2610 players 1 and 2 stay on
the grid, and this sweep met no 192 on track 0 before frame 3338).
`vs_proj_pass` sends the DSP-4 `tab + $102 + k` as the row's line add (vs.c:2150), where
`road_rows_project` sends `$3BEC + k` (`tab + $100`, road.c:2118); the port reads the VS race's at
`+$102`. Where the two entries differ on a shown row (a stretch changing between four and two
lanes: 169 to 696 such pictures a track), the picture says which is right: the game camera's 3D
against the 2D picture on 178 such views (three windows of 60 frames, tracks 0, 3 and 4), read at
`+$102` and, with a temporary switch, at `+$100`: `+$102` the same or closer in all 178 (closer in
143, equal in 35, never farther; means 87.3% / 85.7%, 87.9% / 87.8%, 87.2% / 87.0% of the pixels
the same). So the port's offset is the game's, now measured; nothing to fix. The colours' address
one entry on (`+$202`) is used only for hidden rows, which the self-check cannot see (unchanged).

**The game camera's self-check per VS track** (`--race-3d-camera game` against `--shots` of the
same refresh, the 3D picture's pixel at each 2x2's centre, each view's own 120x104; frames 1800 to
2600 every 200; the movie as it is, so players 1 and 2's views are the start grid): track 0 90.7%
to 94.5% of the pixels the same (97.0% to 98.7% within 24 of 255 a channel), track 1 86.0% to
96.4% (96.7% to 99.3%), track 2 91.7% to 95.2% (97.0% to 98.2%), track 3 90.9% to 97.7% (96.9% to
100.0%), track 4 87.0% to 96.7% (95.2% to 99.9%), track 5 90.3% to 95.8% (96.2% to 99.4%), track 6
92.5% to 98.0% (98.1% to 99.4%), track 7 91.5% to 93.3% (97.1% to 100.0%). On windows of 330 frames
(every 11) where the near rows turn two-lane (tracks 0 to 6, the movie as it is, so players 3 and
4's views only): those views 91.0% to 93.6% the same on average per track, the others 92.3% to
93.2%. The top pair's views met 192 only in the runs with every player moving, and were
self-checked there only in the transition windows below. What differs is phase 4's: the grass bands' and the road's edges
by a line or a pixel, the cards' edges.

**2. The three-player self-check** (vs_three_players.txt, frames 1800 to 3000 every 200, each view
its 120x104): 88.5% to 94.3% of the pixels the same (95.6% to 98.6% within 24); but as recorded only
player 3 drives (players 1 and 2 stay on the grid: 92.8% and 92.2% at every frame), so it was run
again with players 1 and 2 holding X too (a local copy): **88.4% to 98.2% (95.6% to 99.9%)**. Next
to it, by the same method: two players (vs_two_players.txt, 1800-2800 every 250) 88.7% to 95.5%
(95.4% to 99.2%), as phase 4; four players 90.7% to 94.5% (97.0% to 98.7%), and with every player
moving 85.7% to 95.5% (94.8% to 99.6%).

**3. The Japanese and European cartridges.**
- **All ROM reads of the 3D walks checked** (race_screen.c, `race_3d_*`): `$83:ACEC` (the scale
  table, `race_3d_car_owner`) through `tg3000_rom`; the VS handlers' table `$82:8000 - 2` and the
  one-player race's `$82:80CE` through `tg3000_rom`, their words compared through `code_us(0x82,
  ...)` (56d115b), as vs.c:2408 and race.c:3135 do. Two raw reads, on purpose, as the decomp's own:
  the segment words at `$84:0000 + s` / `$84:0010 + s` (below `$8000`: not ROM, `tg3000_rom` leaves
  any such address as it is; mode1.c:1693 and race.c:1279 read them raw), and a row's colours at
  bank `$90` + the address the game wrote in its row table (a pointer out of work RAM, the
  release's own, used raw by the rule of "The Japanese and European releases"; mode1.c:1270,
  vs.c's `vs_proj_pass`). Everything else the 3D facts read is work RAM, or the road pictures and
  object drawings race_screen.c already decoded from the release's own blocks.
- **Japan: kept in 2D, the reason made precise.** The port does not draw the Japanese race yet
  (docs/releases-jp-eu.md: `release Japan: the race not drawn (frame 7890, ... race: unexpected
  size of $8F:85F5 (0x9C0))`, the race HUD font): with the decline lifted (a temporary switch),
  tests/movies/race1_jp.txt gave 0 race pictures to draw (its first 50, frames 7840-7889, are not
  lit), so there is nothing to build a scene from or to compare. The decline now reads "the
  Japanese cartridge (its race is not drawn natively yet: the race HUD font $8F:85F5 is the
  release's own size, not measured)". The Japanese VS and split races stop the same way (the
  decomp's jp/vs_race.txt and jp/two_race.txt, offset 150: `the race not drawn` at frames 5556 and
  10823, the same font; 84 and 49 pictures before it, all given that reason), so the reason holds
  for all three races. The decomp's jp-12 marking vs_road_rows, vs_road_project and
  the track setup verified on JP makes the JP rows sound, but the port's 2D race is the blocker.
- **Europe: enabled.** With the decline lifted:
  - one player (race1.txt, offset 150, to 16000): 8,110 race pictures, all in 3D, 201,074 cards
    at their own depth and 6 by their box: the USA's numbers exactly. The game camera's
    self-check, frames 8000 to 15800 every 600 (14 pictures): 94.4% to 97.3% the same (97.5% to
    99.4% within 24), and the 28 pictures (3D and 2D) are byte for byte the USA cartridge's.
  - the split race (eu/two_race.txt, offset 150, to 20000; the race from 10823): 8,536 pictures,
    all with both views in 3D (465,392 cards at their own depth, 4 by their box). Self-check,
    frames 12000 to 18000 every 2000: the top view 89.9% to 98.4% (96.7% to 99.1%), the bottom
    93.4% to 95.5% (97.8% to 98.6%); the USA's two_race.txt at the same frames 91.2% to 95.2% and
    90.9% to 96.1% (phase 3's numbers again).
  - the VS race (tests/movies/vs_two_players.txt, recorded on the USA cartridge; on the European
    one its race starts at frame 1616, not 1016; correction, 2026-12-08: on this cartridge that
    movie is one press short and raced 1 PLAYER, `$03DC = $0012`, not two: the numbers below are
    that race's; the tests now run tests/movies/eu/vs_two_players.txt, two players, see "The
    European VS movies"): 994 pictures to 2610, all four views in 3D.
    Self-check, frames 1800 to 2800 every 250: 84.3% to 95.0% (93.0% to 99.9%); the lowest, player
    1's view at frame 2800, differs in the horizon's band and the tree cards' edges, as the USA's
    lowest views do. vs_four_players.txt and vs_three_players.txt do not reach the VS race on this
    cartridge (0 race pictures to 2610; found 2026-12-08: the same missing press, "The European VS
    movies").
  - eu/autopilot_60k.txt to 60000: 8,152 race pictures in 3D (13 split, 9 VS, from the title's
    demos), none in 2D.
  - The game's memory with 3D on and off: the same, byte for byte, in all three (the tests below).
  So the European cartridge is drawn in 3D as the USA's. On it the 3D facts run under frame.c's
  screen guard (`race_3d_facts_guarded`): they read the bands and tables the same picture's 2D pass
  already read under that guard, so a stop is not expected, but if a fact measured on the USA
  cartridge misses, the picture is shown in 2D with the reason "a fact measured on the USA
  cartridge missed on this release (noted on stderr)", and the game goes on (on the USA ROM the
  guard is never armed, as before).

**Tests** (GPU only, 77 elsewhere or without the cartridge; one at a time; label `release_jp_eu`):
`game_race_3d_eu_check` (race1.txt to 8300: 300 race pictures, all in 3D),
`game_race_3d_eu_split_check` (eu/two_race.txt to 11200: 300 with both views in 3D),
`game_race_3d_eu_vs_check` (since 2026-12-08 eu/vs_two_players.txt to 2100, its two players checked
at frame 611: 300 with all four views in 3D, frame 2090's four views with owners), `game_race_3d_eu_{one,split,vs}_memory_on` / `_off` / `_same`
(`--wram-out` 9000, 11200, 2000: the 131,072 bytes the same), and `game_race_3d_jp_declined` (replaced
on 2026-12-09 by the Japanese 3D tests, "The Japanese race in 3D")
(race1_jp.txt to 7900: frame 7840's line gives the Japanese reason). The VS sweep's eight tracks are
not tests (their memory files are local, as the 47 track races' are).

**The suites** (the tree of a36a734 + b3860b7, decomp at the pin 3aa06dc): Windows (`ctest -j2`,
`SDL_AUDIO_DRIVER=dummy`, Direct3D 12) 291 of 291 passed, none skipped (the 16 new phase 5 tests
among them, with both cartridges present); Linux (the test machine, its own copy with the 20
reference pictures the tests compare) 291 tests, 255 passed, 36 skipped (every 3D and GPU road
test: no GPU renderer there, 77 as designed), none failed.

**The rule kept (every new input, for the owner's veto):** no new game input. The European
cartridge's 3D reads the same work-RAM addresses and the same ROM tables (through its map) as the
USA's; gpu_race3d.c and the shaders still take only points, colours and finished pictures. The
screen guard around the facts is the port's own control flow. The VS width word's place `+$102`
and the hidden rows' colours `+$202`, listed in phase 4, are now met with 192 and measured.

**Still not checked:** a player's session by hand (only movies in hidden windows); the VS race on
track 6 past frame 6051 (the 2D stop above); the European VS race with three or four players (the
movies do not reach it); the Japanese cartridge (its race is not drawn); Linux's Vulkan (no GPU
renderer on the test machine); the hidden rows' colours one entry on (`+$202`), invisible to the
self-check; a VS view whose rows reach 32 slots (none seen); the guard's trip branch in
`race_3d_facts_guarded` (never run: no European picture tripped it); the shots of the newly enabled cases
(2D beside the chase camera: the European one-player race twice, the split race, the VS race) were
looked at, not compared by number.

## Two VS races in a row (2026-12-11)

The VS mask rule (words $1FF0-$1FFF and $2FF0-$2FFF drawn as zeros where the race never sends
them; decomp request AN) was measured on the first VS race only. A later race is reached through
the league table, which might leave those words holding something else. The decomp asked for a
movie that reaches it (AN-a).

**The movie:** tests/movies/vs_two_races.txt. It is vs_four_players' 4 PLAYERS start with all
four pads holding X through the first race.

- The first race ends and the league table shows from about frame 14000 (the decomp's bench: step
  about 14000 too). It waits for a new press: every pad lets go at 29900, then X is pressed at
  30000, 30400, 30800 and 31200.
- The next VS race is drawn from about frame 30400, and all four pads drive it from 31500.

**Measured in the port** (2D):

- On the races the game picks, both races are drawn to the end, with no stop. The second ends at
  the league table again by frame 44990.
- With the first race patched to index 6 (track 6, as `game_vs_track6_crest_mask`), the second race
  is the game's own pick after it. It is drawn mid-race with no stop.
- Patching index 6 again during the league table (frame 30050) crashed the port in decompress.c (a
  read outside the ROM). That is the patch's own mix of an old and a new index, not a game path,
  so it was dropped.

**Tests:** `game_vs_two_races` and `game_vs_two_races_after_track6`, each drawn mid-race at frame
36000 with no stop.

**Answered by the decomp (AN-a, 2026-12-11):** with this movie on its bench (inputs +150 steps, a
minimal multitap added in its scratch copies, the DSP-4 firmware), words $1FF0-$1FFF and
$2FF0-$2FFF hold $0000 through the second VS race. Their last write is clear_vram ($8A:8DEC, step
13667) before the league table; no DMA or VMDATA write after it touches either range, through step
33300. So the port's rule (zeros where the race never sends them) holds for a later VS race too.

## 3D: the flick found and the road further (2026-12-12)

This replaces what "3D: the car's size and the far distance" below says about the flick ("the game's
own") and about the road past the 27th row ("not started"). Both were wrong or are done.

**Why the flick was not found before.** The earlier test compared each picture with the ones right
before and after it. A race step is shown for two refreshes or more, so a picture's neighbour is its
own repeat, and something missing for one step never stood out. This time the 3D's facts (the sky's
line, the far colour, each card's depth and whose it is) were written out for whole races and
compared step by step.

**What was wrong, all of it the 3D's own:**

- **The far ground's colour.** It faded toward the colour of the 2D picture's line just above the
  road. That line is a mountain, a tree or the sky from one step to the next. In the split race's
  bottom view, with a hill up to the top of the view, it is the black divider: half the ground went
  black for one step (split_hold.txt frames 9443 and 9715). In one shop_lvl5 race the colour jumped
  by a tenth or more 45 times.
- **Whose sprite is whose.** Each sprite was given to a car or an object by where it stood on the
  screen. Neighbouring posts took each other's for a step: in one shop_lvl5 race an object followed
  had no sprite at all in 385 steps, between two where it had.
- **The console's own limits were copied.** The 2D picture drops a part when its line is already
  full, and cuts parts at a crest and at the screen's sides. In the 3D scene that showed as a tree's
  thin slice at the side, or as bare hilltops.
- **A band of grass across the road where two roads merge.** At a road edge (`road_edge_send`, flag
  `$8001` / `$8002`) road 1 goes over to the other road's line from one row to the next. The 3D joined
  the two places with one strip, so for that strip there was no road in front of the car. Seen in the
  split race of race1_demos.txt (41336); one player has them on track 17 (race_track17.txt).
- **A bite in a coloured lane** (reported by the owner from a picture). Below the first road row the
  lane's edge was taken from the 2D picture's window, also where the window was cut by the screen's
  side, and the cameras behind see past that side (shop_lvl5 frame 6200).

**What it is now:**

- **The sprites noted as the game sends them** (port/screens/race_tap.c). The decomp's race.c,
  mode1.c and vs.c are compiled with five of its sprite list functions' names turned into ours;
  each notes what it is given (the object's scale and place, each part's place and tile word) and
  calls the decomp's own. The submodule is untouched, the game's memory is not written, and the
  notes are outside the saved state. The 3D picture uses the stream whose entries are the ones in the
  sprite table shown. Parts the 2D picture leaves out are drawn. Just after a state load, until the
  next stream, the old way is used.
- **The road past the game's rows** (race_screen.c, "The road past the game's rows"): the rows 28 to
  59, from the same track data the game's builders read (`$82:DFAD`, `$82:E503`, `$85:BF78`), with
  their state carried on in plain variables: the kept height, the armed jump, the segment, the last
  track event. Nothing is written and none of the game's functions is called.
  - Their places go on with the projection's own sums (each row the curve joins the turn, and the turn
    the place). The fractions the memory does not keep come from a straight line through the game's
    27 or 28 rows. Checked by giving it only the first 20 rows and comparing the last one: 0.02 to
    0.12 world units off on average, 1.0 at worst (about 46,000 views, four races).
  - **The check:** the game builds the same rows itself when it gets there. Every --race-3d-check run
    compares them word for word and prints how many (`race 3d road ahead`). On all three cartridges,
    one player, split and VS: more than 100,000 rows compared, the farthest shown among them, none
    unlike.
- **The objects and cars on those rows** come from the track's table (`$8CB3`) and the cars'
  records. Their pictures are the farthest the game has drawn of the same kind and colours in this
  race, kept as pictures (the game loads others into the same place of its sprite memory). One
  picture a kind, its colours and its place in the entry (a bonus ball, its shadow): not its height,
  which a floating object changes, or the ball would be kept at each height and drawn at all of them.
  An object of a kind not seen yet this race is missing until it is seen. These pictures also stand in
  for the farthest objects the game leaves out when its sprite table is full.
- **The far colours:** from 1400 units on, a row's colours go toward the mean of the 8 rows around it. The
  grass's stripes repeat every 8 rows, so the mean does not change as they move. No fade toward the
  horizon any more. (The flat green above some crests, shop_lvl5 3320, is the game's own background
  picture; the 2D shows it too.)
- **The sky's bottom** stands on the highest ground the camera sees (the game's camera: as before).
- **Forks and merges:** the strip after a road edge starts on the other road's line (as
  `dsp4_road_edge` moves the row's end), and where they merge road 2 starts on that same row.
  - The last visible row worked out from the rows before the edge: mostly within 1 unit, 16 at worst
    (3,000 views), but for two steps of race1_demos.txt. In those two the game's own rows are broken
    for one step as the roads merge, and the road is gone from the 2D picture too: the original's own
    blink, kept.
- **The lane's edge** where the screen cut it: the first row's own edge, or the row's under the car.
- **The game's own camera** (Original view) shows none of the added rows or their objects.

**Measured:**

- Each object followed by its place on the track, step by step, through whole races: gone for one
  step in 0 of 104,235 cases (one player), 0 of 54,015 (split), 0 of 256,417 (VS) and 79 of 136,854
  (autopilot_60k.txt).
  - Those 79 were six pictures that fell back to the old way: with its sprite table exactly full the
    game drops the last entry, and the notes did not match. They match now. Every --race-3d-check run
    counts such views (`views without their sprite stream`).
- Objects appearing nearer than the road's end: 22 in one race of shop_lvl5, 23 in the split, 25 and
  20 in the two VS views driven, 96 in autopilot_60k.txt (its six fallback pictures among them). They
  are of a few kinds, seen for the first time in that race.
- Pixels that show for one step only (they differ by more than 60 from both neighbouring steps, which
  agree within 20), a step on average, the 2D picture doubled in size beside the 3D:

  | Frames | 2D | 3D before | 3D now |
  | --- | --- | --- | --- |
  | shop_lvl5 3000-3500 | 1,533 | 1,286 | 1,454 |
  | shop_lvl5 4000-4500 | 1,061 | 879 | 984 |
  | VS 4400-4800 | 1,205 | 856 | 994 |

  This counts the stripes and the trees going by, so it does not find the flick: it did not see the
  split's black ground either. The 3D stays under the 2D; it has gone up, with more objects drawn
  and drawn whole.
- The game camera's self-check, with all of it in:

  | Race | Pictures | Pixels the same | Within 24 |
  | --- | --- | --- | --- |
  | One player (shop_lvl5) | 30 | 94.9% to 98.9% | 98.0% to 99.6% |
  | Split (split_hold) | 16 | 93.4% to 97.5% | 97.3% to 99.1% |
  | VS (vs_four_players) | 17 | 91.6% to 94.7% | 97.6% to 98.5% |
  | A track with forks (race_track17) | 26 | 92.4% to 97.8% | 95.5% to 99.6% |

- A real window (768x672, GPU renderer, real time) read back at every refresh, the split race to frame
  9800: 3,145 pictures in 3D in a row, no refresh missed, no half of the picture that gets lighter or
  darker for one step, no jump in the black pixels.
- The same for one player, before the last changes (forks, the far colours' 8 rows): 3,125 race
  pictures, all in 3D, none black or in 2D between them, none missed. Six one-refresh brightness changes; the two stretches looked at
  were the game's own blinking "RECHARGE!", with only that and the clock changing inside a step.
- The facts and the scene: 1.0 to 2.5 ms a picture.
- The whole suite at d38dfd3: Windows 314 of 314; Linux 314, none failed (the GPU tests skip there).

## 3D: the car's size and the far distance (2026-12-10)

**The owner's report:** in 3D the car is too small, the picture "flicks" now and then, and the
draw distance looks wrong.

**What was measured** (shop_lvl5, frames 3000, 4000 and 5000, the 3D picture against the 2D one
of the same frame):

- **The car.** The player's car stands close to the game's camera, so every unit the chase camera
  moves back shrinks it quickly. Its width was measured as the widest run of its purple body's
  columns in the lower half of the picture, 3D against 2D at the same frame.
  - The old chase camera (200 back, 100 up, 10.5 degrees down) drew it at 0.47 to 0.48 of its 2D
    width.
  - A sweep of the camera from 200 to 45 back (pictures in out/, local) changed it little from 200
    to 110 back, and a lot below that.
- **The far distance.** The road ends at the game's 27th row. Past it, the 2D picture's grass rows
  are stretched up to the horizon. The higher the camera, the more of that flat band shows.
- **The flick.** Every 3D picture of 400 race frames in a row (3000-3399) was compared with its
  neighbours. None stood out from both neighbours. Not reproduced yet; the owner is asked where
  it shows (track, mode).

**Decision: the chase camera much closer and lower, not the player's card scaled.**

- **Chase:** 60 back, 25 up, 3 degrees down. The car is 0.74 to 0.77 of its 2D width, and less of
  the stretched band shows. The road's curves and hills are still seen in perspective.
- **Low chase:** 40 back, 16 up, 2 down; the car 0.81 to 0.83.
- **High and the game's own camera:** unchanged (High: the car 0.24 to 0.27).
- Scaling the player's card alone would make it stop matching the opponents beside it. Making the
  2D size exact would need the camera at about the game's own place, where the picture is the 2D
  one again.

**Checked:**

- Every 3D race picture of the one-player, split and VS runs still in 3D.
- The game camera, the facts and the memory tests untouched.
- No test is pinned to the chase camera's picture.

**Follow-ups, the same day:**

- **The road's end.** The fade toward the horizon reached only 0.7 of the way at the road's last
  row, so a third of the road's colour stayed there: a visible cut against the stretched rows above
  it. It now goes all the way (`g_fog.most` 1.0), and the road dissolves into the horizon's colour.
  Off for the game's own camera, as before.
- **The flick, looked for again.** A local test was used: pixels where a picture differs by more
  than 60 from both neighbours while the neighbours agree within 20.
  - Pictures 4000-4060 every frame, around the frames where a card is placed by its box (printed
    by a temporary line, removed), in fast mode and in real time.
  - Every picture had such pixels, about 900 of 229,376, in the band of the horizon, the trees and
    the cars.
  - The 2D picture at the same frames had them too, about 200 of 57,344: the same share, in the
    same band, at the same frames. So it is the game's own picture, not the 3D. Nothing was
    changed for it; the owner is asked what the flick looks like and where.
- **A tree over the split race's minimap:** the 2D picture has it too. It is the game's own.
- **More road past the 27th row: scoped, not done** (read of the decomp's `road_rows_build`,
  `$82:DFAD`, src/road.c at `c63d9e0`).
  - A row's curve (`$3AEC`) and slope (`$3B6C`) come from bank `$85` lists by the row's number.
    The list is named by entry `(row x 4 >> 8) x 10 + D+$98`, and the curve is a pure lookup.
  - The rest carries state:
    - the slope is stored relative to `$1E1E`, the height kept by every fourth row;
    - an armed jump (`D+$22`, `$1EE0`) moves the row number past a stretch;
    - the track wraps at `$019A`;
    - a segment pointer (`D+$9C` + `D+$A2`) moves on with the rows, and sets their edges and
      events.
  - So a copy of the next rows would need that state carried along, read-only. That is a phase,
    not a fix.
  - The game places cars and roadside objects only within its 27 rows, so road drawn past them
    would be bare, and the cards would appear in the middle of the visible road at the old
    boundary. With the camera now close and the road's end fully faded, it is not started.

## Asked of the owner (2026-12-11)

- What the flick looks like (the whole picture, or one card) and where it shows (one-player,
  split or VS; a track).

## The Japanese race in 3D (2026-12-09)

The Japanese race has been drawn natively in 2D since "The Japanese race drawn". Its 3D was
declined until it was measured the way phase 5 measured the European cartridge's. It is now
measured, and the decline is gone from `race_3d_picture()`.

As on the European cartridge, the 3D facts run under the screen guard (`race_3d_facts_guarded`).
The guard is armed on every release but the USA's. If a fact measured on the USA cartridge
misses, that picture is shown in 2D with its reason, and the game goes on. No miss was seen.

**What was measured** (the decline lifted for the measurement only):

| Run | Race pictures | In 3D | Shown in 2D |
| --- | --- | --- | --- |
| race1_jp.txt (one player), to 8300 | 410 | 410 | 0 |
| jp/two_race.txt (split, from 10823), to 16000 | 5,177 | 5,177, both views | 0 |
| jp/vs_race.txt (VS, from 5556), to 9000 | 3,444 | 3,444, all four views | 0 |
| jp/autopilot_60k.txt, to 60000 (the title's demos too) | 7,860 | 7,860 (26 split) | 0 |

- **The game's memory, 3D on and off** (`--wram-out`): the one-player race at 9000, the split
  race at 12000 and the VS race at 7000. All 131,072 bytes are the same in each.
- **The game camera's self-check** (`--race-3d-camera game`): the method is phase 1's. The 3D
  picture (512x448, the pixel at each 2x2's centre) is compared with the 2D one of the same
  frame (`--shots`); the comparison script was a local one, out/.

| Race | Frames | Pixels the same | Within 24 of 255 a channel |
| --- | --- | --- | --- |
| Split | 12000 to 15000 every 1000 | 91.9% to 97.1% | 97.6% to 99.0% |
| VS | 6000 to 8500 every 500 | 92.3% to 96.3% | 98.0% to 98.7% |
| Autopilot, the car driving | 10000 to 14500 every 1500 | 93.8% to 99.2% | 97.6% to 99.5% |

  The USA's one-player race gave 92.6% to 98.1%. The race1_jp.txt one-player race gave 96.5% to
  97.2%, but its car stands at 0 km/h there, so the autopilot rows stand for a driving one.

**Tests** (label `release_jp_eu`; GPU only, 77 without the cartridge or a GPU renderer;
`game_race_3d_jp_declined` is gone):

- `game_race_3d_jp_check`, `_split_check` and `_vs_check`: 300 race pictures each, every view in
  3D. The VS check also asks for frame 5890's four views with owners.
- `game_race_3d_jp_{one,split,vs}_memory_on` / `_off` / `_same`: the memory written at 9000,
  11200 and 5900, the same with 3D on and off.
- The European memory tests and these share one loop in CMakeLists.txt. All 3D checks there now
  also fail on "missed on this release".
- Measured: the release label, 40 of 40.

## The European VS movies (2026-12-08)

The USA VS movies (tests/movies/vs_{two,three,four}_players.txt) never chose their player count on
the European cartridge. With `--pads-trace`, `$03DC` was `$0012` (1 PLAYER, set by the X at frame
700) in every one, and the 3- and 4-player movies never reached the race. Pictures of the menus
showed why:

- On this cartridge the X at frame 400 is still spent on the story text.
- So the mode menu (CHAMPIONSHIP / VS MODE) fades in about 60 frames later than on the USA one.
- Everything after lands one menu early: the D presses park the mode menu on VS MODE, the X at 510
  picks VS MODE, and the X at 700 picks 1 PLAYER.

Delaying the presses (`--movie-offset-from`, -50 to -240 from frames 370, 375 and 465) never helped.
It is a missing press, not a delay.

**The fix:** tests/movies/eu/ holds the three movies for this cartridge. Each is the USA movie through
frame 406, then the mode menu's own D and X at 480 and 500, then the USA movie 100 frames later.
They are only button timings, no game data. Measured on the European cartridge:

| Players | `$03DC` at frame 611 | Race | Picture at frame 2090 |
| --- | --- | --- | --- |
| 4 | `$00F2` | drawn, players 3 and 4 driving | hash 97ff13002ea79455, the USA picture at 1990 pixel for pixel (four human drivers) |
| 3 | `$0072` | drawn | differs from the USA's only in the fourth view: the computer-driven car, 238 MPH on this cartridge, 214 on the USA's |
| 2 | `$0032` | drawn | differs in the computer-driven views |

The computer drivers' difference is the European game's own behaviour, as far as the port can see:
the human views match. It is not asked of the decomp; no picture differs where a human drives.

**What it corrects.** Phase 5's European VS race ("3D mode, phase 5") was the 1 PLAYER race. Its
numbers stand for that race. The 3D tests now use eu/vs_two_players.txt:
`game_race_3d_eu_vs_check` checks the two players at frame 611, runs to 2100, and checks the cards
at 2090. The memory on/off tests are unchanged at 2000.

**Tests** (label `release_jp_eu`, 77 without the cartridge):

- `game_release_EU_vs_four_players`: the pad lines at 611, 801 and 1601, and the USA hash at 2090.
- `game_release_EU_vs_three_players` and `game_release_EU_vs_two_players`: the pad lines, and a
  drawn race at 2090.
- Measured: these three plus the EU VS 3D tests, 8 of 8 passed.

## The Japanese race drawn (2026-12-08, after request AO's answer)

**What changed:** the race HUD font `$8F:85F5` is now a per-release measured fact in race_screen.c:
152 tiles (`$980` bytes) on the USA and European cartridges, 156 (`$9C0`) on the Japanese one, and
any other size still stops. The HUD's tile range reaches `$1F3` on JP. Nothing else changed: with
this alone, the one-player, split and VS races on the Japanese cartridge draw with no stop.

**The gate, restated:** the hold below waited on rows `map/verified_jp.txt` marked `failed`. AO's
answer is that no JP or EU race row fails on a compared mismatch. Every live sample matches the
JP original on every movie. The rows read `failed` only for unreached paths, lost cases, or fuzz
from the wrong base, which is the state the European race was already drawn in. The game's C runs
on the cartridge whether or not the port draws it, so drawing adds no game logic. From now on:
- **A compared mismatch** in a row a screen runs holds its drawing.
- **Coverage gaps and lost cases** do not.

**Checked:**
- **The three races:** race1_jp.txt (offset 150) draws from frame 7840 to the ticker at 15925,
  jp/two_race.txt its split race and jp/vs_race.txt its VS race, each with no "not drawn" note.
- **Game memory:** race1_jp's memory at frames 9000 and 12000 is byte for byte the same with the
  race drawn (this build) and undrawn (the build before).
- **Against the USA's picture:** at frame 7850 only. After that the Japanese game's own data put
  the cars elsewhere (AO: the car rows match the JP original), so the USA is no reference there.
- **Not yet:** pixel-checked against the decomp's JP bench pictures.
- **The JP VS race's "MPH":** the VS HUD tiles are compared byte for byte with what the game
  unpacked, so the unit is the cartridge's own.

**Tests (label release_jp_eu):** game_release_JP_race_drawn, game_release_JP_split_drawn,
game_release_JP_vs_drawn. Each takes a mid-race picture ("drawn race") and fails on any "race ...
not drawn" note.

**3D on JP:** still declined, now with the reason "not measured for 3D yet". It waits on the
game-camera self-check and the memory on/off/same tests, as phase 5 did for Europe. (Measured and
on since 2026-12-09: "The Japanese race in 3D".)

## The Japanese race: measured, held for the decomp's JP rows (request AO, 2026-12-08)

**The goal:** the Japanese cartridge's race drawn natively, as the USA's and the European's are,
under the rule that the port relies only on decomp rows `map/verified_jp.txt` marks `verified`
(decomp 97e8f3f, jp-13).

**Measured, with a measuring switch that is not committed** (race_screen.c's font check taking the
Japanese size; the same kind of temporary switch phase 5 used):
- **One fact stops all three Japanese races: the race HUD font `$8F:85F5`.** On JP it unpacks to
  `$9C0` bytes, 156 2bpp tiles (`$158`-`$1F3`); on USA and EU `$980`, 152. Against the USA's
  block: tiles 0-121 the same bytes, 122-151 different, 4 more after them (not read tile by tile;
  on screen the Japanese HUD's speed reads "km/h" where the USA's reads "MPH", and the HUD map is
  the release's own block too).
- **With the switch, nothing else stops:** tests/movies/race1_jp.txt (offset 150) draws its race
  from frame 7840 to the ticker (15925), `jp/two_race.txt` its split race, `jp/vs_race.txt` its VS
  race. The switch still bounded the HUD's tiles at 152, so tiles `$1F0`-`$1F3` never showed in
  these movies.
- **The pictures against the USA cartridge's** (race1_jp against race1.txt, every 50 frames from
  7850 to 15650, 157 pictures, on the same inputs: race1_jp.txt is race1.txt without one menu
  Down): frame 7850 the same. Outside the speed's digits and unit (75 pixels, x 43-63, y
  209-215), the first difference is at frame 8300: the opponents far ahead stand a few pixels
  elsewhere (x 85-106, y 172-180); from 9900 the player's car too (at 10000 the JP car shows 173
  km/h, the USA's 39 MPH, the clock the same). So the game's state differs from the race's start
  on the same inputs; whether that is the Japanese game or C the failed JP rows lack is asked in
  AO. The split race (jp/two_race.txt against two_race.txt, the same inputs but one menu Down):
  the same outside the two speed boxes to 11200 (at 11500 82 km/h against 51 MPH: the same
  speed), the opponents ahead elsewhere from 11300. The VS race on JP reads "MPH" where the
  others read "km/h" (why was not looked into), its countdown one step behind the USA's at the
  same frame.
- **The game's memory with the race drawn (switch) and skipped (as committed):** the same, byte
  for byte (race1_jp at 12000, two_race at 14000, vs_race at 7000).
- **The VS race never uses that font:** `race_screen_draw_vs` draws BG3 from the VS race's own
  tiles; the font is checked only because `race_build` is shared.

**Why it is not drawn yet.** Every Japanese race kind runs rows that read `failed` on JP: the
one-player race's load `race_load` (`0 0 94/99`, the routine that sends this font to word `$5AC0`),
and per frame `race_cars_frame`, `sprite_parts_stream`, `object_sprite_kind0`,
`object_sprite_group`, `sprite_bar_put` and `road_rows_build`; the split race's `mode1_load`
(`0 0 91/96`, the font's other sender) and eight more mode 1 rows; the VS race's
`vs_sprites_view2`, `vs_object_group` and `vs_cars_order`. Their columns are in request AO.
Reading "0 live, 0 fuzz, paths short" as harmless would be guessing why a row failed, so the port
asks instead. The Japanese race stays undrawn (black, noted once), and the 3D decline on JP stays,
its reason now naming the measurement and the request.

**When the rows read `verified`:** the font is taken at the release's measured size (156 tiles on
JP), its check moved out of the VS path, the one-player race drawn and compared with the USA's,
with the memory test above as a ctest; then the split and VS races; then the 3D decline lifted
with the game-camera self-check and the memory on/off/same tests, as phase 5 did for Europe.

**Noted for the owner's review:** `race_cars_frame` and `sprite_bar_put` also read `failed` on EU,
whose race the port draws (it was taken before the per-release files existed).

**The rule kept:** no new game input, no new recognised block in the code. The font's Japanese size
is a measurement of the cartridge's own block at the place the decomp's map gives
(`tg3000_rom(0x8F85F5)`), TG3000's HUD font, not a generic rule.

## v0.2.1-beta: the console window and the sound's pops (2026-12-12)

**The owner's report:** a command window opens with the game; the sound pops now and then.

**The console window.** The program was built as a console program (PE subsystem 3), so Windows gave
it a window of its own. It is now a window program (`WIN32_EXECUTABLE ON`). `console_attach`
(port/platform/console.c) joins the terminal it was started from, if any, and only where stdout or
stderr do not already go somewhere, so the tests' pipes are untouched. A start-up failure that was
only printed (SDL, the window, the renderer) is now in a box too. Test: `program_opens_no_console`.
Note: a shell may not wait for a window program (PowerShell does when its output is piped).

**The pops: not clipping.** 45 minutes of rendered sound over three long movies: peak 0.762, 0 samples
clamped. Two other causes, both the port's.

1. **A note taken over stopped dead.** `mixer_start` on a voice still sounding set its level to 0 at
   once. An effect starts in the step that asks for it, so the cut's fade never ran (a song's note is
   cut one step earlier, and its fade does). Over 40,000 frames of autopilot_60k: 227 times, 212 of
   them over 0.02 of full scale, up to 0.192 (the repeated effect on voice 7, frames 10330-10474).
   Now the old note goes to `g_taken` and fades in 5 ms under the new one. At those 212 places, the
   step the waveform did not announce: median 0.021 and maximum 0.193 before, 0.006 and 0.077 after;
   above its surroundings' 99th percentile in 64 places before, 1 after. The player's events are the
   same line for line, and 0.17% of the samples changed.
2. **The device's queue was never rebuilt.** It started with a cushion of 3 frames; any hold-up used it
   up, and as the game makes one frame a frame it then ran at the edge until the end; past 6 frames
   a whole frame was cut out. `port/sound/device_feed.c` now stands between the mixer and the stream:
   a cushion of 4 frames (67 ms, about 17 ms more delay than before), put back after every gap; the
   queue steered back by playing 0.4% faster or slower when its mean is 800 samples off; a gap's
   edges and a dropped frame's joined over 5 ms. The WAV and the mixer's fingerprint are taken
   before it. Test: `sound_device_feed` (a made-up device and clock: 0.1% of drift either way for ten
   minutes, a hold-up of a second, a fast run); without the steering, the refill or the joins it fails.

**Measured on the real device** (WASAPI, zero volume, autopilot_60k, GPU renderer, 3D on), frames that
found the queue had run dry, in the first 6,000: 26 before, 12 after.

**The 12 left are not the game's.** They come in groups every 26.5 s: on the owner's PC a display
disconnects and comes back about every 27 s (WM_DEVICECHANGE and WM_DISPLAYCHANGE, seen with the
game closed), and Windows holds the program's presenting for up to a second each time. No cushion a
player would accept covers a second; the gap now fades out and in, and the sound is whole after it.

**Not checked:** nobody has listened to it yet; the size of the old cut against the cartridge's own
(the console cuts a voice with its own short fade) was not measured.

**Suites (2026-12-12):** Windows 316 of 316; Linux 315, none failed (the GPU tests skip there).

## The unfinished item "White out", and the hacks by other people (2026-12-13)

**Why.** A reader pointed to ByFTR's PT-BR hack (romhacking.net.br, topic 3736, v1.0, 2026-11-30). Its
page says that its new item uses the space of an item the original left unfinished. Nobody had searched
for other people's work on this game before. The item was then looked for in the original ROM and the
decomp (c63d9e0) alone; the hack's patch was not downloaded or read.

**The item is list 10 of the shop** (level byte `$039B`, the 'P' of the cheat lists). Its name in the
ROM is "White out", next after "Infra-red" (list 9). What exists:
- the name, a shop panel text and a "new development" text (a device used against the opponents'
  infra-red), an icon (`$80:A1A3`), a view (`$80:B048`) and a buying entry (`$80:9750`);
- a place among the race's items: item 4, count `$0252` (player 2 `$0305`), and its button bit `$0100`
  in the table `$86:DD59`.

What is missing:
- the shop never opens list 10 (its count stays 0 in every variant);
- **nothing reads bit `$0100` of `$1E9C`**: the decomp's race code tests `$0010`, `$0020`, `$0040` and
  `$0080` only, so using the item does nothing.

**A player who has it can choose it** (checked the same day, by putting `$039B` in the memory): the race
shows its light beside the lap, its icon (a black P on white) and its four charges; pressing the
button does nothing and spends nothing. The Japanese and European ROMs were not checked for it.

**Reuse.** The hack's page states no licence or permission. Its art, texts and code are not used here;
the port does not load its ROM (1.5 MB; `port/rom.c` takes the original sizes only).

## White out, a mod (2026-12-13)

**A MOD, not in the original game, off by default** (`[game] whiteout_mod`, `--whiteout-mod`, the menu's
Race > White out mod). `port/platform/whiteout_mod.c`.

**The cartridge's own, only let through:** the shop's list 10 (its screen, texts, price 180,000, the
purchase into `$039B`), the light, the icon, the choosing and the four charges (`$0252`).
- **The shop:** `cheats_shop_split` raises list 10's count to 1 for the visit and gives the real one back
  at the join, as the shop unlock does. The shop's list ends at its first count of 0, so White out
  shows only when lists 1-9 are open: late on hard, or with the unlock. Not on the Japanese cartridge
  (its shop is not checked, as for the unlock).
- **One picture row** was missing from the port's table: `+$5180`, `$40` bytes, sent once it is bought
  (`$81:BCEA`). The item has no turning picture: the cartridge holds none.
- **Passwords** carry the byte (`password_pack`'s `$0393-$039C`). Without the mod the item does nothing.

**This port's own, the effect.** The shop's text says it is used against the opponents' infra-red. The
computer's cars have no sight in the game, so for them it is a design:
- the cars up to 48 road segments ahead get a sideways speed (`$FADB`) of `$0400` away from the player,
  stop at the road's edge, and get their own back after 150 refreshes. **Their speed is not touched**;
- a second human player's view goes white for 40 refreshes and clears over 90 (drawn over the
  picture by `overlay.cpp`; nothing of the race changes for them);
- with one player and nobody in reach, or no charge left, the empty boost's sound and no charge spent.

Measured on `whiteout_race.txt` (19 cars, used just after the start, the slowest case): 2.5 s later 17 of
the 19 stand at the road's edges; with the mod off they are spread from -157 to 169. The six speeds
compared are the same with the mod on and off. 1.4 s after the end the cars are coming back in.

The button is read from the pad's word and the player's own key (`$03A1`, `$03D0`), not from `$1E9C`,
which both players share and each race step clears. A replay needs `--whiteout-mod`: the debug report's
replay options name it.

## The top five and the percentages (2026-12-13)

Off by default (`[game] race_top5`, `race_percent`; `--race-top5`, `--race-percent`).
`port/platform/race_info.c`, read only.

- **In the game's own panel.** The first version drew them with the menu's letters over the picture; the
  owner found it ugly and foreign to the game. They are now words of the race panel's BG3 map
  (`race_info_hud`, called where `race_screen.c` builds the map), in the cartridge's letters
  (`$8F:85F5`; tiles up to `$1D1` are the same in the three releases) and colours: the green of POS
  and LAP, the yellow of the figures, yellow for the human player's name. So the 2D picture, the higher
  resolutions, the filters and the 3D race all show them. The percent sign is the only new drawing.
- **Order:** the cars' progress as the game compares it for the POS (`race_positions_update`); cars that
  finished keep the game's places (`$0446`). `$1E6A` is not the race order: it ignores the laps. On
  `shop_lvl5.txt`, 86 changes: player 1's place is the POS in 81, and in the other 5 the game
  had not yet updated its own.
- **Names:** the results screen's (`player_names_put`, then `$8A:9DEE`).
- **Fuel:** `+$58` of `$28`. **Protection:** what is left of `+$5A`, the damage, of `$FFFF`.
- **Checked:** 3D, one player: 3,925 pictures, all in 3D, 0 road rows unlike; split: 1,545 the same; at
  3x, 300 pictures give the 256x224 one back. USA, EU and JP races read without a stop.

## The top five on the map (2026-12-13)

Off by default (`[game] race_map5`, `--race-map5`, the menu's Race > Top 5 on the map).
`race_info_map` in `port/platform/race_info.c`, read only; one player and the split race.

- **What the game does:** it puts two marks in the sprite table (`minimap_car`), but the map is drawn over
  the sprites, so a mark shows only where a hole is cut for it (`track_map_dot_put`): player 1's alone in
  the one-player race, both players' on both maps of the split race.
- **The marks** are the game's shape (3 x 3 pixels, a black edge, 5 x 5 without its corners) in the panel's
  colours: yellow for the leader, white for the other four. No car's paint is either, so the players' are
  always told apart. The leader is drawn over the others; the human players' marks, taken from the view's
  sprite table, stay the game's over all of them, whatever their place.
- **Where:** the map's table at `$7E:4F31`, by the car's own `$FAB6`, branch bit (`$FADE` `$22` = `$20`) and,
  on the two roads with two ends (tracks 17 and 27), its laps `$FAD3`: the rules the game has for the
  players. The branch bit often stays set after the fork; there the table's two places are equal.
- **In the panel's layer** (`race_bg3_pixel`), so the 2D picture, the higher resolutions and 3D all show them.
- **Checked:** on the 47 tracks, at two frames each, no stop, and player 1's place by the same rules is the
  game's in 93 of 94; the other is one pixel off, as the car enters the next piece. 3D: 3,725 one-player
  pictures and 677 of the split, all in 3D. At 3x, 300 pictures of each give the 256x224 one back.
  24 races of random presses with every extra on: no stop. Europe and Japan, one player and split: the
  same.

## The ghost car (2026-12-13)

**A stop in every release so far**, found by a random race: "an object's drawing never sent: tile (0x127)".

- **The original's own slip.** The race draws the cars from its order list, 20 words at `$1E6A`, then an
  end word (`$1E92` = `$0424`, whose place reads `$FFFF`). The loop (`$82:CEFD`, the split's `$82:D4EB`)
  tests the difference's sign (`BMI`), and `$FFFF` less the row is negative: when the player is ahead of
  every car of the lap it walks past the end, through unrelated words. In the stopped race `$1E9E` held 4,
  and "car 4"'s place fell on a row of the road: a car that is not there was drawn, in part with a drawing
  the race never sends. The decomp's C does the same, rightly.
- **The console** shows what an earlier screen left in video memory for that piece. **The port** now leaves
  it see-through, as its 3D pictures already did, and says so on its output (eight lines at most)
  instead of stopping.
- **Checked:** the race that stopped runs to its end; in 3D, 2,877 pictures, all with both views in 3D.
  96 random races in all (18 + 36 two-player, 6 + 12 of 1 PLAYER SPLIT, 24 of one player): two of the
  72 split ones met it (tiles `$127` and `$1F9`), the second confirmed by tracing the car loop: a car
  read at `$1E96`, in that very picture. After the fix none stops. Test: `game_split_ghost_car`.
- **The suites with this and the map's top five:** Windows 330 of 330 run and passed; Linux 329 tests, 282
  passed, 47 skipped (3D and GPU: no GPU renderer there), 0 failed (one test's expected text was mistyped;
  corrected and run again there).

## The two-player shop: player 2's items (2026-12-13)

**A fault in every release so far:** player 2 opening any shop item stopped the program ("player 2's
item picture or static (not measured)"), a guard left from when only the lists had been compared.

- **The one difference between the halves:** the panel's static uses tiles 442 on for player 1 and 477
  on for player 2 (`D+$62`, from the shop's records at `$81:8B35` and `$81:8B50`).
- **Compared with the bench** (`two_shop_player2_item.txt`, player 2 opening Engine; every 5th frame,
  9501 to 10201): player 2's half exact in 116 of 141. The others differ in small boxes while the text
  types, as player 1's do, and in the opening's phase.
- **Both players at random:** 24 runs of 5,400 refreshes each, every list open, both pressing buttons at
  random: no stop; the memory of eight of them shows both players buying, from nine different lists between them.

**Split screen, the items:** choosing Jump, Attractor or Warp in the split race stopped the program too
(decomp request AP: never-run branches of mode 1's panel). Fixed in decomp `efb5c13`, pinned here.

- **A second stop, the port's own:** with all four items in both players' hands (White out makes the fourth,
  so only with the mod) the load sends no marker word at all, and `assets.c` waited for a run of words.
  Mode 1's last marker note now settles that case.
- **Checked** (`tests/movies/split_items.txt`, the items put in memory): each player chooses and uses
  each of the five items, on the three releases, with no stop. In 3D, 1,977 pictures, all with both
  views in 3D, 621 road rows compared, 0 unlike.
- **Both players at random:** 24 races of 9,000 refreshes (18 two-player, 6 of 1 PLAYER SPLIT) with random
  items owned, the top five and percentages on: no stop.
- **The glare** covers the rival's view only, whichever player uses the item, and now keeps to the
  picture, off the game's black border.
- **The suites at c023379:** Windows 326 of 326 run and passed;
  Linux 325 tests, 278 passed, 47 skipped (3D and GPU: no GPU renderer there), 0 failed.

## The menu in Portuguese (2026-12-13)

`[game] menu_language` (auto, en, pt), `--menu-language`, the menu's Game > Language. The owner asked for
something more before the release; most of the players so far are Brazilian.

- **Only the port's own texts:** the menu, the notices on the picture, the window's title during one, and
  the boxes at the start. The game's texts are the cartridge's. The terminal, `tg3000.ini`, passwords.txt,
  records.txt and a report's setting lines stay in English.
- **`tr(english)`** (`port/platform/menu_text.c`): the code keeps the English text and asks for the one in
  use; a text with no line there is shown in English. The menu's ids, the captures and their traces use the
  English, so the language can change with the menu open. The cut with "..." never falls inside a letter.
- **auto** is the default: Portuguese when it is the first of the system's preferred languages. Tests and
  replays stay in English unless asked.
- **Checked:** `menu_text_check` (the 364 texts: conversions, letters, none twice), and every screen of
  `--menu-capture` looked at in Portuguese.
- **The suites with the menu in Portuguese:** Windows 332 of 332 run and passed; Linux 331 tests, 284 passed,
  47 skipped (3D and GPU: no GPU renderer there), 0 failed. After them only the language of the boxes shown
  before `tg3000.ini` is read changed (main.c); the 29 menu, settings and save-state tests ran again and passed.

## Very Hard, a mod (2026-12-14)

**A MOD, not in the original game, off by default** (`[game] very_hard_mod`, `--very-hard-mod`, the menu's
Race > Very Hard mod). The owner's design: docs/proposals/very-hard.md. `port/platform/very_hard_mod.c` and
`very_hard_rivals.c`.

- **The difficulty.** The game has two bits for it and uses three of the four values; at 3 its own code goes
  wrong (the easy track order, no ending text, the next difficulty carried into the music's bit). So the game
  stays at hard and a flag of the port's says Very Hard. OPTIONS' line is drawn with the game's own text
  code; a press on HARD is seen as the step 2 to 0 between two drawings of the line.
- **The save file, not a password** (the owner's choice, 2026-12-14): `saves/very_hard.sav`, written before each
  shop visit that follows a race, the one before it kept as `very_hard.bak`. It holds the block the game
  seals itself (`$0366`, `$7A` bytes), the points, the last order, the next track and the rivals. CONTINUE
  gives back what `password_entry_check` gives, then the points and the order once the championship's
  start has cleared them. Out of the first ten, the last save takes the player to that race again; a system
  ended out of the first five gives back where the system began, rivals and all (kept in the same file). A new
  championship's first save leaves the older one as `very_hard_previous.sav`.
- **The rivals' engine is the player's** (`player_car_frame`): power, gears, drag, clutch, nitro, fuel and damage
  with the cartridge's tables. In a bend they lift where the tires' hold answers the bend's push: `256 x (128
  - bend / 64) / tires`, which gave 107 to 240 for the six tires, as laps measured with them do.
- **The same car, the same speed** (the owner, after two races played, 2026-12-14: "na prática o 5% menos
  veloz foi um tiro no pé", easier than Hard on the second track). Before, a rival's speed was its sums' times 232
  to 238 / 256: 8% off on a straight. Now nothing is taken off; only parts make a car faster or slower.
- **The start.** A player who holds the throttle while the light is red stands still for up to 144 refreshes
  after it (`player_car_frame`: the revs held, 9 at most, run down by 1/16 a refresh before the clutch is in).
  Hard's cars know nothing of it and are at 90 by then; the mod's first rivals all made that mistake. Now each
  has few revs at the light (`Style.start` and some luck: 8 to 38 refreshes of wait). The test driver starts 15
  refreshes after the light.
- **Nitros.** Four, as the player's; before, all were spent at the same three moments of a race, and nothing
  showed them. When: the first at the light by some, by the others each at a moment of its own in the first lap (all
  together it gained nobody anything: 2 or 3 units over the pack, where one alone gains 7 to 30), the
  other three by style (`AT_START`, `EARLY`, `EVEN`, `LATE`, `FIGHT`: with a car close ahead), none taken home.
  Seen: `rival_flame.c` sends the player's fire lists (`$86:C8B2`) before the rival's car in the sprite
  stream, so the 2D, 3D and split pictures all have it. The game keeps one place for the fire's tiles a view
  (`$1F24`, `$1F26`), so a picture has one step of the fire for all: the player's while theirs burns (then only
  near rivals show one), else the nearest rival's (the steady ball, or the streak of 12 x 4 points for a small
  car). No sound: the game's nitro sound would be taken for the player's own.
- **Styles** (`k_style`): one for each of the cartridge's nineteen names (`$8A:9DEE`), the same in every
  championship (the owner's choice, over styles drawn at each new game): the parts it likes, how long it saves,
  the items it wants, the start, the nitros, the line. By name and not by car number: with
  two players the names begin one car later. Who grows is left to the races, and the shop has some luck
  (a part's worth times 0.75 to 1.25). Balanced over simulated championships until every name had its turn: in 104
  seasons with another simulated player, all nineteen were the driver with most wins at least twice, none more than eleven times.
  On the road the styles must weigh nothing, and cars this alike show everything: one unit of speed more in the
  bends (a first "bold" style, 1 in some 110) put its five names in front of nearly all the others. Without it,
  96 races with equal cars (six tracks, sixteen draws) gave mean places from 9.0 to 11.7 of 20, with 0.6 of noise,
  and eighteen of the nineteen won at least one; the test driver's mean was 11.2, with eighteen wins.
- **The secret bonuses, for the rivals too,** by the player's rules and the cartridge's values (`$84:A2DB`): no car
  run into, no object hit, never off the road, a nitro burning at the line. The player alone had them, up to
  160,000 a race beside a first prize of 100,000, so a player who won went out of everybody's reach. The race
  ends with the players' finish: a rival still on the road with a nitro left counts as burning it at the line.
- **Lanes:** a rival lifted to 55 on every lane it wanted. Now only when what is left of the lane, at its speed,
  is too little; a whole lane at full speed is mostly enough.
- **Across the road, the player's way too** (`move_across`): the wheel's most at a speed, the bend's push, the
  grass from `$1F28` on with its drag, the objects of `track_object_hit` with their reach and height, half the
  speed and the knock aside. The game's own step keeps a rival between the road's edges, so its place is
  written after it (`vh_rivals_car_after`); on a branch road and while dazzled the game's is left. A driver
  misses a bend now and then (a die, 2,500 refreshes of bend to one), and what comes of it is the road's:
  some 10 to 20 leave it in a race. Before, the die itself took the speed and the shield.
- **The shield** (the owner's rules, 2026-12-14), for the players' cars (`players_step`, after the game's own step)
  as for the rivals:
  - every fifth lost takes a tenth of the speed and of the acceleration;
  - at half of it nothing more is lost (a quarter in all; the cartridge's own drag stops there too: past it the
    first car could not pick up speed again), and the items fail: nitro, Jump, Attractor, Warp, White out. The
    button is kept from the game, so no charge is spent, and the empty boost's sound answers. The Infra-red's
    colours are loaded with the race, so on the night tracks the picture goes dark by the game's fade (one
    player only: it is the whole screen's);
  - in a bump the car with the worse shield (armor's level times what is left) takes up to as much again;
  - the repair lane gives half as fast while more than half is gone.
  Not a car out of the race at nothing (the owner: a shield is lost far more easily than fuel), nor one held at
  60% until the lane (first thought of): from first to tenth is 2 to 13 seconds, and that cost 8 to 33.
- **An old part traded in** (`very_hard_shop.c`): half its price comes off the new one's, for all twenty. The
  cartridge gives all of it back within a visit and nothing later, so going up step by step cost 10.8 million
  for the five parts; now 7.2, against 10.8 for a player who wins every race cleanly. The shop reads its prices
  through one function (`rom16` in shop.c, renamed by a header put before it), so it shows and counts them itself.
- **The Infra-red early and cheap** (the owner's): with the Jump, before the 7th track, at 40,000. It changes the
  colours of six tracks, the 7th, 27th, 28th, 29th, 45th and 47th, and nothing else; the cartridge sells it for
  160,000 before the 35th, four of them gone. The shop's menu ends at the first closed list, so in Very Hard it is
  the line after the Jump: shop.c goes by a list's number through tables, read here in that order.
- **White out, a use at last** (the owner's): its owner gets twice the fuel from a fuel lane and half the
  shield from a repair lane, for all twenty cars (the players' and the rivals'), and both stop while its
  items fail (the shield past half), as every item does; the general rule already halves the repair past
  half, so an owner's repair is effectively always the half rate. It opens with the Jump, at the 3rd
  championship's first race, on the menu's line after the Infra-red, at the cartridge's own 180,000. It works
  by itself, so the race does not offer it (the owner found the 'P' among the race's items): its marker
  stays blank and the item buttons step over it, as over an item not carried (very_hard_items.h, a hook on
  race.c's rd8 for $039B and $03CA, and the HUD's own reads in assets.c; test
  game_very_hard_fuel_pump_race, the same picture as without the item). With the White out mod on, the
  race offers it as before (whiteout_mod.c, off by default). Measured before the change: on six tracks (2nd to 33rd)
  every rival ran its tank dry at least once, so the fuel binds and the trade is real. Measured after: a
  rival's fuel per second on a lane went from 4.7 to 8.9 units, and its repair from 24.5 to 18.1 (traces
  every 60 refreshes, `--very-hard-parts`; the player's alike). Which rivals want it is their style's: the
  seven with the most liking for armor, whose shield lasts, so the slow repair costs them least. The
  season's simulation has no lanes, so there it is only its price.
  In Very Hard it is called **Fuel pump** (the owner asked for a new name; its 'P' icon fits it, so the
  picture stays). Only the shop's texts change, and only their letters, each in its own place and length,
  printed by the cartridge's own printers (`very_hard_text.c`): the list's label ($80:B3DA, 9), the item
  panel's name ($81:B2A9, 9), model ($81:B2B7, 13), spec ($81:B2C8, 8), theory ($81:B2D4, 17) and use
  ($81:B2E9, 17; typed from bank $81, `shop_item_picture`), and the NEW DEVELOPMENT lines ($85:DB54, $DB65, $DB77, $DB88: 16, 17, 16, 18).
  USA only: the European and Japanese ROMs keep these texts elsewhere, and keep "White out".
  Its item screen sends the cartridge's own spinning picture, between the Infra-Red's and the bought rows
  (`+$3C20`, `$BA0` bytes of the items' block): never measured, since the cartridge never opens the list, it
  stopped the port; now a row of `g_shop_slices` (assets.c). Test `game_very_hard_fuel_pump`: its line, panel and
  picture, bought for 180,000 by hand the same day ($039B set, nothing else).
- **Better drivers, all alike** (the owner, after playing: he won nearly every race of the first system): in a
  bend a rival keeps its foot down while the push it cannot answer still leaves it inside the road
  (`room_speed`), taking the bend from its inside; fewer misses (one in 5,000 refreshes of bend), more room
  kept from the car ahead, the nitros on long straights. The test driver, which was the rivals' match, fell
  from a mean place of 9 to 16 in sixty races, with no win; seventeen of the nineteen won at least once.
  The Jump is also used over an object on the road and behind any slower car close ahead.
- **Money on the road** (the owner's catch): a rise of a player's credits in a race is paid to every rival too.
- **A hand to the ten last of a system** (`vh_rivals_system_end`): half of what each won less than the tenth did in
  it, so nobody stays behind for good and nobody is paid more for being last.
- **The first grid is drawn by lot** among the rivals. The cartridge has one order for every championship's
  first race, and among equal cars it decided much of it. The players start last, as before; later grids are the
  game's (the last order backwards).
- **The least prize, 30,000, for all twenty.** Whole seasons of the 47 tracks simulated
  (`--very-hard-season SEEDS PACE LEAST`): with the cartridge's prizes, or 10,000 from the tenth place on, the field
  splits, most rivals ending with nearly their first car; with 30,000 it holds. The owner had asked for a small
  prize from the tenth on; a least prize also keeps the eighth and ninth (20,000 and 10,000) from earning less
  than the tenth. The player's place pays by the same rule. The simulation knows no traffic, and every track is
  600 segments to it: it compares cars and money, not races.
- **All 47 tracks raced** by the driver in the field's traffic, every car with parts of level 3: no error on any. It
  came first on 26, second to tenth on 7, eleventh to fourteenth on 4 (the championship over), and on 10 ten
  rivals finished before it, which ends the race. The longest, the last track, took twelve and a half
  minutes.
- **Fuel is the cartridge's, for all twenty.** A lane gives by the time spent on it, so a rival that needs it takes
  its foot off there, as a player does; before that some rivals were left at a crawl. On most of the longer
  tracks the rivals still run dry for a tenth to a half of the race: a lap of more than some 2700 segments
  burns more than a tank holds, with or without this mod. A car with an empty tank slowed under 16 stays at 16: the player's too (tried with the
  driver, tank and speed set to nothing). A rival then uses a nitro.
- **The race clock** has one figure for the minutes and shows ten as "A" (the table goes on with letters). The
  doubled races can be that long, so the tens are written before it (`race_info.c`), in Very Hard only.
- **The rivals' step is the game's** (`car_road_step`, renamed in race.c): a rival's sums run for the refreshes
  the step stands for (`$1E9E`), as the player's car, so the pacing (2 or 3 refreshes, 60 pictures) changes
  nothing and a pause stops them.
- **Bumps.** One with a player's car is told by its sound's request (`$FF24`, `car_pair_contact`), the two cars in
  D+`$14` and D+`$16`. Between two rivals the game only swaps their speeds: each found with the other's.
- **Jump and Warp** are the player's own: the height table `$86:CB54`, the speed of `car_track_step`. The
  **Attractor is left out**: used on the player it would slow the car with nothing on the picture to say
  why. Infra-red only changes the player's view.
- **1 PLAYER SPLIT:** the second car, which the game gives the player's parts and the next engine, has rival 1's
  parts; the game still drives it.
- **Known limits:** a rival's spin and roll are not drawn; rivals do not pick up the road's money and bonuses and do
  not take the branch roads by choice. Lap and race times are kept apart in records.txt (`vh-...`).
- **The suites:** Windows 342 of 342 run and passed; Linux 341 tests, 294 passed, 47 skipped (no GPU renderer there),
  0 failed (`game_very_hard_season` ran again there after its numbers were brought up to date). The Japanese and
  European cartridges: OPTIONS' fourth step and the first laps of a race, by hand.

## RetroArch shader presets (librashader) (2026-12-14)

The player may choose a RetroArch shader preset (`.slangp`) and have the finished picture drawn
through it: `[game] slang_preset=` in tg3000.ini, or `--slang-preset FILE`. Off by default.

- **Loaded at run time, never built in.** librashader is a player's own library, not distributed
  with the game: `librashader.dll` next to the program (Windows; the program's folder is searched
  first) or `librashader.so` (Linux, next to the program or the system's search path). Its two MIT
  C headers are vendored in `port/third_party/librashader/`. The presets are the player's files too.
- **A second, hidden device.** SDL's GPU renderer, the default one for the 3D race, does not expose
  its native device, so the preset is not drawn on it: a hidden window with an OpenGL 3.3 core
  context of our own (`SDL_GL_CreateContext`, entry points from `SDL_GL_GetProcAddress`) runs
  librashader's OpenGL runtime, one code for Windows and Linux. The window's current GL context is
  saved and restored around every call (the classic renderer may use OpenGL itself).
- **It filters the finished picture only.** The picture (the larger one of the internal resolution
  when there is one) is uploaded as a texture, the chain draws it at the size of the picture's
  rectangle on the window, the result is read back and put into a streaming SDL texture that the
  window's renderer draws: the 3D race, the GPU renderer and every screen work the same, and
  nothing of the game sees it. It gets the picture and the frame counter, nothing else. When the
  picture was drawn on the GPU (the 3D race), it is first drawn into a render target and read back
  (at most 640 pixels a side, the aspect kept), never replaced by the 2D picture.
- **The read-back costs**: the pixel-pack ring and the conversion into the texture's pixels bring
  a 1280x1120 picture to about 3 to 5 ms (the chain itself is under 1 ms on an RTX 3080); the
  upload of the picture, a copy by the driver, is most of it.
- **The real presets tried** (slang-shaders, the 256x224 picture, 30 pictures each): crt-geom
  (1.3 s to load), crt-lottes (1.2 s), crt-royale (**fails**: its preset names
  `blurs/shaders/royale/blur9fast-vertical.slang`, not in the files), mdapt (0.3 s),
  checkerboard-dedither (0.2 s), gendither (0.04 s), crt-aperture, crt-easymode, crt-hyllian,
  crt-pi and bayer_4x4: all drawn without a crash. A preset taking over half a second only makes
  the game wait at the load; nothing is shown wrongly meanwhile.
- **Failure is soft.** A missing library, a bad preset or a GL failure says why once on stderr and
  the game goes on with its own filters.
- **Out of the box: the presets in the repository, the DLL fetched (2026-12-15).** The player had
  to bring both the library and a preset. Now the release has them: seven CRT presets are in
  `port/third_party/slang-shaders/` (copied to `shaders/` next to the program), and `tools/fetch_deps.cmake` fetches librashader's Windows DLL from its
  pinned release, with its SHA256 checked.
  - **Why the presets are in git**: they are small (167 KB, 21 files: the presets, their passes,
    the two Hyllian LUT pictures, which the `*.png` rule had kept out until b15e6ae: crt-hyllian
    failed to load in zip 5; `.gitignore` and the CI's game-data check now allow that folder) and their licences are free (GPL, MIT or public domain, listed
    file by file in `shaders/README.md`), so they are data the program ships, read once.
  - **Why the DLL is fetched, not in git**: it is 15 MB a version, and a version kept forever in
    git history is 15 MB nobody can remove; the release it comes from already exists, and the
    pinned hash makes the download the same bytes every time (like SDL3, git-ignored under
    `deps/`). The build copies it next to the program when it is there.
  - **Linux** has no prebuilt `librashader.so` upstream: the release workflow builds it from the
    pinned tag with Rust, for version tags and a hand-started run (workflow_dispatch, which checked
    it on 2026-12-15: 2m52s); the library is not needed to build the game.
  - **The licence text**: the release's ZIP holds none of librashader's files, so
    `fetch_deps.cmake` also downloads `LICENSE` (MPL-2.0) from the pinned tag into
    `deps/librashader/MPL-2.0.md`, which the packages ship, its hash checked.
- **librashader.dll built by the CI, needing only Windows (2026-12-15).** The owner's run of test 7
  said "librashader not found" with the DLL in the package. The release's own Windows DLL
  (librashader-v0.12.0 optimized) imports `D3DX9_43.dll` (the DirectX 9 runtime, not part of
  Windows) and `MSVCP140`/`VCRUNTIME140(_1)` (the Visual C++ runtime): on a PC without them Windows
  does not open it, and the loader could only say "not found". The CI's Windows job (version tags,
  hand-started runs) now builds the same pinned source with only the OpenGL runtime
  (`--no-default-features --features runtime-opengl`, the only one the port uses) and the C runtime
  linked in (`+crt-static`, `--target x86_64-pc-windows-msvc`), checks with `objdump -p` that no
  D3DX9/MSVCP/VCRUNTIME import is left, packages it and uploads it (artifact `librashader-windows`).
  The D3D/Vulkan entry points absent from it are no-ops in `librashader_ld.h`'s loader, which needs
  only the ABI version to match. Developer builds still fetch the release's DLL
  (`tools/fetch_deps.cmake`); a player's package always has the CI's.
- **A library failure says why, in the player's words (2026-12-15).** `load_library` (Windows)
  loads the DLL beside the program by its whole path and tells three cases apart
  (`slang_present_library_problem`): the file is not there (MISSING: "an antivirus may have
  removed it"), it is there but Windows did not open it (BLOCKED, with Windows' own reason and
  number: 126 a library it needs is missing, 193 not a valid DLL, 225 blocked as a virus), or it
  is another version (VERSION, the ABI). The menu (`preset_failure_text`, `tr()` with Portuguese)
  shows it as a toast and as the note under Video > Picture filter, the whole text in the note's
  tip; a preset from tg3000.ini that fails at the start now does the same
  (`overlay_preset_failed`), where before only the terminal said it.
- **The shipped presets by name in the menu (2026-12-15, the owner's ask).** The owner asked why the
  presets were not simply choices. Video > Picture filter now lists the seven by name (CRT Geom, CRT
  Lottes, CRT Easymode, CRT Aperture, CRT Hyllian, CRT Pi, zfast CRT), a radio row each with a one-line
  tip, after the game's own four filters; "Other RetroArch preset..." keeps the file dialog for any
  other `.slangp`. A row shows only when its file is in `shaders/` beside the program. A pick is kept
  as `shaders/crt/<file>.slangp`, relative, and `slang_present_load` finds a relative path beside the
  program when the current folder does not have it, so a moved game folder keeps its preset.
