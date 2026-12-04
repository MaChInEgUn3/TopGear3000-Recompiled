// SPDX-License-Identifier: GPL-3.0-or-later

/* A crash's last words: see crash.c. */

#ifndef TG3000_CRASH_H
#define TG3000_CRASH_H

#ifdef __cplusplus
extern "C" {
#endif

/* Once, at the start: a fault then prints a FATAL line (frame, fault, program offset). */
void crash_handler_install(void);

#ifdef __cplusplus
}
#endif

#endif
