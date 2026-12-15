# Third-party software in Top Gear 3000 Recompiled

The program itself is GPL-3.0-or-later (see `LICENSE`). It is built with these libraries and this
font, and ships these shader presets; their licences travel with every release package, in its
`licenses/` folder (copied from `deps/` by the release build) and in its `shaders/` folder:

| Component | Used for | Licence | File in the package |
|---|---|---|---|
| [SDL3](https://libsdl.org) 3.4.16 | window, input, sound, drawing | zlib | `licenses/SDL3-LICENSE.txt` |
| [Dear ImGui](https://github.com/ocornut/imgui) (see `deps/imgui/VERSION.txt`) | the in-game menu | MIT | `licenses/imgui-LICENSE.txt` |
| [Roboto](https://fonts.google.com/specimen/Roboto) Medium | the in-game menu's font | Apache 2.0 | `licenses/Roboto-LICENSE.txt` |
| [librashader](https://github.com/SnowflakePowered/librashader) 0.12.0 (the C headers, and the library) | drawing RetroArch shader presets | MIT (headers), MPL-2.0 (the library) | `licenses/librashader-LICENSE.txt` |
| [RetroArch slang shaders](https://github.com/libretro/slang-shaders) (a few CRT presets) | the presets shipped in `shaders/` | GPL, MIT or public domain, per file | `shaders/README.md` |

librashader is loaded at run time from `librashader.dll` next to the program (Windows) or
`librashader.so` (Linux); the release packages bring the Windows library, and on Linux the release
build makes it. The shader presets in `shaders/` are a small set of CRT presets from the RetroArch
slang-shaders collection, each under its own free licence (GPL, MIT or public domain), listed with
its author in `shaders/README.md`. Without the library or a preset the game runs with its own
picture filters.

The game's logic is the C of the tg3000-decomp project (GPL-3.0-or-later), built into the program.

The program's icon (`port/res/`) is the project's own original art, made for it with an image
model (no picture, logo or car from the game), under the program's licence.

No game data is included: the program reads your own copy of the Top Gear 3000 cartridge (USA).
Top Gear 3000 is (c) 1994 Kemco / Gremlin Graphics; this is an unofficial fan project, not
affiliated with or endorsed by them or Nintendo.
