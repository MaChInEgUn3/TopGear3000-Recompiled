// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef TG3000_AUTO_DRIVE_H
#define TG3000_AUTO_DRIVE_H

/* Developers only (--auto-drive FRAME): a driver for player 1's car, so that a race can be measured
   with any parts and on any track without a person (docs/proposals/very-hard.md, the balance). It
   presses controller 1's buttons and nothing else: full throttle, left and right towards a free line
   of the road, the nitro on request. It reads the game's memory and writes none of it. From FRAME on
   it has the controller: a movie brings the game to the race. */

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

void auto_drive_start(unsigned long frame, bool nitro);
/* Once a refresh, before the game reads the controllers. */
void auto_drive_frame(unsigned long frame);

#ifdef __cplusplus
}
#endif

#endif
