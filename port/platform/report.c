// SPDX-License-Identifier: GPL-3.0-or-later

/* The debug report (--debug-report), for testers: a folder reports/<date_time> next to the
   program, with
   - inputs.txt: every change of the controllers' buttons, by frame, in the decomp bench's movie
     format (replay: --movie inputs.txt, no offset; its header names the settings);
   - on a stop (port_fatal): stop.txt (the message and the frame) and wram_stop.bin (the game's
     memory at the stop);
   - on F12: a line in inputs.txt and wram_<frame>.bin (a moment the tester wants looked at);
   - a line "# menu: ... at frame N" in inputs.txt for each setting changed in the in-game menu
     (F10): the ones that change the game wait for the next start, so the replay stays exact.
   Nothing leaves the tester's computer: they send the folder themselves. */

#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L /* localtime_r */
#endif

#include <SDL3/SDL.h>

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "file_utf8.h"
#include "gpu_present.h"
#include "gpu_race3d.h"
#include "gpu_road.h"
#include "port.h"
#include "present_filter.h"
#include "settings.h"
#include "speed_units.h"
#include "tg3000.h"

static FILE* g_rec = NULL;
static char g_dir[1024];
static uint16_t g_last[4];        /* controller 1, players 2-4: the last buttons written */
static int g_present_last[4] = {-1, -1, -1, -1};  /* players 2-4 ([1..3]): plugged in; -1 before the first frame */

static void buttons_text(uint16_t mask, char out[16]) {
    static const char button_chars[] = "BYsSUDLRAXlr";
    int n = 0;
    for (int i = 0; i < 12; ++i) {
        if (mask & (0x8000u >> i)) {
            out[n++] = button_chars[i];
        }
    }
    if (n == 0) {
        out[n++] = '.';
    }
    out[n] = '\0';
}

static bool write_wram(const char* name) {
    char path[1100];
    snprintf(path, sizeof path, "%s/%s", g_dir, name);
    FILE* f = fopen_utf8(path, "wb");
    if (f == NULL) {
        return false;
    }
    const bool ok = fwrite(g_ram, 1, sizeof g_ram, f) == sizeof g_ram;
    fclose(f);
    return ok;
}

bool port_report_start(int argc, char* argv[]) {
    const char* base = SDL_GetBasePath();
    char reports[960];
    snprintf(reports, sizeof reports, "%sreports", base != NULL ? base : "");
    SDL_CreateDirectory(reports);
    time_t now = time(NULL);
    struct tm tmv;
#ifdef _WIN32
    localtime_s(&tmv, &now);
#else
    localtime_r(&now, &tmv);
#endif
    char stamp[32];
    strftime(stamp, sizeof stamp, "%Y%m%d_%H%M%S", &tmv);
    snprintf(g_dir, sizeof g_dir, "%s/%s", reports, stamp);
    if (!SDL_CreateDirectory(g_dir)) {
        return false;
    }
    char path[1100];
    snprintf(path, sizeof path, "%s/inputs.txt", g_dir);
    g_rec = fopen_utf8(path, "w");
    if (g_rec == NULL) {
        return false;
    }
    fprintf(g_rec, "# Top Gear 3000 port, a tester's session (--debug-report). Replay with\n");
    fprintf(g_rec, "# --movie inputs.txt, the same options plus the replay options\n"
                   "# below, and no --movie-offset.\n# options:");
    for (int i = 1; i < argc; ++i) {
        fprintf(g_rec, " %s", argv[i]);
    }
    fprintf(g_rec, "\n");
    /* The settings in effect (tg3000.ini and the command line). A replay (--movie) does not
       read tg3000.ini, so it needs them as options. */
    const port_settings* cfg = settings_current();
    fprintf(g_rec, "# settings: split_smooth=%s race_refreshes=%d race_60=%s\n",
            cfg->split_smooth ? "true" : "false", cfg->race_refreshes, cfg->race_60 ? "true" : "false");
    /* what drew the window (presentation only: a replay's game is the same on any renderer) */
    fprintf(g_rec, "# renderer: %s (in use: %s), picture_filter=%s crt_curvature=%s internal_scale=%d gpu_road=%s\n",
            gpu_present_renderer_names[cfg->renderer], gpu_present_in_use(),
            present_filter_names[cfg->picture_filter], cfg->crt_curvature ? "true" : "false",
            cfg->internal_scale, gpu_road_on() ? "on" : "off");
    /* 3D mode (experimental): presentation only too; why a race picture stays 2D: "# 3d:" lines */
    fprintf(g_rec, "# video: race_3d=%s race_3d_camera=%s\n", cfg->race_3d ? "on" : "off",
            gpu_race3d_camera_names[cfg->race_3d_camera]);
    /* the menu's own settings that touch the game (a replay has no menu: it shows the game's own
       units, the race itself unchanged) */
    fprintf(g_rec, "# menu settings: speed_units=%s\n", speed_units_names[cfg->speed_units]);
    /* the cheats in effect at the start (a change in the menu is a "# menu:" line below) */
    fprintf(g_rec, "# cheats: shop_unlock=%s\n", cfg->cheat_shop_unlock ? "true" : "false");
    fprintf(g_rec, "# mods: whiteout_mod=%s very_hard_mod=%s\n", cfg->whiteout_mod ? "true" : "false",
            cfg->very_hard_mod ? "true" : "false");
    fprintf(g_rec, "# replay options: --race-refreshes %d%s%s%s%s%s\n", cfg->race_refreshes,
            cfg->split_smooth ? " --split-smooth" : "", cfg->race_60 ? " --race-60" : "",
            cfg->cheat_shop_unlock ? " --cheat-shop-unlock" : "", cfg->whiteout_mod ? " --whiteout-mod" : "",
            cfg->very_hard_mod ? " --very-hard-mod" : "");
    fflush(g_rec);
    return true;
}

const char* port_report_dir(void) {
    return g_rec != NULL ? g_dir : NULL;
}

void port_report_inputs(unsigned long frame, const uint16_t pad[4], const bool present[4]) {
    if (g_rec == NULL) {
        return;
    }
    char text[16];
    if (g_present_last[1] < 0) {  /* after the first frame's events: the controllers plugged in */
        /* players 3 and 4 (a multitap) are left out of a replay unless "present" */
        for (int p = 1; p < 4; ++p) {
            fprintf(g_rec, "# pad%d: %s\n", p + 1, present[p] ? "present" : "absent");
            g_present_last[p] = present[p] ? 1 : 0;
        }
    }
    for (int p = 0; p < 4; ++p) {
        if (pad[p] != g_last[p]) {
            buttons_text(pad[p], text);
            if (p == 0) {
                fprintf(g_rec, "%lu %s\n", frame, text);
            } else {
                fprintf(g_rec, "%lu %d:%s\n", frame, p + 1, text);
            }
            g_last[p] = pad[p];
        }
    }
    for (int p = 1; p < 4; ++p) {
        if ((present[p] ? 1 : 0) != g_present_last[p]) {
            fprintf(g_rec, "# pad%d %s at frame %lu (not replayed)\n", p + 1, present[p] ? "plugged" : "unplugged",
                    frame);
            g_present_last[p] = present[p] ? 1 : 0;
        }
    }
    fflush(g_rec);
}

void port_report_mark(unsigned long frame) {
    if (g_rec == NULL) {
        return;
    }
    char name[64];
    snprintf(name, sizeof name, "wram_%lu.bin", frame);
    write_wram(name);
    fprintf(g_rec, "# F12 at frame %lu (%s)\n", frame, name);
    fflush(g_rec);
}

void port_report_note(unsigned long frame, const char* what) {
    if (g_rec == NULL) {
        return;
    }
    fprintf(g_rec, "# menu: %s at frame %lu\n", what, frame);
    fflush(g_rec);
}

void port_report_3d(unsigned long frame, const char* what) {
    if (g_rec == NULL) {
        return;
    }
    fprintf(g_rec, "# 3d: %s at frame %lu\n", what, frame);
    fflush(g_rec);
}

void port_report_sound(unsigned long frame) {
    if (g_rec == NULL) {
        return;
    }
    fprintf(g_rec, "# sound: the device ran dry before frame %lu\n", frame);
    fflush(g_rec);
}

void port_report_stop(unsigned long frame, const char* what) {
    if (g_rec == NULL) {
        return;
    }
    fprintf(g_rec, "# stop at frame %lu\n", frame);
    fclose(g_rec);
    g_rec = NULL;
    write_wram("wram_stop.bin");
    char path[1100];
    snprintf(path, sizeof path, "%s/stop.txt", g_dir);
    FILE* f = fopen_utf8(path, "w");
    if (f != NULL) {
        fprintf(f, "frame %lu\n%s\n", frame, what);
        fclose(f);
    }
}
