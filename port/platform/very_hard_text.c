// SPDX-License-Identifier: GPL-3.0-or-later

/* See very_hard_text.h. Not a saved module (savestate_pe.ld, savestate_elf.ld): it keeps nothing
   between refreshes. */

#include "very_hard_text.h"

#include <stddef.h>

#include "very_hard_mod.h"
#include "tg3000.h"

/* The cartridge's shop texts for list 10, the unfinished item, as "Fuel pump" in Very Hard: each
   field's bus address, its length and the new text, exactly as long as the field (a trailing space is
   the cartridge's own layout). Only letters are replaced: the $80 line ends, the $84 waits and the
   $00 ends beside them are never touched. */
typedef struct {
    uint32_t at;
    uint16_t len;
    const char* text;
} VhText;

static const VhText k_text[] = {
    /* the shop's list label: shop_list_label's pointer ($80:B371 + 2 * list), read by sprite_text_at */
    {0x80B3DAu, 9, "Fuel pump"},
    /* the item panel, typed by type_text from bank $81 (shop_item_picture: $81 and the entry's word at
       $81:A89D) */
    {0x81B2A9u, 9, "Fuel pump"},           /* its name */
    {0x81B2B7u, 13, "Gulpmaster X2"},      /* its model */
    {0x81B2C8u, 8, "2x fuel "},            /* its spec */
    {0x81B2D4u, 17, "Pressure transfer"},  /* its theory */
    {0x81B2E9u, 17, "Refuel in a flash"},  /* its use */
    /* NEW DEVELOPMENT, typed from bank $85 (the pointer at $85:D58E + ...): four lines */
    {0x85DB54u, 16, "Fuel pump device"},  /* line 1 */
    {0x85DB65u, 17, "doubles lane fuel"}, /* line 2 */
    {0x85DB77u, 16, "but your shield "},  /* line 3 */
    {0x85DB88u, 18, "mends half as fast"},/* line 4 */
};

uint8_t port_vh_text_byte(uint32_t bus, uint8_t at) {
    if (!very_hard_active() || g_release != TG3000_USA || at == 0) {
        return at;  /* the cheap check: nothing here when Very Hard is off */
    }
    for (size_t i = 0; i < sizeof k_text / sizeof k_text[0]; ++i) {
        const VhText* t = &k_text[i];
        if (bus >= t->at && bus < t->at + t->len) {
            return (uint8_t)t->text[bus - t->at];
        }
    }
    return at;
}
