# Planning: the Japanese and European releases (not started)

The decomp (jp-2, from the DSP-4 decomp session, 2026-12-04; static evidence from its USA->JP/EU
maps, the difftests come later) will run the three releases from one build by a run-time table:
`tg3000_rom(us)` maps a USA ROM address to the loaded release's, `tg3000_rom16()`, `tg3000_rom_us()`,
`tg3000_rom_range_same(us, size)` (the USA bytes sit unchanged in the loaded release), the pieces
`g_rom_pieces` (`{from, to, delta, same}`, NULL = USA), from `map/jp_map.txt` / `map/eu_map.txt`
(with an FNV-1a check of the other ROM). New decomp file `src/release.c`.

**What the port will need** (when the decomp commits jp-2 and the pin is bumped):
- `port/rom.c`: accept the JP and EU SHA-1s (today USA only).
- The port's own ROM reads through `tg3000_rom`/`tg3000_rom16`: the secret-bonus helper's tables
  (`$84:A2DB`, `$84:A2B3`) and the star-code immediates (`$8A:C363`, `$8A:C36F`); the codes table
  (`$8A:CDAB`, handlers `$8A:BD9D`-`$8A:C01D`); `port/video/assets.c`'s captured ROM sources
  (check each with `tg3000_rom_range_same`).
- The port's screens that mirror routines changed in a release (below).

**Changed routines (instructions with no USA counterpart)**
- JP: champ_menu_ready, intro_screen, menu_bg_gfx_load, menu_password_back, nmi_race_wrapper,
  password_entry_check, password_entry_found, results_screen, shop_screen_list_setup,
  text_centred_line, text_screen_init, text_type_step, vs_car_title, vs_graphics_load,
  wait_one_frame; in pieces: money_skip_bonus, ticker_draw.
- EU: oam_finish_near, title_card_show, title_card_text; in pieces: menu_bar_draw, money_skip_bonus.

**Same code, a different number**
- JP: text_type_step (`$80:B5BB/B5D3/B5EF/B606` adc #$4C/#$31C -> #0; `$80:B693` ora #$2800 -> #$2C00;
  `$80:B7B5` #1 -> #2), menu_controls_sprites (`$80:CDE8`.. five lda #$xxAE -> #$xxBE),
  ticker_screen_show (`$80:E6FF/E713` ldy #$18D/#$19F -> #$14E/#$160), ticker_draw (`$80:ED10` cpx
  #$33 -> #$35), text_centred_line (`$82:B1E8` #$27 -> #$28), player_car_frame (`$83:F562`: the boost
  pad's DSP-4 multiplier #$2000 -> #$3000, 50% stronger), menu_bg_gfx_load (`$8A:B994/B9BF`),
  text_screen_init (`$8A:C1E0` #$1000 -> #$2000).
- EU: `$80:C451` adc #$2100 -> #$0B00 (menu_bar_draw), `$8A:C0F6`..`C113` (title card positions).

Secret bonus B is never set in any of the three (docs/DECISIONS.md, "The CARS bonus").
