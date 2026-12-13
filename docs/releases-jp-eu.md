# The Japanese and European releases (started, experimental)

**Status (2026-12-11, decomp pinned at c63d9e0, jp-26, and since 2026-12-13 at efb5c13 (request AP, the split panel only: the same 915 JP and 924 EU rows); the measurements below at a974313 and again
at d6bd7e4, jp-5; the release tests pass again at jp-26, 40/40):** jp-6..jp-26 brought the decomp's
own per-release checks (map/verified_jp.txt and map/verified_eu.txt, gated only on rows whose
status reads "verified": 915 JP and 924 EU at jp-26 (jp-26: EU movies and jobs only; jp-25: bench and a JP movie only, 922 EU; 912 JP at jp-24, bench only; 910 JP at jp-23; jp-17 the only C change since jp-16:
src/race_frame.c's view-scroll words written as the original's `sta $1536,x` through bank $83,
dropped past $2000 where the original reaches no work RAM; src/race.c's cars_order_link written
from order entry 20 down to 1, as the original; the port's VS tests 7/7 with their pictures
unchanged. jp-18..jp-23: the decomp's bench, fuzz and EU movies only); 900 JP and 908 EU at jp-16
(jp-16: its bench and scripts only, no src or
map change; the JP title's mode 1 demo measured, jp/title_mode1.txt: the six track_event rows,
car_object_stop and four mode 1 rows newly verified on JP; JP still open: nmi_mode1_full's fuzz
and mode1_first_frame on lag frames); 889 JP and 908 EU at jp-15 (jp-15: its bench only, tools/bench, no src
change; +password_entry_check JP, +oam_high_table EU); 888 JP and 907 EU at jp-14 (jp-14: JP test
movies only, no C change); 884
JP at jp-13 (jp-13: src/ending.c takes the Japanese
ending's own places on the JP cartridge, its scripts `$FAA5`/`$FB7C`/`$FC80`, its text tiles at
`$8A:C7D2` and its graphics from `$9E:8000`, which the JP ROM splits so no map can give them;
map/jp_map.txt regenerated, `$8C:8A95` now mapping to `$89:8000`; USA and EU unchanged; the port
builds the new map in); 879 JP at jp-12 (jp-12: JP shop movies and checks only, no C
change; newly verified on JP include the shop's buy lists and item screen, vs_road_rows and its
four views, vs_road_project, vs_screen_frame, race_grid_setup and track_setup_load); 852 JP at jp-11 (jp-11: src/shop.c's shop_item_text copies
the shop texts from bank $8F on the JP cartridge, $89 otherwise as before, so the JP shop's item
text, picture and slide-in rows are now verified; USA and EU paths unchanged); 847 JP at jp-10 (jp-10: release movies only; EU no longer reaches one rare path of mode1_view2_sprites, its C unchanged); at jp-9: jp-9 changed no C, only the decomp's own JP movies and
checks, and verified JP mode1_frame_head / mode1_frame_rest again), `tg3000_rom_us` mapping a code address
outside every range by the nearest range below it in its bank (a JP mode 1 handler table trapped
without it; USA unchanged) and password_entry's wrong-password message read through the release's
map. The port accepts the Japanese and the
European cartridges and runs them on the decomp's C, through the decomp's maps of those ROMs.
**The 3D race (experimental, 2026-12-08):** on the European cartridge the race is drawn in 3D as
on the USA's (one player, split and VS measured the same; the game's memory the same with 3D on and
off; docs/DECISIONS.md, "3D mode, phase 5: hardening"). **Since 2026-12-09 the Japanese cartridge's
race too** (one player, split and VS all in 3D, the game's memory the same with 3D on and off, the
game camera's picture 91.9% to 99.2% the same as the 2D one; DECISIONS "The Japanese race in 3D").
**The Japanese race (2026-12-08): drawn.** After request AO's answer (no JP race row fails on a
compared mismatch, only on coverage), the port takes the HUD font at the Japanese size, 156
tiles, and draws the one-player, split and VS races. Tests: game_release_JP_race_drawn, _split_drawn
and _vs_drawn. 3D on JP was declined then, as not measured yet; measured and on since 2026-12-09
(DECISIONS "The Japanese race drawn", "The Japanese race in 3D").
**The European VS races (2026-12-08): 2, 3 and 4 players tested.** The USA VS movies were one menu
press short on this cartridge (always 1 PLAYER), so it has its own three movies, tests/movies/eu/.
All three races are drawn; the 4-player picture is the USA's pixel for pixel. Tests:
game_release_EU_vs_{two,three,four}_players (DECISIONS "The European VS movies").
The record before it, kept:

**Earlier the same day: measured, held for the decomp.** One fact stops the one-player,
split and VS races on JP: the race HUD font `$8F:85F5`, 156 tiles there (`$9C0` bytes) for the
USA's 152 (tiles 122-151 its own; the speed's unit reads km/h). With that size taken (a measuring switch,
not committed) the three races draw on the decomp's JP movies with no other stop, the game's
memory the same drawn or not, and the one-player race the USA's picture but for the speed and for
the opponents ahead, whose places differ from the start (about frame 8300) on the same inputs. It stays undrawn because the rows it runs read `failed` in
the decomp's `map/verified_jp.txt` (`race_load`, `mode1_load`, the sprite and road rows): asked as
request AO (docs/decomp-requests.md; DECISIONS "The Japanese race: measured, held for the decomp's
JP rows").
**Measured on both cartridges (2026-12-04):**
- **Europe:** power-on, the intro, the title and its demos run (3000 frames), and race1.txt
  (recorded on the USA cartridge) plays to the first race and through it on the same frames as on
  the USA cartridge: the shop's screens, the race start at frame 7840, the ticker after it. The
  ticker at frame 16080 is the USA's picture pixel for pixel (`game_release_EU_race1`). The first
  run's stop in the race (`BG1 scroll table in a layout not measured`, frame 7890) was not the
  inputs: the race's scroll tables point at the sky and road rows in bank `$83`, which the
  European ROM has one byte on (`$83:A5DD` for the USA's `$A5DC`; the same bytes, the decomp's
  map); the port now compares them with the release's places (`tg3000_rom16`), as
  scroll_tables_build writes them. The European boot screen ends early on race1.txt's Start presses:
  the movie stays in step (the same screens on the same frames). The European cartridge runs at the port's 60 Hz pacing, as the
  decomp's C does: the PAL console's 50 Hz is not modelled.
- **Japan:** power-on, the intro, the title and its demos run (3000 frames), and
  `tests/movies/race1_jp.txt` (race1.txt with one Down less: the Japanese championship submenu)
  plays to the first race (frame 7840, one player, `$03DC = $0110`, as the USA's), through it,
  and to the ticker. Five screens are **not drawn** (black) because their blocks are the
  release's own and the port's slicing of them is the USA's, not yet measured on this cartridge
  (sizes from the Japanese ROM: the menu background `$97:EA86` unpacks to `$2E80` bytes, 186 tiles,
  for the USA's `$3340`, its arrangement to `$700` bytes, 28 rows, for 27; the race HUD font `$9C0`
  for `$980`; the shop's `$8D:8000` place `$2680` for `$2600`; the ticker's font `$88:8601` place `$1780` for
  `$1740`; the intro's text drawings): the title card and every menu screen on the menu
  background, the intro, the shop, the race, the ticker. The title screen (Mode 7) is drawn.
- **How a screen is skipped:** on the Japanese or European cartridge a fact measured on the USA
  cartridge that misses while a native screen is picked or drawn no longer stops the game: the
  screen is noted once on stderr (`release Japan: the race not drawn (frame 7890, a fact measured
  on the USA cartridge: ...)`) and not drawn, the game goes on. Nothing is drawn from what the
  game uploaded instead. On the USA ROM the same FATAL as always. The internal resolution (2x-8x)
  is off on JP/EU for now (its drawing has no such guard).

Everything else below about JP and EU is reasoning from the decomp's maps and code. The USA game
is unchanged (the whole suite, before and after).

## How it works

- **The cartridge** (`port/rom.c`): 1 MB, or 1 MB behind a 512-byte copier header (size % 1024 ==
  512: dropped). The release is known by its SHA-1:
  - USA `058aadf1ee719cb9e0c7333e665797f990a6381d`
  - Japan `3e7f10e13065424a28c93871b4a1e458817d754c` (header title `PLANETS CHAMP TG3000`)
  - Europe `777d8732023a300a2c566f2d48bc354e0aa1da7e` (header title `TOP GEAR 3000`; commonly an
    `.smc` with a copier header)

  Any other file: "Invalid ROM SHA-1 (expected Top Gear 3000: the USA, Japanese or European
  cartridge)".
- **The map** (`port/rom_release.c`): the decomp's `map/jp_map.txt` / `map/eu_map.txt` (lines
  `usStart usEnd otherStart kind`, file offsets; kind `code`, `data` = equal bytes, `anchor` = a
  place the code names whose bytes changed) are built into the program at configure time
  (`generated/rom_maps.c`, from the pinned submodule: the decomp's text, no game data). At start
  the map is read (CRLF or LF; ranges must be in order, not overlap, and lie inside 1 MB), its
  `# fnv1a` line is checked against the loaded ROM's FNV-1a 32, and the header's region byte
  (`$7FD9`: `$00` Japan, `$02` Europe) is checked against the SHA-1's release. Then the decomp's
  `g_rom_pieces` / `g_rom_piece_count` / `g_release` are set (on the USA ROM they stay NULL / 0 /
  USA: every map function is the identity). A map that fails stops the start with
  "The decomp's map for this release does not fit the ROM: ..." and the reason. The adapted loader
  is the decomp's bench `tools/bench/variant.c` (`variant_load`).
- **The port's own reads follow the decomp's rule** (decomp `src/tg3000.h`): a ROM place the code
  names goes through `tg3000_rom(BASE)` and is then indexed, a pointer read out of ROM or work RAM
  is used as it is, and a code address read back (a handler word, an NMI or IRQ hook) goes
  through `code_us(bank, word)` before it is compared. Each port read mirrors the decomp routine
  that reads the same place: where the decomp still uses the USA address (it is the same place in
  both maps, `$84:A2DB`, `$86:AE36`, `$83:8410`, `$8A:9351`, `$81:A892`...), the port does too.
- **What the decomp hands the platform** (an unpacked block's source, a direct upload's, a colour
  block's) is the loaded release's place; the port's catalogues (`port/video/assets.c`,
  `port/video/palette.c`) are keyed by the USA places, so a source is matched to the key whose
  `tg3000_rom()` it is, else to a key equal to it (a place the decomp still names by its USA
  address: `$88:8601` in some loads, `$9D:9F2A`), else to nothing
  (`rom_release_key`). The bytes are always read from the source the game names.
- **The NMI hook at `$0008`** of the bank-`$80` handler and the pre-race screen's IRQ trampoline
  `$0005` hold the release's addresses (`tg3000_rom16`); the frame loop and the screens compare
  `code_us(0x80, ...)` (`port_nmi_hook()`). The race's, VS race's and mode 1's hooks are written as
  the USA's (the same places in all three ROMs).

## What is off or approximate on JP/EU, and why

Each is written to stderr once (`release Japan: ...`).
- **The decomp's own per-release code** (jp-3, jp-4/eu-1, jp-5: `g_release` branches) runs in
  the game logic, so the port follows it wherever it draws from game memory: the JP text typer
  and race message font, the JP championship cursor, the password typed on the JP menu screen,
  the placards and the controls names (+16 px), the ticker's marks, the JP shop list cursor, the
  JP boost pad (x$3000), the EU title card's text; jp-5: the JP VS panel letters (its own font
  table), the JP menu and VS graphics loaders (its own `$88:F9D0` to `$1000`; `$8F:FEC3`,
  `$8E:F696`, `$9E:8000`), the JP text screen (17 font words to `$2020`, line tile `$0602`). The
  port's menu, VS and text screens stay undrawn on JP (their blocks and words are not the USA's;
  not yet measured on the cartridge). Upstream measured JP equal in every live sample on
  race1, explore_pw, explore_shop and vs_race, EU on race1; neither is verified yet.
  - The port's own screen tables are the USA's measurements. One small change follows the decomp:
    the European title card has no Kemco card graphic and no sprites (`title_card_show`'s EU
    branch), so `menu_screen.c` has a European-only "title_card" entry without objects (the USA
    entry's other facts, not measured on the cartridge).
  - The European boot screen (`europe_boot_screen`, power-on, before the title card; EU-only
    places `$81:CB81`, `$85:CE7E`, `$85:D436`, colours `$85:D4E1`) is not drawn natively: its
    blocks and colours are none the port knows, so it is expected to stay black for its 3 seconds
    (not observed; its colours are kept and the fact noted once; a colour block the USA ROM has
    not stops the port only on the USA ROM).
- **The native screens whose routines the releases changed otherwise mirror the USA's**; where the
  release's picture differs (the Japanese text screens and menus, the password entry, the shop's
  lists, the results, the VS title) the picture can be wrong or the port can stop with a
  message. The routines (decomp jp-1/jp-2):
  - JP: champ_menu_ready, intro_screen, menu_bg_gfx_load, menu_password_back, nmi_race_wrapper,
    password_entry_check, password_entry_found, results_screen, shop_screen_list_setup,
    text_centred_line, text_screen_init, text_type_step, vs_car_title, vs_graphics_load,
    wait_one_frame; in pieces: money_skip_bonus, ticker_draw.
  - EU: oam_finish_near, title_card_show, title_card_text; in pieces: menu_bar_draw,
    money_skip_bonus.
  - The decomp says where one map cannot answer (jp-2, still so in the map at d6bd7e4): a USA
    place used at two sites that the release splits (JP's shop graphics at `$9E:8000` while the
    intro keeps `$8E:8000`, the USA's `$8D:8000`; also `$88:FEC3`), and two places that stay wrong
    (jp-4: `$8A:CC45`, `$88:F87F`, read only by code JP changed). The JP intro's text and shop are
    approximate there, in the decomp and so in the port.
- **Blocks whose packed bytes are not the USA's** (the port then holds the release's own block,
  read where the decomp's load reads it, and recognises the game's upload by those bytes; its
  USA-measured slicing may not fit): on JP 21 blocks (MENU_BG_DRAWINGS, MENU_BG_ARRANGEMENT,
  TITLE_OBJ_DRAWINGS, PASSWORD_TEXT_DRAWINGS, MENU_TEXT_A/B, INTRO_TEXT_DRAWINGS / SHOP_BG_TILES_A,
  CHAMP_CTRL_BG_TILES, CHAMP_GEARS_BG_TILES, RACESTART_SHUTTER, SHOP_BG_TILES_B, SHOP_OBJ_ICONS, SHOP_LIST_PAINT,
  TICKER_M7_TILES, RACE_HUD_FONT, RACE_HUD_MAP, RACE_TRACK_SET_6, RACE_OBJ_TILES, RACE_HUD_MAP_M1,
  VS_HUD_MAP, CREDITS_BG1_TILES; measured: each block's packed length on the USA ROM against the
  map's data ranges). On EU none. Each is noted at start.
- **Blocks the decomp still loads by their USA address** on every release (d6bd7e4: the race's
  objects `$9D:9F2A`, race.c/mode1.c; `$88:8601` by results_screen_load, though the password,
  ticker and ending loads map it): the port unpacks `$9D:9F2A` from the same address as the decomp
  (`asset_place`), so the race's object drawings it holds are what the game sends (a mismatch
  there stops the port: "an announced objects' drawing not sent as unpacked"); for `$88:8601` it
  follows the mapped loads. The VS screen's `$8D:F696` was one until jp-5: the Japanese
  vs_graphics_load now names its own `$8E:F696`, which is the map's place (the European the USA's),
  so the port unpacks it through the map.
- **USA-measured facts at start** (`assets_init`: the 77 race object blocks, the pre-race and title
  packs' sizes): on the USA ROM a miss still stops the port; on JP/EU it is noted and the port goes
  on (memory-safe: the buffers are fixed). A screen's own checks skip that screen (above). The
  shop is not drawn natively if its measured picture
  slices do not fit the release's list blocks.
- **The shop unlock cheat** (`port/platform/cheats.c`): off on JP (noted); on EU only while the
  shop's start counts and tables are the USA's bytes where the map puts them. Not tried on either.
- **The Codes tab** (the game's code table `$8A:CDAB`, `port/platform/game_codes.c`): listed only
  when the whole table (176 bytes on the USA ROM) is the USA's bytes in the release: EU yes; JP no
  (the JP map has the table's place as an anchor: moved, its bytes changed), so the tab is empty
  on JP. The handler words are the release's; they are compared as the USA's (`code_us`).
- **The secret-bonus helper**: the prize tables `$84:A2B3`/`$84:A2DB` are read where the decomp's
  prize code reads them (the same bytes at the same place in both maps). The skip bonus's two
  immediates (`money_skip_bonus`, `ADC #` at `$8A:C362`/`$8A:C36E`, in code) are found through the
  map and read only if they are still `ADC #` (`$69`); else the helper says 0 and notes it. The
  decomp's `money_skip_bonus` adds the USA's `$5000`/`$0007` on every release, so on a release
  whose immediates differ the helper shows the cartridge's number, not what the C pays.
- **The track and system names** (track records, the password vault: `$86:CEA7`/`$86:CEBF`, read
  where the decomp's HUD reads them): EU the USA's bytes; JP's tables are its own text (anchors in
  the map), so the names are empty there. The password alphabet (`$8A:BC5F`) is read through the
  map, as the decomp's password code does (the USA's bytes in both).
- **The intro's band offset** (`$81:D74C`, the text band's scroll): read through the map where its
  bytes are the USA's (EU); the JP map has no range there, so the USA ROM's `$FFFF` is used.

## Tests

- `rom_release_units` (`tests/release_test.c`, no ROM needed): FNV-1a vectors, the copier header
  size, the region byte from a fake header, the map's reading (CRLF, kinds, order, bounds, the
  checksum line), the two built-in maps (977 and 750 ranges, their checksums), a map refused for
  another ROM, the decomp's `tg3000_rom` / `tg3000_rom_us` / `tg3000_rom_range_same` / `code_us`
  over a small map, and the file reading (sizes, a 512-byte header, an unknown ROM; with
  `input/TG3000.sfc`, the USA ROM behind a header).
- `game_release_JP_starts`, `game_release_EU_starts` (3000 frames from the start: intro, title,
  demos; pass on `release: Japan` / `release: Europe` with no stop), `game_release_EU_race1`
  (race1.txt to the ticker after the first race: frame 16080 must be the USA's picture,
  `df657edd8a49de65`) and `game_release_JP_race1` (`tests/movies/race1_jp.txt`: the first race
  must start at frame 7840 with one player, `$03DC = $0110`, and the run reach frame 16082 with no
  stop): run when `input/TG3000_JP.sfc` / `input/TG3000_EU.sfc` exist (exit 77, skipped,
  otherwise; label `release_jp_eu`). All four pass (2026-12-04).
- `game_release_identity_title_card`, `game_release_identity_ticker_after_race`: the USA ROM with
  `TG3000_TEST_IDENTITY_MAP=1` (a map of the whole ROM to itself), so every branch the port takes
  on another release runs while every place stays the USA's; the two pictures must keep the USA
  tests' hashes.

## Next

- The Japanese race: drawn since 2026-12-08 (request AO). Next: its 3D (the game-camera
  self-check and the memory on/off/same tests), and a pixel check against the decomp's JP bench
  pictures.
- Measure the Japanese cartridge's own screens against the decomp's bench on JP (its pictures
  of the menu background, the intro, the shop, the race HUD, the ticker), keyed by release, and
  draw them; then the European screens beyond race 1 (the other movies).
- When the decomp adds per-release code (the JP text, the EU title card), mirror it in the port's
  screens.

Secret bonus B is never set in any of the three (docs/DECISIONS.md, "The CARS bonus").
