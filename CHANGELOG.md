# Changelog

## v0.3.0 (2026-12-18)

**New, off by default: RetroArch shader presets.** `[game] slang_preset=` (or `--slang-preset FILE`,
or the menu's Video > Picture filter) draws the finished picture through a
`.slangp` preset by librashader, loaded at run time (`librashader.dll` next to the program, or the
system's). It works without downloads: the library ships next to the program (built to need only
Windows itself: no DirectX 9 or Visual C++ runtime to install) and seven CRT presets
(crt-geom, crt-lottes, crt-easymode, crt-hyllian, crt-pi, crt-aperture, zfast-crt) in `shaders/`,
each a click in the menu by name (any other preset through its file dialog). Without them the game's own picture filters draw, and a
failure says why once. The 3D race's picture goes through it too.

**New, off by default (menu: Race > Very Hard mod): Very Hard, the fair mode.** It adds a fourth
DIFFICULTY after HARD in the game's own OPTIONS.
- **All twenty cars race.** Every rival starts with the same car as yours and drives by the same sums:
  engine, gears, bends, fuel, protection, nitro. The same parts give the same speed, theirs and yours.
- **Nineteen drivers to know.** Each name has a style of its own, the same in every championship: what it
  buys first, whether it saves, how it starts, when it burns its nitros. None is faster by name: the races
  decide who wins the money and grows.
- **Their nitros are seen:** the game's own fire, behind the rival that burns one.
- **They have careers.** Prizes, the secret bonuses too, the shop at your prices; later the Jump and the Warp. The first race's grid is
  drawn by lot (you still start last).
- **They drive well:** they use the whole road in the bends, miss fewer, jump over what blocks them.
- **They need what you need:** they drive over the fuel and repair lanes, run dry, miss a bend, run on the
  grass and hit signs and trees.
- **The shield matters,** for all twenty cars: every fifth of it lost takes a tenth of the speed; at half, the
  nitro and every item fail until it is repaired. Cars that bump lose it, the one behind more, and the one with
  the worse shield more still.
- **An old part is worth half its price** towards the next one, in your shop and in theirs. The Infra-red is sold
  with the Jump, before the first night track, and for 40,000.
- **The cartridge's unfinished item, "Fuel pump"** (White out), is sold with the Jump too, after the
  Infra-red, at its own 180,000: its owner gets twice the fuel from a fuel lane and half the repair from a
  repair lane, and both stop while the shield is past half. It works by itself: the race does not offer
  it among the items.
- **Money found on the road is everybody's:** what you pick up, the nineteen rivals are paid too.
- **At a system's end the ten last get a hand,** never as much as the tenth won.
- **Twice the laps** (at most 8), the 47 tracks of Hard, and no prize under 30,000 (the original pays less
  from the eighth place on, and nothing from the tenth).
- **Saved by itself after each race** in `saves/very_hard.sav`: with VERY HARD chosen, the menu's PASSWORD
  is CONTINUE. The other difficulties keep their passwords.

Quick save states from older versions do not load in this version (the game's own passwords do).

## v0.2.3-beta (2026-12-14)

**New: the menu in Portuguese.** The menu, its notices and the boxes at the start come in Brazilian
Portuguese where the system's first language is Portuguese, and in English elsewhere; Game > Language
changes it at once (`menu_language`: auto, en, pt). The game's own texts are the cartridge's, as before.

**New, off by default (menu: Race)**
- **Top 5 on the map** (`race_map5`): the first five cars on the race's map, the leader yellow and the
  others white, as squares like the game's own. The players' stay in their cars' colours, over the
  others. One player or split screen.

**Fixed**
- **Two players: passing the car furthest round the lap could close the game.** The original has the slip
  behind it too: for an instant it draws a car that is not there.
- The menu said a save state is lost when the game closes, and that the Japanese cartridge has no 3D
  race; neither is true any more.

Quick save states from older versions do not load in this version (the game's own passwords do).

## v0.2.2-beta (2026-12-13)

**Fixed**
- **Two players: the game closed when player 2 opened any item in the shop.**
- **Split screen: the game closed when a player chose the Jump, the Attractor or the Warp.**

**New, all off by default (menu: Race)**
- **Top 5 on the picture** (`race_top5`): the first five drivers' names during a one-player race, in
  the game's own letters.
- **Fuel and protection in %** (`race_percent`), for one or two players.
- **White out, a mod** (`whiteout_mod`): the item the game's makers left unfinished in the cartridge
  (name, texts, price, icon and four charges, but never sold and without any effect). It is sold
  (180,000) once the shop has Infra-red, or at once with Extras > Cheats > Unlock the whole shop. Used
  in a race, the cars just ahead pull over to the sides for a moment, and a second player's view goes
  white and clears. The effect is this port's own.

Thanks to the reader who pointed to ByFTR's Portuguese hack of the game, whose on-screen top 5 and
percentages gave the idea; no code, text or art of it is used.

Quick save states from older versions do not load in this version (the game's own passwords do).

## v0.2.1-beta (2026-12-12)

**Fixed**
- **Windows: no more black console window** opening with the game. Started from a terminal it
  still writes there; if it cannot start, it says so in a box.
- **The sound popped: an effect (a bump, a beep) taking over a sound still playing** cut it dead.
  The old one now fades under the new one in 5 ms.
- **The sound popped and stayed choppy after a hold-up** (a pause, a monitor that disconnects and
  comes back, a busy PC): the sound kept ready for the device was never built up again. It now is,
  the rate is kept in step with the sound card's clock, and a gap that cannot be avoided fades out
  and in instead of clicking.

**For testers:** `--debug-report` notes when the sound device ran out of sound, and
`--sound-device-check` plays silently and counts it. Quick save states from v0.2.0-beta do not load
in this version (the game's own passwords do).

## v0.2.0-beta (2026-12-12)

**New, experimental: the race in 3D (off by default)**
- Turn it on in the menu: Video > **3D race (experimental)** (or `[video] race_3d=on` in
  `tg3000.ini`, or `--race-3d on`). It needs the GPU renderer (Vulkan or Direct3D 12); the classic
  renderer shows the original picture.
- The race is drawn as a real 3D scene, seen from behind and above the car: one player, the split
  race and the VS race (each view its own scene), on the USA, European and Japanese cartridges.
- The road is built from the game's own road, and goes on about twice as far as in the original
  picture, with its hills, coloured lanes, roadside objects and cars. A test checks every row of
  it against the one the game itself computes a moment later.
- The cars and the roadside objects are flat pictures standing in the scene, the game's own ones,
  each at its own distance.
- The camera is yours to choose: Video > **3D camera**: Chase (the default), Low chase, High, or
  Original view (the game's own camera).
- The game itself is untouched: the same race, timing and sound (a test checks the game's memory is
  the same with 3D on and off).
- Known limits: the cards are flat whatever the camera; on the far part of the road an object of a
  kind not yet seen in the race appears only as you get nearer, the first time; right after a quick save is loaded a view
  can show the original picture for a moment; what is exact and what is approximated is in
  docs/DECISIONS.md, "3D mode (experimental)" and the sections after it.

**Japanese cartridge: the race is drawn.** The one-player, split and VS races are now drawn on the
Japanese cartridge instead of staying black. The only thing missing was the race HUD font's size:
156 tiles there (the speed reads km/h), against 152 on the other cartridges. The game's memory is
the same with the race drawn and undrawn.

**Fixed: the VS race could stop with an error** ("an object's drawing never sent: tile (0x1FF)").
When a big roadside object was hidden behind a crest, its mask reached a corner of video memory
that the VS race never fills. Seen on the seventh VS race (track 6), possible on any track. On the
cartridge that corner holds zeros, in the first VS race and in the next ones (measured by the
decomp), so it is now drawn transparent.

**For developers**
- The European cartridge has its own 2-, 3- and 4-player VS test movies (the USA ones are one menu
  press short there). The game was never wrong, only the movies.
- A test run (`--frames`) no longer opens the error box, which waited for a click in a hidden
  window and held the test suite.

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
