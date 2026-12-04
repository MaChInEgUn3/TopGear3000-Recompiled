// SPDX-License-Identifier: GPL-3.0-or-later

/* fopen for a UTF-8 path (SDL's file dialog and base path are UTF-8). On Windows the C library's
   fopen takes the ANSI code page, so a folder such as "Área de Trabalho" would not open: there
   the path goes through UTF-16 (_wfopen). Elsewhere it is fopen. */

#ifndef TG3000_FILE_UTF8_H
#define TG3000_FILE_UTF8_H

#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

FILE* fopen_utf8(const char* path, const char* mode);

#ifdef __cplusplus
}
#endif

#endif
