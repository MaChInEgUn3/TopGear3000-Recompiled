// SPDX-License-Identifier: GPL-3.0-or-later

/* fopen for a UTF-8 path: see file_utf8.h. */

#include "file_utf8.h"

#ifdef _WIN32
#include <stdlib.h>
#include <windows.h>

FILE* fopen_utf8(const char* path, const char* mode) {
    wchar_t wpath[1024];
    wchar_t wmode[16];
    if (MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, (int)(sizeof wpath / sizeof wpath[0])) == 0
        || MultiByteToWideChar(CP_UTF8, 0, mode, -1, wmode, (int)(sizeof wmode / sizeof wmode[0])) == 0) {
        return fopen(path, mode);  /* not valid UTF-8 (or too long): the C library's own reading */
    }
    return _wfopen(wpath, wmode);
}
#else
FILE* fopen_utf8(const char* path, const char* mode) { return fopen(path, mode); }
#endif
