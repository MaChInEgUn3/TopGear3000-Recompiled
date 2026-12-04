# Changelog

## v0.1.0-beta (not released yet)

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
- A smoother split race, and an experimental 60-pictures-a-second race mode.
- The secret bonuses shown in a race, with their rules; the game's own secret codes listed.
- Cheats: the game's own track select and never failing to qualify, and money.
- The cartridge file asked for once at the first start and remembered; a 512-byte copier header
  is accepted.
- **Experimental:** the Japanese and European cartridges, through the decomp's maps of those ROMs
  (docs/releases-jp-eu.md). Not yet tested on either; some of their screens still follow the USA
  version's pictures, and a few helpers are off there.

**Known limits**
- Secret bonus B (50,000) is never awarded: the original game has no code that gives it.
- Small picture details still open (a few frames at the race start, a text shade in the intro).
- No save states yet (the game's own passwords keep your progress).
