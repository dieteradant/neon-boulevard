// The few SDL calls the game makes, without a window: the picture goes to memory on the graphics card through EGL.
// For test machines that have no screen. Frames still come at 60 a second unless NB_VSYNC=0.
#include <SDL3/SDL.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GL/gl.h>
#include <unistd.h>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

struct SDL_Window { int w, h; };
struct SDL_AudioStream { SDL_AudioStreamCallback cb; void* ud; std::recursive_mutex lock; std::atomic<bool> play{false}, stop{false}; std::thread th; };
static std::string err; static SDL_Window win; static EGLDisplay dpy = EGL_NO_DISPLAY; static EGLSurface surf = EGL_NO_SURFACE; static bool paced = false;
using Clock = std::chrono::steady_clock;
static bool fail(const char* what) { char b[160]; std::snprintf(b, sizeof b, "%s (EGL 0x%x)", what, unsigned(eglGetError())); err = b; return false; }

extern "C" {
const char* SDL_GetError(void) { return err.c_str(); }
bool SDL_SetAppMetadata(const char*, const char*, const char*) { return true; }
bool SDL_Init(SDL_InitFlags) { return true; }
void SDL_free(void* p) { std::free(p); }
int SDL_GetSystemRAM(void) { return int(double(sysconf(_SC_PHYS_PAGES)) * double(sysconf(_SC_PAGESIZE)) / 1048576); }
char* SDL_GetPrefPath(const char* org, const char* app) {
    const char* x = std::getenv("XDG_DATA_HOME"); const char* h = std::getenv("HOME"); std::string d = x && *x ? std::string(x) : std::string(h ? h : ".") + "/.local/share";
    d += std::string("/") + org + "/" + app + "/"; std::error_code e; std::filesystem::create_directories(d, e); return strdup(d.c_str());
}
const char* SDL_GetBasePath(void) { static std::string b; std::error_code e; b = std::filesystem::read_symlink("/proc/self/exe", e).parent_path().string() + "/"; return b.c_str(); }
Uint64 SDL_GetTicksNS(void) { static const auto t0 = Clock::now(); return Uint64(std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - t0).count()); }

SDL_Window* SDL_CreateWindow(const char*, int w, int h, SDL_WindowFlags) { win = {w, h}; return &win; }
bool SDL_SetWindowFullscreen(SDL_Window*, bool) { return true; }
bool SDL_SetWindowRelativeMouseMode(SDL_Window*, bool) { return true; }
bool SDL_GetWindowSize(SDL_Window* s, int* w, int* h) { *w = s->w; *h = s->h; return true; }
bool SDL_GetWindowSizeInPixels(SDL_Window* s, int* w, int* h) { return SDL_GetWindowSize(s, w, h); }
bool SDL_PollEvent(SDL_Event*) { return false; }
const bool* SDL_GetKeyboardState(int* n) { static const bool k[SDL_SCANCODE_COUNT] = {}; if (n) *n = SDL_SCANCODE_COUNT; return k; }
SDL_MouseButtonFlags SDL_GetMouseState(float* x, float* y) { if (x) *x = 0; if (y) *y = 0; return 0; }

bool SDL_GL_SetAttribute(SDL_GLAttr, int) { return true; }
bool SDL_GL_SetSwapInterval(int n) { const char* v = std::getenv("NB_VSYNC"); paced = n > 0 && !(v && *v == '0'); return true; }
SDL_GLContext SDL_GL_CreateContext(SDL_Window* s) {
    auto devices = PFNEGLQUERYDEVICESEXTPROC(eglGetProcAddress("eglQueryDevicesEXT")); auto display = PFNEGLGETPLATFORMDISPLAYEXTPROC(eglGetProcAddress("eglGetPlatformDisplayEXT"));
    if (!devices || !display) { fail("no EGL devices"); return nullptr; }
    EGLDeviceEXT dev[8]; EGLint n = 0; devices(8, dev, &n);
    for (int i = 0; i < n && dpy == EGL_NO_DISPLAY; i++) { EGLDisplay d = display(EGL_PLATFORM_DEVICE_EXT, dev[i], nullptr); if (d != EGL_NO_DISPLAY && eglInitialize(d, nullptr, nullptr)) dpy = d; }
    if (dpy == EGL_NO_DISPLAY) { fail("no graphics card answers"); return nullptr; }
    eglBindAPI(EGL_OPENGL_API); EGLConfig cfg; const EGLint want[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_DEPTH_SIZE, 24, EGL_NONE};
    if (!eglChooseConfig(dpy, want, &cfg, 1, &n) || n < 1) { fail("no picture format"); return nullptr; }
    const EGLint size[] = {EGL_WIDTH, s->w, EGL_HEIGHT, s->h, EGL_NONE}; surf = eglCreatePbufferSurface(dpy, cfg, size); if (surf == EGL_NO_SURFACE) { fail("no picture memory"); return nullptr; }
    const EGLint ver[] = {EGL_CONTEXT_MAJOR_VERSION, 4, EGL_CONTEXT_MINOR_VERSION, 1, EGL_CONTEXT_OPENGL_PROFILE_MASK, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT, EGL_CONTEXT_OPENGL_FORWARD_COMPATIBLE, EGL_TRUE, EGL_NONE};
    EGLContext c = eglCreateContext(dpy, cfg, EGL_NO_CONTEXT, ver); if (c == EGL_NO_CONTEXT || !eglMakeCurrent(dpy, surf, surf, c)) { fail("no OpenGL 4.1"); return nullptr; }
    if (std::getenv("NB_TIMES")) std::printf("drawing on %s, OpenGL %s\n", (const char*)glGetString(GL_RENDERER), (const char*)glGetString(GL_VERSION));
    return SDL_GLContext(c);
}
bool SDL_GL_SwapWindow(SDL_Window*) {
    glFinish(); if (!paced) return true;
    static auto next = Clock::now(); const auto tick = std::chrono::nanoseconds(16666667); const auto now = Clock::now();
    next += tick; if (next < now) next += tick * ((now - next) / tick + 1);  // a late frame waits for the next refresh, as on a screen
    std::this_thread::sleep_until(next); return true;
}

SDL_AudioStream* SDL_OpenAudioDeviceStream(SDL_AudioDeviceID, const SDL_AudioSpec* spec, SDL_AudioStreamCallback cb, void* ud) {
    auto* a = new SDL_AudioStream; a->cb = cb; a->ud = ud; const int rate = spec->freq, frame = spec->channels * 4;
    a->th = std::thread([a, rate, frame] { auto next = Clock::now(); while (!a->stop) { if (a->play) { std::lock_guard<std::recursive_mutex> g(a->lock); a->cb(a->ud, a, rate / 100 * frame, rate / 100 * frame); } next += std::chrono::milliseconds(10); std::this_thread::sleep_until(next); } });
    return a;
}
bool SDL_ResumeAudioStreamDevice(SDL_AudioStream* a) { a->play = true; return true; }
bool SDL_PutAudioStreamData(SDL_AudioStream*, const void*, int) { return true; }
bool SDL_LockAudioStream(SDL_AudioStream* a) { a->lock.lock(); return true; }
bool SDL_UnlockAudioStream(SDL_AudioStream* a) { a->lock.unlock(); return true; }
void SDL_DestroyAudioStream(SDL_AudioStream* a) { a->stop = true; a->th.join(); delete a; }

SDL_Surface* SDL_CreateSurfaceFrom(int w, int h, SDL_PixelFormat f, void* px, int pitch) { auto* s = static_cast<SDL_Surface*>(std::calloc(1, sizeof(SDL_Surface))); s->w = w; s->h = h; s->format = f; s->pixels = px; s->pitch = pitch; return s; }
void SDL_DestroySurface(SDL_Surface* s) { std::free(s); }
bool SDL_SaveBMP(SDL_Surface* s, const char* path) {  // 24 bits, bottom row first
    const int row = (s->w * 3 + 3) & ~3; const Uint32 body = Uint32(row) * Uint32(s->h); std::vector<unsigned char> o(54 + size_t(body), 0); auto p32 = [&](int at, Uint32 v) { for (int i = 0; i < 4; i++) o[size_t(at + i)] = (unsigned char)(v >> (8 * i)); };
    o[0] = 'B'; o[1] = 'M'; p32(2, 54 + body); p32(10, 54); p32(14, 40); p32(18, Uint32(s->w)); p32(22, Uint32(s->h)); o[26] = 1; o[28] = 24; p32(34, body);
    for (int y = 0; y < s->h; y++) { const unsigned char* in = static_cast<const unsigned char*>(s->pixels) + size_t(y) * size_t(s->pitch); unsigned char* out = &o[54 + size_t(s->h - 1 - y) * size_t(row)]; for (int x = 0; x < s->w; x++) { out[x * 3] = in[x * 4 + 2]; out[x * 3 + 1] = in[x * 4 + 1]; out[x * 3 + 2] = in[x * 4]; } }
    FILE* f = std::fopen(path, "wb"); if (!f) { err = "cannot write the picture"; return false; } bool ok = std::fwrite(o.data(), 1, o.size(), f) == o.size(); return std::fclose(f) == 0 && ok;
}
}
