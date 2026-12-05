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
#include "savestate.h"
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
/* The dialogs (only what cannot be a dropdown's row): one at a time, over the dimmed picture. */
enum Dialog { DIALOG_NONE, DIALOG_CONTROLS, DIALOG_RECORDS, DIALOG_ABOUT };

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
    int dialog = DIALOG_NONE; /* the dialog shown (Dialog) */
    bool peek = false;        /* the bar drawn for a dropdown while it is hidden (F1, Guide) */
    int peek_age = 0;         /* refreshes since the peek began */
    int want_state = 0;       /* SAVESTATE_SAVE / _LOAD from the Game menu, given at overlay_sync */
    int want_state_slot = -1; /* its slot (-1: the current one) */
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

/* Stop listening for a new key or button (the controls editor's rebind). */
void end_capture() {
    g.capture = CAPTURE_NONE;
    g.capture_button = -1;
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

void open_dialog(int d) {
    g.dialog = d;
}

void close_dialog() {
    g.dialog = DIALOG_NONE;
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

/* `text` at `pos`, cut to `max_w` with "..." when it is wider; true when cut. */
bool text_fit(ImDrawList* dl, ImVec2 pos, ImU32 colour, const char* text, float max_w) {
    const char* end = ImGui::FindRenderedTextEnd(text);
    if (max_w <= 0.0f) {
        return true;
    }
    if (ImGui::CalcTextSize(text, end).x <= max_w) {
        dl->AddText(pos, colour, text, end);
        return false;
    }
    const float dots = ImGui::CalcTextSize("...").x;
    char buf[256];
    size_t n = (size_t)(end - text);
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

float drop_row_h() {
    return 2.0f * ImGui::GetFontSize();
}

/* The widest a dropdown's row may be: 420 units, and never wider than the window. */
float drop_row_cap() {
    const float cap = roundf(420.0f * g_u);
    const float room = ImGui::GetIO().DisplaySize.x - roundf(12.0f * g_u);
    return cap < room ? cap : room;
}

/* The width a row needs inside the dropdown's 3-unit side padding (at most drop_row_cap). */
float drop_row_w(const char* label, const char* hint, bool submenu) {
    const float u = g_u;
    /* 4 units more than the parts, so the widest row never ends in "..." by a pixel of rounding */
    float w = 12.0f * u + 22.0f * u + ImGui::CalcTextSize(label, nullptr, true).x + 12.0f * u - 6.0f * u + 4.0f * u;
    if (hint != nullptr && hint[0] != '\0') {
        w += 28.0f * u + ImGui::CalcTextSize(hint).x + (submenu ? 16.0f * u : 0.0f);
    } else if (submenu) {
        w += 28.0f * u + 8.0f * u;
    }
    const float cap = drop_row_cap();
    return w < cap ? w : cap;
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

/* A row: the mark, the label (cut with "..." when the row is too narrow), the hint in grey at
   the right, and a sub-menu's triangle after it. */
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
    const float ty = roundf(mid - f * 0.5f);
    float end = right - 12.0f * u;
    if (submenu) {
        draw_arrow(dl, end - 4.0f * u, mid, 1, ink, u);
        end -= 16.0f * u;
    }
    if (hint != nullptr && hint[0] != '\0') {
        const float hw = ImGui::CalcTextSize(hint).x;
        dl->AddText(ImVec2(roundf(end - hw), ty), dim, hint);
        end -= hw + 28.0f * u;
    } else if (submenu) {
        end -= 12.0f * u;
    }
    text_fit(dl, ImVec2(roundf(left + 34.0f * u), ty), ink, label, end - (left + 34.0f * u));
}

/* A row's longer explanation: shown beside the dropdown, level with the row, while the row is
   under the mouse or the cursor (ImGui moves it to the other side when there is no room). */
void drop_tip(const char* tip, float row_top) {
    if (tip == nullptr || tip[0] == '\0') {
        return;
    }
    /* right of the dropdown when it fits, else left of it, else under the row against the window's
       right edge; never past the window's bottom */
    const ImVec2 disp = ImGui::GetIO().DisplaySize;
    const float pad = roundf(10.0f * g_u);
    const float gap = roundf(4.0f * g_u);
    float wrap = ImGui::GetFontSize() * 24.0f;
    if (wrap > disp.x - 2.0f * pad - 4.0f) {
        wrap = disp.x - 2.0f * pad - 4.0f;  /* a narrow window: never wider than it */
    }
    const ImVec2 text = ImGui::CalcTextSize(tip, nullptr, false, wrap);
    const float tw = text.x + 2.0f * pad + 2.0f;
    const float th = text.y + 2.0f * roundf(8.0f * g_u) + 2.0f;
    const float left = ImGui::GetWindowPos().x;
    const float right = left + ImGui::GetWindowSize().x;
    ImVec2 at(right + gap, row_top);
    if (at.x + tw > disp.x) {
        at.x = left - gap - tw >= 0.0f ? left - gap - tw : (disp.x - tw > 0.0f ? disp.x - tw : 0.0f);
        if (left - gap - tw < 0.0f) {
            at.y = disp.y - th;  /* no room either side: along the window's bottom, clear of the rows */
        }
    }
    if (at.y + th > disp.y) {
        at.y = disp.y - th > 0.0f ? disp.y - th : 0.0f;
    }
    ImGui::SetNextWindowPos(at, ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(roundf(10.0f * g_u), roundf(8.0f * g_u)));
    if (ImGui::BeginTooltip()) {
        ImGui::PushTextWrapPos(wrap);
        ImGui::TextUnformatted(tip);
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
    ImGui::PopStyleVar();
}

/* One row: an action, a check box or a radio disc. True when chosen. A check or a radio keeps
   the dropdown open (the next step is one press away, as for the volumes); an action closes it. */
bool drop_item(const char* label, const char* hint = nullptr, Mark mark = MARK_NONE, bool state = false,
               bool enabled = true, const char* tip = nullptr) {
    ImGui::PushID(label);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float w = drop_row_w(label, hint, false);
    ImGuiSelectableFlags flags =
        ImGuiSelectableFlags_SpanAvailWidth | (ImGuiSelectableFlags)ImGuiSelectableFlags_SelectOnRelease;
    if (mark != MARK_NONE) {
        flags |= ImGuiSelectableFlags_NoAutoClosePopups;
    }
    ImGui::BeginDisabled(!enabled);
    const bool pressed = flat_selectable("##item", ImVec2(w, 0.0f), flags);
    const bool hot = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled) || ImGui::IsItemFocused();
    ImGui::EndDisabled();
    ImVec2 r0;
    ImVec2 r1;
    drop_row_rect(p, &r0, &r1);
    drop_row_draw(ImGui::GetWindowDrawList(), r0, r1, label, hint, mark, state, hot, enabled, false);
    if (hot) {
        drop_tip(tip, r0.y);
    }
    ImGui::PopID();
    return pressed && enabled;
}

/* A grey line of text that is not a choice (a group's note), with a figure at the right. */
void drop_note(const char* text, const char* hint = nullptr, const char* tip = nullptr) {
    ImGui::PushID(text);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::Dummy(ImVec2(drop_row_w(text, hint, false), ImGui::GetFontSize()));
    const bool hot = tip != nullptr && ImGui::IsItemHovered();
    ImVec2 r0;
    ImVec2 r1;
    drop_row_rect(p, &r0, &r1);
    drop_row_draw(ImGui::GetWindowDrawList(), r0, r1, text, hint, MARK_NONE, false, false, false, false);
    if (hot) {
        drop_tip(tip, r0.y);
    }
    ImGui::PopID();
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

/* Captures (--menu-capture) open a dropdown and a path of sub-menus in it without the mouse: the
   bar's menu, then the labels of the sub-menus to open, one level each. */
int g_force_menu = -1;
bool g_nav_on_sub = false;         /* this frame: the cursor stands on a row that opens a sub-menu */
const char* g_force_path[4] = {};
int g_force_depth = 0;  /* the sub-menu level being drawn (drop_sub_begin) */
bool g_close_menus = false;

/* A row that opens a sub-menu beside the dropdown, with its value (or a note) in grey before the
   triangle. True while it is open: then drop_sub_end. */
bool drop_sub_begin(const char* label, const char* hint = nullptr, const char* tip = nullptr) {
    ImGuiWindow* win = ImGui::GetCurrentWindow();
    ImDrawList* dl = win->DrawList;
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImVec2 r0;
    ImVec2 r1;
    drop_row_rect(p, &r0, &r1);
    if (g_force_depth < 4 && g_force_path[g_force_depth] != nullptr && strcmp(g_force_path[g_force_depth], label) == 0) {
        ImGui::OpenPopup(label);
        g_force_path[g_force_depth] = nullptr;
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
    if (ImGui::IsItemFocused() || open) {
        g_nav_on_sub = true;  /* Right opens this sub-menu, not the bar's next menu */
    }
    const float w = drop_row_w(label, hint, true);
    if (win->DC.CursorMaxPos.x < p.x + w) {
        win->DC.CursorMaxPos.x = p.x + w;  /* the dropdown is wide enough for this row too */
    }
    drop_row_draw(dl, r0, r1, label, hint, MARK_NONE, false, hot, true, true);
    if (hot && !open) {
        drop_tip(tip, r0.y);
    }
    if (open) {
        ++g_force_depth;
    }
    return open;
}

void drop_sub_end() {
    drop_shadow();
    ImGui::EndMenu();
    --g_force_depth;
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

/* ---- the dropdowns' contents: every setting of the menu is one of these rows ---- */

const char* const k_filter_label[PICTURE_FILTER_COUNT] = {"Sharp", "Smooth", "Scanlines", "CRT"};
const char* const k_filter_tip[PICTURE_FILTER_COUNT] = {
    "The original: every pixel sharp.", "Soft, like a blurry screen.", "Dark lines between the picture's lines.",
    "Lines, a phosphor mask and a faint glow. Scanlines and CRT look best at 3x or more."};
const char* const k_renderer_label[RENDERER_SETTING_COUNT] = {"Auto", "GPU", "Classic"};
const char* const k_units_label[SPEED_UNITS_COUNT] = {"Game's choice", "KPH both", "MPH both"};
const char* const k_next_start = "next start";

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
    memcpy(g.edit.pad, d.pad, sizeof g.edit.pad);
    memcpy(g.edit.pad_alt, d.pad_alt, sizeof g.edit.pad_alt);
    changed("pad=defaults (all players, main and alternate)");
}

void menu_game() {
    if (drop_item("Pause game", "Esc resumes", MARK_CHECK, g.paused)) {
        g.want_pause = g.paused ? 0 : 1;
    }
    drop_separator();
    /* save states (savestate.h): ten slots in memory, this session only */
    const bool states = savestate_available();
    const int cur = states ? savestate_current_slot() : 0;
    char hint[32];
    char what[64];
    snprintf(hint, sizeof hint, "slot %d   F5", cur + 1);
    if (drop_item("Save state", hint, MARK_NONE, false, states,
                  states ? "The game as it is now, to the current slot (this session only; closing the game loses it)."
                         : "Save states are not in this build.")) {
        g.want_state = SAVESTATE_SAVE;
        g.want_state_slot = -1;
    }
    snprintf(hint, sizeof hint, "slot %d   F9", cur + 1);
    if (states) {
        savestate_describe(cur, what, sizeof what);
    } else {
        what[0] = '\0';
    }
    if (drop_item("Load state", hint, MARK_NONE, false, states && savestate_have(cur), what)) {
        g.want_state = SAVESTATE_LOAD;
        g.want_state_slot = -1;
    }
    if (states) {
        snprintf(hint, sizeof hint, "%d   F6 / F7", cur + 1);
        if (drop_sub_begin("Current slot", hint, "F5 saves to it and F9 loads it; F6 / F7 also change it.")) {
            for (int i = 0; i < savestate_slot_count(); ++i) {
                char label[16];
                snprintf(label, sizeof label, "Slot %d", i + 1);
                savestate_describe(i, what, sizeof what);
                if (drop_item(label, what, MARK_RADIO, i == cur)) {
                    savestate_set_current_slot(i);
                }
            }
            drop_sub_end();
        }
        if (drop_sub_begin("Save to slot")) {
            for (int i = 0; i < savestate_slot_count(); ++i) {
                char label[16];
                snprintf(label, sizeof label, "Slot %d", i + 1);
                savestate_describe(i, what, sizeof what);
                if (drop_item(label, what)) {
                    g.want_state = SAVESTATE_SAVE;
                    g.want_state_slot = i;
                }
            }
            drop_sub_end();
        }
        if (drop_sub_begin("Load from slot")) {
            for (int i = 0; i < savestate_slot_count(); ++i) {
                char label[16];
                snprintf(label, sizeof label, "Slot %d", i + 1);
                savestate_describe(i, what, sizeof what);
                if (drop_item(label, what, MARK_NONE, false, savestate_have(i))) {
                    g.want_state = SAVESTATE_LOAD;
                    g.want_state_slot = i;
                }
            }
            drop_sub_end();
        }
    }
    drop_separator();
    /* Reset (savestate.h): back to the first refresh's snapshot; one more click to confirm */
    const bool can_reset = savestate_can_reset();
    if (drop_sub_begin("Reset game", nullptr,
                       can_reset ? "Start the game over from its first screen, as the console's reset button does. "
                                   "Progress not kept in a password is lost; credits added with the cheat go too. "
                                   "Your settings and save state slots stay."
                                 : "Reset needs save states, which are not in this build.")) {
        if (drop_item("Yes, start over", nullptr, MARK_NONE, false, can_reset)) {
            g.want_state = SAVESTATE_RESET;
            g.want_pause = 0;
        }
        drop_sub_end();
    }
    drop_separator();
    if (drop_item("Quit", "Esc", MARK_NONE, false, true, "Esc quits when no menu is open and the game is not paused.")) {
        SDL_Event quit{};
        quit.type = SDL_EVENT_QUIT;
        SDL_PushEvent(&quit);
    }
}

void menu_video() {
    char hint[32];
    snprintf(hint, sizeof hint, "%dx", g.edit.window_scale);
    if (drop_sub_begin("Window scale", hint)) {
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
    if (drop_item("Fullscreen", "Alt+Enter", MARK_CHECK, g.edit.fullscreen)) {
        g.edit.fullscreen = !g.edit.fullscreen;
        changed("fullscreen=%s", g.edit.fullscreen ? "true" : "false");
    }
    if (drop_item("Menu bar", "F10", MARK_CHECK, g.edit.show_menu, true,
                  "The bar above the picture. Hidden, F1 or the controller's Guide button still opens the menus.")) {
        g.edit.show_menu = !g.edit.show_menu;
        changed("show_menu=%s", g.edit.show_menu ? "true" : "false");
    }
    drop_separator();
    if (drop_sub_begin("Picture filter", k_filter_label[g.edit.picture_filter])) {
        for (int i = 0; i < PICTURE_FILTER_COUNT; ++i) {
            if (drop_item(k_filter_label[i], nullptr, MARK_RADIO, g.edit.picture_filter == i, true, k_filter_tip[i])
                && g.edit.picture_filter != i) {
                g.edit.picture_filter = i;
                changed("picture_filter=%s", present_filter_names[i]);
            }
        }
        drop_sub_end();
    }
    if (drop_item("CRT curvature", "GPU renderer", MARK_CHECK, g.edit.crt_curvature, true,
                  "The CRT filter's glass bent like a tube (drawn by the GPU renderer only).")) {
        g.edit.crt_curvature = !g.edit.crt_curvature;
        changed("crt_curvature=%s", g.edit.crt_curvature ? "true" : "false");
    }
    if (g.edit.internal_scale <= 1) {
        snprintf(hint, sizeof hint, "Original");
    } else {
        snprintf(hint, sizeof hint, "%dx", g.edit.internal_scale);
    }
    if (drop_sub_begin("Internal resolution", hint,
                       "The race's road and the turning pictures (title, intro, ticker) drawn at more lines: smoother "
                       "curves, road and edges; up to the window's own size.")) {
        for (int s = 1; s <= 8; ++s) {
            char label[16];
            if (s == 1) {
                snprintf(label, sizeof label, "Original");
            } else {
                snprintf(label, sizeof label, "%dx", s);
            }
            if (drop_item(label, s == 1 ? "224 lines" : nullptr, MARK_RADIO, g.edit.internal_scale == s)
                && g.edit.internal_scale != s) {
                g.edit.internal_scale = s;
                changed("internal_scale=%d", s);
            }
        }
        drop_sub_end();
    }
    char renderer_tip[160];
    snprintf(renderer_tip, sizeof renderer_tip,
             "GPU: the filters drawn by the graphics card; Classic: as before. Applies at the next start. "
             "Drawing now: %s.", gpu_present_in_use());
    if (drop_sub_begin("Renderer", k_renderer_label[g.edit.renderer], renderer_tip)) {
        for (int i = 0; i < RENDERER_SETTING_COUNT; ++i) {
            if (drop_item(k_renderer_label[i], k_next_start, MARK_RADIO, g.edit.renderer == i) && g.edit.renderer != i) {
                g.edit.renderer = i;
                changed("renderer=%s (next start)", gpu_present_renderer_names[i]);
            }
        }
        drop_separator();
        drop_note("Drawing now", gpu_present_in_use());
        drop_sub_end();
    }
}

/* A volume, 0 to 100 % in tens: radio rows. */
void volume_menu(const char* label, const char* key, int* volume, const char* tip) {
    char hint[16];
    snprintf(hint, sizeof hint, "%d%%", *volume);
    if (drop_sub_begin(label, hint, tip)) {
        for (int v = 100; v >= 0; v -= 10) {
            char row[16];
            snprintf(row, sizeof row, "%d%%", v);
            if (drop_item(row, v == 100 ? "the game's mix" : (v == 0 ? "off" : nullptr), MARK_RADIO, *volume == v)
                && *volume != v) {
                *volume = v;
                changed("%s=%d", key, v);
            }
        }
        drop_sub_end();
    }
}

void menu_sound() {
    volume_menu("Music", "music", &g.edit.music_volume, "The songs.");
    volume_menu("Sound effects", "effects", &g.edit.effects_volume, "The effects, the race's engine included.");
    drop_separator();
    if (drop_item("Mute in the background", nullptr, MARK_CHECK, g.edit.mute_unfocused, true,
                  "No sound while the window is not in front.")) {
        g.edit.mute_unfocused = !g.edit.mute_unfocused;
        changed("mute_unfocused=%s", g.edit.mute_unfocused ? "true" : "false");
    }
}

void menu_race() {
    if (drop_item("Secret bonuses on the bar", nullptr, MARK_CHECK, g.edit.bonus_helper, true,
                  "In a race, what the hidden prizes stand at: green kept, red lost, yellow cross the line now.")) {
        g.edit.bonus_helper = !g.edit.bonus_helper;
        changed("bonus_helper=%s", g.edit.bonus_helper ? "true" : "false");
    }
    if (drop_item("Bonus B mod", "jump or warp", MARK_CHECK, g.edit.bonus_b_mod, true,
                  "A MOD, not in the original game: the unused bonus B paid when the last lap's line is crossed with "
                  "a JUMP or a WARP active (as the nitro's). A replay of a session with it on will not match.")) {
        g.edit.bonus_b_mod = !g.edit.bonus_b_mod;
        changed("bonus_b_mod=%s", g.edit.bonus_b_mod ? "true" : "false");
    }
    if (drop_sub_begin("Speed units", k_units_label[g.edit.speed_units],
                       "In the race, both players' speed in the same units. The game's choice: each player's own "
                       "SPEED (the split race's second view stays MPH). Set from the next race.")) {
        for (int i = 0; i < SPEED_UNITS_COUNT; ++i) {
            if (drop_item(k_units_label[i], "next race", MARK_RADIO, g.edit.speed_units == i) && g.edit.speed_units != i) {
                g.edit.speed_units = i;
                changed("speed_units=%s", speed_units_names[i]);
            }
        }
        drop_sub_end();
    }
    drop_separator();
    drop_note("Pacing (saved now, used from the next start):");
    if (drop_item("Smoother split race", k_next_start, MARK_CHECK, g.edit.split_smooth, true,
                  "Each half of the split race redrawn about twice as often.")) {
        g.edit.split_smooth = !g.edit.split_smooth;
        changed("split_smooth=%s (next start)", g.edit.split_smooth ? "true" : "false");
    }
    if (drop_sub_begin("Race pacing", g.edit.race_refreshes == 3 ? "3 refreshes" : "2 refreshes")) {
        if (drop_item("2 refreshes a step", k_next_start, MARK_RADIO, g.edit.race_refreshes == 2, true,
                      "No console slowdown.")
            && g.edit.race_refreshes != 2) {
            g.edit.race_refreshes = 2;
            changed("race_refreshes=%d (next start)", 2);
        }
        if (drop_item("3 refreshes a step", k_next_start, MARK_RADIO, g.edit.race_refreshes == 3, true,
                      "The console's heavy scenes.")
            && g.edit.race_refreshes != 3) {
            g.edit.race_refreshes = 3;
            changed("race_refreshes=%d (next start)", 3);
        }
        drop_sub_end();
    }
    if (drop_item("60 pictures a second", k_next_start, MARK_CHECK, g.edit.race_60, true,
                  "Experimental. One-player races at 60 instead of 30; split races as Smoother. Not exact: by 20 "
                  "seconds the car is about 0.6% behind the default pacing (3 refreshes: about 1%).")) {
        g.edit.race_60 = !g.edit.race_60;
        changed("race_60=%s (next start)", g.edit.race_60 ? "true" : "false");
    }
    const port_settings* now = settings_current();
    char line[96];
    snprintf(line, sizeof line, "%s split, %s", now->split_smooth ? "smoother" : "original",
             now->race_60 ? "60 a second" : (now->race_refreshes == 3 ? "3 refreshes" : "2 refreshes"));
    drop_note("In effect now", line,
              "These change the game's pacing, so they wait for the next start: this session and its replay stay "
              "as they began.");
}

/* What each of the game's secret codes does (game_codes.h), short and in full. */
void code_text(const game_code& c, char* hint, size_t hn, char* tip, size_t tn) {
    switch (c.kind) {
        case GAME_CODE_STAR:
            snprintf(hint, hn, "star: system %d", c.system <= 1 ? 1 : c.system);
            if (c.system <= 1) {
                snprintf(tip, tn, "A star: the championship starts at system 1 (no race skipped).");
            } else {
                snprintf(tip, tn, "A star: the championship starts at system %d; %s credits for each race skipped.",
                         c.system, credits(bonus_helper_skip_value()));
            }
            break;
        case GAME_CODE_CREDITS:
            snprintf(hint, hn, "the ending's credits");
            snprintf(tip, tn, "Shows the ending's credits.");
            break;
        case GAME_CODE_NO_FAIL:
            snprintf(hint, hn, "never fail");
            snprintf(tip, tn, "Failing to qualify never ends the championship.");
            break;
        case GAME_CODE_PARTS:
            snprintf(hint, hn, "more shop parts");
            snprintf(tip, tn, "A new championship starts with four more shop parts at level 1.");
            break;
        case GAME_CODE_TRACK_SELECT:
            snprintf(hint, hn, "track select");
            snprintf(tip, tn, "In a race, Select opens the game's own track select.");
            break;
        case GAME_CODE_RELAX:
            snprintf(hint, hn, "mosaic, music");
            snprintf(tip, tn, "A mosaic on the screen, then the menu's music.");
            break;
        default:
            snprintf(hint, hn, "?");
            snprintf(tip, tn, "(not known)");
            break;
    }
}

void menu_extras() {
    /* the secret bonuses (bonus_helper.h): the rules and the amounts, and this race's state */
    if (drop_sub_begin("Secret bonuses", nullptr,
                       "After every race the game pays the place prize, then each of these still held, whatever the "
                       "place. Read from the game's code; the amounts come from your cartridge.")) {
        BonusStatus b;
        if (bonus_helper_read(&b)) {
            for (int p = 0; p < b.players; ++p) {
                const BonusCar& c = b.car[p];
                char label[48];
                char tip[96];
                snprintf(label, sizeof label, "This race, player %d", p + 1);
                snprintf(tip, sizeof tip, "%u laps left, %u nitros left.", (unsigned)bonus_helper_laps_left(&c),
                         (unsigned)c.nitro_left);
                drop_note(label, credits(bonus_total(c)), tip);
            }
            drop_separator();
        }
        for (const BonusTag& t : k_tags) {
            if (t.bit != BONUS_UNUSED) {
                drop_note(t.name, credits(bonus_helper_value(t.bit)), t.rule);
            }
        }
        drop_note("B (unused)", credits(bonus_helper_value(BONUS_UNUSED)),
                  "In the game's prize table, but nothing in the game ever awards it (Race > Bonus B mod can).");
        drop_separator();
        char prizes[96];
        snprintf(prizes, sizeof prizes, "%s / %s / %s", credits(bonus_helper_place_prize(0)),
                 credits(bonus_helper_place_prize(1)), credits(bonus_helper_place_prize(2)));
        drop_note("Place prizes", prizes, "1st, 2nd and 3rd.");
        char star[320];
        snprintf(star, sizeof star,
                 "A star's name on the PASSWORD screen takes you straight to that star's system. When the "
                 "championship then starts, both players get %s credits for each race skipped (every track before it "
                 "on the difficulty's list): the farther the star, the more money. Extras > Codes lists them.",
                 credits(bonus_helper_skip_value()));
        drop_note("Star codes", credits(bonus_helper_skip_value()), star);
        drop_sub_end();
    }
    /* the game's own codes (game_codes.h), read from the cartridge once; a click copies one */
    if (drop_sub_begin("Codes", nullptr,
                       "The game's own secret codes. Type one on its PASSWORD screen (in the game's main menu), as "
                       "on the console. The list is read from your cartridge; what each does, from the game's code.")) {
        static game_code codes[32];
        static int count = -1;
        if (count < 0) {
            count = game_codes_read(codes, 32);
        }
        for (int i = 0; i < count; ++i) {
            char hint[48];
            char tip[160];
            code_text(codes[i], hint, sizeof hint, tip, sizeof tip);
            char full[200];
            snprintf(full, sizeof full, "%s Click to copy it.", tip);
            if (drop_item(codes[i].text, hint, MARK_NONE, false, true, full)) {
                if (SDL_SetClipboardText(codes[i].text)) {
                    note("code %s copied", codes[i].text);
                }
            }
        }
        if (count == 0) {
            drop_note("No codes found in this cartridge.");
        }
        drop_sub_end();
    }
    /* the passwords the game showed (password_vault.h): a click copies one */
    if (drop_sub_begin("Passwords", nullptr,
                       "Every password the game shows (at the end of each system), newest first; also in "
                       "passwords.txt next to the program. Click one to copy it; on the game's PASSWORD screen a "
                       "click types it in for you (as Ctrl+V does the clipboard's), by pressing the controller's "
                       "buttons; any key stops it.")) {
        /* on the PASSWORD screen, typed in by the port's controller presses (password_typer.c) */
        const bool can_type = password_typer_screen_ready();
        const int n = password_vault_count();
        for (int i = 0; i < n; ++i) {
            const vault_entry* e = password_vault_entry(i);
            char tip[220];
            snprintf(tip, sizeof tip, "%s, %s, %s, %s. Click to %s.", e->when, e->where, e->money, e->difficulty,
                     can_type ? "type it in" : "copy it");
            char id[48];
            snprintf(id, sizeof id, "%s##pw%d", e->password, i);
            if (drop_item(id, can_type ? "type in" : e->where, MARK_NONE, false, true, tip)) {
                if (can_type) {
                    password_typer_request(e->password);
                    g.want_pause = 0;
                } else if (SDL_SetClipboardText(e->password)) {
                    note("password copied");
                }
            }
        }
        if (n == 0) {
            drop_note("No password yet", nullptr, "The game shows one when a system's races are done.");
        }
        drop_sub_end();
    }
    if (drop_item("Track records...", nullptr, MARK_NONE, false, true,
                  "Player 1's best lap and race on each track, by the race clock the game shows.")) {
        open_dialog(DIALOG_RECORDS);
    }
    drop_separator();
    /* the game's own switches and money (cheats.h): this session only */
    if (drop_sub_begin("Cheats", nullptr,
                       "The game's own switches (the ones its secret codes set) and money, for this session "
                       "only; the shop unlock is kept in tg3000.ini. A debug report notes them; a replay of a "
                       "session that used them will not match.")) {
        if (drop_item("Track select", "this session", MARK_CHECK, g.cheat_track_select, true,
                      "In a race, Select opens the game's own track select (its INFODATA code).")) {
            g.cheat_track_select = !g.cheat_track_select;
            note("cheat track_select=%s", g.cheat_track_select ? "on" : "off");
        }
        if (drop_item("Never fail to qualify", "this session", MARK_CHECK, g.cheat_never_fail, true,
                      "Outside the first five, the championship still goes on.")) {
            g.cheat_never_fail = !g.cheat_never_fail;
            note("cheat never_fail=%s", g.cheat_never_fail ? "on" : "off");
        }
        if (drop_item("Unlock the whole shop", "kept", MARK_CHECK, g.edit.cheat_shop_unlock, true,
                      "Every part and upgrade a championship ever offers, at their prices, from the next shop "
                      "on; your progress is unchanged. Kept in tg3000.ini ([cheats] shop_unlock).")) {
            settings_current()->cheat_shop_unlock = g.edit.cheat_shop_unlock = !g.edit.cheat_shop_unlock;
            changed("cheat shop_unlock=%s", g.edit.cheat_shop_unlock ? "on" : "off");
        }
        drop_separator();
        if (drop_item("Add 100,000 credits", "both players", MARK_NONE, false, true,
                      "Now, as the game keeps money: at most 99,999,999.")) {
            g.want_money += 100000u;
        }
        drop_sub_end();
    }
}

void menu_controls() {
    if (drop_item("Keyboard and controllers...", nullptr, MARK_NONE, false, true,
                  "Each SNES button's key and controller button.")) {
        open_dialog(DIALOG_CONTROLS);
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
    drop_note("Keys", nullptr);
    drop_note("Open the menus", "F1, Guide");
    drop_note("Show or hide the bar", "F10");
    drop_note("Fullscreen", "Alt+Enter");
    drop_note("Save / load a state", "F5 / F9");
    drop_note("The state's slot", "F6 / F7");
    drop_note("Mark a moment (report)", "F12");
    drop_note("Close, resume, quit", "Esc");
    drop_separator();
    if (drop_item("About Top Gear 3000 Recompiled...")) {
        open_dialog(DIALOG_ABOUT);
    }
}

/* The bar's menus, left to right (the reference's order of things: the program, the picture,
   the sound, then the game's own, and Help last). */
struct BarMenu {
    const char* label;
    void (*body)();
};
const BarMenu k_bar_menus[] = {{"Game", menu_game},   {"Video", menu_video},       {"Sound", menu_sound},
                               {"Race", menu_race},   {"Extras", menu_extras},     {"Controls", menu_controls},
                               {"Help", menu_help}};
const int k_bar_menu_count = (int)(sizeof k_bar_menus / sizeof k_bar_menus[0]);

/* One of the bar's labels, its box from *x: 12 units each side of the label, the whole bar's
   height; filled blue while its dropdown is open, grey under the mouse. */
int g_bar_open = -1;              /* this frame: the bar's menu whose dropdown is open */
ImGuiWindow* g_bar_popup = nullptr;  /* ... and its dropdown's window */
float g_bar_pad = 12.0f;   /* this frame: each side of a bar label (12 units, less when the window is narrow) */
float g_bar_scale = 1.0f;  /* this frame: the labels' size (smaller only when even that does not fit) */

void bar_menu(int i, float* x) {
    const BarMenu& m = k_bar_menus[i];
    const float s = g_bar_pad;
    const float body_f = ImGui::GetFontSize();
    ImGui::PushFont(nullptr, roundf(body_f * g_bar_scale));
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
        ImGui::SetNavCursorVisible(true);  /* opened from the keyboard or the controller: Enter / A act at once */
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
    ImGui::PopFont();
    const bool hovered = !open && ImGui::IsItemHovered();
    if (open || hovered) {
        dl->AddRectFilled(ImVec2(x0, wp.y), ImVec2(x1, wp.y + bar_h - 1.0f), col(open ? k_accent : k_bar_hover));
    }
    dl->AddText(ImGui::GetFont(), f, ImVec2(x0 + s, wp.y + roundf((bar_h - f) * 0.5f)), col(open ? k_white : k_text),
                m.label);
    *x = x1;
    if (open) {
        g_bar_open = i;
        g_bar_popup = ImGui::GetCurrentWindow();
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, drop_row_h() - body_f));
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
    float s = roundf(12.0f * g_u);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    /* a narrow window (1x): the labels' boxes narrower, then the labels smaller, never cut */
    {
        float labels = 0.0f;
        for (int i = 0; i < k_bar_menu_count; ++i) {
            labels += ImGui::CalcTextSize(k_bar_menus[i].label).x;
        }
        const float n2 = 2.0f * (float)k_bar_menu_count;
        g_bar_pad = s;
        g_bar_scale = 1.0f;
        if (labels + n2 * s > bar_w) {
            const float least = roundf(4.0f * g_u);
            g_bar_pad = floorf((bar_w - labels) / n2);
            if (g_bar_pad < least) {
                g_bar_pad = least;
                g_bar_scale = (bar_w - n2 * least) / labels;
                g_bar_scale = floorf(g_bar_scale * 20.0f) / 20.0f;
            }
        }
    }
    float x = wp.x;
    const bool sub_was_open = ImGui::GetCurrentContext()->OpenPopupStack.Size > 1;  /* Left closes it first */
    g_bar_open = -1;
    g_bar_popup = nullptr;
    g_nav_on_sub = false;
    for (int i = 0; i < k_bar_menu_count; ++i) {
        bar_menu(i, &x);
    }
    /* Left / Right in a dropdown (not on a sub-menu's row, not inside a sub-menu): the bar's
       previous / next menu, as the reference does */
    if (g_bar_open >= 0 && g_bar_popup != nullptr && ImGui::GetCurrentContext()->NavWindow == g_bar_popup) {
        const bool right = ImGui::IsKeyPressed(ImGuiKey_RightArrow, false)
                           || ImGui::IsKeyPressed(ImGuiKey_GamepadDpadRight, false);
        const bool left = ImGui::IsKeyPressed(ImGuiKey_LeftArrow, false)
                          || ImGui::IsKeyPressed(ImGuiKey_GamepadDpadLeft, false);
        if (right && !g_nav_on_sub) {
            g_force_menu = (g_bar_open + 1) % k_bar_menu_count;
        } else if (left && !sub_was_open) {
            g_force_menu = (g_bar_open + k_bar_menu_count - 1) % k_bar_menu_count;
        }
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

/* ---- the dialogs: only what cannot be a dropdown's row (the controls' table, the records'
   table, About), each a framed box over the dimmed game in the look of the reference's save menu:
   a thin blue frame on translucent navy, the title in gold, the keys in grey along the bottom and
   Close in blue. The font follows the window's height (13 units); a page longer than the box
   scrolls and fades at the edge that has more. ---- */

float g_pf = 13.0f;  /* the dialog's font size, this frame (13 of its units) */

float pu() {
    return g_pf / 13.0f;
}

/* A line to read: its name at the left, a figure at the right, a line under it. */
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

/* ---- the controls editor (Controls > Keyboard and controllers...) ----

   After the reference's controls window (its design only; docs/DECISIONS.md, "The controls
   editor"): Keyboard and Controller tabs, a Player 1 | 2 | 3 | 4 switch, "Unsaved changes" at the
   top; for the controller, which one plays as that player and its state; a SNES pad drawn here
   whose buttons can be clicked; the bindings grouped (D-pad, face buttons, shoulders, system),
   the controller's with a main and an alternate input each; a rebind that waits for everything to
   be released, then for one key or input, for at most 10 seconds; a dialog when the input is
   already in use; Clear, Rebind, Restore defaults, Cancel, Apply, OK. The editor works on its own
   copy: nothing changes until Apply or OK. */

const ImVec4 k_ce_face = rgb(30, 31, 34);       /* a cell */
const ImVec4 k_ce_raised = rgb(52, 54, 59);     /* a row under the mouse, the table's head */
const ImVec4 k_ce_hot = rgb(66, 69, 77);        /* the selected row */
const ImVec4 k_ce_edge = rgb(74, 77, 85);
const ImVec4 k_ce_faint = rgb(108, 110, 118);
const ImVec4 k_ce_held = rgb(47, 125, 85);      /* a button held now, on the pad */
const ImVec4 k_ce_held_cell = rgb(38, 96, 63);  /* ... in the table */
const ImVec4 k_ce_on_held = rgb(234, 255, 243);
const ImVec4 k_ce_good = rgb(76, 195, 138);
const ImVec4 k_ce_warn = rgb(245, 182, 66);
const ImVec4 k_ce_ring = rgb(140, 205, 160);    /* the selected button, on the pad */

enum CtlModal { CTL_NONE, CTL_CONFLICT, CTL_DEFAULTS, CTL_CLOSE };

struct CtlGroup {
    const char* name;
    int first;
    int count;
};
/* settings_buttons' order: Up Down Left Right A B X Y L R Start Select */
const CtlGroup k_ctl_groups[] = {{"D-pad", 0, 4}, {"Face buttons", 4, 4}, {"Shoulders", 8, 2}, {"System", 10, 2}};

struct Ctl {
    SDL_Scancode keys[SETTINGS_BUTTONS];
    pad_input pad[SETTINGS_PLAYERS][SETTINGS_BUTTONS];
    pad_input alt[SETTINGS_PLAYERS][SETTINGS_BUTTONS];
    char controller[SETTINGS_PLAYERS][SETTINGS_CONTROLLER_NAME_MAX];
    bool taken = false;  /* the copy taken from g.edit */
    int tab = 1;         /* 0 Keyboard, 1 Controller */
    int player = 0;
    int row = 0;         /* the selected SNES button */
    int slot = 0;        /* 0 main, 1 alternate */
    bool armed = false;  /* listening: everything released since it began */
    Uint64 listen_ms = 0;
    int modal = CTL_NONE;
    bool modal_focus = false;
    /* a conflict: the input, where it goes, where it is now */
    int input = PAD_NONE;
    int to_row = 0, to_slot = 0, from_row = 0, from_slot = 0;
    char status[160] = {};
    bool status_warn = false;
    Uint64 click_ms = 0;
    int click_row = -1, click_slot = -1;
};
Ctl ctl;

const char* const k_slot_name[2] = {"main", "alternate"};

void ctl_say(bool warn, const char* fmt, ...) __attribute__((format(printf, 2, 3)));
void ctl_say(bool warn, const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(ctl.status, sizeof ctl.status, fmt, ap);
    va_end(ap);
    ctl.status_warn = warn;
}

/* A controller input as the editor shows it. */
const char* pad_input_label(pad_input in) {
    switch (in) {
        case PAD_NONE: return "Unbound";
        case SDL_GAMEPAD_BUTTON_SOUTH: return "A (bottom)";
        case SDL_GAMEPAD_BUTTON_EAST: return "B (right)";
        case SDL_GAMEPAD_BUTTON_WEST: return "X (left)";
        case SDL_GAMEPAD_BUTTON_NORTH: return "Y (top)";
        case SDL_GAMEPAD_BUTTON_BACK: return "Back";
        case SDL_GAMEPAD_BUTTON_GUIDE: return "Guide";
        case SDL_GAMEPAD_BUTTON_START: return "Start";
        case SDL_GAMEPAD_BUTTON_LEFT_STICK: return "Left stick click";
        case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return "Right stick click";
        case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return "Left shoulder";
        case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return "Right shoulder";
        case SDL_GAMEPAD_BUTTON_DPAD_UP: return "D-pad up";
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return "D-pad down";
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return "D-pad left";
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return "D-pad right";
        case PAD_LEFTX_MINUS: return "Left stick left";
        case PAD_LEFTX_PLUS: return "Left stick right";
        case PAD_LEFTY_MINUS: return "Left stick up";
        case PAD_LEFTY_PLUS: return "Left stick down";
        case PAD_RIGHTX_MINUS: return "Right stick left";
        case PAD_RIGHTX_PLUS: return "Right stick right";
        case PAD_RIGHTY_MINUS: return "Right stick up";
        case PAD_RIGHTY_PLUS: return "Right stick down";
        case PAD_LEFT_TRIGGER: return "Left trigger";
        case PAD_RIGHT_TRIGGER: return "Right trigger";
        default: break;
    }
    const char* n = in >= 0 && in < SDL_GAMEPAD_BUTTON_COUNT ? SDL_GetGamepadStringForButton((SDL_GamepadButton)in)
                                                            : nullptr;
    return n != nullptr ? n : "?";
}

pad_input* ctl_pad_slot(int player, int row, int slot) {
    return slot == 0 ? &ctl.pad[player][row] : &ctl.alt[player][row];
}

/* The editor's copy, from the settings the menu edits. */
void ctl_take() {
    memcpy(ctl.keys, g.edit.keys, sizeof ctl.keys);
    memcpy(ctl.pad, g.edit.pad, sizeof ctl.pad);
    memcpy(ctl.alt, g.edit.pad_alt, sizeof ctl.alt);
    memcpy(ctl.controller, g.edit.controller, sizeof ctl.controller);
    ctl.taken = true;
    ctl.modal = CTL_NONE;
    ctl.status[0] = '\0';
    end_capture();
}

bool ctl_dirty() {
    if (memcmp(ctl.keys, g.edit.keys, sizeof ctl.keys) != 0 || memcmp(ctl.pad, g.edit.pad, sizeof ctl.pad) != 0
        || memcmp(ctl.alt, g.edit.pad_alt, sizeof ctl.alt) != 0) {
        return true;
    }
    for (int p = 0; p < SETTINGS_PLAYERS; ++p) {
        if (strcmp(ctl.controller[p], g.edit.controller[p]) != 0) {
            return true;
        }
    }
    return false;
}

void ctl_apply() {
    if (!ctl_dirty()) {
        return;
    }
    memcpy(g.edit.keys, ctl.keys, sizeof ctl.keys);
    memcpy(g.edit.pad, ctl.pad, sizeof ctl.pad);
    memcpy(g.edit.pad_alt, ctl.alt, sizeof ctl.alt);
    memcpy(g.edit.controller, ctl.controller, sizeof ctl.controller);
    changed("controls: bindings and controllers applied (controller1=%s, controller2=%s, controller3=%s, "
            "controller4=%s)",
            ctl.controller[0], ctl.controller[1], ctl.controller[2], ctl.controller[3]);
    ctl_say(false, "Controls saved.");
}

void ctl_close() {
    ctl.taken = false;
    ctl.modal = CTL_NONE;
    end_capture();
    g.dialog = DIALOG_NONE;
}

/* Close, Esc, F1: with unsaved changes, ask first. */
void ctl_request_close() {
    if (g.capture != CAPTURE_NONE) {
        end_capture();
        ctl_say(false, "Binding unchanged.");
        return;
    }
    if (ctl.modal != CTL_NONE) {
        ctl.modal = CTL_NONE;
        return;
    }
    if (ctl_dirty()) {
        ctl.modal = CTL_CLOSE;
        ctl.modal_focus = true;
        return;
    }
    ctl_close();
}

void ctl_listen(int row, int slot) {
    ctl.row = row;
    ctl.slot = ctl.tab == 0 ? 0 : slot;
    g.capture = ctl.tab == 0 ? CAPTURE_KEY : CAPTURE_PAD;
    g.capture_button = row;
    ctl.armed = false;
    ctl.listen_ms = SDL_GetTicks();
    ctl_say(false, "Release everything you are holding, then press the input you want.");
}

void ctl_cancel(const char* why) {
    end_capture();
    ctl_say(false, "%s", why);
}

/* The new input for the selected slot: given, or a conflict to ask about. */
void ctl_offer(int input) {
    const int row = ctl.row;
    const int slot = ctl.slot;
    end_capture();
    int from_row = -1;
    int from_slot = 0;
    for (int j = 0; j < SETTINGS_BUTTONS && from_row < 0; ++j) {
        if (ctl.tab == 0) {
            if (j != row && ctl.keys[j] == (SDL_Scancode)input) {
                from_row = j;
            }
        } else {
            for (int s = 0; s < 2; ++s) {
                if ((j != row || s != slot) && *ctl_pad_slot(ctl.player, j, s) == input) {
                    from_row = j;
                    from_slot = s;
                    break;
                }
            }
        }
    }
    if (from_row >= 0) {
        ctl.input = input;
        ctl.to_row = row;
        ctl.to_slot = slot;
        ctl.from_row = from_row;
        ctl.from_slot = from_slot;
        ctl.modal = CTL_CONFLICT;
        ctl.modal_focus = true;
        return;
    }
    if (ctl.tab == 0) {
        ctl.keys[row] = (SDL_Scancode)input;
    } else {
        *ctl_pad_slot(ctl.player, row, slot) = input;
    }
    ctl_say(false, "Binding updated. Apply to save.");
}

void ctl_clear() {
    if (ctl.tab == 0) {
        if (ctl.keys[ctl.row] == SDL_SCANCODE_UNKNOWN) {
            ctl_say(false, "That slot is already empty.");
            return;
        }
        ctl.keys[ctl.row] = SDL_SCANCODE_UNKNOWN;
    } else {
        pad_input* p = ctl_pad_slot(ctl.player, ctl.row, ctl.slot);
        if (*p == PAD_NONE) {
            ctl_say(false, "That slot is already empty.");
            return;
        }
        *p = PAD_NONE;
    }
    ctl_say(false, "Binding cleared. Apply to save.");
}

void ctl_defaults() {
    port_settings d;
    settings_defaults(&d);
    if (ctl.tab == 0) {
        memcpy(ctl.keys, d.keys, sizeof ctl.keys);
        ctl_say(false, "Keyboard defaults restored. Apply to save.");
    } else {
        memcpy(ctl.pad[ctl.player], d.pad[ctl.player], sizeof ctl.pad[0]);
        memcpy(ctl.alt[ctl.player], d.pad_alt[ctl.player], sizeof ctl.alt[0]);
        ctl_say(false, "Player %d's controller defaults restored. Apply to save.", ctl.player + 1);
    }
}

/* The controller that plays as the editor's player now (input.c's list), or -1. */
int ctl_pad_index() {
    return port_input_player_pad_index(ctl.player);
}

/* Is this input held now (the table and the pad show it green)? */
bool ctl_held(int row, int slot) {
    if (ctl.tab == 0) {
        int n = 0;
        const bool* keys = SDL_GetKeyboardState(&n);
        const SDL_Scancode sc = ctl.keys[row];
        return keys != nullptr && sc > SDL_SCANCODE_UNKNOWN && (int)sc < n && keys[sc];
    }
    const int pad = ctl_pad_index();
    const pad_input in = *ctl_pad_slot(ctl.player, row, slot);
    return pad >= 0 && in != PAD_NONE && port_input_pad_input_down(pad, in);
}

bool ctl_row_held(int row) {
    return ctl_held(row, 0) || (ctl.tab == 1 && ctl_held(row, 1));
}

/* Listening: armed once nothing is held; given up after 10 seconds. */
void ctl_listen_tick() {
    if (g.capture == CAPTURE_NONE) {
        return;
    }
    if (SDL_GetTicks() - ctl.listen_ms > 10000) {
        ctl_cancel("Nothing was pressed in time; binding unchanged.");
        return;
    }
    if (ctl.armed) {
        return;
    }
    bool held = false;
    int n = 0;
    const bool* keys = SDL_GetKeyboardState(&n);
    for (int i = 0; keys != nullptr && i < n && !held; ++i) {
        held = keys[i];
    }
    const int count = port_input_pad_count();
    for (int p = 0; p < count && !held; ++p) {
        for (int in = 0; in < SDL_GAMEPAD_BUTTON_COUNT && !held; ++in) {
            held = port_input_pad_input_down(p, in);
        }
        for (int in = PAD_AXIS_FIRST; in < PAD_AXIS_END && !held; ++in) {
            held = port_input_pad_input_down(p, in);
        }
    }
    if (!held) {
        ctl.armed = true;
    }
}

/* The key or controller input pressed while the editor listens. True: the event was taken. */
bool capture_event(const SDL_Event* e) {
    switch (e->type) {
        case SDL_EVENT_KEY_DOWN: {
            if (e->key.repeat) {
                return true;
            }
            const SDL_Scancode sc = e->key.scancode;
            if (sc == SDL_SCANCODE_ESCAPE) {
                ctl_cancel("Binding unchanged.");
                return true;
            }
            if (!ctl.armed || g.capture != CAPTURE_KEY) {
                return true;  /* still held from before, or waiting for the controller: only Esc counts */
            }
            const char* reserved = nullptr;
            switch (sc) {
                case SDL_SCANCODE_F1: reserved = "Reserved: opens the menus"; break;
                case SDL_SCANCODE_F10: reserved = "Reserved: shows and hides the menu bar"; break;
                case SDL_SCANCODE_F5:
                case SDL_SCANCODE_F9: reserved = "Reserved: saves and loads a state"; break;
                case SDL_SCANCODE_F6:
                case SDL_SCANCODE_F7: reserved = "Reserved: chooses the save state's slot"; break;
                case SDL_SCANCODE_F12: reserved = "Reserved: marks a moment in a debug report"; break;
                case SDL_SCANCODE_LCTRL:
                case SDL_SCANCODE_RCTRL:
                case SDL_SCANCODE_LALT:
                case SDL_SCANCODE_RALT:
                case SDL_SCANCODE_LSHIFT:
                case SDL_SCANCODE_LGUI:
                case SDL_SCANCODE_RGUI: reserved = "Modifier keys cannot be bound alone"; break;
                default: break;
            }
            if (reserved != nullptr) {
                ctl_say(true, "%s.", reserved);
                return true;
            }
            int n = 0;
            const bool* keys = SDL_GetKeyboardState(&n);
            bool chord = (e->key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)) != 0;
            for (int i = 0; keys != nullptr && i < n && !chord; ++i) {
                chord = keys[i] && i != (int)sc;
            }
            if (chord) {
                ctl_say(true, "Key combinations cannot be bound. Release the keys and try again.");
                return true;
            }
            /* only a key tg3000.ini can name (its name read back gives the same key) */
            const char* name = SDL_GetScancodeName(sc);
            if (name == nullptr || name[0] == '\0' || SDL_GetScancodeFromName(name) != sc) {
                ctl_say(true, "This key has no name the settings file can keep.");
                return true;
            }
            ctl_offer((int)sc);
            return true;
        }
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
            if (g.capture != CAPTURE_PAD || !ctl.armed) {
                return true;
            }
            const int mine = ctl_pad_index();
            const SDL_JoystickID which = e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ? e->gbutton.which : e->gaxis.which;
            if (mine >= 0 && port_input_pad_id(mine) != which) {
                return true;  /* another player's controller */
            }
            if (e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
                if (e->gbutton.button == SDL_GAMEPAD_BUTTON_GUIDE) {
                    ctl_say(true, "Reserved: opens the menus.");
                    return true;
                }
                g.pad_release_wait = e->gbutton.button;
                ctl_offer(e->gbutton.button);
                return true;
            }
            const int v = e->gaxis.value;
            pad_input in = PAD_NONE;
            switch (e->gaxis.axis) {
                case SDL_GAMEPAD_AXIS_LEFTX: in = v < -16384 ? PAD_LEFTX_MINUS : (v > 16384 ? PAD_LEFTX_PLUS : PAD_NONE); break;
                case SDL_GAMEPAD_AXIS_LEFTY: in = v < -16384 ? PAD_LEFTY_MINUS : (v > 16384 ? PAD_LEFTY_PLUS : PAD_NONE); break;
                case SDL_GAMEPAD_AXIS_RIGHTX: in = v < -16384 ? PAD_RIGHTX_MINUS : (v > 16384 ? PAD_RIGHTX_PLUS : PAD_NONE); break;
                case SDL_GAMEPAD_AXIS_RIGHTY: in = v < -16384 ? PAD_RIGHTY_MINUS : (v > 16384 ? PAD_RIGHTY_PLUS : PAD_NONE); break;
                case SDL_GAMEPAD_AXIS_LEFT_TRIGGER: in = v > 10923 ? PAD_LEFT_TRIGGER : PAD_NONE; break;
                case SDL_GAMEPAD_AXIS_RIGHT_TRIGGER: in = v > 10923 ? PAD_RIGHT_TRIGGER : PAD_NONE; break;
                default: break;
            }
            if (in != PAD_NONE) {
                ctl_offer(in);
            }
            return true;
        }
        case SDL_EVENT_GAMEPAD_REMOVED: {
            const int mine = ctl_pad_index();
            if (g.capture == CAPTURE_PAD && (mine < 0 || port_input_pad_id(mine) == e->gdevice.which)) {
                ctl_cancel("Controller disconnected; binding unchanged.");
            }
            return false;
        }
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            ctl_cancel("Binding unchanged.");
            return true;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            ctl_cancel("Binding unchanged.");
            return false;
        default:
            return false;  /* releases (the Enter that started it) and the rest go to ImGui */
    }
}

/* ---- drawing ---- */

/* A tab of the editor's head: its label, the chosen one on the page's colour with a blue line
   under it. True when clicked. */
bool ctl_tab(const char* label, bool on, bool enabled, float h) {
    const float u = pu();
    const float w = ImGui::CalcTextSize(label).x + roundf(28.0f * u);
    const ImVec2 a = ImGui::GetCursorScreenPos();
    char id[48];
    snprintf(id, sizeof id, "##tab_%s", label);
    ImGui::BeginDisabled(!enabled);
    const bool pressed = flat_selectable(id, ImVec2(w, h));
    const bool hover = ImGui::IsItemHovered() || ImGui::IsItemFocused();
    ImGui::EndDisabled();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (on) {
        dl->AddRectFilled(a, ImVec2(a.x + w, a.y + h), col(k_ce_face));
        dl->AddRectFilled(ImVec2(a.x, a.y + h - roundf(2.0f * u)), ImVec2(a.x + w, a.y + h), col(k_accent));
    } else if (hover && enabled) {
        dl->AddRectFilled(a, ImVec2(a.x + w, a.y + h), col(k_ce_raised));
    }
    dl->AddText(ImVec2(a.x + roundf(14.0f * u), a.y + roundf((h - g_pf) * 0.5f)),
                col(!enabled ? k_ce_faint : (on ? k_text : k_text_muted)), label);
    return pressed && enabled;
}

/* A segment of the Player 1 | 2 | 3 | 4 switch. */
bool ctl_segment(const char* label, bool on, float w, float h) {
    const ImVec2 a = ImGui::GetCursorScreenPos();
    char id[48];
    snprintf(id, sizeof id, "##seg_%s", label);
    const bool pressed = flat_selectable(id, ImVec2(w, h));
    const bool hover = ImGui::IsItemHovered() || ImGui::IsItemFocused();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(a, ImVec2(a.x + w, a.y + h), col(on ? k_accent : (hover ? k_ce_hot : k_ce_raised)));
    const float tw = ImGui::CalcTextSize(label).x;
    dl->AddText(ImVec2(roundf(a.x + (w - tw) * 0.5f), roundf(a.y + (h - g_pf) * 0.5f)), col(on ? k_white : k_text),
                label);
    return pressed;
}

/* The device string's GUID, and the GUID of connected controller i. */
void ctl_guid_of(const char* device, char* out, size_t n) {
    size_t i = 0;
    while (device[i] != '\0' && device[i] != ' ' && i + 1 < n) {
        out[i] = device[i];
        ++i;
    }
    out[i] = '\0';
}

/* The player's controller choice: Automatic, None, or a device; its state at the right. */
void ctl_controller_row(float row_h) {
    const float u = pu();
    const ImVec2 a = ImGui::GetCursorScreenPos();
    const float w = ImGui::GetContentRegionAvail().x;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddText(ImVec2(a.x, a.y + roundf((row_h - g_pf) * 0.5f)), col(k_text_muted), "Controller");
    const char* choice_now = ctl.controller[ctl.player];
    const int count = port_input_pad_count();
    char preview[128];
    char guid_now[64];
    ctl_guid_of(choice_now, guid_now, sizeof guid_now);
    int connected_as = -1;
    if (strcmp(choice_now, "auto") == 0) {
        snprintf(preview, sizeof preview, "Automatic - first free controller");
    } else if (strcmp(choice_now, "none") == 0) {
        snprintf(preview, sizeof preview, "None - no controller for this player");
    } else {
        for (int i = 0; i < count && connected_as < 0; ++i) {
            char guid[64];
            port_input_pad_guid(i, guid, sizeof guid);
            if (strcmp(guid, guid_now) == 0) {
                connected_as = i;
            }
        }
        if (connected_as >= 0) {
            snprintf(preview, sizeof preview, "%s #%d", port_input_pad_name(connected_as), connected_as + 1);
        } else {
            const char* name = strchr(choice_now, ' ');
            snprintf(preview, sizeof preview, "%s (not connected)", name != nullptr ? name + 1 : "Saved controller");
        }
    }
    /* the state, as a pill at the right */
    const char* state;
    ImVec4 state_col;
    const int playing = ctl_pad_index();
    if (strcmp(choice_now, "none") == 0) {
        state = "Switched off";
        state_col = k_ce_faint;
    } else if (playing >= 0) {
        state = "Connected";
        state_col = k_ce_good;
    } else if (count == 0) {
        state = "No controller found";
        state_col = k_ce_warn;
    } else {
        state = "Not connected";
        state_col = k_ce_warn;
    }
    const float pill_w = ImGui::CalcTextSize(state).x + roundf(20.0f * u);
    const float pill_h = roundf(20.0f * u);
    const float label_w = ImGui::CalcTextSize("Controller").x + roundf(12.0f * u);
    /* a narrow box: the state on a line of its own under the choice */
    const bool stack = w - label_w - pill_w - roundf(12.0f * u) < roundf(140.0f * u);
    const ImVec2 p0 = stack ? ImVec2(a.x + label_w, a.y + row_h + roundf(2.0f * u))
                            : ImVec2(a.x + w - pill_w, a.y + roundf((row_h - pill_h) * 0.5f));
    dl->AddRect(p0, ImVec2(p0.x + pill_w, p0.y + pill_h), col(state_col), pill_h * 0.5f, ImDrawFlags_None,
                roundf(u) < 1.0f ? 1.0f : roundf(u));
    dl->AddText(ImVec2(p0.x + roundf(10.0f * u), p0.y + roundf((pill_h - g_pf) * 0.5f)), col(state_col), state);
    /* the choice: a dropdown of the reference's kind */
    const float combo_w = stack ? w - label_w : w - label_w - pill_w - roundf(12.0f * u);
    ImGui::SetCursorScreenPos(ImVec2(a.x + label_w, a.y + roundf((row_h - ImGui::GetFrameHeight()) * 0.5f)));
    ImGui::SetNextItemWidth(combo_w > 60.0f * u ? combo_w : 60.0f * u);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, k_ce_face);
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, k_ce_raised);
    ImGui::PushStyleColor(ImGuiCol_Button, k_ce_raised);
    ImGui::PushStyleColor(ImGuiCol_Border, k_ce_edge);
    ImGui::PushStyleColor(ImGuiCol_PopupBg, k_drop);
    ImGui::PushStyleColor(ImGuiCol_Header, k_ce_hot);
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, k_accent);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(roundf(8.0f * u), roundf(3.0f * u)));
    if (ImGui::BeginCombo("##controller", preview)) {
        if (ImGui::Selectable("Automatic - first free controller", strcmp(choice_now, "auto") == 0)) {
            snprintf(ctl.controller[ctl.player], SETTINGS_CONTROLLER_NAME_MAX, "auto");
        }
        if (ImGui::Selectable("None - no controller for this player", strcmp(choice_now, "none") == 0)) {
            snprintf(ctl.controller[ctl.player], SETTINGS_CONTROLLER_NAME_MAX, "none");
        }
        for (int i = 0; i < count; ++i) {
            char guid[64];
            char label[160];
            port_input_pad_guid(i, guid, sizeof guid);
            /* another player plays on it now (-1: none), and another player chose it (-1: none) */
            int playing_as = -1;
            int chosen_by = -1;
            for (int q = 0; q < SETTINGS_PLAYERS; ++q) {
                if (q == ctl.player) {
                    continue;
                }
                char guid_q[64];
                ctl_guid_of(ctl.controller[q], guid_q, sizeof guid_q);
                if (chosen_by < 0 && strcmp(guid, guid_q) == 0) {
                    chosen_by = q;
                }
                if (playing_as < 0 && port_input_player_pad_index(q) == i) {
                    playing_as = q;
                }
            }
            const int theirs = chosen_by >= 0 ? chosen_by : playing_as;
            char mark[24] = "";
            if (theirs >= 0) {
                snprintf(mark, sizeof mark, " (player %d)", theirs + 1);
            }
            snprintf(label, sizeof label, "%s #%d%s##dev%d", port_input_pad_name(i), i + 1, mark, i);
            if (ImGui::Selectable(label, connected_as == i)) {
                if (chosen_by >= 0) {
                    ctl_say(true, "That controller belongs to player %d. Release it there first.", chosen_by + 1);
                } else {
                    snprintf(ctl.controller[ctl.player], SETTINGS_CONTROLLER_NAME_MAX, "%s %s", guid,
                             port_input_pad_name(i));
                }
            }
        }
        if (count == 0) {
            ImGui::TextDisabled("No controller connected");
        }
        ImGui::EndCombo();
    }
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(7);
    ImGui::SetCursorScreenPos(ImVec2(a.x, a.y + row_h + (stack ? pill_h + roundf(4.0f * u) : 0.0f)));
    ImGui::Dummy(ImVec2(w, 0.0f));
}

/* The SNES pad, drawn from plain shapes in a 1000 x 440 box scaled into `size`: the body, the
   shoulders, the d-pad, the four face buttons, Select and Start. A held button is green, the
   selected one ringed; a click selects its row, a double click rebinds it. */
struct PadPart {
    int row;          /* the SNES button (settings_buttons' order) */
    float x0, y0, x1, y1;
    bool round;       /* a disc (the face buttons) */
    const char* label;
};
const PadPart k_pad_parts[] = {
    {8, 70, 18, 330, 92, false, "L"},       {9, 670, 18, 930, 92, false, "R"},
    {0, 200, 160, 262, 230, false, nullptr}, {1, 200, 290, 262, 360, false, nullptr},
    {2, 130, 230, 200, 290, false, nullptr}, {3, 262, 230, 332, 290, false, nullptr},
    {6, 728, 150, 812, 234, true, "X"},     {4, 812, 228, 896, 312, true, "A"},
    {5, 728, 306, 812, 390, true, "B"},     {7, 644, 228, 728, 312, true, "Y"},
    {11, 395, 262, 485, 296, false, nullptr}, {10, 515, 262, 605, 296, false, nullptr},
};

void ctl_pad_picture(ImVec2 a, ImVec2 size) {
    const float u = pu();
    const float k = size.x / 1000.0f;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    auto P = [&](float x, float y) { return ImVec2(roundf(a.x + x * k), roundf(a.y + y * k)); };
    const ImU32 edge = col(k_ce_edge);
    /* the labels in the picture's own scale (44 of its 1000 units), not the dialog's */
    const float label_px = roundf(44.0f * k) < 8.0f ? 8.0f : roundf(44.0f * k);
    ImGui::PushFont(nullptr, label_px);
    /* the shoulders behind the body, then the body: a long rounded shape */
    for (int i = 0; i < 2; ++i) {
        const PadPart& s = k_pad_parts[i];
        const bool sel = ctl.row == s.row;
        const bool held = ctl_row_held(s.row);
        dl->AddRectFilled(P(s.x0, s.y0), P(s.x1, s.y1), col(held ? k_ce_held : k_ce_face), 30.0f * k);
        dl->AddRect(P(s.x0, s.y0), P(s.x1, s.y1), sel ? col(k_ce_ring) : edge, 30.0f * k, ImDrawFlags_None,
                    sel ? roundf(3.0f * u) : 1.0f);
        const ImVec2 t = ImGui::CalcTextSize(s.label);
        dl->AddText(ImVec2(roundf(a.x + (s.x0 + s.x1) * 0.5f * k - t.x * 0.5f), roundf(a.y + 30.0f * k)),
                    col(held ? k_ce_on_held : k_text_muted), s.label);
    }
    dl->AddRectFilled(P(40, 70), P(960, 436), col(k_ce_raised), 180.0f * k);
    dl->AddRect(P(40, 70), P(960, 436), edge, 180.0f * k);
    /* the d-pad's cross under its four arms */
    dl->AddRectFilled(P(200, 160), P(262, 360), col(k_ce_face), 6.0f * k);
    dl->AddRectFilled(P(130, 230), P(332, 290), col(k_ce_face), 6.0f * k);
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    int hover = -1;
    for (int i = 2; i < (int)(sizeof k_pad_parts / sizeof k_pad_parts[0]); ++i) {
        const PadPart& s = k_pad_parts[i];
        const ImVec2 q0 = P(s.x0, s.y0);
        const ImVec2 q1 = P(s.x1, s.y1);
        const bool sel = ctl.row == s.row;
        const bool held = ctl_row_held(s.row);
        const bool over = mouse.x >= q0.x && mouse.x < q1.x && mouse.y >= q0.y && mouse.y < q1.y;
        if (over) {
            hover = s.row;
        }
        if (s.round) {
            const ImVec2 c((q0.x + q1.x) * 0.5f, (q0.y + q1.y) * 0.5f);
            const float r = (q1.x - q0.x) * 0.5f;
            dl->AddCircleFilled(c, r, col(held ? k_ce_held : k_ce_face));
            dl->AddCircle(c, r, sel ? col(k_ce_ring) : (over ? col(k_text_muted) : edge), 0, sel ? roundf(3.0f * u) : 1.0f);
            const ImVec2 t = ImGui::CalcTextSize(s.label);
            dl->AddText(ImVec2(roundf(c.x - t.x * 0.5f), roundf(c.y - t.y * 0.5f)), col(held ? k_ce_on_held : k_text),
                        s.label);
        } else {
            const float r = s.row >= 10 ? (q1.y - q0.y) * 0.5f : 0.0f;
            if (held) {
                dl->AddRectFilled(q0, q1, col(k_ce_held), r);
            } else if (s.row >= 10) {
                dl->AddRectFilled(q0, q1, col(k_ce_face), r);
            }
            if (sel || over) {
                dl->AddRect(q0, q1, sel ? col(k_ce_ring) : col(k_text_muted), r, ImDrawFlags_None,
                            sel ? roundf(3.0f * u) : 1.0f);
            }
        }
    }
    /* Select and Start's names under them */
    const char* const names[2] = {"SELECT", "START"};
    for (int i = 0; i < 2; ++i) {
        const PadPart& s = k_pad_parts[10 + i];
        ImGui::PushFont(nullptr, roundf(30.0f * k) < 7.0f ? 7.0f : roundf(30.0f * k));
        const ImVec2 t = ImGui::CalcTextSize(names[i]);
        dl->AddText(ImVec2(roundf(a.x + (s.x0 + s.x1) * 0.5f * k - t.x * 0.5f), roundf(a.y + (s.y1 + 12.0f) * k)),
                    col(k_text_muted), names[i]);
        ImGui::PopFont();
    }
    ImGui::PopFont();
    /* the shoulders' and the rest's clicks: the whole picture is one item */
    ImGui::SetCursorScreenPos(a);
    ImGui::InvisibleButton("##pad_picture", size);
    if (ImGui::IsItemHovered()) {
        for (int i = 0; i < 2; ++i) {
            const PadPart& s = k_pad_parts[i];
            const ImVec2 q0 = P(s.x0, s.y0);
            const ImVec2 q1 = P(s.x1, s.y1);
            if (mouse.x >= q0.x && mouse.x < q1.x && mouse.y >= q0.y && mouse.y < q1.y) {
                hover = s.row;
            }
        }
    }
    if (hover >= 0 && ImGui::IsItemClicked()) {
        ctl.row = hover;
        ctl.slot = 0;
        if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
            ctl_listen(hover, 0);
        }
    }
}

/* One binding's cell. */
void ctl_cell(int row, int slot, float w, float h) {
    const float u = pu();
    char id[24];
    snprintf(id, sizeof id, "##c%d_%d", row, slot);
    const ImVec2 a = ImGui::GetCursorScreenPos();
    const bool pressed = flat_selectable(id, ImVec2(w, h), ImGuiSelectableFlags_AllowDoubleClick);
    const bool hover = ImGui::IsItemHovered();
    const bool focused = ImGui::IsItemFocused();
    if (focused && g.capture == CAPTURE_NONE) {
        ctl.row = row;
        ctl.slot = slot;
        if (ImGui::IsKeyPressed(ImGuiKey_Delete) || ImGui::IsKeyPressed(ImGuiKey_Backspace)) {
            ctl_clear();
        }
    }
    if (pressed && g.capture == CAPTURE_NONE) {
        ctl.row = row;
        ctl.slot = slot;
        if (!ImGui::IsItemClicked() || ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
            ctl_listen(row, slot);  /* Enter / A, or a double click */
        }
    }
    const bool selected = ctl.row == row && ctl.slot == slot;
    const bool listening = g.capture != CAPTURE_NONE && g.capture_button == row && ctl.slot == slot;
    const bool held = ctl_held(row, slot);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 b(a.x + w, a.y + h);
    dl->AddRectFilled(a, b, col(held ? k_ce_held_cell : k_ce_face));
    dl->AddRect(a, b, col(selected || listening ? k_accent : (hover ? k_text_muted : k_ce_edge)));
    if (listening) {
        const float i = roundf(2.0f * u);
        dl->AddRect(ImVec2(a.x + i, a.y + i), ImVec2(b.x - i, b.y - i), col(k_accent));
    }
    char text[64];
    ImU32 ink = col(held ? k_ce_on_held : k_text);
    if (listening) {
        const int left = 10 - (int)((SDL_GetTicks() - ctl.listen_ms) / 1000);
        snprintf(text, sizeof text, "%s %ds", ctl.armed ? "press..." : "release...", left < 0 ? 0 : left);
        ink = col(k_accent);
    } else if (ctl.tab == 0) {
        const SDL_Scancode sc = ctl.keys[row];
        snprintf(text, sizeof text, "%s", sc == SDL_SCANCODE_UNKNOWN ? "Unbound" : key_name(sc));
        if (sc == SDL_SCANCODE_UNKNOWN) {
            ink = col(k_ce_faint);
        }
    } else {
        const pad_input in = *ctl_pad_slot(ctl.player, row, slot);
        snprintf(text, sizeof text, "%s", pad_input_label(in));
        if (in == PAD_NONE) {
            ink = col(k_ce_faint);
        }
    }
    text_fit(dl, ImVec2(a.x + roundf(8.0f * u), a.y + roundf((h - g_pf) * 0.5f)), ink, text, w - roundf(16.0f * u));
}

/* The table: the column heads, then each group's heading and rows. */
void ctl_table(float w) {
    const float u = pu();
    const float row_h = roundf(24.0f * u);
    const float name_w = roundf(96.0f * u) < w * 0.3f ? roundf(96.0f * u) : roundf(w * 0.3f);
    const float gap = roundf(6.0f * u);
    const int slots = ctl.tab == 0 ? 1 : 2;
    const float cell_w = floorf((w - name_w - gap * (float)slots) / (float)slots);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    {
        const ImVec2 a = ImGui::GetCursorScreenPos();
        const float hh = roundf(22.0f * u);
        dl->AddRectFilled(a, ImVec2(a.x + w, a.y + hh), col(k_ce_raised));
        ImGui::PushFont(nullptr, roundf(g_pf * 0.85f));
        const float ty = a.y + roundf((hh - ImGui::GetFontSize()) * 0.5f);
        dl->AddText(ImVec2(a.x + roundf(8.0f * u), ty), col(k_ce_faint), "SNES BUTTON");
        if (ctl.tab == 0) {
            dl->AddText(ImVec2(a.x + name_w + gap + roundf(8.0f * u), ty), col(k_ce_faint), "KEYBOARD KEY");
        } else {
            dl->AddText(ImVec2(a.x + name_w + gap + roundf(8.0f * u), ty), col(k_ce_faint), "BINDING");
            dl->AddText(ImVec2(a.x + name_w + gap * 2.0f + cell_w + roundf(8.0f * u), ty), col(k_ce_faint), "ALTERNATE");
        }
        ImGui::PopFont();
        ImGui::Dummy(ImVec2(w, hh));
    }
    for (const CtlGroup& grp : k_ctl_groups) {
        const ImVec2 a = ImGui::GetCursorScreenPos();
        const float gh = roundf(20.0f * u);
        ImGui::PushFont(nullptr, roundf(g_pf * 0.85f));
        const float tw = ImGui::CalcTextSize(grp.name).x;
        dl->AddText(ImVec2(a.x + roundf(8.0f * u), a.y + roundf((gh - ImGui::GetFontSize()) * 0.5f)), col(k_ce_faint),
                    grp.name);
        ImGui::PopFont();
        dl->AddRectFilled(ImVec2(a.x + roundf(16.0f * u) + tw, roundf(a.y + gh * 0.5f)), ImVec2(a.x + w, roundf(a.y + gh * 0.5f) + 1.0f),
                          col(k_ce_edge));
        ImGui::Dummy(ImVec2(w, gh));
        for (int r = grp.first; r < grp.first + grp.count; ++r) {
            const ImVec2 ra = ImGui::GetCursorScreenPos();
            const bool sel = ctl.row == r;
            const bool over = ImGui::IsMouseHoveringRect(ra, ImVec2(ra.x + w, ra.y + row_h));
            if (sel) {
                dl->AddRectFilled(ra, ImVec2(ra.x + w, ra.y + row_h), col(k_ce_hot));
                dl->AddRectFilled(ra, ImVec2(ra.x + roundf(3.0f * u), ra.y + row_h), col(k_accent));
            } else if (over) {
                dl->AddRectFilled(ra, ImVec2(ra.x + w, ra.y + row_h), col(k_ce_raised));
            }
            text_fit(dl, ImVec2(ra.x + roundf(10.0f * u), ra.y + roundf((row_h - g_pf) * 0.5f)),
                     col(ctl_row_held(r) ? k_ce_good : k_text), k_button_label[r], name_w - roundf(12.0f * u));
            const float cy = ra.y + roundf(2.0f * u);
            for (int s = 0; s < slots; ++s) {
                ImGui::SetCursorScreenPos(ImVec2(ra.x + name_w + gap + (cell_w + gap) * (float)s, cy));
                ctl_cell(r, s, cell_w, row_h - roundf(4.0f * u));
            }
            ImGui::SetCursorScreenPos(ImVec2(ra.x, ra.y + row_h));
            ImGui::Dummy(ImVec2(w, 0.0f));
        }
    }
}

/* The port's own keys, which no binding can take. */
const char* const k_fixed_keys = "F1 menus   F10 menu bar   Alt+Enter fullscreen   F5 / F9 save and load a state   "
                                 "F6 / F7 its slot   F12 mark a moment   Esc close   Guide, or Back + Start: the menus";

void ctl_fixed_keys() {
    ImGui::PushFont(nullptr, roundf(g_pf * 0.85f));
    ImGui::PushStyleColor(ImGuiCol_Text, k_ce_faint);
    ImGui::TextUnformatted("FIXED KEYS (not bindable)");
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextWrapped("%s", k_fixed_keys);
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
    ImGui::PopFont();
}

/* The editor's head under the dialog's title: the tabs, the player switch; on the controller tab
   the controller row. */
void ctl_head() {
    const float u = pu();
    if (!ctl.taken) {
        ctl_take();
    }
    ctl_listen_tick();
    if (ctl.player != 0) {
        ctl.tab = 1;  /* the keyboard plays as player 1 only */
    }
    const float tab_h = roundf(28.0f * u);
    const ImVec2 a = ImGui::GetCursorScreenPos();
    const float w = ImGui::GetContentRegionAvail().x;
    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(a.x, a.y + tab_h - 1.0f), ImVec2(a.x + w, a.y + tab_h),
                                              col(k_ce_edge));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
    if (ctl_tab("Keyboard", ctl.tab == 0, ctl.player == 0, tab_h) && g.capture == CAPTURE_NONE) {
        ctl.tab = 0;
        ctl.slot = 0;
    }
    ImGui::SameLine();
    if (ctl_tab("Controller", ctl.tab == 1, true, tab_h) && g.capture == CAPTURE_NONE) {
        ctl.tab = 1;
    }
    const float tabs_end = ImGui::GetItemRectMax().x;
    /* Player 1 | 2 | 3 | 4 at the right of the tabs, or on a line of its own when there is no room;
       "P1" ... when even that is too narrow for "Player 1" */
    const int n = SETTINGS_PLAYERS;
    float seg_w = roundf(78.0f * u);
    const float seg_h = roundf(22.0f * u);
    float sx = a.x + w - seg_w * (float)n;
    float sy = a.y + roundf((tab_h - seg_h) * 0.5f);
    float extra = 0.0f;
    /* short of room: narrower segments beside the tabs while "Player 4" still fits with a margin */
    const float beside_w = floorf((a.x + w - tabs_end - roundf(8.0f * u)) / (float)n);
    if (sx < tabs_end + roundf(8.0f * u) && beside_w >= ImGui::CalcTextSize("Player 4").x + roundf(16.0f * u)) {
        seg_w = beside_w;
        sx = a.x + w - seg_w * (float)n;
    }
    if (sx < tabs_end + roundf(8.0f * u)) {
        seg_w = floorf(w / (float)n) < seg_w ? floorf(w / (float)n) : seg_w;
        sx = a.x + w - seg_w * (float)n;
        sy = a.y + tab_h + roundf(4.0f * u);
        extra = seg_h + roundf(4.0f * u);
    }
    const bool short_names = ImGui::CalcTextSize("Player 4").x + roundf(8.0f * u) > seg_w;
    ImGui::SetCursorScreenPos(ImVec2(sx, sy));
    for (int p = 0; p < n; ++p) {
        char label[16];
        snprintf(label, sizeof label, short_names ? "P%d" : "Player %d", p + 1);
        if (p > 0) {
            ImGui::SameLine();
        }
        if (ctl_segment(label, ctl.player == p, seg_w, seg_h) && g.capture == CAPTURE_NONE) {
            ctl.player = p;
            if (p != 0) {
                ctl.tab = 1;
            }
        }
    }
    ImGui::PopStyleVar();
    ImGui::SetCursorScreenPos(ImVec2(a.x, a.y + tab_h + extra + roundf(6.0f * u)));
    const float row_h = roundf(28.0f * u);
    if (ctl.tab == 1) {
        ctl_controller_row(row_h);
    } else {
        const ImVec2 b = ImGui::GetCursorScreenPos();
        text_fit(ImGui::GetWindowDrawList(), ImVec2(b.x, b.y + roundf((row_h - g_pf) * 0.5f)), col(k_text_muted),
                 "Keyboard bindings always play as player 1.", w);
        ImGui::Dummy(ImVec2(w, row_h));
    }
}

/* The page: the pad's picture beside the table (a wide box), above it (a narrow, tall one), or
   left out (a small one); the selected binding's line with Clear and Rebind; the status. */
void ctl_page() {
    const float u = pu();
    const float w = ImGui::GetContentRegionAvail().x;
    const float h = ImGui::GetContentRegionAvail().y;
    const float line_h = roundf(26.0f * u);
    const float status_h = roundf(20.0f * u);
    float list_h = h - line_h - status_h - roundf(6.0f * u);
    if (list_h < roundf(150.0f * u)) {
        list_h = roundf(150.0f * u);  /* a small window: the dialog's page scrolls instead */
    }
    const bool side = w >= roundf(560.0f * u);
    const bool above = !side && list_h >= roundf(180.0f * u);
    if (side) {
        float pw = roundf(w * 0.4f);
        pw = pw > roundf(360.0f * u) ? roundf(360.0f * u) : pw;
        ImGui::BeginChild("##ctl_left", ImVec2(pw, list_h), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar);
        const ImVec2 a = ImGui::GetCursorScreenPos();
        ImGui::GetWindowDrawList()->AddText(a, col(k_text_muted), "SNES pad");
        ImGui::Dummy(ImVec2(pw, g_pf + roundf(4.0f * u)));
        /* the picture as wide as the column, or smaller so the fixed keys fit under it */
        ImGui::PushFont(nullptr, roundf(g_pf * 0.85f));
        /* the heading, the wrapped keys (narrower than the column, as TextWrapped wraps), a line spare */
        const float keys_h = ImGui::GetTextLineHeightWithSpacing() * 2.0f
                             + ImGui::CalcTextSize(k_fixed_keys, nullptr, false, pw - roundf(16.0f * u)).y;
        ImGui::PopFont();
        float pic_w = pw;
        const float room = list_h - (g_pf + roundf(4.0f * u)) - roundf(10.0f * u) - keys_h;
        if (pic_w * 0.44f > room) {
            pic_w = room > 0.0f ? floorf(room / 0.44f) : 0.0f;
        }
        if (pic_w > 0.0f) {
            ctl_pad_picture(ImGui::GetCursorScreenPos(), ImVec2(pic_w, roundf(pic_w * 0.44f)));
        }
        ImGui::Dummy(ImVec2(pw, roundf(10.0f * u)));
        ctl_fixed_keys();
        ImGui::EndChild();
        ImGui::SameLine(0.0f, roundf(16.0f * u));
    }
    ImGui::BeginChild("##ctl_list", ImVec2(0.0f, list_h), ImGuiChildFlags_NavFlattened);
    const float tw = ImGui::GetContentRegionAvail().x;
    if (above) {
        float pw = tw < roundf(300.0f * u) ? tw : roundf(300.0f * u);
        const float most = floorf(list_h * 0.3f / 0.44f);  /* at most a third of the list's height */
        pw = pw > most ? most : pw;
        ctl_pad_picture(ImVec2(ImGui::GetCursorScreenPos().x + roundf((tw - pw) * 0.5f), ImGui::GetCursorScreenPos().y),
                        ImVec2(pw, roundf(pw * 0.44f)));
        ImGui::Dummy(ImVec2(tw, roundf(6.0f * u)));
    }
    ctl_table(tw);
    if (!side) {
        ImGui::Dummy(ImVec2(tw, roundf(8.0f * u)));
        ctl_fixed_keys();
    }
    ImGui::EndChild();
    /* the selected binding, Clear and Rebind */
    {
        const ImVec2 a = ImGui::GetCursorScreenPos();
        const char* group = "";
        for (const CtlGroup& grp : k_ctl_groups) {
            if (ctl.row >= grp.first && ctl.row < grp.first + grp.count) {
                group = grp.name;
            }
        }
        char what[64];
        if (ctl.tab == 0) {
            snprintf(what, sizeof what, "%s", ctl.keys[ctl.row] == SDL_SCANCODE_UNKNOWN ? "Unbound" : key_name(ctl.keys[ctl.row]));
        } else {
            snprintf(what, sizeof what, "%s", pad_input_label(*ctl_pad_slot(ctl.player, ctl.row, ctl.slot)));
        }
        char line[160];
        if (ctl.tab == 0) {
            snprintf(line, sizeof line, "%s / %s: %s", group, k_button_label[ctl.row], what);
        } else {
            snprintf(line, sizeof line, "%s / %s (%s): %s", group, k_button_label[ctl.row], k_slot_name[ctl.slot], what);
        }
        const char* rebind = g.capture != CAPTURE_NONE ? "Stop" : "Rebind";
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(roundf(12.0f * u), roundf(3.0f * u)));
        const float bw1 = ImGui::CalcTextSize("Clear").x + roundf(24.0f * u);
        const float bw2 = ImGui::CalcTextSize("Rebind").x + roundf(24.0f * u);
        const float bh = ImGui::GetFrameHeight();
        text_fit(ImGui::GetWindowDrawList(), ImVec2(a.x, a.y + roundf((line_h - g_pf) * 0.5f)), col(k_text), line,
                 w - bw1 - bw2 - roundf(20.0f * u));
        ImGui::SetCursorScreenPos(ImVec2(a.x + w - bw1 - bw2 - roundf(6.0f * u), a.y + roundf((line_h - bh) * 0.5f)));
        if (choice("Clear", false, ImVec2(bw1, 0.0f)) && g.capture == CAPTURE_NONE) {
            ctl_clear();
        }
        ImGui::SameLine(0.0f, roundf(6.0f * u));
        if (choice(rebind, g.capture != CAPTURE_NONE, ImVec2(bw2, 0.0f))) {
            if (g.capture != CAPTURE_NONE) {
                ctl_cancel("Binding unchanged.");
            } else {
                ctl_listen(ctl.row, ctl.slot);
            }
        }
        ImGui::PopStyleVar();
        ImGui::SetCursorScreenPos(ImVec2(a.x, a.y + line_h));
    }
    /* the countdown while listening, or the last message */
    {
        const ImVec2 a = ImGui::GetCursorScreenPos();
        char text[200];
        ImVec4 c = ctl.status_warn ? k_ce_warn : k_text_muted;
        if (g.capture != CAPTURE_NONE) {
            const int left = 10 - (int)((SDL_GetTicks() - ctl.listen_ms) / 1000);
            if (!ctl.armed) {
                snprintf(text, sizeof text, "Release everything you are holding, then press the input you want.");
            } else {
                snprintf(text, sizeof text, "Listening for %s%s%s - %d seconds left. Esc cancels.",
                         k_button_label[ctl.row], ctl.tab == 1 ? (ctl.slot == 0 ? " (main)" : " (alternate)") : "",
                         "", left < 0 ? 0 : left);
            }
            if (ctl.status_warn) {
                snprintf(text, sizeof text, "%s", ctl.status);
            } else {
                c = k_accent;
            }
        } else {
            snprintf(text, sizeof text, "%s", ctl.status);
        }
        text_fit(ImGui::GetWindowDrawList(), ImVec2(a.x, a.y + roundf(3.0f * u)), col(c), text, w);
        ImGui::Dummy(ImVec2(w, status_h));
    }
}

/* The footer's lines: one, or two in a narrow box (Restore defaults above the rest). */
int ctl_footer_lines(float w) {
    const ImGuiStyle& st = ImGui::GetStyle();
    const float need = ImGui::CalcTextSize("CancelApplyOKDefaults").x + st.FramePadding.x * 8.0f
                       + roundf(18.0f * pu()) + roundf(8.0f * pu()) * 3.0f;
    return w >= need ? 1 : 2;
}

/* The footer: Restore defaults at the left; Cancel, Apply, OK at the right. */
void ctl_footer() {
    const float u = pu();
    const ImGuiStyle& st = ImGui::GetStyle();
    const float w = ImGui::GetContentRegionAvail().x;
    const float gap = roundf(8.0f * u);
    const float cw = ImGui::CalcTextSize("Cancel").x + st.FramePadding.x * 2.0f;
    const float aw = ImGui::CalcTextSize("Apply").x + st.FramePadding.x * 2.0f;
    const float ow = ImGui::CalcTextSize("OK").x + st.FramePadding.x * 2.0f + roundf(18.0f * u);
    const bool two = ctl_footer_lines(w) == 2;
    const char* restore = two || w > cw + aw + ow + gap * 3.0f + ImGui::CalcTextSize("Restore defaults").x
                                         + st.FramePadding.x * 2.0f
                              ? "Restore defaults"
                              : "Defaults";
    const float x0 = ImGui::GetCursorPosX();
    if (choice(restore, false) && g.capture == CAPTURE_NONE) {
        ctl.modal = CTL_DEFAULTS;
        ctl.modal_focus = true;
    }
    if (!two) {
        ImGui::SameLine();
    }
    ImGui::SetCursorPosX(x0 + w - ow - aw - cw - gap * 2.0f);
    if (choice("Cancel", false, ImVec2(cw, 0.0f))) {
        ctl_request_close();
    }
    ImGui::SameLine(0.0f, gap);
    const bool dirty = ctl_dirty();
    ImGui::BeginDisabled(!dirty);
    ImGui::PushStyleColor(ImGuiCol_Border, dirty ? k_accent : k_drop_edge);
    if (choice("Apply", false, ImVec2(aw, 0.0f))) {
        ctl_apply();
    }
    ImGui::PopStyleColor();
    ImGui::EndDisabled();
    ImGui::SameLine(0.0f, gap);
    if (choice("OK", true, ImVec2(ow, 0.0f))) {
        ctl_apply();
        ctl_close();
    }
}

/* The editor's own dialogs, over it: a conflict, Restore defaults, closing with unsaved changes. */
void ctl_modal() {
    if (ctl.modal == CTL_NONE) {
        return;
    }
    const ImGuiIO& io = ImGui::GetIO();
    const float u = pu();
    char body[256];
    const char* title = "";
    const char* buttons[3] = {};
    int count = 2;
    switch (ctl.modal) {
        case CTL_CONFLICT: {
            title = "Input already in use";
            const char* input = ctl.tab == 0 ? key_name((SDL_Scancode)ctl.input) : pad_input_label(ctl.input);
            if (ctl.tab == 0) {
                snprintf(body, sizeof body, "%s is already bound to %s. Move it to %s instead?", input,
                         k_button_label[ctl.from_row], k_button_label[ctl.to_row]);
            } else {
                snprintf(body, sizeof body, "%s is already bound to %s (%s). Move it to %s (%s) instead?", input,
                         k_button_label[ctl.from_row], k_slot_name[ctl.from_slot], k_button_label[ctl.to_row],
                         k_slot_name[ctl.to_slot]);
            }
            buttons[0] = "Cancel";
            buttons[1] = "Move binding";
            break;
        }
        case CTL_DEFAULTS:
            title = "Restore defaults";
            if (ctl.tab == 0) {
                snprintf(body, sizeof body, "Restore the default keyboard bindings? The controllers are not touched.");
            } else {
                snprintf(body, sizeof body,
                         "Restore player %d's default controller bindings? The other player and the keyboard are not "
                         "touched.",
                         ctl.player + 1);
            }
            buttons[0] = "Cancel";
            buttons[1] = "Restore";
            break;
        default:
            title = "Unsaved changes";
            snprintf(body, sizeof body, "Save your new bindings before closing?");
            buttons[0] = "Keep editing";
            buttons[1] = "Discard";
            buttons[2] = "Apply";
            count = 3;
            break;
    }
    float w = roundf(460.0f * u);
    w = w > io.DisplaySize.x - roundf(40.0f * u) ? io.DisplaySize.x - roundf(40.0f * u) : w;
    ImGui::SetNextWindowPos(ImVec2(roundf(io.DisplaySize.x * 0.5f), roundf(io.DisplaySize.y * 0.5f)), ImGuiCond_Always,
                            ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(w, 0.0f), ImGuiCond_Always);
    if (ctl.modal_focus) {
        ImGui::SetNextWindowFocus();
        ctl.modal_focus = false;
    }
    ImGui::PushStyleColor(ImGuiCol_WindowBg, k_drop);
    ImGui::PushStyleColor(ImGuiCol_Border, k_accent);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, roundf(u) < 1.0f ? 1.0f : roundf(u));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    int chosen = -1;
    if (ImGui::Begin("##ctl_modal", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings
                         | ImGuiWindowFlags_AlwaysAutoResize)) {
        const ImVec2 a = ImGui::GetCursorScreenPos();
        const float th = roundf(30.0f * u);
        const float pad = roundf(16.0f * u);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(a, ImVec2(a.x + w, a.y + th), col(k_ce_raised));
        dl->AddText(ImVec2(a.x + pad, a.y + roundf((th - g_pf) * 0.5f)), col(k_title), title);
        ImGui::Dummy(ImVec2(w, th + roundf(12.0f * u)));
        ImGui::SetCursorPosX(pad);
        ImGui::PushTextWrapPos(w - pad);
        ImGui::TextUnformatted(body);
        ImGui::PopTextWrapPos();
        ImGui::Dummy(ImVec2(w, roundf(14.0f * u)));
        /* the buttons at the right: the last one acts; Keep editing alone at the left */
        float bw[3];
        float total = 0.0f;
        for (int i = 0; i < count; ++i) {
            bw[i] = ImGui::CalcTextSize(buttons[i]).x + roundf(28.0f * u);
            total += bw[i] + roundf(8.0f * u);
        }
        const float y = ImGui::GetCursorPosY();
        float x = w - pad - total + roundf(8.0f * u);
        const bool stacked = total - roundf(8.0f * u) > w - 2.0f * pad;  /* a narrow window: one a line */
        for (int i = 0; i < count; ++i) {
            if (stacked) {
                bw[i] = w - 2.0f * pad;
                ImGui::SetCursorPos(ImVec2(pad, y + (float)i * (ImGui::GetFrameHeight() + roundf(6.0f * u))));
            } else if (count == 3 && i == 0) {
                ImGui::SetCursorPos(ImVec2(pad, y));
            } else {
                ImGui::SetCursorPos(ImVec2(x, y));
            }
            if (choice(buttons[i], i == count - 1, ImVec2(bw[i], 0.0f))) {
                chosen = i;
            }
            if (!(count == 3 && i == 0)) {
                x += bw[i] + roundf(8.0f * u);
            } else {
                x += bw[i] + roundf(8.0f * u);
            }
            if (i == count - 1) {
                ImGui::SetItemDefaultFocus();
            }
        }
        ImGui::Dummy(ImVec2(w, roundf(14.0f * u)));
    }
    ImGui::End();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);
    if (chosen < 0) {
        return;
    }
    const int modal = ctl.modal;
    ctl.modal = CTL_NONE;
    if (modal == CTL_CONFLICT && chosen == 1) {
        if (ctl.tab == 0) {
            ctl.keys[ctl.from_row] = SDL_SCANCODE_UNKNOWN;
            ctl.keys[ctl.to_row] = (SDL_Scancode)ctl.input;
        } else {
            *ctl_pad_slot(ctl.player, ctl.from_row, ctl.from_slot) = PAD_NONE;
            *ctl_pad_slot(ctl.player, ctl.to_row, ctl.to_slot) = ctl.input;
        }
        ctl_say(false, "Binding moved. Apply to save.");
    } else if (modal == CTL_CONFLICT) {
        ctl_say(false, "Binding unchanged.");
    } else if (modal == CTL_DEFAULTS && chosen == 1) {
        ctl_defaults();
    } else if (modal == CTL_CLOSE && chosen == 1) {
        ctl_close();  /* Discard */
    } else if (modal == CTL_CLOSE && chosen == 2) {
        ctl_apply();
        ctl_close();
    }
}

/* Captures (--menu-capture): the editor's states, set without a keyboard or a controller. */
void ctl_capture_state(int state) {
    ctl_take();
    ctl.player = state == 6 ? 2 : (state == 7 ? 3 : 0);  /* 6, 7: players 3 and 4 */
    ctl.tab = state == 1 ? 0 : 1;
    ctl.row = 5;
    ctl.slot = 0;
    switch (state) {
        case 2:  /* listening */
            ctl_listen(4, 1);
            ctl.armed = true;
            break;
        case 3:  /* a conflict: the B button's input offered to A's alternate */
            ctl.row = 4;
            ctl.slot = 1;
            ctl_offer(ctl.pad[0][5]);
            break;
        case 4:  /* closing with a change not applied */
            ctl.alt[0][8] = PAD_LEFT_TRIGGER;
            ctl.modal = CTL_CLOSE;
            break;
        case 5:
            ctl.modal = CTL_DEFAULTS;
            break;
        default:
            break;
    }
}

void dialog_records() {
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
         "for each pacing (Race > Race pacing and the split race).");
}

void dialog_about() {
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

const char* dialog_title(int d) {
    switch (d) {
        case DIALOG_CONTROLS: return "Keyboard and controllers";
        case DIALOG_RECORDS: return "Track records";
        default: return "About";
    }
}

/* The dialog shown: a framed box centred over the dimmed area below the bar. */
void draw_dialog(float top) {
    static int shown_before = DIALOG_NONE;
    if (g.dialog == DIALOG_CONTROLS && shown_before != DIALOG_CONTROLS) {
        ctl.taken = false;  /* opened now: a fresh copy of the settings */
    }
    shown_before = g.dialog;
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
    float w = roundf((g.dialog == DIALOG_CONTROLS ? 760.0f : 480.0f) * u);
    float h = roundf(31.0f * f);
    w = w > io.DisplaySize.x - margin * 2.0f ? io.DisplaySize.x - margin * 2.0f : w;
    h = h > area_h - margin * 2.0f ? area_h - margin * 2.0f : h;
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
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove
                                   | ImGuiWindowFlags_NoSavedSettings;
    const ImGuiWindowFlags behind = g.dialog == DIALOG_CONTROLS && ctl.modal != CTL_NONE
                                        ? ImGuiWindowFlags_NoBringToFrontOnFocus
                                        : ImGuiWindowFlags_None;  /* a click on it leaves the confirm box in front */
    if (ImGui::Begin("##tg3000_dialog", nullptr, flags | behind)) {
        const ImGuiStyle& st = ImGui::GetStyle();
        ImDrawList* wdl = ImGui::GetWindowDrawList();
        const ImVec2 wp = ImGui::GetWindowPos();
        /* the title line: the name in gold, the game's state at the right */
        {
            const ImVec2 a = ImGui::GetCursorScreenPos();
            const bool controls = g.dialog == DIALOG_CONTROLS;
            const bool unsaved = controls && ctl.taken && ctl_dirty();
            const char* sub = controls ? (unsaved ? "Unsaved changes" : "") : (g.paused ? "Game paused" : "Game running");
            const float sw = ImGui::CalcTextSize(sub).x;
            const float right = wp.x + w - st.WindowPadding.x;
            wdl->AddText(ImVec2(right - sw, a.y), col(unsaved ? k_ce_warn : (g.paused ? k_title : k_text_muted)), sub);
            text_fit(wdl, a, col(k_title), dialog_title(g.dialog), right - sw - roundf(16.0f * u) - a.x);
            ImGui::Dummy(ImVec2(0.0f, f + roundf(5.0f * u)));
        }
        const bool modal = g.dialog == DIALOG_CONTROLS && ctl.modal != CTL_NONE;
        ImGui::BeginDisabled(modal);  /* the editor's own dialog has the keys and the mouse */
        const float footer_h = ImGui::GetFrameHeight() * (g.dialog == DIALOG_CONTROLS
                                                              ? (float)ctl_footer_lines(ImGui::GetContentRegionAvail().x)
                                                              : 1.0f)
                               + roundf(8.0f * u);
        const float body_h = ImGui::GetContentRegionAvail().y - footer_h;
        /* flattened: the arrows and the d-pad go from cell to cell */
        ImGui::BeginChild("##page", ImVec2(0.0f, body_h), ImGuiChildFlags_NavFlattened,
                          0);
        switch (g.dialog) {
            case DIALOG_CONTROLS:
                ctl_head();  /* inside the page: a small window scrolls the whole editor */
                ctl_page();
                break;
            case DIALOG_RECORDS: dialog_records(); break;
            default: dialog_about(); break;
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

        /* the footer: the keys in grey (as many as fit), or the last save; Close in blue (the
           controls editor: its own buttons) */
        ImGui::Dummy(ImVec2(0.0f, roundf(5.0f * u)));
        if (g.dialog == DIALOG_CONTROLS) {
            ctl_footer();
            ImGui::EndDisabled();
            if (modal) {
                wdl->AddRectFilled(wp, ImVec2(wp.x + w, wp.y + h), IM_COL32(0, 0, 0, 100));
            }
        } else {
        ImGui::EndDisabled();
        const char* close_label = "Close";
        const float cw = ImGui::CalcTextSize(close_label).x + st.FramePadding.x * 2.0f;
        const float room = ImGui::GetContentRegionAvail().x - cw - st.ItemSpacing.x;
        static const char* const k_hints[] = {"Arrows / d-pad move   Enter / A choose   Esc close", "Esc close"};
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
            g.dialog = DIALOG_NONE;
        }
        }
    }
    ImGui::End();
    if (g.dialog == DIALOG_CONTROLS) {
        ctl_modal();  /* over the editor, in the same font */
    }
    ImGui::PopStyleVar(10);
    ImGui::PopStyleColor(2);
    ImGui::PopFont();
    if (g.dialog == DIALOG_NONE) {
        end_capture();
    }
}

/* F1, the controller's Guide, or Back + Start: the bar's first dropdown opens with the keyboard
   and the controller on it (the bar drawn over the picture for it while hidden); again, or with
   a dropdown or a dialog open, everything closes. */
void toggle_menus() {
    if (g.dialog == DIALOG_CONTROLS) {
        ctl_request_close();  /* asks first when there are unsaved changes */
        return;
    }
    if (g.popup_open || g.dialog != DIALOG_NONE || g_force_menu >= 0) {
        g_close_menus = true;
        g_force_menu = -1;
        close_dialog();
        return;
    }
    g_force_menu = 0;
    g.peek = !g.bar;
    g.peek_age = 0;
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
    /* every connected controller works the menu, not only the first (player 1 may use another) */
    ImGui_ImplSDL3_SetGamepadMode(ImGui_ImplSDL3_GamepadMode_AutoAll, nullptr, 0);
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
            toggle_menus();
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
    /* the controller opens the menus too: Guide alone, or Back (Select) and Start together */
    if (e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && g.capture == CAPTURE_NONE) {
        const Uint8 b = e->gbutton.button;
        SDL_Gamepad* pad = SDL_GetGamepadFromID(e->gbutton.which);
        const bool chord = pad != nullptr
                           && ((b == SDL_GAMEPAD_BUTTON_BACK && SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_START))
                               || (b == SDL_GAMEPAD_BUTTON_START && SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_BACK)));
        if (b == SDL_GAMEPAD_BUTTON_GUIDE || chord) {
            toggle_menus();
            return true;
        }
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
            } else if (g.dialog == DIALOG_CONTROLS) {
                ctl_request_close();
            } else if (g.dialog != DIALOG_NONE) {
                close_dialog();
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
    if (g.want_state != SAVESTATE_NONE) {
        if (g.want_state == SAVESTATE_SAVE) {  /* taken at the next save point, as F5 / F9 */
            savestate_ask_save(g.want_state_slot);
        } else if (g.want_state == SAVESTATE_RESET) {
            savestate_ask_reset();
            note("reset");
        } else {
            savestate_ask_load(g.want_state_slot);
        }
        g.want_state = SAVESTATE_NONE;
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
        memcpy(now->keys, g.edit.keys, sizeof now->keys);
        memcpy(now->pad, g.edit.pad, sizeof now->pad);
        memcpy(now->pad_alt, g.edit.pad_alt, sizeof now->pad_alt);
        memcpy(now->controller, g.edit.controller, sizeof now->controller);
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
    const bool engaged = g.popup_open || g.dialog != DIALOG_NONE || g.paused || g.capture != CAPTURE_NONE;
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
const char* g_capture_keys = nullptr;  /* then these keys, one a refresh: D U L R Enter(E) Esc(X) */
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

/* The captures' steps after the bar: each dropdown, each of its sub-menus (opened by path), then
   each dialog; `downs` moves the cursor down first (the row it stands on shows lit). */
struct CaptureStep {
    int menu;              /* the bar's menu, or -1 for a dialog */
    const char* path[2];   /* the sub-menus to open in it */
    int dialog;            /* DIALOG_* when menu is -1 */
    int downs;
    int editor;            /* the controls editor's state (ctl_capture_state), or -1 */
    const char* name;
    const char* keys = nullptr;  /* keys given after it opens (g_capture_keys) */
    bool peek = false;           /* opened as F1 does with the bar hidden */
};
const CaptureStep k_capture_steps[] = {
    {0, {}, 0, 0, -1, "menu_game"},
    {0, {"Current slot"}, 0, 0, -1, "menu_game_slot"},
    {0, {"Load from slot"}, 0, 0, -1, "menu_game_load"},
    {1, {}, 0, 0, -1, "menu_video"},
    {1, {"Window scale"}, 0, 0, -1, "menu_video_scale"},
    {1, {"Picture filter"}, 0, 0, -1, "menu_video_filter"},
    {1, {"Internal resolution"}, 0, 0, -1, "menu_video_internal"},
    {1, {"Renderer"}, 0, 0, -1, "menu_video_renderer"},
    {2, {}, 0, 0, -1, "menu_sound"},
    {2, {"Music"}, 0, 0, -1, "menu_sound_music"},
    {2, {"Sound effects"}, 0, 0, -1, "menu_sound_effects"},
    {3, {}, 0, 2, -1, "menu_race"},
    {3, {"Speed units"}, 0, 0, -1, "menu_race_units"},
    {3, {"Race pacing"}, 0, 0, -1, "menu_race_pacing"},
    {4, {}, 0, 0, -1, "menu_extras"},
    {4, {"Secret bonuses"}, 0, 0, -1, "menu_extras_bonuses"},
    {4, {"Codes"}, 0, 0, -1, "menu_extras_codes"},
    {4, {"Passwords"}, 0, 0, -1, "menu_extras_passwords"},
    {4, {"Cheats"}, 0, 0, -1, "menu_extras_cheats"},
    {5, {}, 0, 0, -1, "menu_controls"},
    {6, {}, 0, 0, -1, "menu_help"},
    {-1, {}, DIALOG_CONTROLS, 0, 0, "dialog_controls"},
    {-1, {}, DIALOG_CONTROLS, 0, 1, "dialog_controls_keyboard"},
    {-1, {}, DIALOG_CONTROLS, 0, 2, "dialog_controls_listening"},
    {-1, {}, DIALOG_CONTROLS, 0, 3, "dialog_controls_conflict"},
    {-1, {}, DIALOG_CONTROLS, 0, 4, "dialog_controls_close"},
    {-1, {}, DIALOG_CONTROLS, 0, 4, "dialog_controls_close_after_click", "M"},
    {-1, {}, DIALOG_CONTROLS, 0, 5, "dialog_controls_defaults"},
    {-1, {}, DIALOG_CONTROLS, 0, 6, "dialog_controls_player3"},
    {-1, {}, DIALOG_CONTROLS, 0, 7, "dialog_controls_player4"},
    /* the keyboard in the dropdowns: into a sub-menu and out, to the next menu, a check that
       keeps its dropdown, Esc a level at a time, an action that closes it all; F1 with the bar
       hidden */
    {1, {}, 0, 0, -1, "nav_video_right_into_sub", "R"},
    {1, {}, 0, 0, -1, "nav_video_right_left_back", "RL"},
    {0, {}, 0, 0, -1, "nav_game_right_next_menu", "R"},
    {4, {"Cheats"}, 0, 0, -1, "nav_cheats_enter_check_stays", "E"},
    {4, {"Cheats"}, 0, 0, -1, "nav_cheats_esc_one_level", "EX"},
    {6, {}, 0, 0, -1, "nav_help_enter_about_closes", "E"},
    {-1, {}, DIALOG_NONE, 0, -1, "nav_f1_bar_hidden", nullptr, true},
    {-1, {}, DIALOG_RECORDS, 0, -1, "dialog_records"},
    {-1, {}, DIALOG_ABOUT, 0, -1, "dialog_about"},
};
const int k_capture_step_count = (int)(sizeof k_capture_steps / sizeof k_capture_steps[0]);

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
        return;
    }
    /* nine refreshes a step: closed and opened at the first (a dropdown measures itself the
       refresh it opens and shows the next, one more for each sub-menu), its keys from the third
       (one a refresh, down then up), saved at the last */
    const int i = (int)((k - 1) / 9);
    const unsigned long step = (k - 1) % 9;
    if (i >= k_capture_step_count) {
        if (i == k_capture_step_count && step == 0) {
            g_close_menus = true;
            close_dialog();
            g.want_pause = 1;
            g_capture_paused = 3;  /* overlay_frame saves it: no refresh runs while paused */
        }
        return;
    }
    const CaptureStep& c = k_capture_steps[i];
    if (step == 0) {
        g_close_menus = true;
        close_dialog();
        g.bar = settings_current()->show_menu;  /* after the hidden-bar step */
        g_capture_keys = nullptr;
        if (c.peek) {
            g.bar = false;  /* this run only: the window keeps its size */
            g_force_menu = 0;
            g.peek = true;
            g.peek_age = 0;
        } else if (c.menu >= 0) {
            g_force_menu = c.menu;
            g_force_path[0] = c.path[0];
            g_force_path[1] = c.path[1];
        } else if (c.dialog != DIALOG_NONE) {
            open_dialog(c.dialog);
        }
    } else if (step == 1) {
        g_capture_downs = c.downs;
    } else if (step == 2) {
        g_capture_keys = c.keys;  /* once the dropdown has the keyboard */
        if (c.menu < 0 && c.editor >= 0) {
            ctl_capture_state(c.editor);
        }
    } else if (step == 8) {
        capture_save(c.name);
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
    /* the menu's look: the save menu's thin blue frame on navy, the text in gold */
    ImVec4 bg = k_frame_bg;
    bg.w = 0.93f * a;
    ImVec4 line = k_frame;
    line.w = a;
    ImVec4 text = k_title;
    text.w = a;
    dl->AddRectFilled(ImVec2(x - pad_x, y - pad_y), ImVec2(x + ts.x + pad_x, y + ts.y + pad_y),
                      ImGui::GetColorU32(bg));
    dl->AddRect(ImVec2(x - pad_x, y - pad_y), ImVec2(x + ts.x + pad_x, y + ts.y + pad_y), ImGui::GetColorU32(line),
                0.0f, 0, 1.0f);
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
    if (!g.ready || (!g.bar && !g.engaged && !g.peek && g.dialog == DIALOG_NONE && g_force_menu < 0 && !toast_live())) {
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
    } else if (g_capture_keys != nullptr && *g_capture_keys != '\0') {  /* captures only: a key a refresh */
        static bool down = false;
        const char c = *g_capture_keys;
        const ImGuiKey key = c == 'D' ? ImGuiKey_DownArrow : c == 'U' ? ImGuiKey_UpArrow : c == 'L' ? ImGuiKey_LeftArrow
                             : c == 'R' ? ImGuiKey_RightArrow : c == 'E' ? ImGuiKey_Enter : ImGuiKey_Escape;
        if (c == 'M') {
            /* a click near the window's left edge, half way down: the dimmed dialog, not the box */
            io.AddMousePosEvent(io.DisplaySize.x * 0.08f, io.DisplaySize.y * 0.55f);
            io.AddMouseButtonEvent(0, !down);
            if (down) {
                io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);  /* then away, so nothing after it is hovered */
                ++g_capture_keys;
            }
            down = !down;
        } else if (c == 'X') {
            /* Esc goes through the menu's own chain, as a player's would: down, then up */
            SDL_Event esc{};
            esc.type = down ? SDL_EVENT_KEY_UP : SDL_EVENT_KEY_DOWN;
            esc.key.key = SDLK_ESCAPE;
            esc.key.scancode = SDL_SCANCODE_ESCAPE;
            esc.key.down = !down;
            esc.key.windowID = SDL_GetWindowID(g.window);
            overlay_event(&esc);
            if (down) {
                ++g_capture_keys;
            }
            down = !down;
        } else {
            io.AddKeyEvent(key, !down);  /* down one refresh, up the next */
            if (down) {
                ++g_capture_keys;
            }
            down = !down;
        }
    }
    ImGui_ImplSDLRenderer3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    if (g_close_menus) {
        if (ImGui::GetCurrentContext()->OpenPopupStack.Size > 0) {
            ImGui::ClosePopupToLevel(0, true);  /* F1 again, or the captures' next step */
        }
        g_close_menus = false;
    }
    const float top = g.bar ? bar_height_for(k) : 0.0f;
    g_force_depth = 0;
    if (!(g.bar || g.peek || g_force_menu >= 0) && g.dialog == DIALOG_NONE
        && ImGui::GetCurrentContext()->OpenPopupStack.Size > 0) {
        ImGui::ClosePopupToLevel(0, true);  /* its bar went (F10, Menu bar): the dropdown goes too */
    }
    if (g.bar || g.peek || g_force_menu >= 0) {
        draw_bar();
    }
    if (g.dialog != DIALOG_NONE) {
        draw_dialog(top);
    }
    draw_toast(top);
    g.popup_open = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
    /* a bar shown only for a dropdown (F1 while hidden) goes again with the dropdown */
    if (g.peek && ++g.peek_age > 3 && !g.popup_open && g_force_menu < 0) {
        g.peek = false;
    }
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
