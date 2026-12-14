/* SPDX-License-Identifier: GPL-3.0-or-later */

/* Very Hard (port/platform/very_hard_mod.h): a rival's nitro seen. The game draws a nitro's fire only
   behind a player's car (player_car_sprites: a sprite list of its own, $86:C8B2, before the car's, and
   its tiles sent each picture, $1F24). Here a rival that burns one gets the same fire from the same
   lists, put into the race's sprite stream where the game draws that rival (race_tap.c calls). */

#ifndef PORT_SCREENS_RIVAL_FLAME_H
#define PORT_SCREENS_RIVAL_FLAME_H

#include <stdint.h>

void rival_flame_begin(const uint16_t pre[7]);  /* a view's stream starts */
void rival_flame_car(const uint16_t head[9]);   /* before a car's header is sent */
void rival_flame_end(void);                     /* the stream's end */

#endif
