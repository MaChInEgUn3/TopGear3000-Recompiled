// SPDX-License-Identifier: GPL-3.0-or-later

/* The in-game menu (overlay.h), drawn with Dear ImGui (MIT, deps/imgui). The only C++ in the
   port; the game and the rest of the port stay C.

   Layout: a menu bar above the game's picture (View, Game, Controls, Help; F10 hides and shows
   it, [game] show_menu). The window is taller by the bar's height, and the picture is drawn below
   it (overlay_game_rect), never covered or scaled by it. The bar's dropdowns, and a centred
   settings panel with sections (F1, or the dropdowns' "... settings" items) over the dimmed
   picture. The look follows the owner's other port's menu ("the look", below; docs/DECISIONS.md,
   "The menu's look: the Forbidden Memories port's family").
   The game's picture itself is never changed: the dimming is a translucent rectangle drawn over it.

   What it may change, and when (docs/DECISIONS.md, "The in-game menu (F10)"):
   - the events (overlay_event) and overlay_sync act at the refresh's event poll, before anything
     reads the buttons; overlay_frame (called while the picture is drawn, which on some screens is
     before the game's frame code) only queues the player's choices for the next overlay_sync;
   - with only the bar shown, the game keeps the keyboard and the controllers (the bar takes the
     mouse); with a dropdown or the panel open, a pause or a "press a key", the menu has them and
     the game sees no button;
   - the window (scale, fullscreen, the bar) and the key and button mapping apply at once: the
     game never sees them, only the buttons, which the debug report records as the game reads
     them;
   - split_smooth and race_refreshes change the game's pacing: they are written to tg3000.ini and
     take effect at the next start, so a session's replay stays exact;
   - game memory is written only at overlay_sync: the cheats (cheats.h) and the speed units
     (speed_units.h); the passwords and the records sections only read what their modules keep;
   - each change is saved to tg3000.ini and noted in the debug report ("# menu: ... at frame N"). */

#include "overlay.h"

#include <imgui.h>
#include <imgui_internal.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>

#include <float.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

extern "C" {
#include "bonus_helper.h"
#include "bonus_mod.h"
#include "cheats.h"
#include "game_codes.h"
#include "gpu_present.h"
#include "game_names.h"
#include "mixer.h"
#include "password_typer.h"
#include "password_vault.h"
#include "port.h"
#include "present_filter.h"
#include "savestate.h"
#include "settings.h"
#include "speed_units.h"
#include "track_records.h"
}

#ifndef TG3000_VERSION
#define TG3000_VERSION "unknown"
#endif

/* The font built into the program (CMakeLists.txt, from deps/imgui/fonts/Roboto-Medium.ttf). */
extern const unsigned char tg3000_overlay_font[];
extern const unsigned int tg3000_overlay_font_size;

namespace {

/* ---- the look ----

   The same family as the owner's other port's menu (Yu-Gi-Oh! Forbidden Memories recompiled,
   src/pc/platform/menu.c and saves/save_menu.c there; its design only, none of its code): a flat
   dark bar of plain labels, the open one filled in blue; square dropdowns with a thin edge and a
   soft shadow, rows of one height, the row under the mouse or the cursor filled in blue with
   white text, a column of check boxes and radio discs at the left, shortcuts and hints in grey at
   the right, a small triangle for a sub-menu, thin lines between groups; and for the big panel,
   a framed box over the game (a thin blue frame on translucent navy, the title in gold, the
   chosen row in a deeper blue, the keys in grey along the bottom). Everything is sized in `ui`
   units: the font is 13 of them, a row 26. */

ImVec4 rgb(int r, int g, int b, float a = 1.0f) {
    return ImVec4(r / 255.0f, g / 255.0f, b / 255.0f, a);
}

/* the bar and the dropdowns */
const ImVec4 k_bar = rgb(28, 30, 36);            /* the bar */
const ImVec4 k_bar_edge = rgb(10, 11, 14);       /* the line under it */
const ImVec4 k_bar_hover = rgb(50, 53, 61);      /* a bar label under the mouse; a button */
const ImVec4 k_drop = rgb(37, 40, 47);           /* a dropdown */
const ImVec4 k_drop_edge = rgb(64, 68, 78);      /* its edge, the lines between groups */
const ImVec4 k_accent = rgb(59, 130, 246);       /* the open menu, the row under the cursor */
const ImVec4 k_mark = rgb(154, 158, 168);        /* an empty check box or radio disc */
const ImVec4 k_white = rgb(255, 255, 255);       /* text on the accent */
/* the panel */
const ImVec4 k_frame = rgb(96, 120, 192);        /* its frame */
const ImVec4 k_frame_bg = rgb(12, 14, 24, 0.93f);
const ImVec4 k_row = rgb(58, 90, 168);           /* the chosen row */
const ImVec4 k_row_hover = rgb(34, 38, 58);      /* a row under the mouse */
const ImVec4 k_title = rgb(255, 216, 112);       /* the panel's title, a key waiting */
const ImVec4 k_heading = rgb(150, 178, 240);     /* a group's heading */
/* text, and the colours the pages give their lines (the game's own: green kept, yellow chosen) */
const ImVec4 k_text = rgb(240, 241, 245);
const ImVec4 k_text_muted = rgb(140, 143, 154);
const ImVec4 k_green = rgb(110, 220, 150);
const ImVec4 k_yellow = rgb(255, 216, 112);
/* older names the pages may still use */
const ImVec4 k_navy_deep = rgb(12, 14, 24);
const ImVec4 k_navy = k_drop;
const ImVec4 k_navy_light = k_bar_hover;
const ImVec4 k_navy_hover = rgb(70, 74, 85);
const ImVec4 k_green_dim = k_drop_edge;
const ImU32 k_dim = IM_COL32(0, 0, 0, 120);      /* over the game's picture behind the panel */
const ImVec4 k_clear = ImVec4(0, 0, 0, 0);

void apply_colours(ImGuiStyle& st) {
    ImVec4* c = st.Colors;
    c[ImGuiCol_Text] = k_text;
    c[ImGuiCol_TextDisabled] = k_text_muted;
    c[ImGuiCol_WindowBg] = k_frame_bg;
    c[ImGuiCol_ChildBg] = k_clear;
    c[ImGuiCol_PopupBg] = k_drop;
    c[ImGuiCol_MenuBarBg] = k_bar;
    c[ImGuiCol_Border] = k_drop_edge;
    c[ImGuiCol_BorderShadow] = k_clear;
    c[ImGuiCol_FrameBg] = k_bar_hover;
    c[ImGuiCol_FrameBgHovered] = k_navy_hover;
    c[ImGuiCol_FrameBgActive] = k_accent;
    c[ImGuiCol_TitleBg] = k_bar;
    c[ImGuiCol_TitleBgActive] = k_bar;
    c[ImGuiCol_TitleBgCollapsed] = k_bar;
    c[ImGuiCol_ScrollbarBg] = k_clear;
    c[ImGuiCol_ScrollbarGrab] = rgb(70, 76, 96);
    c[ImGuiCol_ScrollbarGrabHovered] = k_frame;
    c[ImGuiCol_ScrollbarGrabActive] = k_accent;
    c[ImGuiCol_CheckMark] = k_white;
    c[ImGuiCol_SliderGrab] = k_text;
    c[ImGuiCol_SliderGrabActive] = k_white;
    c[ImGuiCol_Button] = k_bar_hover;
    c[ImGuiCol_ButtonHovered] = k_navy_hover;
    c[ImGuiCol_ButtonActive] = k_accent;
    c[ImGuiCol_Header] = k_row;
    c[ImGuiCol_HeaderHovered] = k_row_hover;
    c[ImGuiCol_HeaderActive] = k_row;
    c[ImGuiCol_Separator] = k_drop_edge;
    c[ImGuiCol_SeparatorHovered] = k_drop_edge;
    c[ImGuiCol_SeparatorActive] = k_accent;
    c[ImGuiCol_ResizeGrip] = k_clear;
    c[ImGuiCol_ResizeGripHovered] = k_clear;
    c[ImGuiCol_ResizeGripActive] = k_clear;
    c[ImGuiCol_Tab] = k_bar_hover;
    c[ImGuiCol_TabHovered] = k_navy_hover;
    c[ImGuiCol_TabSelected] = k_row;
    c[ImGuiCol_TabSelectedOverline] = k_accent;
    c[ImGuiCol_TabDimmed] = k_bar_hover;
    c[ImGuiCol_TabDimmedSelected] = k_row;
    c[ImGuiCol_TabDimmedSelectedOverline] = k_accent;
    c[ImGuiCol_TableHeaderBg] = k_bar;
    c[ImGuiCol_TableBorderStrong] = k_drop_edge;
    c[ImGuiCol_TableBorderLight] = k_drop_edge;
    c[ImGuiCol_TableRowBg] = k_clear;
    c[ImGuiCol_TableRowBgAlt] = ImVec4(1, 1, 1, 0.03f);
    c[ImGuiCol_TextSelectedBg] = ImVec4(k_accent.x, k_accent.y, k_accent.z, 0.35f);
    /* the cursor is the row's own blue fill; the outline ImGui adds is the same blue */
    c[ImGuiCol_NavCursor] = k_accent;
    c[ImGuiCol_ModalWindowDimBg] = ImVec4(0.0f, 0.0f, 0.0f, 0.5f);
}

/* ---- sizes: everything follows the window, so the menu is crisp at every scale and in
   fullscreen (the font is rasterised at the size used) ---- */

/* The game's whole scale for a window of w x h (as the logical presentation would choose). */
int scale_for(int w, int h) {
    const int k = (w / 256) < (h / 224) ? (w / 256) : (h / 224);
    return k < 1 ? 1 : k;
}

/* The bar's unit for a window of game scale k: 1 up to 2x (512 x 448), a quarter more for each
   scale above, at most 2.5. */
float ui_for(int k) {
    float u = 1.0f + 0.25f * (float)(k - 2);
    return u < 1.0f ? 1.0f : (u > 2.5f ? 2.5f : u);
}

float font_px_for(int k) {
    return roundf(13.0f * ui_for(k));  /* 13 up to 2x, 16 at 3x, 20 at 4x (1080p), 33 at 8x */
}

/* The bar's height for a window of game scale k: twice the font (26 units). */
float bar_height_for(int k) {
    return 2.0f * font_px_for(k);
}

void apply_sizes(ImGuiStyle& st, float f) {
    const float u = f / 13.0f;
    st.FontSizeBase = f;
    st.FontScaleMain = 1.0f;
    st.FontScaleDpi = 1.0f;
    st.WindowPadding = ImVec2(roundf(12.0f * u), roundf(10.0f * u));
    /* the bar: 26 units tall, a label's box 12 units each side of it */
    st.FramePadding = ImVec2(roundf(10.0f * u), f * 0.5f);
    st.ItemSpacing = ImVec2(roundf(12.0f * u), roundf(6.0f * u));
    st.ItemInnerSpacing = ImVec2(roundf(6.0f * u), roundf(4.0f * u));
    st.CellPadding = ImVec2(roundf(6.0f * u), roundf(4.0f * u));
    st.IndentSpacing = roundf(16.0f * u);
    st.ScrollbarSize = roundf(8.0f * u);
    st.GrabMinSize = roundf(10.0f * u);
    /* square everywhere, as the reference */
    st.WindowRounding = 0.0f;
    st.ChildRounding = 0.0f;
    st.FrameRounding = 0.0f;
    st.PopupRounding = 0.0f;
    st.ScrollbarRounding = 0.0f;
    st.GrabRounding = 0.0f;
    st.TabRounding = 0.0f;
    st.WindowBorderSize = 1.0f;
    st.ChildBorderSize = 0.0f;
    st.PopupBorderSize = 1.0f;
    st.FrameBorderSize = 0.0f;
    st.TabBorderSize = 0.0f;
    st.TabBarOverlineSize = roundf(2.0f * u);
    st.SeparatorTextBorderSize = 1.0f;
    st.DisplaySafeAreaPadding = ImVec2(0.0f, 0.0f);
    st.WindowMinSize = ImVec2(f * 4.0f, f * 2.0f);
}

/* ---- state ---- */

/* The SNES buttons' names as the menu shows them (settings_buttons' order). */
const char* const k_button_label[SETTINGS_BUTTONS] = {
    "Up", "Down", "Left", "Right", "A", "B", "X", "Y", "L", "R", "Start", "Select",
};

enum Capture { CAPTURE_NONE, CAPTURE_KEY, CAPTURE_PAD };
enum Tab {
    TAB_VIDEO, TAB_GAME, TAB_SOUND, TAB_CONTROLS, TAB_STATES, TAB_BONUS, TAB_RECORDS, TAB_PASSWORDS, TAB_CODES,
    TAB_CHEATS, TAB_ABOUT, TAB_COUNT
};
const char* const k_tab_label[TAB_COUNT] = {"Video",   "Game",    "Sound",     "Controls", "Save states", "Bonus",
                                            "Records", "Passwords", "Codes",   "Cheats",   "About"};

/* Queued notes for the debug report (one line each). */
const int k_notes_max = 32;

struct State {
    bool ready = false;
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    bool bar = true;          /* the bar shown (settings_current()->show_menu, applied) */
    bool engaged = false;     /* the menu has the keyboard and the controllers (latched) */
    bool popup_open = false;  /* a dropdown of the bar was open at the last overlay_frame */
    bool paused = false;
    bool panel = false;       /* the settings panel */
    int tab = TAB_VIDEO;      /* the panel's tab shown at the last overlay_frame */
    int tab_request = -1;     /* a tab to show (from the dropdowns, L1/R1) */
    bool in_section = false;  /* a narrow window: a section open (else the sections' list) */
    /* cheats (cheats.h): this session only, applied by overlay_sync */
    bool cheat_track_select = false;
    bool cheat_never_fail = false;
    uint32_t want_money = 0;
    /* the notice on the picture (overlay_toast): its text and when it was given */
    char toast[96] = {};
    Uint64 toast_ms = 0;
    /* queued by overlay_frame, applied by overlay_sync */
    int want_pause = -1;  /* -1: no change; 0: resume; 1: pause */
    /* Alt+Enter's key: the SNES buttons it is bound to are hidden from the game until released */
    SDL_Scancode hide_key = SDL_SCANCODE_UNKNOWN;
    /* the settings as the menu edits them (the file's); applied and saved by overlay_sync */
    port_settings edit{};
    bool dirty = false;
    char notes[k_notes_max][96] = {};
    int note_count = 0;
    /* "press a key" */
    Capture capture = CAPTURE_NONE;
    int capture_button = -1;
    char capture_message[96] = {};
    /* the controller button just captured: until it is released, ImGui's controller navigation
       is off (it polls the controller itself and would take the same press as "activate") */
    int pad_release_wait = -1;
    char status[128] = {};
    /* the sound (mixer.h): the window in front, and the volumes to tell the mixer at overlay_sync */
    bool focused = true;
    bool sound_dirty = true;
};

State g;

void vnote(const char* fmt, va_list ap) {
    if (g.note_count >= k_notes_max) {
        return;
    }
    vsnprintf(g.notes[g.note_count], sizeof g.notes[0], fmt, ap);
    ++g.note_count;
}

__attribute__((format(printf, 1, 2))) void note(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vnote(fmt, ap);
    va_end(ap);
}

/* A setting changed in g.edit: applied and saved at the next overlay_sync. */
__attribute__((format(printf, 1, 2))) void changed(const char* fmt, ...) {
    g.dirty = true;
    va_list ap;
    va_start(ap, fmt);
    vnote(fmt, ap);
    va_end(ap);
}

const char* key_name(SDL_Scancode sc) {
    const char* n = SDL_GetScancodeName(sc);
    return (n != nullptr && n[0] != '\0') ? n : "(none)";
}

/* SDL names the face buttons by their place on an Xbox controller. */
const char* pad_name(SDL_GamepadButton b) {
    switch (b) {
        case SDL_GAMEPAD_BUTTON_SOUTH: return "a (bottom)";
        case SDL_GAMEPAD_BUTTON_EAST: return "b (right)";
        case SDL_GAMEPAD_BUTTON_WEST: return "x (left)";
        case SDL_GAMEPAD_BUTTON_NORTH: return "y (top)";
        default: break;
    }
    const char* n = SDL_GetGamepadStringForButton(b);
    return n != nullptr ? n : "(none)";
}

/* Give SNES button i the key sc; a button that had sc gets i's old key (no key does two). */
void bind_key(int i, SDL_Scancode sc) {
    for (int j = 0; j < SETTINGS_BUTTONS; ++j) {
        if (j != i && g.edit.keys[j] == sc) {
            g.edit.keys[j] = g.edit.keys[i];
            changed("keys.%s=%s", settings_buttons[j].name, SDL_GetScancodeName(g.edit.keys[j]));
        }
    }
    g.edit.keys[i] = sc;
    changed("keys.%s=%s", settings_buttons[i].name, SDL_GetScancodeName(sc));
}

void bind_pad(int i, SDL_GamepadButton b) {
    for (int j = 0; j < SETTINGS_BUTTONS; ++j) {
        if (j != i && g.edit.pad[j] == b) {
            g.edit.pad[j] = g.edit.pad[i];
            changed("pad.%s=%s", settings_buttons[j].name, SDL_GetGamepadStringForButton(g.edit.pad[j]));
        }
    }
    g.edit.pad[i] = b;
    changed("pad.%s=%s", settings_buttons[i].name, SDL_GetGamepadStringForButton(b));
}

void end_capture() {
    g.capture = CAPTURE_NONE;
    g.capture_button = -1;
    g.capture_message[0] = '\0';
}

/* The key or button pressed while a "press a key" waits. True: the event was taken. */
bool capture_event(const SDL_Event* e) {
    if (e->type == SDL_EVENT_KEY_DOWN) {
        if (e->key.repeat) {
            return true;
        }
        const SDL_Scancode sc = e->key.scancode;
        if (sc == SDL_SCANCODE_ESCAPE) {
            end_capture();
            return true;
        }
        if (g.capture != CAPTURE_KEY) {
            return true;  /* waiting for a controller button: only Esc counts */
        }
        if (sc == SDL_SCANCODE_F10 || sc == SDL_SCANCODE_F12 || sc == SDL_SCANCODE_F1 || sc == SDL_SCANCODE_F5
            || sc == SDL_SCANCODE_F9 || sc == SDL_SCANCODE_F6 || sc == SDL_SCANCODE_F7) {
            /* F5 / F9: save and load a state; F6 / F7: its slot (savestate.c) */
            snprintf(g.capture_message, sizeof g.capture_message, "%s is the port's own key: choose another.",
                     key_name(sc));
            return true;
        }
        /* only a key tg3000.ini can name (its name read back gives the same key) */
        const char* name = SDL_GetScancodeName(sc);
        if (name == nullptr || name[0] == '\0' || SDL_GetScancodeFromName(name) != sc) {
            snprintf(g.capture_message, sizeof g.capture_message, "This key has no name the settings file can keep.");
            return true;
        }
        bind_key(g.capture_button, sc);
        end_capture();
        return true;
    }
    if (e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        if (g.capture == CAPTURE_PAD) {
            bind_pad(g.capture_button, (SDL_GamepadButton)e->gbutton.button);
            g.pad_release_wait = e->gbutton.button;
            end_capture();
        }
        return true;
    }
    /* releases (the Enter or the button that started the capture) and the rest go to ImGui */
    return false;
}

bool is_mouse_event(Uint32 type) {
    return type == SDL_EVENT_MOUSE_MOTION || type == SDL_EVENT_MOUSE_BUTTON_DOWN
           || type == SDL_EVENT_MOUSE_BUTTON_UP || type == SDL_EVENT_MOUSE_WHEEL;
}

bool is_input_event(Uint32 type) {
    switch (type) {
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
        case SDL_EVENT_TEXT_EDITING:
        case SDL_EVENT_TEXT_INPUT:
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        case SDL_EVENT_GAMEPAD_BUTTON_UP:
        case SDL_EVENT_GAMEPAD_AXIS_MOTION:
            return true;
        default:
            return is_mouse_event(type);
    }
}

void set_pause(bool pause) {
    if (pause != g.paused) {
        g.paused = pause;
        note("%s", pause ? "paused" : "resumed");
    }
}

void open_panel(int tab) {
    g.panel = true;
    g.tab_request = tab;
}

void close_panel() {
    g.panel = false;
    end_capture();
}

/* The window for these settings: in a window (not fullscreen, not maximised) 256x224 times the
   scale, plus the bar's height when it is shown. */
void apply_window(const port_settings& from, const port_settings& to) {
    if (to.fullscreen != from.fullscreen) {
        SDL_SetWindowFullscreen(g.window, to.fullscreen);
    }
    const bool resize = to.window_scale != from.window_scale || to.fullscreen != from.fullscreen
                        || to.show_menu != from.show_menu;
    if (to.fullscreen || !resize) {
        return;
    }
    if (to.window_scale != from.window_scale || to.fullscreen != from.fullscreen) {
        if (SDL_GetWindowFlags(g.window) & SDL_WINDOW_MAXIMIZED) {
            SDL_RestoreWindow(g.window);
        }
    } else if (SDL_GetWindowFlags(g.window) & SDL_WINDOW_MAXIMIZED) {
        return;  /* the bar alone: a maximised window keeps its size, the picture moves */
    }
    const int s = to.window_scale;
    const int bar = to.show_menu ? (int)bar_height_for(s) : 0;
    SDL_SetWindowSize(g.window, 256 * s, 224 * s + bar);
}

/* ---- drawing helpers ---- */

float g_u = 1.0f;  /* the bar's and the dropdowns' unit, this frame (font / 13) */

ImU32 col(const ImVec4& c, float alpha = 1.0f) {
    return ImGui::GetColorU32(ImVec4(c.x, c.y, c.z, c.w * alpha));
}

/* A Selectable that draws nothing of its own (the caller draws the row); the mouse over it moves
   the keyboard / controller cursor there too, so one row is lit at a time. */
bool flat_selectable(const char* id, ImVec2 size, ImGuiSelectableFlags flags = 0) {
    ImGui::PushStyleColor(ImGuiCol_Header, k_clear);
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, k_clear);
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, k_clear);
    ImGui::PushStyleColor(ImGuiCol_NavCursor, k_clear);
    const bool pressed =
        ImGui::Selectable(id, false, flags | (ImGuiSelectableFlags)ImGuiSelectableFlags_SetNavIdOnHover, size);
    ImGui::PopStyleColor(4);
    return pressed;
}

/* A button: the one that acts blue with white text, the others grey with a thin edge. */
bool choice(const char* label, bool chosen, ImVec2 size = ImVec2(0.0f, 0.0f)) {
    ImGui::PushStyleColor(ImGuiCol_Button, chosen ? k_accent : k_bar_hover);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, chosen ? rgb(96, 154, 250) : k_navy_hover);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, chosen ? rgb(37, 99, 205) : k_accent);
    ImGui::PushStyleColor(ImGuiCol_Text, chosen ? k_white : k_text);
    ImGui::PushStyleColor(ImGuiCol_Border, k_drop_edge);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, chosen ? 0.0f : 1.0f);
    const bool pressed = ImGui::Button(label, size);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(5);
    return pressed;
}

[[maybe_unused]] void green_text(const char* text) {
    ImGui::PushStyleColor(ImGuiCol_Text, k_green);
    ImGui::TextUnformatted(text);
    ImGui::PopStyleColor();
}

/* The marks, in `u` units: a check box 14 square (blue with a white tick when on, an outline when
   off), a radio disc 14 across (blue with a white dot, or a ring), and the small triangle of a
   sub-menu or of a value that steps. `x` is the mark's left, `mid` its middle. */
void draw_check(ImDrawList* dl, float x, float mid, bool on, float u) {
    const float s = roundf(14.0f * u);
    const float top = roundf(mid - s * 0.5f);
    x = roundf(x);
    if (on) {
        dl->AddRectFilled(ImVec2(x, top), ImVec2(x + s, top + s), col(k_accent));
        const ImVec2 tick[3] = {ImVec2(x + 3.0f * u, top + 7.5f * u), ImVec2(x + 6.0f * u, top + 10.5f * u),
                                ImVec2(x + 11.0f * u, top + 4.0f * u)};
        dl->AddPolyline(tick, 3, col(k_white), ImDrawFlags_None, 2.0f * u);
    } else {
        const float t = roundf(u) < 1.0f ? 1.0f : roundf(u);
        dl->AddRect(ImVec2(x + t * 0.5f, top + t * 0.5f), ImVec2(x + s - t * 0.5f, top + s - t * 0.5f), col(k_mark),
                    0.0f, ImDrawFlags_None, t);
    }
}

void draw_radio(ImDrawList* dl, float x, float mid, bool on, float u, const ImVec4& under) {
    const ImVec2 c(x + 7.0f * u, mid);
    if (on) {
        dl->AddCircleFilled(c, 7.0f * u, col(k_accent));
        dl->AddCircleFilled(c, 3.0f * u, col(k_white));
    } else {
        dl->AddCircleFilled(c, 7.0f * u, col(k_mark));
        dl->AddCircleFilled(c, 6.0f * u, col(under));
    }
}

/* A small triangle, `dir` 1 pointing right, -1 left; `x` its left. */
void draw_arrow(ImDrawList* dl, float x, float mid, int dir, ImU32 colour, float u) {
    const float span = 4.0f * u;
    const float half = 3.5f * u;
    if (dir > 0) {
        dl->AddTriangleFilled(ImVec2(x, mid - half), ImVec2(x + span, mid), ImVec2(x, mid + half), colour);
    } else {
        dl->AddTriangleFilled(ImVec2(x + span, mid - half), ImVec2(x + span, mid + half), ImVec2(x, mid), colour);
    }
}

/* ---- the bar and its dropdowns ----

   ImGui's own menus (BeginMenu: the mouse, the keyboard and the controller work them, sub-menus
   open beside), each row drawn here: rows of 26 units that touch, a 12-unit margin then a 22-unit
   column for the marks, the hint or the sub-menu's triangle at the right, the row under the
   cursor filled in blue with white text. */

enum Mark { MARK_NONE, MARK_CHECK, MARK_RADIO };

float drop_row_h() {
    return 2.0f * ImGui::GetFontSize();
}

/* The width a row needs inside the dropdown's 3-unit side padding. */
float drop_row_w(const char* label, const char* hint, bool submenu) {
    const float u = g_u;
    float w = 12.0f * u + 22.0f * u + ImGui::CalcTextSize(label, nullptr, true).x + 12.0f * u - 6.0f * u;
    if (hint != nullptr && hint[0] != '\0') {
        w += 28.0f * u + ImGui::CalcTextSize(hint).x;
    } else if (submenu) {
        w += 28.0f * u + 8.0f * u;
    }
    return w;
}

/* The row at the cursor: from the dropdown's padding to its other side, the whole row height
   (the dropdown's item spacing is the row's height less the font's, so the rows touch). */
void drop_row_rect(ImVec2 cursor, ImVec2* r0, ImVec2* r1) {
    ImGuiWindow* win = ImGui::GetCurrentWindow();
    const float sp = ImGui::GetStyle().ItemSpacing.y;
    r0->x = cursor.x;
    r0->y = cursor.y - IM_TRUNC(sp * 0.5f);
    r1->x = win->WorkRect.Max.x;
    r1->y = r0->y + drop_row_h();
}

void drop_row_draw(ImDrawList* dl, ImVec2 r0, ImVec2 r1, const char* label, const char* hint, Mark mark, bool state,
                   bool hot, bool enabled, bool submenu) {
    const float u = g_u;
    const float f = ImGui::GetFontSize();
    const float mid = roundf((r0.y + r1.y) * 0.5f);
    const float left = r0.x - roundf(3.0f * u);  /* the dropdown's edge */
    const float right = r1.x + roundf(3.0f * u);
    hot = hot && enabled;
    if (hot) {
        dl->AddRectFilled(r0, r1, col(k_accent));
    }
    const ImU32 ink = col(!enabled ? k_text_muted : (hot ? k_white : k_text));
    const ImU32 dim = col(!enabled ? k_text_muted : (hot ? k_white : k_text_muted));
    if (mark == MARK_CHECK) {
        draw_check(dl, left + 12.0f * u, mid, state, u);
    } else if (mark == MARK_RADIO) {
        draw_radio(dl, left + 12.0f * u, mid, state, u, hot ? k_accent : k_drop);
    }
    const char* end = ImGui::FindRenderedTextEnd(label);
    const float ty = roundf(mid - f * 0.5f);
    dl->AddText(ImVec2(roundf(left + 34.0f * u), ty), ink, label, end);
    if (hint != nullptr && hint[0] != '\0') {
        const float hw = ImGui::CalcTextSize(hint).x;
        dl->AddText(ImVec2(roundf(right - 12.0f * u - hw), ty), dim, hint);
    } else if (submenu) {
        draw_arrow(dl, right - 12.0f * u - 4.0f * u, mid, 1, ink, u);
    }
}

/* One row: an action, a check box or a radio disc. True when chosen. */
bool drop_item(const char* label, const char* hint = nullptr, Mark mark = MARK_NONE, bool state = false,
               bool enabled = true) {
    ImGui::PushID(label);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float w = drop_row_w(label, hint, false);
    ImGui::BeginDisabled(!enabled);
    const bool pressed = flat_selectable(
        "##item", ImVec2(w, 0.0f),
        ImGuiSelectableFlags_SpanAvailWidth | (ImGuiSelectableFlags)ImGuiSelectableFlags_SelectOnRelease);
    const bool hot = ImGui::IsItemHovered() || ImGui::IsItemFocused();
    ImGui::EndDisabled();
    ImVec2 r0;
    ImVec2 r1;
    drop_row_rect(p, &r0, &r1);
    drop_row_draw(ImGui::GetWindowDrawList(), r0, r1, label, hint, mark, state, hot, enabled, false);
    ImGui::PopID();
    return pressed && enabled;
}

/* A grey line of text that is not a choice (a group's note). */
void drop_note(const char* text) {
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::Dummy(ImVec2(drop_row_w(text, nullptr, false), ImGui::GetFontSize()));
    ImVec2 r0;
    ImVec2 r1;
    drop_row_rect(p, &r0, &r1);
    drop_row_draw(ImGui::GetWindowDrawList(), r0, r1, text, nullptr, MARK_NONE, false, false, false, false);
}

/* A thin line between groups, 9 units tall. */
void drop_separator() {
    const float u = g_u;
    ImGuiWindow* win = ImGui::GetCurrentWindow();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float top = p.y - IM_TRUNC(ImGui::GetStyle().ItemSpacing.y * 0.5f);
    const float y = roundf(top + 4.0f * u);
    win->DrawList->AddRectFilled(ImVec2(win->Pos.x + roundf(12.0f * u), y),
                                 ImVec2(win->Pos.x + win->Size.x - roundf(12.0f * u), y + 1.0f), col(k_drop_edge));
    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + roundf(9.0f * u)));
}

/* The soft shadow right of and below the dropdown being drawn (6 units, darker near the edge), on
   the background layer: under every menu, over the game's picture. */
void drop_shadow() {
    const ImVec2 p = ImGui::GetWindowPos();
    const ImVec2 s = ImGui::GetWindowSize();
    ImDrawList* bg = ImGui::GetBackgroundDrawList();
    const float n = roundf(6.0f * g_u);  /* how far it reaches */
    const float x0 = p.x + s.x;
    const float y0 = p.y + s.y;
    const ImU32 dark = IM_COL32(0, 0, 0, 110);
    const ImU32 none = IM_COL32(0, 0, 0, 0);
    /* two gradient strips fading away from the edges, and the corner between them fading from its
       inner corner; both start a little in from the dropdown's own corners */
    bg->AddRectFilledMultiColor(ImVec2(x0, p.y + n * 0.5f), ImVec2(x0 + n, y0), dark, none, none, dark);
    bg->AddRectFilledMultiColor(ImVec2(p.x + n * 0.5f, y0), ImVec2(x0, y0 + n), dark, dark, none, none);
    bg->AddRectFilledMultiColor(ImVec2(x0, y0), ImVec2(x0 + n, y0 + n), dark, none, none, none);
}

/* The padding of the dropdown opened next: 3 units at the sides, 4 above the first row. */
void push_drop_padding() {
    const float f = ImGui::GetFontSize();
    /* never taller than the window below the bar: a long dropdown in a small window scrolls */
    const float room = ImGui::GetIO().DisplaySize.y - 2.0f * f - 2.0f;
    ImGui::SetNextWindowSizeConstraints(ImVec2(0.0f, 0.0f), ImVec2(FLT_MAX, room > 4.0f * f ? room : 4.0f * f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(roundf(3.0f * g_u), roundf(4.0f * g_u) + f * 0.5f));
}

/* Captures (--menu-capture) open a dropdown and its first sub-menu without the mouse. */
int g_force_menu = -1;
bool g_force_sub = false;
bool g_close_menus = false;

/* A row that opens a sub-menu beside the dropdown. True while it is open: then drop_sub_end. */
bool drop_sub_begin(const char* label) {
    ImGuiWindow* win = ImGui::GetCurrentWindow();
    ImDrawList* dl = win->DrawList;
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImVec2 r0;
    ImVec2 r1;
    drop_row_rect(p, &r0, &r1);
    if (g_force_sub) {
        ImGui::OpenPopup(label);
        g_force_sub = false;
    }
    ImGui::PushStyleColor(ImGuiCol_Text, k_clear);
    ImGui::PushStyleColor(ImGuiCol_Header, k_clear);
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, k_clear);
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, k_clear);
    ImGui::PushStyleColor(ImGuiCol_NavCursor, k_clear);
    push_drop_padding();
    const bool open = ImGui::BeginMenu(label);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(5);
    const bool hot = open || ImGui::IsItemHovered() || ImGui::IsItemFocused();
    const float w = drop_row_w(label, nullptr, true);
    if (win->DC.CursorMaxPos.x < p.x + w) {
        win->DC.CursorMaxPos.x = p.x + w;  /* the dropdown is wide enough for this row too */
    }
    drop_row_draw(dl, r0, r1, label, nullptr, MARK_NONE, false, hot, true, true);
    return open;
}

void drop_sub_end() {
    drop_shadow();
    ImGui::EndMenu();
}

const char* const k_filter_label[PICTURE_FILTER_COUNT] = {"Sharp", "Smooth", "Scanlines", "CRT"};

void menu_view() {
    if (drop_sub_begin("Window scale")) {
        for (int s = 1; s <= SETTINGS_WINDOW_SCALE_MAX; ++s) {
            char label[16];
            char size[32];
            snprintf(label, sizeof label, "%dx", s);
            snprintf(size, sizeof size, "%d x %d", 256 * s, 224 * s);
            if (drop_item(label, size, MARK_RADIO, g.edit.window_scale == s) && g.edit.window_scale != s) {
                g.edit.window_scale = s;
                changed("window_scale=%d", s);
            }
        }
        drop_sub_end();
    }
    if (drop_sub_begin("Picture filter")) {
        for (int i = 0; i < PICTURE_FILTER_COUNT; ++i) {
            if (drop_item(k_filter_label[i], nullptr, MARK_RADIO, g.edit.picture_filter == i)
                && g.edit.picture_filter != i) {
                g.edit.picture_filter = i;
                changed("picture_filter=%s", present_filter_names[i]);
            }
        }
        drop_sub_end();
    }
    if (drop_item("Fullscreen", "Alt+Enter", MARK_CHECK, g.edit.fullscreen)) {
        g.edit.fullscreen = !g.edit.fullscreen;
        changed("fullscreen=%s", g.edit.fullscreen ? "true" : "false");
    }
    drop_separator();
    if (drop_item("Hide menu bar", "F10")) {
        g.edit.show_menu = false;
        changed("show_menu=false");
    }
    drop_separator();
    if (drop_item("Video settings...")) {
        open_panel(TAB_VIDEO);
    }
}

void menu_game() {
    if (drop_item("Pause game", "Esc resumes", MARK_CHECK, g.paused)) {
        g.want_pause = g.paused ? 0 : 1;
    }
    if (drop_item("Secret bonuses on the bar", nullptr, MARK_CHECK, g.edit.bonus_helper)) {
        g.edit.bonus_helper = !g.edit.bonus_helper;
        changed("bonus_helper=%s", g.edit.bonus_helper ? "true" : "false");
    }
    if (drop_item("How the secret bonuses work...")) {
        open_panel(TAB_BONUS);
    }
    if (drop_item("Passwords...")) {
        open_panel(TAB_PASSWORDS);
    }
    if (drop_item("Track records...")) {
        open_panel(TAB_RECORDS);
    }
    drop_separator();
    drop_note("Next start (saved now):");
    if (drop_item("Smoother split race", nullptr, MARK_CHECK, g.edit.split_smooth)) {
        g.edit.split_smooth = !g.edit.split_smooth;
        changed("split_smooth=%s (next start)", g.edit.split_smooth ? "true" : "false");
    }
    if (drop_sub_begin("Race refreshes per step")) {
        if (drop_item("2: no console slowdown", nullptr, MARK_RADIO, g.edit.race_refreshes == 2)
            && g.edit.race_refreshes != 2) {
            g.edit.race_refreshes = 2;
            changed("race_refreshes=%d (next start)", 2);
        }
        if (drop_item("3: the console's heavy scenes", nullptr, MARK_RADIO, g.edit.race_refreshes == 3)
            && g.edit.race_refreshes != 3) {
            g.edit.race_refreshes = 3;
            changed("race_refreshes=%d (next start)", 3);
        }
        drop_sub_end();
    }
    drop_separator();
    if (drop_item("Game settings...")) {
        open_panel(TAB_GAME);
    }
}

void reset_keys() {
    port_settings d;
    settings_defaults(&d);
    for (int i = 0; i < SETTINGS_BUTTONS; ++i) {
        g.edit.keys[i] = d.keys[i];
    }
    changed("keys=defaults");
}

void reset_pad() {
    port_settings d;
    settings_defaults(&d);
    for (int i = 0; i < SETTINGS_BUTTONS; ++i) {
        g.edit.pad[i] = d.pad[i];
    }
    changed("pad=defaults");
}

void menu_controls() {
    if (drop_item("Keyboard and controller...", "F1")) {
        open_panel(TAB_CONTROLS);
    }
    drop_separator();
    if (drop_item("Keyboard: back to the defaults")) {
        reset_keys();
    }
    if (drop_item("Controller: back to the defaults")) {
        reset_pad();
    }
}

void menu_help() {
    if (drop_item("Controls")) {
        open_panel(TAB_CONTROLS);
    }
    if (drop_item("Secret bonuses")) {
        open_panel(TAB_BONUS);
    }
    if (drop_item("The game's secret codes")) {
        open_panel(TAB_CODES);
    }
    drop_separator();
    if (drop_item("About")) {
        open_panel(TAB_ABOUT);
    }
}

/* ---- the secret bonuses (bonus_helper.h) ---- */

const ImVec4 k_lost = rgb(220, 70, 70);

/* Credits with thousands separators (four rotating buffers, for one line's use). */
const char* credits(uint32_t v) {
    static char buf[4][16];
    static int n = 0;
    char* out = buf[n++ & 3];
    char digits[12];
    const int len = snprintf(digits, sizeof digits, "%lu", (unsigned long)v);
    int o = 0;
    for (int i = 0; i < len; ++i) {
        if (i > 0 && (len - i) % 3 == 0) {
            out[o++] = ',';
        }
        out[o++] = digits[i];
    }
    out[o] = 0;
    return out;
}

enum BonusState { BS_KEPT, BS_LOST, BS_PENDING, BS_ARMED };

struct BonusTag {
    int bit;
    const char* name;   /* on the bar, one player */
    const char* letter; /* on the bar, two players */
    const char* rule;
};

const BonusTag k_tags[] = {
    {BONUS_NITRO, "NITRO", "N", "Cross the line of the last lap with a nitro still burning."},
    {BONUS_NO_RAM, "CARS", "C", "Never run into another car from behind (being hit, or rubbing side by side, "
                                "does not cost it)."},
    {BONUS_NO_OBJECT, "OBJECTS", "O", "Never hit an object beside the track."},
    {BONUS_ON_ROAD, "ROAD", "R", "Never leave the road."},
    /* bonus B: a MOD, shown only while it is on (bonus_mod.h) */
    {BONUS_UNUSED, "JUMP/WARP", "B", "Mod (not in the original game): cross the last lap's line with a JUMP or a "
                                     "WARP active."},
};

/* Bonus B's tag only while the mod is on. */
bool tag_shown(const BonusTag& t) {
    return t.bit != BONUS_UNUSED || bonus_mod_on();
}

BonusState bonus_state(const BonusCar& c, int bit) {
    const bool set = (c.bits >> bit) & 1;
    if (bit != BONUS_NITRO && bit != BONUS_UNUSED) {
        return set ? BS_KEPT : BS_LOST;
    }
    if (set) {
        return BS_KEPT;
    }
    if (c.finished || bonus_helper_laps_left(&c) == 0) {
        return BS_LOST;
    }
    const bool armed = bit == BONUS_NITRO ? c.nitro_timer != 0 : (c.jump || c.warp);
    return armed && bonus_helper_laps_left(&c) == 1 ? BS_ARMED : BS_PENDING;
}

ImVec4 bonus_colour(BonusState st) {
    switch (st) {
        case BS_KEPT: return k_green;
        case BS_LOST: return k_lost;
        case BS_ARMED: return k_yellow;
        default: return k_text_muted;
    }
}

const char* bonus_state_text(BonusState st, int bit) {
    switch (st) {
        case BS_KEPT: return bit == BONUS_NITRO || bit == BONUS_UNUSED ? "won" : "still yours";
        case BS_LOST: return "lost for this race";
        case BS_ARMED:
            return bit == BONUS_UNUSED ? "a jump or a warp on the last lap: cross the line now"
                                       : "nitro burning on the last lap: cross the line now";
        default:
            return bit == BONUS_UNUSED ? "not yet: needs a jump or a warp active at the finish"
                                       : "not yet: needs a nitro burning at the finish";
    }
}

/* The credits the car's bonuses pay as they stand (the nitro's only once won). */
uint32_t bonus_total(const BonusCar& c) {
    uint32_t v = 0;
    for (const BonusTag& t : k_tags) {
        if (tag_shown(t) && bonus_state(c, t.bit) == BS_KEPT) {
            v += bonus_helper_value(t.bit);
        }
    }
    return v;
}

void bonus_tooltip(const BonusCar& c, const BonusTag& t) {
    if (!ImGui::IsItemHovered()) {
        return;
    }
    const BonusState st = bonus_state(c, t.bit);
    ImGui::BeginTooltip();
    ImGui::PushStyleColor(ImGuiCol_Text, k_green);
    ImGui::Text("%s bonus: %s credits", t.name, credits(bonus_helper_value(t.bit)));
    ImGui::PopStyleColor();
    ImGui::TextUnformatted(t.rule);
    ImGui::PushStyleColor(ImGuiCol_Text, bonus_colour(st));
    ImGui::TextUnformatted(bonus_state_text(st, t.bit));
    ImGui::PopStyleColor();
    ImGui::EndTooltip();
}

/* ---- the bar's right end in a race: the bonuses ---- */

enum BonusLook { BONUS_NAMES, BONUS_LETTERS, BONUS_TOTALS };

/* One car's tags and total, as text pieces; draw = false only measures. */
float bonus_line(const BonusCar& c, const char* who, BonusLook look, bool draw) {
    const float sp = ImGui::GetStyle().ItemSpacing.x;
    float w = 0.0f;
    auto piece = [&](const char* text, ImVec4 colour) {
        if (draw) {
            ImGui::PushStyleColor(ImGuiCol_Text, colour);
            ImGui::TextUnformatted(text);
            ImGui::PopStyleColor();
        }
        w += ImGui::CalcTextSize(text).x + sp;
    };
    if (who != nullptr) {
        piece(who, k_text);
    }
    if (look != BONUS_TOTALS) {
        for (const BonusTag& t : k_tags) {
            if (!tag_shown(t)) {
                continue;
            }
            piece(look == BONUS_LETTERS ? t.letter : t.name, bonus_colour(bonus_state(c, t.bit)));
            if (draw) {
                bonus_tooltip(c, t);
            }
        }
    }
    char total[24];
    snprintf(total, sizeof total, "+%luk", (unsigned long)(bonus_total(c) / 1000u));
    piece(total, k_yellow);
    return w;
}

/* Both cars when the screen is split. */
float bonus_bar(const BonusStatus& b, BonusLook look, bool draw) {
    if (b.players != 2) {
        return bonus_line(b.car[0], "BONUS", look, draw);
    }
    const BonusLook two = look == BONUS_NAMES ? BONUS_LETTERS : look;
    float w = bonus_line(b.car[0], "P1", two, draw);
    const float gap = ImGui::GetStyle().ItemSpacing.x;
    if (draw) {
        ImGui::Dummy(ImVec2(gap, 0.0f));
        ImGui::SameLine();
    }
    w += gap * 2.0f;
    return w + bonus_line(b.car[1], "P2", two, draw);
}

/* The bar's menus, left to right. */
struct BarMenu {
    const char* label;
    void (*body)();
};
const BarMenu k_bar_menus[] = {
    {"View", menu_view}, {"Game", menu_game}, {"Controls", menu_controls}, {"Help", menu_help}};
const int k_bar_menu_count = (int)(sizeof k_bar_menus / sizeof k_bar_menus[0]);

/* One of the bar's labels, its box from *x: 12 units each side of the label, the whole bar's
   height; filled blue while its dropdown is open, grey under the mouse. */
void bar_menu(int i, float* x) {
    const BarMenu& m = k_bar_menus[i];
    const float s = roundf(12.0f * g_u);
    const float f = ImGui::GetFontSize();
    const ImVec2 wp = ImGui::GetWindowPos();
    const float bar_h = ImGui::GetWindowHeight();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float x0 = *x;
    const float x1 = x0 + ImGui::CalcTextSize(m.label).x + 2.0f * s;
    char id[32];
    snprintf(id, sizeof id, "%s##bar", m.label);
    /* ImGui puts a bar label's box half its spacing left of the cursor */
    ImGui::SetCursorPosX(x0 - wp.x + s * 0.5f);
    if (g_force_menu == i) {
        ImGui::OpenPopup(id);
        g_force_menu = -1;
    }
    ImGui::PushStyleColor(ImGuiCol_Text, k_clear);
    ImGui::PushStyleColor(ImGuiCol_Header, k_clear);
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, k_clear);
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, k_clear);
    ImGui::PushStyleColor(ImGuiCol_NavCursor, k_clear);
    push_drop_padding();
    const bool open = ImGui::BeginMenu(id);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(5);
    const bool hovered = !open && ImGui::IsItemHovered();
    if (open || hovered) {
        dl->AddRectFilled(ImVec2(x0, wp.y), ImVec2(x1, wp.y + bar_h - 1.0f), col(open ? k_accent : k_bar_hover));
    }
    dl->AddText(ImVec2(x0 + s, wp.y + roundf((bar_h - f) * 0.5f)), col(open ? k_white : k_text), m.label);
    *x = x1;
    if (open) {
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, drop_row_h() - f));
        m.body();
        ImGui::PopStyleVar();
        drop_shadow();
        ImGui::EndMenu();
    }
}

void draw_bar() {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    const bool shown = ImGui::BeginMainMenuBar();
    ImGui::PopStyleVar();
    if (!shown) {
        return;
    }
    const ImVec2 wp = ImGui::GetWindowPos();
    const float bar_w = ImGui::GetWindowWidth();
    const float bar_h = ImGui::GetWindowHeight();
    const float f = ImGui::GetFontSize();
    const float s = roundf(12.0f * g_u);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float x = wp.x;
    for (int i = 0; i < k_bar_menu_count; ++i) {
        bar_menu(i, &x);
    }

    /* the right end: the pause, the race's bonuses or the keys; whatever does not fit the room
       left is drawn shorter, or not at all (never cut by the window's edge) */
    const ImGuiStyle& st = ImGui::GetStyle();
    const float room = wp.x + bar_w - x - s;
    const float ty = wp.y + roundf((bar_h - f) * 0.5f);
    BonusStatus bonus;
    const bool show_bonus = !g.paused && settings_current()->bonus_helper && bonus_helper_read(&bonus);
    float right_w = 0.0f;
    int what = 0;  /* 0 nothing, 1 the pause, 2 the bonuses, 3 the keys */
    BonusLook look = BONUS_NAMES;
    const char* hint = "F1 settings    F10 hide bar";
    const float resume_w = ImGui::CalcTextSize("Resume").x + 2.0f * s;
    if (g.paused) {
        right_w = ImGui::CalcTextSize("PAUSED").x + s + resume_w;
        what = right_w <= room + s ? 1 : 0;
    } else if (show_bonus) {
        static const BonusLook k_looks[3] = {BONUS_NAMES, BONUS_LETTERS, BONUS_TOTALS};
        for (BonusLook l : k_looks) {
            right_w = bonus_bar(bonus, l, false) - st.ItemSpacing.x;
            if (right_w <= room) {
                look = l;
                what = 2;
                break;
            }
        }
    } else {
        right_w = ImGui::CalcTextSize(hint).x;
        if (right_w > room) {
            hint = "F1  F10";
            right_w = ImGui::CalcTextSize(hint).x;
        }
        what = right_w <= room ? 3 : 0;
    }
    if (what == 1) {
        /* PAUSED in gold, then Resume as a blue label at the bar's right end */
        const float rx = wp.x + bar_w - resume_w;
        dl->AddText(ImVec2(rx - s - ImGui::CalcTextSize("PAUSED").x, ty), col(k_title), "PAUSED");
        ImGui::SetCursorScreenPos(ImVec2(rx, wp.y));
        if (ImGui::InvisibleButton("##resume", ImVec2(resume_w, bar_h - 1.0f))) {
            g.want_pause = 0;
        }
        const bool hover = ImGui::IsItemHovered() || ImGui::IsItemFocused();
        dl->AddRectFilled(ImVec2(rx, wp.y), ImVec2(wp.x + bar_w, wp.y + bar_h - 1.0f),
                          col(hover ? rgb(96, 154, 250) : k_accent));
        dl->AddText(ImVec2(rx + s, ty), col(k_white), "Resume");
    } else if (what == 2) {
        ImGui::SetCursorScreenPos(ImVec2(wp.x + bar_w - s - right_w, ImGui::GetCursorScreenPos().y));
        bonus_bar(bonus, look, true);
    } else if (what == 3) {
        dl->AddText(ImVec2(wp.x + bar_w - s - right_w, ty), col(k_text_muted), hint);
    }
    /* the dark line under the bar */
    dl->AddRectFilled(ImVec2(wp.x, wp.y + bar_h - 1.0f), ImVec2(wp.x + bar_w, wp.y + bar_h), col(k_bar_edge));
    ImGui::EndMainMenuBar();
}

/* ---- the settings panel: a framed box over the game, the sections down its left, the open
   one's rows beside them ----

   Every setting is one full-width row: its name, a grey line under it, its value at the right (a
   check box for On / Off, else the value between two small triangles). The row under the cursor
   is filled in blue; a click or Enter / A steps the value forward, Left / Right step it either
   way. The font follows the window's height (13 units); a line that does not fit ends in "..."
   (its whole text on hover), so nothing runs past an edge. A narrow window shows the sections as
   a list first and one section at a time (Back returns). */

float g_pf = 13.0f;  /* the panel's font size, this frame (13 of its units) */

float pu() {
    return g_pf / 13.0f;
}

/* `text` at `pos`, cut to `max_w` with "..." when it is wider; true when cut. */
bool text_fit(ImDrawList* dl, ImVec2 pos, ImU32 colour, const char* text, float max_w) {
    if (max_w <= 0.0f) {
        return true;
    }
    if (ImGui::CalcTextSize(text).x <= max_w) {
        dl->AddText(pos, colour, text);
        return false;
    }
    const float dots = ImGui::CalcTextSize("...").x;
    char buf[256];
    size_t n = strlen(text);
    if (n > sizeof buf - 4) {
        n = sizeof buf - 4;
    }
    while (n > 0) {
        memcpy(buf, text, n);
        buf[n] = '\0';
        if (ImGui::CalcTextSize(buf).x + dots <= max_w) {
            break;
        }
        --n;
    }
    memcpy(buf + n, "...", 4);
    dl->AddText(pos, colour, buf);
    return true;
}

/* The row's box; *focused while it has the cursor (the mouse moves the cursor too). */
bool row_box(const char* id, float h, bool* focused) {
    const float w = ImGui::GetContentRegionAvail().x;
    const bool clicked = flat_selectable(id, ImVec2(w, h));
    *focused = ImGui::IsItemFocused() || ImGui::IsItemHovered();
    if (ImGui::IsItemFocused()) {
        ImGui::SetItemDefaultFocus();
    }
    return clicked;
}

bool key_left() {
    return ImGui::IsKeyPressed(ImGuiKey_LeftArrow) || ImGui::IsKeyPressed(ImGuiKey_GamepadDpadLeft);
}
bool key_right() {
    return ImGui::IsKeyPressed(ImGuiKey_RightArrow) || ImGui::IsKeyPressed(ImGuiKey_GamepadDpadRight);
}

/* A setting: returns -1 or +1 when the player steps it, 0 otherwise. */
int setting_row(const char* id, const char* label, const char* desc, const char* value) {
    const float f = g_pf;
    const float u = pu();
    const bool has_desc = desc != nullptr && desc[0] != '\0';
    const float pad = roundf(12.0f * u);
    const float w = ImGui::GetContentRegionAvail().x;
    /* On / Off is a check box; any other value sits between two small triangles */
    const bool check = strcmp(value, "On") == 0 || strcmp(value, "Off") == 0;
    const float arrow_w = roundf(4.0f * u);
    const float gap = roundf(8.0f * u);
    const float value_w = check ? roundf(14.0f * u) : ImGui::CalcTextSize(value).x + 2.0f * (arrow_w + gap);
    const float text_w = w - pad * 2.0f - value_w - roundf(16.0f * u);
    /* the line under the name wraps (beside the value): the row grows to hold it */
    const float desc_h = has_desc ? ImGui::CalcTextSize(desc, nullptr, false, text_w).y : 0.0f;
    const float h = has_desc ? roundf(7.0f * u) + f + roundf(3.0f * u) + desc_h + roundf(7.0f * u) : roundf(26.0f * u);
    ImGui::PushID(id);
    const ImVec2 a = ImGui::GetCursorScreenPos();
    bool focused = false;
    int step = row_box("##row", h, &focused) ? 1 : 0;
    const bool keyboard = ImGui::IsItemFocused();
    if (keyboard && key_left()) {
        step = -1;
    } else if (keyboard && key_right()) {
        step = 1;
    }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (focused) {
        dl->AddRectFilled(a, ImVec2(a.x + w, a.y + h), col(k_row));
    }
    const float ty = has_desc ? a.y + roundf(7.0f * u) : a.y + roundf((h - f) * 0.5f);
    const float mid = ty + roundf(f * 0.5f);
    /* the value, at the right */
    const float vx = a.x + w - pad - value_w;
    if (check) {
        draw_check(dl, vx, mid, value[1] == 'n', u);
    } else {
        const ImU32 arrows = col(focused ? k_white : k_text_muted);
        draw_arrow(dl, vx, mid, -1, arrows, u);
        dl->AddText(ImVec2(vx + arrow_w + gap, ty), col(focused ? k_white : k_text), value);
        draw_arrow(dl, a.x + w - pad - arrow_w, mid, 1, arrows, u);
    }
    /* the name and its line, never under the value */
    const bool cut = text_fit(dl, ImVec2(a.x + pad, ty), col(focused ? k_white : k_text), label, text_w);
    if (has_desc) {
        dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(a.x + pad, ty + f + roundf(3.0f * u)),
                    col(focused ? rgb(208, 218, 242) : k_text_muted), desc, nullptr, text_w);
    }
    if (cut && ImGui::IsItemHovered()) {
        ImGui::SetTooltip("%s", label);
    }
    ImGui::PopID();
    return step;
}

/* A line to read (no value): its name at the left, a figure at the right, a line under it. */
void info_row(const char* label, ImVec4 label_colour, const char* figure, const char* desc) {
    const float f = g_pf;
    const float u = pu();
    const bool has_desc = desc != nullptr && desc[0] != '\0';
    const float pad = roundf(12.0f * u);
    const float w = ImGui::GetContentRegionAvail().x;
    const ImVec2 a = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float fig_w = figure != nullptr ? ImGui::CalcTextSize(figure).x : 0.0f;
    const float ty = a.y + roundf(5.0f * u);
    if (figure != nullptr) {
        dl->AddText(ImVec2(a.x + w - pad - fig_w, ty), col(k_text), figure);
    }
    text_fit(dl, ImVec2(a.x + pad, ty), col(label_colour), label, w - pad * 2.0f - fig_w - roundf(16.0f * u));
    ImGui::Dummy(ImVec2(w, f + roundf(5.0f * u)));
    if (has_desc) {
        ImGui::SetCursorScreenPos(ImVec2(a.x + pad, ImGui::GetCursorScreenPos().y - ImGui::GetStyle().ItemSpacing.y
                                                         + roundf(2.0f * u)));
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + w - pad * 2.0f);
        ImGui::PushStyleColor(ImGuiCol_Text, k_text_muted);
        ImGui::TextWrapped("%s", desc);
        ImGui::PopStyleColor();
        ImGui::PopTextWrapPos();
    }
    ImGui::Dummy(ImVec2(w, roundf(4.0f * u)));
}

/* A paragraph, wrapped inside the page. */
void para(const char* text, ImVec4 colour = k_text_muted) {
    const float pad = roundf(12.0f * pu());
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + pad);
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - pad);
    ImGui::PushStyleColor(ImGuiCol_Text, colour);
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
    ImGui::PopTextWrapPos();
    ImGui::Dummy(ImVec2(0.0f, roundf(4.0f * pu())));
}

/* A group's heading inside a page: its name in light blue, a thin line on to the right edge. */
void heading(const char* title) {
    const float u = pu();
    const float f = g_pf;
    ImGui::Dummy(ImVec2(0.0f, roundf(6.0f * u)));
    const ImVec2 a = ImGui::GetCursorScreenPos();
    const float w = ImGui::GetContentRegionAvail().x;
    const float pad = roundf(12.0f * u);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float tw = ImGui::CalcTextSize(title).x;
    text_fit(dl, ImVec2(a.x + pad, a.y), col(k_heading), title, w - pad * 2.0f);
    const float lx = a.x + pad + tw + roundf(10.0f * u);
    if (lx < a.x + w - pad) {
        const float ly = roundf(a.y + f * 0.5f + 1.0f);
        dl->AddRectFilled(ImVec2(lx, ly), ImVec2(a.x + w - pad, ly + 1.0f), col(k_frame, 0.45f));
    }
    ImGui::Dummy(ImVec2(w, f + roundf(3.0f * u)));
}

/* Step `v` by `d` through 0 .. n-1, wrapping. */
int wrap_step(int v, int d, int n) { return ((v + d) % n + n) % n; }

void page_video() {
    char value[64];
    heading("Window");
    snprintf(value, sizeof value, "%dx  (%d x %d)", g.edit.window_scale, 256 * g.edit.window_scale,
             224 * g.edit.window_scale);
    if (const int d = setting_row("scale", "Window size", "The game's picture, a whole number of times", value)) {
        const int s = 1 + wrap_step(g.edit.window_scale - 1, d, SETTINGS_WINDOW_SCALE_MAX);
        g.edit.window_scale = s;
        changed("window_scale=%d", s);
    }
    if (setting_row("fs", "Fullscreen", "Also Alt+Enter", g.edit.fullscreen ? "On" : "Off")) {
        g.edit.fullscreen = !g.edit.fullscreen;
        changed("fullscreen=%s", g.edit.fullscreen ? "true" : "false");
    }
    if (setting_row("bar", "Menu bar", "Above the picture; F10 hides and shows it", g.edit.show_menu ? "Shown" : "Hidden")) {
        g.edit.show_menu = !g.edit.show_menu;
        changed("show_menu=%s", g.edit.show_menu ? "true" : "false");
    }
    heading("Picture");
    static const char* const k_filter_desc[PICTURE_FILTER_COUNT] = {
        "The original: every pixel sharp", "Soft, like a blurry screen", "Dark lines between the picture's lines",
        "Lines, a phosphor mask and a faint glow"};
    if (const int d = setting_row("filter", "Filter", k_filter_desc[g.edit.picture_filter],
                                  k_filter_label[g.edit.picture_filter])) {
        g.edit.picture_filter = wrap_step(g.edit.picture_filter, d, PICTURE_FILTER_COUNT);
        changed("picture_filter=%s", present_filter_names[g.edit.picture_filter]);
    }
    if (setting_row("curve", "CRT curvature", "The CRT filter's glass bent like a tube (GPU renderer)",
                    g.edit.crt_curvature ? "On" : "Off")) {
        g.edit.crt_curvature = !g.edit.crt_curvature;
        changed("crt_curvature=%s", g.edit.crt_curvature ? "true" : "false");
    }
    static const char* const k_renderer_label[RENDERER_SETTING_COUNT] = {"Auto", "GPU", "Classic"};
    char renderer_desc[160];
    snprintf(renderer_desc, sizeof renderer_desc,
             "GPU: the filters drawn by the graphics card; Classic: as before. Next start. Now: %s",
             gpu_present_in_use());
    if (const int d = setting_row("renderer", "Renderer", renderer_desc, k_renderer_label[g.edit.renderer])) {
        g.edit.renderer = wrap_step(g.edit.renderer, d, RENDERER_SETTING_COUNT);
        changed("renderer=%s (next start)", gpu_present_renderer_names[g.edit.renderer]);
    }
    snprintf(value, sizeof value, g.edit.internal_scale <= 1 ? "Original" : "%dx", g.edit.internal_scale);
    if (const int d = setting_row("iscale", "Internal resolution",
                                  "The race's road and the turning pictures (title, intro, ticker) drawn at more lines: "
                                  "smoother curves, road and edges; up to the "
                                  "window's own size", value)) {
        g.edit.internal_scale = 1 + wrap_step(g.edit.internal_scale - 1, d, 8);
        changed("internal_scale=%d", g.edit.internal_scale);
    }
    para("Scanlines and CRT look best at 3x or more. Everything here applies at once and is saved to tg3000.ini.");
}

void page_game() {
    heading("Now");
    if (setting_row("pause", "Game", "Paused from the menu, or running behind it", g.paused ? "Paused" : "Running")) {
        g.want_pause = g.paused ? 0 : 1;
    }
    if (setting_row("bonus", "Secret bonuses on the bar", "In a race, what the hidden prizes stand at",
                    g.edit.bonus_helper ? "On" : "Off")) {
        g.edit.bonus_helper = !g.edit.bonus_helper;
        changed("bonus_helper=%s", g.edit.bonus_helper ? "true" : "false");
    }
    static const char* const k_units_label[SPEED_UNITS_COUNT] = {"Game's choice", "KPH both", "MPH both"};
    if (const int d = setting_row("units", "Speed units",
                                  "In the race, both players' speed in the same units. The game's choice: each "
                                  "player's own SPEED (the split race's second view stays MPH). Set from the next race",
                                  k_units_label[g.edit.speed_units])) {
        g.edit.speed_units = wrap_step(g.edit.speed_units, d, SPEED_UNITS_COUNT);
        changed("speed_units=%s", speed_units_names[g.edit.speed_units]);
    }
    heading("Next start");
    if (setting_row("ss", "Split race", "Smoother: each half redrawn about twice as often",
                    g.edit.split_smooth ? "Smoother" : "Original")) {
        g.edit.split_smooth = !g.edit.split_smooth;
        changed("split_smooth=%s (next start)", g.edit.split_smooth ? "true" : "false");
    }
    if (setting_row("rr", "Race pacing", "2: no console slowdown; 3: the console's heavy scenes",
                    g.edit.race_refreshes == 3 ? "3 refreshes" : "2 refreshes")) {
        g.edit.race_refreshes = g.edit.race_refreshes == 3 ? 2 : 3;
        changed("race_refreshes=%d (next start)", g.edit.race_refreshes);
    }
    if (setting_row("r60", "60 pictures a second (experimental)",
                    "One-player races at 60 instead of 30; split races as Smoother. Not exact: by 20 seconds "
                    "the car is about 0.6% behind the default pacing (3 refreshes: about 1%)",
                    g.edit.race_60 ? "On" : "Off")) {
        g.edit.race_60 = !g.edit.race_60;
        changed("race_60=%s (next start)", g.edit.race_60 ? "true" : "false");
    }
    const port_settings* now = settings_current();
    char line[320];
    snprintf(line, sizeof line,
             "These change the game's pacing, so they wait for the next start (this session and its "
             "replay stay as they began). In effect now: split race %s, %s.",
             now->split_smooth ? "smoother" : "original",
             now->race_60 ? "60 pictures a second" : (now->race_refreshes == 3 ? "3 refreshes per race step"
                                                                               : "2 refreshes per race step"));
    para(line);
}

/* One cell of the controls' grid: a grey box with a thin edge, blue under the cursor, gold while
   it waits for a press. */
bool bind_cell(const char* id, const char* text, bool waiting, float w, float h) {
    const ImVec2 a = ImGui::GetCursorScreenPos();
    const bool clicked = flat_selectable(id, ImVec2(w, h));
    const bool focused = ImGui::IsItemFocused() || ImGui::IsItemHovered();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(a, ImVec2(a.x + w, a.y + h), col(waiting ? k_title : (focused ? k_row : k_bar_hover)));
    if (!waiting && !focused) {
        dl->AddRect(a, ImVec2(a.x + w, a.y + h), col(k_drop_edge));
    }
    const ImU32 tc = col(waiting ? k_navy_deep : (focused ? k_white : k_text));
    const float tw = ImGui::CalcTextSize(text).x;
    const float pad = roundf(8.0f * pu());
    const float ty = a.y + roundf((h - g_pf) * 0.5f);
    if (tw <= w - pad * 2.0f) {
        dl->AddText(ImVec2(a.x + roundf((w - tw) * 0.5f), ty), tc, text);
    } else {
        text_fit(dl, ImVec2(a.x + pad, ty), tc, text, w - pad * 2.0f);
    }
    return clicked;
}

void page_controls() {
    const float f = g_pf;
    const float w = ImGui::GetContentRegionAvail().x;
    const float pad = f * 0.75f;
    const float name_w = f * 4.6f;
    const float gap = f * 0.5f;
    const float cell_w = (w - pad * 2.0f - name_w - gap * 2.0f) * 0.5f;
    const float h = f * 1.8f;
    if (g.capture != CAPTURE_NONE) {
        char msg[128];
        snprintf(msg, sizeof msg, "SNES %s: press the new %s (Esc cancels).", k_button_label[g.capture_button],
                 g.capture == CAPTURE_KEY ? "key" : "controller button");
        para(msg, k_yellow);
        if (g.capture_message[0] != '\0') {
            para(g.capture_message, k_text_muted);
        }
    } else {
        para("Click a key or a button (or Enter / A on it), then press the new one. Applied at once. The left "
             "stick is always the d-pad too.");
    }
    /* the grid's head */
    {
        const ImVec2 a = ImGui::GetCursorScreenPos();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddText(ImVec2(a.x + pad, a.y), ImGui::GetColorU32(k_heading), "SNES");
        dl->AddText(ImVec2(a.x + pad + name_w + gap, a.y), ImGui::GetColorU32(k_heading), "Keyboard");
        dl->AddText(ImVec2(a.x + pad + name_w + gap * 2.0f + cell_w, a.y), ImGui::GetColorU32(k_heading), "Controller");
        ImGui::Dummy(ImVec2(w, f * 1.4f));
    }
    for (int i = 0; i < SETTINGS_BUTTONS; ++i) {
        ImGui::PushID(i);
        const ImVec2 a = ImGui::GetCursorScreenPos();
        ImGui::GetWindowDrawList()->AddText(ImVec2(a.x + pad, a.y + (h - f) * 0.5f), ImGui::GetColorU32(k_text),
                                            k_button_label[i]);
        ImGui::SetCursorScreenPos(ImVec2(a.x + pad + name_w + gap, a.y));
        const bool waiting_key = g.capture == CAPTURE_KEY && g.capture_button == i;
        if (bind_cell("##key", waiting_key ? "press a key..." : key_name(g.edit.keys[i]), waiting_key, cell_w, h)) {
            g.capture = CAPTURE_KEY;
            g.capture_button = i;
            g.capture_message[0] = '\0';
        }
        ImGui::SameLine(0.0f, gap);
        const bool waiting_pad = g.capture == CAPTURE_PAD && g.capture_button == i;
        if (bind_cell("##pad", waiting_pad ? "press a button..." : pad_name(g.edit.pad[i]), waiting_pad, cell_w, h)) {
            g.capture = CAPTURE_PAD;
            g.capture_button = i;
            g.capture_message[0] = '\0';
        }
        ImGui::Dummy(ImVec2(0.0f, f * 0.15f));
        ImGui::PopID();
    }
    heading("Back to the defaults");
    if (setting_row("rk", "Keyboard", "Every key as it was", "Reset")) {
        reset_keys();
    }
    if (setting_row("rp", "Controller", "Every button as it was", "Reset")) {
        reset_pad();
    }
}

void page_sound() {
    char value[32];
    heading("Volume");
    snprintf(value, sizeof value, "%d%%", g.edit.music_volume);
    if (const int d = setting_row("music", "Music", "The songs", value)) {
        g.edit.music_volume = 10 * wrap_step(g.edit.music_volume / 10, d, 11);
        changed("music=%d", g.edit.music_volume);
    }
    snprintf(value, sizeof value, "%d%%", g.edit.effects_volume);
    if (const int d = setting_row("effects", "Sound effects", "The effects, the race's engine included", value)) {
        g.edit.effects_volume = 10 * wrap_step(g.edit.effects_volume / 10, d, 11);
        changed("effects=%d", g.edit.effects_volume);
    }
    heading("Window");
    if (setting_row("mute", "Mute in the background", "No sound while the window is not in front",
                    g.edit.mute_unfocused ? "On" : "Off")) {
        g.edit.mute_unfocused = !g.edit.mute_unfocused;
        changed("mute_unfocused=%s", g.edit.mute_unfocused ? "true" : "false");
    }
    para("Applied at once and saved to tg3000.ini. 100% is the game's own mix.");
}

void page_records() {
    char line[160];
    char a[24];
    char b[24];
    track_race_now r;
    if (track_records_race(&r)) {
        char name[40];
        game_track_name(r.track, name, sizeof name);
        heading("This race");
        track_records_time_text(r.clock_cs, a, sizeof a);
        snprintf(line, sizeof line, "%u laps, %s", r.laps_total, track_records_pacing_name(r.pacing));
        info_row(name[0] != '\0' ? name : "Track", k_text, a, line);
        const track_record* best = track_records_get(r.track, r.pacing);
        for (int i = 0; i < r.laps_timed && i < RECORD_LAPS_MAX; ++i) {
            char label[24];
            snprintf(label, sizeof label, "Lap %d", i + 1);
            track_records_time_text(r.lap_cs[i], a, sizeof a);
            info_row(label, r.lap_cs[i] == best->lap_cs ? k_yellow : k_text, a, nullptr);
        }
        if (r.finished) {
            track_records_time_text(r.race_cs, a, sizeof a);
            info_row("Race", r.race_cs == best->race_cs ? k_yellow : k_text, a, nullptr);
        }
    }
    const int pacing = track_records_pacing_now();
    snprintf(line, sizeof line, "Best times (%s)", track_records_pacing_name(pacing));
    heading(line);
    int shown = 0;
    for (unsigned t = 0; t < GAME_TRACKS; ++t) {
        const track_record* rec = track_records_get(t, pacing);
        if (rec->lap_cs == 0 && rec->race_cs == 0) {
            continue;
        }
        char name[40];
        char system[40];
        game_track_name(t, name, sizeof name);
        const int sys = game_track_system(t);
        game_system_name(sys < 0 ? 0xFFu : (unsigned)sys, system, sizeof system);
        snprintf(a, sizeof a, "-");
        snprintf(b, sizeof b, "-");
        if (rec->lap_cs != 0) {
            track_records_time_text(rec->lap_cs, a, sizeof a);
        }
        if (rec->race_cs != 0) {
            track_records_time_text(rec->race_cs, b, sizeof b);
        }
        char figure[56];
        snprintf(figure, sizeof figure, "lap %s   race %s", a, b);
        snprintf(line, sizeof line, "%s%s%s", system, rec->race_when[0] != '\0' ? "; race set " : "", rec->race_when);
        info_row(name, k_green, figure, line);
        ++shown;
    }
    if (shown == 0) {
        para("No records yet at this pacing. Finish a championship race: each lap and each race is timed by the "
             "game's own clock.");
    }
    para("Player 1's times, by the race clock the game shows. Kept in records.txt next to the program, one table "
         "for each pacing (the Game section's race pacing and the split race).");
}

void page_passwords() {
    para("Every password the game shows (at the end of each system) is kept here, newest first, and in "
         "passwords.txt next to the program. Click one to copy it. On the game's PASSWORD screen, Type in "
         "enters it for you (or Ctrl+V the clipboard's); any key stops it.");
    const bool can_type = password_typer_screen_ready();
    const int n = password_vault_count();
    for (int i = 0; i < n; ++i) {
        const vault_entry* e = password_vault_entry(i);
        char id[16];
        char line[200];
        snprintf(id, sizeof id, "pw%d", i);
        snprintf(line, sizeof line, "%s   %s   %s   %s", e->when, e->where, e->money, e->difficulty);
        if (setting_row(id, e->password, line, "Copy")) {
            if (SDL_SetClipboardText(e->password)) {
                snprintf(g.status, sizeof g.status, "password copied");
            }
        }
        /* typed in by the port's controller presses (password_typer.c), the game on its PASSWORD screen */
        ImGui::PushID(id);
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + g_pf * 0.75f);
        ImGui::BeginDisabled(!can_type);
        if (choice("Type in", false)) {
            password_typer_request(e->password);
            close_panel();
            g.want_pause = 0;
        }
        ImGui::EndDisabled();
        ImGui::PopID();
    }
    if (n == 0) {
        para("No password yet: the game shows one when a system's races are done.", k_text);
    }
}

void page_bonus() {
    if (setting_row("show", "Show them on the bar", "In a race: green kept, red lost, yellow cross the line now",
                    g.edit.bonus_helper ? "On" : "Off")) {
        g.edit.bonus_helper = !g.edit.bonus_helper;
        changed("bonus_helper=%s", g.edit.bonus_helper ? "true" : "false");
    }
    BonusStatus b;
    if (bonus_helper_read(&b)) {
        heading("This race");
        for (int p = 0; p < b.players; ++p) {
            const BonusCar& c = b.car[p];
            char label[48];
            char line[128];
            snprintf(label, sizeof label, "Player %d", p + 1);
            snprintf(line, sizeof line, "%u laps left, %u nitros left", (unsigned)bonus_helper_laps_left(&c),
                     (unsigned)c.nitro_left);
            info_row(label, k_text, credits(bonus_total(c)), line);
        }
    }
    heading("After every race");
    para("The game pays the place prize, then each of these still held, whatever the place. Read from the "
         "game's code; the amounts come from your cartridge.");
    for (const BonusTag& t : k_tags) {
        if (t.bit != BONUS_UNUSED) {
            info_row(t.name, k_green, credits(bonus_helper_value(t.bit)), t.rule);
        }
    }
    info_row("B (unused)", k_text_muted, credits(bonus_helper_value(BONUS_UNUSED)),
             "In the game's prize table, but nothing in the game ever awards it (the mod below can).");
    heading("Mod (not in the original game)");
    if (setting_row("bmod", "Bonus B for a jump or a warp",
                    "A MOD, not in the original game: the unused bonus B paid when the last lap's line is crossed "
                    "with a JUMP or a WARP active (as the nitro's). A replay of a session with it on will not match.",
                    g.edit.bonus_b_mod ? "On" : "Off")) {
        g.edit.bonus_b_mod = !g.edit.bonus_b_mod;
        changed("bonus_b_mod=%s", g.edit.bonus_b_mod ? "true" : "false");
    }
    char prizes[128];
    snprintf(prizes, sizeof prizes, "1st %s, 2nd %s, 3rd %s", credits(bonus_helper_place_prize(0)),
             credits(bonus_helper_place_prize(1)), credits(bonus_helper_place_prize(2)));
    info_row("Place prizes", k_text, nullptr, prizes);
    heading("Star codes");
    char star[320];
    snprintf(star, sizeof star,
             "A star's name on the PASSWORD screen takes you straight to that star's system. When the "
             "championship then starts, both players get %s credits for each race skipped (every track before "
             "it on the difficulty's list): the farther the star, the more money. The Codes section lists them.",
             credits(bonus_helper_skip_value()));
    para(star);
}

void page_codes() {
    static game_code codes[32];
    static int count = -1;
    if (count < 0) {
        count = game_codes_read(codes, 32);  /* from the cartridge, once */
    }
    para("The game's own secret codes. Type one on its PASSWORD screen (in the game's main menu), as on the "
         "console. The list is read from your cartridge; what each does, from the game's code.");
    char what[256];
    for (int i = 0; i < count; ++i) {
        const game_code& c = codes[i];
        switch (c.kind) {
            case GAME_CODE_STAR:
                if (c.system <= 1) {
                    snprintf(what, sizeof what, "A star: the championship starts at system 1 (no race skipped).");
                } else {
                    snprintf(what, sizeof what,
                             "A star: the championship starts at system %d; %s credits for each race skipped.",
                             c.system, credits(bonus_helper_skip_value()));
                }
                break;
            case GAME_CODE_CREDITS: snprintf(what, sizeof what, "Shows the ending's credits."); break;
            case GAME_CODE_NO_FAIL:
                snprintf(what, sizeof what, "Failing to qualify never ends the championship.");
                break;
            case GAME_CODE_PARTS:
                snprintf(what, sizeof what, "A new championship starts with four more shop parts at level 1.");
                break;
            case GAME_CODE_TRACK_SELECT:
                snprintf(what, sizeof what, "In a race, Select opens the game's own track select.");
                break;
            case GAME_CODE_RELAX: snprintf(what, sizeof what, "A mosaic on the screen, then the menu's music."); break;
            default: snprintf(what, sizeof what, "(not known)"); break;
        }
        info_row(c.text, k_yellow, nullptr, what);
    }
    if (count == 0) {
        para("No codes found in this cartridge.");
    }
}

void page_cheats() {
    para("The game's own switches (the ones its secret codes set) and money. They last for this session "
         "only. A debug report notes them; a replay of a session that used them will not match.");
    heading("The game's switches");
    if (setting_row("ts", "Track select", "In a race, Select opens the game's own track select (its INFODATA code)",
                    g.cheat_track_select ? "On" : "Off")) {
        g.cheat_track_select = !g.cheat_track_select;
        note("cheat track_select=%s", g.cheat_track_select ? "on" : "off");
    }
    if (setting_row("nf", "Never fail to qualify", "Outside the first five, the championship still goes on",
                    g.cheat_never_fail ? "On" : "Off")) {
        g.cheat_never_fail = !g.cheat_never_fail;
        note("cheat never_fail=%s", g.cheat_never_fail ? "on" : "off");
    }
    heading("Money");
    if (setting_row("money", "Add 100,000 credits", "To both players, now (as the game keeps money: at most 99,999,999)",
                    "Add")) {
        g.want_money += 100000u;
    }
}

/* The Save states section: only calls to savestate.h (each slot's label, the current slot, and
   requests the next save point takes), so another menu shape can replace it as it is. */
void page_states() {
    if (!savestate_available()) {
        para("Save states are off in this build (docs/DECISIONS.md, \"Save states (in-session)\").");
        return;
    }
    para("Ten slots in memory, for this session only (closing the game loses them). F5 saves to the current "
         "slot, F9 loads it, F6 / F7 choose it. Every screen can be saved.");
    const int cur = savestate_current_slot();
    char value[32];
    char label[48];
    char desc[96];
    char what[64];
    snprintf(value, sizeof value, "Slot %d", cur + 1);
    if (const int d = setting_row("cur", "Current slot", "F6 / F7 also change it", value)) {
        savestate_set_current_slot(cur + d);
    }
    savestate_describe(cur, what, sizeof what);
    snprintf(label, sizeof label, "Save to slot %d", cur + 1);
    snprintf(desc, sizeof desc, "F5. It holds now: %s", what);
    if (setting_row("save", label, desc, "Save")) {
        savestate_ask_save(cur);
    }
    snprintf(label, sizeof label, "Load slot %d", cur + 1);
    snprintf(desc, sizeof desc, "F9. %s", what);
    if (setting_row("load", label, desc, savestate_have(cur) ? "Load" : "Empty") && savestate_have(cur)) {
        savestate_ask_load(cur);
    }
    heading("Slots");
    for (int i = 0; i < savestate_slot_count(); ++i) {
        char id[16];
        snprintf(id, sizeof id, "slot%d", i);
        snprintf(label, sizeof label, "Slot %d", i + 1);
        savestate_describe(i, what, sizeof what);
        if (setting_row(id, label, what, i == cur ? "Current" : "Choose")) {
            savestate_set_current_slot(i);
        }
    }
}

void page_about() {
    heading("Top Gear 3000 Recompiled");
    para("A native PC port of the SNES game Top Gear 3000. Not an emulator: the game's logic is the readable C "
         "of the tg3000-decomp project, and the picture and the sound are drawn and played natively. No SNES "
         "CPU, video chip, sound chip or DSP-4 is modelled.",
         k_text);
    para("This program contains no game data: it reads your own copy of the cartridge.");
    heading("Licence");
    para("GPL-3.0-or-later (see LICENSE). This menu is drawn with Dear ImGui (MIT) in the Roboto font "
         "(Apache 2.0); window, input and sound by SDL3 (zlib).");
    para("Top Gear 3000 is (c) 1994 Kemco / Gremlin Graphics. This is an unofficial fan project, not affiliated "
         "with or endorsed by them or Nintendo.");
    char version[96];
    snprintf(version, sizeof version, "Version %s", TG3000_VERSION);
    info_row(version, k_text_muted, nullptr, nullptr);
}

void draw_page(int t) {
    switch (t) {
        case TAB_VIDEO: page_video(); break;
        case TAB_GAME: page_game(); break;
        case TAB_SOUND: page_sound(); break;
        case TAB_CONTROLS: page_controls(); break;
        case TAB_STATES: page_states(); break;
        case TAB_BONUS: page_bonus(); break;
        case TAB_RECORDS: page_records(); break;
        case TAB_PASSWORDS: page_passwords(); break;
        case TAB_CODES: page_codes(); break;
        case TAB_CHEATS: page_cheats(); break;
        default: page_about(); break;
    }
}

/* The sections' list: a row of 26 units each (down to 17 when they would not all fit), the open
   one filled in blue. Returns the one clicked, or -1. */
int draw_sections(bool mark_open) {
    const float u = pu();
    const float f = g_pf;
    int clicked = -1;
    float h = floorf((ImGui::GetContentRegionAvail().y - ImGui::GetStyle().ItemSpacing.y * TAB_COUNT) / TAB_COUNT);
    h = h > roundf(26.0f * u) ? roundf(26.0f * u) : (h < roundf(f * 1.3f) ? roundf(f * 1.3f) : h);
    for (int t = 0; t < TAB_COUNT; ++t) {
        ImGui::PushID(t);
        const ImVec2 a = ImGui::GetCursorScreenPos();
        const float w = ImGui::GetContentRegionAvail().x;
        const bool open = mark_open && t == g.tab;
        if (flat_selectable("##section", ImVec2(w, h))) {
            clicked = t;
        }
        const bool hot = ImGui::IsItemHovered() || (!mark_open && ImGui::IsItemFocused());
        ImDrawList* dl = ImGui::GetWindowDrawList();
        if (open || hot) {
            dl->AddRectFilled(a, ImVec2(a.x + w, a.y + h), col(open || !mark_open ? k_row : k_row_hover));
        }
        text_fit(dl, ImVec2(a.x + roundf(12.0f * u), a.y + roundf((h - f) * 0.5f)),
                 col(open || (hot && !mark_open) ? k_white : k_text), k_tab_label[t], w - roundf(16.0f * u));
        if (!mark_open) {
            draw_arrow(dl, a.x + w - roundf(16.0f * u), a.y + roundf(h * 0.5f), 1, col(k_text_muted), u);
        }
        ImGui::PopID();
    }
    return clicked;
}

void draw_panel(float top) {
    const ImGuiIO& io = ImGui::GetIO();
    const float area_h = io.DisplaySize.y - top;
    /* the font follows the window's height: 13 units, a unit being the area's height / 440
       (1 to 2.2) */
    float u = area_h / 440.0f;
    u = u < 1.0f ? 1.0f : (u > 2.2f ? 2.2f : u);
    const float f = roundf(13.0f * u);
    g_pf = f;
    u = f / 13.0f;
    ImGui::GetBackgroundDrawList()->AddRectFilled(ImVec2(0.0f, top), io.DisplaySize, k_dim);

    const float margin = roundf(8.0f * u);
    float w = roundf(600.0f * u);
    float h = roundf(31.0f * f);
    w = w > io.DisplaySize.x - margin * 2.0f ? io.DisplaySize.x - margin * 2.0f : w;
    h = h > area_h - margin * 2.0f ? area_h - margin * 2.0f : h;
    const bool wide = w >= f * 30.0f;
    const float border = roundf(u) < 1.0f ? 1.0f : roundf(u);
    ImGui::SetNextWindowPos(ImVec2(roundf(io.DisplaySize.x * 0.5f), roundf(top + area_h * 0.5f)), ImGuiCond_Always,
                            ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(w, h), ImGuiCond_Always);
    ImGui::PushFont(nullptr, f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, k_frame_bg);
    ImGui::PushStyleColor(ImGuiCol_Border, k_frame);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, border);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(roundf(14.0f * u), roundf(12.0f * u)));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(roundf(8.0f * u), roundf(3.0f * u)));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(roundf(14.0f * u), roundf(7.0f * u)));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, roundf(7.0f * u));
    ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, ImVec2(0.0f, 0.5f));
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove
                                   | ImGuiWindowFlags_NoSavedSettings;
    if (ImGui::Begin("##tg3000_panel", nullptr, flags)) {
        const ImGuiStyle& st = ImGui::GetStyle();
        ImDrawList* wdl = ImGui::GetWindowDrawList();
        const ImVec2 wp = ImGui::GetWindowPos();
        /* the title line: the name in gold, the game's state at the right */
        {
            const ImVec2 a = ImGui::GetCursorScreenPos();
            const char* sub = g.paused ? "Game paused" : "Game running";
            const float sw = ImGui::CalcTextSize(sub).x;
            const float right = wp.x + w - st.WindowPadding.x;
            wdl->AddText(ImVec2(right - sw, a.y), col(g.paused ? k_title : k_text_muted), sub);
            text_fit(wdl, a, col(k_title), "Top Gear 3000 Recompiled", right - sw - roundf(16.0f * u) - a.x);
            ImGui::Dummy(ImVec2(0.0f, f + roundf(5.0f * u)));
        }

        /* L1 / R1 or Ctrl+PgUp / PgDn: the previous or next section */
        if (ImGui::IsKeyPressed(ImGuiKey_GamepadL1) || (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_PageUp))) {
            g.tab = wrap_step(g.tab, -1, TAB_COUNT);
            g.in_section = true;
        }
        if (ImGui::IsKeyPressed(ImGuiKey_GamepadR1) || (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_PageDown))) {
            g.tab = wrap_step(g.tab, 1, TAB_COUNT);
            g.in_section = true;
        }
        if (g.tab_request >= 0) {
            g.tab = g.tab_request;
            g.tab_request = -1;
            g.in_section = true;
        }

        const float footer_h = ImGui::GetFrameHeight() + roundf(8.0f * u);
        const float body_h = ImGui::GetContentRegionAvail().y - footer_h;
        if (wide) {
            const float rail_w = roundf(7.5f * f);
            ImGui::BeginChild("##sections", ImVec2(rail_w, body_h), ImGuiChildFlags_None, ImGuiWindowFlags_NoNavInputs);
            const int t = draw_sections(true);
            if (t >= 0) {
                g.tab = t;
            }
            ImGui::EndChild();
            /* a thin line between the sections and the page */
            const ImVec2 r = ImGui::GetItemRectMax();
            const float lx = roundf(r.x + roundf(6.0f * u));
            wdl->AddRectFilled(ImVec2(lx, ImGui::GetItemRectMin().y), ImVec2(lx + 1.0f, r.y), col(k_frame, 0.45f));
            ImGui::SameLine(0.0f, roundf(13.0f * u));
        }
        /* flattened: the arrows and the d-pad go from row to row, not to the page as a whole */
        ImGui::BeginChild("##page", ImVec2(0.0f, body_h), ImGuiChildFlags_NavFlattened);
        if (wide || g.in_section) {
            if (!wide) {
                ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(roundf(8.0f * u), roundf(2.0f * u)));
                if (choice("< Back", false)) {
                    g.in_section = false;
                }
                ImGui::PopStyleVar();
                ImGui::SameLine();
            }
            ImGui::PushFont(nullptr, roundf(f * 1.15f));
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + roundf(12.0f * u));
            ImGui::TextUnformatted(k_tab_label[g.tab]);
            ImGui::PopFont();
            draw_page(g.tab);
        } else {
            const int t = draw_sections(false);
            if (t >= 0) {
                g.tab = t;
                g.in_section = true;
            }
        }
        {
            /* a page that scrolls fades out at the edge that has more beyond it */
            ImDrawList* pdl = ImGui::GetWindowDrawList();
            const ImVec2 cp = ImGui::GetWindowPos();
            const ImVec2 cs = ImGui::GetWindowSize();
            const float fade = roundf(14.0f * u);
            const ImU32 solid = col(k_frame_bg);
            const ImU32 none = col(k_frame_bg, 0.0f);
            const float x1 = cp.x + cs.x - (ImGui::GetScrollMaxY() > 0.0f ? ImGui::GetStyle().ScrollbarSize : 0.0f);
            if (ImGui::GetScrollY() < ImGui::GetScrollMaxY()) {
                pdl->AddRectFilledMultiColor(ImVec2(cp.x, cp.y + cs.y - fade), ImVec2(x1, cp.y + cs.y), none, none, solid,
                                             solid);
            }
            if (ImGui::GetScrollY() > 0.0f) {
                pdl->AddRectFilledMultiColor(ImVec2(cp.x, cp.y), ImVec2(x1, cp.y + fade), solid, solid, none, none);
            }
        }
        ImGui::EndChild();

        /* the footer: the keys in grey (as many as fit), or the last save; Back to game in blue */
        ImGui::Dummy(ImVec2(0.0f, roundf(5.0f * u)));
        const char* close_label = "Back to game";
        const float cw = ImGui::CalcTextSize(close_label).x + st.FramePadding.x * 2.0f;
        const float room = ImGui::GetContentRegionAvail().x - cw - st.ItemSpacing.x;
        static const char* const k_hints[] = {"Arrows / d-pad move   Left Right change   L1 R1 sections   Esc back",
                                              "Arrows move   Left Right change   Esc back", "Esc back"};
        const char* text = g.status[0] != '\0' ? g.status : nullptr;
        ImGui::AlignTextToFramePadding();
        if (text != nullptr && ImGui::CalcTextSize(text).x <= room) {
            ImGui::PushStyleColor(ImGuiCol_Text, k_green);
            ImGui::TextUnformatted(text);
            ImGui::PopStyleColor();
        } else {
            bool shown = false;
            for (const char* hint : k_hints) {
                if (ImGui::CalcTextSize(hint).x <= room) {
                    ImGui::TextDisabled("%s", hint);
                    shown = true;
                    break;
                }
            }
            if (!shown) {
                ImGui::Dummy(ImVec2(0.0f, 0.0f));
            }
        }
        ImGui::SameLine();
        ImGui::SetCursorPosX(w - st.WindowPadding.x - cw);
        if (choice(close_label, true, ImVec2(cw, 0.0f))) {
            g.panel = false;
        }
    }
    ImGui::End();
    ImGui::PopStyleVar(11);
    ImGui::PopStyleColor(2);
    ImGui::PopFont();
    if (!g.panel) {
        end_capture();
    }
}

}  // namespace

extern "C" bool overlay_init(SDL_Window* window, SDL_Renderer* renderer) {
    if (g.ready || window == nullptr || renderer == nullptr) {
        return g.ready;
    }
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;  /* no imgui.ini: the menu keeps nothing of its own */
    io.LogFilename = nullptr;
    ImFontConfig font_cfg;
    font_cfg.FontDataOwnedByAtlas = false;  /* the bytes are the program's own (CMakeLists.txt) */
    snprintf(font_cfg.Name, sizeof font_cfg.Name, "Roboto-Medium");
    io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(tg3000_overlay_font), (int)tg3000_overlay_font_size,
                                   0.0f, &font_cfg);
    ImGuiStyle& style = ImGui::GetStyle();
    ImGui::StyleColorsDark(&style);
    apply_colours(style);
    if (!ImGui_ImplSDL3_InitForSDLRenderer(window, renderer)) {
        ImGui::DestroyContext();
        return false;
    }
    if (!ImGui_ImplSDLRenderer3_Init(renderer)) {
        ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext();
        return false;
    }
    g.window = window;
    g.renderer = renderer;
    g.edit = *settings_file();
    g.bar = settings_current()->show_menu;
    g.focused = (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS) != 0;
    g.sound_dirty = true;
    g.ready = true;
    /* the menu places the game's picture itself (overlay_game_rect): below the bar, whole scale */
    SDL_SetRenderLogicalPresentation(renderer, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
    if (g.bar && !settings_current()->fullscreen) {
        const int s = settings_current()->window_scale;
        SDL_SetWindowSize(window, 256 * s, 224 * s + (int)bar_height_for(s));
    }
    return true;
}

extern "C" void overlay_shutdown(void) {
    if (!g.ready) {
        return;
    }
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    g.ready = false;
    g.engaged = false;
    g.paused = false;
}

extern "C" bool overlay_event(const SDL_Event* e) {
    if (!g.ready || e->type == SDL_EVENT_QUIT) {
        return false;
    }
    if (e->type == SDL_EVENT_WINDOW_FOCUS_LOST || e->type == SDL_EVENT_WINDOW_FOCUS_GAINED) {
        g.focused = e->type == SDL_EVENT_WINDOW_FOCUS_GAINED;
        g.sound_dirty = true;
    }
    const bool alt_enter = (e->type == SDL_EVENT_KEY_DOWN)
                           && (e->key.key == SDLK_RETURN || e->key.key == SDLK_KP_ENTER)
                           && (e->key.mod & SDL_KMOD_ALT) != 0;
    if (e->type == SDL_EVENT_KEY_DOWN && (e->key.key == SDLK_F10 || e->key.key == SDLK_F1 || alt_enter)) {
        if (e->key.repeat) {
            return true;
        }
        if (e->key.key == SDLK_F10) {
            g.edit.show_menu = !g.edit.show_menu;
            changed("show_menu=%s (F10)", g.edit.show_menu ? "true" : "false");
        } else if (e->key.key == SDLK_F1) {
            if (g.panel) {
                close_panel();
            } else {
                open_panel(-1);
            }
        } else {
            g.edit.fullscreen = !g.edit.fullscreen;
            changed("fullscreen=%s (Alt+Enter)", g.edit.fullscreen ? "true" : "false");
            g.hide_key = e->key.scancode;  /* Return is Start by default: the game must not see it */
        }
        return true;
    }
    if (e->type == SDL_EVENT_GAMEPAD_BUTTON_UP && e->gbutton.button == g.pad_release_wait) {
        g.pad_release_wait = -1;
    }
    if (e->type == SDL_EVENT_GAMEPAD_ADDED || e->type == SDL_EVENT_GAMEPAD_REMOVED) {
        ImGui_ImplSDL3_ProcessEvent(e);  /* the backend's own list of controllers */
        return false;
    }
    if (!g.engaged) {
        /* only the bar, or nothing: the bar takes the mouse, the game keeps the rest */
        if (g.bar && (is_mouse_event(e->type) || e->type == SDL_EVENT_WINDOW_FOCUS_LOST
                      || e->type == SDL_EVENT_WINDOW_FOCUS_GAINED || e->type == SDL_EVENT_WINDOW_MOUSE_LEAVE)) {
            ImGui_ImplSDL3_ProcessEvent(e);
            return is_mouse_event(e->type);
        }
        return false;
    }
    if (g.capture != CAPTURE_NONE && capture_event(e)) {
        return true;
    }
    if (e->type == SDL_EVENT_KEY_DOWN && e->key.key == SDLK_ESCAPE) {
        /* its repeats are taken too: a held Esc must not go on to quit */
        if (!e->key.repeat) {
            if (g.popup_open) {
                ImGui_ImplSDL3_ProcessEvent(e);  /* ImGui closes the dropdown */
            } else if (g.panel) {
                close_panel();
            } else if (g.paused) {
                set_pause(false);
            }
        }
        return true;
    }
    if ((e->type == SDL_EVENT_KEY_DOWN || e->type == SDL_EVENT_KEY_UP) && e->key.key == SDLK_F12) {
        return false;  /* the debug report's mark works with the menu open too */
    }
    ImGui_ImplSDL3_ProcessEvent(e);
    return is_input_event(e->type);
}

extern "C" void overlay_sync(void) {
    if (!g.ready) {
        return;
    }
    if (g.want_pause >= 0) {
        set_pause(g.want_pause == 1);
        g.want_pause = -1;
    }
    /* cheats: between two refreshes, the game waiting */
    cheats_apply(g.cheat_track_select, g.cheat_never_fail);
    if (g.want_money != 0u) {
        cheats_add_money(g.want_money);
        note("cheat money +%lu", (unsigned long)g.want_money);
        g.want_money = 0;
    }
    /* both players' speed units (speed_units.h): the game's bytes, outside a race */
    speed_units_apply(settings_current()->speed_units);
    if (g.hide_key != SDL_SCANCODE_UNKNOWN) {
        port_input_hide_key(g.hide_key);
        g.hide_key = SDL_SCANCODE_UNKNOWN;
    }
    if (g.dirty) {
        g.dirty = false;
        port_settings* file = settings_file();
        port_settings* now = settings_current();
        apply_window(*file, g.edit);
        *file = g.edit;
        /* the ones the game never sees apply now; the pacing waits for the next start */
        for (int i = 0; i < SETTINGS_BUTTONS; ++i) {
            now->keys[i] = g.edit.keys[i];
            now->pad[i] = g.edit.pad[i];
        }
        now->window_scale = g.edit.window_scale;
        now->fullscreen = g.edit.fullscreen;
        now->show_menu = g.edit.show_menu;
        now->bonus_helper = g.edit.bonus_helper;
        now->bonus_b_mod = g.edit.bonus_b_mod;
        bonus_mod_set(now->bonus_b_mod);  /* at once: the mod watches from the next refresh */
        now->picture_filter = g.edit.picture_filter;
        now->crt_curvature = g.edit.crt_curvature;
        now->internal_scale = g.edit.internal_scale;
        now->speed_units = g.edit.speed_units;
        now->music_volume = g.edit.music_volume;
        now->effects_volume = g.edit.effects_volume;
        now->mute_unfocused = g.edit.mute_unfocused;
        g.sound_dirty = true;
        g.bar = g.edit.show_menu;
        if (!g.bar && g.paused) {
            set_pause(false);  /* no pause the player cannot see */
        }
        if (settings_save_file(file)) {
            snprintf(g.status, sizeof g.status, "saved to tg3000.ini");
        } else {
            snprintf(g.status, sizeof g.status, "tg3000.ini could not be written");
        }
    }
    if (g.sound_dirty) {
        g.sound_dirty = false;
        const port_settings* now = settings_current();
        mixer_set_volumes((float)now->music_volume / 100.0f, (float)now->effects_volume / 100.0f);
        mixer_set_device_gain(now->mute_unfocused && !g.focused ? 0.0f : 1.0f);
    }
    const bool engaged = g.popup_open || g.panel || g.paused || g.capture != CAPTURE_NONE;
    if (g.engaged && !engaged) {
        /* the game has the keyboard again: ImGui forgets what it saw held */
        ImGuiIO& io = ImGui::GetIO();
        io.ClearInputKeys();
    }
    g.engaged = engaged;
    const unsigned long frame = port_frame_number();
    for (int i = 0; i < g.note_count; ++i) {
        port_report_note(frame, g.notes[i]);
    }
    g.note_count = 0;
}

extern "C" bool overlay_game_rect(SDL_FRect* dst) {
    if (!g.ready) {
        return false;
    }
    int w = 0;
    int h = 0;
    if (!SDL_GetRenderOutputSize(g.renderer, &w, &h) || w <= 0 || h <= 0) {
        return false;
    }
    const int top = g.bar ? (int)bar_height_for(scale_for(w, h)) : 0;
    const int area_h = h - top > 1 ? h - top : 1;
    const int k = scale_for(w, area_h);
    dst->w = (float)(256 * k);
    dst->h = (float)(224 * k);
    dst->x = (float)((w - 256 * k) / 2);
    dst->y = (float)(top + (area_h - 224 * k) / 2);
    return true;
}

/* ---- developer captures (--menu-capture) ---- */

const char* g_capture_dir = nullptr;
unsigned long g_capture_start = 0;
int g_capture_downs = 0;   /* Down presses to give ImGui, one a refresh */
int g_capture_paused = 0;  /* paused refreshes before the paused bar is saved */

void capture_save(const char* name) {
    SDL_Surface* sf = SDL_RenderReadPixels(g.renderer, nullptr);
    if (sf == nullptr) {
        return;
    }
    int w = 0;
    int h = 0;
    SDL_GetRenderOutputSize(g.renderer, &w, &h);
    char path[1024];
    snprintf(path, sizeof path, "%s/menu_%dx%d_%s.bmp", g_capture_dir, w, h, name);
    if (SDL_SaveBMP(sf, path)) {
        printf("menu capture: %s\n", path);
    }
    SDL_DestroySurface(sf);
}

extern "C" void overlay_capture_start(const char* dir, unsigned long frame) {
    g_capture_dir = dir;
    g_capture_start = frame;
}

extern "C" void overlay_capture_tick(unsigned long frame) {
    if (!g.ready || g_capture_dir == nullptr || frame < g_capture_start) {
        return;
    }
    const unsigned long k = frame - g_capture_start;
    if (g_capture_paused > 0) {
        return;  /* the paused bar is next (overlay_frame) */
    }
    if (k == 0) {
        capture_save("bar");
        open_panel(0);
        return;
    }
    /* every section, six refreshes apart; in odd ones the cursor is moved down twice first (the
       row it stands on shows lit) */
    const unsigned long t = (k - 1) / 6;
    if (t >= (unsigned long)TAB_COUNT) {
        /* then each dropdown of the bar, View's first sub-menu open too, four refreshes apart
           (a dropdown measures itself the refresh it opens and shows the next); the cursor moved
           down twice in the second one; and last the bar with the game paused */
        const unsigned long m = k - 1 - 6 * (unsigned long)TAB_COUNT;
        if (m == 0) {
            close_panel();
            g_force_menu = 0;
            g_force_sub = true;
        } else if (m % 4 == 0 && m / 4 <= (unsigned long)k_bar_menu_count) {
            const int i = (int)(m / 4) - 1;
            char name[48];
            snprintf(name, sizeof name, "menu%d_%s", i, k_bar_menus[i].label);
            capture_save(name);
            if (i + 1 < k_bar_menu_count) {
                g_force_menu = i + 1;
                g_capture_downs = i + 1 == 1 ? 2 : 0;
            } else {
                g_close_menus = true;
                g.want_pause = 1;
                g_capture_paused = 3;  /* overlay_frame saves it: no refresh runs while paused */
            }
        }
        return;
    }
    const unsigned long step = (k - 1) % 6;
    if (step == 0 && (t % 2) == 1) {
        g_capture_downs = 2;
    } else if (step == 5) {  /* the section opened six refreshes ago is drawn now */
        char name[48];
        snprintf(name, sizeof name, "tab%d_%s", (int)t, k_tab_label[t]);
        capture_save(name);
        if (t + 1 < (unsigned long)TAB_COUNT) {
            open_panel((int)t + 1);
        }
    }
}

/* The notice on the picture (overlay_toast): two seconds, then half a second fading, at the top of
   the game's picture, over everything. */
static const Uint64 k_toast_ms = 2000;
static const Uint64 k_toast_fade_ms = 500;

static bool toast_live() {
    return g.toast[0] != '\0' && SDL_GetTicks() - g.toast_ms < k_toast_ms + k_toast_fade_ms;
}

static void draw_toast(float top) {
    if (!toast_live()) {
        return;
    }
    const Uint64 age = SDL_GetTicks() - g.toast_ms;
    const float a = age <= k_toast_ms ? 1.0f : 1.0f - (float)(age - k_toast_ms) / (float)k_toast_fade_ms;
    SDL_FRect game{};
    if (!overlay_game_rect(&game)) {
        return;
    }
    const float f = ImGui::GetFontSize();
    const ImVec2 ts = ImGui::CalcTextSize(g.toast);
    const float pad_x = f * 0.8f;
    const float pad_y = f * 0.45f;
    const float x = game.x + (game.w - ts.x) * 0.5f;
    const float y = (game.y > top ? game.y : top) + f * 0.8f;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    ImVec4 bg = k_navy_deep;
    bg.w = 0.88f * a;
    ImVec4 line = k_green;
    line.w = a;
    ImVec4 text = k_yellow;
    text.w = a;
    dl->AddRectFilled(ImVec2(x - pad_x, y - pad_y), ImVec2(x + ts.x + pad_x, y + ts.y + pad_y),
                      ImGui::GetColorU32(bg), f * 0.4f);
    dl->AddRect(ImVec2(x - pad_x, y - pad_y), ImVec2(x + ts.x + pad_x, y + ts.y + pad_y), ImGui::GetColorU32(line),
                f * 0.4f, 0, 1.5f);
    dl->AddText(ImVec2(x, y), ImGui::GetColorU32(text), g.toast);
}

extern "C" void overlay_toast(const char* text) {
    if (!g.ready || text == nullptr) {
        return;
    }
    snprintf(g.toast, sizeof g.toast, "%s", text);
    g.toast_ms = SDL_GetTicks();
}

extern "C" void overlay_frame(void) {
    if (!g.ready || (!g.bar && !g.engaged && !g.panel && !toast_live())) {
        g.popup_open = false;
        return;
    }
    if (SDL_GetWindowFlags(g.window) & SDL_WINDOW_MINIMIZED) {
        return;
    }
    int w = 0;
    int h = 0;
    SDL_GetWindowSize(g.window, &w, &h);
    const int k = scale_for(w, h);
    ImGuiIO& io = ImGui::GetIO();
    apply_sizes(ImGui::GetStyle(), font_px_for(k));
    g_u = font_px_for(k) / 13.0f;
    /* the keyboard and the controller work the menu only when it has them */
    io.ConfigFlags &= ~(ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad);
    if (g.engaged) {
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        if (g.capture == CAPTURE_NONE && g.pad_release_wait < 0) {
            io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
        }
    }
    if (g_capture_downs > 0) {  /* captures only: the cursor moved as the Down key would */
        io.AddKeyEvent(ImGuiKey_DownArrow, true);
        io.AddKeyEvent(ImGuiKey_DownArrow, false);
        --g_capture_downs;
    }
    ImGui_ImplSDLRenderer3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    if (g_close_menus) {
        ImGui::ClosePopupToLevel(0, true);  /* the captures' last dropdown */
        g_close_menus = false;
    }
    const float top = g.bar ? bar_height_for(k) : 0.0f;
    if (g.bar) {
        draw_bar();
    }
    if (g.panel) {
        draw_panel(top);
    }
    draw_toast(top);
    g.popup_open = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
    ImGui::Render();

    float sx = 1.0f;
    float sy = 1.0f;
    SDL_GetRenderScale(g.renderer, &sx, &sy);
    SDL_SetRenderScale(g.renderer, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
    ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), g.renderer);
    SDL_SetRenderScale(g.renderer, sx, sy);
    if (g_capture_paused > 0 && g.paused && --g_capture_paused == 0) {
        capture_save("bar_paused");  /* the captures' last picture; then the game goes on */
        g.want_pause = 0;
        g_capture_dir = nullptr;
        fflush(stdout);
    }
}

extern "C" bool overlay_open(void) {
    return g.ready && g.engaged;
}

extern "C" bool overlay_paused(void) {
    return g.ready && g.paused;
}
