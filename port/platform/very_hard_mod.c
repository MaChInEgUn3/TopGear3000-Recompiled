// SPDX-License-Identifier: GPL-3.0-or-later

/* Very Hard, a mod: see very_hard_mod.h. A saved module (port/platform/savestate_*.ld): the flag comes
   back with a save state; whether the mod is on does not (PORT_UNSAVED). */

#include "very_hard_mod.h"

#include <SDL3/SDL.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "bonus_helper.h"
#include "file_utf8.h"
#include "frame.h"
#include "menu_text.h"
#include "overlay.h"
#include "menus.h"
#include "misc.h"
#include "dsp4.h"
#include "misc_internal.h"
#include "password.h"
#include "platform.h"
#include "port.h"
#include "race.h"
#include "road.h"
#include "savestate.h"
#include "text.h"
#include "tg3000.h"
#include "track.h"
#include "very_hard_rivals.h"
#include "very_hard_shop.h"

enum {
    MODE = 0x03DC,        /* bits 8-9: the difficulty */
    OPTION = 0x1526,      /* OPTIONS' DIFFICULTY item, bits 2-5: its line of the list */
    HARD = 2,
    VERY_HARD = 3,
    LAPS_MOST = 8,        /* the HUD's figure is one digit and "n LAPS LEFT" runs over from nine on */
    MENU_GAP = 4,         /* refreshes: the menu draws its lines at each one, a longer gap is a new visit */
};

static const char k_line[] = "DIFFICULTY VERY HARD";  /* the cartridge's: "DIFFICULTY   HARD" */

static bool s_on PORT_UNSAVED = false;
static bool s_trace PORT_UNSAVED = false;

enum { LIT = 0x0F00, DARK = 0x0500 };  /* the race's brightness, and with the Infra-red failing */
static bool s_dark;
static bool s_pressed[2];        /* a dead item's button held at the last refresh */
static bool s_flag;              /* Very Hard, while the game's own difficulty is hard */
static unsigned s_field;         /* the DIFFICULTY line shown at the last refresh, the game's */
static unsigned long s_seen;     /* ... and when */
static unsigned long s_frame;
static bool s_raced;             /* a race of this championship is over: there is something to save */
static bool s_fresh;             /* ... and none of it is in the file yet */
static bool s_running;           /* from the championship's start to its end */
static bool s_continue;          /* CONTINUE was taken: the rest of the save goes in at the championship's start */

void very_hard_mod_set(bool on) {
    s_on = on;
}

void very_hard_mod_trace(bool on) {
    s_trace = on;
    vh_rivals_trace(on);
}

void very_hard_mod_start(void) {
    s_flag = true;
}

static unsigned game_difficulty(void) {
    return (rd16(MODE) >> 8) & 3u;
}

bool very_hard_active(void) {
    return s_flag && game_difficulty() == HARD;
}

unsigned very_hard_difficulty(void) {
    return very_hard_active() ? VERY_HARD : game_difficulty();
}

static void set_flag(bool on, const char* why) {
    if (on != s_flag && s_trace) {
        printf("very hard mod: %s (%s) at frame %lu\n", on ? "on" : "off", why, s_frame);
        fflush(stdout);
    }
    s_flag = on;
}

/* The item buttons of a player whose shield is at half or less (vh_shield_dead): the game does not get them,
   so no charge is spent, and a press is answered with the empty boost's sound. */
static void dead_items(void) {
    static const uint16_t k_use[2] = {0x03A1, 0x03D0};   /* player_controls' key for the item in use */
    static const uint16_t k_side[2] = {0x8000, 0x2000};  /* the sound's side */
    for (int p = 0; p < 2; ++p) {
        const bool dead = s_flag && vh_shield_dead(p);
        const bool held = port_input_set_dead(p, dead ? rd16(k_use[p]) : 0);
        if (held && !s_pressed[p]) {
            sound_request(0xFF1C, k_side[p]);
        }
        s_pressed[p] = held;
    }
}

/* The Infra-red failing, on the tracks it changes (the night ones): its colours were loaded with the race, so
   the picture goes dark instead, by the game's own fade ($0146 its step, $0148 where it goes). One player
   only: the brightness is the whole screen's. */
static void dead_infrared(void) {
    const uint32_t at = 2u * rd16(0x047B);
    const bool fails = s_flag && vh_shield_dead(0) && (rd16(MODE) & 0x0003) == 0 && rd8(0x039C) != 0
                       && rom16(0x8395F1u + at) != rom16(0x839583u + at);
    if (fails == s_dark || rd16(0x0146) != 0 || rd16(0x0148) != (s_dark ? DARK : LIT)) {
        if (!fails && rd16(0x0148) != DARK) {
            s_dark = false;  /* the race's own fade has taken over */
        }
        return;
    }
    s_dark = fails;
    wr16(0x0148, fails ? DARK : LIT);
    wr16(0x0146, fails ? 0xFF80 : 0x0080);
}

void very_hard_mod_sync(unsigned long frame) {
    s_frame = frame;
    dead_items();
    dead_infrared();
    very_hard_shop_sync();
    if (!s_flag) {
        return;
    }
    BonusStatus b;
    if (bonus_helper_read(&b)) {
        vh_rivals_race_trace(frame);
        return;
    }
    vh_rivals_race_over();
    if (!s_on) {
        set_flag(false, "the mod turned off");  /* never in the middle of a race */
    }
}

/* text_print_centered with a text of the port's own ($8A:B6AA, the same words written). */
static void print_centered(const char* text, unsigned len, bool blank) {
    const uint16_t left = rd16(DP + 0x3E);
    const uint16_t middle = (uint16_t)((rd16(DP + 0x40) - left) >> 1);
    wr16(DP + 0x5A, (uint16_t)len);
    wr16(TEXT_CURSOR_X, (uint16_t)(middle - (len >> 1) + left + 1));
    for (unsigned i = 0; i < len; ++i) {
        text_put_char(blank || rd8(DP + 0x68) != 0 ? ' ' : (uint8_t)text[i]);
    }
    if (rd16(DP + 0x86) == 0) {
        text_odd_half_shift();
    }
}

/* menu_items prints the item at D+$4A (a list, an action, its word): the action, by its USA place. */
static uint16_t item_action(void) {
    return (uint16_t)tg3000_rom_us(0x8A0000u | bus_rd16((0x8A0000u | rd16(DP + 0x4A)) + 2u));
}

/* ... and whether `str` is its line (menus.c prints other lines too). */
static bool item_line(uint32_t str, uint16_t line) {
    return str == (0x8A0000u | string_list_nth(0x8A0000u | bus_rd16(0x8A0000u | rd16(DP + 0x4A)), line));
}

static void difficulty_line(uint32_t str) {
    const unsigned field = (rd16(OPTION) & 0x003C) >> 2;
    const bool stepped = s_frame - s_seen <= MENU_GAP && s_field == HARD && field == 0;  /* a press on HARD */
    s_seen = s_frame;
    if (stepped && !s_flag && s_on) {
        wr16(OPTION, (uint16_t)((rd16(OPTION) & 0xFFC3) | (HARD << 2)));  /* the step after HARD is ours */
        set_flag(true, "options");
    } else if (field != HARD && s_flag) {
        print_centered(k_line, sizeof k_line - 1, true);  /* ours is the longer line: its ends wiped */
        set_flag(false, "options");
    }
    s_field = (rd16(OPTION) & 0x003C) >> 2;
    if (s_flag) {
        print_centered(k_line, sizeof k_line - 1, false);
    } else {
        text_print_centered(str);
    }
}

void port_vh_text_print_centered(uint32_t str) {
    if (s_on || s_flag) {
        const uint16_t action = item_action();
        const uint16_t line = (uint16_t)((rd16(OPTION) & 0x003C) >> 2);
        if (action == 0xB08C && line < VERY_HARD && item_line(str, line)) {
            difficulty_line(str);
            return;
        }
        if (action == 0xB21C && very_hard_active() && item_line(str, 0)) {
            print_centered("CONTINUE", 8, false);  /* PASSWORD's eight letters, its place */
            return;
        }
    }
    text_print_centered(str);
}

/* ---- the save file ---- */

enum { BLOCK = 0x0366, BLOCK_SIZE = 0x7A, POINTS = 0x041C, ORDER = 0x0446 };  /* save_data_seal's block */

/* The championship before one of its shop visits. */
typedef struct {
    uint8_t block[BLOCK_SIZE];
    uint8_t points[2 * VH_CARS];
    uint8_t order[VH_CARS];
    uint16_t track;
    VhField field;
} VhPlace;

typedef struct {
    char magic[8];
    uint32_t size;
    uint32_t release;
    VhPlace now;
    VhPlace system;  /* where this system began: given back when the player is not in its first five */
    uint32_t sum;    /* last: of everything before it */
} VhSave;

static const char k_magic[8] = {'T', 'G', '3', 'K', 'V', 'H', '0', '1'};
static char s_dir[1024] PORT_UNSAVED = "";
static VhSave s_save;               /* the last one written or read */
static bool s_have;

static uint32_t save_sum(const VhSave* v) {
    const uint8_t* p = (const uint8_t*)v;
    uint32_t h = 2166136261u;  /* FNV-1a */
    for (size_t i = 0; i < offsetof(VhSave, sum); ++i) {
        h = (h ^ p[i]) * 16777619u;
    }
    return h;
}

static void save_path(char* out, size_t n, const char* name) {
    snprintf(out, n, "%s/%s", s_dir, name);
}

void very_hard_mod_use_dir(const char* dir) {
    snprintf(s_dir, sizeof s_dir, "%s", dir != NULL ? dir : "");
}

static bool save_valid(const VhSave* v) {
    return memcmp(v->magic, k_magic, sizeof k_magic) == 0 && v->size == sizeof *v && v->sum == save_sum(v)
           && v->release == (uint32_t)g_release && v->now.track < 47;
}

static bool save_read(void) {
    if (s_dir[0] == '\0') {
        return s_have;
    }
    static const char* const k_names[2] = {"very_hard.sav", "very_hard.bak"};
    for (int i = 0; i < 2; ++i) {
        char path[1100];
        save_path(path, sizeof path, k_names[i]);
        FILE* f = fopen_utf8(path, "rb");
        if (f == NULL) {
            continue;
        }
        const bool whole = fread(&s_save, sizeof s_save, 1, f) == 1;
        fclose(f);
        if (whole && save_valid(&s_save)) {
            return true;
        }
        printf("very hard mod: %s is not a save of this version\n", k_names[i]);
    }
    return false;
}

static void place_take(VhPlace* v) {
    memset(v, 0, sizeof *v);
    for (unsigned i = 0; i < BLOCK_SIZE; ++i) {
        v->block[i] = rd8(BLOCK + i);
    }
    for (unsigned i = 0; i < sizeof v->points; ++i) {
        v->points[i] = rd8(POINTS + i);
    }
    for (unsigned i = 0; i < sizeof v->order; ++i) {
        v->order[i] = rd8(ORDER + i);
    }
    v->track = rd16(0x0444);
    v->field = *vh_rivals_field();
}

static void save_write(void) {
    VhSave* v = &s_save;
    memcpy(v->magic, k_magic, sizeof k_magic);
    v->size = sizeof *v;
    v->release = (uint32_t)g_release;
    v->sum = save_sum(v);
    s_have = true;
    bool ok = true;
    if (s_dir[0] != '\0') {
        char path[1100], part[1100], old[1100];
        (void)SDL_CreateDirectory(s_dir);
        save_path(path, sizeof path, "very_hard.sav");
        save_path(part, sizeof part, "very_hard.tmp");
        /* the old one is kept: a write cut short never loses both, and another championship's stays
           as very_hard_previous.sav when a new one is begun over it */
        save_path(old, sizeof old, s_fresh ? "very_hard_previous.sav" : "very_hard.bak");
        FILE* f = fopen_utf8(part, "wb");
        ok = f != NULL && fwrite(v, sizeof *v, 1, f) == 1;
        if (f != NULL) {
            ok = fclose(f) == 0 && ok;
        }
        if (ok) {
            if (SDL_GetPathInfo(path, NULL)) {
                (void)SDL_RemovePath(old);
                (void)SDL_RenamePath(path, old);
            }
            ok = SDL_RenamePath(part, path);
        }
        if (!ok) {
            overlay_toast(tr("The Very Hard championship could not be saved"));
        }
    }
    s_fresh = s_fresh && !ok;
    if (s_trace || !ok) {
        printf("very hard mod: %s, track %u, at frame %lu\n", ok ? "saved" : "NOT saved", v->now.track, s_frame);
        fflush(stdout);
    }
}

/* Before a shop visit, and at the end of a system. */
static void save_now(void) {
    if (rd16(0x0444) >= 47) {
        return;  /* the championship is won */
    }
    place_take(&s_save.now);
    bool begins = true;
    for (unsigned i = 0; i < sizeof s_save.now.points; ++i) {
        begins = begins && s_save.now.points[i] == 0;
    }
    if (begins) {  /* no points yet: a system's first race */
        s_save.system = s_save.now;
    }
    if (s_raced) {  /* (nothing raced yet: an older championship's save stays) */
        save_write();
    }
}

/* CONTINUE: what a password gives (password_entry_check: the mode, the parts, the money, the track),
   and the names and controls beside them. The points and the order go in later (port_vh_track_snap):
   the championship's start clears them. */
static void save_take(void) {
    const VhPlace* v = &s_save.now;
    for (unsigned a = 0x037E; a < 0x03DC; ++a) {
        wr8(a, v->block[a - BLOCK]);
    }
    const uint16_t mode = (uint16_t)(v->block[MODE - BLOCK] | v->block[MODE + 1 - BLOCK] << 8);
    wr16(MODE, (uint16_t)((rd16(MODE) & 0x8400) | (mode & 0x0033) | 0x4010 | (HARD << 8)));
    wr16(0x0444, v->track);
    *vh_rivals_field() = v->field;
    s_continue = true;
}

void port_vh_password_screen_open(void) {
    if (!very_hard_active()) {
        password_screen_open();  /* CONTINUE stays on the menu's own screen */
    }
}

bool port_vh_password_entry(bool* carry) {
    if (!very_hard_active()) {
        if (!password_entry(carry)) {
            return false;
        }
        if (s_on && game_difficulty() == VERY_HARD) {  /* no password of the game's has it: played at hard */
            wr16(MODE, (uint16_t)((rd16(MODE) & 0xFCFF) | (HARD << 8)));
        }
        return true;
    }
    *carry = false;
    if (save_read()) {
        save_take();
        wr16(DP + 0x6C, (uint16_t)(rd16(DP + 0x6C) + 1));  /* the menus left, as after a password */
        if (s_trace) {
            printf("very hard mod: continued, track %u, at frame %lu\n", s_save.now.track, s_frame);
            fflush(stdout);
        }
        return true;
    }
    /* nothing to continue: said as the game says INVALID PASSWORD ($8A:BD6E) */
    static const char k_none[] = "NO SAVED CHAMPIONSHIP";
    wr16(DP + 0x3C, 0x0019);
    for (int i = 8; i != 0; --i) {
        wr16(DP + 0x68, (uint16_t)(rd16(DP + 0x68) + 1));
        print_centered(k_none, sizeof k_none - 1, false);
        wait_frames(5);
        wr16(DP + 0x68, 0);
        print_centered(k_none, sizeof k_none - 1, false);
        wait_frames(8);
    }
    return false;
}

/* The end of a system: the password's screen ($8A:BE2E), with a notice in its place. */
void port_vh_password_show(void) {
    if (!very_hard_active()) {
        password_show();
        return;
    }
    static const char k_saved[] = "CHAMPIONSHIP SAVED";
    save_now();
    const uint16_t handler = password_show_open();
    fade_out_wait();
    password_hdma_off();
    wipe_columns();
    password_show_graphics();
    wipe_columns();
    fade_in_start();
    wait_one_frame();
    wr16(DP + 0x8E, (uint16_t)(rd16(DP + 0x8E) + 1));  /* password_show_text, without the password */
    wr16(TEXT_FONT_SEL, (uint16_t)(rd16(TEXT_FONT_SEL) + 1));
    objects_clear_all();
    clear_tilemap_7f();
    wr16(0x0008, tg3000_rom16(0x80FC5F));
    wr16(DP + 0x8E, (uint16_t)(rd16(DP + 0x8E) + 1));
    wr16(DP + 0x3E, 0x0000);
    wr16(DP + 0x40, 0x001F);
    wr16(DP + 0x3C, 0x0010);
    wr16(DP + 0x68, 0);
    wr16(DP + 0x86, 0x0001);
    print_centered(k_saved, sizeof k_saved - 1, false);
    wait_frames(8);
    password_show_wait();
    wr16(0x0008, handler);
}

/* ---- the championship ---- */

static uint16_t to_bcd(uint32_t v) {
    return (uint16_t)((v / 1000u % 10u) << 12 | (v / 100u % 10u) << 8 | (v / 10u % 10u) << 4 | v % 10u);
}

void port_vh_champ_screen(bool first) {
    if (first) {
        s_running = false;  /* a championship begins: what the last one left does not count */
    }
    champ_screen(first);
}

bool port_vh_player_in_top5(void) {
    if (s_running && s_raced && very_hard_active()) {
        vh_rivals_system_end();  /* before the points are cleared */
    }
    const bool out = player_in_top5();
    if (out && s_running && s_raced && very_hard_active()) {  /* a system's end, the player not going on */
        s_save.now = s_save.system;  /* CONTINUE: that system again, from its first race */
        save_write();
    }
    return out;
}

uint16_t port_vh_track_snap(bool* overflow) {
    const uint16_t x = track_snap(overflow);
    if (!very_hard_active()) {
        s_continue = false;
        return x;
    }
    if (s_continue) {  /* player_in_top5 has cleared the points just before */
        s_continue = false;
        for (unsigned i = 0; i < sizeof s_save.now.points; ++i) {
            wr8(POINTS + i, s_save.now.points[i]);
        }
        for (unsigned i = 0; i < sizeof s_save.now.order; ++i) {
            wr8(ORDER + i, s_save.now.order[i]);
        }
        s_raced = true;
        s_fresh = false;
    } else {
        vh_rivals_new(x);  /* x: the races a star's name skipped */
        s_raced = false;
        s_fresh = true;
    }
    s_running = true;
    return x;
}

void port_vh_result_tally(void) {
    if (very_hard_active()) {
        save_now();  /* before the rivals shop: a championship continued sends them there again */
    }
    result_tally();
    if (very_hard_active()) {
        vh_rivals_shop();
    }
}

bool port_vh_prize_money_award(bool carry, bool* overflow) {
    if (very_hard_active()) {
        vh_rivals_prizes();
        s_raced = true;
    }
    const uint16_t place[2] = {rd16(0x03A8), rd16(0x03D7)};
    carry = prize_money_award(carry, overflow);
    for (int p = 0; p < 2 && very_hard_active(); ++p) {
        static const uint16_t k_money[2] = {0x038E, 0x03BD};
        const uint32_t paid = place[p] < 9 ? bonus_helper_place_prize(place[p]) : 0;
        const uint32_t least = vh_rivals_least_prize();
        if (place[p] < 10 && paid < least) {  /* the same least prize as the rivals' */
            const uint32_t more = least - paid;  /* decimal words: thousands here, below ten million */
            const uint16_t low = to_bcd(more % 10000u), high = to_bcd(more / 10000u);
            bool c = false, v = false;
            wr16(k_money[p], adc_decimal16(rd16(k_money[p]), low, &c, &v));
            wr16(k_money[p] + 2u, adc_decimal16(rd16(k_money[p] + 2u), high, &c, &v));
        }
    }
    return carry;
}

void port_vh_track_settings_load(void) {
    track_settings_load();
    const unsigned laps = rd16(0x1F06);
    if (very_hard_active() && (rd16(MODE) & 0x2000) == 0 && laps > 1) {  /* a track of one lap has two ends */
        wr16(0x1F06, (uint16_t)(laps * 2 < LAPS_MOST ? laps * 2 : LAPS_MOST));
    }
}

bool port_vh_sound_request_cooldown(uint16_t dp, uint16_t a, uint16_t x, uint16_t y) {
    if (a == 0xFF24 && very_hard_active()) {  /* car_pair_contact: D+$14 the car behind, D+$16 the one ahead */
        vh_rivals_contact(rd16(DP + 0x14), rd16(DP + 0x16));
    }
    return sound_request_cooldown(dp, a, x, y);
}

void port_vh_car_road_step(uint16_t car) {
    if (very_hard_active()) {
        vh_rivals_car_step(car);
    }
    car_road_step(car);
    if (very_hard_active()) {
        vh_rivals_car_after(car);
    }
}
