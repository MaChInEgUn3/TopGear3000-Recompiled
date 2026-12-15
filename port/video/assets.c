// SPDX-License-Identifier: GPL-3.0-or-later

#include "assets.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "convert.h"
#include "decompress.h"
#include "platform.h"
#include "port.h"
#include "rom_release.h"
#include "savestate.h"
#include "tg3000.h"
#include "very_hard_items.h"

typedef enum {
    ASSET_KIND_TILES_8BPP,
    ASSET_KIND_TILES_4BPP,
    ASSET_KIND_MAP_16,
    ASSET_KIND_WORD_RUN,
    ASSET_KIND_CAPTURED_WORD_RUN,
    ASSET_KIND_TITLE_PACK,
    ASSET_KIND_RACESTART_SHUTTER,
    ASSET_KIND_RACESTART_PACK
} asset_kind;

/* A race marker's owned byte as race.c reads it: Very Hard hides the Fuel pump's 'P' (very_hard_items.h). */
static uint8_t marker_owned(uint32_t adr) {
    const uint8_t at = g_ram[adr];
    return (adr == 0x039Bu || adr == 0x03CAu) ? port_vh_race_item_byte(at) : at;
}

typedef struct {
    const char* name;
    uint32_t rom_bus;
    asset_kind kind;
    asset_role role;
    size_t word_count; /* non-zero only for WORD_RUN / CAPTURED_WORD_RUN */
    uint8_t* data;
    size_t size;
    uint32_t hash;
    uint32_t generation;
} asset_entry;

static ending_pieces g_ending; /* the game's ending's pieces (assets_ending, below) */

static asset_entry g_assets[ASSET_COUNT] = {
    [ASSET_MENU_BG_DRAWINGS] = {"MENU_BG_DRAWINGS", 0x96EE52u, ASSET_KIND_TILES_8BPP, ROLE_BG_DRAWINGS, 0, NULL, 0, 0, 0},
    [ASSET_MENU_BG_ARRANGEMENT] = {"MENU_BG_ARRANGEMENT", 0x85FA8Bu, ASSET_KIND_MAP_16, ROLE_BG_ARRANGEMENT, 0, NULL, 0, 0, 0},
    [ASSET_TITLE_TEXT_DRAWINGS] = {"TITLE_TEXT_DRAWINGS", 0x87F861u, ASSET_KIND_TILES_4BPP, ROLE_TEXT_DRAWINGS_128, 0, NULL, 0, 0, 0},
    [ASSET_TITLE_OBJ_DRAWINGS] = {"TITLE_OBJ_DRAWINGS", 0x87F5BCu, ASSET_KIND_TILES_4BPP, ROLE_OBJ_DRAWINGS, 0, NULL, 0, 0, 0},
    [ASSET_PASSWORD_TEXT_DRAWINGS] = {"PASSWORD_TEXT_DRAWINGS", 0x888601u, ASSET_KIND_TILES_4BPP, ROLE_TEXT_DRAWINGS_256, 0, NULL, 0, 0, 0},
    [ASSET_MENU_TEXT_A] = {"MENU_TEXT_A", 0x88FEC3u, ASSET_KIND_TILES_4BPP, ROLE_TEXT_DRAWINGS_128, 0, NULL, 0, 0, 0},
    [ASSET_MENU_TEXT_B] = {"MENU_TEXT_B", 0x88F87Fu, ASSET_KIND_TILES_4BPP, ROLE_TEXT_DRAWINGS_256, 0, NULL, 0, 0, 0},
    [ASSET_MENU_CURSOR_DRAWINGS] = {"MENU_CURSOR_DRAWINGS", 0x8AC8E4u, ASSET_KIND_WORD_RUN, ROLE_OBJ_DRAWINGS, 97u, NULL, 0, 0, 0},
    [ASSET_VS_BG_DRAWINGS] = {"VS_BG_DRAWINGS", 0x8DF696u, ASSET_KIND_TILES_4BPP, ROLE_BG_DRAWINGS, 0, NULL, 0, 0, 0},
    [ASSET_VS_PANELS_ARRANGEMENT] = {"VS_PANELS_ARRANGEMENT", 0u, ASSET_KIND_CAPTURED_WORD_RUN, ROLE_BG_ARRANGEMENT, 896u, NULL, 0, 0, 0},
    [ASSET_RESULTS_STARS_DRAWINGS] = {"RESULTS_STARS_DRAWINGS", 0x91AADFu, ASSET_KIND_TILES_4BPP, ROLE_OBJ_DRAWINGS_HI, 0, NULL, 0, 0, 0},
    [ASSET_INTRO_TEXT_DRAWINGS] = {"INTRO_TEXT_DRAWINGS", 0x8D8000u, ASSET_KIND_TILES_4BPP, ROLE_TEXT_DRAWINGS_128, 0, NULL, 0, 0, 0},
    [ASSET_INTRO_M7_DRAWINGS] = {"INTRO_M7_DRAWINGS", 0x948020u, ASSET_KIND_TILES_8BPP, ROLE_BG_DRAWINGS, 0, NULL, 0, 0, 0},
    [ASSET_INTRO_M7_MAP] = {"INTRO_M7_MAP", 0x90C343u, ASSET_KIND_MAP_16, ROLE_BG_ARRANGEMENT, 0, NULL, 0, 0, 0},
    [ASSET_TITLE_M7_TILES_A] = {"TITLE_M7_TILES_A", 0x9AEB44u, ASSET_KIND_TITLE_PACK, ROLE_BG_DRAWINGS, 0, NULL, 0, 0, 0},
    [ASSET_TITLE_M7_TILES_B] = {"TITLE_M7_TILES_B", 0x9AEB44u, ASSET_KIND_TITLE_PACK, ROLE_BG_DRAWINGS, 0, NULL, 0, 0, 0},
    [ASSET_TITLE_M7_MAP] = {"TITLE_M7_MAP", 0x9AEB44u, ASSET_KIND_TITLE_PACK, ROLE_BG_ARRANGEMENT, 0, NULL, 0, 0, 0},
    [ASSET_TITLE_OBJ_0] = {"TITLE_OBJ_0", 0x9AEB44u, ASSET_KIND_TITLE_PACK, ROLE_OBJ_DRAWINGS, 0, NULL, 0, 0, 0},
    [ASSET_TITLE_OBJ_1] = {"TITLE_OBJ_1", 0x9AEB44u, ASSET_KIND_TITLE_PACK, ROLE_OBJ_DRAWINGS, 0, NULL, 0, 0, 0},
    [ASSET_TITLE_OBJ_2] = {"TITLE_OBJ_2", 0x9AEB44u, ASSET_KIND_TITLE_PACK, ROLE_OBJ_DRAWINGS, 0, NULL, 0, 0, 0},
    [ASSET_TITLE_OBJ_3] = {"TITLE_OBJ_3", 0x9AEB44u, ASSET_KIND_TITLE_PACK, ROLE_OBJ_DRAWINGS, 0, NULL, 0, 0, 0},
    [ASSET_CHAMP_OBJ_FONT] = {"CHAMP_OBJ_FONT", 0x878190u, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_CHAMP_OBJ_BAR] = {"CHAMP_OBJ_BAR", 0x90C320u, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_CHAMP_OBJ_GRAPHICS] = {"CHAMP_OBJ_GRAPHICS", 0x8786BEu, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_CHAMP_BG_TILES_A] = {"CHAMP_BG_TILES_A", 0x8F83CCu, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_CHAMP_BG_OBJ_TILES_B] = {"CHAMP_BG_OBJ_TILES_B", 0x988000u, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_CHAMP_NAME_BG_TILES] = {"CHAMP_NAME_BG_TILES", 0x8C8000u, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_CHAMP_CTRL_BG_TILES] = {"CHAMP_CTRL_BG_TILES", 0x9F8000u, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_CHAMP_GEARS_BG_TILES] = {"CHAMP_GEARS_BG_TILES", 0x8C8B54u, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_CHAMP_GEARS_OBJ_TILES] = {"CHAMP_GEARS_OBJ_TILES", 0x87898Eu, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_RACESTART_SHUTTER_MAP_A] = {"RACESTART_SHUTTER_MAP_A", 0x9C8FC3u, ASSET_KIND_RACESTART_SHUTTER, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_RACESTART_SHUTTER_MAP_B] = {"RACESTART_SHUTTER_MAP_B", 0x9C8FC3u, ASSET_KIND_RACESTART_SHUTTER, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_RACESTART_BG_TILES] = {"RACESTART_BG_TILES", 0x9280B2u, ASSET_KIND_RACESTART_PACK, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_RACESTART_OBJ_TILES] = {"RACESTART_OBJ_TILES", 0x9280B2u, ASSET_KIND_RACESTART_PACK, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_RACESTART_BG3_TILES] = {"RACESTART_BG3_TILES", 0x9280B2u, ASSET_KIND_RACESTART_PACK, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_RACESTART_SUN_FRAMES] = {"RACESTART_SUN_FRAMES", 0x9280B2u, ASSET_KIND_RACESTART_PACK, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_SHOP_BG_TILES_A] = {"SHOP_BG_TILES_A", 0x8D8000u, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_SHOP_BG_TILES_B] = {"SHOP_BG_TILES_B", 0x888000u, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_SHOP_OBJ_ICONS] = {"SHOP_OBJ_ICONS", 0x8D895Fu, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_SHOP_BG2_MAP] = {"SHOP_BG2_MAP", 0x878000u, ASSET_KIND_MAP_16, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_SHOP_LIST_PAINT] = {"SHOP_LIST_PAINT", 0x8F8000u, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_SHOP_LIST_ENGINE] = {"SHOP_LIST_ENGINE", 0x998000u, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_SHOP_LIST_TIRES] = {"SHOP_LIST_TIRES", 0x9D8000u, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_SHOP_LIST_GEARBOX] = {"SHOP_LIST_GEARBOX", 0x9C8040u, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_SHOP_LIST_ARMOR] = {"SHOP_LIST_ARMOR", 0x9E8000u, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_SHOP_LIST_BOOST] = {"SHOP_LIST_BOOST", 0x9D8F55u, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_SHOP_LIST_SPECIAL] = {"SHOP_LIST_SPECIAL", 0x978000u, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_TICKER_M7_TILES] = {"TICKER_M7_TILES", 0x888C7Du, ASSET_KIND_TILES_8BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_TICKER_M7_MAP] = {"TICKER_M7_MAP", 0x958000u, ASSET_KIND_MAP_16, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_RACE_HUD_FONT] = {"RACE_HUD_FONT", 0x8F85F5u, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_RACE_HUD_MAP] = {"RACE_HUD_MAP", 0x878B3Du, ASSET_KIND_MAP_16, ROLE_NONE, 0, NULL, 0, 0, 0},
    /* The track tile sets, in the order of their table ($83:8585 address, $83:8597 bank, by
       $83:8447[$83:8410[track]]): each holds several tracks' scenery (track_tiles_load). */
    [ASSET_RACE_TRACK_SET_0] = {"RACE_TRACK_SET_0", 0x958CABu, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_RACE_TRACK_SET_1] = {"RACE_TRACK_SET_1", 0x938401u, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_RACE_TRACK_SET_2] = {"RACE_TRACK_SET_2", 0x968109u, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_RACE_TRACK_SET_3] = {"RACE_TRACK_SET_3", 0x93C1BEu, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_RACE_TRACK_SET_4] = {"RACE_TRACK_SET_4", 0x948856u, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_RACE_TRACK_SET_5] = {"RACE_TRACK_SET_5", 0x95C634u, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_RACE_TRACK_SET_6] = {"RACE_TRACK_SET_6", 0x96B9FEu, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_RACE_TRACK_SET_7] = {"RACE_TRACK_SET_7", 0x90C454u, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_RACE_TRACK_SET_8] = {"RACE_TRACK_SET_8", 0x9BDE33u, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    /* The road's block (track_backdrop_load, $82:A1D3): unpacked whole, the track picks its
       slices ($84:A66C, $85:A346..; never read by the port: the uploads are recognised). */
    [ASSET_RACE_BACKDROP] = {"RACE_BACKDROP", 0x989FEBu, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_RACE_OBJ_TILES] = {"RACE_OBJ_TILES", 0x9D9F2Au, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_RACE_OBJ_TILES_B] = {"RACE_OBJ_TILES_B", 0x9CA04Fu, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_RACE_OBJ_TILES_C] = {"RACE_OBJ_TILES_C", 0x9C9093u, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_RACE_OBJ_DOTS] = {"RACE_OBJ_DOTS", 0x99B3D5u, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_RACE_HUD_MAP_M1] = {"RACE_HUD_MAP_M1", 0x8F852Eu, ASSET_KIND_MAP_16, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_VS_OBJ_TILES] = {"VS_OBJ_TILES", 0x9B8125u, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_VS_OBJ_TILES_B] = {"VS_OBJ_TILES_B", 0x878E04u, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_VS_HUD_MAP] = {"VS_HUD_MAP", 0x9B8080u, ASSET_KIND_MAP_16, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_VS_HUD_TILES] = {"VS_HUD_TILES", 0x878C10u, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_CREDITS_BG1_TILES] = {"CREDITS_BG1_TILES", 0x94C36Au, ASSET_KIND_TILES_8BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_CREDITS_BG1_MAP] = {"CREDITS_BG1_MAP", 0x87F367u, ASSET_KIND_MAP_16, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_ENDING_TILES_A] = {"ENDING_TILES_A", 0x8ADBFFu, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_ENDING_MAP_A] = {"ENDING_MAP_A", 0x8AF662u, ASSET_KIND_MAP_16, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_ENDING_BEAM] = {"ENDING_BEAM", 0x9FF422u, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_ENDING_TILES_B] = {"ENDING_TILES_B", 0x8AF1E8u, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_ENDING_OBJ_B] = {"ENDING_OBJ_B", 0x89FAA9u, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_ENDING_SHIP_BG] = {"ENDING_SHIP_BG", 0x8AE7F0u, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
    [ASSET_ENDING_SHIP_OBJ] = {"ENDING_SHIP_OBJ", 0x8AF3F0u, ASSET_KIND_TILES_4BPP, ROLE_NONE, 0, NULL, 0, 0, 0},
};

/* The race's roadside objects' and cars' drawings (track_setup_load, $82:A7F9): each object kind
   on a track names an entry of $86:0000 through $86:AE36[kind]: its slot ($7E:6591 + slot holds
   where in $7F the load unpacked it, $FFFF when not), then the packed block's bank and address.
   The 77 entries of the table that name a ROM block (the others are not entries: their slot,
   bank or address cannot be one) are unpacked here once; an upload from $7F is recognised when
   it lies inside one block the load unpacked and its bytes are that block's. */
#define RACE_OBJ_BLOCKS_MAX 96
typedef struct {
    uint16_t slot;
    uint8_t bank;
    uint16_t addr;
    uint16_t len;
    uint8_t* data;
} race_obj_block;
static race_obj_block g_race_obj_blocks[RACE_OBJ_BLOCKS_MAX];
static int g_race_obj_block_count = 0;

static int g_current[ROLE_COUNT] = {-1, -1, -1, -1, -1, -1};
static bool g_intro_pieces_sent[INTRO_PIECE_COUNT];
static bool g_title_objs_loaded[4];
static uint8_t g_champ_streams_mask[CHAMP_HALF_COUNT];
static champ_half_pieces g_champ_half[CHAMP_HALF_COUNT];
static racestart_pieces g_racestart;
static ticker_pieces g_ticker;
static race_pieces g_race;
static uint32_t g_race_generation;
static void race_word_run_done(void);

/* The shop's four unpacked streams before the split ($8D:8000, $88:8000, $87:8190, $8D:895F,
   in that order: bits 0..3), and each half's pieces. */
#define SHOP_STREAMS_ALL 0x0Fu
static uint8_t g_shop_streams;
/* false on a release whose list blocks do not hold the USA's measured slices (assets_init) */
static bool g_shop_slices_ok = true;
static shop_half_pieces g_shop_half[SHOP_HALF_COUNT];

/* The item pictures measured (notes/probe/SHOP.md; the bench's upload queue in explore_shop,
   explore_buy, explore_menu and explore_pw, and the port's runs): which slice of which list
   block, sent from $7F:base+$0900+offset, serves the object drawings from first_tile on. */
static const shop_picture_slice g_shop_slices[] = {
    {ASSET_SHOP_LIST_PAINT, 0x0000u, 0x0680u, 256u},
    {ASSET_SHOP_LIST_ENGINE, 0x0000u, 0x0260u, 286u},
    {ASSET_SHOP_LIST_ENGINE, 0x0260u, 0x06A0u, 286u},  /* shop_engine_pw: at object tile 286 on the bench (word $41E0) */
    {ASSET_SHOP_LIST_ENGINE, 0x0900u, 0x0580u, 376u},
    {ASSET_SHOP_LIST_ENGINE, 0x0E80u, 0x05C0u, 376u},
    {ASSET_SHOP_LIST_ENGINE, 0x1440u, 0x05C0u, 376u},
    {ASSET_SHOP_LIST_ENGINE, 0x1A00u, 0x0640u, 376u},
    {ASSET_SHOP_LIST_ENGINE, 0x2040u, 0x05E0u, 376u},  /* explore_pw (sent as $1A0 + $440) */
    {ASSET_SHOP_LIST_ENGINE, 0x2C00u, 0x0240u, 256u},
    {ASSET_SHOP_LIST_ENGINE, 0x2E40u, 0x0280u, 256u},
    {ASSET_SHOP_LIST_ENGINE, 0x30C0u, 0x0280u, 256u},  /* explore_pw, port 11610 (2026-11-30) */
    {ASSET_SHOP_LIST_ENGINE, 0x3340u, 0x0300u, 256u},  /* shop_engine_pw: tile 256 on the bench */
    {ASSET_SHOP_LIST_ENGINE, 0x3640u, 0x03C0u, 256u},  /* shop_engine_pw: tile 256 on the bench */
    {ASSET_SHOP_LIST_TIRES, 0x0000u, 0x0280u, 274u},
    {ASSET_SHOP_LIST_TIRES, 0x0280u, 0x0480u, 294u},
    {ASSET_SHOP_LIST_TIRES, 0x0700u, 0x04A0u, 294u},
    {ASSET_SHOP_LIST_TIRES, 0x0BA0u, 0x03C0u, 294u},
    {ASSET_SHOP_LIST_TIRES, 0x0F60u, 0x0400u, 294u},
    {ASSET_SHOP_LIST_TIRES, 0x1B20u, 0x0240u, 256u},
    {ASSET_SHOP_LIST_TIRES, 0x1D60u, 0x0240u, 256u},
    {ASSET_SHOP_LIST_TIRES, 0x1FA0u, 0x0240u, 256u},
    {ASSET_SHOP_LIST_GEARBOX, 0x0000u, 0x0240u, 274u},
    {ASSET_SHOP_LIST_GEARBOX, 0x0240u, 0x05C0u, 292u},
    {ASSET_SHOP_LIST_GEARBOX, 0x0800u, 0x05C0u, 292u},
    {ASSET_SHOP_LIST_GEARBOX, 0x0DC0u, 0x05C0u, 292u},
    {ASSET_SHOP_LIST_GEARBOX, 0x1380u, 0x05C0u, 292u},
    {ASSET_SHOP_LIST_GEARBOX, 0x2540u, 0x0240u, 256u},
    {ASSET_SHOP_LIST_GEARBOX, 0x2780u, 0x0240u, 256u},
    {ASSET_SHOP_LIST_GEARBOX, 0x29C0u, 0x0240u, 256u},
    {ASSET_SHOP_LIST_ARMOR, 0x0000u, 0x02C0u, 320u},
    {ASSET_SHOP_LIST_ARMOR, 0x02C0u, 0x0320u, 342u},
    {ASSET_SHOP_LIST_ARMOR, 0x05E0u, 0x0360u, 342u},
    {ASSET_SHOP_LIST_ARMOR, 0x0940u, 0x0320u, 342u},
    {ASSET_SHOP_LIST_ARMOR, 0x0C60u, 0x0340u, 342u},
    {ASSET_SHOP_LIST_ARMOR, 0x15A0u, 0x0240u, 256u},
    {ASSET_SHOP_LIST_ARMOR, 0x1B20u, 0x0240u, 256u},
    {ASSET_SHOP_LIST_ARMOR, 0x20A0u, 0x0240u, 256u},  /* shop_armor_pw: tile 256 on the bench */
    {ASSET_SHOP_LIST_BOOST, 0x0000u, 0x0400u, 276u},
    {ASSET_SHOP_LIST_BOOST, 0x0400u, 0x0580u, 308u},
    {ASSET_SHOP_LIST_BOOST, 0x0980u, 0x0580u, 308u},
    {ASSET_SHOP_LIST_BOOST, 0x0F00u, 0x0580u, 308u},
    {ASSET_SHOP_LIST_BOOST, 0x2600u, 0x0280u, 256u},
    {ASSET_SHOP_LIST_BOOST, 0x2880u, 0x0280u, 256u},  /* shop_boost_pw: tile 256 on the bench */
    {ASSET_SHOP_LIST_BOOST, 0x2B00u, 0x0280u, 256u},  /* shop_boost_pw: tile 256 on the bench */
    /* The rest of lists 1-5's level pictures (object tile 256 on): the rows (offset, size) of
       their tables at $81:BC16 (Engine), $BC3A (Tires), $BC5E (Gearbox), $BCA6 (Armor) and $BC82
       (Boost), levels 0-5, which shop_item_icon_1-5 upload (decomp shop.c,
       shop_item_icon_from); the rows above are the measured ones. Testers' sessions met four of
       these (Tires' level 5, Gearbox's, Armor's and Boost's level 4, 2026-12-03). */
    {ASSET_SHOP_LIST_ENGINE, 0x3A00u, 0x0300u, 256u},
    {ASSET_SHOP_LIST_TIRES, 0x21E0u, 0x0240u, 256u},
    {ASSET_SHOP_LIST_GEARBOX, 0x2C00u, 0x0240u, 256u},
    {ASSET_SHOP_LIST_GEARBOX, 0x2E40u, 0x0240u, 256u},
    {ASSET_SHOP_LIST_GEARBOX, 0x3080u, 0x0240u, 256u},
    {ASSET_SHOP_LIST_ARMOR, 0x17E0u, 0x0340u, 256u},
    {ASSET_SHOP_LIST_ARMOR, 0x1D60u, 0x0340u, 256u},
    {ASSET_SHOP_LIST_ARMOR, 0x22E0u, 0x0800u, 256u},
    {ASSET_SHOP_LIST_BOOST, 0x2D80u, 0x0280u, 256u},
    {ASSET_SHOP_LIST_BOOST, 0x3000u, 0x0280u, 256u},
    {ASSET_SHOP_LIST_BOOST, 0x3280u, 0x0280u, 256u},
    /* Lists 6-8 (Jump, Attractor, Warp): the bench's upload queue in the port's movies
       notes/movies/shop_buy_*.txt (docs/DECISIONS.md, "Closing the unmeasured stops"): each
       item's picture (sent in two parts, $840 bytes and the rest) and, once bought, its level
       picture. List 9 (Infra-Red: +$2D80/$EA0, bought +$4F00/$280), since decomp fb43adc
       (request R: shop_item_view_k, its view); its screen compared with the bench's in
       docs/DECISIONS.md, "Closing the unmeasured stops". List 10 ('P') never opens. */
    {ASSET_SHOP_LIST_SPECIAL, 0x2D80u, 0x0EA0u, 276u},  /* list 9, Infra-Red */
    {ASSET_SHOP_LIST_SPECIAL, 0x0000u, 0x0E60u, 276u},  /* list 8, Warp */
    {ASSET_SHOP_LIST_SPECIAL, 0x0E60u, 0x10C0u, 276u},  /* list 7, Attractor */
    {ASSET_SHOP_LIST_SPECIAL, 0x1F20u, 0x0E60u, 276u},  /* list 6, Jump */
    {ASSET_SHOP_LIST_SPECIAL, 0x47C0u, 0x0280u, 256u},  /* list 8 bought */
    {ASSET_SHOP_LIST_SPECIAL, 0x4A40u, 0x0280u, 256u},  /* list 7 bought */
    {ASSET_SHOP_LIST_SPECIAL, 0x4C80u, 0x0280u, 256u},  /* list 6 bought */
    {ASSET_SHOP_LIST_SPECIAL, 0x4F00u, 0x0280u, 256u},  /* list 9 bought */
    /* List 10 (White out) bought: the row its icon sends (shop_item_icon_10: $81:BCEA = offset
       $5180, size $40). The game never opens the list; only the White out mod does
       (port/platform/whiteout_mod.h) and Very Hard (its Fuel pump). */
    {ASSET_SHOP_LIST_SPECIAL, 0x3C20u, 0x0BA0u, 276u},  /* list 10, White out: its spinning picture, between
                                                       the Infra-Red's and the bought rows (Very Hard opens it) */
    {ASSET_SHOP_LIST_SPECIAL, 0x5180u, 0x0040u, 256u},  /* list 10 bought */
};
#define SHOP_SLICE_COUNT ((int)(sizeof(g_shop_slices) / sizeof(g_shop_slices[0])))

typedef struct {
    uint32_t wram_bus;
    uint32_t size;
} intro_piece_desc;

static const intro_piece_desc g_intro_pieces[INTRO_PIECE_COUNT] = {
    [INTRO_PIECE_BG1_A]    = {0x7E2000u, 0x04A0u},
    [INTRO_PIECE_BG1_B]    = {0x7E24A0u, 0x04A0u},
    [INTRO_PIECE_SLICE_0]  = {0x7E3040u + 0u * 0x0614u, 0x0614u},
    [INTRO_PIECE_SLICE_1]  = {0x7E3040u + 1u * 0x0614u, 0x0614u},
    [INTRO_PIECE_SLICE_2]  = {0x7E3040u + 2u * 0x0614u, 0x0614u},
    [INTRO_PIECE_SLICE_3]  = {0x7E3040u + 3u * 0x0614u, 0x0614u},
    [INTRO_PIECE_SLICE_4]  = {0x7E3040u + 4u * 0x0614u, 0x0614u},
    [INTRO_PIECE_SLICE_5]  = {0x7E3040u + 5u * 0x0614u, 0x0614u},
    [INTRO_PIECE_SLICE_6]  = {0x7E3040u + 6u * 0x0614u, 0x0614u},
    [INTRO_PIECE_SLICE_7]  = {0x7E3040u + 7u * 0x0614u, 0x0614u},
    [INTRO_PIECE_SLICE_8]  = {0x7E3040u + 8u * 0x0614u, 0x0614u},
    [INTRO_PIECE_SLICE_9]  = {0x7E3040u + 9u * 0x0614u, 0x0614u},
    [INTRO_PIECE_SLICE_10] = {0x7E3040u + 10u * 0x0614u, 0x0614u},
    [INTRO_PIECE_SLICE_11] = {0x7E3040u + 11u * 0x0614u, 0x0614u},
    [INTRO_PIECE_SLICE_12] = {0x7E3040u + 12u * 0x0614u, 0x0614u},
    [INTRO_PIECE_SLICE_13] = {0x7E3040u + 13u * 0x0614u, 0x0614u},
    [INTRO_PIECE_SLICE_14] = {0x7E3040u + 14u * 0x0614u, 0x0614u},
    [INTRO_PIECE_SLICE_15] = {0x7E3040u + 15u * 0x0614u, 0x0614u},
    [INTRO_PIECE_FRAME_0]  = {0x7E9180u, 0x0614u},
    [INTRO_PIECE_FRAME_1]  = {0x7E9768u, 0x0614u},
    [INTRO_PIECE_FRAME_2]  = {0x7E9D50u, 0x0614u},
    [INTRO_PIECE_FRAME_3]  = {0x7EA338u, 0x0614u},
};

#define MAX_WORD_RUN_WORDS 2048u
static uint8_t g_word_run_buf[MAX_WORD_RUN_WORDS * 2u];
static size_t g_word_run_words = 0;

/* A ROM source the decomp names (an unpacked block's, a direct upload's) as the catalogue's USA
   place: on the Japanese and European ROMs the decomp hands the release's place
   (tg3000_rom; rom_release_key). The identity on the USA ROM. */
static uint32_t assets_rom_key(uint32_t src) {
    if (g_rom_pieces == NULL) {
        return src;
    }
    uint32_t keys[ASSET_COUNT];
    for (int i = 0; i < ASSET_COUNT; ++i) {
        keys[i] = g_assets[i].rom_bus;
    }
    return rom_release_key(src, keys, ASSET_COUNT);
}

static uint32_t fnv1a_32(const uint8_t* data, size_t len) {
    uint32_t h = 0x811C9DC5u;
    for (size_t i = 0; i < len; ++i) {
        h ^= data[i];
        h *= 0x01000193u;
    }
    return h;
}

/* A fact assets_init measured on the USA ROM: on the USA ROM a miss stops the port (as always);
   on the Japanese or European ROM it is noted once and the port goes on with what it has (the
   screens of those releases are experimental: docs/releases-jp-eu.md). */
static bool init_fact(bool holds, const char* what) {
    if (holds) {
        return true;
    }
    if (g_rom_pieces == NULL) {
        port_fatal(what);
    }
    rom_release_note(what);
    return false;
}

/* The place a block the game unpacks sits in the loaded release, as the decomp's loads name it
   (tg3000_rom); on another release a block whose packed bytes are not the USA's is noted once
   (the port then holds that release's block: the game's upload is recognised by those bytes). */
static void init_note_same(uint32_t us, uint16_t start, uint16_t end, const char* name) {
    if (g_rom_pieces == NULL) {
        return;
    }
    const uint32_t packed = (uint32_t)(uint16_t)(end - start);
    if (packed == 0u || !tg3000_rom_range_same(us, packed)) {
        fprintf(stderr, "release %s: block %s ($%02X:%04X) is not the USA's bytes (the release's own used)\n",
                rom_release_name(rom_release_current()), name, (unsigned)(us >> 16),
                (unsigned)(us & 0xFFFFu));
    }
}

/* Where a catalogue block is unpacked from: where the decomp's load reads it. Most loads name the
   place through tg3000_rom; one still names the USA address on every release (decomp d6bd7e4:
   race.c/mode1.c decompress_to_vram(DP, 0x9D, 0x9F2A, ...)), so the port holds what that load
   unpacks. (The VS screen's $8D:F696: the Japanese load names its own $8E:F696 since jp-5, the
   map's place, the European the USA's: tg3000_rom on both. $88:8601 is named both ways: through
   tg3000_rom by the password, ticker and ending loads, raw by results_screen_load; the port
   follows the first.) */
static uint32_t asset_place(uint32_t us) {
    static const uint32_t k_raw[] = {0x9D9F2Au};
    for (size_t i = 0; i < sizeof k_raw / sizeof k_raw[0]; ++i) {
        if (us == k_raw[i]) {
            return us;
        }
    }
    return tg3000_rom(us);
}

static void race_obj_blocks_init(void) {
    g_race_obj_block_count = 0;
    /* the table where the decomp's track_setup_load reads it (road.c: $86:AE36 and $86:0000 by
       their USA addresses); the blocks' bank and address are the release's own */
    for (unsigned kind = 1; kind < 256u; ++kind) {
        uint16_t x = bus_rd16(0x86AE36u + 2u * kind);
        if (x == 0u) {
            continue;
        }
        uint16_t slot = bus_rd16(0x860000u + x);
        uint8_t bank = (uint8_t)bus_rd16(0x860002u + (uint32_t)x);
        uint16_t addr = bus_rd16(0x860004u + (uint32_t)x);
        /* (banks $A0-$BF would lie past the 1 MB ROM: none on the USA ROM) */
        if (slot >= 0x200u || (slot & 1u) != 0u || bank < 0x80u || bank > 0x9Fu || addr < 0x8000u) {
            continue;
        }
        bool seen = false;
        for (int k = 0; k < g_race_obj_block_count; ++k) {
            if (g_race_obj_blocks[k].slot == slot) {
                init_fact(g_race_obj_blocks[k].bank == bank && g_race_obj_blocks[k].addr == addr,
                          "assets_init: two object blocks share one slot");
                seen = true;
            }
        }
        if (seen) {
            continue;
        }
        if (!init_fact(g_race_obj_block_count < RACE_OBJ_BLOCKS_MAX,
                       "assets_init: more object blocks than expected")) {
            break;
        }
        uint16_t end = 0;
        uint16_t len = decompress_near(DP, bank, addr, 0x7Fu, 0x0000u, &end);
        if (!init_fact(len != 0u, "assets_init: an object block unpacked empty")) {
            continue;
        }
        uint8_t* buf = (uint8_t*)port_fixed_alloc(len);  /* the same address in every run (savestate.h) */
        if (buf == NULL) {
            port_fatal("assets_init: out of memory");
        }
        memcpy(buf, &g_ram[0x10000u], len);
        race_obj_block* b = &g_race_obj_blocks[g_race_obj_block_count++];
        b->slot = slot;
        b->bank = bank;
        b->addr = addr;
        b->len = len;
        b->data = buf;
    }
    init_fact(g_race_obj_block_count == 77, "assets_init: the object blocks are not the 77 measured");
}

void assets_init(void) {
    assets_clear_loaded();
    assets_reset_word_run();
    bool title_pack_ready = false;
    bool racestart_shutter_ready = false;
    bool racestart_pack_ready = false;
    for (int i = 0; i < ASSET_COUNT; ++i) {
        g_assets[i].data = NULL;  /* blocks made once (port_fixed_alloc): never freed */
        g_assets[i].size = 0;
        g_assets[i].hash = 0;

        if (g_assets[i].kind == ASSET_KIND_CAPTURED_WORD_RUN) {
            continue;
        }

        if (g_assets[i].kind == ASSET_KIND_RACESTART_SHUTTER) {
            if (!racestart_shutter_ready) {
                uint16_t end = 0;
                const uint32_t at = tg3000_rom(0x9C8FC3u);
                init_fact(decompress_near(DP, (uint8_t)(at >> 16), (uint16_t)at, 0x7Fu, 0x0000u, &end) == 0x1000u,
                          "assets_init: racestart shutter decompression failed");
                init_note_same(0x9C8FC3u, (uint16_t)at, end, "RACESTART_SHUTTER");
                racestart_shutter_ready = true;
            }
            const uint8_t* src_ptr = (i == ASSET_RACESTART_SHUTTER_MAP_A)
                                         ? &g_ram[0x10000u]
                                         : &g_ram[0x10800u];
            size_t len = 0x0800u;
            uint8_t* buf = (uint8_t*)port_fixed_alloc(len);  /* the same address in every run (savestate.h) */
            if (buf == NULL) {
                port_fatal("assets_init: out of memory");
            }
            memcpy(buf, src_ptr, len);
            g_assets[i].data = buf;
            g_assets[i].size = len;
            g_assets[i].hash = fnv1a_32(buf, len);
            g_assets[i].generation++;
            continue;
        }

        if (g_assets[i].kind == ASSET_KIND_RACESTART_PACK) {
            if (!racestart_pack_ready) {
                uint16_t end = 0;
                const uint32_t at = tg3000_rom(0x9280B2u);
                init_fact(decompress_near(DP, (uint8_t)(at >> 16), (uint16_t)at, 0x7Fu, 0x2700u, &end) == 0x9D10u,
                          "assets_init: racestart pack decompression failed");
                init_note_same(0x9280B2u, (uint16_t)at, end, "RACESTART_PACK");
                racestart_pack_ready = true;
            }
            const uint8_t* src_ptr = NULL;
            size_t len = 0;
            if (i == ASSET_RACESTART_BG_TILES) {
                src_ptr = &g_ram[0x12700u];
                len = 0x24E0u;
            } else if (i == ASSET_RACESTART_OBJ_TILES) {
                src_ptr = &g_ram[0x14BE0u];
                len = 0x1A40u;
            } else if (i == ASSET_RACESTART_BG3_TILES) {
                src_ptr = &g_ram[0x16620u];
                len = 0x0020u;
            } else if (i == ASSET_RACESTART_SUN_FRAMES) {
                src_ptr = &g_ram[0x16640u];
                len = 0x4800u;
            }
            if (len == 0u || src_ptr == NULL) {
                port_fatal("assets_init: racestart pack sub-block has zero length");
            }
            uint8_t* buf = (uint8_t*)port_fixed_alloc(len);  /* the same address in every run (savestate.h) */
            if (buf == NULL) {
                port_fatal("assets_init: out of memory");
            }
            memcpy(buf, src_ptr, len);
            g_assets[i].data = buf;
            g_assets[i].size = len;
            g_assets[i].hash = fnv1a_32(buf, len);
            g_assets[i].generation++;
            continue;
        }

        if (g_assets[i].kind == ASSET_KIND_TITLE_PACK) {
            if (!title_pack_ready) {
                uint16_t end = 0;
                const uint32_t at = tg3000_rom(0x9AEB44u);
                init_fact(decompress(DP, (uint8_t)(at >> 16), (uint16_t)at, 0x7Eu, 0x8000u, &end) != 0u,
                          "assets_init: title pack decompression failed");
                init_note_same(0x9AEB44u, (uint16_t)at, end, "TITLE_PACK");
                title_pack_ready = true;
            }
            const uint8_t* src_ptr = NULL;
            size_t len = 0;
            uint16_t end = 0;
            if (i == ASSET_TITLE_M7_TILES_A) {
                src_ptr = &g_ram[0x8633u];
                len = 0x1200u;
            } else if (i == ASSET_TITLE_M7_TILES_B) {
                src_ptr = &g_ram[0x9833u];
                len = 0x06C0u;
            } else if (i == ASSET_TITLE_M7_MAP) {
                src_ptr = &g_ram[0x80BAu];
                len = 90u;
            } else if (i == ASSET_TITLE_OBJ_0) {
                len = decompress_near(DP, 0x7Eu, 0x8256u, 0x7Fu, 0x0000u, &end);
                src_ptr = &g_ram[0x10000u];
            } else if (i == ASSET_TITLE_OBJ_1) {
                len = decompress_near(DP, 0x7Eu, 0xB385u, 0x7Fu, 0x0000u, &end);
                src_ptr = &g_ram[0x10000u];
            } else if (i == ASSET_TITLE_OBJ_2) {
                len = decompress_near(DP, 0x7Eu, 0x9F07u, 0x7Fu, 0x0000u, &end);
                src_ptr = &g_ram[0x10000u];
            } else if (i == ASSET_TITLE_OBJ_3) {
                src_ptr = &g_ram[0xA071u];
                len = 0x0800u;
            }
            if (len == 0u || src_ptr == NULL) {
                port_fatal("assets_init: title pack sub-block has zero length");
            }
            uint8_t* buf = (uint8_t*)port_fixed_alloc(len);  /* the same address in every run (savestate.h) */
            if (buf == NULL) {
                port_fatal("assets_init: out of memory");
            }
            memcpy(buf, src_ptr, len);
            g_assets[i].data = buf;
            g_assets[i].size = len;
            g_assets[i].hash = fnv1a_32(buf, len);
            g_assets[i].generation++;
            continue;
        }

        if (g_assets[i].kind == ASSET_KIND_WORD_RUN) {
            size_t len = g_assets[i].word_count * 2u;
            if (len == 0 || g_assets[i].word_count > MAX_WORD_RUN_WORDS) {
                port_fatal("assets_init: invalid word_run length");
            }
            uint8_t* buf = (uint8_t*)port_fixed_alloc(len);  /* the same address in every run (savestate.h) */
            if (buf == NULL) {
                port_fatal("assets_init: out of memory");
            }
            for (size_t w = 0; w < g_assets[i].word_count; ++w) {
                uint16_t val = bus_rd16(tg3000_rom(g_assets[i].rom_bus) + (uint32_t)w * 2u);
                buf[w * 2u] = (uint8_t)(val & 0xFFu);
                buf[w * 2u + 1u] = (uint8_t)(val >> 8);
            }
            g_assets[i].data = buf;
            g_assets[i].size = len;
            g_assets[i].hash = fnv1a_32(buf, len);
            continue;
        }

        /* the place the decomp's load names (asset_place; the bank moves too on another release) */
        const uint32_t at = asset_place(g_assets[i].rom_bus);
        uint8_t bank = (uint8_t)(at >> 16);
        uint16_t addr = (uint16_t)(at & 0xFFFFu);
        uint16_t src_end = 0;
        uint16_t len = decompress_near(DP, bank, addr, 0x7F, 0x0000, &src_end);
        if (len == 0) {
            port_fatal("assets_init: decompressed block has zero length");
        }
        if (at == tg3000_rom(g_assets[i].rom_bus)) {
            init_note_same(g_assets[i].rom_bus, addr, src_end, g_assets[i].name);
        }

        uint8_t* buf = (uint8_t*)port_fixed_alloc(len);  /* the same address in every run (savestate.h) */
        if (buf == NULL) {
            port_fatal("assets_init: out of memory");
        }
        memcpy(buf, &g_ram[0x10000], len);

        g_assets[i].data = buf;
        g_assets[i].size = len;
        g_assets[i].hash = fnv1a_32(buf, len);
        g_assets[i].generation++;
    }

    g_shop_slices_ok = true;
    for (int k = 0; k < SHOP_SLICE_COUNT; ++k) {
        const asset_entry* b = &g_assets[g_shop_slices[k].block];
        if (b->data == NULL || (size_t)g_shop_slices[k].offset + g_shop_slices[k].size > b->size
            || (g_shop_slices[k].size & 0x1Fu) != 0u) {
            /* another release: the shop is not drawn (its pictures would be read past a block) */
            g_shop_slices_ok = init_fact(false, "assets_init: a shop picture slice lies outside its list block");
            break;
        }
    }

    race_obj_blocks_init();
    memset(g_ram, 0, sizeof(g_ram));
}

void assets_reset_word_run(void) {
    if (g_word_run_words > 0u) {
        race_word_run_done();
    }
    g_word_run_words = 0;
}

void assets_note_word(uint16_t value) {
    if (g_word_run_words >= MAX_WORD_RUN_WORDS) {
        memmove(g_word_run_buf, g_word_run_buf + 2u, (MAX_WORD_RUN_WORDS - 1u) * 2u);
        g_word_run_words = MAX_WORD_RUN_WORDS - 1u;
    }
    g_word_run_buf[g_word_run_words * 2u] = (uint8_t)(value & 0xFFu);
    g_word_run_buf[g_word_run_words * 2u + 1u] = (uint8_t)(value >> 8);
    g_word_run_words++;

    for (int i = 0; i < ASSET_COUNT; ++i) {
        if (g_assets[i].kind == ASSET_KIND_WORD_RUN &&
            g_word_run_words >= g_assets[i].word_count) {
            const uint8_t* tail =
                &g_word_run_buf[(g_word_run_words - g_assets[i].word_count) * 2u];
            uint32_t h = fnv1a_32(tail, g_assets[i].size);
            if (h == g_assets[i].hash) {
                g_current[g_assets[i].role] = i;
            }
        }
    }

    /* The pre-race meter (draw_meter, $80:DA5F): once the pre-race maps are in, draw_meter is
       the only caller of video_write_vram_word, writing 10 words: full tiles ($0847), at most one
       part tile ($0841-$0846), then empty tiles ($0848). The last such run of 10 is kept. */
    if (g_racestart.has_bg2_tl && g_word_run_words >= RACESTART_METER_WORDS) {
        const uint8_t* tail = &g_word_run_buf[(g_word_run_words - RACESTART_METER_WORDS) * 2u];
        uint16_t w[RACESTART_METER_WORDS];
        int stage = 0; /* 0: full tiles, 1: part tile seen, 2: empty tiles */
        bool is_meter = true;
        for (unsigned k = 0; k < RACESTART_METER_WORDS && is_meter; ++k) {
            w[k] = (uint16_t)(tail[k * 2u] | ((uint16_t)tail[k * 2u + 1u] << 8));
            if (w[k] == 0x0847u) {
                is_meter = (stage == 0);
            } else if (w[k] >= 0x0841u && w[k] <= 0x0846u) {
                is_meter = (stage == 0);
                stage = 1;
            } else if (w[k] == 0x0848u) {
                stage = 2;
            } else {
                is_meter = false;
            }
        }
        if (is_meter) {
            memcpy(g_racestart.meter, w, sizeof(w));
            g_racestart.has_meter = true;
        }
    }
}

/* Streamed uploads while the pre-race course view is in (race_start_frame_draw, $80:D475):
   each planet's shadow frame, 128 bytes from $7E:8000 + n*$800 + frame*$80, kept by planet.
   The animated sun's frame, $480 bytes from $7F:6640 + k*$480 (the unpacked $92:80B2 at
   $7F:2700, offset $3F40 + k*$480: the source names frame k of the 16; its bytes checked against
   the converted block, the drawings taken from the block), comes as a plain upload since decomp
   e106256 (racestart_note_sun, above assets_note_upload's other checks). Compared with the original:
   docs/DECISIONS.md, "Closing the unmeasured stops". */
#define RACESTART_SUN_SRC 0x7F6640u
#define RACESTART_SUN_FRAME_BYTES 0x0480u
#define RACESTART_SUN_FRAMES 16u
/* The ticker's three streams, in their order (ticker_screen_load): the Mode 7 drawings (the
   unpacked $88:8C7D, by size and content), the map cleared with the fixed byte at $81:CBF8,
   then the map's 7 rows of 17 tiles (each the unpacked $95:8000's row, by content). Anything
   out of that order ends the ticker's load. */
static void ticker_note_stream(uint32_t src, uint32_t size) {
    if (!g_ticker.font_sent) {
        return;
    }
    const asset_entry* tiles = &g_assets[ASSET_TICKER_M7_TILES];
    const asset_entry* map = &g_assets[ASSET_TICKER_M7_MAP];
    if (!g_ticker.tiles_sent) {
        if (src == 0x7F0000u && size == tiles->size
            && fnv1a_32(&g_ram[0x10000u], size) == tiles->hash) {
            g_ticker.tiles_sent = true;
            return;
        }
    } else if (!g_ticker.map_cleared) {
        if (src == tg3000_rom(0x81CBF8u) && size == 0x4000u) {
            if (bus_rd8(tg3000_rom(0x81CBF8u)) != 0x00u) {
                port_fatal("ticker: the map's clearing byte at $81:CBF8 is not 0 (measured)");
            }
            g_ticker.map_cleared = true;
            return;
        }
    } else if (g_ticker.rows_sent != (uint8_t)((1u << TICKER_MAP_ROWS) - 1u)) {
        uint32_t row = (src - 0x7F0000u) / TICKER_MAP_COLS;
        if (src >= 0x7F0000u && row < TICKER_MAP_ROWS
            && src == 0x7F0000u + row * TICKER_MAP_COLS && size == TICKER_MAP_COLS
            && g_ticker.rows_sent == (uint8_t)((1u << row) - 1u)
            && memcmp(&g_ram[0x10000u + row * TICKER_MAP_COLS], &map->data[row * TICKER_MAP_COLS],
                      TICKER_MAP_COLS) == 0) {
            g_ticker.rows_sent = (uint8_t)(g_ticker.rows_sent | (1u << row));
            return;
        }
    } else {
        return; /* loaded: later streams are not the ticker's load */
    }
    memset(&g_ticker, 0, sizeof(g_ticker));
}

/* The sun's frame: since decomp e106256 race_start_frame_draw sends it as a plain VRAM upload
   (video_upload_vram to $2DC0, as the original does; before, the C wrote it as a raw stream). */
static bool racestart_note_sun(uint32_t src, uint32_t size) {
    if (!g_racestart.has_bg3_left || size != RACESTART_SUN_FRAME_BYTES || src < RACESTART_SUN_SRC
        || src >= RACESTART_SUN_SRC + RACESTART_SUN_FRAMES * RACESTART_SUN_FRAME_BYTES
        || (src - RACESTART_SUN_SRC) % RACESTART_SUN_FRAME_BYTES != 0u) {
        return false;
    }
    uint32_t k = (src - RACESTART_SUN_SRC) / RACESTART_SUN_FRAME_BYTES;
    const asset_entry* sun = &g_assets[ASSET_RACESTART_SUN_FRAMES];
    if (sun->data == NULL || sun->size != RACESTART_SUN_FRAMES * RACESTART_SUN_FRAME_BYTES
        || memcmp(&g_ram[0x10000u + (src & 0xFFFFu)], &sun->data[k * RACESTART_SUN_FRAME_BYTES],
                  RACESTART_SUN_FRAME_BYTES) != 0) {
        port_fatal("race_start: a sun frame sent that is not $92:80B2's (not measured)");
    }
    g_racestart.sun_frame = (uint8_t)k;
    g_racestart.has_sun = true;
    return true;
}

/* The intro's Mode 7 pair (intro_screen_load): its drawings streamed from $7F:0000 as unpacked
   from $94:8020, then the whole $4000-byte map from $7F:0000 with the $90:C343 block's ten-tile
   rows at $7F:050B + $80*r (each 16-bit store leaves the tile's low byte). Recognised by their
   bytes, so the intro's background is the current one whatever the screen before it left. */
static void intro_note_m7_stream(uint32_t src, uint32_t size) {
    if (src != 0x7F0000u) {
        return;
    }
    const asset_entry* d = &g_assets[ASSET_INTRO_M7_DRAWINGS];
    if (d->data != NULL && size == d->size && fnv1a_32(&g_ram[0x10000u], size) == d->hash) {
        g_current[ROLE_BG_DRAWINGS] = ASSET_INTRO_M7_DRAWINGS;
        return;
    }
    const asset_entry* m = &g_assets[ASSET_INTRO_M7_MAP];
    if (size != 0x4000u || g_current[ROLE_BG_DRAWINGS] != ASSET_INTRO_M7_DRAWINGS || m->data == NULL
        || m->size != 8u * 10u * 2u) {
        return;
    }
    for (uint32_t r = 0; r < 8u; ++r) {
        for (uint32_t c = 0; c < 10u; ++c) {
            if (g_ram[0x10000u + 0x050Bu + r * 0x80u + c] != m->data[(r * 10u + c) * 2u]) {
                return;
            }
        }
    }
    g_current[ROLE_BG_ARRANGEMENT] = ASSET_INTRO_M7_MAP;
}

void assets_note_stream(uint32_t src, uint32_t size) {
    ticker_note_stream(src, size);
    intro_note_m7_stream(src, size);
    if (!g_racestart.has_bg3_left || (src >> 16) != 0x7Eu || size != RACESTART_SHADOW_BYTES) {
        return;
    }
    uint32_t addr = src & 0xFFFFu;
    if (addr < 0x8000u || ((addr - 0x8000u) & 0x7Fu) != 0u) {
        return;
    }
    uint32_t n = (addr - 0x8000u) / 0x0800u;
    if (n >= RACESTART_MAX_PLANETS) {
        port_fatal("race_start: a shadow frame streamed for more planets than measured");
    }
    memcpy(g_racestart.shadow[n], &g_ram[addr], RACESTART_SHADOW_BYTES);
    g_racestart.shadows_sent = (uint8_t)(g_racestart.shadows_sent | (1u << n));
}

/* The sprite table the NMI sends ($81:0900, $220 bytes), kept while the pre-race screen's
   pieces are in. */
static void race_fatal(const char* what, unsigned v);
static int g_race_view; /* mode 1: 0 the top view's sends, 1 the bottom view's (the split's) */

void assets_note_oam(uint32_t src, uint32_t size) {
    if (g_ending.scene != 0) {
        if (src != 0x810900u || size != 0x220u) {
            port_fatal("ending: a sprite table not from $81:0900 (not measured)");
        }
        memcpy(g_ending.oam, &g_ram[0x0900u], 0x220u);
        g_ending.has_oam = true;
        return;
    }
    /* The VS race: the top pair's table as its NMI sends it ($81:1576 or $81:1796 by $00B4), the
       bottom pair's as irq_vs_split does ($81:19B6 or $81:1BD6 by $00B6). */
    if (assets_race_vs() && g_race.mode == 3 && assets_race_loaded() && size == RACE_OAM_BYTES) {
        const bool top = g_race_view == 0 && (src == 0x811576u || src == 0x811796u);
        const bool bottom = g_race_view == 1 && (src == 0x8119B6u || src == 0x811BD6u);
        if (!top && !bottom) {
            race_fatal("the VS race: a sprite table not sent as measured: source", src);
        }
        memcpy(top ? g_race.oam : g_race.oam2, &g_ram[src & 0xFFFFu], RACE_OAM_BYTES);
        if (top) {
            g_race.has_oam = true;
        } else {
            g_race.has_oam2 = true;
        }
        return;
    }
    /* Mode 1: the top view's table as its NMI sends it ($81:1576 or $81:1796 by $00B4), the
       bottom view's as irq_mode1_split does ($81:19B6 or $81:1BD6 by $00B6). */
    if (assets_race_two_view() && g_race.mode == 2 && assets_race_loaded() && size == RACE_OAM_BYTES) {
        const bool top = g_race_view == 0 && (src == 0x811576u || src == 0x811796u);
        const bool bottom = g_race_view == 1 && (src == 0x8119B6u || src == 0x811BD6u);
        if (!top && !bottom) {
            race_fatal("mode 1: a sprite table not sent as measured: source", src);
        }
        memcpy(top ? g_race.oam : g_race.oam2, &g_ram[src & 0xFFFFu], RACE_OAM_BYTES);
        if (top) {
            g_race.has_oam = true;
        } else {
            g_race.has_oam2 = true;
        }
        return;
    }
    /* The race: the sprite table nmi_race_full sends ($81:1576 or $81:1796 by $00B4). */
    if (assets_race_vector() && assets_race_loaded() && size == RACE_OAM_BYTES
        && (src == 0x811576u || src == 0x811796u)) {
        memcpy(g_race.oam, &g_ram[src & 0xFFFFu], RACE_OAM_BYTES);
        g_race.has_oam = true;
        return;
    }
    /* The ticker: the top half's sprite table as the NMI sends it ($81:0900 from nmi_prologue,
       then $81:0900 or $81:0D00 from nmi_menu_frame: the last one sent is the picture's). */
    if (g_ticker.rows_sent == (uint8_t)((1u << TICKER_MAP_ROWS) - 1u) && size == TICKER_OAM_BYTES
        && (src == 0x810900u || src == 0x810D00u)) {
        memcpy(g_ticker.oam, &g_ram[src & 0xFFFFu], TICKER_OAM_BYTES);
        g_ticker.has_oam = true;
    }
    /* ...and the bottom half's as irq_menu_frame sends it (task 2's, $81:1100 or $81:1500). */
    if (g_ticker.rows_sent == (uint8_t)((1u << TICKER_MAP_ROWS) - 1u) && size == TICKER_OAM_BYTES
        && (src == 0x811100u || src == 0x811500u)) {
        memcpy(g_ticker.oam2, &g_ram[src & 0xFFFFu], TICKER_OAM_BYTES);
        g_ticker.has_oam2 = true;
    }
    /* The shop: each half's sprite table as the frame code sends it (task 1's from $81:0900 or
       $81:0D00, task 2's from $81:1100 or $81:1500). */
    if (g_shop_streams == SHOP_STREAMS_ALL && size == SHOP_OAM_BYTES) {
        int half = -1;
        if (src == 0x810900u || src == 0x810D00u) {
            half = 0;
        } else if (src == 0x811100u || src == 0x811500u) {
            half = 1;
        }
        if (half >= 0) {
            memcpy(g_shop_half[half].oam, &g_ram[src & 0xFFFFu], SHOP_OAM_BYTES);
            g_shop_half[half].has_oam = true;
        }
    }
    if (!g_racestart.has_shutter_a || src != 0x810900u || size != RACESTART_OAM_BYTES) {
        return;
    }
    memcpy(g_racestart.oam, &g_ram[0x0900u], RACESTART_OAM_BYTES);
    g_racestart.has_oam = true;
}

/* Request J (decomp f22a687): the game names the VS panels' arrangement before writing it. It is
   two halves, each the same 14 rows of the WRAM buffer `rows` ($20 bytes a row), each row two
   copies of its 16 words, ORed with $0000/$0400 (first half) and $0800/$0C00 (second half): the
   decomp's platform.h text. The port builds it from those rows; the word writes that follow are
   only checked by the word-run matcher for other assets. */
void assets_note_vs_panels(uint32_t rows) {
    enum { ROWS = 14, ROW_WORDS = 16, ARR_WORDS = 2 * ROWS * 2 * ROW_WORDS };
    static const uint16_t or_bits[2][2] = {{0x0000u, 0x0400u}, {0x0800u, 0x0C00u}};
    uint32_t idx = 0;
    if (rows != 0x7F0000u || !bus_wram(rows, &idx)) {
        port_fatal("VS panels named from an unexpected buffer (measured: $7F:0000)");
    }
    if (g_current[ROLE_BG_DRAWINGS] != ASSET_VS_BG_DRAWINGS) {
        port_fatal("VS panels arrangement named without VS background drawings loaded");
    }
    asset_entry* vs_arr = &g_assets[ASSET_VS_PANELS_ARRANGEMENT];
    size_t arr_bytes = (size_t)ARR_WORDS * 2u;
    if (vs_arr->data == NULL || vs_arr->size != arr_bytes) {
        state_heap_free(vs_arr->data);  /* the state heap: allocated while playing (savestate.h) */
        vs_arr->data = (uint8_t*)state_heap_alloc(arr_bytes);
        if (vs_arr->data == NULL) {
            port_fatal("assets_note_vs_panels: out of memory");
        }
        vs_arr->size = arr_bytes;
    }
    size_t out = 0;
    for (int half = 0; half < 2; ++half) {
        for (int r = 0; r < ROWS; ++r) {
            for (int copy = 0; copy < 2; ++copy) {
                for (int w = 0; w < ROW_WORDS; ++w) {
                    uint32_t a = idx + (uint32_t)r * 0x20u + (uint32_t)w * 2u;
                    uint16_t v = (uint16_t)(g_ram[a] | (g_ram[a + 1u] << 8));
                    v |= or_bits[half][copy];
                    vs_arr->data[out++] = (uint8_t)(v & 0xFFu);
                    vs_arr->data[out++] = (uint8_t)(v >> 8);
                }
            }
        }
    }
    vs_arr->hash = fnv1a_32(vs_arr->data, arr_bytes);
    vs_arr->generation++;
    g_current[ROLE_BG_ARRANGEMENT] = ASSET_VS_PANELS_ARRANGEMENT;
}

/* The shop's streams: $8D:8000 starts it; the other three follow in order; $87:8000 (the BG2
   map) is then unpacked by each half's task. Anything else ends the shop. Returns true if `rom`
   is one of them. */
static bool shop_note_source(uint32_t rom) {
    static const uint32_t shop_roms[4] = {0x8D8000u, 0x888000u, 0x878190u, 0x8D895Fu};
    if (rom == shop_roms[0]) {
        g_shop_streams = 0x01u;
        memset(g_shop_half, 0, sizeof(g_shop_half));
        return true;
    }
    for (unsigned i = 1; i < 4u; ++i) {
        if (rom == shop_roms[i]) {
            if (g_shop_streams == (uint8_t)((1u << i) - 1u)) {
                g_shop_streams = (uint8_t)(g_shop_streams | (1u << i));
            } else {
                g_shop_streams = 0u;
            }
            return true;
        }
    }
    if (rom == 0x878000u && g_shop_streams == SHOP_STREAMS_ALL) {
        g_shop_half[port_current_task_half()].bg2_map_noted = true;
        return true;
    }
    g_shop_streams = 0u;
    memset(g_shop_half, 0, sizeof(g_shop_half));
    return false;
}

static credits_pieces g_credits;

const ending_pieces* assets_ending(void) {
    return &g_ending;
}

void assets_ending_note_nmi(void) {
    if (g_ending.scene == 0) {
        return;
    }
    if (g_ending.scene == 3) {
        /* ending_frame_c: ending_bg1_scroll_clear (BG1 at 0, the fixed colour from D+$88 >> 2) */
        g_ending.bg1_hofs = 0;
        g_ending.fixed = (uint8_t)((rd8(0x0188u) >> 2) & 0x1Fu);
    } else {
        g_ending.bg1_hofs = (uint16_t)(rd16(0x013Eu) >> 4);
        g_ending.fixed = (uint8_t)(rd8(0x015Eu) & 0x1Fu);
    }
    g_ending.latched = true;
}

/* An upload the ending's note announced (its block from $7F to its place, its bytes the block's),
   and each frame's text map from $7F:0000 to $3000. */
static void ending_note_upload(uint16_t vram_word, uint32_t src, uint32_t size) {
    const int id = g_ending.noted;
    g_ending.noted = 0;
    if (g_ending.scene != 0 && id == 0 && vram_word == 0x3000u && src == 0x7F0000u && size == 0x800u) {
        memcpy(g_ending.text_map, &g_ram[0x10000u], 0x800u);
        g_ending.has_text = true;
        return;
    }
    if (id == 0) {
        return;
    }
    const uint16_t want = id == ASSET_ENDING_TILES_A || id == ASSET_ENDING_TILES_B || id == ASSET_ENDING_SHIP_BG ? 0x4000u
                        : id == ASSET_ENDING_SHIP_OBJ ? 0x0040u
                        : id == ASSET_ENDING_MAP_A ? 0x2000u
                        : id == ASSET_ENDING_BEAM ? 0x6000u : 0x1000u;
    const asset_entry* e = &g_assets[id];
    if (vram_word != want || src != 0x7F0000u || size != e->size
        || fnv1a_32(&g_ram[0x10000u], size) != e->hash) {
        port_fatal("ending: a block's upload not as measured (ending_run, ending_scene1)");
    }
    if (id == ASSET_ENDING_TILES_A) {
        g_ending.tiles_a = true;
    } else if (id == ASSET_ENDING_MAP_A) {
        memcpy(g_ending.bg1_map, e->data, size);
        g_ending.map_a = true;
    } else if (id == ASSET_ENDING_BEAM) {
        g_ending.beam = true;
    } else if (id == ASSET_ENDING_TILES_B) {
        g_ending.tiles_b = true;
    } else if (id == ASSET_ENDING_SHIP_BG) {
        g_ending.ship_bg = true;
    } else if (id == ASSET_ENDING_SHIP_OBJ) {
        g_ending.ship_obj = true;
    } else {
        g_ending.obj_b = true;
    }
}

bool assets_note_ending_word(uint16_t vram_word, uint16_t value) {
    /* BG3's tiles, right after the ending's clear: $88:FEC3's first 16 bytes of every 32 */
    if (g_ending.armed && g_ending.scene == 0 && g_ending.font_words < 240u
        && vram_word == 0x0800u + g_ending.font_words) {
        const asset_entry* f = &g_assets[ASSET_MENU_TEXT_A];
        const unsigned k = g_ending.font_words;
        const size_t at = (size_t)(k / 8u) * 32u + (size_t)(k % 8u) * 2u;
        if (f->data != NULL && at + 1u < f->size && value == (uint16_t)(f->data[at] | (f->data[at + 1u] << 8))) {
            ++g_ending.font_words;
            return true;
        }
        g_ending.armed = false;
        g_ending.font_words = 0;
        return false;
    }
    if (g_ending.scene == 0) {
        return false;
    }
    /* the sprites' tiles: 81 words at 0 from $8A:DB47 (after the first picture's blocks) */
    if (g_ending.scene == 1 && g_ending.beam && g_ending.obj_words < 81u && vram_word == g_ending.obj_words) {
        if (value != bus_rd16(tg3000_rom(0x8ADB47u) + 2u * g_ending.obj_words)) {
            port_fatal("ending: the sprites' tiles not as measured ($8A:DB47)");
        }
        ++g_ending.obj_words;
        return true;
    }
    if (vram_word >= 0x2800u && vram_word < 0x2C00u) {
        if (g_ending.scene == 1 && g_ending.bg2_clear < 0x400u) {
            if (vram_word != 0x2800u + g_ending.bg2_clear || value != 0u) {
                port_fatal("ending: BG2's map not cleared as measured");
            }
            ++g_ending.bg2_clear;
            return true;
        }
        if (g_ending.scene == 2 && g_ending.bg2_fill < 0x400u) {
            if (vram_word != 0x2800u + g_ending.bg2_fill || value != 0x0026u) {
                port_fatal("ending: the second picture's BG2 fill not as measured");
            }
            ++g_ending.bg2_fill;
        }
        g_ending.bg2_map[vram_word - 0x2800u] = value;
        return true;
    }
    if (g_ending.scene == 3 && g_ending.ship_obj && vram_word >= 0x2000u && vram_word < 0x2400u) {
        /* the third picture's BG1 map: its fill of $0180, then the text columns' words */
        if (g_ending.bg1_fill < 0x400u) {
            if (vram_word != 0x2000u + g_ending.bg1_fill || value != 0x0180u) {
                port_fatal("ending: the third picture's BG1 fill not as measured");
            }
            ++g_ending.bg1_fill;
        }
        g_ending.bg1_map[vram_word - 0x2000u] = value;
        return true;
    }
    if (g_ending.scene == 2 && vram_word >= 0x2000u && vram_word < 0x2200u) {
        if (g_ending.bg1_fill < 0x200u) {
            if (vram_word != 0x2000u + g_ending.bg1_fill || value != 0x0026u) {
                port_fatal("ending: the second picture's BG1 fill not as measured");
            }
            ++g_ending.bg1_fill;
        }
        g_ending.bg1_map[vram_word - 0x2000u] = value;
        return true;
    }
    port_fatal("ending: a word written outside the measured places");
    return false;
}

const credits_pieces* assets_credits(void) {
    return &g_credits;
}

/* An upload the credits' note announced: the unpacked block from $7F to its place, its bytes
   the block's (true: taken; the generic catalogue still sees it). */
static void credits_note_upload(uint16_t vram_word, uint32_t src, uint32_t size) {
    const int id = g_credits.noted;
    g_credits.noted = 0;
    if (id == 0) {
        return;
    }
    const uint16_t want = id == ASSET_CREDITS_BG1_TILES ? 0x2000u : id == ASSET_CREDITS_BG1_MAP ? 0x1000u : 0x0000u;
    const asset_entry* e = &g_assets[id];
    if (vram_word != want || src != 0x7F0000u || size != e->size
        || fnv1a_32(&g_ram[0x10000u], size) != e->hash) {
        port_fatal("credits: a block's upload not as measured (ending_credits)");
    }
    if (id == ASSET_CREDITS_BG1_TILES) {
        g_credits.bg1_tiles = true;
    } else if (id == ASSET_CREDITS_BG1_MAP) {
        g_credits.bg1_map = true;
    } else {
        g_credits.font = true;
    }
}

bool assets_note_credits_word(uint16_t vram_word, uint16_t value) {
    if (!g_credits.font) {
        return false;
    }
    if (g_credits.blank_words < 32u) {
        if (vram_word != g_credits.blank_words || value != 0u) {
            port_fatal("credits: the font's first tiles not cleared as measured");
        }
        ++g_credits.blank_words;
        return true;
    }
    if (g_credits.clear_words < 0x400u) {
        if (vram_word != 0x1800u + g_credits.clear_words || value != 0u) {
            port_fatal("credits: the text map not cleared as measured");
        }
        if (++g_credits.clear_words == 0x400u) {
            memset(g_credits.text_map, 0, sizeof(g_credits.text_map));
            g_credits.map_ready = true;
        }
        return true;
    }
    if (vram_word >= 0x1800u && vram_word < 0x1C00u) {
        g_credits.text_map[vram_word - 0x1800u] = value;
        return true;
    }
    /* a word elsewhere: another screen's (the credits are over); the credits' pieces go */
    memset(&g_credits, 0, sizeof(g_credits));
    return false;
}

void assets_note_source(uint32_t src) {
    /* the block's USA place (on another release the decomp names the release's) */
    const uint32_t rom = assets_rom_key(src);
    /* The ending's blocks, in ending_run's and ending_scene1's order */
    if (rom == 0x8ADBFFu && g_ending.armed && g_ending.font_words == 240u && g_ending.scene == 0) {
        g_ending.scene = 1;
        g_ending.noted = ASSET_ENDING_TILES_A;
    } else if (rom == 0x8AF662u && g_ending.scene == 1 && g_ending.tiles_a && !g_ending.map_a) {
        g_ending.noted = ASSET_ENDING_MAP_A;
    } else if (rom == 0x9FF422u && g_ending.scene == 1 && g_ending.map_a && !g_ending.beam) {
        g_ending.noted = ASSET_ENDING_BEAM;
    } else if (rom == 0x8AF1E8u && g_ending.scene == 1 && g_ending.obj_words == 81u) {
        /* the second picture: its maps are new pieces (fills and words follow) */
        g_ending.scene = 2;
        memset(g_ending.bg1_map, 0, sizeof(g_ending.bg1_map));
        memset(g_ending.bg2_map, 0, sizeof(g_ending.bg2_map));
        g_ending.noted = ASSET_ENDING_TILES_B;
    } else if (rom == 0x89FAA9u && g_ending.scene == 2 && g_ending.tiles_b && !g_ending.obj_b) {
        g_ending.noted = ASSET_ENDING_OBJ_B;
    } else if (rom == 0x9FF422u && g_ending.scene == 2 && g_ending.obj_b) {
        g_ending.noted = ASSET_ENDING_BEAM;
    } else if (rom == 0x8AE7F0u && g_ending.scene == 2 && g_ending.obj_b) {
        /* the third picture (ending_scene2, the hard level's): its map is a new piece */
        g_ending.scene = 3;
        g_ending.bg1_fill = 0;
        memset(g_ending.bg1_map, 0, sizeof(g_ending.bg1_map));
        g_ending.noted = ASSET_ENDING_SHIP_BG;
    } else if (rom == 0x8AE7F0u && g_ending.scene == 3 && !g_ending.ship_obj) {
        g_ending.noted = ASSET_ENDING_SHIP_BG; /* sent twice */
    } else if (rom == 0x8AF3F0u && g_ending.scene == 3 && g_ending.ship_bg && !g_ending.ship_obj) {
        g_ending.noted = ASSET_ENDING_SHIP_OBJ;
    } else if (g_ending.scene != 0) {
        /* another load (the credits' $94:C36A follows a clear): the ending's pieces go */
        memset(&g_ending, 0, sizeof(g_ending));
    }
    /* The credits' load, in ending_credits' order after its 64 KB clear */
    if (rom == 0x94C36Au) {
        memset(&g_credits, 0, sizeof(g_credits));
        g_credits.noted = ASSET_CREDITS_BG1_TILES;
    } else if (rom == 0x87F367u && g_credits.bg1_tiles && !g_credits.bg1_map) {
        g_credits.noted = ASSET_CREDITS_BG1_MAP;
    } else if (rom == 0x888601u && g_credits.bg1_map && !g_credits.font) {
        g_credits.noted = ASSET_PASSWORD_TEXT_DRAWINGS;
    } else {
        g_credits.noted = 0;
    }
    /* The race's HUD font: its upload follows (race_note_upload). */
    if (rom == 0x8F85F5u && assets_race_vector() && g_race.maps_sent == 4 && !g_race.has_font) {
        g_race.font_noted = true;
    }
    /* Mode 1's load starts with it (mode1_load: the track's tiles come last): the last race's
       pieces go. */
    if (rom == 0x8F85F5u && assets_race_two_view()) {
        memset(&g_race, 0, sizeof(g_race));
        g_race.generation = ++g_race_generation;
        g_race.mode = 2;
        g_race.font_noted = true;
    }
    /* The VS race's load starts with its objects' tiles (vs_race_load): the last race's pieces
       go. Its other blocks follow in its order (race3_note_upload). */
    if (assets_race_vs()) {
        if (rom == 0x9B8125u) {
            memset(&g_race, 0, sizeof(g_race));
            g_race.generation = ++g_race_generation;
            g_race.mode = 3;
            g_race.obj_noted = ASSET_VS_OBJ_TILES;
        } else if (g_race.mode == 3) {
            g_race.obj_noted = (rom == 0x878E04u) ? ASSET_VS_OBJ_TILES_B : 0;
            g_race.vs_noted = (rom == 0x9B8080u) ? ASSET_VS_HUD_MAP
                            : (rom == 0x878C10u) ? ASSET_VS_HUD_TILES : 0;
        }
    }
    /* The race load's objects' tiles and the minimap dots: their uploads follow
       (assets_note_upload_at). */
    if ((assets_race_vector() && g_race.tile_set != 0)
        || (assets_race_two_view() && g_race.mode == 2 && g_race.has_font)) {
        g_race.obj_noted = (rom == 0x9D9F2Au) ? ASSET_RACE_OBJ_TILES
                         : (rom == 0x9CA04Fu) ? ASSET_RACE_OBJ_TILES_B
                         : (rom == 0x9C9093u) ? ASSET_RACE_OBJ_TILES_C
                         : (rom == 0x99B3D5u) ? ASSET_RACE_OBJ_DOTS : 0;
    }
    /* The ticker's font starts its load; any other unpacked stream ends the ticker's. */
    memset(&g_ticker, 0, sizeof(g_ticker));
    if (rom == 0x888601u) {
        g_ticker.font_noted = true;
    }
    /* $87:8190 is also the championship's first stream: it goes on to the championship's
       bookkeeping below; the shop's other streams end the championship's and the pre-race's. */
    if (shop_note_source(rom) && rom != 0x878190u) {
        memset(g_champ_streams_mask, 0, sizeof(g_champ_streams_mask));
        memset(g_champ_half, 0, sizeof(g_champ_half));
        memset(&g_racestart, 0, sizeof(g_racestart));
        return;
    }
    static const uint32_t champ_roms[5] = {
        0x878190u, 0x90C320u, 0x8786BEu, 0x8F83CCu, 0x988000u,
    };
    int half = port_current_task_half();
    for (unsigned i = 0; i < 5u; ++i) {
        if (rom == champ_roms[i]) {
            if (i == 0u && g_champ_streams_mask[half] == 0x1Fu) {
                /* Starting a fresh championship load on this half: reset its captured pieces. */
                g_champ_streams_mask[half] = 0u;
                memset(&g_champ_half[half], 0, sizeof(g_champ_half[half]));
            }
            if (i == 4u) {
                g_champ_half[half].bg_b_asset = ASSET_CHAMP_BG_OBJ_TILES_B;
            }
            g_champ_streams_mask[half] |= (uint8_t)(1u << i);
            return;
        }
    }
    /* A non-championship stream was unpacked (e.g. shop, ticker, or single-task menu):
       clear championship and pre-race loaded state so other screens are not misidentified. */
    memset(g_champ_streams_mask, 0, sizeof(g_champ_streams_mask));
    memset(g_champ_half, 0, sizeof(g_champ_half));
    memset(&g_racestart, 0, sizeof(g_racestart));
}

static bool copy_racestart_map_slice(uint16_t addr, uint32_t size, uint16_t base,
                                     uint8_t dst[RACESTART_MAP_BYTES], bool* done_flag) {
    if (addr >= base && (uint32_t)addr + size <= (uint32_t)base + RACESTART_MAP_BYTES) {
        memcpy(&dst[addr - base], &g_ram[0x10000u + (uint32_t)addr], size);
        if ((uint32_t)addr + size == (uint32_t)base + RACESTART_MAP_BYTES) {
            *done_flag = true;
        }
        return true;
    }
    return false;
}

static bool capture_racestart_piece(uint32_t src, uint32_t size) {
    if ((src >> 16) != 0x7Fu || size == 0u) {
        return false;
    }
    uint16_t addr = (uint16_t)(src & 0xFFFFu);
    if ((uint32_t)addr + size > 0x10000u) {
        return false;
    }
    if (addr == 0x0000u && size == 0x0800u
        && fnv1a_32(&g_ram[0x10000u], 0x0800u) == g_assets[ASSET_RACESTART_SHUTTER_MAP_A].hash) {
        memset(&g_racestart, 0, sizeof(g_racestart));
        g_racestart.has_shutter_a = true;
        return true;
    }
    if (addr == 0x0800u && size == 0x0800u
        && fnv1a_32(&g_ram[0x10800u], 0x0800u) == g_assets[ASSET_RACESTART_SHUTTER_MAP_B].hash) {
        g_racestart.has_shutter_b = true;
        return true;
    }
    if (!g_racestart.has_shutter_a || !g_racestart.has_shutter_b) {
        return false;
    }
    if (copy_racestart_map_slice(addr, size, 0xAE50u, g_racestart.bg1_left_map, &g_racestart.has_bg1_left)
        || copy_racestart_map_slice(addr, size, 0xCB10u, g_racestart.bg1_right_map, &g_racestart.has_bg1_right)
        || copy_racestart_map_slice(addr, size, 0xB550u, g_racestart.bg2_tl_map, &g_racestart.has_bg2_tl)
        || copy_racestart_map_slice(addr, size, 0x2000u, g_racestart.bg2_tr_map, &g_racestart.has_bg2_tr)
        || copy_racestart_map_slice(addr, size, 0xBD10u, g_racestart.bg3_left_map, &g_racestart.has_bg3_left)
        || copy_racestart_map_slice(addr, size, 0xC410u, g_racestart.bg3_right_map, &g_racestart.has_bg3_right)) {
        return true;
    }
    if (addr >= 0xD210u && (uint32_t)addr + size <= 0xD210u + 0x0600u) {
        /* BG3 tiles 2..97 sent blank (their second plane is streamed per frame): measured. */
        for (uint32_t k = 0; k < size; ++k) {
            if (g_ram[0x10000u + (uint32_t)addr + k] != 0u) {
                port_fatal("race_start: the planets' shadow tiles were not sent blank");
            }
        }
        return true;
    }
    if (addr >= 0x1000u && (uint32_t)addr + size <= 0x1000u + 0x0A00u) {
        if ((uint32_t)addr + size == 0x1000u + 0x0A00u
            && fnv1a_32(&g_ram[0x11000u], 0x0A00u) == g_assets[ASSET_CHAMP_OBJ_FONT].hash) {
            g_racestart.has_obj_font = true;
        }
        return true;
    }
    if (addr >= 0x2700u && (uint32_t)addr + size <= 0x2700u + 0x24E0u) {
        if ((uint32_t)addr + size == 0x2700u + 0x24E0u
            && fnv1a_32(&g_ram[0x12700u], 0x24E0u) == g_assets[ASSET_RACESTART_BG_TILES].hash) {
            g_racestart.has_bg_tiles = true;
        }
        return true;
    }
    if (addr >= 0x4BE0u && (uint32_t)addr + size <= 0x4BE0u + 0x1A40u) {
        if ((uint32_t)addr + size == 0x4BE0u + 0x1A40u
            && fnv1a_32(&g_ram[0x14BE0u], 0x1A40u) == g_assets[ASSET_RACESTART_OBJ_TILES].hash) {
            g_racestart.has_obj_tiles = true;
        }
        return true;
    }
    if (addr == 0x6620u && size == 0x0020u
        && fnv1a_32(&g_ram[0x16620u], 0x0020u) == g_assets[ASSET_RACESTART_BG3_TILES].hash) {
        g_racestart.has_bg3_tiles = true;
        return true;
    }
    return false;
}

/* A picture part now in place: what it covers of the parts in place goes; their other parts
   stay. */
static void shop_place_piece(shop_half_pieces* hp, shop_picture_piece np) {
    const uint16_t first = np.first_tile;
    const uint16_t end = (uint16_t)(first + np.count);
    shop_picture_piece kept[SHOP_MAX_PIECES * 2];
    int n = 0;
    for (int j = 0; j < hp->piece_count; ++j) {
        shop_picture_piece p = hp->piece[j];
        uint16_t pe = (uint16_t)(p.first_tile + p.count);
        if (pe <= first || p.first_tile >= end) {
            kept[n++] = p;
            continue;
        }
        if (p.first_tile < first) {
            shop_picture_piece l = p;
            l.count = (uint16_t)(first - p.first_tile);
            kept[n++] = l;
        }
        if (pe > end) {
            shop_picture_piece r = p;
            r.first_tile = end;
            r.count = (uint16_t)(pe - end);
            r.slice_tile = (uint16_t)(p.slice_tile + (end - p.first_tile));
            kept[n++] = r;
        }
    }
    kept[n++] = np;
    if (n > SHOP_MAX_PIECES) {
        port_fatal("shop: more item picture parts at once than measured");
    }
    memcpy(hp->piece, kept, (size_t)n * sizeof(kept[0]));
    hp->piece_count = n;
}

/* A level picture past its table (a password with a part at level 6 or more; the shop never
   sells past 5): shop_item_icon_from reads the upload's offset and size from row `level` of
   the list's 4-byte table at $81:BC16 / BC3A / BC5E / BCA6 / BC82 (rows 0-5 are the measured
   slices), so it sends whatever the list's area holds there, from object drawing 256 on, in the
   NMI's $0C00 pieces (decomp shop_parts6.txt: Engine, $21C4/$22AE). Kept as sent (the bytes
   at the upload), as the original shows them. Drawings past 511 land in video memory the shop
   never shows (its backgrounds are at words 0-$1FFF, its maps at $3000/$3400): not kept. */
static bool shop_note_level_past_table(shop_half_pieces* hp, int half, uint16_t off,
                                       const uint8_t* ptr, uint32_t size) {
    static const uint16_t tables[5] = {0xBC16u, 0xBC3Au, 0xBC5Eu, 0xBCA6u, 0xBC82u};
    /* The half's task: D = $0100 (player 1) or $0200 (player 2), its area base at D+$5E. */
    const uint16_t dp = (uint16_t)(0x0100u + 0x0100u * (unsigned)half);
    if (rd16((uint16_t)(dp + 0x5Eu)) != (uint16_t)(half ? 0x8000u : 0x0000u)) {
        return false;
    }
    for (int t = 0; t < 5; ++t) {
        /* only the row of the level the game holds for this list ($0393 + list + D+$94) */
        const uint32_t row = rd8((uint16_t)(0x0393u + (unsigned)t + rd16((uint16_t)(dp + 0x94u)))) & 0x7Fu;
        if (row < 6u) {
            continue;
        }
        {
            const uint32_t ro = bus_rd16(tg3000_rom(0x810000u + tables[t]) + 4u * row);
            const uint32_t rs = bus_rd16(tg3000_rom(0x810000u + tables[t] + 2u) + 4u * row);
            if (off < ro || off >= ro + rs || ((off - ro) % 0x0C00u) != 0u) {
                continue;
            }
            const uint32_t at = off - ro;
            if (size != ((rs - at) < 0x0C00u ? (rs - at) : 0x0C00u)) {
                continue;
            }
            const uint32_t first = SHOP_RAW_FIRST_TILE + at / 32u;
            if (first >= SHOP_RAW_FIRST_TILE + SHOP_RAW_TILES) {
                return true; /* all of it past drawing 511 */
            }
            uint32_t count = size / 32u;
            if (first + count > SHOP_RAW_FIRST_TILE + SHOP_RAW_TILES) {
                count = SHOP_RAW_FIRST_TILE + SHOP_RAW_TILES - first;
            }
            memcpy(&hp->raw[(first - SHOP_RAW_FIRST_TILE) * 32u], ptr, count * 32u);
            hp->raw_gen++;
            shop_picture_piece np = {SHOP_PIECE_RAW, (uint16_t)first, (uint16_t)count,
                                     (uint16_t)(first - SHOP_RAW_FIRST_TILE)};
            shop_place_piece(hp, np);
            return true;
        }
    }
    return false;
}

/* An item's panel picture the slice table does not hold (a password's part past level 5 asks for
   a row the shop never sells): shop_item_dispatch_panel takes the entry (D+$4A << 4) +
   $81:A892[D+$48 * 2], its panel routine at $81:A899 + entry and its pictures at $81:A89B +
   entry; each panel routine uploads the pairs (offset, size) at $81:A892 + pictures + 0 / 4 to
   video word D+$5C + its own address. Accepted only when the upload is that pair (whole or a
   32-byte-aligned part) and its bytes are the list's unpacked block's there; kept as sent. */
static bool shop_note_panel_picture(shop_half_pieces* hp, int half, uint16_t off, const uint8_t* ptr,
                                    uint32_t size) {
    const uint16_t dp = (uint16_t)(0x0100u + 0x0100u * (unsigned)half);
    const uint16_t entry = (uint16_t)((rd16((uint16_t)(dp + 0x4Au)) << 4)
                                      + bus_rd16(0x81A892u + (uint32_t)(uint16_t)(rd16((uint16_t)(dp + 0x48u)) << 1)));
    const uint16_t routine = bus_rd16(0x81A899u + entry);
    const uint16_t pictures = bus_rd16(0x81A89Bu + entry);
    static const struct { uint16_t routine, vram0, vram4; } k_panels[7] = {
        {0x9C47u, 0x11E0u, 0x1780u}, {0x9C85u, 0x1260u, 0x1120u}, {0x9CC3u, 0x1240u, 0x1120u},
        {0x9D02u, 0x1340u, 0x1140u}, {0x9D41u, 0x1560u, 0x1400u}, {0x9D80u, 0x1000u, 0u},
        {0x9D9Eu, 0x1140u, 0u},
    };
    for (int r = 0; r < 7; ++r) {
        if (k_panels[r].routine != routine) {
            continue;
        }
        for (unsigned pair = 0; pair < 2u; ++pair) {
            const uint16_t vram = pair == 0u ? k_panels[r].vram0 : k_panels[r].vram4;
            if (vram == 0u) {
                continue;
            }
            const uint32_t at = 0x81A892u + (uint16_t)(pictures + 4u * pair);
            const uint32_t po = bus_rd16(at), ps = bus_rd16(at + 2u);
            if (off < po || (uint32_t)off + size > po + ps || ((off - po) & 0x1Fu) != 0u || (size & 0x1Fu) != 0u
                || vram < 0x1000u) {
                continue;
            }
            bool from_block = false;
            for (int k = 0; k < SHOP_SLICE_COUNT && !from_block; ++k) {
                const asset_entry* b = &g_assets[g_shop_slices[k].block];
                from_block = (uint32_t)off + size <= b->size && memcmp(ptr, &b->data[off], size) == 0;
            }
            const uint32_t first = SHOP_RAW_FIRST_TILE + (vram - 0x1000u) / 16u + (off - po) / 32u;
            const uint32_t count = size / 32u;
            if (!from_block || first + count > SHOP_RAW_FIRST_TILE + SHOP_RAW_TILES) {
                continue;
            }
            memcpy(&hp->raw[(first - SHOP_RAW_FIRST_TILE) * 32u], ptr, count * 32u);
            hp->raw_gen++;
            shop_picture_piece np = {SHOP_PIECE_RAW, (uint16_t)first, (uint16_t)count,
                                     (uint16_t)(first - SHOP_RAW_FIRST_TILE)};
            shop_place_piece(hp, np);
            return true;
        }
    }
    return false;
}

/* The shop's pieces, by WRAM source and size (the half by the source's base, $7F:0000 or
   $7F:8000: both tasks' uploads are sent from task 1's frame code). */
static bool capture_shop_piece(uint32_t src, uint32_t size) {
    if (!g_shop_slices_ok || g_shop_streams != SHOP_STREAMS_ALL || (src >> 16) != 0x7Fu) {
        return false;
    }
    uint16_t addr = (uint16_t)(src & 0xFFFFu);
    if ((uint32_t)addr + size > 0x10000u) {
        return false;
    }
    int half = (addr >= 0x8000u) ? 1 : 0;
    uint16_t rel = (uint16_t)(addr - (half ? 0x8000u : 0x0000u));
    const uint8_t* ptr = &g_ram[0x10000u + (uint32_t)addr];
    shop_half_pieces* hp = &g_shop_half[half];
    if (rel == 0x0000u && size == g_assets[ASSET_SHOP_BG2_MAP].size && hp->bg2_map_noted
        && fnv1a_32(ptr, size) == g_assets[ASSET_SHOP_BG2_MAP].hash) {
        hp->bg2_map_sent = true;
        return true;
    }
    if (rel == 0x0000u && size == SHOP_BG1_MAP_BYTES) {
        memcpy(hp->bg1_map, ptr, SHOP_BG1_MAP_BYTES);
        hp->has_bg1_map = true;
        return true;
    }
    if (rel == 0x0700u && size == SHOP_NOISE_TILES_BYTES) {
        memcpy(hp->noise_tiles, ptr, SHOP_NOISE_TILES_BYTES);
        hp->has_noise_tiles = true;
        hp->noise_gen++;
        return true;
    }
    if (rel >= 0x0900u && rel < 0x8000u && port_split_active() && port_nmi_hook() == 0xB97Bu) {
        /* An item picture, whole or the part the upload budget let through: the slice that
           holds these bytes at this offset, in the block they came from. */
        uint16_t off = (uint16_t)(rel - 0x0900u);
        for (int k = 0; k < SHOP_SLICE_COUNT; ++k) {
            const shop_picture_slice* sl = &g_shop_slices[k];
            const asset_entry* b = &g_assets[sl->block];
            if (off < sl->offset || (uint32_t)off + size > (uint32_t)sl->offset + sl->size
                || ((off - sl->offset) & 0x1Fu) != 0u || (size & 0x1Fu) != 0u
                || memcmp(ptr, &b->data[off], size) != 0
                /* the whole slice as this half's list holds it: equal bytes in another list's
                   block (a blank stretch) do not make it this list's */
                || (uint32_t)(half ? 0x8900u : 0x0900u) + sl->offset + sl->size > 0x10000u
                || memcmp(&g_ram[0x10000u + (half ? 0x8900u : 0x0900u) + sl->offset],
                          &b->data[sl->offset], sl->size) != 0) {
                continue;
            }
            uint16_t first = (uint16_t)(sl->first_tile + (off - sl->offset) / 32u);
            shop_picture_piece np = {k, first, (uint16_t)(size / 32u),
                                     (uint16_t)((off - sl->offset) / 32u)};
            shop_place_piece(hp, np);
            return true;
        }
        if (shop_note_level_past_table(hp, half, off, ptr, size)) {
            return true;
        }
        if (shop_note_panel_picture(hp, half, off, ptr, size)) {
            return true;
        }
        char msg[128];
        snprintf(msg, sizeof(msg), "shop: an item picture not measured ($7F:%04X, %u bytes)",
                 (unsigned)addr, (unsigned)size);
        port_fatal(msg);
    }
    if (port_split_active() && port_nmi_hook() == 0xB97Bu) {
        /* Nothing else was measured from $7F while the shop runs (a map or the static's tiles
           split by the upload budget would land here). */
        char msg[128];
        snprintf(msg, sizeof(msg), "shop: an upload not measured ($7F:%04X, %u bytes)",
                 (unsigned)addr, (unsigned)size);
        port_fatal(msg);
    }
    return false;
}

static bool match_champ_wram_asset(uint16_t addr, int id) {
    size_t sz = g_assets[id].size;
    if (sz == 0u || (uint32_t)addr + sz > 0x10000u) {
        return false;
    }
    return fnv1a_32(&g_ram[0x10000u + (uint32_t)addr], sz) == g_assets[id].hash;
}

static bool capture_champ_piece(uint32_t src, uint32_t size) {
    if ((src >> 16) != 0x7Fu) {
        return false;
    }
    uint16_t addr = (uint16_t)(src & 0xFFFFu);
    int half = (addr >= 0x8000u) ? 1 : 0;
    if (g_champ_streams_mask[half] != 0x1Fu) {
        return false;
    }
    uint16_t rel = (uint16_t)(addr - (half ? 0x8000u : 0x0000u));
    const uint8_t* ptr = &g_ram[0x10000u + (uint32_t)addr];
    champ_half_pieces* hp = &g_champ_half[half];

    if (rel == 0x0000u && size == CHAMP_MAP_BYTES) {
        memcpy(hp->bg1_map, ptr, CHAMP_MAP_BYTES);
        hp->has_bg1_map = true;
        return true;
    }
    if (rel == 0x0800u && size == CHAMP_MAP_BYTES) {
        memcpy(hp->bg2_map, ptr, CHAMP_MAP_BYTES);
        hp->has_bg2_map = true;
        return true;
    }
    if (rel == 0x0800u && size == CHAMP_PANEL_ROWS_BYTES) {
        memcpy(hp->bg2_panel_rows, ptr, CHAMP_PANEL_ROWS_BYTES);
        hp->has_bg2_panel_rows = true;
        return true;
    }
    if (rel == 0x08C4u && size == CHAMP_SUBMENU_PATCH_BYTES) {
        memcpy(&hp->bg2_map[0x00C4u], ptr, CHAMP_SUBMENU_PATCH_BYTES);
        memcpy(&hp->bg2_panel_rows[0x00C4u], ptr, CHAMP_SUBMENU_PATCH_BYTES);
        return true;
    }
    if (rel == 0x2000u) {
        static const int sub_bg_ids[3] = {
            ASSET_CHAMP_NAME_BG_TILES,
            ASSET_CHAMP_CTRL_BG_TILES,
            ASSET_CHAMP_GEARS_BG_TILES,
        };
        for (int i = 0; i < 3; ++i) {
            if (match_champ_wram_asset(addr, sub_bg_ids[i])) {
                hp->bg_b_asset = sub_bg_ids[i];
                return true;
            }
        }
    }
    if (rel == 0x2800u && match_champ_wram_asset(addr, ASSET_CHAMP_BG_OBJ_TILES_B)) {
        hp->bg_b_asset = ASSET_CHAMP_BG_OBJ_TILES_B;
        return true;
    }
    if (rel == 0x4000u && match_champ_wram_asset(addr, ASSET_CHAMP_GEARS_OBJ_TILES)) {
        hp->has_gears_obj_tiles = true;
        return true;
    }
    if (rel == 0x0000u && size == CHAMP_NOISE_TILES_BYTES) {
        memcpy(hp->noise_tiles, ptr, CHAMP_NOISE_TILES_BYTES);
        hp->has_noise_tiles = true;
        hp->noise_gen++;
        return true;
    }
    if (size == CHAMP_FIRE_BAND_BYTES && rel >= 0x11C0u && rel <= 0x21C0u
        && ((rel - 0x11C0u) & 0x01FFu) == 0u) {
        memcpy(hp->fire_band, ptr, CHAMP_FIRE_BAND_BYTES);
        hp->has_fire_band = true;
        return true;
    }
    return false;
}

/* ---- The one-player race (assets.h, race_pieces) ---- */

/* Which race's NMI the vector names: 1 the one-player race's ($85:8377), 2 mode 1's ($85:8AF2,
   the two-view race), 0 neither. */
static int race_vec(void) {
    if (g_ram[0x0000u] == 0x5Cu && g_ram[0x0003u] == 0x83u
        && ((g_ram[0x0001u] == 0x21u && g_ram[0x0002u] == 0x97u)
            || (g_ram[0x0001u] == 0x23u && g_ram[0x0002u] == 0x86u))) {
        return 3; /* the VS race's NMI, or the race wrapper's (only the VS load sends under it) */
    }
    if (g_ram[0x0000u] != 0x5Cu || g_ram[0x0003u] != 0x85u) {
        return 0;
    }
    if (g_ram[0x0001u] == 0x77u && g_ram[0x0002u] == 0x83u) {
        return 1;
    }
    if (g_ram[0x0001u] == 0xF2u && g_ram[0x0002u] == 0x8Au) {
        return 2;
    }
    return 0;
}

bool assets_race_vector(void) {
    return race_vec() == 1;
}

bool assets_race_two_view(void) {
    return race_vec() == 2;
}

bool assets_race_vs(void) {
    return race_vec() == 3;
}

void assets_race_set_view(int view) {
    g_race_view = view;
}

static void race_fatal(const char* what, unsigned v) {
    char msg[160];
    snprintf(msg, sizeof(msg), "race: %s (0x%X)", what, v);
    port_fatal(msg);
}

/* The track's tile set made planar (tiles_planar_upload_5fe0): an upload from $7F whose pixels
   equal the 9 unpacked sets' (packed, two pixels a byte) at the same offset. More than one set
   can match (KRAZ, track $2A: one tile at $420, the same in sets 0 and 6), so every matching set
   stays a candidate and the map slices after it narrow them (race_note_upload). `fresh`: the
   one-player load starts here (the last race's pieces go); mode 1's started at its font. */
static bool race_match_tile_set(uint16_t addr, uint32_t size, bool fresh) {
    static uint8_t sent[0x2000u * 2u];
    static uint8_t want[0x2000u * 2u];
    if ((size & 0x1Fu) != 0u || size == 0u || size > 0x2000u || (addr & 0x1Fu) != 0u) {
        return false;
    }
    size_t ntiles = size / 32u;
    convert_tiles_4bpp(&g_ram[0x10000u + addr], ntiles, sent);
    uint16_t candidates = 0;
    int first = 0;
    for (int id = ASSET_RACE_TRACK_SET_0; id <= ASSET_RACE_TRACK_SET_8; ++id) {
        const asset_entry* a = &g_assets[id];
        if (a->data == NULL || (size_t)addr + size > a->size) {
            continue;
        }
        convert_tiles_4bpp_packed(&a->data[addr], ntiles, want);
        if (memcmp(sent, want, ntiles * 64u) == 0) {
            candidates = (uint16_t)(candidates | (1u << (id - ASSET_RACE_TRACK_SET_0)));
            if (first == 0) {
                first = id;
            }
        }
    }
    if (candidates == 0u) {
        return false;
    }
    if (fresh) {
        memset(&g_race, 0, sizeof(g_race));
        g_race.generation = ++g_race_generation;
        g_race.mode = 1;
    }
    g_race.tile_set = first;
    g_race.set_candidates = candidates;
    g_race.tile_offset = addr;
    g_race.tile_count = (uint16_t)ntiles;
    return true;
}

/* track_backdrop_load's five uploads, the next ones after the HUD map (race_load's order): the
   road's tiles (an upload from $7F equal to the unpacked $98:9FEB at that offset), BG1's two map
   slices (the block's bytes at their offsets), then BG2's: the same two offsets, each word as
   the routine rewrites it in place over the $600 words from the first slice on (priority
   cleared, palette + 1), kept as sent. Anything else here stops: it was never measured. */
static bool race_note_road(uint32_t src, uint32_t size) {
    const asset_entry* a = &g_assets[ASSET_RACE_BACKDROP];
    const uint16_t addr = (uint16_t)(src & 0xFFFFu);
    if ((src >> 16) != 0x7Fu || a->data == NULL || (size_t)addr + size > a->size) {
        race_fatal("the road's block upload not from the unpacked $98:9FEB: source", src);
    }
    const uint8_t* sent = &g_ram[0x10000u + addr];
    int k = g_race.road_sent;
    if (k == 0) {
        if (size == 0u || (size & 0x1Fu) != 0u || memcmp(sent, &a->data[addr], size) != 0) {
            race_fatal("the road's tiles not sent as unpacked: size", size);
        }
        g_race.road_tile_offset = addr;
        g_race.road_tile_count = (uint16_t)(size / 32u);
    } else if (k <= 2) {
        if (size != RACE_ROAD_MAP_BYTES || memcmp(sent, &a->data[addr], size) != 0) {
            race_fatal("the road's map rows not sent as unpacked: size", size);
        }
        g_race.road_map_offset[k - 1] = addr;
        memcpy(g_race.road_map[k - 1], sent, RACE_ROAD_MAP_BYTES);
    } else {
        const uint16_t first = g_race.road_map_offset[0];
        if (size != RACE_ROAD_MAP_BYTES || addr != g_race.road_map_offset[k - 3]) {
            race_fatal("BG2's road map rows not sent as measured: $7F", addr);
        }
        for (uint32_t i = 0; i < size; i += 2u) {
            uint16_t at = (uint16_t)(addr + i);
            uint16_t w = (uint16_t)(a->data[at] | (a->data[at + 1u] << 8));
            if ((uint16_t)(at - first) < 2u * RACE_ROAD_MAP_BYTES) {
                w = (uint16_t)((w & 0xDFFFu) + 0x0400u);
            }
                if (sent[i] != (uint8_t)w || sent[i + 1u] != (uint8_t)(w >> 8)) {
                race_fatal("BG2's road map rows differ from BG1's rewritten at $7F", at);
            }
        }
        memcpy(g_race.road_map[k - 1], sent, RACE_ROAD_MAP_BYTES);
    }
    g_race.road_sent = k + 1;
    return true;
}

/* track_tiles_load's four uploads after the tile set: the map slices, in its order; each keeps
   the candidate sets it matches. */
static bool race_note_map_slice(uint32_t src, uint32_t size) {
    const uint16_t addr = (uint16_t)(src & 0xFFFFu);
    {
        if ((src >> 16) != 0x7Fu || size != RACE_MAP_SLICE_BYTES) {
            race_fatal("the track's map rows not sent as measured: $7F upload of size", size);
        }
        uint16_t kept = 0;
        int first = 0;
        for (int id = ASSET_RACE_TRACK_SET_0; id <= ASSET_RACE_TRACK_SET_8; ++id) {
            const asset_entry* c = &g_assets[id];
            if ((g_race.set_candidates & (1u << (id - ASSET_RACE_TRACK_SET_0))) == 0u
                || c->data == NULL || (size_t)addr + size > c->size
                || memcmp(&g_ram[0x10000u + addr], &c->data[addr], size) != 0) {
                continue;
            }
            kept = (uint16_t)(kept | (1u << (id - ASSET_RACE_TRACK_SET_0)));
            if (first == 0) {
                first = id;
            }
        }
        if (kept == 0u) {
            race_fatal("the track's map rows match no candidate tile set: $7F", addr);
        }
        g_race.set_candidates = kept;
        g_race.tile_set = first;
        memcpy(g_race.map[g_race.maps_sent], &g_ram[0x10000u + addr], RACE_MAP_SLICE_BYTES);
        if (g_race.maps_sent == 3 && (kept & (uint16_t)(kept - 1u)) != 0u) {
            race_fatal("the track's tile set still not one after its map slices: candidates", kept);
        }
        g_race.maps_sent++;
        return true;
    }
}

/* The HUD font sent from $7F:0000 after its note: the unpacked $8F:85F5. */
static void race_note_font(uint32_t src, uint32_t size) {
    g_race.font_noted = false;
    if (src != 0x7F0000u || size != g_assets[ASSET_RACE_HUD_FONT].size
        || fnv1a_32(&g_ram[0x10000u], size) != g_assets[ASSET_RACE_HUD_FONT].hash) {
        race_fatal("the HUD font $8F:85F5 not sent as unpacked: size", size);
    }
    g_race.has_font = true;
}

/* An unpacked HUD map block as sent from $7F:0000, `words` of it from word 0: all but the
   load's patches (the laps-total digit at word $3C, the minimap's 5x5 block at rows 4-8,
   columns 24-28: race_load's and mode1_load's) checked against the block. */
static void race_check_hud_map(int asset, uint32_t words, const char* what) {
    const asset_entry* a = &g_assets[asset];
    if (a->data == NULL || a->size < 2u * words) {
        race_fatal("the HUD map block is short", a->data == NULL ? 0u : (unsigned)a->size);
    }
    for (unsigned w = 0; w < words; ++w) {
        unsigned r = w / 32u, c = w % 32u;
        bool patched = (w == 0x3Cu) || (r >= 4u && r <= 8u && c >= 24u && c <= 28u);
        if (!patched && memcmp(&g_ram[0x10000u + 2u * w], &a->data[2u * w], 2u) != 0) {
            race_fatal(what, w);
        }
    }
}

static bool race_note_road(uint32_t src, uint32_t size);

/* Mode 1's load (mode1_load, after its font's note: notes/race/MODE1.md), in its order: the font;
   the objects' tiles (assets_note_upload_at); the HUD map's two halves (the unpacked $8F:852E,
   14 rows, patched as the race's, to $7C00 then $7DC0); track_backdrop_load's five; the two
   minimap copies from $7E:217C (not kept: the NMIs send the minimap); the dots
   (assets_note_upload_at); then track_tiles_load (the tile set, its four map slices). Then the
   markers' run (race_word_run_done). After it, as the NMIs and the split send them: the HUD's two
   players (52 words and two strips, 49 words and two strips), the colours, the sprite tables.
   Anything else stops. */
static bool race2_note_upload(uint32_t src, uint32_t size) {
    if (g_race.mode != 2) {
        return false; /* before its font's note (the screen's image) */
    }
    uint32_t wi = 0;
    const bool wram = bus_wram(src, &wi);
    const uint16_t addr = (uint16_t)(src & 0xFFFFu);
    if (!g_race.has_font) {
        if (!g_race.font_noted) {
            race_fatal("mode 1's load: an upload before its font: source", src);
        }
        race_note_font(src, size);
        return true;
    }
    if (g_race.hud_maps_sent < 2) {
        if (src != 0x7F0000u || size != RACE_HUD_MAP_BYTES / 2u) {
            race_fatal("mode 1's load: not its HUD map half after the font: size", size);
        }
        race_check_hud_map(ASSET_RACE_HUD_MAP_M1, RACE_HUD_MAP_BYTES / 4u,
                           "mode 1's HUD map sent differs from $8F:852E at word");
        memcpy(&g_race.hud_map[g_race.hud_maps_sent * (RACE_HUD_MAP_BYTES / 2u)], &g_ram[0x10000u],
               RACE_HUD_MAP_BYTES / 2u);
        if (++g_race.hud_maps_sent == 2) {
            g_race.has_hud_map = true;
        }
        return true;
    }
    if (g_race.road_sent < 5) {
        return race_note_road(src, size);
    }
    if (g_race.tile_set == 0) {
        if (src == 0x7E217Cu && size == RACE_MINIMAP_BYTES) {
            return true;
        }
        if ((src >> 16) == 0x7Fu && (uint32_t)addr + size <= 0x10000u
            && race_match_tile_set(addr, size, false)) {
            return true;
        }
        race_fatal("mode 1's load: not its track's tile set after the road: source", src);
    }
    if (g_race.maps_sent < 4) {
        return race_note_map_slice(src, size);
    }
    if (!g_race.has_markers) {
        race_fatal("mode 1's load: an upload before its markers: source", src);
    }
    /* mode1_hud_draw: player 1's strips ($7E:4E61/$4E7B), player 2's ($7E:4E95/$4EAF), each
       pair $83:A5A4/$A5BE while that player's message flashes; each after its words. */
    const int step = g_race.hud_step;
    if (size == RACE_STRIP_BYTES && (step == 1 || step == 4)
        && (src == (step == 1 ? 0x7E4E61u : 0x7E4E95u) || src == tg3000_rom(0x83A5A4u))) {
        uint8_t* dst = (step == 1) ? g_race.strip[0] : g_race.strip2[0];
        for (uint32_t k = 0; k < RACE_STRIP_BYTES; ++k) {
            dst[k] = wram ? g_ram[wi + k] : rom8(src + k);
        }
        if (step == 1) {
            memcpy(g_race.hud, g_race.hud_pending_words, sizeof(g_race.hud));
            g_race.has_hud = true;
        } else {
            memcpy(g_race.hud2, g_race.hud2_pending_words, sizeof(g_race.hud2));
            g_race.has_hud2 = true;
        }
        g_race.hud_step = step + 1;
        return true;
    }
    if (size == RACE_STRIP_BYTES && (step == 2 || step == 5)
        && (src == (step == 2 ? 0x7E4E7Bu : 0x7E4EAFu) || src == tg3000_rom(0x83A5A4u) + 0x1Au)) {
        uint8_t* dst = (step == 2) ? g_race.strip[1] : g_race.strip2[1];
        for (uint32_t k = 0; k < RACE_STRIP_BYTES; ++k) {
            dst[k] = wram ? g_ram[wi + k] : rom8(src + k);
        }
        if (step == 2) {
            g_race.has_strips = true;
            g_race.hud_step = 3;
        } else {
            g_race.has_strips2 = true;
            g_race.hud_step = 0;
        }
        return true;
    }
    if (step != 0) {
        race_fatal("mode 1's HUD: its runs and strips not in their order: source", src);
    }
    return false;
}

/* The video word of the upload being noted (assets_note_upload_at is always told first). */
static uint16_t g_upload_vram_word;

/* The VS race's message rows (vs_hud_draw): per player two 13-word rows to fixed cells, from its
   WRAM rows ($7E:4E61/$4E95/$4EC9/$4EFD and +$1A) or the blank pair $83:A3DD/$A3F7. */
static const uint16_t k_vs_rows[4][2] = {
    {0x7CA1u, 0x7CC1u}, {0x7CB2u, 0x7CD2u}, {0x7E61u, 0x7E81u}, {0x7E72u, 0x7E92u}};
static const uint16_t k_vs_row_src[4] = {0x4E61u, 0x4E95u, 0x4EC9u, 0x4EFDu};

/* The VS race's load (vs_race_load, after its objects' tiles: notes/race/VS.md), in its order:
   track_backdrop_load's five (BG1's road map at $3000/$3400, BG2's at $7400/$7800); the second
   objects' block (assets_note_upload_at); track_tiles_load (the tile set, its four map slices);
   the HUD map ($9B:8080 to $7C00) and the HUD tiles ($87:8C10 to $57A0), each announced. Then, as
   vs_hud_draw sends them, the message rows. Anything else stops. */
static bool race3_note_upload(uint16_t vram_word, uint32_t src, uint32_t size) {
    if (g_race.mode != 3) {
        return false; /* before its first block's note */
    }
    if (g_race.road_sent < 5) {
        return race_note_road(src, size);
    }
    const uint16_t addr = (uint16_t)(src & 0xFFFFu);
    if (g_race.tile_set == 0) {
        if ((src >> 16) == 0x7Fu && (uint32_t)addr + size <= 0x10000u
            && race_match_tile_set(addr, size, false)) {
            return true;
        }
        race_fatal("the VS race's load: not its track's tile set after the road: source", src);
    }
    if (g_race.maps_sent < 4) {
        return race_note_map_slice(src, size);
    }
    const int noted = g_race.vs_noted;
    g_race.vs_noted = 0;
    if (noted == ASSET_VS_HUD_MAP || noted == ASSET_VS_HUD_TILES) {
        const asset_entry* a = &g_assets[noted];
        const uint16_t want_at = noted == ASSET_VS_HUD_MAP ? 0x7C00u : 0x57A0u;
        const uint32_t want_size = noted == ASSET_VS_HUD_MAP ? RACE_HUD_MAP_BYTES : RACE_VS_TILE_BYTES;
        if (src != 0x7F0000u || vram_word != want_at || size != want_size || a->data == NULL
            || a->size < size || memcmp(&g_ram[0x10000u], a->data, size) != 0) {
            race_fatal("the VS race's HUD block not sent as unpacked: video word", vram_word);
        }
        if (noted == ASSET_VS_HUD_MAP) {
            for (unsigned i = 0; i < 32u * 32u; ++i) {
                g_race.vs_map[i] = i < size / 2u
                    ? (uint16_t)(g_ram[0x10000u + 2u * i] | (g_ram[0x10000u + 2u * i + 1u] << 8)) : 0u;
            }
            g_race.has_hud_map = true;
        } else {
            memcpy(g_race.vs_tiles, &g_ram[0x10000u], RACE_VS_TILE_BYTES);
            g_race.vs_has_tiles = true;
            /* Object tile $1FF of each pair's second table (the top views' at word $1000, the
               bottom views' at $2000: video words $1FF0-$1FFF and $2FF0-$2FFF). No VS upload writes
               them (they all end at $1FF0 or $2FF0), yet the DSP-4's 16x16 crest mask at tile $1EE reaches
               tile $1FF as its bottom-right quarter. On the cartridge both ranges hold what the last
               clear_vram left, zeros: transparent (decomp request AN, measured on its bench over
               vs_race.txt; DECISIONS "VS track 6"). The VS race only; an upload there would still
               replace them. */
            static const uint16_t k_mask_quarter[2] = {0x1FF0u, 0x2FF0u};
            for (unsigned q = 0; q < 2u; ++q) {
                for (unsigned w = k_mask_quarter[q]; w < k_mask_quarter[q] + 16u; ++w) {
                    if (!g_race.obj_have[w]) {
                        g_race.obj_gfx[2u * w] = 0u;
                        g_race.obj_gfx[2u * w + 1u] = 0u;
                        g_race.obj_have[w] = 1u;
                    }
                }
            }
            printf("race: the VS race's pieces loaded (load %u)\n", (unsigned)g_race.generation);
            fflush(stdout);
        }
        return true;
    }
    if (!g_race.has_hud_map || !g_race.vs_has_tiles) {
        race_fatal("the VS race's load: an upload before its HUD's blocks: source", src);
    }
    if (size == 0x1Au) {
        for (unsigned p = 0; p < 4u; ++p) {
            for (unsigned k = 0; k < 2u; ++k) {
                if (vram_word != k_vs_rows[p][k]) {
                    continue;
                }
                const uint32_t own = 0x7E0000u + k_vs_row_src[p] + 0x1Au * k;
                const uint32_t blank = tg3000_rom(0x83A3DDu) + 0x1Au * k;
                if (src != own && src != blank) {
                    race_fatal("a VS message row not from its player's rows or the blank pair: source", src);
                }
                for (unsigned i = 0; i < 13u; ++i) {
                    g_race.vs_map[vram_word - 0x7C00u + i] = bus_rd16(src + 2u * i);
                }
                return true;
            }
        }
    }
    race_fatal("the VS race: an upload not measured: video word", vram_word);
    return false;
}

/* vs_hud_draw's words, in its order (decomp race_frame.c): per player a 6-word bar, 3 words, a
   6-word count, then the progress strip's word at the address its pointer names. */
static const uint16_t k_vs_hud[4][4] = {
    /* bar, words, count, the strip pointer */
    {0x7C21u, 0x7D81u, 0x7C28u, 0x00A4u},
    {0x7C32u, 0x7D92u, 0x7C39u, 0x00ACu},
    {0x7DE1u, 0x7F41u, 0x7DE8u, 0x00A6u},
    {0x7DF2u, 0x7F52u, 0x7DF9u, 0x00AEu},
};

bool assets_note_vs_word(uint16_t vram_word, uint16_t value) {
    if (!assets_race_vs() || g_race.mode != 3) {
        return false;
    }
    if (!g_race.has_hud_map || !g_race.vs_has_tiles) {
        race_fatal("the VS race: a video word before its HUD's blocks: video word", vram_word);
    }
    const int p = g_race.vs_word / 16, k = g_race.vs_word % 16;
    uint16_t want;
    if (k < 6) {
        want = (uint16_t)(k_vs_hud[p][0] + k);
    } else if (k < 9) {
        want = (uint16_t)(k_vs_hud[p][1] + (k - 6));
    } else if (k < 15) {
        want = (uint16_t)(k_vs_hud[p][2] + (k - 9));
    } else {
        want = rd16(k_vs_hud[p][3]);
    }
    if (vram_word != want) {
        race_fatal("a VS HUD word not where vs_hud_draw's order puts it: video word", vram_word);
    }
    if (k < 15) {
        g_race.vs_map[vram_word - 0x7C00u] = value;
    } else {
        const uint32_t i = (uint32_t)(vram_word - 0x57A0u);
        if (vram_word < 0x57A0u || i >= 0xE0u) {
            race_fatal("the VS progress strip's word outside $57A0-$587F", vram_word);
        }
        g_race.vs_tiles[2u * i] = (uint8_t)(value & 0xFFu);
        g_race.vs_tiles[2u * i + 1u] = (uint8_t)(value >> 8);
    }
    if (++g_race.vs_word == 64) {
        g_race.vs_word = 0;
        g_race.vs_has_hud = true;
    }
    return true;
}

static bool race_note_upload(uint32_t src, uint32_t size) {
    const int vec = race_vec();
    if (vec == 0 || (g_race.mode != 0 && g_race.mode != vec)) {
        /* Not in a race (an upload under another screen's NMI), or the other race's: the last
           race's pieces go. */
        if (g_race.mode != 0) {
            memset(&g_race, 0, sizeof(g_race));
        }
        if (vec == 0) {
            return false;
        }
    }
    if (vec == 2) {
        return race2_note_upload(src, size);
    }
    if (vec == 3) {
        return race3_note_upload(g_upload_vram_word, src, size);
    }
    uint32_t wi = 0;
    const bool wram = bus_wram(src, &wi);
    const uint16_t addr = (uint16_t)(src & 0xFFFFu);
    if (g_race.tile_set == 0) {
        /* A race's load starts with its track's tile set (track_tiles_load's first upload). */
        if ((src >> 16) == 0x7Fu && (uint32_t)addr + size <= 0x10000u) {
            return race_match_tile_set(addr, size, true);
        }
        return false;
    }
    if (g_race.maps_sent < 4) {
        return race_note_map_slice(src, size);
    }
    if (g_race.font_noted && !g_race.has_font) {
        race_note_font(src, size);
        return true;
    }
    if (g_race.has_font && !g_race.has_hud_map && src == 0x7F0000u && size == RACE_HUD_MAP_BYTES) {
        /* The unpacked $87:8B3D, patched by race_load. */
        race_check_hud_map(ASSET_RACE_HUD_MAP, RACE_HUD_MAP_BYTES / 2u,
                           "the HUD map sent differs from $87:8B3D at word");
        memcpy(g_race.hud_map, &g_ram[0x10000u], RACE_HUD_MAP_BYTES);
        g_race.has_hud_map = true;
        return true;
    }
    if (!g_race.has_hud_map) {
        return false;
    }
    if (g_race.road_sent < 5) {
        return race_note_road(src, size);
    }
    /* The HUD's strips (race_hud_draw, after its 52 words): $7E:4E61/$4E7B, or $83:A5A4/$A5BE
       while the message flashes. */
    if (size == RACE_STRIP_BYTES && (src == 0x7E4E61u || src == tg3000_rom(0x83A5A4u))) {
        if (!g_race.hud_pending) {
            race_fatal("a HUD strip without the HUD's 52 words before it", src);
        }
        memcpy(g_race.hud, g_race.hud_pending_words, sizeof(g_race.hud));
        g_race.hud_pending = false;
        g_race.has_hud = true;
        for (uint32_t k = 0; k < RACE_STRIP_BYTES; ++k) {
            g_race.strip[0][k] = wram ? g_ram[wi + k] : rom8(src + k);
        }
        g_race.strips_sent = 1;
        return true;
    }
    if (size == RACE_STRIP_BYTES && (src == 0x7E4E7Bu || src == tg3000_rom(0x83A5A4u) + 0x1Au)) {
        if (g_race.strips_sent != 1) {
            race_fatal("the HUD's second strip out of order", src);
        }
        for (uint32_t k = 0; k < RACE_STRIP_BYTES; ++k) {
            g_race.strip[1][k] = wram ? g_ram[wi + k] : rom8(src + k);
        }
        g_race.strips_sent = 2;
        g_race.has_strips = true;
        return true;
    }
    if (g_race.hud_pending) {
        race_fatal("the HUD's 52 words not followed by its strip", src);
    }
    if (src == 0x7E230Cu && size == RACE_MINIMAP_BYTES) {
        memcpy(g_race.minimap, &g_ram[0x230Cu], RACE_MINIMAP_BYTES);
        g_race.has_minimap = true;
        return true;
    }
    return false;
}

/* hud_markers_put's note (HUD_RUN_MARKERS at $7C57): its words follow, one $0157 for each
   clear marker byte $0398-$039B (a set marker's cell is stepped over: it keeps the load's word),
   then the badge's 4 words from $83:A4FC when $03A7 is set (hud_markers_at, decomp). Read here
   from game memory; the words that follow are checked against it (race_word_run_done). */
static void race2_word_run_done(size_t n, const uint16_t* w);

void assets_note_hud_run(uint8_t run, uint16_t vram_word) {
    if (run == HUD_RUN_MARKERS && vram_word == 0x7E17u && race_vec() == 2 && g_race.mode == 2
        && g_race.has_hud_map && g_race.maps_sent == 4 && !g_race.has_markers) {
        /* Mode 1's last note: both players with every item (White out, a mod, makes the fourth)
           and no badge have no word to send, so no run of words ends here. */
        bool none = g_ram[0x03A7u] == 0u && g_ram[0x03D6u] == 0u;
        for (unsigned k = 0; k < 4u; ++k) {
            none = none && marker_owned(0x0398u + k) != 0u && marker_owned(0x03C7u + k) != 0u;
        }
        if (none) {
            race2_word_run_done(0, NULL);
        }
        return;
    }
    if (run != HUD_RUN_MARKERS || !assets_race_vector() || !g_race.has_hud_map || g_race.has_markers) {
        return;
    }
    if (vram_word != 0x7C57u) {
        race_fatal("the markers' note at a place not measured", vram_word);
    }
    int due = 0;
    for (unsigned k = 0; k < 4u; ++k) {
        g_race.marker_set[k] = marker_owned(0x0398u + k);
        due += g_race.marker_set[k] == 0u ? 1 : 0;
    }
    g_race.badge = g_ram[0x03A7u] != 0u;
    for (unsigned k = 0; k < 4u; ++k) {
        g_race.badge_words[k] = bus_rd16(tg3000_rom(0x83A4FCu) + 2u * k);
    }
    due += g_race.badge ? 4 : 0;
    g_race.marker_words_due = due;
    g_race.has_markers = true;
}

/* A finished run of video_write_vram_word calls while a race is loaded: the markers' words
   (announced by hud_markers_put's note) or race_hud_draw's 52 (taken when its strip follows).
   Nothing else in the race writes words (decomp 17dab56). */
/* Mode 1's runs: first, once, mode1_hud_markers' (no note: hud_markers_at for player 1, then
   player 2, each a $0157 for every clear marker byte, $0398-$039B / $03C7-$03CA, then its
   badge's 4 words from $83:A4FC when $03A7 / $03D6 is set), checked against game memory at the
   run's end; then mode1_hud_draw's, each followed by its strips (race2_note_upload): player 1's
   52 words, player 2's 49. */
static void race2_word_run_done(size_t n, const uint16_t* w) {
    if (g_race.maps_sent != 4) {
        race_fatal("mode 1's load: a run of video words before its track's tiles: words", (unsigned)n);
    }
    if (!g_race.has_markers) {
        static const uint16_t flags[2] = {0x0398u, 0x03C7u};
        static const uint16_t badge[2] = {0x03A7u, 0x03D6u};
        size_t at = 0;
        bool ok = n <= RACE_HUD_WORDS;
        for (unsigned p = 0; p < 2u && ok; ++p) {
            uint8_t* set = (p == 0u) ? g_race.marker_set : g_race.marker_set2;
            for (unsigned k = 0; k < 4u; ++k) {
                set[k] = marker_owned(flags[p] + k);
                if (set[k] == 0u) {
                    ok = ok && at < n && w[at++] == 0x0157u;
                }
            }
            const bool b = g_ram[badge[p]] != 0u;
            if (p == 0u) {
                g_race.badge = b;
            } else {
                g_race.badge2 = b;
            }
            for (unsigned k = 0; k < 4u && b; ++k) {
                const uint16_t want = bus_rd16(tg3000_rom(0x83A4FCu) + 2u * k);
                if (p == 0u) {
                    g_race.badge_words[k] = want;
                }
                ok = ok && at < n && w[at++] == want;
            }
        }
        if (!ok || at != n) {
            race_fatal("mode 1's markers' words not as game memory says: words", (unsigned)n);
        }
        g_race.has_markers = true;
        printf("race: mode 1's pieces loaded (load %u)\n", (unsigned)g_race.generation);
        fflush(stdout);
        return;
    }
    if (n == RACE_HUD_WORDS && g_race.hud_step == 0) {
        memcpy(g_race.hud_pending_words, w, RACE_HUD_WORDS * sizeof(uint16_t));
        g_race.hud_step = 1;
        return;
    }
    if (n == RACE_HUD2_WORDS && g_race.hud_step == 3) {
        memcpy(g_race.hud2_pending_words, w, RACE_HUD2_WORDS * sizeof(uint16_t));
        g_race.hud_step = 4;
        return;
    }
    race_fatal("mode 1: a run of video words not measured: words", (unsigned)n);
}

static void race_word_run_done(void) {
    const int vec = race_vec();
    if (vec == 0 || vec == 3 || g_race.mode != vec || !g_race.has_hud_map) {
        return; /* the VS race's words are taken by address (assets_note_vs_word) */
    }
    size_t n = g_word_run_words;
    uint16_t w[RACE_HUD_WORDS];
    for (size_t k = 0; k < n && k < RACE_HUD_WORDS; ++k) {
        w[k] = (uint16_t)(g_word_run_buf[2u * k] | ((uint16_t)g_word_run_buf[2u * k + 1u] << 8));
    }
    if (vec == 2) {
        race2_word_run_done(n, w);
        return;
    }
    if (g_race.marker_words_due > 0) {
        bool ok = n == (size_t)g_race.marker_words_due;
        size_t at = 0;
        for (unsigned k = 0; k < 4u && ok; ++k) {
            if (g_race.marker_set[k] == 0u) {
                ok = w[at++] == 0x0157u;
            }
        }
        for (unsigned k = 0; k < 4u && ok && g_race.badge; ++k) {
            ok = w[at++] == g_race.badge_words[k];
        }
        if (!ok) {
            race_fatal("the markers' words not as their note said: words", (unsigned)n);
        }
        g_race.marker_words_due = 0;
        return;
    }
    if (g_race.has_markers && n == RACE_HUD_WORDS) {
        memcpy(g_race.hud_pending_words, w, sizeof(w));
        g_race.hud_pending = true;
        return;
    }
    race_fatal("a run of video words not measured in the race: words", (unsigned)n);
}

bool assets_race_loaded(void) {
    if (g_race.mode == 3) {
        return g_race.tile_set != 0 && g_race.maps_sent == 4 && g_race.has_hud_map
            && g_race.road_sent == 5 && g_race.vs_has_tiles;
    }
    return g_race.tile_set != 0 && g_race.maps_sent == 4 && g_race.has_font && g_race.has_hud_map
        && g_race.road_sent == 5 && g_race.has_markers;
}

const race_pieces* assets_race(void) {
    return &g_race;
}

static void race_obj_fatal(const char* what, uint16_t vram_word, uint32_t src, uint32_t size) {
    char msg[200];
    snprintf(msg, sizeof(msg), "race: %s (video word $%04X, source $%06X, $%X bytes)", what,
             (unsigned)vram_word, (unsigned)src, (unsigned)size);
    port_fatal(msg);
}

/* The objects' drawings (video words $0000-$1FFF), as measured over three races
   (notes/race/uploads_dest_60k.txt, the load's calls):
   - the load: $9D:9F2A, $9C:A04F or $9C:9093 (by the car, $01E4: race_load) unpacked to
     $7F:0000, then sent to $0000 (announced by its source);
     $99:B3D5 likewise to $0EE0 (the minimap dots);
   - words $1000-$13FF: straight from the cartridge (the player's car's drawings, from $87, $88,
     $89 and $8F; $9E's at $1380);
   - words $1400-$1FFF: from $7F, inside one object block the load unpacked (the game allocates
     these slots), its bytes that block's.
   Mode 1 (the two-view race) adds the bottom view's table, words $2000-$2FFF (its OBSEL $08), by
   the same rules $1000 on: $2000-$23FF from the cartridge (player 2's car; $9E's item at $2380),
   $2400-$2FFF from the unpacked objects (mode1_track_objects_stream2: the same slots + $1000).
   It also sends the minimap twice ($7E:230C: $57A0 the top view's, $5930 the bottom's), kept
   by view.
   Anything else sent there stops. */
/* The item's picture: nmi_race_full / nmi_mode1_full send the entry of the item table at
   $86:C8AC that $1F24 ($1F26) picks (source, size, bank; 8 bytes each, 25 entries) to $1380
   (mode 1's bottom view: $2380). Only the table's own entries are taken. */
static bool race_item_upload(uint16_t vram_word, uint32_t src, uint32_t size, int vec) {
    if (vram_word != 0x1380u && !(vec == 2 && vram_word == 0x2380u)) {
        return false;
    }
    for (uint32_t pick = 0; pick < 25u * 8u; pick += 8u) {
        const uint32_t at = 0x86C8ACu + pick;
        const uint32_t e_src = ((uint32_t)rom8(at + 4u) << 16) | rom8(at) | ((uint32_t)rom8(at + 1u) << 8);
        const uint32_t e_size = rom8(at + 2u) | ((uint32_t)rom8(at + 3u) << 8);
        if (e_src == src && e_size == size) {
            return true;
        }
    }
    return false;
}

/* The VS race's objects' drawings (notes/race/VS.md): the load's two announced blocks ($9B:8125
   to $0000, $87:8E04 to $0E40), then the four views' slots, words $1000-$2FFF (OBSEL $00 for the
   top pair, $08 for the bottom), from $7F inside one object block the load unpacked, its bytes
   that block's. Anything else sent there stops. */
static bool race3_obj_upload(uint16_t vram_word, uint32_t src, uint32_t size) {
    if (vram_word >= RACE_OBJ_WORDS) {
        return false;
    }
    const uint32_t end = (uint32_t)vram_word + size / 2u;
    if ((size & 1u) != 0u || size == 0u || end > RACE_OBJ_WORDS) {
        race_obj_fatal("a VS objects' drawing upload of a size not measured", vram_word, src, size);
    }
    const int noted = g_race.obj_noted;
    g_race.obj_noted = 0;
    uint8_t* dst = &g_race.obj_gfx[2u * vram_word];
    const uint16_t a = (uint16_t)(src & 0xFFFFu);
    if (noted != 0) {
        const asset_entry* e = &g_assets[noted];
        const uint16_t want = (noted == ASSET_VS_OBJ_TILES_B) ? 0x0E40u : 0x0000u;
        if (src != 0x7F0000u || vram_word != want || e->data == NULL || size > e->size
            || memcmp(&g_ram[0x10000u], e->data, size) != 0) {
            race_obj_fatal("an announced VS objects' drawing not sent as unpacked", vram_word, src, size);
        }
        memcpy(dst, e->data, size);
    } else if (vram_word >= 0x1000u && (src >> 16) == 0x7Fu) {
        bool found = false;
        for (int k = 0; k < g_race_obj_block_count && !found; ++k) {
            const race_obj_block* b = &g_race_obj_blocks[k];
            const uint16_t at = (uint16_t)(g_ram[0x6591u + b->slot] | (g_ram[0x6592u + b->slot] << 8));
            if (at == 0xFFFFu || a < at || (uint32_t)a + size > (uint32_t)at + b->len) {
                continue;
            }
            if (memcmp(&g_ram[0x10000u + a], &b->data[a - at], size) != 0) {
                race_obj_fatal("a VS object's drawing differs from its unpacked block", vram_word, src, size);
            }
            found = true;
        }
        if (!found) {
            race_obj_fatal("a VS object's drawing from outside the unpacked objects", vram_word, src, size);
        }
        memcpy(dst, &g_ram[0x10000u + a], size);
    } else {
        race_obj_fatal("a VS objects' drawing upload not measured", vram_word, src, size);
    }
    memset(&g_race.obj_have[vram_word], 1, size / 2u);
    return true;
}

bool assets_note_upload_at(uint16_t vram_word, uint32_t src, uint32_t size) {
    g_upload_vram_word = vram_word;
    credits_note_upload(vram_word, src, size);
    ending_note_upload(vram_word, src, size);
    const int vec = race_vec();
    if (vec == 0 || g_race.mode != vec || (vec == 1 && g_race.tile_set == 0)
        || (vec == 2 && !g_race.has_font)) {
        return false;
    }
    if (vec == 3) {
        return race3_obj_upload(vram_word, src, size);
    }
    if (vec == 2 && src == 0x7E230Cu && size == RACE_MINIMAP_BYTES && assets_race_loaded()
        && (vram_word == 0x57A0u || vram_word == 0x5930u)) {
        const bool bottom = vram_word == 0x5930u;
        memcpy(bottom ? g_race.minimap2 : g_race.minimap, &g_ram[0x230Cu], RACE_MINIMAP_BYTES);
        if (bottom) {
            g_race.has_minimap2 = true;
        } else {
            g_race.has_minimap = true;
        }
        return true;
    }
    const uint32_t limit = (vec == 2) ? RACE_OBJ_WORDS : RACE_OBJ_WORDS_ONE;
    if (vram_word >= limit) {
        return false;
    }
    const uint32_t end = (uint32_t)vram_word + size / 2u;
    if ((size & 1u) != 0u || size == 0u || end > limit) {
        race_obj_fatal("an objects' drawing upload of a size not measured", vram_word, src, size);
    }
    const uint8_t bank = (uint8_t)(src >> 16);
    const uint16_t a = (uint16_t)(src & 0xFFFFu);
    const int noted = g_race.obj_noted;
    g_race.obj_noted = 0;
    uint8_t* dst = &g_race.obj_gfx[2u * vram_word];
    if (noted != 0) {
        const asset_entry* e = &g_assets[noted];
        const uint16_t want = (noted == ASSET_RACE_OBJ_DOTS) ? 0x0EE0u : 0x0000u;
        if (src != 0x7F0000u || vram_word != want || e->data == NULL || size > e->size
            || memcmp(&g_ram[0x10000u], e->data, size) != 0) {
            race_obj_fatal("an announced objects' drawing not sent as unpacked", vram_word, src, size);
        }
        memcpy(dst, e->data, size);
    } else if (race_item_upload(vram_word, src, size, vec)) {
        /* the item's picture, from the game's item table at $86:C8AC; one item ($80) is $120 bytes
           and runs 16 words past $1400 ($2400 for mode 1's bottom view): the game's code sends it whole (nmi_race_full) */
        for (uint32_t k = 0; k < size; ++k) {
            dst[k] = rom8(src + k);
        }
    } else if (((vram_word >= 0x1000u && end <= 0x1400u)
                || (vec == 2 && vram_word >= 0x2000u && end <= 0x2400u))
               && bank >= 0x80u && bank != 0xFEu
               && bank != 0xFFu && (a & 0x8000u) != 0u && ((uint32_t)a + size) <= 0x10000u) {
        for (uint32_t k = 0; k < size; ++k) {
            dst[k] = rom8(src + k);
        }
    } else if (((vram_word >= 0x1400u && end <= 0x2000u) || (vec == 2 && vram_word >= 0x2400u))
               && bank == 0x7Fu) {
        bool found = false;
        for (int k = 0; k < g_race_obj_block_count && !found; ++k) {
            const race_obj_block* b = &g_race_obj_blocks[k];
            const uint16_t at = (uint16_t)(g_ram[0x6591u + b->slot] | (g_ram[0x6592u + b->slot] << 8));
            if (at == 0xFFFFu || a < at || (uint32_t)a + size > (uint32_t)at + b->len) {
                continue;
            }
            if (memcmp(&g_ram[0x10000u + a], &b->data[a - at], size) != 0) {
                race_obj_fatal("an object's drawing differs from its unpacked block", vram_word, src, size);
            }
            found = true;
        }
        if (!found) {
            race_obj_fatal("an object's drawing from outside the unpacked objects", vram_word, src, size);
        }
        memcpy(dst, &g_ram[0x10000u + a], size);
    } else {
        race_obj_fatal("an objects' drawing upload not measured", vram_word, src, size);
    }
    memset(&g_race.obj_have[vram_word], 1, size / 2u);
    return true;
}

/* The launch's horizon pieces, where track_tiles_preview sends them from for the track in $1536
   and the planet in $0444 (the set's base $83:84B1[k], k = $83:8410[track]; tiles at base + o0,
   $83:851B[k] bytes; map halves at base + $20 + o1 / o2, $200 bytes; o by the handler at
   $8A:8BED + $0444 * 2). Copied as sent; it never consumes the upload (the race's loads send
   from the same set). */
static title_horizon_pieces g_title_horizon;

const title_horizon_pieces* assets_title_horizon(void) {
    return &g_title_horizon;
}

static uint16_t title_horizon_base(uint16_t o[3], uint16_t* tile_bytes) {
    const uint16_t kk = bus_rd16(0x838410u + rd16(0x1536u)) & 0x00FFu;
    const uint16_t handler = code_us(0x8A, bus_rd16(tg3000_rom(0x8A8BEDu) + ((uint32_t)rd16(0x0444u) << 1)));
    static const uint16_t k_offsets[4][3] = {
        {0x0420u, 0x0000u, 0x0200u}, {0x0820u, 0x0000u, 0x0200u},
        {0x0440u, 0x0020u, 0x0220u}, {0x0840u, 0x0020u, 0x0220u},
    };
    const uint16_t* ho = k_offsets[handler == 0x8C5Bu ? 0 : handler == 0x8C72u ? 1 : handler == 0x8C89u ? 2 : 3];
    o[0] = ho[0];
    o[1] = ho[1];
    o[2] = ho[2];
    *tile_bytes = bus_rd16(0x83851Bu + kk);
    return bus_rd16(0x8384B1u + kk);
}

static void title_horizon_note_upload(uint32_t src, uint32_t size) {
    if ((src >> 16) != 0x7Fu) {
        return;
    }
    uint16_t o[3], tile_bytes;
    const uint16_t base = title_horizon_base(o, &tile_bytes);
    const uint16_t addr = (uint16_t)src;
    title_horizon_pieces* h = &g_title_horizon;
    if (addr == (uint16_t)(base + o[0]) && size == tile_bytes) {
        if (size > TITLE_HORIZON_TILE_BYTES_MAX || (uint32_t)addr + size > 0x10000u) {
            port_fatal("title: the horizon's tiles larger than measured");
        }
        memcpy(h->tiles, &g_ram[0x10000u + addr], size);
        h->tile_bytes = (uint16_t)size;
        h->tiles_sent = true;
    } else if (size == 0x200u && (uint32_t)addr + size <= 0x10000u
               && (addr == (uint16_t)(base + 0x20u + o[1]) || addr == (uint16_t)(base + 0x20u + o[2]))) {
        const bool left = addr == (uint16_t)(base + 0x20u + o[1]);
        memcpy(left ? h->left : h->right, &g_ram[0x10000u + addr], 0x200u);
        if (left) {
            h->left_sent = true;
        } else {
            h->right_sent = true;
        }
    }
}

void assets_note_upload(uint32_t src, uint32_t size) {
    title_horizon_note_upload(src, size);
    if (race_note_upload(src, size)) {
        return;
    }
    if (g_ticker.font_noted && !g_ticker.font_sent && src == 0x7F0000u
        && size == g_assets[ASSET_PASSWORD_TEXT_DRAWINGS].size
        && fnv1a_32(&g_ram[0x10000u], size) == g_assets[ASSET_PASSWORD_TEXT_DRAWINGS].hash) {
        g_ticker.font_sent = true;
    }
    if (racestart_note_sun(src, size)) {
        return;
    }
    if (capture_shop_piece(src, size)) {
        return;
    }
    if (capture_racestart_piece(src, size)) {
        return;
    }
    if (capture_champ_piece(src, size)) {
        return;
    }

    if (src == 0x7F0000u) {
        if (size == 0 || size > 0x10000u) {
            return;
        }
        uint32_t h = fnv1a_32(&g_ram[0x10000], size);
        for (int i = 0; i < ASSET_COUNT; ++i) {
            if (g_assets[i].role != ROLE_NONE
                && g_assets[i].size == size && g_assets[i].hash == h) {
                g_current[g_assets[i].role] = i;
                if (i >= ASSET_TITLE_OBJ_0 && i <= ASSET_TITLE_OBJ_2) {
                    g_title_objs_loaded[i - ASSET_TITLE_OBJ_0] = true;
                }
            }
        }
        return;
    }

    uint32_t wram_idx = 0;
    if (!bus_wram(src, &wram_idx)) {
        const uint32_t key = assets_rom_key(src);
        for (int i = 0; i < ASSET_COUNT; ++i) {
            if (g_assets[i].role != ROLE_NONE && g_assets[i].rom_bus == key) {
                g_current[g_assets[i].role] = i;
            }
        }
    } else {
        if (src == 0x7EA071u && size == 0x0800u) {
            uint32_t h = fnv1a_32(&g_ram[wram_idx], size);
            if (h == g_assets[ASSET_TITLE_OBJ_3].hash) {
                g_title_objs_loaded[3] = true;
            }
        }
        for (int i = 0; i < INTRO_PIECE_COUNT; ++i) {
            if (g_intro_pieces[i].wram_bus == src && g_intro_pieces[i].size == size) {
                g_intro_pieces_sent[i] = true;
            }
        }
    }
}

/* The shop: each half's 256 colours as the frame code sends them ($81:0500 task 1's, $81:0700
   task 2's, 512 bytes from colour 0). */
/* A car's colours $F1-$FF as sent: from $7E:(from), or from $93:801E (bit 15 set: the car taking
   a track object; the one ROM source the game writes there). */
static void race_take_car_colours(uint16_t from, uint32_t src, uint8_t* dst, const char* what) {
    if (from == 0x801Eu && src == 0x93801Eu) {
        for (uint32_t k = 0; k < RACE_CAR_COLOUR_BYTES; ++k) {
            dst[k] = rom8(src + k);
        }
    } else if ((from & 0x8000u) != 0u || src != (0x7E0000u | from)) {
        race_fatal(what, src);
    } else {
        memcpy(dst, &g_ram[from], RACE_CAR_COLOUR_BYTES);
    }
}

/* Mode 1's colours: the top view's as its NMI sends them ($81 from $7E:6A55, $DE bytes, then $71
   from $7E:6A35, $1E bytes: together the race's $71-$EF from $6A35; $F1 from $7E:($024A)), the
   bottom view's as irq_mode1_split does ($71-$EF from $7E:6B35; $F1 from $7E:($02FD)). Returns
   true if taken. */
static bool race2_note_cgram(uint8_t index, uint32_t src, uint32_t size) {
    if (!assets_race_two_view() || g_race.mode != 2 || !assets_race_loaded()) {
        return false;
    }
    if (g_race_view == 0 && index == 0x81u && src == 0x7E6A55u && size == 0x00DEu) {
        memcpy(&g_race.colours[0x20u], &g_ram[0x6A55u], 0x00DEu);
        g_race.colour_parts = (uint8_t)(g_race.colour_parts | 2u);
    } else if (g_race_view == 0 && index == 0x71u && src == 0x7E6A35u && size == 0x001Eu) {
        memcpy(g_race.colours, &g_ram[0x6A35u], 0x001Eu);
        g_race.colour_parts = (uint8_t)(g_race.colour_parts | 1u);
    } else if (g_race_view == 1 && index == 0x71u && src == 0x7E6B35u && size == RACE_COLOUR_BYTES) {
        memcpy(g_race.colours2, &g_ram[0x6B35u], RACE_COLOUR_BYTES);
        g_race.has_colours2 = true;
    } else if (index == 0xF1u && size == RACE_CAR_COLOUR_BYTES) {
        if (g_race_view == 0) {
            race_take_car_colours((uint16_t)(g_ram[0x024Au] | (g_ram[0x024Bu] << 8)), src, g_race.car_colours,
                                  "mode 1: the top car's colours not from $7E:($024A) or $93:801E");
            g_race.has_car_colours = true;
        } else {
            race_take_car_colours((uint16_t)(g_ram[0x02FDu] | (g_ram[0x02FEu] << 8)), src, g_race.car_colours2,
                                  "mode 1: the bottom car's colours not from $7E:($02FD) or $93:801E");
            g_race.has_car_colours2 = true;
        }
    } else {
        race_fatal("mode 1: colours not sent as measured: source", src);
    }
    g_race.has_colours = g_race.colour_parts == 3u;
    return true;
}

void assets_note_cgram(uint8_t index, uint32_t src, uint32_t size) {
    if (g_ending.scene != 0 && index == 0x20u && src == 0x810D00u && size == 0x20u) {
        memcpy(g_ending.colours20, &g_ram[0x0D00u], 0x20u);
        g_ending.has_colours = true;
    }
    {   /* the horizon's colours (palette_load_70: the set's first $20 bytes to colour $70) */
        uint16_t o[3], tile_bytes;
        const uint16_t base = title_horizon_base(o, &tile_bytes);
        if (index == 0x70u && size == 0x20u && src == 0x7F0000u + base && base <= 0xFFE0u) {
            memcpy(g_title_horizon.colours, &g_ram[0x10000u + base], 0x20u);
            g_title_horizon.colours_sent = true;
        }
    }
    if (race2_note_cgram(index, src, size)) {
        return;
    }
    /* The VS race: colours $71-$BF as vs_race_track_tail sends them ($7E:6A35, $9E bytes). */
    if (assets_race_vs() && g_race.mode == 3 && assets_race_loaded() && index == 0x71u
        && src == 0x7E6A35u && size == RACE_VS_COLOUR_BYTES) {
        memcpy(g_race.colours, &g_ram[0x6A35u], RACE_VS_COLOUR_BYTES);
        g_race.colours_n = RACE_VS_COLOUR_BYTES;
        g_race.has_colours = true;
        return;
    }
    /* The race: colours $71-$EF as nmi_race_full sends them ($7E:6A35, the track's row and the
       objects' and cars' rows). */
    if (assets_race_vector() && assets_race_loaded() && index == 0x71u && src == 0x7E6A35u
        && size == RACE_COLOUR_BYTES) {
        memcpy(g_race.colours, &g_ram[0x6A35u], RACE_COLOUR_BYTES);
        g_race.has_colours = true;
        return;
    }
    /* ...and $F1-$FF, the player's car's, from $7E:($024A), or from $93:801E (bit 15 set: the
       car taking a track object, track_object_money/count/random; the one ROM source the game
       writes there). */
    if (assets_race_vector() && assets_race_loaded() && index == 0xF1u
        && size == RACE_CAR_COLOUR_BYTES) {
        const uint16_t from = (uint16_t)(g_ram[0x024Au] | (g_ram[0x024Bu] << 8));
        if (from == 0x801Eu && src == 0x93801Eu) {
            for (uint32_t k = 0; k < RACE_CAR_COLOUR_BYTES; ++k) {
                g_race.car_colours[k] = rom8(src + k);
            }
        } else if ((from & 0x8000u) != 0u || src != (0x7E0000u | from)) {
            race_fatal("the car's colours not sent from $7E:($024A) or $93:801E", src);
        } else {
            memcpy(g_race.car_colours, &g_ram[from], RACE_CAR_COLOUR_BYTES);
        }
        g_race.has_car_colours = true;
        return;
    }
    /* The ticker: the top half's 256 colours as the NMI sends them ($81:0500). */
    if (g_ticker.rows_sent == (uint8_t)((1u << TICKER_MAP_ROWS) - 1u) && index == 0u
        && src == 0x810500u && size == TICKER_COLOUR_BYTES) {
        memcpy(g_ticker.colours, &g_ram[0x0500u], TICKER_COLOUR_BYTES);
        g_ticker.has_colours = true;
    }
    /* ...and the bottom half's as irq_menu_frame sends them ($81:0700). */
    if (g_ticker.rows_sent == (uint8_t)((1u << TICKER_MAP_ROWS) - 1u) && index == 0u
        && src == 0x810700u && size == TICKER_COLOUR_BYTES) {
        memcpy(g_ticker.colours2, &g_ram[0x0700u], TICKER_COLOUR_BYTES);
        g_ticker.has_colours2 = true;
    }
    if (g_shop_streams != SHOP_STREAMS_ALL || index != 0u || size != SHOP_COLOUR_BYTES) {
        return;
    }
    int half = (src == 0x810500u) ? 0 : (src == 0x810700u) ? 1 : -1;
    if (half >= 0) {
        memcpy(g_shop_half[half].colours, &g_ram[src & 0xFFFFu], SHOP_COLOUR_BYTES);
        g_shop_half[half].has_colours = true;
    }
}

bool assets_shop_loaded(void) {
    const shop_half_pieces* t = &g_shop_half[0];
    return g_shop_slices_ok && g_shop_streams == SHOP_STREAMS_ALL && t->bg2_map_sent && t->has_bg1_map
        && t->has_oam && t->has_colours;
}

const shop_half_pieces* assets_shop_half(int half) {
    if (half < 0 || half >= SHOP_HALF_COUNT) {
        return NULL;
    }
    return &g_shop_half[half];
}

const shop_picture_slice* assets_shop_picture(int row) {
    if (row < 0 || row >= SHOP_SLICE_COUNT) {
        return NULL;
    }
    return &g_shop_slices[row];
}

void assets_clear_loaded(void) {
    for (int r = 0; r < ROLE_COUNT; ++r) {
        g_current[r] = -1;
    }
    memset(g_intro_pieces_sent, 0, sizeof(g_intro_pieces_sent));
    g_title_horizon.tiles_sent = g_title_horizon.left_sent = false;
    g_title_horizon.right_sent = g_title_horizon.colours_sent = false;
    memset(g_title_objs_loaded, 0, sizeof(g_title_objs_loaded));
    memset(g_champ_streams_mask, 0, sizeof(g_champ_streams_mask));
    memset(g_champ_half, 0, sizeof(g_champ_half));
    memset(&g_racestart, 0, sizeof(g_racestart));
    g_shop_streams = 0u;
    memset(g_shop_half, 0, sizeof(g_shop_half));
    memset(&g_ticker, 0, sizeof(g_ticker));
    memset(&g_race, 0, sizeof(g_race));
    memset(&g_credits, 0, sizeof(g_credits));
    memset(&g_ending, 0, sizeof(g_ending));
    g_ending.armed = true;
}

bool assets_ticker_loaded(void) {
    return g_ticker.font_sent && g_ticker.tiles_sent && g_ticker.map_cleared
        && g_ticker.rows_sent == (uint8_t)((1u << TICKER_MAP_ROWS) - 1u) && g_ticker.has_oam
        && g_ticker.has_colours;
}

const ticker_pieces* assets_ticker(void) {
    return &g_ticker;
}

bool assets_racestart_shutter_loaded(void) {
    return g_racestart.has_shutter_a && g_racestart.has_shutter_b;
}

bool assets_racestart_loaded(void) {
    return g_racestart.has_shutter_a
        && g_racestart.has_shutter_b
        && g_racestart.has_obj_font
        && g_racestart.has_bg_tiles
        && g_racestart.has_obj_tiles
        && g_racestart.has_bg3_tiles
        && g_racestart.has_bg1_left
        && g_racestart.has_bg1_right
        && g_racestart.has_bg2_tl
        && g_racestart.has_bg2_tr
        && g_racestart.has_bg3_left
        && g_racestart.has_bg3_right;
}

const racestart_pieces* assets_racestart(void) {
    return &g_racestart;
}

bool assets_champ_loaded(void) {
    for (int h = 0; h < CHAMP_HALF_COUNT; ++h) {
        if (g_champ_streams_mask[h] != 0x1Fu
            || !g_champ_half[h].has_bg1_map
            || !g_champ_half[h].has_bg2_map
            || !g_champ_half[h].has_fire_band) {
            return false;
        }
    }
    return true;
}

const champ_half_pieces* assets_champ_half(int half) {
    if (half < 0 || half >= CHAMP_HALF_COUNT) {
        return NULL;
    }
    return &g_champ_half[half];
}

bool assets_intro_piece_sent(intro_piece_id id) {
    if ((int)id < 0 || (int)id >= INTRO_PIECE_COUNT) {
        return false;
    }
    return g_intro_pieces_sent[id];
}

bool assets_title_objs_loaded(void) {
    return g_title_objs_loaded[0] && g_title_objs_loaded[1]
        && g_title_objs_loaded[2] && g_title_objs_loaded[3];
}

int asset_current(asset_role r) {
    if ((int)r < 0 || (int)r >= ROLE_COUNT) {
        return -1;
    }
    return g_current[r];
}

const uint8_t* asset_bytes(int id, size_t* size) {
    if (id < 0 || id >= ASSET_COUNT) {
        if (size != NULL) {
            *size = 0;
        }
        return NULL;
    }
    if (size != NULL) {
        *size = g_assets[id].size;
    }
    return g_assets[id].data;
}

uint32_t asset_generation(int id) {
    if (id < 0 || id >= ASSET_COUNT) {
        return 0u;
    }
    return g_assets[id].generation;
}
