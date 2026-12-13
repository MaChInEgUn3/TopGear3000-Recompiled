// SPDX-License-Identifier: GPL-3.0-or-later
#include "console.h"

#ifdef _WIN32
#include <io.h>
#include <stdbool.h>
#include <stdio.h>
#include <windows.h>

static bool goes_somewhere(FILE* f) {
    const int fd = _fileno(f);
    return fd >= 0 && _get_osfhandle(fd) != -1 && GetFileType((HANDLE)_get_osfhandle(fd)) != FILE_TYPE_UNKNOWN;
}

void console_attach(void) {
    const bool out = goes_somewhere(stdout), err = goes_somewhere(stderr);
    if ((out && err) || !AttachConsole(ATTACH_PARENT_PROCESS)) {
        return;  /* both already go somewhere, or there is no terminal (a double click) */
    }
    if (!out && freopen("CONOUT$", "w", stdout) != NULL) {
        setvbuf(stdout, NULL, _IONBF, 0);
    }
    if (!err && freopen("CONOUT$", "w", stderr) != NULL) {
        setvbuf(stderr, NULL, _IONBF, 0);
    }
}
#else
void console_attach(void) {}
#endif
