// SPDX-License-Identifier: GPL-3.0-or-later

/* The in-game menu (overlay.h), drawn with Dear ImGui (MIT, deps/imgui). The only C++ in the
   port; the game and the rest of the port stay C.

   Layout: a menu bar above the game's picture (VIEW, GAME, CONTROLS, HELP; F10 hides and shows
   it, [game] show_menu). The window is taller by the bar's height, and the picture is drawn below
   it (overlay_game_rect), never covered or scaled by it. The bar's dropdowns, and a centred
   settings panel with tabs (F1, or the dropdowns' "... settings" items) over the dimmed picture.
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
   - each change is saved to tg3000.ini and noted in the debug report ("# menu: ... at frame N"). */

#include "overlay.h"

#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>

#include <math.h>
#include <stdarg.h>
#include <stdio.h>

extern "C" {
#include "bonus_helper.h"
#include "port.h"
#include "present_filter.h"
#include "settings.h"
}

#ifndef TG3000_VERSION
#define TG3000_VERSION "unknown"
#endif

/* The font built into the program (CMakeLists.txt, from deps/imgui/fonts/Roboto-Medium.ttf). */
extern const unsigned char tg3000_overlay_font[];
extern const unsigned int tg3000_overlay_font_size;

namespace {

/* ---- the look: Top Gear 3000's own colours (the shop and the HUD: deep navy panels, neon green
   lines and text, yellow for what is chosen) ---- */

ImVec4 rgb(int r, int g, int b, float a = 1.0f) {
    return ImVec4(r / 255.0f, g / 255.0f, b / 255.0f, a);
}

const ImVec4 k_navy_deep = rgb(6, 12, 32);       /* the bar, the deepest panels */
const ImVec4 k_navy = rgb(11, 22, 54);           /* the panel */
const ImVec4 k_navy_light = rgb(20, 38, 88);     /* controls */
const ImVec4 k_navy_hover = rgb(30, 60, 130);    /* a control under the mouse or the cursor */
const ImVec4 k_navy_active = rgb(38, 78, 168);   /* a control being pressed */
const ImVec4 k_green = rgb(64, 255, 128);        /* neon green: titles, lines, checks */
const ImVec4 k_green_dim = rgb(32, 150, 84);     /* borders, separators */
const ImVec4 k_yellow = rgb(255, 214, 48);       /* the chosen item, the navigation cursor */
const ImVec4 k_text = rgb(232, 240, 255);
const ImVec4 k_text_muted = rgb(140, 158, 200);
const ImU32 k_dim = IM_COL32(2, 6, 20, 175);     /* over the game's picture behind the panel */

void apply_colours(ImGuiStyle& st) {
    ImVec4* c = st.Colors;
    c[ImGuiCol_Text] = k_text;
    c[ImGuiCol_TextDisabled] = k_text_muted;
    c[ImGuiCol_WindowBg] = ImVec4(k_navy.x, k_navy.y, k_navy.z, 0.97f);
    c[ImGuiCol_ChildBg] = ImVec4(k_navy_deep.x, k_navy_deep.y, k_navy_deep.z, 0.55f);
    c[ImGuiCol_PopupBg] = ImVec4(k_navy.x, k_navy.y, k_navy.z, 0.98f);
    c[ImGuiCol_MenuBarBg] = k_navy_deep;
    c[ImGuiCol_Border] = ImVec4(k_green_dim.x, k_green_dim.y, k_green_dim.z, 0.70f);
    c[ImGuiCol_BorderShadow] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_FrameBg] = k_navy_light;
    c[ImGuiCol_FrameBgHovered] = k_navy_hover;
    c[ImGuiCol_FrameBgActive] = k_navy_active;
    c[ImGuiCol_TitleBg] = k_navy_deep;
    c[ImGuiCol_TitleBgActive] = k_navy_deep;
    c[ImGuiCol_TitleBgCollapsed] = k_navy_deep;
    c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0.15f);
    c[ImGuiCol_ScrollbarGrab] = k_navy_hover;
    c[ImGuiCol_ScrollbarGrabHovered] = k_green_dim;
    c[ImGuiCol_ScrollbarGrabActive] = k_green;
    c[ImGuiCol_CheckMark] = k_green;
    c[ImGuiCol_SliderGrab] = k_green_dim;
    c[ImGuiCol_SliderGrabActive] = k_green;
    c[ImGuiCol_Button] = k_navy_light;
    c[ImGuiCol_ButtonHovered] = k_navy_hover;
    c[ImGuiCol_ButtonActive] = k_navy_active;
    c[ImGuiCol_Header] = k_navy_light;
    c[ImGuiCol_HeaderHovered] = k_navy_hover;
    c[ImGuiCol_HeaderActive] = k_navy_active;
    c[ImGuiCol_Separator] = ImVec4(k_green_dim.x, k_green_dim.y, k_green_dim.z, 0.60f);
    c[ImGuiCol_SeparatorHovered] = k_green_dim;
    c[ImGuiCol_SeparatorActive] = k_green;
    c[ImGuiCol_ResizeGrip] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ResizeGripHovered] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ResizeGripActive] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_Tab] = k_navy_light;
    c[ImGuiCol_TabHovered] = k_navy_hover;
    c[ImGuiCol_TabSelected] = k_navy_active;
    c[ImGuiCol_TabSelectedOverline] = k_yellow;
    c[ImGuiCol_TabDimmed] = k_navy_light;
    c[ImGuiCol_TabDimmedSelected] = k_navy_active;
    c[ImGuiCol_TabDimmedSelectedOverline] = k_yellow;
    c[ImGuiCol_TableHeaderBg] = k_navy_deep;
    c[ImGuiCol_TableBorderStrong] = ImVec4(k_green_dim.x, k_green_dim.y, k_green_dim.z, 0.55f);
    c[ImGuiCol_TableBorderLight] = ImVec4(k_green_dim.x, k_green_dim.y, k_green_dim.z, 0.25f);
    c[ImGuiCol_TableRowBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_TableRowBgAlt] = ImVec4(1, 1, 1, 0.035f);
    c[ImGuiCol_TextSelectedBg] = ImVec4(k_green.x, k_green.y, k_green.z, 0.30f);
    c[ImGuiCol_NavCursor] = k_yellow;
    c[ImGuiCol_ModalWindowDimBg] = ImVec4(0.01f, 0.02f, 0.08f, 0.68f);
}

/* ---- sizes: everything follows the window, so the menu is crisp at every scale and in
   fullscreen (the font is rasterised at the size used) ---- */

/* The game's whole scale for a window of w x h (as the logical presentation would choose). */
int scale_for(int w, int h) {
    const int k = (w / 256) < (h / 224) ? (w / 256) : (h / 224);
    return k < 1 ? 1 : k;
}

float font_px_for(int k) {
    float f = 10.0f + 3.0f * (float)k;  /* 13 at 1x, 19 at 3x, 22 at 4x, 34 at 8x */
    if (f > 36.0f) {
        f = 36.0f;
    }
    return f;
}

float bar_pad_for(float font) {
    return floorf(font * 0.40f + 0.5f);
}

/* The bar's height for a window of game scale k: the font and the frame padding above and below
   (what ImGui's main menu bar is made of). */
float bar_height_for(int k) {
    const float f = font_px_for(k);
    return f + 2.0f * bar_pad_for(f);
}

void apply_sizes(ImGuiStyle& st, float f) {
    st.FontSizeBase = f;
    st.FontScaleMain = 1.0f;
    st.FontScaleDpi = 1.0f;
    st.WindowPadding = ImVec2(roundf(f * 1.10f), roundf(f * 0.90f));
    st.FramePadding = ImVec2(roundf(f * 0.65f), bar_pad_for(f));
    st.ItemSpacing = ImVec2(roundf(f * 0.60f), roundf(f * 0.50f));
    st.ItemInnerSpacing = ImVec2(roundf(f * 0.45f), roundf(f * 0.35f));
    st.CellPadding = ImVec2(roundf(f * 0.55f), roundf(f * 0.30f));
    st.IndentSpacing = roundf(f * 1.2f);
    st.ScrollbarSize = roundf(f * 0.75f);
    st.GrabMinSize = roundf(f * 0.75f);
    st.WindowRounding = roundf(f * 0.65f);
    st.ChildRounding = roundf(f * 0.40f);
    st.FrameRounding = roundf(f * 0.32f);
    st.PopupRounding = roundf(f * 0.40f);
    st.ScrollbarRounding = roundf(f * 0.40f);
    st.GrabRounding = roundf(f * 0.32f);
    st.TabRounding = roundf(f * 0.32f);
    st.WindowBorderSize = 1.0f;
    st.ChildBorderSize = 1.0f;
    st.PopupBorderSize = 1.0f;
    st.FrameBorderSize = 0.0f;
    st.TabBorderSize = 0.0f;
    st.TabBarOverlineSize = f >= 20.0f ? 3.0f : 2.0f;
    st.SeparatorTextBorderSize = f >= 20.0f ? 2.0f : 1.0f;
    st.DisplaySafeAreaPadding = ImVec2(0.0f, 0.0f);
    st.WindowMinSize = ImVec2(f * 4.0f, f * 4.0f);
}

/* ---- state ---- */

/* The SNES buttons' names as the menu shows them (settings_buttons' order). */
const char* const k_button_label[SETTINGS_BUTTONS] = {
    "Up", "Down", "Left", "Right", "A", "B", "X", "Y", "L", "R", "Start", "Select",
};

enum Capture { CAPTURE_NONE, CAPTURE_KEY, CAPTURE_PAD };
enum Tab { TAB_VIDEO, TAB_GAME, TAB_CONTROLS, TAB_BONUS, TAB_ABOUT, TAB_COUNT };
const char* const k_tab_label[TAB_COUNT] = {"Video", "Game", "Controls", "Bonus", "About"};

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
        if (sc == SDL_SCANCODE_F10 || sc == SDL_SCANCODE_F12 || sc == SDL_SCANCODE_F1) {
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

/* A button that shows a choice: the chosen one in the game's yellow, with dark text. */
bool choice(const char* label, bool chosen, ImVec2 size = ImVec2(0.0f, 0.0f)) {
    if (chosen) {
        ImGui::PushStyleColor(ImGuiCol_Button, k_yellow);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, rgb(255, 228, 110));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, rgb(230, 190, 30));
        ImGui::PushStyleColor(ImGuiCol_Text, k_navy_deep);
    }
    const bool pressed = ImGui::Button(label, size);
    if (chosen) {
        ImGui::PopStyleColor(4);
    }
    return pressed;
}

void green_text(const char* text) {
    ImGui::PushStyleColor(ImGuiCol_Text, k_green);
    ImGui::TextUnformatted(text);
    ImGui::PopStyleColor();
}

void section(const char* title) {
    ImGui::Spacing();
    ImGui::PushStyleColor(ImGuiCol_Text, k_green);
    ImGui::SeparatorText(title);
    ImGui::PopStyleColor();
}

/* A row's label in a fixed column, so the controls line up. */
void row_label(const char* label, float column) {
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    ImGui::SameLine(column);
}

void muted_wrapped(const char* text) {
    ImGui::PushStyleColor(ImGuiCol_Text, k_text_muted);
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
}

/* ---- the bar and its dropdowns ---- */

const char* const k_filter_label[PICTURE_FILTER_COUNT] = {"Sharp", "Smooth", "Scanlines", "CRT"};

void menu_view() {
    if (!ImGui::BeginMenu("VIEW")) {
        return;
    }
    if (ImGui::BeginMenu("Window scale")) {
        for (int s = 1; s <= SETTINGS_WINDOW_SCALE_MAX; ++s) {
            char label[32];
            snprintf(label, sizeof label, "%dx   (%d x %d)", s, 256 * s, 224 * s);
            if (ImGui::MenuItem(label, nullptr, g.edit.window_scale == s) && g.edit.window_scale != s) {
                g.edit.window_scale = s;
                changed("window_scale=%d", s);
            }
        }
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Picture filter")) {
        for (int i = 0; i < PICTURE_FILTER_COUNT; ++i) {
            if (ImGui::MenuItem(k_filter_label[i], nullptr, g.edit.picture_filter == i) && g.edit.picture_filter != i) {
                g.edit.picture_filter = i;
                changed("picture_filter=%s", present_filter_names[i]);
            }
        }
        ImGui::EndMenu();
    }
    bool fs = g.edit.fullscreen;
    if (ImGui::MenuItem("Fullscreen", "Alt+Enter", &fs)) {
        g.edit.fullscreen = fs;
        changed("fullscreen=%s", fs ? "true" : "false");
    }
    ImGui::Separator();
    if (ImGui::MenuItem("Hide menu bar", "F10")) {
        g.edit.show_menu = false;
        changed("show_menu=false");
    }
    ImGui::Separator();
    if (ImGui::MenuItem("Video settings...")) {
        open_panel(TAB_VIDEO);
    }
    ImGui::EndMenu();
}

void menu_game() {
    if (!ImGui::BeginMenu("GAME")) {
        return;
    }
    if (ImGui::MenuItem(g.paused ? "Resume game" : "Pause game", "Esc resumes")) {
        g.want_pause = g.paused ? 0 : 1;
    }
    bool helper = g.edit.bonus_helper;
    if (ImGui::MenuItem("Secret bonuses on the bar", nullptr, &helper)) {
        g.edit.bonus_helper = helper;
        changed("bonus_helper=%s", helper ? "true" : "false");
    }
    if (ImGui::MenuItem("How the secret bonuses work...")) {
        open_panel(TAB_BONUS);
    }
    ImGui::Separator();
    ImGui::TextDisabled("Next start (saved now):");
    bool smooth = g.edit.split_smooth;
    if (ImGui::MenuItem("Smoother split race", nullptr, &smooth)) {
        g.edit.split_smooth = smooth;
        changed("split_smooth=%s (next start)", smooth ? "true" : "false");
    }
    if (ImGui::BeginMenu("Race refreshes per step")) {
        if (ImGui::MenuItem("2: no console slowdown", nullptr, g.edit.race_refreshes == 2)
            && g.edit.race_refreshes != 2) {
            g.edit.race_refreshes = 2;
            changed("race_refreshes=%d (next start)", 2);
        }
        if (ImGui::MenuItem("3: the console's heavy scenes", nullptr, g.edit.race_refreshes == 3)
            && g.edit.race_refreshes != 3) {
            g.edit.race_refreshes = 3;
            changed("race_refreshes=%d (next start)", 3);
        }
        ImGui::EndMenu();
    }
    ImGui::Separator();
    if (ImGui::MenuItem("Game settings...")) {
        open_panel(TAB_GAME);
    }
    ImGui::EndMenu();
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
    if (!ImGui::BeginMenu("CONTROLS")) {
        return;
    }
    if (ImGui::MenuItem("Keyboard and controller...", "F1")) {
        open_panel(TAB_CONTROLS);
    }
    ImGui::Separator();
    if (ImGui::MenuItem("Keyboard: back to the defaults")) {
        reset_keys();
    }
    if (ImGui::MenuItem("Controller: back to the defaults")) {
        reset_pad();
    }
    ImGui::EndMenu();
}

void menu_help() {
    if (!ImGui::BeginMenu("HELP")) {
        return;
    }
    if (ImGui::MenuItem("Controls")) {
        open_panel(TAB_CONTROLS);
    }
    if (ImGui::MenuItem("About")) {
        open_panel(TAB_ABOUT);
    }
    ImGui::EndMenu();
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
};

BonusState bonus_state(const BonusCar& c, int bit) {
    const bool set = (c.bits >> bit) & 1;
    if (bit != BONUS_NITRO) {
        return set ? BS_KEPT : BS_LOST;
    }
    if (set) {
        return BS_KEPT;
    }
    if (c.finished || bonus_helper_laps_left(&c) == 0) {
        return BS_LOST;
    }
    return c.nitro_timer != 0 && bonus_helper_laps_left(&c) == 1 ? BS_ARMED : BS_PENDING;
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
        case BS_KEPT: return bit == BONUS_NITRO ? "won" : "still yours";
        case BS_LOST: return "lost for this race";
        case BS_ARMED: return "nitro burning on the last lap: cross the line now";
        default: return "not yet: needs a nitro burning at the finish";
    }
}

/* The credits the car's bonuses pay as they stand (the nitro's only once won). */
uint32_t bonus_total(const BonusCar& c) {
    uint32_t v = 0;
    for (const BonusTag& t : k_tags) {
        if (bonus_state(c, t.bit) == BS_KEPT) {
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

/* One car's tags and total, as text pieces; draw = false only measures. */
float bonus_line(const BonusCar& c, const char* who, bool letters, bool draw) {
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
    for (const BonusTag& t : k_tags) {
        piece(letters ? t.letter : t.name, bonus_colour(bonus_state(c, t.bit)));
        if (draw) {
            bonus_tooltip(c, t);
        }
    }
    char total[24];
    snprintf(total, sizeof total, "+%luk", (unsigned long)(bonus_total(c) / 1000u));
    piece(total, k_yellow);
    return w;
}

/* The bar's right end in a race: the bonuses (both cars when the screen is split). */
float bonus_bar(const BonusStatus& b, bool draw) {
    const bool two = b.players == 2;
    float w = 0.0f;
    if (!two) {
        w += bonus_line(b.car[0], "BONUS", false, draw);
    } else {
        w += bonus_line(b.car[0], "P1", true, draw);
        w += ImGui::GetStyle().ItemSpacing.x;
        if (draw) {
            ImGui::Dummy(ImVec2(ImGui::GetStyle().ItemSpacing.x, 0.0f));
            ImGui::SameLine();
        }
        w += bonus_line(b.car[1], "P2", true, draw);
    }
    return w;
}

void draw_bar() {
    if (!ImGui::BeginMainMenuBar()) {
        return;
    }
    green_text("TG3000");
    ImGui::Spacing();
    menu_view();
    menu_game();
    menu_controls();
    menu_help();

    /* the right end: the pause, or the keys */
    const ImGuiStyle& st = ImGui::GetStyle();
    const char* hint = "F1 settings    F10 hide bar";
    BonusStatus bonus;
    const bool show_bonus = !g.paused && settings_current()->bonus_helper && bonus_helper_read(&bonus);
    float right_w;
    if (show_bonus) {
        right_w = bonus_bar(bonus, false);
    } else if (g.paused) {
        right_w = ImGui::CalcTextSize("PAUSED").x + st.ItemSpacing.x + ImGui::CalcTextSize("Resume").x
                  + st.FramePadding.x * 2.0f;
    } else {
        right_w = ImGui::CalcTextSize(hint).x;
    }
    const float x = ImGui::GetWindowWidth() - right_w - st.WindowPadding.x - st.FramePadding.x;
    if (x > ImGui::GetCursorPosX()) {
        ImGui::SetCursorPosX(x);
    }
    if (g.paused) {
        ImGui::PushStyleColor(ImGuiCol_Text, k_yellow);
        ImGui::TextUnformatted("PAUSED");
        ImGui::PopStyleColor();
        if (choice("Resume", true)) {
            g.want_pause = 0;
        }
    } else if (show_bonus) {
        bonus_bar(bonus, true);
    } else {
        ImGui::TextDisabled("%s", hint);
    }
    /* a neon line under the bar */
    const ImVec2 p = ImGui::GetWindowPos();
    const ImVec2 s = ImGui::GetWindowSize();
    ImGui::GetForegroundDrawList()->AddLine(ImVec2(p.x, p.y + s.y - 1.0f), ImVec2(p.x + s.x, p.y + s.y - 1.0f),
                                            ImGui::GetColorU32(k_green_dim), 1.0f);
    ImGui::EndMainMenuBar();
}

/* ---- the settings panel ---- */

void tab_video(float column) {
    section("Window");
    row_label("Window scale", column);
    const float f = ImGui::GetFontSize();
    /* the eight scales on one line: as wide as the line allows, within limits */
    const float gap = ImGui::GetStyle().ItemSpacing.x;
    float bw = (ImGui::GetContentRegionAvail().x - gap * (SETTINGS_WINDOW_SCALE_MAX - 1)) / SETTINGS_WINDOW_SCALE_MAX;
    bw = bw > f * 2.6f ? f * 2.6f : bw;
    bw = bw < f * 1.6f ? f * 1.6f : bw;
    for (int s = 1; s <= SETTINGS_WINDOW_SCALE_MAX; ++s) {
        char label[8];
        snprintf(label, sizeof label, "%dx", s);
        if (s > 1) {
            ImGui::SameLine();
        }
        if (choice(label, g.edit.window_scale == s, ImVec2(bw, 0.0f)) && g.edit.window_scale != s) {
            g.edit.window_scale = s;
            changed("window_scale=%d", s);
        }
    }
    ImGui::Dummy(ImVec2(0.0f, 0.0f));
    ImGui::SameLine(column);
    ImGui::TextDisabled("%d x %d pixels, the game's picture %d times", 256 * g.edit.window_scale,
                        224 * g.edit.window_scale, g.edit.window_scale);

    row_label("Fullscreen", column);
    if (choice("Off##fs", !g.edit.fullscreen, ImVec2(f * 4.0f, 0.0f)) && g.edit.fullscreen) {
        g.edit.fullscreen = false;
        changed("fullscreen=false");
    }
    ImGui::SameLine();
    if (choice("On##fs", g.edit.fullscreen, ImVec2(f * 4.0f, 0.0f)) && !g.edit.fullscreen) {
        g.edit.fullscreen = true;
        changed("fullscreen=true");
    }
    ImGui::SameLine();
    ImGui::TextDisabled("Alt+Enter");

    row_label("Menu bar", column);
    if (choice("Shown##bar", g.edit.show_menu, ImVec2(f * 4.0f, 0.0f)) && !g.edit.show_menu) {
        g.edit.show_menu = true;
        changed("show_menu=true");
    }
    ImGui::SameLine();
    if (choice("Hidden##bar", !g.edit.show_menu, ImVec2(f * 4.0f, 0.0f)) && g.edit.show_menu) {
        g.edit.show_menu = false;
        changed("show_menu=false");
    }
    ImGui::SameLine();
    ImGui::TextDisabled("F10");

    section("Picture");
    row_label("Filter", column);
    for (int i = 0; i < PICTURE_FILTER_COUNT; ++i) {
        char label[32];
        snprintf(label, sizeof label, "%s##pf", k_filter_label[i]);
        if (i > 0) {
            ImGui::SameLine();
        }
        if (choice(label, g.edit.picture_filter == i, ImVec2(f * 5.0f, 0.0f)) && g.edit.picture_filter != i) {
            g.edit.picture_filter = i;
            changed("picture_filter=%s", present_filter_names[i]);
        }
    }
    ImGui::Dummy(ImVec2(0.0f, 0.0f));
    ImGui::SameLine(column);
    ImGui::TextDisabled("Sharp: the original. Scanlines and CRT look best at 3x or more.");
    ImGui::Spacing();
    muted_wrapped("Applied at once and saved to tg3000.ini.");
}

void tab_game(float column) {
    section("Now");
    const float f = ImGui::GetFontSize();
    if (choice(g.paused ? "Resume game" : "Pause game", g.paused, ImVec2(f * 9.0f, 0.0f))) {
        g.want_pause = g.paused ? 0 : 1;
    }
    ImGui::SameLine();
    ImGui::TextDisabled(g.paused ? "The game is paused." : "The game keeps running behind this menu.");

    section("Next start");
    muted_wrapped("These change the game's pacing: they are saved to tg3000.ini now and take effect "
                  "the next time the game starts, so this session (and its replay) stays as it began.");
    ImGui::Spacing();
    row_label("Split race", column);
    if (choice("Original##ss", !g.edit.split_smooth, ImVec2(f * 6.0f, 0.0f)) && g.edit.split_smooth) {
        g.edit.split_smooth = false;
        changed("split_smooth=false (next start)");
    }
    ImGui::SameLine();
    if (choice("Smoother##ss", g.edit.split_smooth, ImVec2(f * 6.0f, 0.0f)) && !g.edit.split_smooth) {
        g.edit.split_smooth = true;
        changed("split_smooth=true (next start)");
    }
    ImGui::Dummy(ImVec2(0.0f, 0.0f));
    ImGui::SameLine(column);
    ImGui::TextDisabled("Smoother: each half of the split race redrawn about twice as often");

    row_label("Race pacing", column);
    if (choice("2 refreshes##rr", g.edit.race_refreshes == 2, ImVec2(f * 6.0f, 0.0f)) && g.edit.race_refreshes != 2) {
        g.edit.race_refreshes = 2;
        changed("race_refreshes=%d (next start)", 2);
    }
    ImGui::SameLine();
    if (choice("3 refreshes##rr", g.edit.race_refreshes == 3, ImVec2(f * 6.0f, 0.0f)) && g.edit.race_refreshes != 3) {
        g.edit.race_refreshes = 3;
        changed("race_refreshes=%d (next start)", 3);
    }
    ImGui::Dummy(ImVec2(0.0f, 0.0f));
    ImGui::SameLine(column);
    ImGui::TextDisabled("2: the game without the console's slowdown; 3: the console's heavy scenes");

    ImGui::Spacing();
    const port_settings* now = settings_current();
    ImGui::TextDisabled("In effect now: split race %s, %d refreshes per race step.",
                        now->split_smooth ? "smoother" : "original", now->race_refreshes);
}

void tab_controls() {
    section("SNES buttons");
    muted_wrapped("Click a key or a button, then press the new one (Esc cancels). Applied at once and "
                  "saved to tg3000.ini. The left stick is always the d-pad too.");
    const float f = ImGui::GetFontSize();
    if (ImGui::BeginTable("bindings", 3, ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_RowBg
                                             | ImGuiTableFlags_SizingFixedFit)) {
        ImGui::TableSetupColumn("SNES", ImGuiTableColumnFlags_WidthFixed, f * 5.0f);
        ImGui::TableSetupColumn("Keyboard", ImGuiTableColumnFlags_WidthFixed, f * 10.0f);
        ImGui::TableSetupColumn("Controller", ImGuiTableColumnFlags_WidthFixed, f * 10.0f);
        ImGui::PushStyleColor(ImGuiCol_Text, k_green);
        ImGui::TableHeadersRow();
        ImGui::PopStyleColor();
        const float w = f * 9.5f;
        for (int i = 0; i < SETTINGS_BUTTONS; ++i) {
            ImGui::PushID(i);
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(k_button_label[i]);
            /* "###": the same ID whatever the label shows */
            char label[96];
            ImGui::TableSetColumnIndex(1);
            const bool waiting_key = g.capture == CAPTURE_KEY && g.capture_button == i;
            snprintf(label, sizeof label, "%s###key", waiting_key ? "press a key..." : key_name(g.edit.keys[i]));
            if (choice(label, waiting_key, ImVec2(w, 0.0f))) {
                g.capture = CAPTURE_KEY;
                g.capture_button = i;
                g.capture_message[0] = '\0';
            }
            ImGui::TableSetColumnIndex(2);
            const bool waiting_pad = g.capture == CAPTURE_PAD && g.capture_button == i;
            snprintf(label, sizeof label, "%s###pad", waiting_pad ? "press a button..." : pad_name(g.edit.pad[i]));
            if (choice(label, waiting_pad, ImVec2(w, 0.0f))) {
                g.capture = CAPTURE_PAD;
                g.capture_button = i;
                g.capture_message[0] = '\0';
            }
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    if (g.capture != CAPTURE_NONE) {
        ImGui::PushStyleColor(ImGuiCol_Text, k_yellow);
        ImGui::Text("SNES %s: press the new %s (Esc cancels).", k_button_label[g.capture_button],
                    g.capture == CAPTURE_KEY ? "key" : "controller button");
        ImGui::PopStyleColor();
        if (g.capture_message[0] != '\0') {
            ImGui::TextUnformatted(g.capture_message);
        }
        if (ImGui::Button("Cancel")) {
            end_capture();
        }
    }
    ImGui::Spacing();
    if (ImGui::Button("Keyboard: defaults")) {
        reset_keys();
    }
    ImGui::SameLine();
    if (ImGui::Button("Controller: defaults")) {
        reset_pad();
    }

    section("The port's own keys");
    if (ImGui::BeginTable("port_keys", 2, ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingFixedFit)) {
        static const char* const rows[][2] = {
            {"F10", "hide or show the menu bar"},
            {"F1", "this settings panel"},
            {"Alt+Enter", "fullscreen on or off"},
            {"Esc", "close a dropdown or this panel; resume a pause; otherwise quit"},
            {"F12", "with --debug-report: mark this moment in the report"},
            {"L1 / R1, Ctrl+PgUp/PgDn", "the panel's tabs"},
        };
        for (const auto& row : rows) {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::PushStyleColor(ImGuiCol_Text, k_yellow);
            ImGui::TextUnformatted(row[0]);
            ImGui::PopStyleColor();
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(row[1]);
        }
        ImGui::EndTable();
    }
}

void bonus_rule_row(const char* name, uint32_t value, const char* rule) {
    ImGui::TableNextRow();
    ImGui::TableSetColumnIndex(0);
    ImGui::PushStyleColor(ImGuiCol_Text, k_green);
    ImGui::TextUnformatted(name);
    ImGui::PopStyleColor();
    ImGui::TableSetColumnIndex(1);
    ImGui::TextUnformatted(credits(value));
    ImGui::TableSetColumnIndex(2);
    ImGui::TextWrapped("%s", rule);
}

void tab_bonus(float column) {
    const float f = ImGui::GetFontSize();
    section("On the bar");
    row_label("In a race", column);
    if (choice("Shown##bh", g.edit.bonus_helper, ImVec2(f * 4.0f, 0.0f)) && !g.edit.bonus_helper) {
        g.edit.bonus_helper = true;
        changed("bonus_helper=true");
    }
    ImGui::SameLine();
    if (choice("Hidden##bh", !g.edit.bonus_helper, ImVec2(f * 4.0f, 0.0f)) && g.edit.bonus_helper) {
        g.edit.bonus_helper = false;
        changed("bonus_helper=false");
    }
    muted_wrapped("Green: still yours. Red: lost for this race. Yellow: a nitro burning on the last lap "
                  "(cross the line now). The number is what they pay as they stand. Point at a name for its rule.");

    section("After every race");
    muted_wrapped("The game pays the place prize, then each of these still held, whatever the place. "
                  "Read from the game's code (the tg3000-decomp project); the amounts come from your cartridge.");
    if (ImGui::BeginTable("##rules", 3, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_RowBg)) {
        ImGui::TableSetupColumn("bonus", ImGuiTableColumnFlags_WidthFixed, f * 5.5f);
        ImGui::TableSetupColumn("credits", ImGuiTableColumnFlags_WidthFixed, f * 4.0f);
        ImGui::TableSetupColumn("rule", ImGuiTableColumnFlags_WidthStretch);
        for (const BonusTag& t : k_tags) {
            bonus_rule_row(t.name, bonus_helper_value(t.bit), t.rule);
        }
        bonus_rule_row("(unused)", bonus_helper_value(BONUS_UNUSED),
                       "In the game's prize table, but nothing in the game ever awards it.");
        ImGui::EndTable();
    }
    ImGui::TextDisabled("Place prizes: 1st %s, 2nd %s, 3rd %s.", credits(bonus_helper_place_prize(0)),
                        credits(bonus_helper_place_prize(1)), credits(bonus_helper_place_prize(2)));

    section("Star codes");
    ImGui::TextWrapped("On the password screen, a star's name takes you straight to that star's system. When "
                       "the championship then starts, both players get %s credits for each system skipped: "
                       "the farther the star, the more money.",
                       credits(bonus_helper_skip_value()));

    BonusStatus b;
    if (bonus_helper_read(&b)) {
        section("This race");
        for (int p = 0; p < b.players; ++p) {
            const BonusCar& c = b.car[p];
            ImGui::Text("Player %d: laps left %u, nitros left %u, bonuses so far %s credits", p + 1,
                        (unsigned)bonus_helper_laps_left(&c), (unsigned)c.nitro_left, credits(bonus_total(c)));
        }
    }
}

void tab_about() {
    section("What this is");
    ImGui::TextWrapped("A native PC port of the SNES game Top Gear 3000. Not an emulator: the game's logic "
                       "is the readable C of the tg3000-decomp project, and the picture and the sound are "
                       "drawn and played natively. No SNES CPU, video chip, sound chip or DSP-4 is modelled.");
    ImGui::TextWrapped("This program contains no game data: it reads your own copy of the cartridge.");
    section("Licence");
    ImGui::TextWrapped("GPL-3.0-or-later (see LICENSE). This menu is drawn with Dear ImGui (MIT) in the "
                       "Roboto font (Apache 2.0); window, input and sound by SDL3 (zlib).");
    muted_wrapped("Top Gear 3000 is (c) 1994 Kemco / Gremlin Graphics. This is an unofficial fan project, "
                  "not affiliated with or endorsed by them or Nintendo.");
}

void draw_panel(float top) {
    const ImGuiIO& io = ImGui::GetIO();
    const float f = ImGui::GetFontSize();
    const float area_h = io.DisplaySize.y - top;
    /* the game behind the panel, dimmed (drawn over its picture, which is not changed) */
    ImGui::GetBackgroundDrawList()->AddRectFilled(ImVec2(0.0f, top), io.DisplaySize, k_dim);

    float w = io.DisplaySize.x * 0.76f;
    float h = area_h * 0.80f;
    const float min_w = f * 34.0f;
    const float min_h = f * 24.0f;
    w = w < min_w ? min_w : w;
    h = h < min_h ? min_h : h;
    w = w > io.DisplaySize.x - 8.0f ? io.DisplaySize.x - 8.0f : w;
    h = h > area_h - 8.0f ? area_h - 8.0f : h;
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, top + area_h * 0.5f), ImGuiCond_Always,
                            ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(w, h), ImGuiCond_Always);
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove
                                   | ImGuiWindowFlags_NoSavedSettings;
    if (ImGui::Begin("##tg3000_panel", nullptr, flags)) {
        /* the title line: the name in green, the version at the right */
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.30f);
        green_text("Top Gear 3000 Recompiled");
        ImGui::PopFont();
        char version[96];
        snprintf(version, sizeof version, "version %s", TG3000_VERSION);
        ImGui::SameLine();
        const float vw = ImGui::CalcTextSize(version).x;
        ImGui::SetCursorPosX(ImGui::GetWindowWidth() - ImGui::GetStyle().WindowPadding.x - vw);
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("%s", version);
        {
            const ImVec2 a = ImGui::GetCursorScreenPos();
            const float x1 = ImGui::GetWindowPos().x + ImGui::GetWindowWidth() - ImGui::GetStyle().WindowPadding.x;
            ImGui::GetWindowDrawList()->AddLine(a, ImVec2(x1, a.y), ImGui::GetColorU32(k_green), 2.0f);
            ImGui::Dummy(ImVec2(0.0f, ImGui::GetStyle().ItemSpacing.y));
        }

        /* the tabs (L1/R1 or Ctrl+PgUp/PgDn change them) */
        if (ImGui::IsKeyPressed(ImGuiKey_GamepadL1)
            || (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_PageUp))) {
            g.tab_request = (g.tab + TAB_COUNT - 1) % TAB_COUNT;
        }
        if (ImGui::IsKeyPressed(ImGuiKey_GamepadR1)
            || (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_PageDown))) {
            g.tab_request = (g.tab + 1) % TAB_COUNT;
        }
        const float footer_h = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y;
        if (ImGui::BeginTabBar("##tabs", ImGuiTabBarFlags_NoTooltip)) {
            const int request = g.tab_request;
            g.tab_request = -1;
            for (int t = 0; t < TAB_COUNT; ++t) {
                const bool was = t == g.tab;
                if (was) {
                    ImGui::PushStyleColor(ImGuiCol_Text, k_yellow);
                }
                char label[32];
                snprintf(label, sizeof label, "  %s  ", k_tab_label[t]);
                const bool open = ImGui::BeginTabItem(label, nullptr,
                                                      t == request ? ImGuiTabItemFlags_SetSelected : 0);
                if (was) {
                    ImGui::PopStyleColor();
                }
                if (!open) {
                    continue;
                }
                g.tab = t;
                ImGui::BeginChild("##page", ImVec2(0.0f, -footer_h), ImGuiChildFlags_Borders);
                const float column = f * 8.0f;
                switch (t) {
                    case TAB_VIDEO: tab_video(column); break;
                    case TAB_GAME: tab_game(column); break;
                    case TAB_CONTROLS: tab_controls(); break;
                    case TAB_BONUS: tab_bonus(column); break;
                    default: tab_about(); break;
                }
                ImGui::EndChild();
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }

        /* the footer: the keys, the last save, Close */
        ImGui::TextDisabled("Arrows / d-pad move   Enter / A choose   L1 R1 tabs   Esc close");
        if (g.status[0] != '\0') {
            ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_Text, k_green);
            ImGui::Text("  %s", g.status);
            ImGui::PopStyleColor();
        }
        ImGui::SameLine();
        const char* close_label = "Close";
        const float cw = ImGui::CalcTextSize(close_label).x + ImGui::GetStyle().FramePadding.x * 4.0f;
        ImGui::SetCursorPosX(ImGui::GetWindowWidth() - ImGui::GetStyle().WindowPadding.x - cw);
        if (ImGui::Button(close_label, ImVec2(cw, 0.0f))) {
            g.panel = false;
        }
    }
    ImGui::End();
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
        now->picture_filter = g.edit.picture_filter;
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

extern "C" void overlay_frame(void) {
    if (!g.ready || (!g.bar && !g.engaged && !g.panel)) {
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
    /* the keyboard and the controller work the menu only when it has them */
    io.ConfigFlags &= ~(ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad);
    if (g.engaged) {
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        if (g.capture == CAPTURE_NONE && g.pad_release_wait < 0) {
            io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
        }
    }
    ImGui_ImplSDLRenderer3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    const float top = g.bar ? bar_height_for(k) : 0.0f;
    if (g.bar) {
        draw_bar();
    }
    if (g.panel) {
        draw_panel(top);
    }
    g.popup_open = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
    ImGui::Render();

    float sx = 1.0f;
    float sy = 1.0f;
    SDL_GetRenderScale(g.renderer, &sx, &sy);
    SDL_SetRenderScale(g.renderer, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
    ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), g.renderer);
    SDL_SetRenderScale(g.renderer, sx, sy);
}

extern "C" bool overlay_open(void) {
    return g.ready && g.engaged;
}

extern "C" bool overlay_paused(void) {
    return g.ready && g.paused;
}
