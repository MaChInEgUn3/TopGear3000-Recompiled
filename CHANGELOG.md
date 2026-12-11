# Changelog

## Unreleased

**Japanese cartridge: the race is drawn.** The one-player, split and VS races are now drawn on the
Japanese cartridge instead of staying black.
- The only thing missing was the race HUD font's size: 156 tiles there (the speed reads km/h),
  against 152 on the other cartridges.
- The decomp confirmed its Japanese race code matches the cartridge everywhere it is compared
  (request AO).
- The game's memory is the same with the race drawn and undrawn.
- **And in 3D too** (since 2026-12-09): with "3D race (experimental)" on, the Japanese
  one-player, split and VS races are drawn in 3D like the other cartridges'. Measured: every race
  picture in 3D across 60,000 frames, the game's memory the same with 3D on and off.

**3D race: the camera closer, the car bigger.** The default 3D camera (Chase) now sits much closer
behind the car: the car is drawn about 1.6 times as wide as before (about three quarters of its
width in the original picture, against under half), and less of the empty, stretched ground shows
between the end of the road and the horizon. The far end of the road now fades fully into the
horizon instead of ending in a visible cut. Low chase is closer still. High and Original view
are unchanged.

**European cartridge: the 2-, 3- and 4-player VS races tested.** The test movies recorded on the
USA cartridge were one menu press short on the European one, so they always raced 1 PLAYER and
the 3- and 4-player ones never reached the race. The European cartridge now has its own three
movies (tests/movies/eu/), and all three races are drawn. The 4-player picture is the USA's,
pixel for pixel. The game itself was never wrong here: only the test movies were.

**Fixed: the VS race could stop with an error** ("an object's drawing never sent: tile (0x1FF)").
- When the DSP-4 hides a big roadside object behind a crest, its mask reaches a corner of video
  memory that the VS race never fills. Seen on the seventh VS race (track 6), possible on any
  track.
- On the cartridge that corner holds zeros (measured by the decomp on the way into the first VS
  race, request AN; the way in through the results screen between VS races is asked), so it is
  now drawn transparent, in the VS race only.
- A test run (`--frames`) no longer opens the error box, which waited for a click in a hidden
  window and held the test suite.

**Experimental: a 3D race (off by default)**
- Video > **3D race (experimental)**, or `[video] race_3d=on` in `tg3000.ini`, or `--race-3d on`:
  the one-player race drawn as a real 3D scene, seen from behind and well above the car. The
  road, its lanes, edges and stripes, the second road (forks, coloured lanes, the finish line) and
  the ground are built from the road's rows the game itself computes every frame; the cars, the
  roadside objects and the scenery stand in the scene as flat cards cut from the game's own
  pictures; the sky and the HUD are the game's own. The game itself is untouched: the same race,
  the same timing, the same sound (a test checks the game's memory is the same with 3D on and off).
- Needs the GPU renderer (Vulkan or Direct3D 12). The Japanese and European cartridges and the
  classic renderer show the original picture; a tester's debug report says why (`# 3d:` lines).
- Phase 2: each car and each roadside object is its own whole card at its own distance, taken
  from the game's own tables of the cars and the track's objects (a car behind another stays
  behind it from any camera). The camera is yours to choose: Video > **3D camera** (or
  `[video] race_3d_camera=chase|low|high|game`, or `--race-3d-camera`): Chase (the default), Low
  chase, High, or Original view (the game's own camera). Far away the road and the ground fade
  toward the horizon (the game computes the road 27 rows ahead only).
- Fixed in phase 2: the road's rows were read with the track index of the next picture in most
  fast frames (the second road's edges and the hidden rows' colours one row off); a second-road
  strip touching one side of the screen no longer runs on as a white band beside the road.
- Phase 3: the split race (1 PLAYER SPLIT and the two-player race) in 3D too, each half its own
  3D scene from that player's own road rows, cars and roadside objects, with the same camera
  choice. Right after a quick save is loaded, a half can show the original picture for a moment,
  until the game draws it again.
- Fixed in phase 3: a thin diagonal sliver of the second road at the bottom right of some
  chase-camera pictures (the game's marker for "no second road here", cut by the screen's side,
  was taken as a strip of road). The race's messages ("7TH", "RECHARGE!") were checked: they are
  the game's HUD text and are drawn flat over the picture like the rest of the HUD.
- Phase 4: the VS race (VS MODE, 1 to 4 players) in 3D too, each of its four views its own 3D
  scene from that player's own road rows, cars and roadside objects (the game keeps them for each
  of the four players), with the same camera choice. Right after a quick save is loaded, a view
  can show the original picture for a moment, until the game draws it again.
- Phase 5 (hardening): the European cartridge's races (one player, split, VS) in 3D too, measured
  the same as the USA's (and the game's memory the same with 3D on and off); the Japanese
  cartridge still shows the original picture (its race is not drawn natively yet), with that
  reason in the debug report. Every VS track was run in 3D (all four views on all eight; the
  two-lane stretches checked against the game's own picture), and the three-player VS race
  checked as the two- and four-player ones.
- The cards are still flat pictures (docs/DECISIONS.md, "3D mode (experimental)" and "3D mode,
  phase 2", have what is exact and what is approximated).

## v0.1.0-beta (2026-12-07)

The first playable release: the whole game, from the title to the ending and credits, runs
natively on Windows and Linux (x86-64) from your own cartridge file. No emulation: the game's logic
is the tg3000-decomp project's C; its pictures and sound are drawn and played by the port.

**The game**
- Every screen drawn natively: title, intro, menus, password, shop, championship and its ticker,
  the race (one player, the split screen, two players, VS for four), results, ending and credits.
- The original's sound and music, played natively.
- Checked against the original's own pictures and sounds by about 200 automated tests.

**Quality of life (all optional; the original experience is the default)**
- An in-game menu (a bar above the picture, F10 hides it; F1 opens the settings): window size,
  fullscreen, controls for keyboard and controllers, and more.
- Internal resolution up to 8x: the race's road and the Mode 7 screens drawn at more lines.
- Picture filters: sharp, smooth, scanlines, CRT.
- The GPU renderer (Vulkan or Direct3D 12, the default where it starts): the picture filters, and
  the one-player race's road at the internal resolution, drawn by our own shaders on the graphics
  card. With the road on the graphics card, the processor's time a picture at 8x fell from about
  14-22 ms to about 2-4 ms (as at 1x), measured on one fast graphics card; the split and VS races,
  the classic renderer and the Japanese and European cartridges still draw the larger road on the
  processor.
- A smoother split race, and an experimental 60-pictures-a-second race mode.
- The secret bonuses shown in a race, with their rules; the game's own secret codes listed.
- Cheats: the game's own track select and never failing to qualify, and money.
- Cheat: the whole shop unlocked (every part and upgrade, at their prices), progress unchanged.
- A password vault: every password the game shows is kept (`passwords.txt`), and on the game's
  PASSWORD screen the port types one in for you (a click in Extras > Passwords, or Ctrl+V the clipboard's)
  by pressing the controller's buttons, so the game checks it as if you typed it.
- The cartridge file asked for once at the first start and remembered; a 512-byte copier header
  is accepted.
- **Experimental:** the Japanese and European cartridges, through the decomp's maps of those ROMs
  (docs/releases-jp-eu.md). The European cartridge plays the intro, title, demos and the first
  race; the Japanese one plays as far, but its menus, intro, shop, race and ticker are not drawn
  yet (black). Some of their screens still follow the USA version's pictures, and a few helpers
  are off there.
- VS MODE for three and four players: players 3 and 4 play on their own controllers (the port
  plugs a multitap in when either has one), each with its own bindings (`[pad3]`, `[pad4]`) and a
  Player 1-4 switch in the controls editor. Tested with scripted presses through the menus to a
  four- and a three-player VS race; no real third and fourth controllers have been tried yet.
- Quick save states: ten slots (F5 saves, F9 loads, F6 / F7 choose the slot, or the menu's Save
  states section), every screen included, with a notice on the picture. The slots are kept on disk
  (`states/` next to `tg3000.ini`) and loaded back in the next session by the same program file
  and cartridge; another build's, another cartridge's, a damaged or another computer's file is
  refused with a notice. For this the program runs at a fixed address (no address randomisation
  for itself; `-DTG3000_STATE_FILES=OFF` keeps it, the slots then lasting one session).
- Game > Reset game: back to the first screen without quitting, like the console's reset button.
- An optional mod, off by default and not in the original game: the unused secret bonus B
  (50,000) paid for crossing the last lap's line with a JUMP or a WARP active.

- The menu reviewed at window sizes from 1x to 4K before the release (docs/DECISIONS.md, "Menu
  review before the release"): one row lit at a time (a second row, or a row the mouse never
  touched, was lit before); a row's explanation waits until the mouse rests on it a moment and no
  longer flashes, jumps or covers an open sub-menu; sub-menus open beside their dropdown instead
  of over it; no blank flash when the mouse moves from one menu to the next; the bar's labels
  react on their whole box (the very top of a fullscreen window included) and to the click that
  brings the window to the front; in the controls editor a single click selects a cell and no
  longer starts listening for a key, and the selection no longer follows the mouse.

**Known limits**
- Secret bonus B (50,000) is never awarded by the original game (no code gives it); only the
  optional mod above pays it.
- Small picture details still open (a few frames at the race start, a text shade in the intro).
- A save state file works only with the program file that wrote it: every update makes the old
  slots unloadable (refused, never loaded wrong; the game's own passwords keep your progress).
