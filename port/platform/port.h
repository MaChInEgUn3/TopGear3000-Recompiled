// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef TG3000_PORT_H
#define TG3000_PORT_H

#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

int port_run(SDL_Renderer* r, const char* screen, unsigned long frame_limit);
void port_fatal(const char* what);
void port_input_event(const SDL_Event* event);
const uint8_t* port_sound_last_message(void);

/* Test only: buttons held by a script, OR'ed into controller 1; and into player 2, 3 or 4's
   (`player` 1-3: a movie's "2:", "3:" and "4:" lines). */
void port_input_set_test_mask(uint16_t mask);
void port_input_set_test_mask_player(int player, uint16_t mask);
/* Typing a password in (password_typer.c): while active, controller 1 reads `mask` alone and the
   player's buttons (keyboard, controllers, a test movie's) are hidden from the game. */
void port_input_set_typer(bool active, uint16_t mask);
/* Very Hard: buttons of player 0 or 1 the game does not get (an item that fails); 0: none. True while the
   player holds one of them. */
bool port_input_set_dead(int player, uint16_t mask);
/* Whether the game runs its second task now (the second player's half of the menus and the shop). */
bool port_in_second_task(void);
/* Test only: report player 2, 3 or 4 (`player` 1-3) plugged in whatever the controllers: player 2
   a standard controller in port 2 (during --movie replay), 3 or 4 a multitap there ("# pad3:
   present", "# pad4: present" in the movie). */
void port_input_set_pad_present(int player, bool present);
/* Test only: hold A+B for 6 frames from press_frame (0 = never); expect_return makes
   port_run return 2 if the screen function has not returned when the frame limit ends. */
void port_set_test_options(unsigned long press_frame, bool expect_return);
/* Test only: save the 256x224 framebuffer as a 24-bit BMP when frame_count reaches frame. */
void port_set_shot(unsigned long frame, const char* path);
/* Test only: save every `every`-th picture from frame first to last as DIR/port_NNNNN.bmp. */
void port_set_shots(unsigned long first, unsigned long last, unsigned long every, const char* dir);
/* Test only: start the game from a saved 128 KB game memory instead of zeroed memory. */
void port_set_start_wram(const char* path);
/* Test only: replay controller-1 input from a bench movie file with frame offset. */
void port_set_movie(const char* path, long offset);
/* Test only: from port frame on, the movie frame offset is offset (up to 16 switches; the latest
   frame not after the current one wins). */
void port_set_movie_offset_from(unsigned long frame, long offset);
/* Test only: write the 128 KB game memory to path at frame (before frame code runs). */
void port_set_wram_out(unsigned long frame, const char* path);
/* Test only: at the start of refresh `frame` (before its NMI), replace the game memory with the
   128 KB file at path (the original's, saved on the decomp's bench at the same point): a
   recording handed over, like --wram, for comparing pictures with the bench's. */
void port_set_wram_at(unsigned long frame, const char* path);
/* Test only (--wram-poke F ADDR VALUE, repeatable): one 16-bit word of game memory (ADDR 0..$1FFFE)
   set at refresh F, after that refresh's --wram-at. */
void port_set_wram_poke(unsigned long frame, uint32_t addr, uint16_t value);
/* Test only: at frame `frame`, compare the picture with the PNG at path (a bench picture),
   only where the screen says it drew (the race's slice), and print the count. */
void port_set_compare(unsigned long frame, const char* path);
/* Test only: disable 60.0988 fps frame pacing when fast is true. */
void port_set_fast(bool fast);
/* The port's frame counter (frames since port_run started). */
unsigned long port_frame_number(void);
/* Test only: at port frame `frame`, the menus' sound effect request `id` (as the menu code
   writes it). */
void port_add_test_effect(unsigned long frame, uint8_t id);
/* Test only: replay the original's recorded sound messages from the port's first request for
   song 1 (--sound-replay). False when the file cannot be opened. */
bool port_set_sound_replay(const char* path);
/* Screen refreshes per one-player race step (--race-refreshes): 2 (default) or 3; false for any
   other count (docs/DECISIONS.md, "Race pacing"). */
bool port_set_race_refreshes(int n);
/* QoL (off: the original's pacing): mode 1's views take one refresh each, the HUD one every other
   step (about 24 pictures a second per view instead of 15; the console's about 12). */
void port_set_split_smooth(bool on);
/* Test only (--hd-check K): every one-player race, title, intro (Mode 7 phases) and ticker picture
   drawn again at K, checked against itself. */
void port_set_hd_check(int k);
/* Developers (--window-shot FRAME FILE): the window's own pixels at FRAME (after the preset and
   the menu bar) saved as a BMP, once; the game goes on. */
void port_set_window_shot(unsigned long frame, const char* path);
/* Tests: the last picture put on the window by frame.c's own path (draw_game_texture), with
   the picture and the renderer given first (port_set_present_picture). A preset, when one is
   loaded, draws it; else the picture filters. */
void port_set_present_picture(SDL_Renderer* renderer, SDL_Texture* texture, const uint32_t* argb, int w, int h);
void port_present_picture(void);
/* Tests: --gpu-road-check K, the GPU road against the CPU road at K (frame.c). */
void port_set_gpu_road_check(int k);
/* Tests: --race-3d-check N, the one-player race pictures drawn in 3D counted, a pass line after N
   (frame.c; 3D mode, experimental). */
void port_set_race_3d_check(int n);
/* Developers, with --race-3d-check: --race-3d-shots FIRST EVERY DIR saves every EVERY-th frame's 3D
   picture from FIRST as DIR/race3d_NNNNN.bmp. */
void port_set_race_3d_shots(unsigned long first, unsigned long every, const char* dir);
/* Tests, with --race-3d-check: at FRAME print its 3D cards' count and the pairs of a car's or an
   object's own cards that overlap on the screen at different depths. */
void port_set_race_3d_cards(unsigned long frame);
/* EXPERIMENTAL, off by default (--race-60, [game] race_60): the race one refresh a step, about 60
   pictures a second; the one-player race's HUD drawn after the frame-taking NMI; the split race
   paced as --split-smooth (docs/DECISIONS.md, "Experimental: 60 pictures a second in the race"). */
void port_set_race_60(bool on);
/* Test only (--race-trace): one line per game second of the race (the refreshes the game counted
   since its loop's start, $1E9E summed): the clock, the player's car, the other cars' progress. */
void port_set_race_trace(bool on);
/* Test only (--pads-trace): a line when the game's pad words ($000C-$001C, held) or its VS players
   word ($03DC) change. */
void port_set_pads_trace(bool on);
/* Test only (--race-info-trace): print the top five, fuel and protection as they change (race_info.h). */
void port_set_race_info_trace(bool on);
/* Test only (--bonus-trace): print the secret-bonus helper's race ends and prizes (bonus_helper.h). */
void port_set_bonus_trace(bool on);
/* Test only: the refresh count of each race step from a recording of the original (one count
   per line, step 1 first; --race-refresh-replay). False when the file cannot be opened. */
bool port_set_race_refresh_replay(const char* path);
/* The debug report (--debug-report, report.c): a folder reports/<date_time> next to the
   program with the session's buttons (a movie), and on a stop or F12 the game's memory. */
bool port_report_start(int argc, char* argv[]);
const char* port_report_dir(void);
/* pad[0] is controller 1; pad[1..3] and present[1..3] players 2-4 as the game reads them. */
void port_report_inputs(unsigned long frame, const uint16_t pad[4], const bool present[4]);
void port_report_mark(unsigned long frame);
void port_report_stop(unsigned long frame, const char* what);
/* The in-game menu (overlay.cpp, set once per refresh by frame.c): while blocked the game sees
   no button of the keyboard or the controllers; on unblocking, the buttons held then stay hidden
   from the game until released. */
void port_input_set_blocked(bool blocked);
/* Hide the SNES buttons bound to this key, if it is held, from the game until they are released
   (after Alt+Enter: Return is Start by default). */
void port_input_hide_key(SDL_Scancode key);
/* The debug report: a line "# menu: <what> at frame <frame>" (a setting changed in the in-game
   menu; the movie reader skips it). */
void port_report_note(unsigned long frame, const char* what);
/* The debug report: a line "# 3d: <what> at frame <frame>" (3D mode, experimental: why a race
   picture is shown in 2D, or that 3D draws again; the movie reader skips it). */
void port_report_3d(unsigned long frame, const char* what);
/* The sound device ran dry before this frame (device_feed.h): a tester's "the sound popped". */
void port_report_sound(unsigned long frame);
/* Player 2, 3 or 4 (`player` 1-3) as the game would read it now (input.c), and whether it is
   plugged in. */
uint16_t port_input_pad_now(int player, bool* present);
/* The connected controllers, for the in-game menu (input.c): how many, the i-th one's name and
   SDL GUID string (in connection order; "" past the end), which of them plays as player 0 to 3
   now ([players] in settings.h; -1: none), and whether an input is held on the i-th one now
   (`in` is a settings.h pad_input; a stick direction or a trigger past its 'on' threshold). */
int port_input_pad_count(void);
const char* port_input_pad_name(int i);
void port_input_pad_guid(int i, char* out, size_t n);
int port_input_player_pad_index(int player);
bool port_input_pad_input_down(int i, int in);
/* The i-th controller's SDL id (its events' `which`), 0 past the end. */
SDL_JoystickID port_input_pad_id(int i);
/* Print a summary of the currently loaded sound set (slots, sizes, total PCM samples). */
void port_sound_print_set_summary(void);
/* The race HUD's BG3 tile $157 (never sent in the race): true, with its 16 bytes as the game
   last wrote them, when every write over it since the 64 KB clear was seen (video_events.c). */
bool video_left_over_157(const uint8_t** bytes);
/* Two-task split state: whether the split is active, and which task half (0=top, 1=bottom) is running. */
bool port_split_active(void);
/* The NMI hook at $0008 of the bank-$80 handler ($80:8807), as the USA's address (the loaded
   release's, code_us: docs/releases-jp-eu.md). The screens compare it with the USA's hooks. */
uint16_t port_nmi_hook(void);
int port_current_task_half(void);

#endif
