// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef TG3000_CONSOLE_H
#define TG3000_CONSOLE_H

/* Windows: the program is a window program, so starting it opens no console window. Run from a
   terminal it still writes there: call first in main. Output already sent somewhere (a file, a
   pipe: the tests) is left alone. Elsewhere it does nothing. */
void console_attach(void);

#endif
