/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Save states (docs/DECISIONS.md, "Save states (in-session)"), Linux (ELF, GNU ld): as
   savestate_pe.ld, the same modules (keep the two the same). The data with pointers of a
   position-independent build is in .data.rel / .data.rel.local; the read-only kinds
   (.data.rel.ro*) are left where they are. Added to the default script (INSERT). */
SECTIONS
{
  .tgdata :
  {
    __tg3000_state_data_start = .;
    *libtg3000_logic.a:*(.data .data.rel .data.rel.local)
    *tg3000.dir/port/screens/*(.data .data.rel .data.rel.local)
    *tg3000.dir/port/sound/*(.data .data.rel .data.rel.local)
    *tg3000.dir/port/video/assets.c.o*(.data .data.rel .data.rel.local)
    *tg3000.dir/port/video/convert.c.o*(.data .data.rel .data.rel.local)
    *tg3000.dir/port/video/palette.c.o*(.data .data.rel .data.rel.local)
    *tg3000.dir/port/platform/frame.c.o*(.data .data.rel .data.rel.local)
    *tg3000.dir/port/platform/sound_sets.c.o*(.data .data.rel .data.rel.local)
    *tg3000.dir/port/platform/video_events.c.o*(.data .data.rel .data.rel.local)
    *tg3000.dir/port/platform/bonus_helper.c.o*(.data .data.rel .data.rel.local)
    *tg3000.dir/port/platform/bonus_mod.c.o*(.data .data.rel .data.rel.local)
    *tg3000.dir/port/platform/whiteout_mod.c.o*(.data .data.rel .data.rel.local)
    *tg3000.dir/port/platform/very_hard_mod.c.o*(.data .data.rel .data.rel.local)
    *tg3000.dir/port/platform/very_hard_rivals.c.o*(.data .data.rel .data.rel.local)
    *tg3000.dir/port/platform/very_hard_shop.c.o*(.data .data.rel .data.rel.local)
    *tg3000.dir/port/platform/auto_drive.c.o*(.data .data.rel .data.rel.local)
    *tg3000.dir/port/platform/cheats.c.o*(.data .data.rel .data.rel.local)
    *tg3000.dir/port/platform/ignored.c.o*(.data .data.rel .data.rel.local)
    __tg3000_state_data_end = .;
  }
}
INSERT AFTER .data;
SECTIONS
{
  .tgbss :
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
INSERT AFTER .bss;
