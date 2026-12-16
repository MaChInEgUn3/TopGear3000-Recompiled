// SPDX-License-Identifier: GPL-3.0-or-later

/* RetroArch shader presets through librashader: see slang_present.h. The library is loaded at
   run time (librashader_ld.h's loader: next to the program first on Windows, where the program's
   own folder is searched), and the preset is drawn on a hidden OpenGL 3.3 core context of our own:
   the picture uploaded as a texture, the filter chain drawing it into a framebuffer, the result
   read back into a streaming SDL texture the window's renderer draws. The window's current GL
   context (the classic renderer may use one) is saved and restored around every GL call of ours.
   The read-back comes one picture late (the next call's first step): the GPU has a picture's time
   to finish the drawing, so reading it back stalls less. */

#include "slang_present.h"

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* the loader header's OpenGL functions (the runtime we use); its no-op fallbacks have unused
   parameters of their own, not ours */
#define LIBRA_RUNTIME_OPENGL
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wcast-function-type"
#include "librashader_ld.h"
#pragma GCC diagnostic pop

/* The OpenGL entry points used here, from SDL_GL_GetProcAddress: nothing past OpenGL 3.3 core, so
   even an old driver that has just 3.3 can run the shaders. */
#define GL_FUNCTIONS(X)                                                                       \
    X(const unsigned char*, glGetString, (unsigned int name))                                 \
    X(void, glViewport, (int x, int y, int w, int h))                                          \
    X(void, glDisable, (unsigned int cap))                                                     \
    X(void, glPixelStorei, (unsigned int pname, int param))                                    \
    X(void, glGenTextures, (int n, unsigned int* textures))                                    \
    X(void, glDeleteTextures, (int n, const unsigned int* textures))                           \
    X(void, glBindTexture, (unsigned int target, unsigned int texture))                        \
    X(void, glTexParameteri, (unsigned int target, unsigned int pname, int param))             \
    X(void, glTexImage2D, (unsigned int target, int level, int internalformat, int width,      \
                          int height, int border, unsigned int format, unsigned int type,     \
                          const void* pixels))                                                \
    X(void, glTexSubImage2D, (unsigned int target, int level, int xoffset, int yoffset,        \
                             int width, int height, unsigned int format, unsigned int type,   \
                             const void* pixels))                                             \
    X(void, glGenFramebuffers, (int n, unsigned int* ids))                                     \
    X(void, glDeleteFramebuffers, (int n, const unsigned int* ids))                            \
    X(void, glBindFramebuffer, (unsigned int target, unsigned int framebuffer))                \
    X(void, glFramebufferTexture2D, (unsigned int target, unsigned int attachment,             \
                                    unsigned int textarget, unsigned int texture, int level))  \
    X(unsigned int, glCheckFramebufferStatus, (unsigned int target))                           \
    X(void, glReadPixels, (int x, int y, int width, int height, unsigned int format,           \
                           unsigned int type, void* pixels))                                   \
    X(void, glFinish, (void))                                                                  \
    X(void, glTexStorage2D, (unsigned int target, int levels, unsigned int internalformat,     \
                             int width, int height))                                          \
    X(void, glActiveTexture, (unsigned int texture))                                           \
    X(void, glBindVertexArray, (unsigned int array))                                           \
    X(void, glBindBuffer, (unsigned int target, unsigned int buffer))                          \
    X(void, glGenBuffers, (int n, unsigned int* buffers))                                      \
    X(void, glDeleteBuffers, (int n, const unsigned int* buffers))                             \
    X(void, glBufferData, (unsigned int target, intptr_t size, const void* data,               \
                           unsigned int usage))                                               \
    X(const void*, glMapBufferRange, (unsigned int target, intptr_t offset, intptr_t length,   \
                                      unsigned int access))                                   \
    X(unsigned char, glUnmapBuffer, (unsigned int target))                                      \
    X(void*, glFenceSync, (unsigned int condition, unsigned int flags))                           \
    X(unsigned int, glClientWaitSync, (void* sync, unsigned int flags, uint64_t timeout))         \
    X(void, glDeleteSync, (void* sync))

#ifdef _WIN32
#define GL_CALL __stdcall /* the GL functions' calling convention there (APIENTRY) */
#else
#define GL_CALL
#endif

#define DECLARE_GL(ret, name, args) static ret(GL_CALL* name) args;
GL_FUNCTIONS(DECLARE_GL)
#undef DECLARE_GL

static bool load_gl(void) {
    bool ok = true;
#define LOAD_GL(ret, name, args)                          \
    name = (ret(GL_CALL*) args) SDL_GL_GetProcAddress(#name); \
    ok = ok && name != NULL;
    GL_FUNCTIONS(LOAD_GL)
#undef LOAD_GL
    return ok;
}

/* The GL names used (a core profile has no default objects to rely on). */
enum {
    GL_VERSION_STR = 0x1F02,
    GL_VENDOR_STR = 0x1F00,
    GL_TEXTURE_2D_ = 0x0DE1,
    GL_RGBA8 = 0x8058,
    GL_RGBA = 0x1908,
    GL_BGRA = 0x80E1,
    GL_UNSIGNED_BYTE = 0x1401,
    GL_UNSIGNED_INT_8_8_8_8_REV = 0x8367,
    GL_TEXTURE_MIN_FILTER = 0x2801,
    GL_TEXTURE_MAG_FILTER = 0x2800,
    GL_TEXTURE_WRAP_S = 0x2802,
    GL_TEXTURE_WRAP_T = 0x2803,
    GL_TEXTURE_BASE_LEVEL = 0x813C,
    GL_TEXTURE_MAX_LEVEL = 0x813D,
    GL_TEXTURE0 = 0x84C0,
    GL_PIXEL_PACK_BUFFER = 0x88EB,
    GL_STREAM_READ = 0x88E1,
    GL_MAP_READ_BIT = 0x0001,
    GL_SYNC_GPU_COMMANDS_COMPLETE = 0x9117,
    GL_SYNC_FLUSH_COMMANDS_BIT = 0x0001,
    GL_ALREADY_SIGNALED = 0x911A,
    GL_CONDITION_SATISFIED = 0x911C,
    GL_NEAREST = 0x2600,
    GL_LINEAR = 0x2601,
    GL_CLAMP_TO_EDGE = 0x812F,
    GL_FRAMEBUFFER = 0x8D40,
    GL_COLOR_ATTACHMENT0 = 0x8CE0,
    GL_FRAMEBUFFER_COMPLETE = 0x8CD5,
    GL_UNPACK_ALIGNMENT = 0x0CF5,
    GL_UNPACK_ROW_LENGTH = 0x0CF2,
    GL_PACK_ALIGNMENT = 0x0D05,
    GL_DITHER = 0x0BD0,
    GL_SCISSOR_TEST = 0x0C11,
    GL_BLEND = 0x0BE2,
    GL_DEPTH_TEST = 0x0B71
};

/* A picture the chain drew, waiting for its read-back. */
typedef struct {
    bool valid;
    int w;
    int h;
    int pbo; /* the buffer it was read into */
} drawn_picture;

static struct {
    libra_instance_t libra;
    bool library_loaded;
    bool gl_loaded;
    SDL_Window* window; /* hidden: owns the GL context */
    SDL_GLContext context;
    libra_shader_preset_t preset;
    libra_gl_filter_chain_t chain;
    unsigned int src_tex[2]; /* two source textures, used in turn: the driver never rewrites the
                                one the GPU may still be reading */
    int src_next;
    int src_w;
    int src_h;
    unsigned int dst_fbo;
    unsigned int pbo[2]; /* the read-back's pixel buffer objects: this picture into one, the
                            one before it read from the other (the GPU is done with it) */
    int pbo_next;
    int pbo_filled[2]; /* each buffer holds a picture of the current size */
    intptr_t pbo_cap;
    unsigned int dst_tex;
    int dst_w;
    int dst_h;
    drawn_picture pending; /* drawn, its read-back waiting (the next call) */
    unsigned long drawn;   /* pictures given to the window */
    unsigned long not_drawn; /* pictures it could not have (the reason said once each) */
    char said[4][256];     /* the reasons already on stderr */
    int said_n;
    SDL_Texture* texture;
    int tex_w;
    int tex_h;
    uint8_t* read_back; /* the GL read-back: RGBA rows, bottom-up */
    size_t read_back_cap;
    uint32_t* pixels;   /* turned over, ARGB, for the SDL texture */
    size_t pixels_cap;
    bool active; /* a preset is loaded and drew its last picture */
    char error[512];
    int lib_problem;       /* SLANG_LIBRARY_*: why the library could not be used */
    char lib_folder[512];  /* the program's folder, where the library is looked for first */
    char lib_detail[256];  /* the system's reason when the file was there but not opened */
    bool unsupported; /* the failure was the library or OpenGL 3.3 not being there */
    bool timeout; /* the last failure was a wait that timed out */
} g;

const char* slang_present_error(void) {
    return g.error;
}

bool slang_present_unsupported(void) {
    return g.unsupported;
}

bool slang_present_active(void) {
    return g.active;
}

bool slang_present_loaded(void) {
    return g.chain != NULL;
}

static void set_error(bool unsupported, const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(g.error, sizeof g.error, fmt, ap);
    va_end(ap);
    g.unsupported = unsupported;
}

/* A picture not drawn: counted, and its reason said once on stderr. */
static void missed(const char* why) {
    ++g.not_drawn;
    for (int i = 0; i < g.said_n; ++i) {
        if (strcmp(g.said[i], why) == 0) {
            return;
        }
    }
    if (g.said_n < (int)(sizeof g.said / sizeof g.said[0])) {
        snprintf(g.said[g.said_n], sizeof g.said[0], "%.255s", why);
        ++g.said_n;
    }
    fprintf(stderr, "shader preset: %s\n", why);
}

/* librashader's last error object as text, freed. */
static void take_libra_error(libra_error_t err) {
    if (err == NULL) {
        set_error(false, "librashader failed without a message");
        return;
    }
    char* text = NULL;
    if (g.libra.error_write(err, &text) == 0 && text != NULL) {
        set_error(false, "librashader: %s", text);
        g.libra.error_free_string(&text);
    } else {
        set_error(false, "librashader failed (error %d)", (int)g.libra.error_errno(err));
    }
    g.libra.error_free(&err);
}

/* The library, loaded at run time: on Windows the program's own folder is searched first (the
   DLL put next to the program); on Linux the program's folder is tried by its whole path first,
   kept loaded, so that the loader's plain "librashader.so" finds it; else the system's search
   (installed, LD_LIBRARY_PATH) applies. */
#ifdef _WIN32
/* Load the DLL at `path` (UTF-8), kept loaded; on failure `why` is Windows' own reason, in the
   system's language, and its number (126: a library it needs is missing; 193: not a valid DLL;
   225: blocked as a virus). */
static bool win_load(const char* path, char* why, size_t n) {
    wchar_t wpath[1024];
    if (MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, (int)(sizeof wpath / sizeof wpath[0])) == 0) {
        snprintf(why, n, "(the folder's name is too long)");
        return false;
    }
    if (LoadLibraryW(wpath) != NULL) {
        return true;
    }
    const DWORD code = GetLastError();
    wchar_t msg[256];
    char text[384] = "";
    if (FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, code, 0, msg,
                       (DWORD)(sizeof msg / sizeof msg[0]), NULL) > 0) {
        WideCharToMultiByte(CP_UTF8, 0, msg, -1, text, (int)sizeof text, NULL, NULL);
    }
    size_t len = strlen(text);
    while (len > 0 && (text[len - 1] == '\r' || text[len - 1] == '\n' || text[len - 1] == ' ')) {
        text[--len] = '\0';
    }
    /* the message's "%1" (inserts not filled in) is the file */
    const char* const at = strstr(text, "%1");
    if (at != NULL) {
        snprintf(why, n, "%.*slibrashader.dll%s (%lu).", (int)(at - text), text, at + 2, (unsigned long)code);
    } else {
        snprintf(why, n, "%s (%lu).", text, (unsigned long)code);
    }
    return false;
}
#endif

static bool load_library(void) {
#ifdef _WIN32
    const char* const name = "librashader.dll";
#else
    const char* const name = "librashader.so";
#endif
    g.lib_problem = SLANG_LIBRARY_NONE;
    g.lib_detail[0] = '\0';
    const char* base = SDL_GetBasePath();
    snprintf(g.lib_folder, sizeof g.lib_folder, "%s", base != NULL ? base : "");
#ifdef _WIN32
    /* Windows: the one beside the program, by its whole path, so that a failure can say whether
       the file is missing or was there but not opened (an antivirus, or a library it needs absent;
       SDL's error has the system's own reason). Kept loaded: the loader's plain "librashader.dll"
       then gets this same module. */
    if (base != NULL) {
        char path[1024];
        snprintf(path, sizeof path, "%s%s", base, name);
        if (SDL_GetPathInfo(path, NULL)) {
            if (!win_load(path, g.lib_detail, sizeof g.lib_detail)) {
                g.lib_problem = SLANG_LIBRARY_BLOCKED;
                set_error(true, "%s is in %s but Windows did not open it: %s", name, base, g.lib_detail);
                return false;
            }
        } else {
            g.lib_problem = SLANG_LIBRARY_MISSING;
        }
    }
#else
    if (base != NULL) {
        char path[1024];
        snprintf(path, sizeof path, "%s%s", base, name);
        /* (kept loaded for the program's life: the handle is never freed) */
        if (SDL_LoadObject(path) != NULL) {
            g.libra = librashader_load_instance();
            if (g.libra.instance_loaded) {
                g.library_loaded = true;
                return true;
            }
        }
    }
#endif
    g.libra = librashader_load_instance();
    if (!g.libra.instance_loaded) {
        /* the file opened (beside the program or found by the system) but its ABI is not this
           program's: an other version of librashader */
        if (g.lib_problem == SLANG_LIBRARY_NONE && SDL_LoadObject(name) != NULL) {
            g.lib_problem = SLANG_LIBRARY_VERSION;
            set_error(true, "%s is not the version this program was built for", name);
            return false;
        }
        g.lib_problem = SLANG_LIBRARY_MISSING;
        set_error(true, "librashader not found (%s: next to the program or in the system's search)", name);
        return false;
    }
    g.lib_problem = SLANG_LIBRARY_NONE;
    g.library_loaded = true;
    return true;
}

int slang_present_library_problem(const char** folder, const char** detail) {
    if (folder != NULL) {
        *folder = g.lib_folder;
    }
    if (detail != NULL) {
        *detail = g.lib_detail;
    }
    return g.lib_problem;
}

static const void* gl_loader(const char* name) {
    SDL_FunctionPointer fn = SDL_GL_GetProcAddress(name);
    const void* out = NULL;
    memcpy(&out, &fn, sizeof out); /* a function pointer kept as a void pointer: C has no cast for it */
    return out;
}

/* The current GL context and window, saved while ours is in use. */
static SDL_GLContext saved_context;
static SDL_Window* saved_window;

static bool context_begin(void) {
    if (g.context == NULL || g.window == NULL) {
        return false;
    }
    saved_context = SDL_GL_GetCurrentContext();
    saved_window = SDL_GL_GetCurrentWindow();
    return SDL_GL_MakeCurrent(g.window, g.context);
}

static void context_end(void) {
    SDL_GL_MakeCurrent(saved_window, saved_context);
}

/* The hidden window and its OpenGL 3.3 core context, with the GL entry points loaded. */
static bool open_context(void) {
    SDL_Window* w = SDL_CreateWindow("tg3000 shaders", 16, 16, SDL_WINDOW_HIDDEN | SDL_WINDOW_OPENGL);
    if (w == NULL) {
        set_error(true, "no OpenGL window (%s)", SDL_GetError());
        return false;
    }
    /* the highest core context the driver gives: 4.6, then 4.2 (immutable textures), then 3.3
       (the least librashader's GLSL 330 needs) */
    static const int k_versions[][2] = {{4, 6}, {4, 2}, {3, 3}};
    SDL_GLContext c = NULL;
    for (size_t i = 0; i < sizeof k_versions / sizeof k_versions[0] && c == NULL; ++i) {
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, k_versions[i][0]);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, k_versions[i][1]);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
        SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
        c = SDL_GL_CreateContext(w);
    }
    if (c == NULL) {
        SDL_DestroyWindow(w);
        set_error(true, "no OpenGL 3.3 context (%s)", SDL_GetError());
        return false;
    }
    SDL_GLContext const before = SDL_GL_GetCurrentContext();
    SDL_Window* const before_window = SDL_GL_GetCurrentWindow();
    SDL_GL_MakeCurrent(w, c);
    if (!load_gl()) {
        SDL_GL_MakeCurrent(before_window, before);
        SDL_GL_DestroyContext(c);
        SDL_DestroyWindow(w);
        set_error(true, "no OpenGL 3.3 (its functions are missing)");
        return false;
    }
    const char* version = (const char*)glGetString(GL_VERSION_STR);
    if (version == NULL) {
        SDL_GL_MakeCurrent(before_window, before);
        SDL_GL_DestroyContext(c);
        SDL_DestroyWindow(w);
        set_error(true, "no OpenGL 3.3 context (%s)", SDL_GetError());
        return false;
    }
    const char* vendor = (const char*)glGetString(GL_VENDOR_STR);
    const char* renderer = (const char*)glGetString(0x1F01); /* GL_RENDERER */
    printf("slang: OpenGL %s, %s, %s\n", version, vendor != NULL ? vendor : "?", renderer != NULL ? renderer : "?");
    fflush(stdout);
    SDL_GL_MakeCurrent(before_window, before);
    g.window = w;
    g.context = c;
    g.gl_loaded = true;
    return true;
}

static void free_texture(void) {
    if (g.texture != NULL) {
        SDL_DestroyTexture(g.texture);
        g.texture = NULL;
    }
    g.tex_w = 0;
    g.tex_h = 0;
}

static void free_gl_objects(void) {
    if (!g.gl_loaded) {
        return;
    }
    if (context_begin()) {
        if (g.src_tex[0] != 0) {
            glDeleteTextures(2, g.src_tex);
            g.src_tex[0] = 0;
            g.src_tex[1] = 0;
        }
        if (g.dst_tex != 0) {
            glDeleteTextures(1, &g.dst_tex);
        }
        if (g.dst_fbo != 0) {
            glDeleteFramebuffers(1, &g.dst_fbo);
        }
        if (g.pbo[0] != 0) {
            glDeleteBuffers(2, g.pbo);
            g.pbo[0] = 0;
            g.pbo[1] = 0;
            g.pbo_cap = 0;
            g.pbo_next = 0;
        }
        context_end();
    }
    g.dst_tex = 0;
    g.dst_fbo = 0;
    g.src_w = 0;
    g.src_h = 0;
    g.dst_w = 0;
    g.dst_h = 0;
    g.pending.valid = false;
}

static void free_chain(void) {
    /* the chain owns GL objects: freed with our context current, the window's restored */
    const bool in_context = g.gl_loaded && context_begin();
    if (g.chain != NULL) {
        if (g.library_loaded) {
            g.libra.gl_filter_chain_free(&g.chain);
        }
        g.chain = NULL;
    }
    if (g.preset != NULL) {
        if (g.library_loaded) {
            g.libra.preset_free(&g.preset);
        }
        g.preset = NULL;
    }
    if (in_context) {
        context_end();
    }
    g.active = false;
}

/* A wait timed out: the preset is dropped (its chain freed) and the game's filters draw from
   now on, the reason on stderr. */
static void preset_off(void) {
    fprintf(stderr, "shader preset: turned off (%s)\n", g.error);
    free_chain();
}

void slang_present_shutdown(void) {
    if (g.library_loaded) {
        printf("slang: %lu pictures drawn, %lu not\n", g.drawn, g.not_drawn);
        fflush(stdout);
    }
    free_chain();
    free_gl_objects();
    free_texture();
    free(g.read_back);
    g.read_back = NULL;
    g.read_back_cap = 0;
    free(g.pixels);
    g.pixels = NULL;
    g.pixels_cap = 0;
    if (g.context != NULL) {
        SDL_GL_DestroyContext(g.context);
        g.context = NULL;
    }
    if (g.window != NULL) {
        SDL_DestroyWindow(g.window);
        g.window = NULL;
    }
    g.gl_loaded = false;
    g.library_loaded = false;
    g.unsupported = false;
}

bool slang_present_load(const char* preset) {
    if (preset == NULL || preset[0] == '\0') {
        return false;
    }
    /* a path relative to the program (the menu's shipped presets, "shaders/crt/..."): found beside the
       program wherever it is started from, unless it is there relative to the current folder */
    char beside[1024];
    const bool absolute = preset[0] == '/' || preset[0] == '\\' || (preset[0] != '\0' && preset[1] == ':');
    if (!absolute && !SDL_GetPathInfo(preset, NULL)) {
        const char* base = SDL_GetBasePath();
        if (base != NULL) {
            snprintf(beside, sizeof beside, "%s%s", base, preset);
            preset = beside;
        }
    }
    free_chain();
    g.error[0] = '\0';
    g.unsupported = false;
    if (!g.library_loaded && !load_library()) {
        fprintf(stderr, "shader preset: %s\n", g.error);
        return false;
    }
    const LIBRASHADER_API_VERSION api = g.libra.instance_api_version();
    if (api != LIBRASHADER_CURRENT_VERSION) {
        set_error(false, "librashader's API version is %u, the headers' is %u", (unsigned)api,
                   (unsigned)LIBRASHADER_CURRENT_VERSION);
        fprintf(stderr, "shader preset: %s\n", g.error);
        return false;
    }
    if (!g.gl_loaded && !open_context()) {
        fprintf(stderr, "shader preset: %s\n", g.error);
        return false;
    }
    if (!context_begin()) {
        set_error(true, "the OpenGL context cannot be made current (%s)", SDL_GetError());
        fprintf(stderr, "shader preset: %s\n", g.error);
        return false;
    }
    libra_error_t err = NULL;
    libra_preset_ctx_t ctx = NULL;
    if (g.libra.preset_ctx_create(&ctx) == NULL && ctx != NULL) {
        g.libra.preset_ctx_set_core_name(&ctx, "Top Gear 3000");
        g.libra.preset_ctx_set_runtime(&ctx, LIBRA_PRESET_CTX_RUNTIME_GL_CORE);
    }
    libra_preset_opt_t popt;
    memset(&popt, 0, sizeof popt);
    popt.version = api;
    err = g.libra.preset_create_with_options(preset, &ctx, &popt, &g.preset); /* ctx is consumed */
    if (err != NULL) {
        take_libra_error(err);
        context_end();
        fprintf(stderr, "shader preset: %s\n", g.error);
        return false;
    }
    filter_chain_gl_opt_t copt;
    memset(&copt, 0, sizeof copt);
    copt.version = api;
    /* the context's own version: GLSL 330 on a 3.3 context, 460 on a 4.6 one (a 4.2 context:
       330, every shader written for 330 or above being down-converted by the library) */
    int major = 3, minor = 3;
    SDL_GL_GetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, &major);
    SDL_GL_GetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, &minor);
    copt.glsl_version = (uint16_t)(major * 100 + minor * 10);
    copt.use_dsa = major > 4 || (major == 4 && minor >= 5); /* the Direct State Access APIs: 4.5 on */
    err = g.libra.gl_filter_chain_create(&g.preset, gl_loader, &copt, &g.chain); /* the preset is consumed */
    g.preset = NULL;
    if (err != NULL) {
        take_libra_error(err);
        context_end();
        fprintf(stderr, "shader preset: %s\n", g.error);
        return false;
    }
    context_end();
    printf("slang: preset %s loaded\n", preset);
    fflush(stdout);
    return true;
}

/* The source texture at w x h (made again when the picture's size changes). */
static bool source_texture(int w, int h) {
    if (g.src_tex[0] != 0 && g.src_w == w && g.src_h == h) {
        return true;
    }
    if (g.src_tex[0] != 0) {
        glDeleteTextures(2, g.src_tex);
        g.src_tex[0] = 0;
        g.src_tex[1] = 0;
    }
    glGenTextures(2, g.src_tex);
    if (g.src_tex[0] == 0) {
        set_error(false, "no OpenGL texture for the picture");
        return false;
    }
    for (int i = 0; i < 2; ++i) {
        glBindTexture(GL_TEXTURE_2D_, g.src_tex[i]);
        /* one level only: the sampler is never incomplete (a mipmapped min filter on a texture
           without its mipmaps samples black) */
        glTexParameteri(GL_TEXTURE_2D_, GL_TEXTURE_BASE_LEVEL, 0);
        glTexParameteri(GL_TEXTURE_2D_, GL_TEXTURE_MAX_LEVEL, 0);
        glTexParameteri(GL_TEXTURE_2D_, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D_, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D_, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D_, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        if (glTexStorage2D != NULL) { /* GL 4.2+: immutable storage, one level */
            glTexStorage2D(GL_TEXTURE_2D_, 1, GL_RGBA8, w, h);
        } else {
            glTexImage2D(GL_TEXTURE_2D_, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
            glTexParameteri(GL_TEXTURE_2D_, GL_TEXTURE_MAX_LEVEL, 0);
        }
    }
    g.src_next = 0;
    g.src_w = w;
    g.src_h = h;
    return true;
}

/* The framebuffer the preset draws into, at w x h. */
static bool target(int w, int h) {
    if (g.dst_fbo != 0 && g.dst_w == w && g.dst_h == h) {
        return true;
    }
    if (g.dst_tex != 0) {
        glDeleteTextures(1, &g.dst_tex);
        g.dst_tex = 0;
    }
    if (g.dst_fbo != 0) {
        glDeleteFramebuffers(1, &g.dst_fbo);
        g.dst_fbo = 0;
    }
    glGenTextures(1, &g.dst_tex);
    glGenFramebuffers(1, &g.dst_fbo);
    if (g.dst_tex == 0 || g.dst_fbo == 0) {
        set_error(false, "no OpenGL framebuffer for the preset's output");
        return false;
    }
    glBindTexture(GL_TEXTURE_2D_, g.dst_tex);
    glTexParameteri(GL_TEXTURE_2D_, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D_, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D_, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D_, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D_, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glBindFramebuffer(GL_FRAMEBUFFER, g.dst_fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D_, g.dst_tex, 0);
    const unsigned int status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        set_error(false, "the preset's framebuffer is incomplete (0x%X)", status);
        return false;
    }
    g.dst_w = w;
    g.dst_h = h;
    return true;
}

/* The chain's last picture read into g.texture, from the pixel buffer `pbo` (the one the GL
   read-back went into), and the texture made or resized to w x h. False (the reason set) when
   the buffer cannot be read or the texture cannot be made. */
static bool read_back(SDL_Renderer* renderer, unsigned int pbo, int w, int h, bool wait) {
    const size_t bytes = (size_t)w * (size_t)h * 4u;
    if (g.texture == NULL || g.tex_w != w || g.tex_h != h) {
        free_texture();
        g.texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, w, h);
        if (g.texture == NULL) {
            set_error(false, "no SDL texture for the preset's picture (%s)", SDL_GetError());
            return false;
        }
        SDL_SetTextureScaleMode(g.texture, SDL_SCALEMODE_LINEAR);
        SDL_SetTextureBlendMode(g.texture, SDL_BLENDMODE_NONE);
        g.tex_w = w;
        g.tex_h = h;
    }
    glBindBuffer(GL_PIXEL_PACK_BUFFER, pbo);
    (void)wait;
    /* the copy into the buffer done before it is read: a fence, waited for with a timeout (a
       driver that never signals it must not stop the game) */
    void* fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    bool ready = fence == NULL;
    if (fence != NULL) {
        const unsigned int got = glClientWaitSync(fence, GL_SYNC_FLUSH_COMMANDS_BIT, 100000000ull); /* 100 ms */
        glDeleteSync(fence);
        ready = got == GL_ALREADY_SIGNALED || got == GL_CONDITION_SATISFIED;
        g.timeout = !ready;
    }
    if (!ready) {
        glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
        set_error(false, "the preset's read-back timed out");
        return false;
    }
    const uint8_t* mapped = (const uint8_t*)glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, (intptr_t)bytes, GL_MAP_READ_BIT);
    if (mapped == NULL) {
        glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
        set_error(false, "the preset's picture cannot be read back");
        return false;
    }
    /* straight from the mapped buffer into the texture's pixels, a row at a time: the GL's
       read-back is RGBA bytes (src[0] red, src[2] blue), SDL's texture ARGB8888 a word A,R,G,B,
       so red goes to bits 16-23 and blue to 0-7; the chain's result is already top-down */
    void* locked = NULL;
    int locked_pitch = 0;
    if (!SDL_LockTexture(g.texture, NULL, &locked, &locked_pitch)) {
        glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
        glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
        set_error(false, "the preset's picture cannot be uploaded (%s)", SDL_GetError());
        return false;
    }
    for (int y = 0; y < h; ++y) {
        const uint8_t* src = mapped + (size_t)y * (size_t)w * 4u;
        uint32_t* dst = (uint32_t*)((uint8_t*)locked + (size_t)y * (size_t)locked_pitch);
        for (int x = 0; x < w; ++x) {
            dst[x] = (uint32_t)src[3] << 24 | (uint32_t)src[0] << 16 | (uint32_t)src[1] << 8 | (uint32_t)src[2];
            src += 4;
        }
    }
    SDL_UnlockTexture(g.texture);
    glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    return true;
}

/* The picture drawn last time (its read-back was left to this call) read and given, or NULL.
   `same_size`: the pending picture is of this call's size, so the ring's other buffer is surely
   done with it; a new size (a resize, the first picture) is read synchronously instead. */
static SDL_Texture* flush_pending(SDL_Renderer* renderer, int out_w, int out_h, bool same_size) {
    if (!g.pending.valid) {
        return NULL;
    }
    g.pending.valid = false;
    if (out_w != g.pending.w || out_h != g.pending.h) {
        return NULL; /* the window changed size: this picture is dropped, the new one read at once */
    }
    const size_t bytes = (size_t)out_w * (size_t)out_h * 4u;
    if (bytes > g.read_back_cap) {
        uint8_t* p = (uint8_t*)realloc(g.read_back, bytes);
        if (p == NULL) {
            set_error(false, "out of memory for the read-back");
            return NULL;
        }
        g.read_back = p;
        g.read_back_cap = bytes;
    }
    const int last_pbo = g.pending.pbo; /* the buffer the waiting picture was read into */
    if (!same_size || !g.pbo_filled[last_pbo]) {
        return NULL;
    }
    if (!read_back(renderer, g.pbo[last_pbo], out_w, out_h, false)) {
        if (g.timeout) {
            preset_off();
        }
        return NULL;
    }
    g.pbo_filled[last_pbo] = 0;
    return g.texture;
}

/* The texture of the last picture read back from the GPU (SLANG_READ_MAX at most a side): the
   3D race's picture, or the larger one of the internal resolution, as ARGB. */
SDL_Texture* slang_present_draw_gpu(SDL_Renderer* renderer, SDL_Texture* picture, int out_w, int out_h,
                                   unsigned long frame) {
    if (g.chain == NULL || picture == NULL || renderer == NULL || out_w <= 0 || out_h <= 0) {
        missed("slang_present_draw_gpu: no preset, no picture or a bad size");
        return NULL;
    }
    float pw = 0.0f;
    float ph = 0.0f;
    if (!SDL_GetTextureSize(picture, &pw, &ph)) {
        set_error(false, "the picture's size cannot be read (%s)", SDL_GetError());
        missed(g.error);
        return NULL;
    }
    int w = (int)pw;
    int h = (int)ph;
    const int side = w > h ? w : h;
    if (side > SLANG_READ_MAX) { /* a whole fraction of the picture, the aspect kept */
        const int k = side / SLANG_READ_MAX + (side % SLANG_READ_MAX != 0);
        w = w / k;
        h = h / k;
    }
    if (w < 1 || h < 1) {
        return NULL;
    }
    /* the picture drawn at w x h into a target, then read back: never the 2D picture instead */
    SDL_Texture* target = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, w, h);
    if (target == NULL) {
        set_error(false, "no render target for the picture (%s)", SDL_GetError());
        missed(g.error);
        return NULL;
    }
    SDL_Texture* before = SDL_GetRenderTarget(renderer);
    SDL_Surface* read = NULL;
    if (SDL_SetRenderTarget(renderer, target)) {
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
        SDL_SetTextureScaleMode(picture, SDL_SCALEMODE_LINEAR);
        SDL_RenderTexture(renderer, picture, NULL, NULL);
        read = SDL_RenderReadPixels(renderer, NULL);
    }
    SDL_SetRenderTarget(renderer, before);
    SDL_DestroyTexture(target);
    if (read == NULL) {
        set_error(false, "the picture cannot be read back (%s)", SDL_GetError());
        missed(g.error);
        return NULL;
    }
    SDL_Surface* argb = read->format == SDL_PIXELFORMAT_ARGB8888 ? read : SDL_ConvertSurface(read, SDL_PIXELFORMAT_ARGB8888);
    SDL_Texture* out = NULL;
    if (argb != NULL) {
        out = slang_present_draw(renderer, argb->pixels, argb->w, argb->h, argb->pitch, out_w, out_h, frame);
        if (argb != read) {
            SDL_DestroySurface(argb);
        }
    }
    SDL_DestroySurface(read);
    return out;
}

SDL_Texture* slang_present_draw(SDL_Renderer* renderer, const void* argb, int w, int h, int pitch, int out_w,
                               int out_h, unsigned long frame) {
    if (g.chain == NULL || argb == NULL || w <= 0 || h <= 0 || pitch < w * 4 || out_w <= 0 || out_h <= 0
        || renderer == NULL) {
        missed("slang_present_draw: no preset, no picture or a bad size");
        return NULL;
    }
    if (!context_begin()) {
        set_error(true, "the OpenGL context cannot be made current (%s)", SDL_GetError());
        missed(g.error);
        return NULL;
    }
    /* the picture drawn last time, if this one is the same size (else read at once below) */
    const bool same_size = g.pending.valid && g.pending.w == out_w && g.pending.h == out_h;
    SDL_Texture* result = flush_pending(renderer, out_w, out_h, same_size);
    bool ok = source_texture(w, h) && target(out_w, out_h);
    if (ok) {
        g.src_next = 1 - g.src_next;
        glBindTexture(GL_TEXTURE_2D_, g.src_tex[g.src_next]);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, pitch / 4);
        glTexSubImage2D(GL_TEXTURE_2D_, 0, 0, 0, w, h, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, argb);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        libra_image_gl_t image;
        image.handle = g.src_tex[g.src_next];
        image.format = GL_RGBA8;
        image.width = (uint32_t)w;
        image.height = (uint32_t)h;
        libra_image_gl_t out;
        out.handle = g.dst_tex; /* out is the render target's texture (librashader.h: its name) */
        out.format = GL_RGBA8;
        out.width = (uint32_t)out_w;
        out.height = (uint32_t)out_h;
        libra_viewport_t viewport;
        viewport.x = 0.0f;
        viewport.y = 0.0f;
        viewport.width = (uint32_t)out_w;
        viewport.height = (uint32_t)out_h;
        frame_gl_opt_t fopt;
        memset(&fopt, 0, sizeof fopt);
        fopt.version = g.libra.instance_api_version();
        fopt.frame_direction = 1;
        fopt.total_subframes = 1;
        fopt.current_subframe = 1;
        fopt.frames_per_second = 60.0988f;
        fopt.aspect_ratio = (float)w / (float)h;
        glBindFramebuffer(GL_FRAMEBUFFER, g.dst_fbo);
        glViewport(0, 0, out_w, out_h);
        glDisable(GL_DITHER);
        glDisable(GL_SCISSOR_TEST);
        glDisable(GL_BLEND);
        glDisable(GL_DEPTH_TEST);
        libra_error_t err =
            g.libra.gl_filter_chain_frame(&g.chain, (size_t)frame, image, out, &viewport, NULL, &fopt);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        if (err != NULL) {
            take_libra_error(err);
            g.active = false;
            ok = false;
        } else {
            const int this_pbo = g.pbo_next;
            const int last_pbo = 1 - this_pbo;
            g.pbo_next = last_pbo;
            const intptr_t bytes = (intptr_t)out_w * (intptr_t)out_h * 4;
            if (bytes > g.pbo_cap) { /* the read-back's buffers, one picture each */
                if (g.pbo[0] == 0) {
                    glGenBuffers(2, g.pbo);
                }
                for (int i = 0; i < 2; ++i) {
                    glBindBuffer(GL_PIXEL_PACK_BUFFER, g.pbo[i]);
                    glBufferData(GL_PIXEL_PACK_BUFFER, bytes, NULL, GL_STREAM_READ);
                }
                glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
                g.pbo_cap = bytes;
                g.pbo_filled[0] = 0;
                g.pbo_filled[1] = 0;
            }
            glBindFramebuffer(GL_FRAMEBUFFER, g.dst_fbo);
            glBindBuffer(GL_PIXEL_PACK_BUFFER, g.pbo[this_pbo]);
                glReadPixels(0, 0, out_w, out_h, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
            glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            if (!same_size || !g.pbo_filled[last_pbo]) {
                /* nothing of this size waiting (the first picture, a new size): read it now */
                ok = read_back(renderer, g.pbo[this_pbo], out_w, out_h, true);
                result = ok ? g.texture : NULL;
                g.pbo_filled[this_pbo] = 0;
            } else {
                g.pbo_filled[this_pbo] = 1;
                g.pending.valid = true;
                g.pending.w = out_w;
                g.pending.h = out_h;
                g.pending.pbo = this_pbo;
            }
            g.active = ok;
        }
    }
    context_end();
    if (!ok) {
        missed(g.error[0] != 0 ? g.error : "the preset could not draw this picture");
        return NULL;
    }
    ++g.drawn;
    return result;
}
