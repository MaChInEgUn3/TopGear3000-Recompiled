# Architecture

## Stack
- **Language:** C11 (GCC or Clang; MSVC unsupported due to `__builtin_trap()` in the decomp).
  C++17 only for the in-game menu (`port/platform/overlay.cpp`) and Dear ImGui.
- **Build:** CMake (>= 3.24) + Ninja.
- **Platform / Window / Audio:** SDL3 (`release-3.4.16`, static in-tree from `deps/SDL3` or system via `-DTG3000_SYSTEM_SDL=ON`).
  A player's window is drawn by SDL's GPU renderer (Vulkan or Direct3D 12) by default, SDL's default
  renderer as the fallback (`port/video/gpu_present.c`); tests by SDL's software renderer.
- **In-game menu:** Dear ImGui v1.93.1 (MIT), vendored in `deps/imgui` (in git), with its SDL3
  and SDL_Renderer3 backends and the Roboto font (Apache 2.0, `deps/imgui/fonts`, embedded at
  configure time as `build*/generated/overlay_font.cpp`); library target `tg3000_imgui`.
- **Game logic:** `extern/tg3000-decomp` (read-only git submodule, compiled as `tg3000_logic` static library; not yet linked into `tg3000`).

## Directory layout
- `extern/tg3000-decomp/` — read-only submodule with verified readable C of the SNES game logic.
- `port/` — native PC port code: `main.c` (command line, ROM check, window), `rom.c` (the cartridge
  file: three releases by SHA-1, a copier header dropped), `rom_release.c` (the decomp's JP/EU maps,
  built in from `extern/tg3000-decomp/map/` at configure time, checked by FNV-1a; sets the decomp's
  `g_rom_pieces`/`g_release`: docs/releases-jp-eu.md), `sha1.c`; these four form the `tg3000_rom`
  library (also linked by `tests/release_test.c`, ctest `rom_release_units`). The port's own ROM
  reads mirror the decomp's (`tg3000_rom(BASE)` then indexed; `code_us` for code words read back,
  `port_nmi_hook()` for `$0008`).
- `port/platform/` — the port's side of the decomp's `platform.h`: `frame.c` (the frame boundary,
  `g_ram`/`g_rom`, timing, sound message, DSP-4 stop), `input.c` (keyboard and gamepads, mapped
  by the settings: player 1 the keyboard and a controller, players 2-4 a controller each, chosen by
  `[players]`; each SNES button a main and an alternate controller input, a button, a stick
  direction or a trigger; it answers the decomp's `input_pad1` / `input_multitap_pair`: port 2
  holds player 2's standard controller, or a multitap with players 2-4 when player 3 or 4 is
  plugged in), `settings.c` (`tg3000.ini` next to the program: a small INI reader, the
  defaults, the key and button mapping, per player; main.c reads it, then the command line over it; runs
  with `--frames` or `--movie` skip it; `settings_file()` is the file's own copy, which the
  menu edits and `settings_save_file` writes), `report.c` (`--debug-report`),
  `menu_text.c` + `menu_text.h` (the port's own texts in Portuguese: `tr(english)` gives the one in the
  language in use, `[game] menu_language`; the code and the menu's ids stay in English),
  `overlay.cpp` + `overlay.h` (the in-game menu: a menu bar above the picture whose dropdowns hold
  every setting, F10 hides it, F1 / Guide / Back+Start open it; dialogs only for the controls
  editor, the track records and About; in the look of the owner's Forbidden Memories port; the
  port's only C++, Dear ImGui behind a tiny C API, with the
  Roboto font built in; started by main.c only for a player, never with `--frames`, `--movie`,
  `TG3000_HEADLESS` or the dummy video driver; frame.c calls `overlay_event` per event and
  `overlay_sync` once at each refresh's event poll, draws the picture where `overlay_game_rect`
  says (below the bar; the logical presentation when the menu is not running), calls
  `overlay_frame` just before the present, and holds the loop while it is paused; see
  `docs/DECISIONS.md`, "The in-game menu (F10)"),
  `savestate.c` + `savestate.h` (save states, ten slots: F5 saves, F9 loads, F6/F7
  choose the slot, the menu's Save states section; Game > Reset game loads a hidden snapshot of the
  first refresh, `savestate_boot` / `savestate_reset`; a notice on the picture, `overlay_toast`; the game-state modules' globals,
  which `savestate_pe.ld` / `savestate_elf.ld` gather in two sections of their own, plus the state
  heap, an arena for the blocks those modules free and allocate while playing, plus the game's
  own stack (coroutine.c) from where its code waits up to its top; the save point is the top of
  `refresh` in frame.c, on the thread's own stack, the game waiting;
  `PORT_UNSAVED` marks the variables of saved modules a load leaves alone (and everything that is
  one run's own: jump buffers, test options, the movie); `tools/savestate.cmake`
  adds the script after checking the linker. Phase 2: the slots kept on disk, `states/slotN.tgstate`
  next to tg3000.ini (`savestate_use_dir`, `--state-dir` for tests): the program linked at a fixed
  address (Windows no dynamic base, Linux `-no-pie`, no stack protector), the ROM copied to
  `rom_fixed_copy`'s buffer, the assets' once-only blocks from `port_fixed_alloc`; a file carries
  the program file's SHA-1, every address, the ROM's and the fixed blocks' SHA-1 and an HMAC with
  the folder's `key`, and is refused with a notice when any differs; docs/DECISIONS.md, "Save
  states (in-session)", "Save states, phase 1.5" and "Save states, phase 2"), `coroutine.c` +
  `coroutine.h` (the game's code on a 1 MB stack of the port's own, in the program's `.bss`,
  each refresh a switch back to the thread's own stack where the refresh runs; the two-task
  screens' second task on a 128 KB stack in frame.c's globals; both on the main thread, switched
  with `__builtin_setjmp` / `__builtin_longjmp`; crash.c's vectored handler reports a fault there),
  the QoL modules that only read game memory (frame.c calls them once a refresh, before the
  frame code; files only in a player's session, a `--...-trace` print for tests):
  `password_vault.c` (each password shown, `passwords.txt`), `track_records.c` (the race
  clock's laps, `records.txt`), `game_names.c` (track and system names from the cartridge),
  `bonus_helper.c`; and the only ones that write it, from `overlay_sync` alone: `cheats.c`
  (but its shop unlock from frame.c's `platform_task_split` / `task_cleanup_split`: the shop's
  list counts `$036F-$0378` raised while the shop's two tasks run, in tests too;
  docs/DECISIONS.md, "The shop unlock cheat"),
  `speed_units.c` (both players' `$03A7`/`$03D6`); `password_typer.c` writes no memory: on the
  game's PASSWORD screen it types a password in by pressing controller 1's buttons (Ctrl+V in
  frame.c's `poll_events`, a click in Extras > Passwords; one call a refresh before the frame code,
  `port_input_set_typer`; not saved, a load stops it; USA and EU cartridges only;
  docs/DECISIONS.md, "Typing a password in"),
  and `bonus_mod.c` + `bonus_mod.h` (Bonus B, a MOD not in the original game, off by default:
  `[game] bonus_b_mod` or `--bonus-b-mod`; sets bit 1 of a car's bonus word at the refresh's
  sync point, beside `overlay_sync`, when the last lap is counted with a jump or a warp active;
  a saved module),
  `whiteout_mod.c` + `.h` (White out, a MOD, off by default: `[game] whiteout_mod` or
  `--whiteout-mod`; the race's unfinished item 4: at the same sync point spends a charge, turns the
  cars ahead to the sides (`$FADB`) and gives `overlay.cpp` a glare to draw; `cheats.c` opens the
  shop's list 10 for it; a saved module),
  `very_hard_mod.c` + `very_hard_rivals.c` (Very Hard, a MOD, off by default: `[game] very_hard_mod` or
  `--very-hard-mod`; the first: the fourth DIFFICULTY, CONTINUE, `saves/very_hard.sav`, the laps, hooked by
  renamed calls in the decomp's menus.c, boot.c, race.c and mode1.c (CMakeLists.txt); the second: the rivals'
  careers and, at the sync point, their engines, lines, fuel, damage, nitro, Jump and Warp, written as
  speeds (`$FACB`), sideways speeds (`$FADB`) and heights (`$FABF`), with a style a driver's name
  (`k_style`), their places across the road and the shield's rules of all twenty cars; saved modules;
  `very_hard_shop.c`: the shop's prices with an old part traded in; `port/screens/rival_flame.c`, called by `race_tap.c`, puts the game's own nitro
  fire behind a rival that burns one), `auto_drive.c`
  (developers, `--auto-drive`: drives player 1's car through controller 1, to measure and test races),
  `race_info.c` + `.h` (read only: the top five, fuel and
  protection, written as words of the race panel's BG3 map by `race_info_hud`, which
  `race_screen.c` calls; `[game] race_top5`, `race_percent`; `race_info_map`
  gives `race_bg3_pixel` the first five cars' marks on the map, `race_map5`),
  `video_events.c` (named graphics/palette events; `video_note_hud_run`, the HUD's named runs
  since decomp `148a49d`, is taken but not used yet), `ignored.c` (every
  register-style call, empty bodies, one file so review is trivial), `sound_sets.c` (the
  driver's start-up and each sound set by role: songs, instruments, samples by slot; hands
  them to the player).
- `port/sound/` — the native sound player (`docs/DECISIONS.md`, "The native sound player (set
  1)"): `convert_audio.c` (every sound conversion, at load: BRR -> PCM, envelope codes ->
  seconds/levels, pitch values -> Hz, volume scale -> gains), `sequencer.c` (the game's songs
  and effects with named state, one step per game message, calls the mixer), `mixer.c` (our
  own voices, interpolation, envelope curves, echo delay line and one fixed output headroom; the
  player's music and effects volumes per voice, the sequencer telling which is which, 1 = untouched; SDL3 audio stream and/or WAV,
  one game frame at a time from the main thread), `device_feed.c` (between the mixer and the SDL
  stream: keeps the device's queue near a cushion, smooths the edges of a gap).
- `port/video/` — `convert.c` (every format conversion), `assets.c` (named cartridge blocks,
  recognised when the game uploads them; for the race also the track's tile sets and the road's
  block `$98:9FEB`, unpacked at start-up), `palette.c` (the screen's colours as the game sets them),
  `present_filter.c` (the picture filters with plain SDL renderer calls: the classic renderer's),
  `gpu_present.c` (a player's window on SDL's GPU renderer, Vulkan or Direct3D 12: `[game] renderer`
  auto|gpu|classic, any failure falls back to the classic renderer; the filters as our own fragment
  shaders, `shaders/present_filters.hlsl`, compiled into `shaders/present_filters_blobs.h` by
  `tools/shaders.sh`; and the developers' `--present-timing`), `slang_present.c` (RetroArch shader
  presets: `[game] slang_preset` or `--slang-preset FILE`, the librashader library loaded at run
  time and the preset drawn on a hidden OpenGL 3.3 context of its own, the result an SDL texture;
  the menu's Video > Picture filter > RetroArch preset... chooses one too, its dialog opening in
  the shipped `shaders/` folder; off by default, a failure falls back to the filters), `gpu_road.c` (GPU phase 3: on the
  GPU renderer, the one-player race's larger road at the internal resolution drawn by our shader
  `shaders/race_road.hlsl` (blobs in `shaders/race_road_blobs.h`) into a 256k x 224k texture,
  from `race_screen_gpu_facts`: the 256x224 picture, the plain-road mask, 224 rows of road facts
  and the two 1024x384 road pictures; checked at start-up by a drawn-and-read-back probe; anything
  it does not draw (classic renderer, split, VS, JP/EU, a probe failure) falls back to
  `race_screen_draw_hd` for that picture), `gpu_race3d.c` (3D mode, experimental, off by default,
  `[video] race_3d`: on the GPU renderer, the race (one player, split, VS) as a 3D scene drawn with SDL's GPU
  API on the renderer's own device, our vertex and fragment shaders `shaders/race_3d.hlsl` (blobs
  in `shaders/race_3d_blobs.h`), a depth buffer, 4x multisampled where the device can, our own
  command buffer submitted before the renderer's, into a 256k x 224k texture the filters show;
  from `race_screen_3d_facts`: the road's rows `road_rows_project` and `road_rows_project2` wrote
  (camera-space points: X = -`$34EC`, Y = -`$36EC`, Z = 152 x 32768 / `$38EC`), each row's colours,
  road 2's span, the road picture's scale-1 lines as runs of colour numbers, the cards, and three
  256x224 layers of the picture race_screen.c drew (objects, HUD, background) plus the cards' own
  pictures. Phase 2: each car and roadside object is its own card at its own depth: the owners
  listed from the game's tables in the sprite stream's order (the track's objects `$7E:8CB3` by
  segment from `$023E`, the cars by `$1E6A` and their pre-move copies `$FAC1`/`$FAD5`, depths from
  `$38EC` or the ROM table `$83:ACEC`), the sprite table's entries cut into one run an owner by
  where each stands (`race_3d_cards_owned`), each owner's sprites drawn alone into an atlas; phase
  1's screen groups (`race_3d_cards_by_box`) are the fallback. Since 2026-12-12 that cut is itself the
  fallback (just after a state load): `port/screens/race_tap.c` (in tg3000_logic) notes each object's
  scale and parts as the game sends them, through five renamed sprite list calls in the decomp's
  race.c, mode1.c and vs.c (CMakeLists.txt), and `race_3d_cards_tapped` makes the cards from that;
  `race_3d_beyond` / `r3_track_rows` carry the road on from the game's 27 rows to 60 from the track's
  data, read only and checked against the rows the game builds later, and `race_3d_far_cards` stands
  the track's objects and the cars on them. Phase 3: the facts are a list of
  views (`race_3d_view`: one, or the split race's two, each with its own pinhole centre line, rows,
  cards and near lines; gpu_race3d.c draws each in its own scissored half with its own camera, then
  the HUD over both); a view's sources are an `r3_src` (the bottom view's rows at `$352C`, tables at
  `$406C`, player 2's record `$02B3` and words), the split views read from a copy of bank `$7E`
  taken at the entry of the NMI that took that view (`race_3d_snap`, `PORT_UNSAVED`; used only while
  the view's live rows still match it); a view the facts cannot give is drawn flat from the
  background and objects layers. Phase 4: the VS race's four views (`k_r3_vs`: players 1-4, rows
  at `$34EC` + `$00`/`$40`/`$80`/`$C0`, tables `$3AEC`/`$406C`/`$3DEC`/`$436C`, records
  `$0200`/`$02B3`/`$0262`/`$0315`, pinholes at columns 60/196 and lines 57/169, the left views BG1's
  road picture, the right ones BG2's; no road 2), read from one copy of bank `$7E` taken at the
  entry of the NMI that takes the frame for all four (`$83:9777`); the owners by
  `race_3d_owners_vs` (vs_sprites' walk), a pair's sprite table split between its two views by the
  column (`race_3d_vs_left`: the DSP-4's own clip); each view has its own columns, centre column and
  road picture (`race_3d_view.x0`/`x1`/`cx`/`road`), and gpu_race3d.c draws each in its own scissored
  quarter. Phase 5: the EU cartridge in 3D (its races measured as the USA's), its 3D facts run
  under frame.c's screen guard (`race_3d_facts_guarded`: a fact that misses shows the picture in
  2D, never a stop); the JP cartridge declined (its race is not drawn natively). The camera: `[video]
  race_3d_camera` (chase, low, high, game), the Video menu's "3D camera"; past half the farthest
  row the road fades toward the horizon's colour (not for the game's own camera);
  checked at start-up by a drawn-and-read-back probe; anything it does not draw (classic renderer,
  the JP cartridge, a check failing; a VS or split view it cannot give is that view flat) shows the picture as before, the reason in the debug report's
  `# 3d:` lines). Presentation only: tests and
  headless runs keep SDL's software renderer (main.c); docs/DECISIONS.md, "The GPU renderer and the
  filters as shaders", "The race's road drawn by a shader" and "3D mode (experimental)".
- `port/screens/` — one drawing function per kind of screen: `menu_screen.c` (the menus' text
  screens: title card, password display, options menu with its two per-line effects, and VS
  screen), `results_screen.c` (the results screen with 3D starfield sprites and `$0D00`
  per-line subtraction), `champ_screen.c` (the championship, two tasks; each half taken as its
  interrupt sends it: the top at the NMI, the bottom at the line interrupt), `shop_screen.c` (the shop, two tasks:
  each half with its fixed windows and the item pictures recognised by their list block; the
  bottom half is player 2's in two-player games, lines 116..223), `race_start_screen.c`
  (the pre-race screen: the bar, the closed shutter, the opening course view with its per-line
  effects listed in `docs/DECISIONS.md`), `ticker_screen.c` (the ticker after a race, two tasks:
  each half's Mode 7 picture moved by its task's view block taken when the NMI runs, and the
  scrolling text objects; the bottom half is player 2's in two-player games, lines 117..223), `race_screen.c` (the one-player race, after the NMI: the sky, the
  horizon and the HUD, then the road: BG1's road rows with the band colours and 16x16 tiles from
  the first band, and the second road (BG2) where the windows show it; then the objects: the
  cars, the roadside objects and the minimap dots from the sprite table the NMI sent, their
  drawings kept by `assets.c` in the one table it keeps by video address, the objects' region
  $0000-$1FFF, filled only by recognised uploads),
  driven by tables of measured facts per screen. `screens.h` holds the
  shared brightness scaling (the bench's measured rule, `(c * ((b << 16) / 15)) >> 16`).
- `docs/proposals/` — accepted design proposals (`video-layer.md`, `sound.md`).
- `tools/` — helper CMake scripts (`fetch_deps.cmake`; `compare_memory.cmake`, the 3D determinism
  test's byte-for-byte check), `shaders.sh` (DXC: the HLSL to SPIR-V and DXIL C arrays, an entry
  point named `*_vs` a vertex shader; DXC itself goes in the git-ignored `tools/dxc/`, BUILDING.md
  "Shaders").
- `deps/` — third-party dependencies: `deps/SDL3` and `deps/librashader` (fetched, git-ignored:
  SDL3 built with the program, librashader's DLL loaded next to it), `deps/imgui` (Dear ImGui,
  vendored in git; `deps/imgui/VERSION.txt`).
- `port/third_party/slang-shaders/` — the RetroArch presets shipped with the game (a few CRT ones,
  copied to `shaders/` next to the program by the build; their README lists the files and
  licences).
- `input/` — default user ROM location (`input/TG3000.sfc`, git-ignored).
- `build/` — out-of-source build directory (git-ignored).
- `docs/` — architectural decisions (`docs/DECISIONS.md`) and `docs/img/` (original banner).
- `README.md` (English) / `README.pt-br.md`, `BUILDING.md` — user-facing docs.

## Current data flow (step 2)
```
main() -> rom_load() [1048576 bytes + SHA-1] -> g_rom (rom_fixed_copy) -> SDL window + renderer
  (logical 256x224, integer scale) -> port_run(screen): zero g_ram, interrupt_vectors_init(), then
  the game's screen function on the game's own stack (coroutine.h; blocking) -> ... the game calls
  platform_wait_vblank() at every frame wait, which switches back to port_run's loop on the
  thread's own stack for the refresh, then back to the game:
    (first, the save point: a save or load asked by F5/F9 or --state-test, savestate.c)
    0. SDL events (quit/Escape -> longjmp back to port_run; input state; F5/F9 ask a save/load,
       F6/F7 the slot), overlay_sync, bonus_mod_sync (the sync point)
       (the pre-race screen alone is drawn here, before the NMI: its frame code's streamed
       pieces belong to the picture the last NMI started; docs/DECISIONS.md)
    1. the game's frame code (its NMI, in C): JML target at $0000, then nmi_prologue() and the
       target word at $0008 (fixed table; unknown -> port_fatal with the value); its
       sound_send_frame(msg) runs one step of the native sound player
    3. draw: the active screen's own function into a 256x224 picture (title card so far;
       other screens black), then present
    4. one frame of audio from the mixer (SDL3 stream; none when TG3000_HEADLESS), then
       pace at 60.0988 fps (SDL_DelayPrecise)
    (steps 0-4 are one refresh. The one-player race loop's wait (race NMI $85:8377 with $0008 =
    $83CE and the frame requested, $00B8 bit 0; not the pause's or race_end's frame waits)
    takes N refreshes, --race-refreshes 2 (default) or 3: the first NMI takes the frame, the
    others are the HUD's; race_wait_refreshes() in frame.c, docs/DECISIONS.md "Race pacing".
    The experimental --race-60 makes it 1, and the port then runs the HUD part of the game's NMI
    (race_hud_draw) after the frame-taking NMI: race_60_hud(); docs/DECISIONS.md "Experimental:
    60 pictures a second in the race")
```
The game owns the loop; the port lives at the frame boundary (docs/proposals/video-layer.md).
CLI modes:
- `--selftest`: runs SHA-1 test vectors without initializing SDL video (used by `ctest` target `rom_sha1_selftest`).
- `--check-rom [path]`: verifies ROM size and SHA-1 (and, for JP/EU, the map) without opening a window.
- `--screen NAME` (`game` by default; test scaffolds such as `title_card`, `password_show`, `vs`,
  `options`, `results`, `ticker`, `race`): which game code to run. `race` runs `race_wrapper()`
  (with `--wram notes/race/wram_before_race.bin`); the race NMI (`$85:8377`: `$838A` tail,
  `$83CE` full frame) is dispatched; since decomp `e152ffc` the whole one-player race runs to
  `race_wrapper`'s return (its sky, HUD and road drawn, docs/DECISIONS.md). The race wrapper's own NMI
  `$83:8623` (the VS race's load waits under it) and the VS race's NMI `$83:9721` (`$0008` =
  `$9777`) are dispatched; nothing of the VS race is drawn; since decomp `9b02d0e` all its DSP-4 is native and it runs
  whole. The whole-game movies reach it at the title's VS demo race, then the title's mode 1
  demo (the two-view race, in C since decomp `adaebdb`): its NMI `$85:8AF2` (`$0008` = `$8B05`
  tail, `$8B49` full frame) is dispatched, nothing of it is drawn and no raster IRQ is run
  (docs/DECISIONS.md, "After the race"). `race_wait` (test) runs
  `race_frame_wait()` alone from `notes/race/wram_race_wait.bin` and prints the refreshes it took.
- `--race-refreshes 2|3` (setting): screen refreshes per race step; `--race-refresh-replay FILE`
  (test): the original's recorded count per step (`notes/race/race_refreshes.txt`).
- `--race-60` (setting, experimental, off; `[game] race_60`): one refresh a race step (the split
  race as `--split-smooth`); `--race-trace` (test): one line per loop step (game time, clock, the
  players' records, the cars' progress) to measure the pacing settings against each other.
- `--renderer auto|gpu|classic`, `--picture-filter NAME`, `--crt-curvature` (settings, as
  `[game] renderer`, `picture_filter`, `crt_curvature`): a player's window only; `--menu-capture DIR F W
  H` (developers) saves the window from frame F in a hidden window (on SDL's Vulkan backend, which
  draws nothing for a hidden window, a shown one off every screen), sound off; its mouse scripts
  push mouse and key events through SDL's queue a refresh at a time and trace each refresh to
  `DIR/trace.txt` (`TG3000_MENU_CAPTURE_ONLY=PREFIX` picks steps; BUILDING.md); `--present-timing F N`
  (developers) prints the main thread's time for each part of the present over N pictures from F;
  `--gpu-road off` (developers) keeps the larger road on the CPU on the GPU renderer;
  `--gpu-road-check K` (tests) draws every race picture's road at K both ways in a hidden window on
  the GPU renderer and counts the pixels that differ (no GPU renderer: exit 77, skipped).
- `--race-3d on|off` (setting, experimental, off; `[video] race_3d`): the one-player race, the
  split race (each half its own scene) and the VS race (each of its four views its own scene) as 3D
  scenes on the GPU renderer (gpu_race3d.c); `--race-3d-check N` (tests) draws the race pictures in
  3D in a hidden window on the GPU renderer (3D on unless `--race-3d off`), counts those drawn in 3D
  and those shown in 2D (with the reasons; the split race's pictures with both views in 3D and its
  views shown in 2D; the VS race's with all four views in 3D and its views shown in 2D), a pass
  line at N and a total at the end (no GPU
  renderer: exit 77); `--race-3d-shots FIRST EVERY DIR` (developers, with the check) saves the 3D
  pictures as BMPs; `--race-3d-camera chase|low|high|game` (setting, `[video] race_3d_camera`;
  the Video menu's "3D camera") picks the 3D camera: `game` is the game's own (the scene then lies
  over the 2D picture: a self-check), the others behind and above it (chase the default);
  `--race-3d-cards F` (tests, with the check) prints frame F's card count and the pairs of a car's
  or object's own cards that overlap at different depths (the VS race: each view's cards and
  owners too); `--settings-check FILE` (tests) writes
  the settings from the command line to FILE as `tg3000.ini` holds them, reads them back and prints
  the 3D ones (no cartridge or window needed).
- `--frames N`: quit after N frames (tests); with no ROM it exits 77 (ctest: skipped).
- `--state-test SAVE LOAD` (tests): save a state at the top of refresh SAVE, load it at the top of
  refresh LOAD, then check that refreshes SAVE..LOAD-1 run again exactly as the first time
  (picture, game memory, sound message, mixer output) and print `state test: PASS` or `FAIL`; exits
  77 when the build has no save states (CMake option `TG3000_SAVE_STATES`, on by default, off where
  the linker check fails).
- `--state-dir DIR` (tests): keep the save state slots in DIR (a player's run: `states/` next to
  tg3000.ini). `--state-file-test save SAVE END` saves slot 1 there at refresh SAVE and records
  refreshes SAVE..END-1; `load AT` (another process) loads it at refresh AT and checks the replay;
  `twin SAVE 0` (another process, its heap shifted) checks its state at SAVE is the file's, byte for
  byte; `build SAVE AT` / `damage SAVE AT` change the file and check it is refused with its notice.
  Exits 77 without save state files (`TG3000_STATE_FILES`, on by default with save states).
- `--expect-return` (tests): exit 2 if the screen function has not returned by then.
- `--password-type TEXT FRAME` (tests, up to 4): from FRAME, as soon as the PASSWORD screen takes
  letters, type TEXT in as Ctrl+V does (password_typer.c) and print the game's verdict with
  `$0444`, the money and the difficulty.
- `--press F` (tests): hold A+B for 6 frames from frame F.
- `--movie FILE --movie-offset N` (tests): replay a decomp bench input movie (lines
  `<step> <buttons>` for controller 1, `<step> 2:<buttons>` for controller 2; `--movie-offset-from FRAME N` switches the offset from port frame `FRAME` onwards; up to 16 of them, for the console's longer loads); `--wram-out F PATH`
  saves game memory at frame F; `--fast`: no pacing.
- `--wram-at F FILE` (tests): replace the game memory with FILE at the start of refresh F
  (before its NMI): the bench's memory handed over at a race wait; `--compare F PNG`: count the
  pixels that differ from a bench picture at frame F, only where the screen drew (the race's
  mask; all pixels for other screens). Both exit 77 when the file is absent.
- `--wram FILE` (tests): start from a saved 128 KB game memory (e.g. the original's, from the
  decomp's bench) instead of zeroed memory.
- `--shot F PATH` (tests): print the picture's fingerprint at frame F and save it as BMP (`-`: no file).
- `--shots FIRST LAST EVERY DIR` (tests): save every EVERY-th picture of frames FIRST..LAST as
  `DIR/port_NNNNN.bmp`, for comparing with the bench's pictures. A `--movie` file that is absent
  (the port's own test movies under `notes/movies/` are local) exits 77 when `--frames` is given.
- `--sound-device-check` (developers): the real device at zero volume; prints each time it ran dry
  and, at exit, the queue's range and the frames dropped (`port/sound/device_feed.c`).
- `--sound-events FILE` (tests): write the sound player's calls to the mixer (frame, step,
  voice, event, sample, Hz, volumes) and print their fingerprint at exit; `--sound-wav FILE`:
  write the mixer's output as a WAV (git-ignored paths only) and print its peak and clamped
  samples; `--sound-effect FRAME ID`: ask
  the menus' effect ID at FRAME, as the menu code does; `--sound-replay FILE`: from the port's
  first request for song 1, replace each sound message with the next one the original sent
  (recorded on the decomp's bench, a local file; exit 77 when absent). Test scaffolds:
  `--screen sound_menu` (set 1 after a race) and `--screen sound_setN` (set N, N = 0..7, by the
  game's loader, its song asked for, volumes full).

## Boundary
The decomp's `src/platform.h` is chip-shaped on purpose (its bench compares with the
original). The port answers it one level up: register-style calls are ignored, graphics and
palettes become named events (step 4), and each kind of screen is drawn by its own code from
game RAM and pictures converted from the cartridge. Rules: `docs/proposals/video-layer.md` and
`docs/DECISIONS.md`, "Video layer: the owner's answers".

## Build and test
```bash
cmake -P tools/fetch_deps.cmake
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

## Documentation rule
`README.md`, `ARCHITECTURE.md`, and `docs/DECISIONS.md` must be updated in the same change whenever architecture, build steps, or scope decisions change.
