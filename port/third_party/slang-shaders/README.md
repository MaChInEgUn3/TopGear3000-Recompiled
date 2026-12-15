# RetroArch slang shader presets

A small set of CRT presets from [libretro/slang-shaders](https://github.com/libretro/slang-shaders),
shipped with the game so that the picture filter works out of the box: the build copies this
folder to `shaders/` next to the program, and the menu's *RetroArch preset...* file dialog opens
there.

- **Upstream:** https://github.com/libretro/slang-shaders
- **Upstream commit:** `3f4b8a3570d77de3f954effe053f62e855350885` ("Optimize Pixel AA, Blur Fill and
  Average Fill (#990)"), the only commit of the sparse copy this was taken from.
- **Layout kept:** the presets sit at `crt/*.slangp` as upstream, so their relative paths
  (`shaders/...`, the LUT textures) still work.
- **Files unchanged:** every file is a byte-for-byte copy (checked with `cmp`); the presets were
  not edited, and each pass, `#include` and texture a preset names was followed and copied.

The presets are loaded through librashader (see `port/third_party/librashader/` and
`port/video/slang_present.c`); `THIRD_PARTY_LICENSES.md` lists this folder too.

## Presets, files and licences

The licence and author are as written in each file's own header. A `.slangp` carries no licence
of its own: it names the passes and textures below.

| Preset | Files it needs | Licence and author (from the headers) |
|---|---|---|
| `crt/crt-geom.slangp` | `crt/shaders/crt-geom.slang` | GPL-2.0-or-later: "Copyright (C) 2010-2012 cgwg, Themaister and DOLLS" |
| `crt/crt-lottes.slangp` | `crt/shaders/crt-lottes.slang` | Public domain: "PUBLIC DOMAIN CRT STYLED SCAN-LINE SHADER by Timothy Lottes" |
| `crt/crt-easymode.slangp` | `crt/shaders/crt-easymode.slang` | GPL: "CRT Shader by EasyMode, License: GPL" |
| `crt/crt-aperture.slangp` | `crt/shaders/crt-aperture.slang` | GPL: "CRT Shader by EasyMode, License: GPL" |
| `crt/crt-pi.slangp` | `crt/shaders/crt-pi.slang` | GPL-2.0-or-later: "Copyright (C) 2015-2016 davej" |
| `crt/crt-hyllian.slangp` | `crt/shaders/hyllian/crt-hyllian-base.slang`, `crt/shaders/hyllian/support/multiLUT-linear-fast.slang`, `crt/shaders/hyllian/support/glow/threshold.slang`, `crt/shaders/hyllian/support/glow/blur_horiz.slang`, `crt/shaders/hyllian/support/glow/blur-glow-mask-geom.slang`, `crt/shaders/hyllian/support/LUT/Sony_Wega_29FA310_no_gamma.png`, `crt/shaders/hyllian/support/LUT/Sony_Wega_29FA310_no_gamma-v2.png` | MIT: "Copyright (C) 2011-2024 Hyllian" (`crt-hyllian-base.slang`). The support passes, the LUT shader and the LUT pictures carry no header of their own: Hyllian's own files under his licence, as upstream ships them |
| `crt/zfast-crt.slangp` | `crt/shaders/zfast_crt/zfast_crt_finemask.slang`, `crt/shaders/zfast_crt/zfast_crt_impl.inc` | GPL-2.0-or-later: "Copyright (C) 2017 Greg Hogan (SoltanGris42)" (`zfast_crt_impl.inc`, which `zfast_crt_finemask.slang` includes) |

## Left out

`crt-royale` (tried earlier, `docs/DECISIONS.md`) is not here: its preset names a file that is
not in the collection. Nothing else was left out for a licence reason: every file of the seven
presets above has a free licence header (GPL, MIT or public domain), or ships under one (the
Hyllian support files).
