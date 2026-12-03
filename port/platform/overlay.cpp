// SPDX-License-Identifier: GPL-3.0-or-later

/* The in-game menu (overlay.h), drawn with Dear ImGui (MIT, deps/imgui) over the game's picture,
   which it never changes. The only C++ in the port; the game and the rest of the port stay C.

   What it may change, and when (docs/DECISIONS.md, "The in-game menu (F10)"):
   - the events (overlay_event) and overlay_sync act at the refresh's event poll, before anything
     reads the buttons; overlay_frame (called while the picture is drawn, which on some screens is
     before the game's frame code) only queues the player's choices for the next overlay_sync;
   - the window (scale, fullscreen) and the key and button mapping apply at once: the game never
     sees them, only the buttons, which the debug report records as the game reads them;
   - split_smooth and race_refreshes change the game's pacing: they are written to tg3000.ini and
     take effect at the next start, so a session's replay stays exact;
   - each change is saved to tg3000.ini and noted in the debug report ("# menu: ... at frame N"). */

#include "overlay.h"

#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>

#include <stdarg.h>
#include <stdio.h>

extern "C" {
#include "port.h"
#include "settings.h"
}

#ifndef TG3000_VERSION
#define TG3000_VERSION "unknown"
#endif

namespace {

/* The SNES buttons' names as the menu shows them (settings_buttons' order). */
const char* const k_button_label[SETTINGS_BUTTONS] = {
    "Up", "Down", "Left", "Right", "A", "B", "X", "Y", "L", "R", "Start", "Select",
};

enum Capture { CAPTURE_NONE, CAPTURE_KEY, CAPTURE_PAD };

/* Queued notes for the debug report (one line each). */
const int k_notes_max = 32;

struct State {
    bool ready = false;
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    bool open = false;
    bool paused = false;
    /* queued by overlay_frame, applied by overlay_sync */
    bool want_close = false;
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
    /* windows */
    bool show_input = false;
    bool show_about = false;
    bool show_controls = false;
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
        if (sc == SDL_SCANCODE_F10 || sc == SDL_SCANCODE_F12) {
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

bool is_input_event(Uint32 type) {
    switch (type) {
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
        case SDL_EVENT_TEXT_EDITING:
        case SDL_EVENT_TEXT_INPUT:
        case SDL_EVENT_MOUSE_MOTION:
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
        case SDL_EVENT_MOUSE_WHEEL:
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        case SDL_EVENT_GAMEPAD_BUTTON_UP:
        case SDL_EVENT_GAMEPAD_AXIS_MOTION:
            return true;
        default:
            return false;
    }
}

void set_open(bool open) {
    if (open == g.open) {
        return;
    }
    g.open = open;
    if (!open) {
        /* closing ends a pause, any "press a key", and ImGui's idea of what is held (it gets no
           events while closed) */
        if (g.paused) {
            g.paused = false;
            note("resumed");
        }
        end_capture();
        g.pad_release_wait = -1;
        ImGuiIO& io = ImGui::GetIO();
        io.ClearEventsQueue();
        io.ClearInputKeys();
        io.ClearInputMouse();
        SDL_SetCursor(SDL_GetDefaultCursor());
    }
}

void apply_window(const port_settings& from, const port_settings& to) {
    if (to.fullscreen != from.fullscreen) {
        SDL_SetWindowFullscreen(g.window, to.fullscreen);
    }
    if (!to.fullscreen && (to.window_scale != from.window_scale || to.fullscreen != from.fullscreen)) {
        if (SDL_GetWindowFlags(g.window) & SDL_WINDOW_MAXIMIZED) {
            SDL_RestoreWindow(g.window);
        }
        SDL_SetWindowSize(g.window, 256 * to.window_scale, 224 * to.window_scale);
    }
}

/* ---- drawing ---- */

void menu_view() {
    if (!ImGui::BeginMenu("VIEW")) {
        return;
    }
    if (ImGui::BeginMenu("Window scale")) {
        for (int s = 1; s <= SETTINGS_WINDOW_SCALE_MAX; ++s) {
            char label[32];
            snprintf(label, sizeof label, "%dx  (%d x %d)", s, 256 * s, 224 * s);
            if (ImGui::MenuItem(label, nullptr, g.edit.window_scale == s) && g.edit.window_scale != s) {
                g.edit.window_scale = s;
                changed("window_scale=%d", s);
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
    ImGui::TextDisabled("Applied now and saved to tg3000.ini.");
    ImGui::EndMenu();
}

void menu_game() {
    if (!ImGui::BeginMenu("GAME")) {
        return;
    }
    if (ImGui::MenuItem("Pause game", nullptr, g.paused)) {
        g.want_pause = g.paused ? 0 : 1;
    }
    ImGui::SeparatorText("Next start");
    ImGui::PushTextWrapPos(ImGui::GetFontSize() * 26.0f);
    ImGui::TextWrapped("These change the game's pacing: they are saved to tg3000.ini and take effect the "
                       "next time the game starts (a session's replay stays exact).");
    ImGui::PopTextWrapPos();
    bool smooth = g.edit.split_smooth;
    if (ImGui::MenuItem("Smoother split race (split_smooth)", nullptr, &smooth)) {
        g.edit.split_smooth = smooth;
        changed("split_smooth=%s (next start)", smooth ? "true" : "false");
    }
    if (ImGui::BeginMenu("Race refreshes per step (race_refreshes)")) {
        if (ImGui::MenuItem("2: the game without the console's slowdown", nullptr, g.edit.race_refreshes == 2)
            && g.edit.race_refreshes != 2) {
            g.edit.race_refreshes = 2;
            changed("race_refreshes=%d (next start)", 2);
        }
        if (ImGui::MenuItem("3: the console's heavy-scene rate", nullptr, g.edit.race_refreshes == 3)
            && g.edit.race_refreshes != 3) {
            g.edit.race_refreshes = 3;
            changed("race_refreshes=%d (next start)", 3);
        }
        ImGui::EndMenu();
    }
    const port_settings* now = settings_current();
    ImGui::TextDisabled("In effect now: split_smooth=%s, race_refreshes=%d", now->split_smooth ? "true" : "false",
                        now->race_refreshes);
    ImGui::Separator();
    if (ImGui::MenuItem("Close menu", "F10")) {
        g.want_close = true;
    }
    ImGui::EndMenu();
}

void menu_input() {
    if (!ImGui::BeginMenu("INPUT")) {
        return;
    }
    if (ImGui::MenuItem("Keyboard and controller...")) {
        g.show_input = true;
    }
    ImGui::Separator();
    if (ImGui::MenuItem("Keyboard: back to the defaults")) {
        port_settings d;
        settings_defaults(&d);
        for (int i = 0; i < SETTINGS_BUTTONS; ++i) {
            g.edit.keys[i] = d.keys[i];
        }
        changed("keys=defaults");
    }
    if (ImGui::MenuItem("Controller: back to the defaults")) {
        port_settings d;
        settings_defaults(&d);
        for (int i = 0; i < SETTINGS_BUTTONS; ++i) {
            g.edit.pad[i] = d.pad[i];
        }
        changed("pad=defaults");
    }
    ImGui::EndMenu();
}

void menu_help() {
    if (!ImGui::BeginMenu("HELP")) {
        return;
    }
    if (ImGui::MenuItem("Controls...")) {
        g.show_controls = true;
    }
    if (ImGui::MenuItem("About...")) {
        g.show_about = true;
    }
    ImGui::EndMenu();
}

void center_next_window() {
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
}

void window_input() {
    if (!g.show_input) {
        return;
    }
    center_next_window();
    if (ImGui::Begin("Keyboard and controller", &g.show_input,
                     ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse)) {
        ImGui::TextUnformatted("Click a key or button, then press the new one (Esc cancels).");
        ImGui::TextDisabled("Applied now and saved to tg3000.ini. The left stick is always the d-pad too.");
        if (ImGui::BeginTable("bindings", 3, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit)) {
            ImGui::TableSetupColumn("SNES");
            ImGui::TableSetupColumn("Keyboard");
            ImGui::TableSetupColumn("Controller");
            ImGui::TableHeadersRow();
            const float w = ImGui::GetFontSize() * 9.0f;
            for (int i = 0; i < SETTINGS_BUTTONS; ++i) {
                ImGui::PushID(i);
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(k_button_label[i]);
                ImGui::TableSetColumnIndex(1);
                /* "###": the same ID whatever the label shows */
                char label[96];
                const bool waiting_key = g.capture == CAPTURE_KEY && g.capture_button == i;
                snprintf(label, sizeof label, "%s###key", waiting_key ? "press a key..." : key_name(g.edit.keys[i]));
                if (ImGui::Button(label, ImVec2(w, 0.0f))) {
                    g.capture = CAPTURE_KEY;
                    g.capture_button = i;
                    g.capture_message[0] = '\0';
                }
                ImGui::TableSetColumnIndex(2);
                const bool waiting_pad = g.capture == CAPTURE_PAD && g.capture_button == i;
                snprintf(label, sizeof label, "%s###pad", waiting_pad ? "press a button..." : pad_name(g.edit.pad[i]));
                if (ImGui::Button(label, ImVec2(w, 0.0f))) {
                    g.capture = CAPTURE_PAD;
                    g.capture_button = i;
                    g.capture_message[0] = '\0';
                }
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
        if (g.capture != CAPTURE_NONE) {
            ImGui::Text("SNES %s: press the new %s (Esc cancels).", k_button_label[g.capture_button],
                        g.capture == CAPTURE_KEY ? "key" : "controller button");
            if (g.capture_message[0] != '\0') {
                ImGui::TextUnformatted(g.capture_message);
            }
            if (ImGui::Button("Cancel")) {
                end_capture();
            }
        }
    }
    ImGui::End();
    if (!g.show_input) {
        end_capture();
    }
}

void window_controls() {
    if (!g.show_controls) {
        return;
    }
    center_next_window();
    if (ImGui::Begin("Controls", &g.show_controls, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse)) {
        if (ImGui::BeginTable("controls", 3, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit)) {
            ImGui::TableSetupColumn("SNES");
            ImGui::TableSetupColumn("Keyboard");
            ImGui::TableSetupColumn("Controller");
            ImGui::TableHeadersRow();
            for (int i = 0; i < SETTINGS_BUTTONS; ++i) {
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::TextUnformatted(k_button_label[i]);
                ImGui::TableSetColumnIndex(1);
                ImGui::TextUnformatted(key_name(g.edit.keys[i]));
                ImGui::TableSetColumnIndex(2);
                ImGui::TextUnformatted(pad_name(g.edit.pad[i]));
            }
            ImGui::EndTable();
        }
        ImGui::TextDisabled("The left stick is always the d-pad too. INPUT changes these.");
        ImGui::SeparatorText("The port's own keys");
        if (ImGui::BeginTable("port_keys", 2, ImGuiTableFlags_Borders | ImGuiTableFlags_SizingFixedFit)) {
            static const char* const rows[][2] = {
                {"F10", "this menu (open / close)"},
                {"Alt+Enter", "fullscreen on / off"},
                {"Esc", "close this menu; with the menu closed: quit"},
                {"F12", "with --debug-report: mark this moment in the report"},
            };
            for (const auto& row : rows) {
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::TextUnformatted(row[0]);
                ImGui::TableSetColumnIndex(1);
                ImGui::TextUnformatted(row[1]);
            }
            ImGui::EndTable();
        }
    }
    ImGui::End();
}

void window_about() {
    if (!g.show_about) {
        return;
    }
    center_next_window();
    ImGui::SetNextWindowSize(ImVec2(ImGui::GetFontSize() * 34.0f, 0.0f), ImGuiCond_Appearing);
    if (ImGui::Begin("About", &g.show_about, ImGuiWindowFlags_NoCollapse)) {
        ImGui::TextUnformatted("Top Gear 3000: Recompiled");
        ImGui::Text("Version %s", TG3000_VERSION);
        ImGui::Separator();
        ImGui::TextWrapped("A native PC port of the SNES game Top Gear 3000. Not an emulator: the game's logic "
                           "is the readable C of the tg3000-decomp project, and the picture and the sound are "
                           "drawn and played natively. No SNES CPU, video chip, sound chip or DSP-4 is modelled.");
        ImGui::TextWrapped("This program contains no game data: it reads your own copy of the cartridge.");
        ImGui::Separator();
        ImGui::TextWrapped("Licence: GPL-3.0-or-later (see LICENSE). This menu is drawn with Dear ImGui (MIT); "
                           "window, input and sound by SDL3 (zlib).");
        ImGui::TextWrapped("Top Gear 3000 is (c) 1994 Kemco / Gremlin Graphics. This is an unofficial fan "
                           "project, not affiliated with or endorsed by them or Nintendo.");
    }
    ImGui::End();
}

void draw_ui() {
    if (ImGui::BeginMainMenuBar()) {
        menu_view();
        menu_game();
        menu_input();
        menu_help();
        ImGui::Separator();
        if (g.paused) {
            ImGui::TextUnformatted("PAUSED");
        } else {
            ImGui::TextDisabled("game running");
        }
        ImGui::TextDisabled("- F10 closes");
        if (g.status[0] != '\0') {
            ImGui::TextDisabled("- %s", g.status);
        }
        ImGui::EndMainMenuBar();
    }
    window_input();
    window_controls();
    window_about();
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
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    float scale = SDL_GetWindowDisplayScale(window);
    if (scale <= 0.0f) {
        scale = 1.0f;
    }
    style.ScaleAllSizes(scale);
    style.FontScaleDpi = scale;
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
    g.ready = true;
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
    g.open = false;
    g.paused = false;
}

extern "C" bool overlay_event(const SDL_Event* e) {
    if (!g.ready || e->type == SDL_EVENT_QUIT) {
        return false;
    }
    if (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat) {
        if (e->key.key == SDLK_F10) {
            set_open(!g.open);
            return true;
        }
        if ((e->key.key == SDLK_RETURN || e->key.key == SDLK_KP_ENTER) && (e->key.mod & SDL_KMOD_ALT) != 0) {
            g.edit.fullscreen = !g.edit.fullscreen;
            changed("fullscreen=%s (Alt+Enter)", g.edit.fullscreen ? "true" : "false");
            g.hide_key = e->key.scancode;  /* Return is Start by default: the game must not see it */
            return true;
        }
    }
    if (e->type == SDL_EVENT_KEY_DOWN && e->key.repeat && (e->key.key == SDLK_F10 ||
        ((e->key.key == SDLK_RETURN || e->key.key == SDLK_KP_ENTER) && (e->key.mod & SDL_KMOD_ALT) != 0))) {
        return true;
    }
    if (e->type == SDL_EVENT_GAMEPAD_BUTTON_UP && e->gbutton.button == g.pad_release_wait) {
        g.pad_release_wait = -1;
    }
    if (e->type == SDL_EVENT_GAMEPAD_ADDED || e->type == SDL_EVENT_GAMEPAD_REMOVED) {
        ImGui_ImplSDL3_ProcessEvent(e);  /* the backend's own list of controllers */
        return false;
    }
    if (!g.open) {
        return false;
    }
    if (g.capture != CAPTURE_NONE && capture_event(e)) {
        return true;
    }
    if (e->type == SDL_EVENT_KEY_DOWN && e->key.key == SDLK_ESCAPE) {
        if (!e->key.repeat) {
            set_open(false);  /* its repeats are taken too: a held Esc must not go on to quit */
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
    if (g.want_close) {
        g.want_close = false;
        set_open(false);
    }
    if (g.want_pause >= 0) {
        const bool pause = g.want_pause == 1 && g.open;
        g.want_pause = -1;
        if (pause != g.paused) {
            g.paused = pause;
            note("%s", pause ? "paused" : "resumed");
        }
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
        if (settings_save_file(file)) {
            snprintf(g.status, sizeof g.status, "saved to tg3000.ini");
        } else {
            snprintf(g.status, sizeof g.status, "tg3000.ini could not be written");
        }
    }
    const unsigned long frame = port_frame_number();
    for (int i = 0; i < g.note_count; ++i) {
        port_report_note(frame, g.notes[i]);
    }
    g.note_count = 0;
}

extern "C" void overlay_frame(void) {
    if (!g.ready || !g.open) {
        return;
    }
    if (SDL_GetWindowFlags(g.window) & SDL_WINDOW_MINIMIZED) {
        return;
    }
    ImGuiIO& nav_io = ImGui::GetIO();
    if (g.capture != CAPTURE_NONE || g.pad_release_wait >= 0) {
        nav_io.ConfigFlags &= ~ImGuiConfigFlags_NavEnableGamepad;
    } else {
        nav_io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
    }
    ImGui_ImplSDLRenderer3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    draw_ui();
    ImGui::Render();

    /* The game's picture is drawn in a 256x224 logical presentation; the menu in window pixels. */
    int lw = 0;
    int lh = 0;
    SDL_RendererLogicalPresentation mode = SDL_LOGICAL_PRESENTATION_DISABLED;
    SDL_GetRenderLogicalPresentation(g.renderer, &lw, &lh, &mode);
    float sx = 1.0f;
    float sy = 1.0f;
    SDL_GetRenderScale(g.renderer, &sx, &sy);
    SDL_SetRenderLogicalPresentation(g.renderer, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
    const ImGuiIO& io = ImGui::GetIO();
    SDL_SetRenderScale(g.renderer, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
    ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), g.renderer);
    SDL_SetRenderScale(g.renderer, sx, sy);
    SDL_SetRenderLogicalPresentation(g.renderer, lw, lh, mode);
}

extern "C" bool overlay_open(void) {
    return g.ready && g.open;
}

extern "C" bool overlay_paused(void) {
    return g.ready && g.paused;
}
