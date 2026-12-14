/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Save states (docs/DECISIONS.md, "Save states (in-session)"), Windows (PE, GNU ld): the game-state
   modules' globals gathered in two sections of their own, which a save copies and a load writes
   back. The saved modules: the decomp's library, port/screens, port/sound, port/video (not the
   picture filters), and of port/platform frame.c, sound_sets.c, video_events.c, bonus_helper.c,
   bonus_mod.c, whiteout_mod.c, very_hard_mod.c, very_hard_rivals.c, very_hard_shop.c, auto_drive.c (the tests' driver), cheats.c (the shop unlock's kept counts), ignored.c. Everything else (SDL, Dear ImGui, the C library, the menu, the settings, the input,
   the debug report, main.c, savestate.c) is not saved. Keep savestate_elf.ld the same. Added to
   the default script (INSERT): its own statements take these input sections first. */
SECTIONS
{
  .tgdata BLOCK(__section_alignment__) :
  {
    __tg3000_state_data_start = .;
    *libtg3000_logic.a:*(.data)
    *tg3000.dir/port/screens/*(.data)
    *tg3000.dir/port/sound/*(.data)
    *tg3000.dir/port/video/assets.c.o*(.data)
    *tg3000.dir/port/video/convert.c.o*(.data)
    *tg3000.dir/port/video/palette.c.o*(.data)
    *tg3000.dir/port/platform/frame.c.o*(.data)
    *tg3000.dir/port/platform/sound_sets.c.o*(.data)
    *tg3000.dir/port/platform/video_events.c.o*(.data)
    *tg3000.dir/port/platform/bonus_helper.c.o*(.data)
    *tg3000.dir/port/platform/bonus_mod.c.o*(.data)
    *tg3000.dir/port/platform/whiteout_mod.c.o*(.data)
    *tg3000.dir/port/platform/very_hard_mod.c.o*(.data)
    *tg3000.dir/port/platform/very_hard_rivals.c.o*(.data)
    *tg3000.dir/port/platform/very_hard_shop.c.o*(.data)
    *tg3000.dir/port/platform/auto_drive.c.o*(.data)
    *tg3000.dir/port/platform/cheats.c.o*(.data)
    *tg3000.dir/port/platform/ignored.c.o*(.data)
    __tg3000_state_data_end = .;
  }
  .tgbss BLOCK(__section_alignment__) :
  {
    __tg3000_state_bss_start = .;
    *libtg3000_logic.a:*(.bss COMMON)
    *tg3000.dir/port/screens/*(.bss COMMON)
    *tg3000.dir/port/sound/*(.bss COMMON)
    *tg3000.dir/port/video/assets.c.o*(.bss COMMON)
    *tg3000.dir/port/video/convert.c.o*(.bss COMMON)
    *tg3000.dir/port/video/palette.c.o*(.bss COMMON)
    *tg3000.dir/port/platform/frame.c.o*(.bss COMMON)
    *tg3000.dir/port/platform/sound_sets.c.o*(.bss COMMON)
    *tg3000.dir/port/platform/video_events.c.o*(.bss COMMON)
    *tg3000.dir/port/platform/bonus_helper.c.o*(.bss COMMON)
    *tg3000.dir/port/platform/bonus_mod.c.o*(.bss COMMON)
    *tg3000.dir/port/platform/whiteout_mod.c.o*(.bss COMMON)
    *tg3000.dir/port/platform/very_hard_mod.c.o*(.bss COMMON)
    *tg3000.dir/port/platform/very_hard_rivals.c.o*(.bss COMMON)
    *tg3000.dir/port/platform/very_hard_shop.c.o*(.bss COMMON)
    *tg3000.dir/port/platform/auto_drive.c.o*(.bss COMMON)
    *tg3000.dir/port/platform/cheats.c.o*(.bss COMMON)
    *tg3000.dir/port/platform/ignored.c.o*(.bss COMMON)
    __tg3000_state_bss_end = .;
  }
}
INSERT AFTER .data;
