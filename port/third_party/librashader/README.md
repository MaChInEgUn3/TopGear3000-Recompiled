# librashader C headers

`librashader.h` and `librashader_ld.h` are the C headers of [librashader](https://github.com/SnowflakePowered/librashader),
version 0.12.0 (API version 5, ABI version 2), copied unchanged from its release.

- Licence: MIT (the headers; each file keeps its notice). librashader itself is MPL-2.0 or
  GPL-3.0; the library is loaded at run time and is not distributed with this program.
- `librashader_ld.h` loads the library at run time (`librashader.dll` on Windows,
  `librashader.so` on Linux) and needs `LIBRA_RUNTIME_OPENGL` defined to have the OpenGL functions;
  the port defines it before including the header (`port/video/slang_present.c`).
