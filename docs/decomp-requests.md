# Requests from the port to the decomp

The port (this repository) consumes [tg3000-decomp](https://github.com/MaChInEgUn3/tg3000-decomp)
read-only. What it needs from the decomp is listed here, by priority. This file is the source
of truth for the requests (an earlier copy went to a claude-mem list the decomp session did not
read). Updated 2026-11-28 (the race's road: no new request); the port pins the decomp at the commit recorded in `docs/DECISIONS.md`.

## Noted, not requests (the decomp's own finds)
- **Decomp holes census (2026-11-29, tools/holes_census.py, after `e597971`): stops real play
  reaches that no gate movie checks.** One-player race: road_rows_project's road edge
  (`$85:B75D`..`$B7D6`, DSP-4 `$8001` rows, "a road edge, never run") can stop an ordinary race
  whenever the road comes to an edge; done in decomp `3e9e6d3` (dsp4_road_edge, fitted on the TAS's chip tape: 1,230 of 1,233 roads agree, the other 3 one off in one line's right end just after the edge, fixed in `122b88d`: the previous row's right end moves by the first offset's own term, every edge road on the TAS's tape (25) and race1_demos (33) agrees; road_rows_project now also writes D+$20, the sign-extended track byte). Mode 1: mode1_road_rows_view2's
  segment code (`$82:E729`, `$82:E9C0`; done in decomp `5a81f9b`, the 60k firmware run reaches
  them; still trapping there, never seen in real play: a segment shape whose handler is not in
  the listing, a negative curve inside a segment `$82:E7D4`, done in decomp `d6beefc`, request AB), mode1_load's other cars' graphics (`$82:8A17`), and the
  colour roads (done in decomp `6558276`: each view blends its objects' colours toward its own
  word; its new check movie split_infra.txt, 1 PLAYER SPLIT with Infra-Red, runs in the port
  to 15000 with no stop, mode 1 not drawn).
- **Decomp `2053ba1` (2026-11-29, "two-race-1"): the two-player race with the second player
  driving by hand** (check movie two_race.txt). The decomp says a two-player game can still stop
  at three places: DSP-4 `$01` differs from the firmware on this race (first at `$83:D45F`, then
  a list-tail trap at `$83:DF62`; its next unit); the two-player shop runs on task 2's direct page
  `$0200` and about 20 shop rows break their entry contract there (same class as S); and pause,
  the race's end `$82:8CC7` and mode1_end's non-demo exit are still traps. The port draws nothing
  of mode 1 yet. Corrected by the decomp in "two-race-3": the roads are right; with both players
  driving by hand no `$0A` is sent, so each mode 1 road starts on the rounding the previous
  sprite list left, which src/dsp4.c misses in 48 of 163 runs (3 of them move an object and
  then trap at `$83:DF62`). The title demo is clean. Fixed in decomp `9ff443e` (the rounding
  left after a sprite list) and `1b9e6aa` (no road line above the view's top): all 163 mode 1
  roads agree with the firmware and the trap is no longer reached. The shop one is fixed in decomp `38186d4`
  ("two-race-2": seven routines and the text functions take the caller's direct page).

## High
- **AP. DONE in decomp `efb5c13` (2026-12-13), pinned and checked in the port. Mode 1's HUD stops a real game when an item other than the boost is
  chosen.** `mode1_hud_player_draw` (`src/race_frame.c`, pinned `c63d9e0`) calls `tg3000_unported`
  in four places that ordinary play reaches in 1 PLAYER SPLIT and 2 PLAYERS:
  - **Lights 2-5** (`$85:9771`, `$85:99EB`: `$014C` / `$014E` 1-4): any player who owns Jump,
    Attractor or Warp and presses "next item". Seen in the port (poke `$039B`, frame 7772 of a split
    race): "the game reached code not converted to C yet".
  - **The gauge's first form** (`$85:979A`, `$85:9A14`: the count byte `$025C` / `$030F` has bit 7
    set): the Attractor's charge starts at `$96`. Inferred from the code, not run.
  - **The bytes, read in the USA ROM:**
    - all eight lights at `$85:9771`, `$977B`, `$9785`, `$978F`, `$99EB`, `$99F5`, `$99FF`, `$9A09`
      are `A9 5E 29`, the same as light 1's (`$85:9767`);
    - `$85:9A14-$9A44` (49 bytes) is `race_hud_draw`'s `$85:89A8-$89D8` byte for byte;
    - `$85:979A-$97CA` differs from it in its two VRAM words only (`$7D7B`, `$7D97`).
  - **So the C would be:** no trap in the lights' loop; and in the gauge, `race_hud_draw`'s first
    form at `p->gaugeAt` and `p->gaugeAt + $1C`.
- **AO. ANSWERED 2026-12-08. No JP or EU race row fails on a compared mismatch; every live sample
  matches on every movie.**
  - **Why the rows read failed** (some rows have more than one reason):
    - (a) Paths no movie reaches. Mostly mode 1's: the JP title's demos have never drawn mode 1.
      The demo kind is drawn by rng & 3 when the menu's idle timer runs out (`$8A:9F76`).
      That is jp-16's work.
    - (b) One or more lost cases: an interrupt landed in a fuzz case or a replay. The bench fails
      a row on any lost case. This covers JP vs_cars_order, road_rows_build, sprite_parts_stream,
      object_sprite_group, sprite_bar_put and race_cars_frame, and EU race_cars_frame and
      sprite_bar_put.
    - (c) Fuzz cases from the wrong base: JP nmi_mode1_full and race_cars_frame on r1d start from
      the JP title's VS demo.
  - **The loaders:** race_load and mode1_load have been verified on JP since jp-14 (99/99 and
    96/96). The font is sent whole by its stream's own length: `$9C0` bytes to word `$5AC0` on
    JP. No `$980` is fixed anywhere.
  - **The car and opponent differences:** the rows that move and draw the cars match the JP
    original on the same frame. So a divergence from the USA on the same inputs is the Japanese
    game itself: its data differ. The test that settles it is the bench's JP run, not the USA's.
  - **Still open:** the JP VS race's "MPH" has not been looked at yet.
  - **The port's next step:** take the font at the release's measured size and draw the JP race,
    whose rows fail only on coverage, as the EU race already is. Then compare against the decomp
    bench's JP pictures where they exist.

  Original request: **The Japanese race's rows on JP: verified, or what they need** (2026-12-08, asked; decomp
  at 97e8f3f, jp-13). The port draws the Japanese race only on rows `map/verified_jp.txt` marks
  `verified`. Every race kind on the Japanese cartridge runs rows that read `failed` there, so the
  port keeps the Japanese race undrawn (black, noted once) until they do.
  - **What the port measured** (a measuring switch, not committed: the race HUD font accepted at
    the Japanese size; DECISIONS "The Japanese race: measured, held for the decomp's JP rows"):
    - The only fact that stops the Japanese race in the port is the race HUD font `$8F:85F5`: on
      JP it unpacks to `$9C0` bytes (156 2bpp tiles, `$158`-`$1F3`), on USA and EU `$980` (152).
      Tiles 0-121 are the USA's bytes; 122-151 differ (what they hold was not read tile by tile;
      the speed's unit reads km/h, not MPH, and the HUD map is the release's own too); 4 more
      follow. With the switch, tests/movies/race1_jp.txt (offset 150) draws its race from
      frame 7840 to the ticker at 15925, `jp/two_race.txt` its split race and `jp/vs_race.txt` its
      VS race, with no other stop. Tiles `$1F0`-`$1F3` never showed in those movies.
    - The game's memory with the race drawn and not drawn: the same, byte for byte (race1_jp at
      12000, two_race at 14000, vs_race at 7000).
    - race1_jp's pictures against race1.txt's on the USA cartridge, every 50 frames from 7850:
      the same at 7850; after it, outside the speed's digits and unit (x 32-70, y 200-219), the
      first difference is at frame 8300: the opponents far ahead stand a few pixels elsewhere
      (x 85-106, y 172-180), the inputs being the same (race1_jp.txt is race1.txt without one
      menu Down; the race starts at 7840 on both). From 9900 the player's own car differs too
      (at 10000: 173 km/h against 39 MPH, the clock the same). jp/two_race.txt against
      two_race.txt (the same inputs but one menu Down): the same outside the two speed boxes to
      11200, then from 11300 the opponents ahead differ in both views. The VS race on JP shows
      "MPH" where the one-player and split races show "km/h" (why was not looked into).
  - **The rows the races run that read `failed` on JP** (`entry name live fuzz paths status`, as
    in the file):
    - one-player: `828428 race_load 0 0 94/99 failed` (it sends the font to word `$5AC0`),
      `81E8E1 race_cars_frame 18 469 740/924 failed`, `82DDC9 sprite_parts_stream 4000 0 70/70
      failed`, `82DCF6 object_sprite_kind0 1388 0 33/34 failed`, `82DB91 object_sprite_group 4000
      0 47/48 failed`, `818487 sprite_bar_put 1407 0 58/65 failed`, `82DFB7 road_rows_build 1224
      499 549/559 failed`;
    - split (mode 1), besides the shared ones: `8289C5 mode1_load 0 0 91/96 failed` (it sends the
      font to `$5AC0`), `828BD5 mode1_first_frame 1 0 13/16 failed`, `8595C7 mode1_hud_draw 613
      500 488/489 failed`, `858B49 nmi_mode1_full 2771 253 556/557 failed`, `82CCD1
      mode1_view1_sprites 0 0 90/94 failed`, `82D2D6 mode1_view2_sprites 0 0 512/573 failed`,
      `83D1B0 mode1_road_project_view1 38 0 392/393 failed`, `83CD5F mode1_road_project_view2
      158 0 392/393 failed`, `82E50D mode1_road_rows_view2 1167 500 535/553 failed`;
    - VS: `82C493 vs_sprites_view2 5 0 324/325 failed`, `82DD73 vs_object_group 3445 0 38/39
      failed`, `81F57E vs_cars_order 192 499 180/180 failed` (`vs_race_load`, `vs_road_rows`,
      `vs_road_project` are verified).
    - On EU, where the race is drawn, `race_cars_frame` (`4000 451 740/924`) and `sprite_bar_put`
      (`3894 0 58/65`) also read `failed`; the port took EU's race before these files existed.
  - **Asked:**
    1. For each row above: why it reads `failed` on JP (paths the JP movies never take, or a
       compared mismatch), and the JP movies or C that would make it `verified`.
    2. `race_load` and `mode1_load` on JP: are the 5 paths the JP movies miss the cars' graphics
       by `$01E4` (the USA's holes closed by race_subrat.txt / split_subrat.txt)? Is the font sent
       whole, `$9C0` bytes, to word `$5AC0` on JP as the C says?
    3. On the same inputs the opponents ahead stand elsewhere than on the USA cartridge from the
       race's start (race1_jp frame 8300, two_race 11300), and the player's car from 9900: is that
       the Japanese game itself (the JP boost pad `x$3000`, race.c, or the opponents' own tables)
       or C the JP rows do not have yet (`race_cars_frame` reads `18 469 740/924 failed`)?
  - **What the port would do with the answer:** once the one-player rows read `verified`, take
    the font at the release's measured size (156 tiles on JP; the VS race does not use that font
    at all, so its check moves out of the VS path), draw the race, compare it with the USA's
    and keep the memory tests; then the split and VS races; then lift the 3D decline on JP with
    the game-camera self-check and the memory on/off/same tests, as phase 5 did for Europe.

- **AN-a. ANSWERED 2026-12-11, no change needed: both ranges hold $0000 through the second VS
  race; the last write is clear_vram ($8A:8DEC, step 13667), and neither the league table nor the
  VS screens' uploads touch them through step 33300 (the decomp's bench, this movie +150 steps, a
  minimal multitap in its scratch copies). The port's rule holds. Earlier text: video words
  $1FF0-$1FFF and $2FF0-$2FFF at a second VS race.** The
  port now has a movie that plays two VS races in a row: tests/movies/vs_two_races.txt (4 PLAYERS,
  the first race driven by all four pads, the league table (shown from about 14000) left by four X
  presses at 30000-31200,
  the next VS race driven from 31500). The port draws the next race from about frame 30400 (the
  bench step about 150 later, as the port's `--movie-offset 150`). Its tests: game_vs_two_races
  (the races the game picks) and game_vs_two_races_after_track6 (the first race patched to index
  6 at frame 931, the second the game's own pick after it), both drawn mid-race at 36000.
  - **Asked:** on the bench with this movie, what do words $1FF0-$1FFF and $2FF0-$2FFF hold once
    the second VS race is drawn, and what last wrote them (the league table's or the VS screens'
    uploads)? The port's VS rule marks them sent with zeros only where the race never sends them;
    it is measured for the first VS race only.
  - Seen by the port, not asked: patching $0444/$047B to 6 again during the league table (frame
    30050) crashes the port in decompress.c (a read outside the ROM). That state is the patch's own
    mix (the game picks the next race from its own index), not a game path; dropped.
- **AN. ANSWERED 2026-12-08 (both ranges), no decomp change needed. The follow-up measured
  $2FF0-$2FFF as zeros too: clear_vram at step 2956, nothing after it through the VS race. The port
  marks both ranges; test game_vs_track6_crest_mask. Earlier text: a real seventh VS race. Tile
  $1EE is the DSP-4's crest mask (dsp4_objects_part). Words $1FF0-$1FFF (the top views' second
  table) hold clear_vram's zeros on the cartridge, so they are transparent, and the port marks them
  sent with zeros in the VS race (assets.c; DECISIONS "VS track 6").
  CORRECTION, asked the same day: entry 76 is the bottom pair's. The bottom views' second table is
  at word $2000, so the stop is on words $2FF0-$2FFF; the VS uploads there also all end at $2FF0.
  Asked: what last writes $2FF0-$2FFF on the bench? VS track 6 ($35): an object reaching tile $1FF,
  which the VS race never sends** (2026-12-08, asked). Found by the port's 3D hardening while sweeping the VS tracks. The track was set by a
  memory patch, not by play: `vs_four_players.txt`'s memory at frame 931, with the words `$0444`
  and `$047B` set to 6, loaded back at frame 931.
  - **What the port sees:** at frame 6051 the port's 2D race stops: "an object's drawing never
    sent: tile $1FF". Sprite entry 76 is `E0 B0 EE 35` (x 224, y 176, tile $1EE, palette 2,
    priority 3), large (16x16). Its bottom-right quarter is tile $1FF, video words
    `$1FF0`-`$1FFF`.
  - **What the race sends there:** the VS race's object uploads near the top of the second
    table are, as word address and byte size, `$1E20`/832, `$1F60`/96, `$1F80`/96, `$1FA0`/160
    and `$1FC0`/96. They all end at `$1FF0`, so `$1FF0`-`$1FFF` is never written in the race.
    Track 0 also never writes it, but never uses it either. No `clear_vram` runs on the VS path.
  - **Asked:**
    1. Is the patched state consistent with a real seventh VS race? Is anything track-dependent
       set before frame 931?
    2. Does the reference show this entry on track 6?
    3. What do video words `$1FF0`-`$1FFF` hold then, and which screen wrote them last?
  - **What the port would do with the answer:** if the cartridge really shows stale video
    memory there, the port adds a rule scoped to the VS race and those 16 words, as a DECISIONS
    judgement. If the C diverges from the cartridge, the decomp fixes it. Until then the stop
    stays.

- **AM. A platform hook when mode 1 flags a view** (2026-12-03, asked; the decomp's explanation
  in its message of that day). The port runs NMIs only at the loop's waits, so one NMI takes both
  views (`$00B8` 7; the bench's are 1 or 2) and mode1_view_scrolls writes only the last view's
  horizon slots (`$00E2` = `$01DE`): the top view's buffer goes stale, the top view flickers in
  1 PLAYER SPLIT. Asked: `void platform_view_flagged(uint16_t bit)`, empty on the bench, right
  after the `$00B8 |= bit` store at the end of mode1_frame_head (bit 2) and of mode1_frame_view1
  (bit 1); the port runs the pending NMI there (as the console's comes during the next stretch).
  Mode 1 only for now.
- **X (the decomp's "port-req-U") — DONE in decomp `3644e2c` for the one-player race (road_colour_object blends each object's four
  colour words toward D+`$E4` with dsp4_colour_blend; check movie infra_race.txt; mode 1 with the colour
  on still traps at `$83:D31D`/`$83:CECC`/`$83:DB39`/`$83:D741`).** **X. The road's colour commands `$0F`/`$10` (Infra-Red) in C** (2026-11-29; found by the decomp
  on its check movie shop_infrared.txt, then the autopilot: step 9994).
  Buying list 9 (Infra-Red) sets the item byte `$039C`, which picks D+`$E4`'s colour word (`$01E4` from
  `$83:95F1`, not `$83:9583`); the race's road then goes out as DSP-4 `$0F`/`$10` (the road plus a
  colour blend toward that word), and `road_rows_project` (`$85:B533`) and `road_rows_project2`
  (`$85:B957`) still trap there. The port's first race after the purchase stops there in ordinary
  play. On the port's side, once it lands: the road's colours under the infrared view, measured.


- **A — DONE in decomp `9b02d0e` (one-player `e152ffc`, VS road `$0D` `8d66b47`, VS sprite lists and high table `b97e153`/`9b02d0e`): the game's C never calls `dsp4_port_*`; the port no longer defines them.** **A. The DSP-4 race commands as native C.** `src/misc.c` still talks to the chip through about
  270 `dsp4_port_write16`/`dsp4_port_read16` calls; `src/dsp4.c` is native only for `$00`
  (multiply), `$0A` (edges), `$11` (row), `$03`/`$0B` (sprite). Needed: `$01`
  (`road_rows_project`), `$07` (`road_rows_project2`), `$0D` (the VS race's road, four sites `$85:A59F`/`$85:A8E8`/`$85:AC53`/`$85:AF9B`;
  corrected by the decomp), `$09` (`object_sprites_stream`, `sprite_put_rows_*`,
  `car_sprite_head`, `sprite_part_put`), `$06` (`oam_high_load`). The port's `dsp4_port_*` stop
  with a message, so no race runs without them. **Shape (2026-11-26):** the race's C must call
  native command functions directly with arguments and results (as for `$0A`/`$11`/`$03`/`$0B`).
  A byte-protocol model of the chip (`Dsp4Chip`, decomp `13e8350`) behind `dsp4_port_*` would be
  a DSP-4 model in the shipped game, which the rule forbids; it stays a bench tool.
  **Progress (2026-11-26):** `$01` native (`dsp4_road_begin`/`dsp4_road_row`, decomp
  `b6a29ec`/`daf012f`, exact on every gate movie after a `$0A`); being wired into
  `road_rows_project`. Still needed before a race runs in the port: `$07`
  (`road_rows_project2`, `$85:B962`), `$08` (`road_rows_stream`, `$81:861D`), `$09`, `$06`, and
  `$0D` for VS. `$07` native too (decomp `0e2a6af`). The port stops at every
  `dsp4_port_*` call, products included; the decomp agreed to route the products through the
  native multiply. Count of `dsp4_port_*` calls left in `src/`: **155** after `$08` (dsp4-08g; was 191), all in
  `misc.c` (sprite streams, `$06`, `$08`, the VS road, small product/row helpers).
  **Measured in the port (2026-11-26, `--screen race` from the original's memory at
  `race_wrapper`):** the one-player setup runs through; the first stop is `object_sprites_stream`
  (`$09`) in the first `race_frame_draw`. Left for the one-player race, by function (calls):
  `rival_car_sprites` 21, `player_car_sprites` 14, `car_sprite_head` 10, `sprite_parts_list` 8,
  `sprite_parts_list_at` 8, `sprite_bar_put` 8, `sprite_parts_at` 7, `sprite_part_put` 6,
  `object_sprites_stream` 6, `sprite_parts_drain` 4, `oam_high_load` 2 (94 in all); VS only:
  `vs_sprites` 31, `vs_proj_pass` 22 with `road_port_product32` 5, `oam_high_load2` 2,
  `vs_proj_tail` 1. Please keep the results in the sprite tables in WRAM as now (`$1576`/`$1796`,
  high table at `$1776` + `D+$8E`): the port draws from them.
  **One-player race DONE (decomp `e152ffc`, adopted 2026-11-28):** its C no longer calls
  `dsp4_port_*` (`$09`/`$06` through `dsp4_list_*`, `dsp4_objects_*`, `dsp4_high_table`); the
  port runs the whole race and the test tape is gone. **Left: the VS race** (82 lines in
  `misc.c`: the `_vs` copies, `vs_sprites`, `oam_high_load2`, `vs_proj_pass`/`vs_proj_tail`/
  `road_port_product32`; VS opens its lists with `$000E`), and the power-on rounding of the
  first frames (next in the decomp).
- **B (request 4) — steps 1-3 (driver start-up, set loader, its race/VS/menu callers) DONE in decomp `e966da4`/`2d72646`/`b67f44e`, adopted; the intro's call $80:89E7 waits on C.** Sound loading in C on three new `platform.h` calls** (design:
  `docs/proposals/sound.md`, Part A): `sound_driver_boot(src)` for the IPL upload `$86:E096`;
  `sound_upload_block(spc_dest, src, size)` once per `[size][dest][data]` block walked by
  `$86:E0F0`; `sound_upload_sample(slot, spc_dest, src, size, loop)` once per sample sent by
  `$86:E2B4` (slot and loop are in hand at `$86:DF2A`; the bench can check them against the
  directory sent after). Then `$86:DDEF` (the set loader) and its helpers in C. Names and shape
  may change if the bench needs it.
- **C (request 1) — boot, `game_main`, the top loop and its ends DONE (decomp `b284d72`…`ecb9653`), adopted. Left: named traps one level down (`$8A:D017` ending, `$8A:96AD` two-player last screen, `$8A:C379` options choice 3, `$80:8A04`, `$03DC` bits 15/13), ported when a run reaches them.** Boot and top-level dispatcher in C: the reset path (`$80:8002-$80:809B`),
  `$80:89DB`, the top loop `$80:8A8C`/`$80:8AA4`.

## Medium
- **AK — DONE in decomp `b0299fe` (2026-12-02; the decomp's commit calls it "AJ"): a race won
  in 1st, so the ticker's zoom-in shows.** `tools/bench/movies/race_win.txt`: the password
  B7223C16TH89BR163WQ (first track, parts at level 5, easy), the autopilot from 6100, the race
  from 6762, won at 11701; the ticker from 12012, its zoom-in loop ($80:E785) 12013-12635.
- **AJ — OPEN (2026-12-01): a note before mode 1's markers.** mode1_hud_markers (`$82:B234`,
  misc.c) writes both players' markers through `hud_markers_at` with no `video_note_hud_run`.
  The one-player `hud_markers_put` notes `HUD_RUN_MARKERS` at `$7C57` (request T), plus
  `HUD_RUN_BADGE`. The port now recognises mode 1's run as the first run after the load, and
  checks it against `$0398-$039B`, `$03A7`, `$03C7-$03CA` and `$03D6` read at the run's end
  (DECISIONS, "Mode 1's pieces recognised"). The same notes for player 2 (for example
  `HUD_RUN_MARKERS` at `$7E17` and `HUD_RUN_BADGE` at `$7F45`), called before each player's
  words, would let the port read them where the game decides them, as it does for one player.
  Not blocking.
- **AI — DONE in decomp `121b542` (platform_frame_overrun before the loops' way-out test; the
  port's: see DECISIONS "Race pacing"; the console-paced VS demo now ends by port 20300).**
  **AI. A demo left with a held button never ends in C** (2026-12-01, decomp `19a0c85`).
  autopilot_60k.txt with the console's pacing (CMakeLists game_autopilot_runs_vs_demo) reaches the
  title's VS demo as the bench does (port ~20091 = bench 20362), but the bench leaves it 11 steps
  into its NMI (`$83:9721` at 20454, `$80:8807` at 20465) and the port runs the whole VS race blank
  to about frame 29000. The movie holds X (`$000C` = `$0040`): vs_race_frame_tail's demo test
  ("any button ends it", from the bytes, never run) writes `$0146` = `$FF80` on every frame;
  nmi_race_tail's fade then clears it, but vs_race_frame_body's exit test (`$0146` == 0) runs
  after the tail's next write with no NMI between, so it is never 0 there (port memory at 20100 to
  28000: `$0146` = `$FF80`, `$014A` = 0, `$00B8` = 1). On the console the NMI lands inside the
  body. race_frame_rest's and mode1_frame_start's demo ends have the same shape. Asked: where the
  NMI lands relative to that test (as the fade waits got platform_wait_vblank), so a held button
  ends the demo as on the bench.
- **AH — DONE in decomp `64aa82f` (vs_car_shake_sprites; explore_buy.txt runs to its end in the
  port).** **AH. The VS race's own car with its +$31 set, `$82:BFB1` and its copies** (2026-11-30, decomp
  `7033ed3`). explore_buy.txt run plainly (offset 150) goes on past AG's pause (`015ebb8`) and
  stops the port at frame 17858 in vs_object_group (`$82:DD69`): "`$82:BFB1` and its copies: the
  own car with its +`$31` set" (vector `$83:9721`, `$0008` = `$9777`, `$03DC` = `$0012`). Port
  memory one frame before: `notes/race/probe/stop_ah_wram_17857.bin` (local). Asked: that branch
  in C.
- **AG — DONE in decomp `015ebb8` (vs_pause, `$82:9657-$97BD`; vs_pause.txt runs in the port with
  no stop).**
- **AF — DONE in decomp `c41cc43` (`$85:8DEC` and the split's `$85:946E` take a bit-15 source
  from bank `$93`; adopted: the port knows `$93:801E`, autopilot_60k.txt runs to 60000).**
  **AF. Mode 1's NMI with a palette source of bit 15, `$85:8DEC`** (2026-11-30, decomp `1ee8577`).
  autopilot_60k.txt (offset 150, default pacing, no firmware) stopped the port at frame 34156 in
  nmi_mode1_full ("a palette source (`$024A`) with bit 15 set"). With the default pacing the
  title's demo pick after race 1 is mode 1, not the bench's VS race (the random state `$0110` is
  the port's own after the race: `$4490` against the bench's `$2965`; known, CMakeLists
  game_autopilot_runs_vs_demo), so no gate movie reached it. The source was `$801E`, set by
  track_object_money/count/random (`$83:FAD7`, `$83:FB15`, `$83:FB4A`: a car taking a track
  object), not ticker_screen_show's `$FFFE` as first guessed.

- **AE — DONE in decomp `27aa5bd` (player 2's settle with a negative row flag, `$82:F7A8`, decoded
  from its bytes: player 1's front; race1.txt now runs to 100000 in the port with no stop).**
  **AE. The title's mode 1 demo stops at `$82:F7A8` (a negative row flag in player 2's settle)**
  (2026-11-30, decomp `172b5a2`). race1.txt (offset 150, no firmware), after request AD: mode 1
  runs on to port frame 38921, where the settle's front on player 2's record meets a negative row
  flag (incbin). The port stops in the by-place handler (`$0313` = 4, `$02D9` = `$01BE`, two
  negative words in `$42EC..$436B`). On the bench with the firmware (race1.txt run for 41000
  steps) the same state, handler 4 with two negative flags there and `$02D9` = `$01A0..$01BF`,
  holds at steps 40786..40856, so real play reaches it (read from the memory at each step's end,
  not from the trap itself). Asked: convert `$82:F7A8`. Also noted from the decomp: past step
  33000 its road model (`src/dsp4.c`) has 2 samples of mode1_road_project_view1 one off in one
  byte; the port answers with the same code, so the port's road there may be one off too (no
  stop; mode 1 is not drawn yet).
- **AD — DONE in decomp `172b5a2` (handlers `$F764`, by the row, and `$F95D`, apply2; `$F5C8`
  stays a trap, never seen to run; race1 runs on to request AE).**
  **AD. The title's mode 1 demo stops at `$82:F42F` (the second road shift's other handlers)**
  (2026-11-30, decomp `83bd0bb`). race1.txt (offset 150, no firmware), after request AC: mode 1
  runs on to port frame 33380, where mode1_road_shift_frame2 meets a handler other than the
  commit (`$F48F`) or by place (`$F655`): "a handler other than the commit or by place (never
  run)". The port stops with `$02D9` = `$047E`. On the bench with the firmware (race1.txt run
  for 35500 steps, past race1_demos.txt's 33000) the handler index `$0313` goes 4 at 32551 and
  33232, then **6 (`$F764`) at step 34147 with `$02D9` = `$0480`**, then **`$0A` (`$F95D`) at
  34645**, then 6 again at 35245: the same point as the port's stop (the port about 767 frames
  earlier, as at AC), so real play reaches `$F764` and, a little later, `$F95D`. (`$82:F4B5`'s
  table, from the ROM: `$F48F`, `$F5C8`, `$F655`, `$F764`, `$F48F`, `$F95D`.) Asked: convert the
  handlers `$F764` and `$F95D` (and `$F5C8`, if cheap, since it sits in the same table).
- **AC — DONE in decomp `83bd0bb` (player 2's apply side of the by-place handler, `$82:F65D`, and
  mode1_road_shift_apply2 `$F95D` as that side's call; race1 runs on to request AD).**
  **AC. The title's mode 1 demo stops at `$82:F65D` (player 2's road shift by place, the apply's
  side, `$02D9` bit 6 set)** (2026-11-29, decomp `d6beefc`). race1.txt (offset 150, no firmware),
  after request AB: mode 1 now runs past the negative curve to port frame 31786, where the second
  road shift's by-place handler (`$F655`, `$0313` = 4) traps: "the apply's side (incbin)". The
  port arrives with `$02D9` = `$017E` (bit 6 set; `$01D9` = 0, `$1E68` = 0). On the bench with
  the firmware the same handler first runs at step 32551 with `$02D9` = `$0180` (bit 6 clear),
  so the bench passes. With `--race-refreshes 3` the port stops at the same address at frame
  31622: which side is taken depends on the race's pacing (the port runs the race at 2 refreshes
  a step; the console took 2 or 3), so a console can reach it too. Asked: convert the `$82:F65D`
  side. `$82:F7A8` (a negative row flag in player 2's settle) is also still a trap per the decomp;
  the port has not reached it.
- **AB — DONE in decomp `d6beefc` (the negative curve `$82:E7D4`, player 2's road shift by place
  `$82:F655`, the row list's further pairs `$82:E6DB`; race1 now runs on to request AC).**
  **AB. The title's mode 1 demo stops at `$82:E7D4` (a negative curve inside a segment, view 2's
  road rows)** (2026-11-29, decomp `5a81f9b`). race1.txt (offset 150, no firmware): after the race,
  the title's VS demo, then its mode 1 demo, which now runs in C until port frame 31722, where
  mode1_road_rows_view2 traps: "a negative curve (its edges by the sign)". So real play (the
  title's own demo) reaches it. Asked: convert `$82:E7D4`.


- **AA — DONE in decomp `91f7745` (mode1_frame_rest_at sets `$0233` = `$3C` when player 1 is not done, from the ROM's bytes; two_race.txt now runs in the port past the race's end; the port's own stop there, player 2's ticker half, was then drawn and verified, and the movie runs to its end, 21000, with no stop).** **AA. A two-player race over with player 1 not done (`$82:8CD4`, never run)** (2026-11-29,
  decomp `2f71089`, "two-race-7": the race to its end, pause, results). The longer
  `two_race.txt` (21000 steps; offset 150, the port's pacing) runs in the port to frame 19086
  and stops there: with the port's presses about 20 frames off the bench's, the recorded
  autopilot leaves player 1 unfinished when the race ends. A normal two-player outcome. Asked:
  convert `$82:8CD4`.

- **Z — DONE in decomp `f8256cd` (two_race.txt now runs in the port to frame 15800 with no stop; nothing of mode 1 drawn) ("two-race-6": shake_step2 on player 2's words and mode1_view2_sprites' shadow car; the bench's own run reaches it too; `$82:F41D`/`$82:F42F`, `$82:B03F`/`$82:B04C`, `$82:E85D` trap only on particular values, not reached on two_race; the decomp checked them with fuzz).** **Z. The two-player race in the port stops at `$82:9069` ("mode 1's second shake", never run)**
  (2026-11-29, decomp `1b9e6aa`). With `two_race.txt` (offset 150, the port's pacing, no
  firmware) the two-player race starts at about port frame 10700 and runs to 12001, then stops
  there. The port's presses come about 20 frames off the bench's (the pictures' lag is about 170
  against the offset 150), so from step 11000 the recorded autopilot drives a race already apart
  from the bench's: a path the decomp's run never took. Asked: convert `$82:9069`.

- **Y — DONE in decomp `20a8d34` (champ_menu makes a measured fraction of passes per frame
  per task, 162/53 for task 1 and 104/31 for task 2, in the C with no hook; within 2 passes of the
  original, checked by tools/menu_passes_check.py). The championship menu's loop without a wait:
  one pass a frame in the C, about three in the original** (2026-11-29; port movie `notes/movies/two_probe.txt`, 2 PLAYERS, offset 150;
  decomp `38186d4`). After S the two-player menus match the bench except two things, both from
  `champ_menu` (`$80:C2BB`-`$80:C318`, "here one pass a frame"):
  - the cursor's colour (`champ_menu_draw`, CGRAM words `$91`/`$92` from `$81:BE1A`/`$81:BE3A`
    by D+`$1F`) pulses about three times slower, and both halves pulse in step;
  - the cursor's slide between rows takes longer (port 4310 still between NAME and CONTROL,
    the bench already on CONTROL).

  Measured on the bench (bench_wram over steps 3516..3640, D+`$1E` grows `$20` per pass):
  task 1 runs 6 passes per 2 frames 55 times and 7 passes 7 times; task 2 runs 6 passes 18
  times and 7 passes 44 times. The port's memory: `$20` per frame for both tasks. The drawing
  takes each half's colours as its interrupt sends them (`champ_screen.c`), so nothing in the
  port can change this. Could the C model the original's passes per frame per task (a measured
  count or pattern), as the one-pass choice already models it?

- **D (request 7) — DONE in decomp `506cc7d` (ticker, shop, championship as two tasks), adopted.** The two-task kernel's tails in C:** `nmi_menu_frame` (`$80:B97B`) and
  `irq_menu_frame` (`$80:BC9B`) stop at their stack switches (`$80:BC54`/`$80:BDC1`) and the
  callbacks `JSR ($01EC)`/`($02EC)`. Championship, shop and ticker cannot run. A C-level way
  to run task 1's frame then task 2's frame (the tasks share no WRAM, per the decomp's notes),
  or guidance on how the decomp wants it composed.
- **E (request 8) — DONE in decomp `92d4d5a`, adopted by the port. NMI target `$80:FC14` (results screen) as `nmi_target_80FC14()`:** the port
  carries a marked three-line hand translation, unverified, until then.
- **F (request 2) — DONE in decomp `92d4d5a`, adopted by the port. `tg3000_unported` should call a platform hook first** (e.g.
  `void platform_unported(const char* what);`), so a player sees what was hit (24 traps today).
- **G (request 5) — DONE in decomp `9bc4a9a` (bench `--voice-report`: every S-DSP write per voice).** A bench report of the sound driver's output per voice** (per tick: key on/off,
  sample, pitch, volume, envelope settings), the reference for the port's native sequencer.
- **H (request 9) — DONE in decomp `436b6d7`/`d92e6e6` (the C keeps its own copies; both calls left platform.h), adopted. Earlier: measured in decomp `0cbbece` (values are the game's own); the port still needs the C to keep WRAM shadows instead (a VRAM strip copy or a register shadow in the port would break the rule). Chip state read back:** `video_read_vram_word` (`vs_hud_draw`) and
  `dma_hdma_get_table` (`irq_vs_split`) need state a non-emulating port does not keep. If
  possible, have the C keep its own WRAM copy of what it reads back, or name the value.

- **K — DONE in decomp `148a49d` (`video_note_hud_run`, `HUD_RUN_METER`; the port defines it, not used yet). Name the pre-race meter's words** (`draw_meter`, `hud.c`): before its 10
  `video_write_vram_word` calls, a note like `video_note_vs_panels`, e.g.
  `video_note_meter(vram_word, value)` or the words' WRAM source, so the port stops recognising
  them by call pattern (recorded as a bend in DECISIONS, pre-race screen).

- **L — ANSWERED by the decomp (2026-11-26): only the 65816's time slices (the decompression spans ~10 slices per task; task 1's share is shortened by the NMI's DMA); no head start, no new contract rule. The port leaves the 1 frame.** Question (not a change request): the championship tasks' phase after the load**
  (2026-11-26; DECISIONS, "The championship's halves, each as its interrupt sends it"). During
  the championship's load (`champ_task`: five `queue_unpacked_upload`, then `champ_slot_wait`),
  the first four uploads come out at the same bench steps for both tasks (3315, 3316, 3321,
  3323, `autopilot_60k.txt`), but task 2 queues the `$98:8000` one at step 3334 and task 1 at
  3335, so after the load task 2 runs one `$0024` ahead of task 1 for the whole opening (fade,
  bar, slide). The port's tasks run in step under the agreed order, so its bottom half is one
  frame behind the original's. Is this only the 65816's time slices (task 1's share of the frame
  shortened by the NMI's work), or does the original give task 2 a head start somewhere (the IRQ
  trampoline at `$0005`, the first `nmi_menu_frame`, `split_screen_setup`) that the
  `platform_task_split` contract should state?

- **M — DONE in decomp `6232a19` (`race_bg_mode` in `race_frame.h`, a C variable; not used by the port yet). The race NMI's BG mode as game state** (2026-11-26). `race_bands_start` (in
  `nmi_race_full`, and `vs_bands_start`) writes BG mode `$09` or `$29` straight to the register,
  chosen from the first band line (`$0486` + `$00BE`, `$002E`); nothing in WRAM records the
  choice. A WRAM copy (or a named note) would let the race's drawing read it instead of
  re-deriving the game's test.
  **Measured (2026-11-27, `notes/probe/RACE.md`):** `$09` at all three race anchors (bench steps
  8171, 8271, 8624); `$29` only at the loop's frames 0-1, under forced blank.
  **Since the sky and HUD are drawn (2026-11-28):** `$09` and `$29` differ only in BG2's tile size
  (bit 5); BG2 is a hidden copy of BG1 above the first band only with 8x8 tiles. Over three whole
  races in the port (`autopilot_60k.txt`, no pads at 2 and 3 refreshes a step) the first band line
  of every lit picture lay within 109-188 (never 0 or 220 and lower, where `$29` is written); the
  port stops outside that range. **Since the road is drawn (2026-11-28):** from the first band
  down the BG mode comes from the band's stream (`$047E`/`$0480` by `$00B4`, WRAM: `$39` at every
  wait of the race), so the road needs nothing more; M only concerns the rows above the first band,
  where BG1 has 8x8 tiles in both `$09` and `$29` and BG2 stays a hidden copy under the guard.
  Still wanted, low priority (it would replace the guard).

- **N — CONFIRMED by the decomp (2026-11-27): mode 1 runs with the firmware DSP-4 (its coverage map came from the bench's own chip, whose answers take another path); likely a demo race mode (bit 13 of `$03DC`); being ported.** The race wrapper's mode 1 runs in `autopilot_60k.txt` (observation, 2026-11-26; firmware
  bench). `race_wrapper` is entered with `$03DC & 3` = 1 (`$03DC` = `$2001`, `$047C` bit 15) at
  step 44736 (track `$14`, wrapper tail at 52506) and step 57099 (track `$13`). The C has
  `tg3000_unported("$82:89B5 ...")` there ("never ran"). Inferred from `$03DC` at the wrapper's
  entry (`race_wrapper_head` does not write it); `$82:89B5` itself was not hooked. The port's
  whole-game run would stop there. **Checked at the switch (2026-11-27):** WRAM dumped at the
  mode call `$82:83B8` on every wrapper entry (firmware bench, `autopilot_60k.txt`): `$03DC & 3`
  = 1 (`$03DC` = `$2001`, `$047C` = `$FF00`) at 44736 (track `$14`) and 57099 (track `$13`), so
  `$82:89B5` runs there; mode 0 at 7903/23259/33079, mode 2 at 20362/39876.

- **O — ANSWERED by the port (2026-11-27): not a C issue.** On the firmware bench `$045F` = `$01`
  at `race_track_build` (`$82:856D`, step 8093) and `$FF` at `race_track_start` (`$82:85D6`,
  8110), with 18 race NMIs (`nmi_race_tail` → `sound_frame` → `sound_send_message`, which writes
  `$FF` after each message) in between: a message sent during the console's load frames. The
  port has no frame inside `race_track_build`, so the same message goes out at
  `race_track_start_head`'s frame wait (port frame 87, `$FF` from 88). Nothing to change.
  **Question: `$045F` after the race's load** (2026-11-26). From the same wrapper memory, the
  port's WRAM at `race_track_start` equals the bench's except pads/counters and, on track 0,
  `$045F` (port `$01` as `race_sound` writes it, bench `$FF`). Is `$FF` written by something on
  the console side (the sound handshake) that the C leaves to the platform?

- **Q — DONE in decomp `6c6bd22` (`shop_item_screen` returns when down/up leave), adopted; test `game_shop_leave_runs`. Was: CONFIRMED (2026-11-27): the fix (`if (shop_item_down(dp)) return;`, the same for up) comes as its next unit; `shop_buy_dispatch` has no leave path (every buy handler checked). Leaving a shop item screen does not return in the C** (2026-11-27; port movies
  `notes/movies/shop_buy_*.txt`, DECISIONS "Closing the unmeasured stops"). Observed: the bench
  goes back to the list after Down on an item, the port never does. Inferred from the C (not
  traced): `shop_item_screen`
  (`$80:8EB4`) loops for good and drops `shop_item_up`/`shop_item_down`'s result; their leave
  (`shop_item_leave`, "the original drops its return address and returns from its caller")
  returns true, but nothing ends the loop. In the port, Down at row 0 (or Up/Right at the last
  row) blanks the panel, `shop_panel_clear` waits, and the item screen stays on (every frame the
  loop's `shop_item_frame_tail` queues the panel again, so the wait ends and the loop goes on);
  the original goes back to the list (bench: `$014A` = `$E800`, the list slides in). Ordinary play
  cannot leave an item for the list in the port, so the movies see one item each. Please end
  `shop_item_screen` when the leave runs (as the original's stack drop does).

- **R — DONE in decomp `fb43adc` (list 9: `shop_item_view_k`, verified by fuzz; list 10's `$B048` a trap, its list never opens). The item views of lists 9 and 10 are missing** (2026-11-27). `shop_item_dispatch_view`
  has no case for `$80:AFE1` (list 9, Infra-Red) and `$80:B048` (list 10, 'P'), the words the
  table `$81:A897` holds for them (`default: break`, commented "no other view for lists 0-8").
  List 9 opens in ordinary play (difficulty variant 2, from track `$2A` on: `result_tally`), and
  its item screen in the port then has no picture objects, no price, no view state (port 9200
  against bench 9358 in `shop_buy_infrared.txt`: D+`$3E`/`$40`, the sprite table differ; 1,180
  pixels in the picture area). The port draws what the C leaves, so list 9 is out of reach until
  `$80:AFE1` is in C; list 10 never opens (its count stays 0 in every variant).

- **S — DONE in decomp `99dd5a6` (the cause was in the C: sprite_text and sprite_text_centered wrote task 1's direct page; now sprite_text_at and sprite_text_centered_at take the caller's; two_probe.txt is the decomp's check movie two_players.txt). The two-player championship's menu: task 2's state differs from the original**
  (2026-11-27; port movie `notes/movies/two_probe.txt`: 2 PLAYERS, offset 150). The opening
  matches (port 3248..3332, both halves); from port 3338 / bench ~3514 the menus' text differs.
  At port 3350 against bench 3526: task 2's sprite table holds NAME's four letters at the
  bench's places with drawings `$A6 $99 $A5 $9D` and attribute 0 where the bench has `$127 $11A
  $126 $11E`, attribute 3 (palette 1, the drawings' ninth bit); task 2's D+`$14`/`$16` are
  `$0100`/`$0000` (bench `$7FF0`/`$B5A0`); D+`$1E` (`$01A0`/`$06C0`) and `$0270`-`$0278` differ
  too. One-player runs never drew task 2's menu text. Is a path of player 2's menu reading or
  writing task 1's direct page (or a fixed `$01xx`)?

- **V — DONE in decomp `1ad12bb` (`nmi_race_wrapper`), adopted: the port dispatches it.** **V. The race wrapper's NMI `$83:8623` in C** (2026-11-28; DECISIONS, "After the race: the
  whole-game movies' next stops"). `race_wrapper_head` points the NMI at `$83:8623`; `race_load`
  replaces it before any wait, but the VS race's load waits under it (`vs_race_load` to
  `vs_race_start`: 97 frames on the firmware bench, `race1.txt` steps 19472..19569). It is only
  in `asm/bank_03.asm` (`sound_frame`, `pads_read`, `$0024`++, `$00BA`++, no `$0008`
  dispatch). `race1.txt` and `autopilot_60k.txt` reach it after their first race, where the
  title's demo is a VS race (`$03DC` = `$2002`; bench steps 19472 and 20362); `explore_buy.txt`
  goes to a championship instead. The port stops there by name (port frame 19137 of `race1`;
  20093 of `autopilot_60k` run as the console ran its race). Please give it a C function (e.g.
  `nmi_race_wrapper()`), as `nmi_race_tail` is.

- **W — DONE in decomp `156c0e0` (`vs_race_frame_body` returns, `vs_race_end`; traced: the idle demo's race runs out, no button).** **W. The VS race loop's way out** (2026-11-28). `race_mode_vs` loops for good and
  `vs_race_frame_body` traps at `$82:9642` ("the VS race loop's way out"); the demo's end on a
  button in `vs_race_frame_tail` is marked never run. **Observed** (firmware bench,
  `autopilot_60k.txt`, WRAM per step): its VS demo race (`race_wrapper` at step 20362, the VS
  NMI `$9777` from 20454) is left at 20465 (NMI target back to `$8934`, then `$03DC` = `$0002`
  at 20466) and the title (`$FC5F`) is back at 20491; the autopilot holds buttons there.
  **Inferred** (not hooked): the demo's end on a button and `$82:9642` run there. Needed after
  V and A's VS part for any VS demo that ends, and for the VS game's race end.

## Low (enhancements)

- **I (request 3) — DONE in decomp `d0eaf01` (`video_note_source`), adopted (ignored for now; content recognition kept).** Name the ROM source of decompressed uploads (e.g.
  `video_note_source(rom_bus, vram_word)`, ignored by the bench's comparison).
- **J (request 6) — DONE in decomp `f22a687` (`video_note_vs_panels`), adopted: the port builds the VS panels from the 14 rows the game names; the write-pattern capture is gone.** Hand over the VS panels' arrangement by name (`vs_graphics_load` writes it
  word by word today; the port recognises the write pattern).

- **P — WITHDRAWN (2026-11-28): the test entry that needed it went with the DSP-4 tape.** The one-player race loop as its own function (2026-11-27). The port's test entry
  `--screen race_loop` (DSP-4 tape, tests only; DECISIONS, "The DSP-4 tape (tests only)") starts at
  the loop's first head and retypes `race_mode_one`'s four-line loop and `race_end` in `frame.c`.
  A named `race_mode_one_loop()` (the `do { head; wait; body } while (!rest); race_end();` part)
  called by `race_mode_one` would let the port call the game's own code there.

- **T — DONE in decomp `148a49d` (`video_note_hud_run`, `HUD_RUN_*`; the port defines it, not used yet: the bend below stays until the HUD is moved onto it). Name the race HUD's words** (2026-11-27; **in use as a bend since 2026-11-28**: the port
  takes a run of exactly 52 words confirmed by the strip upload after it, and the markers' run of
  4 `$0157`, placed by `race_hud_draw`'s fixed order; DECISIONS, "The race's sky and HUD drawn"). The HUD (BG3) is redrawn only by the race's
  non-taking NMIs: `race_hud_draw` writes 52 words a HUD NMI, and `hud_markers_put` writes its
  own, through `video_write_vram_word` with no WRAM home. WRAM runs ahead of the picture (at
  bench step 8624 the clock in WRAM reads 1"32, the picture 1"27). A note per run, like
  `video_note_vs_panels` (e.g. `video_note_race_hud(index, value)`, or the words' WRAM source),
  would let the port draw them by name instead of capturing the 52-word run by call pattern (a
  bend, as for the pre-race meter, request K).

- **U — NOT NEEDED BY THE PORT (2026-11-28): the port runs no loop body between a step's NMIs, so
  at its draw point `$1E46`/`$1E48` always name the table the last `dma_hdma_set_table` call gave
  (checked with a logging build over three whole races; they differ only before the race's first
  take, in forced blank). The port reads WRAM. Kept for the record:** The race's scroll table in effect as game state (2026-11-27). At non-taking refreshes
  WRAM `$1E46`/`$1E48` already name the next BG1/BG2 scroll table (7 of 7 frames tested), while
  the picture still shows the one the last `dma_hdma_set_table` call gave. A WRAM copy of the
  table in effect (or a named note) would spare the port a shadow of that call's argument
  (decision H: no register shadows in the port).
