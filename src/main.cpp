// Neon Boulevard: window, loading, menus, main loop and the command-line test modes.
#include "scans.h"
#include "cars.h"
#include "bot.h"
#include "render.h"
#include "people.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <mutex>
#include <thread>

static const vec3 PINK{0.74f, 0.17f, 0.12f}, TEAL{0.70f, 0.73f, 0.70f}, AMBER{0.86f, 0.64f, 0.30f}, WHITE{0.88f, 0.87f, 0.83f}, GREY{0.55f, 0.54f, 0.52f};

struct Settings {
    float sens = 5, fov = 95, volume = 8, music = 5, scale = 0, bob = 5, bright = 5; bool invert = false, retro = false, full = false;
    std::string file;
    float gamma() const { return 1 - (bright - 5) * 0.065f; }
    void load() { FILE* f = std::fopen(file.c_str(), "r"); if (!f) return; char k[32]; float v; while (std::fscanf(f, "%31s %f", k, &v) == 2) { std::string s = k; if (s == "bright") bright = clampv(v, 1.f, 10.f); else if (s == "sens") sens = clampv(v, 1.f, 20.f); else if (s == "fov") fov = clampv(v, 70.f, 120.f); else if (s == "volume") volume = clampv(v, 0.f, 10.f); else if (s == "music") music = clampv(v, 0.f, 10.f); else if (s == "scale") scale = clampv(v, 0.f, 100.f); else if (s == "bob") bob = clampv(v, 0.f, 10.f); else if (s == "invert") invert = v > 0; else if (s == "retro") retro = v > 0; else if (s == "full") full = v > 0; } std::fclose(f); }
    void save() const { FILE* f = std::fopen(file.c_str(), "w"); if (!f) return; std::fprintf(f, "sens %g\nfov %g\nvolume %g\nmusic %g\nscale %g\nbob %g\nbright %g\ninvert %d\nretro %d\nfull %d\n", sens, fov, volume, music, scale, bob, bright, invert, retro, full); std::fclose(f); }
};
enum Screen_ { SCR_TITLE, SCR_SKILL, SCR_OPTIONS, SCR_HELP, SCR_PLAY, SCR_PAUSE, SCR_WIN };
struct Cam { vec3 p; float yaw, pitch; };
// Slow drifting shots behind the title screen.
static const Cam TITLE[][2] = {{{{-58, 2.2f, -1.5f}, -88, 4}, {{-34, 2.4f, 1.0f}, -80, 3}}, {{{8, 1.7f, 9}, 35, 5}, {{-3, 2.0f, 3.5f}, 48, 6}}, {{{24, 9, 12}, 60, -8}, {{30, 11, 2}, 20, -6}}, {{{-42, 9.5f, 12}, -70, -6}, {{-36, 9, 7}, -50, -8}}, {{{56, 1.8f, 12}, 20, 6}, {{60, 2, -6}, 60, 8}}};

static double secs() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
class App {
public:
    SDL_Window* win = nullptr; SDL_GLContext gl = nullptr; Renderer ren; World world; Audio audio; TextureData tex; Game game{world, audio}; Settings cfg; Ui ui; Frame frame; Screen_ scr = SCR_TITLE, back = SCR_TITLE; int sel = 0, skillSel = 1; bool map = false, running = true, hidden = false; int W = 1280, H = 720; float t = 0;
    std::atomic<float> prog{0}; std::mutex mu; std::string stage = "Starting"; std::atomic<bool> loaded{false}; std::string cache, drawings; uint64_t buildKey = 0;  // changes with every build

    bool open(bool hide, int w, int h) {
        hidden = hide; SDL_SetAppMetadata("Neon Boulevard", "1.0", "neon.boulevard"); if (!SDL_Init(SDL_INIT_VIDEO | (hide ? 0 : SDL_INIT_AUDIO))) { std::fprintf(stderr, "SDL: %s\n", SDL_GetError()); return false; }
        char* pp = SDL_GetPrefPath("NeonBoulevard", "NeonBoulevard"); std::string dir = pp ? pp : "./"; SDL_free(pp); cfg.file = dir + "settings.txt"; cache = dir + "light.cache"; drawings = dir + "drawings.cache"; if (!hide) cfg.load();
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1); SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE); SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG); SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1); SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
        win = SDL_CreateWindow("Neon Boulevard", w, h, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | (hide ? SDL_WINDOW_HIDDEN : 0)); if (!win) { std::fprintf(stderr, "Window: %s\n", SDL_GetError()); return false; }
        gl = SDL_GL_CreateContext(win); if (!gl) { std::fprintf(stderr, "OpenGL: %s\n", SDL_GetError()); return false; } SDL_GL_SetSwapInterval(hide ? 0 : 1); std::string err; if (!ren.init(err)) { std::fprintf(stderr, "Shader: %s\n", err.c_str()); return false; }
        W = w; H = h; if (!hide) { if (cfg.full) SDL_SetWindowFullscreen(win, true); size(); } return true;
    }
    void size() { if (!hidden) SDL_GetWindowSizeInPixels(win, &W, &H); W = std::max(W, 16); H = std::max(H, 16); ui.h = 720; ui.w = 720.f * W / H; }
    void step(float p, const char* s) { prog = p; std::lock_guard<std::mutex> l(mu); stage = s; }
    void loadAll(bool sound) {
        std::thread snd; if (sound) snd = std::thread([this] { audio.synth(); }); std::thread flesh([] { carBodies(); double t0 = secs(); size_t v = 0, i = 0; for (auto& b : bodies()) { v += b.v.size(); i += size_t(b.count[0]); } if (std::getenv("NB_TIMES")) std::printf("bodies %.2fs, %zu vertices, %zu finest triangles\n", secs() - t0, v, i / 3); }); step(0.02f, "Painting textures"); if (SDL_GetSystemRAM() < 15000) TILE_SIZE = 512; if (const char* e = std::getenv("NB_TILE")) TILE_SIZE = std::atoi(e) >= 1024 ? 1024 : 512; for (const char* up : {"textures", "../textures"}) { const char* bp = SDL_GetBasePath(); std::error_code ec; const std::string d = std::string(bp ? bp : "") + up; if (std::filesystem::is_directory(d, ec)) { scanFolder(d); break; } } { const double t0 = secs(); generateTextures(tex, drawings, buildKey); if (std::getenv("NB_TIMES")) std::printf("textures %.2fs, %d surfaces of %d pixels\n", secs() - t0, int(T_COUNT), TILE_SIZE); } step(0.12f, "Pouring concrete"); buildCity(world); world.buildCollision(); step(0.16f, "Walking the block"); { std::vector<AABB> furn; for (auto& p : world.props) if (p.type != P_CRACKWALL && p.type != P_CURTAIN && p.type != P_TV && p.type != P_PC) furn.push_back(propBox(p)); world.buildNav(furn); } world.bake(tex, cache, [this](float f, const char* s) { step(0.2f + 0.78f * f, s); }); flesh.join(); if (snd.joinable()) { step(0.99f, "Tuning the synths"); snd.join(); } loaded = true;
    }
    void upload() { ren.uploadTextures(tex); for (auto* v : {&tex.tiles, &tex.norm, &tex.high, &tex.detail, &tex.signs, &tex.posters}) { v->clear(); v->shrink_to_fit(); } ren.uploadWorld(world); ren.uploadBodies(bodies()); ren.uploadBodies(carBodies());  }

    // ------------------------------------------------------------ menus
    std::vector<std::string> items() const {
        char b[96]; auto num = [&](const char* n, float v) { std::snprintf(b, sizeof b, "%s  < %g >", n, v); return std::string(b); }; auto onoff = [&](const char* n, bool v) { return std::string(n) + (v ? "  < ON >" : "  < OFF >"); };
        switch (scr) {
        case SCR_TITLE: return {"NEW GAME", "OPTIONS", "CONTROLS", "QUIT"}; case SCR_SKILL: return {"TOURIST", "LOCAL", "TOUGH CROWD", "RUSH HOUR"}; case SCR_PAUSE: return {"RESUME", "LOAD CHECKPOINT", "OPTIONS", "CONTROLS", "QUIT TO TITLE"}; case SCR_HELP: return {"BACK"}; case SCR_WIN: return {"BACK TO TITLE"};
        case SCR_OPTIONS: return {num("MOUSE SPEED", cfg.sens), num("FIELD OF VIEW", cfg.fov), num("VOLUME", cfg.volume), num("MUSIC", cfg.music), num("HEAD BOB", cfg.bob), cfg.scale < 1 ? "RENDER SCALE  < AUTO >" : num("RENDER SCALE %", cfg.scale), onoff("INVERT MOUSE", cfg.invert), onoff("1996 MODE (F2)", cfg.retro), onoff("FULL SCREEN", cfg.full), num("BRIGHTNESS", cfg.bright), "BACK"}; default: return {};
        }
    }
    float itemY(int i) const { return (scr == SCR_OPTIONS ? 216.f : scr == SCR_HELP ? 640.f : scr == SCR_WIN ? 600.f : 372.f) + i * (scr == SCR_OPTIONS ? 40.f : 48.f); }
    void grab(bool on) { SDL_SetWindowRelativeMouseMode(win, on); }
    void go(Screen_ s) { scr = s; sel = s == SCR_SKILL ? skillSel : 0; grab(s == SCR_PLAY); audio.jet(false); }
    void adjust(int i, int d) {
        auto st = [&](float& v, float by, float lo, float hi) { v = clampv(v + d * by, lo, hi); };
        switch (i) { case 0: st(cfg.sens, 0.5f, 0.5f, 20); break; case 1: st(cfg.fov, 5, 70, 120); break; case 2: st(cfg.volume, 1, 0, 10); break; case 3: st(cfg.music, 1, 0, 10); break; case 4: st(cfg.bob, 1, 0, 10); break; case 9: st(cfg.bright, 1, 1, 10); break; case 5: if (cfg.scale < 1) cfg.scale = d > 0 ? 50.f : 100.f; else { cfg.scale += d * 10.f; if (cfg.scale > 100 || cfg.scale < 40) cfg.scale = 0; } break; case 6: cfg.invert = !cfg.invert; break; case 7: cfg.retro = !cfg.retro; break; case 8: cfg.full = !cfg.full; SDL_SetWindowFullscreen(win, cfg.full); break; default: break; }
        audio.play(SN_UI, 0.5f, 1.2f); cfg.save();
    }
    void choose(int i) {
        audio.play(SN_UI, 0.7f);
        switch (scr) {
        case SCR_TITLE: if (i == 0) go(SCR_SKILL); else if (i == 1) { back = scr; go(SCR_OPTIONS); } else if (i == 2) { back = scr; go(SCR_HELP); } else running = false; break;
        case SCR_SKILL: skillSel = i; game.start(i); map = false; audio.musicOn = true; go(SCR_PLAY); break;
        case SCR_PAUSE: if (i == 0) go(SCR_PLAY); else if (i == 1) { game.load(); go(SCR_PLAY); } else if (i == 2) { back = scr; go(SCR_OPTIONS); } else if (i == 3) { back = scr; go(SCR_HELP); } else go(SCR_TITLE); break;
        case SCR_OPTIONS: if (i == 10) go(back); else adjust(i, 1); break; case SCR_HELP: go(back); break; case SCR_WIN: go(SCR_TITLE); break; default: break;
        }
    }
    void escape() { if (scr == SCR_PLAY) go(SCR_PAUSE); else if (scr == SCR_PAUSE) go(SCR_PLAY); else if (scr == SCR_OPTIONS || scr == SCR_HELP) go(back); else if (scr == SCR_SKILL || scr == SCR_WIN) go(SCR_TITLE); }
    void menu() {
        auto it = items(); if (it.empty()) return; const float C = ui.w / 2; ui.grad(0, 0, ui.w, 720, {0.010f, 0.011f, 0.018f}, {0.022f, 0.014f, 0.016f}, scr == SCR_TITLE || scr == SCR_SKILL ? 0.42f : 0.72f);
        if (scr == SCR_TITLE || scr == SCR_SKILL) { float g = 0.85f + 0.15f * std::sin(t * 2.1f) * (std::fmod(t, 7.f) < 0.12f ? 0.2f : 1.f); ui.center("NEON", C, 92, 118, PINK * g); ui.center("BOULEVARD", C, 214, 66, TEAL * g); float w = Ui::width("BOULEVARD", 66); ui.rect(C - w / 2, 292, w, 3, AMBER, 0.9f); ui.center(scr == SCR_SKILL ? "HOW ROUGH IS THE NEIGHBOURHOOD?" : "SUMMER 1996. THE NEW LANDLORD IS NOT FROM AROUND HERE.", C, 312, 15, WHITE); }
        else ui.center(scr == SCR_PAUSE ? "PAUSED" : scr == SCR_OPTIONS ? "OPTIONS" : scr == SCR_HELP ? "CONTROLS" : "BLOCK CLEARED", C, scr == SCR_WIN ? 80 : 110, 54, PINK);
        if (scr == SCR_PAUSE) ui.center(game.objective(), C, 240, 16, AMBER);
        if (scr == SCR_HELP) { static const char* K[][2] = {{"MOUSE", "LOOK AND FIRE"}, {"W A S D", "MOVE"}, {"SHIFT", "WALK"}, {"SPACE / CTRL", "JUMP / CROUCH"}, {"E", "USE DOORS, LIFTS, TOILETS, EVERYTHING"}, {"Q", "BOOT"}, {"1-7 / WHEEL", "WEAPONS"}, {"RIGHT MOUSE", "SET OFF PIPE BOMBS"}, {"R", "RELOAD"}, {"J", "JETPACK"}, {"TAB", "MAP AND OBJECTIVE"}, {"F2 / F5 / F9", "1996 MODE / SAVE / LOAD"}}; for (int i = 0; i < 12; i++) { ui.shadowText(K[i][0], C - 330, 196 + i * 35.f, 17, AMBER); ui.shadowText(K[i][1], C - 70, 196 + i * 35.f, 17, WHITE); } }
        if (scr == SCR_WIN) { auto& s = game.stats; char b[96]; const char* rank = s.kills >= s.total && s.secrets == int(game.secretFound.size()) ? "MAYOR" : s.kills > s.total * 0.8f ? "LOCAL LEGEND" : s.kills > s.total / 2 ? "GOOD NEIGHBOUR" : "JUST PASSING THROUGH"; auto row = [&](int i, const char* n, const std::string& v) { ui.shadowText(n, C - 260, 210 + i * 46.f, 24, GREY); ui.shadowText(v, C + 60, 210 + i * 46.f, 24, WHITE); }; std::snprintf(b, sizeof b, "%d:%02d", int(s.time) / 60, int(s.time) % 60); row(0, "TIME", b); std::snprintf(b, sizeof b, "%d / %d", s.kills, s.total); row(1, "KILLS", b); std::snprintf(b, sizeof b, "%d / %d", s.secrets, int(game.secretFound.size())); row(2, "SECRETS", b); std::snprintf(b, sizeof b, "%d%%", s.shots ? std::min(100, s.hits * 100 / s.shots) : 0); row(3, "ACCURACY", b); static const char* SK[] = {"TOURIST", "LOCAL", "TOUGH CROWD", "RUSH HOUR"}; row(4, "SKILL", SK[clampv(game.skill, 0, 3)]); ui.center(std::string("RANK: ") + rank, C, 470, 28, AMBER); ui.center("\"Now, about my deposit.\"", C, 530, 18, TEAL); }
        for (int i = 0; i < int(it.size()); i++) { bool on = i == sel; float sz = scr == SCR_OPTIONS ? 21.f : 27.f, y = itemY(i); if (on) { float w = Ui::width(it[size_t(i)], sz); ui.rect(C - w / 2 - 22, y - 7, w + 44, sz + 14, PINK, 0.28f + 0.08f * std::sin(t * 6)); ui.rect(C - w / 2 - 22, y - 7, 4, sz + 14, PINK); } ui.center(it[size_t(i)], C, y, sz, on ? WHITE : GREY); }
        if (scr == SCR_SKILL) { static const char* D[] = {"Fewer aliens, softer hits, free vest.", "The way it was meant to be played.", "They hit as hard as you do.", "Faster, meaner, tougher. Good luck parking."}; ui.center(D[clampv(sel, 0, 3)], C, 600, 16, AMBER); }
        if (scr == SCR_TITLE) ui.center("ARROWS OR MOUSE, ENTER TO SELECT", C, 676, 12, GREY);
    }
    void hover(float mx, float my, bool click) { int ww, wh; SDL_GetWindowSize(win, &ww, &wh); float y = my * 720 / std::max(1, wh), x = mx * ui.w / std::max(1, ww); auto it = items(); for (int i = 0; i < int(it.size()); i++) { float iy = itemY(i); if (y > iy - 8 && y < iy + 36 && std::fabs(x - ui.w / 2) < 320) { if (sel != i) { sel = i; audio.play(SN_UI, 0.25f, 1.5f); } if (click) { if (scr == SCR_OPTIONS && i < 6) adjust(i, x < ui.w / 2 ? -1 : 1); else choose(i); } return; } } }

    // ------------------------------------------------------------ frames
    void titleCam(float time) { int n = int(sizeof TITLE / sizeof TITLE[0]), i = int(time / 9) % n; float k = std::fmod(time, 9.f) / 9; const Cam &a = TITLE[i][0], &b = TITLE[i][1]; frame.eye = lerp(a.p, b.p, k); frame.yaw = lerp(a.yaw, b.yaw, k) * DEG; frame.pitch = lerp(a.pitch, b.pitch, k) * DEG; frame.roll = 0; float d = std::min(k, 1 - k) * 9; frame.flash = {}; frame.flashA = sat(1 - d * 1.6f); }
    // AUTO render scale: when frames come late the 3D picture gets a little smaller, and it grows back when there is time to spare. Text and HUD stay at full size.
    struct Pace {
        float k = 1, avg = 16.7f, age = 0, wait = 4; bool raised = false; int slow = 0;
        void frame(float dt) {
            const float ms = dt * 1000; age += dt;
            if (ms > 80) { if (++slow >= 4) { k = std::max(0.56f, k * 0.75f); slow = 0; raised = false; age = 0; avg = 16.7f; } return; }  // one is a hitch, four in a row is a card that cannot keep up
            slow = 0; avg += (ms - avg) * 0.07f;
            if (avg > 18.3f && age > 0.4f) { if (k > 0.56f) { if (raised && age < 6) wait = std::min(wait * 2, 60.f); k = std::max(0.56f, k * clampv(std::sqrt(15.8f / avg), 0.82f, 0.95f)); } raised = false; age = 0; avg = 16.7f; }
            else if (avg < 17.4f && k < 1 && age > wait) { k = std::min(1.f, k * 1.07f); raised = true; age = 0; }
            else if (raised && age > 6) { raised = false; wait = std::max(4.f, wait * 0.5f); }
        }
    } pace;
    void render(unsigned target = 0) {
        size(); frame.fov = cfg.fov; frame.retro = cfg.retro; frame.gamma = cfg.gamma(); ren.renderScale = cfg.scale >= 1 ? cfg.scale / 100 : std::min(1.f, 1440.f / H) * pace.k; ui.clear();
        if (scr == SCR_PLAY && !map) game.hud(ui, false); else if (scr == SCR_PLAY) game.hud(ui, true); else menu(); ren.draw(frame, ui, W, H, target);
    }
    // A sleeping skyline under the moon. More windows light up as the loading goes on.
    void loadingUi(float p, const std::string& s) {
        ui.clear(); const float C = ui.w / 2, G = 548; ui.grad(0, 0, ui.w, G, {0.010f, 0.011f, 0.016f}, {0.105f, 0.070f, 0.045f});
        Rng r(1996); struct B { float x, w, h; }; std::vector<B> row;
        for (int layer = 0; layer < 2; layer++) {
            row.clear(); for (float x = -20; x < ui.w + 20;) { float w = r.range(58, 128), h = layer ? r.range(90, 210) : r.range(190, 350); row.push_back({x, w, h}); x += w + (layer ? r.range(0, 26) : 0.f); }
            vec3 c = layer ? vec3{0.013f, 0.012f, 0.013f} : vec3{0.036f, 0.029f, 0.026f}, foot = layer ? vec3{0.030f, 0.022f, 0.017f} : vec3{0.080f, 0.055f, 0.037f};
            for (auto& b : row) {
                ui.grad(b.x, G - b.h, b.w, b.h, c, foot); if (r.f() < 0.4f) ui.rect(b.x + b.w * 0.3f, G - b.h - 14, 16, 14, c);
                for (float y = G - b.h + 14; y < G - 22; y += 11) for (float x = b.x + 6; x < b.x + b.w - 8; x += 9) { float k = r.f(), q = r.f(); if (k < 0.03f + 0.15f * p) ui.rect(x, y, 3.4f, 5.2f, q < 0.75f ? vec3{0.95f, 0.62f, 0.27f} : vec3{0.62f, 0.74f, 0.80f}, (layer ? 0.55f : 0.26f) * (0.25f + 0.75f * q)); }
            }
        }
        ui.grad(0, G, ui.w, 720 - G, {0.020f, 0.019f, 0.023f}, {0.006f, 0.006f, 0.009f});
        for (int i = 0; i < 46; i++) { float x = r.range(0, ui.w), w = r.range(3, 9), h = r.range(20, 90); ui.grad(x, G + 4, w, h, r.f() < 0.8f ? vec3{0.80f, 0.48f, 0.18f} : vec3{0.55f, 0.65f, 0.75f}, {0.1f, 0.06f, 0.03f}, 0.13f, 0); }
        ui.shadowText("NEON", C - Ui::width("NEON", 92) / 2, 214, 92, PINK); ui.shadowText("BOULEVARD", C - Ui::width("BOULEVARD", 52) / 2, 312, 52, TEAL);
        ui.rect(C - 260, 610, 520, 14, {0.02f, 0.02f, 0.03f}, 0.9f); ui.rect(C - 257, 613, 514 * p, 8, AMBER); ui.center(s, C, 640, 15, WHITE); if (p < 0.97f && p > 0.2f) ui.center("The first start bakes the city light. Later starts are quick.", C, 672, 11, GREY);
    }
    void loading() {
        size(); std::string s; { std::lock_guard<std::mutex> l(mu); s = stage; }
        loadingUi(prog, s); ren.drawUi(ui, W, H, 0, true); SDL_GL_SwapWindow(win);
    }
    // demo > 0: the scripted player takes over in the real window for that many seconds, then a short report is printed
    int run(float demo = 0, int skill = 1) {
        std::thread th([this] { loadAll(true); }); while (!loaded) { SDL_Event e; while (SDL_PollEvent(&e)) if (e.type == SDL_EVENT_QUIT) { std::fflush(nullptr); std::_Exit(0); } loading(); } th.join(); upload(); bool heard = audio.open(); game.start(demo > 0 ? skill : 1); game.quiet = false; go(SCR_TITLE); Bot bot; std::vector<float> ms; if (demo > 0) scr = SCR_PLAY;
        uint64_t last = SDL_GetTicksNS(); bool wasFire = false;
        while (running) {
            uint64_t now = SDL_GetTicksNS(); float dt = std::min(0.1f, float(now - last) * 1e-9f); last = now; t += dt; if (cfg.scale < 1) pace.frame(dt); Input in; float mx = 0, my = 0; SDL_Event e;
            if (demo > 0) { ms.push_back(dt * 1000); while (SDL_PollEvent(&e)) if (e.type == SDL_EVENT_QUIT || (e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_ESCAPE)) running = false; if ((demo -= dt) <= 0) running = false; }
            while (SDL_PollEvent(&e)) switch (e.type) {
                case SDL_EVENT_QUIT: running = false; break;
                case SDL_EVENT_WINDOW_FOCUS_LOST: if (scr == SCR_PLAY && !game.won) go(SCR_PAUSE); break;
                case SDL_EVENT_MOUSE_MOTION: if (scr == SCR_PLAY) { mx += e.motion.xrel; my += e.motion.yrel; } else hover(e.motion.x, e.motion.y, false); break;
                case SDL_EVENT_MOUSE_BUTTON_DOWN: if (scr != SCR_PLAY) { if (e.button.button == SDL_BUTTON_LEFT) { hover(e.button.x, e.button.y, true); wasFire = true; } } break;
                case SDL_EVENT_MOUSE_WHEEL: if (scr == SCR_PLAY && e.wheel.y != 0) in.wheel = e.wheel.y > 0 ? 1 : -1; break;
                case SDL_EVENT_KEY_DOWN: { if (e.key.repeat && scr == SCR_PLAY) break; SDL_Scancode k = e.key.scancode; if (k == SDL_SCANCODE_F2) { cfg.retro = !cfg.retro; cfg.save(); break; } if (k == SDL_SCANCODE_F11 || (k == SDL_SCANCODE_RETURN && (e.key.mod & SDL_KMOD_ALT))) { adjust(8, 1); break; } if (k == SDL_SCANCODE_ESCAPE) { escape(); break; }
                    if (scr == SCR_PLAY) { if (k == SDL_SCANCODE_E) in.use = true; else if (k == SDL_SCANCODE_Q) in.kick = true; else if (k == SDL_SCANCODE_J) in.jet = true; else if (k == SDL_SCANCODE_R) in.reload = true; else if (k == SDL_SCANCODE_F) { game.torch = !game.torch; audio.play(SN_UI, 0.35f, game.torch ? 1.9f : 1.5f); } else if (k == SDL_SCANCODE_TAB) map = !map; else if (k == SDL_SCANCODE_M) audio.musicOn = !audio.musicOn; else if (k == SDL_SCANCODE_F5) { if (game.pl.hp > 0) { game.save(); game.message("SAVED"); } } else if (k == SDL_SCANCODE_F9) game.load(); else if (k >= SDL_SCANCODE_1 && k <= SDL_SCANCODE_7) in.slot = k - SDL_SCANCODE_1; }
                    else { int n = int(items().size()); if (k == SDL_SCANCODE_UP || k == SDL_SCANCODE_W) { sel = (sel + n - 1) % n; audio.play(SN_UI, 0.3f, 1.5f); } else if (k == SDL_SCANCODE_DOWN || k == SDL_SCANCODE_S) { sel = (sel + 1) % n; audio.play(SN_UI, 0.3f, 1.5f); } else if (scr == SCR_OPTIONS && (k == SDL_SCANCODE_LEFT || k == SDL_SCANCODE_A) && sel < 9) adjust(sel, -1); else if (scr == SCR_OPTIONS && (k == SDL_SCANCODE_RIGHT || k == SDL_SCANCODE_D) && sel < 9) adjust(sel, 1); else if (k == SDL_SCANCODE_RETURN || k == SDL_SCANCODE_SPACE || k == SDL_SCANCODE_KP_ENTER) choose(sel); }
                    break; }
                default: break;
            }
            audio.master = cfg.volume / 10; audio.musicVol = cfg.music / 10; frame.clear();
            if (scr == SCR_PLAY) {
                if (!ms.empty()) { if (game.pl.hp <= 0 && game.pl.dead > 1.5f) game.retry(); int n = clampv(int(std::ceil(dt * 75)), 1, 8); for (int i = 0; i < n; i++) game.tick(bot.step(game, dt / n), dt / n); } else {
                const bool* k = SDL_GetKeyboardState(nullptr); float hx, hy; SDL_MouseButtonFlags mb = SDL_GetMouseState(&hx, &hy); float s = cfg.sens * 0.00042f; in.dyaw = -mx * s; in.dpitch = -my * s * (cfg.invert ? -1 : 1); in.fwd = k[SDL_SCANCODE_W] || k[SDL_SCANCODE_UP]; in.back = k[SDL_SCANCODE_S] || k[SDL_SCANCODE_DOWN]; in.left = k[SDL_SCANCODE_A]; in.right = k[SDL_SCANCODE_D]; if (k[SDL_SCANCODE_LEFT]) in.dyaw += dt * 2.6f; if (k[SDL_SCANCODE_RIGHT]) in.dyaw -= dt * 2.6f; in.jump = k[SDL_SCANCODE_SPACE]; in.crouch = k[SDL_SCANCODE_LCTRL] || k[SDL_SCANCODE_C]; in.walk = k[SDL_SCANCODE_LSHIFT]; in.fire = mb & SDL_BUTTON_LMASK; in.alt = mb & SDL_BUTTON_RMASK; if (wasFire) { if (!in.fire) wasFire = false; in.fire = false; }
                if (game.pl.hp <= 0 && game.pl.dead > 1.1f && in.fire) { game.retry(); wasFire = true; in.fire = false; }
                int n = clampv(int(std::ceil(dt * 75)), 1, 8); for (int i = 0; i < n; i++) { game.tick(in, dt / n); in.dyaw = in.dpitch = 0; in.use = in.kick = in.jet = in.reload = false; in.slot = -1; in.wheel = 0; }
                }
                if (game.won) { if (!ms.empty()) running = false; else go(SCR_WIN); } game.view(frame, cfg.bob / 5); audio.listener(frame.eye, frame.yaw, world, dt);
            } else if (scr == SCR_PAUSE || ((scr == SCR_OPTIONS || scr == SCR_HELP) && back == SCR_PAUSE)) { game.view(frame, cfg.bob / 5); audio.duck = 0.35f; audio.listener(frame.eye, frame.yaw, world, dt); }
            else { titleCam(t); game.time += dt; game.sceneOnly(frame); audio.duck = 0.8f; audio.listener(frame.eye, frame.yaw, world, dt); }
            render(); SDL_GL_SwapWindow(win);
        }
        if (!ms.empty()) { std::sort(ms.begin(), ms.end()); double sum = 0; for (float v : ms) sum += v; size_t n = ms.size(); std::printf("demo: %zu frames at %dx%d, %.1f fps, median %.1f ms, 99%% %.1f ms, worst %.1f ms, GL error %u, 3D at %.0f%%, sound %s, peak %.2f, rms %.3f\n", n, W, H, n * 1000 / sum, ms[n / 2], ms[n * 99 / 100], ms[n - 1], ren.glError(), ren.renderScale * 100, heard ? "on" : "no device", audio.peak, audio.mixed ? std::sqrt(audio.energy / (2.0 * audio.mixed)) : 0.0); return 0; }
        cfg.save(); return 0;
    }
    bool capture(const std::string& path) { unsigned t2 = ren.captureTarget(W, H); render(t2); return ren.saveBmp(path.c_str(), W, H); }
};

// --check: which pickups and enemies can be walked to, in the order the key cards allow.
static int check(App& a) {
    World& w = a.world; Game& g = a.game; g.start(2); a.audio.synth(); int bad = a.audio.selfTest(); static const char* PN[] = {"health", "medkit", "mega", "armor", "9mm", "shells", "belt", "rockets", "pipes", "cells", "shotgun", "chaingun", "rpg", "shrinker", "jetpack", "BLUE", "RED"};
    std::printf("quads %zu  solids %zu  lights %zu  nav %zu  props %zu  foes %zu  picks %zu  glass %zu  doors %zu\n", w.quads.size(), w.solids.size(), w.lights.size(), w.nav.size(), w.props.size(), w.spawns.size(), w.picks.size(), w.glass.size(), w.doors.size()); std::printf("faces that shared a plane: %d, still do: %d\n", w.shared, w.settle(false));
    for (int s = 0; s < 4; s++) {
        int keys = s; if (s == 3) keys = KEY_BLUE | KEY_RED; bool roof = s == 3; vec3 from = roof ? vec3{48, 30.02f, -31.5f} : w.start; if (s == 2) continue; std::vector<AABB> bl; for (auto& d : w.doors) if (d.kind == DK_LOCKED || d.kind == DK_SECRET || (d.key && !(keys & d.key))) bl.push_back({d.box.lo - vec3{0.3f, 0, 0.3f}, d.box.hi + vec3{0.3f, 0, 0.3f}}); std::vector<float> dist; w.flood(from, 1e6f, dist, &bl); std::printf("--- stage %d (%s)\n", s, s == 0 ? "no keys" : s == 1 ? "blue card" : "roof");
        // Places one can drop into from here, with no way back up by walking or jumping.
        if (s == 1) { std::vector<int> isle(w.nav.size(), -1); std::vector<int> todo; int count = 0; auto column = [&](int x, int z, auto&& f) { if (x < 0 || z < 0 || x >= NAV_NX || z >= NAV_NZ) return; const int c = z * NAV_NX + x, h = w.navHead[size_t(c)]; if (h >= 0) for (int i = 0; i < w.navCount[size_t(c)]; i++) f(h + i); };
            for (size_t i = 0; i < w.nav.size(); i++) { if (isle[i] >= 0 || dist[i] < 1e8f) continue; const int id = count++; int size = 0, first = int(i); bool in = false, out = false; todo.assign(1, int(i)); isle[i] = id; while (!todo.empty()) { const int n = todo.back(); todo.pop_back(); size++; const NavNode& a = w.nav[size_t(n)]; for (int q : a.nb) if (q >= 0 && isle[size_t(q)] < 0) { isle[size_t(q)] = id; todo.push_back(q); }
                    for (int dz = -3; dz <= 3; dz++) for (int dx = -3; dx <= 3; dx++) column(a.x + dx, a.z + dz, [&](int q) { if (dist[size_t(q)] > 1e8f) return; const vec3 A = w.navPos(n), B = w.navPos(q); const float up2 = B.y - A.y; if (up2 < -1.1f) { out = true; return; } const float top = std::max(A.y, B.y) + 0.9f; const vec3 p0{A.x, top, A.z}, p1{B.x, top, B.z}; const float l = length(p1 - p0); std::vector<AABB> hit; w.nearSolids({{A.x - 0.05f, A.y + 0.3f, A.z - 0.05f}, {A.x + 0.05f, top, A.z + 0.05f}}, hit); if (!hit.empty()) return; w.nearSolids({{B.x - 0.05f, B.y + 0.3f, B.z - 0.05f}, {B.x + 0.05f, top, B.z + 0.05f}}, hit); if (!hit.empty()) return; if (l > 0.01f) { const AABB way{vmin(p0, p1) - vec3{0.05f, 0.05f, 0.05f}, vmax(p0, p1) + vec3{0.05f, 0.05f, 0.05f}}; w.nearSolids(way, hit); if (!hit.empty()) return; for (auto& d : bl) if (d.lo.x < way.hi.x && d.hi.x > way.lo.x && d.lo.y < way.hi.y && d.hi.y > way.lo.y && d.lo.z < way.hi.z && d.hi.z > way.lo.z) return; } if (up2 > 0) in = true; if (up2 < 1.1f) out = true; }); }
                if (in && !out && size > 3) { const vec3 p = w.navPos(first); std::printf("  TRAP near %.1f %.1f %.1f, %d cells\n", p.x, p.y, p.z, size); } } }
        for (auto& p : w.picks) { bool up = p.pos.y > 25; if (up != roof) continue; int n = w.navAt(p.pos, 1.0f); if (n < 0 || dist[size_t(n)] > 1e8f) { std::printf("  pick %-8s at %.1f %.1f %.1f %s\n", PN[p.type], p.pos.x, p.pos.y, p.pos.z, n < 0 ? "NO NAV" : "unreachable"); if (s) bad++; } }
        for (auto& e : w.spawns) { bool up = e.pos.y > 25; if (up != roof) continue; int n = w.navAt(e.pos, 5); AABB b{{e.pos.x - 0.3f, e.pos.y + 0.05f, e.pos.z - 0.3f}, {e.pos.x + 0.3f, e.pos.y + ENEMIES[e.type].h, e.pos.z + 0.3f}}; if (w.boxBlocked(b)) { std::vector<AABB> hit; w.nearSolids(b, hit); std::printf("  foe %d at %.1f %.1f %.1f STARTS IN SOLID %.1f..%.1f %.1f..%.1f %.1f..%.1f\n", e.type, e.pos.x, e.pos.y, e.pos.z, hit[0].lo.x, hit[0].hi.x, hit[0].lo.y, hit[0].hi.y, hit[0].lo.z, hit[0].hi.z); } if (n < 0 || dist[size_t(n)] > 1e8f) std::printf("  foe %d at %.1f %.1f %.1f unreachable\n", e.type, e.pos.x, e.pos.y, e.pos.z); }
        for (auto& p : w.props) { (void)p; }
    }
    return bad;
}
// Sets off one effect and lets it run for a while.
struct FxViewer {
    static void play(Game& g, int what, float at, vec3 eye, vec3 p, vec3 back) {
        if (what == 0) g.explode(p, 0, 4.8f, true); else if (what == 1) g.blood(p, normalize(vec3{0.6f, 0.2f, 0.7f}), 10); else if (what == 2) g.puff(p, back, T_BRICK_RED); else if (what == 3) g.puff(p, back, T_METAL); else if (what == 7) { RayHit h; if (g.w.raycast(p, {0, -1, 0}, 4, h)) { const vec3 at0 = p - vec3{0, h.t, 0}; g.puff(at0, h.n, T_CONCRETE); g.decal(at0, h.n, 0.05f, T_BULLETHOLE, {0.5f, 0.5f, 0.5f}); } } else if (what == 6) { for (int i = 0; i < 3; i++) g.blood(p + vec3{0, 0.2f * i - 0.2f, 0}, g.rng.dir(), 24); }
        else if (what == 4) { for (int k = 0; k < 60; k++) g.part(p + vec3{0, g.rng.range(-0.6f, 0.8f), g.rng.range(-0.7f, 0.7f)}, back * g.rng.range(0.4f, 3.f) + g.rng.dir(), g.rng.range(0.8f, 1.4f), g.rng.range(0.008f, 0.040f), 0, 12, {0.75f, 0.9f, 1.0f}, 1, FX_SHARD, false); }
        else { for (int k = 0; k < 3; k++) g.projs.push_back({ProjKind(k == 2 ? PJ_SHRINK : k), p + vec3{0, 0.35f * (k - 1), 0.9f * (k - 1)}, normalize(vec3{-0.8f, 0.05f, 0.35f}) * 20, 9, 0, 0, true, -1}); g.tracers.push_back({eye + vec3{0.9f, -0.2f, 0.25f}, p + vec3{12, 0.6f, -2}, {3, 2, 0.8f}, 1, 0.012f}); }
        for (float t = 0; t < at; t += 1 / 120.f) g.fxTick(1 / 120.f);
    }
};

int main(int argc, char** argv) {
    std::string out = "shot", cams, bot, scene, poses; int w = 1280, h = 720; bool doCheck = false, retro = false, hud = false; float botT = 0, every = 0; int skill = 1; bool god = false, mapOn = false, mute = false; float demo = 0; uint32_t seed = 4242;
    float bright = 0;
    for (int i = 1; i < argc; i++) { std::string a = argv[i]; auto next = [&] { return i + 1 < argc ? std::string(argv[++i]) : std::string(); }; if (a == "--cams") cams = next(); else if (a == "--out") out = next(); else if (a == "--size") { std::sscanf(next().c_str(), "%dx%d", &w, &h); } else if (a == "--check") doCheck = true; else if (a == "--retro") retro = true; else if (a == "--bright") bright = float(std::atof(next().c_str())); else if (a == "--bot") botT = float(std::atof(next().c_str())); else if (a == "--every") every = float(std::atof(next().c_str())); else if (a == "--skill") skill = std::atoi(next().c_str()); else if (a == "--god") god = true; else if (a == "--demo") demo = float(std::atof(next().c_str())); else if (a == "--mute") mute = true; else if (a == "--map") mapOn = true; else if (a == "--scene") scene = next(); else if (a == "--pose") { if (scene.empty()) scene = "pose"; poses = next(); } else if (a == "--hud") hud = true; else if (a == "--seed") seed = uint32_t(std::atoi(next().c_str())); else if (a == "--help") { std::puts("neon-boulevard            play\n  --check                  list anything that cannot be walked to\n  --bot SECONDS [--every S --out PREFIX --skill 0-3 --god]   let the test bot play, headless\n  --cams x,y,z,yaw,pitch;...  --out PREFIX [--size WxH --retro]  save screenshots\n  --demo SECONDS [--skill 0-3 --mute]  watch the bot play in the real window"); return 0; } else { std::fprintf(stderr, "unknown option %s, try --help\n", a.c_str()); return 1; } }
    App* app = new App; App& a = *app; { const char* base = SDL_GetBasePath(); std::error_code e1, e2; const std::filesystem::path exe = std::filesystem::path(base ? base : "") / std::filesystem::path(argv[0]).filename(); const auto when = std::filesystem::last_write_time(exe, e1); const auto size = std::filesystem::file_size(exe, e2); if (!e1 && !e2) a.buildKey = uint64_t(when.time_since_epoch().count()) * 31 + size; } bool test = doCheck || !cams.empty() || botT > 0 || !scene.empty();
    if (!a.open(test, w, h)) return 1;
    if (!test) { a.audio.mute = mute; int r = a.run(demo, skill); std::fflush(nullptr); delete app; return r; }
    double t0 = secs(); a.loadAll(false); std::printf("load %.1fs\n", secs() - t0); a.upload(); a.cfg.retro = retro; if (bright > 0) a.cfg.bright = clampv(bright, 1.f, 10.f); int rc = 0;
    if (doCheck) rc = check(a);
    if (!cams.empty()) {
        a.game.start(skill); a.game.god = true; a.game.torch = std::getenv("NB_TORCH") != nullptr; if (std::getenv("NB_ALONE")) { a.world.guests.clear(); a.game.guests.clear(); } for (int i = 0; i < 30; i++) { Input in; a.game.tick(in, 1 / 60.f); } if (const char* c = std::getenv("NB_CLOCK")) a.game.time = float(std::atof(c)); int n = 0; const char* s = cams.c_str(); vec3 p; float y, q; int used;
        while (std::sscanf(s, "%f,%f,%f,%f,%f%n", &p.x, &p.y, &p.z, &y, &q, &used) == 5) { s += used; if (*s == ';') s++; a.frame.clear(); if (hud) { a.game.pl.pos = p; a.game.pl.yaw = y * DEG; a.game.pl.pitch = q * DEG; Input in; a.game.tick(in, 1 / 60.f); a.game.view(a.frame); } else { a.frame.eye = p; a.frame.yaw = y * DEG; a.frame.pitch = q * DEG; if (std::getenv("NB_BLAST")) { a.game.flashes.clear(); a.game.flashes.push_back({p + dirFromAngles(y * DEG, 0) * float(std::atof(std::getenv("NB_BLAST"))) + vec3{std::cos(y * DEG), -0.2f, -std::sin(y * DEG)} * 1.2f, {30, 16, 6}, 15, 1, 1}); } a.game.sceneOnly(a.frame); } a.scr = hud ? SCR_PLAY : SCR_WIN; if (!hud) { a.size(); a.ui.clear(); a.frame.fov = a.cfg.fov; a.frame.retro = retro; unsigned t2 = a.ren.captureTarget(w, h); a.frame.gamma = a.cfg.gamma(); a.ren.draw(a.frame, a.ui, w, h, t2); if (std::getenv("NB_TIMES") && std::getenv("NB_ROUNDS")) { std::vector<double> ms; for (int k = std::atoi(std::getenv("NB_ROUNDS")); k > 0; k--) { a.ren.finish(); const double b0 = secs(); a.frame.clear(); a.frame.eye = p; a.frame.yaw = y * DEG; a.frame.pitch = q * DEG; a.frame.fov = a.cfg.fov; a.game.sceneOnly(a.frame); a.ren.draw(a.frame, a.ui, w, h, t2); a.ren.finish(); ms.push_back((secs() - b0) * 1000); } std::sort(ms.begin(), ms.end()); if (!ms.empty()) std::printf("view %d: median %.2f ms, best %.2f ms\n", n, ms[ms.size() / 2], ms[0]); } a.ren.saveBmp((out + std::to_string(n) + ".bmp").c_str(), w, h); } else a.capture(out + std::to_string(n) + ".bmp"); n++; }
    }
    if (botT > 0) {
        Game& g = a.game; g.rng = Rng(seed); if (const char* v = std::getenv("NB_LOOK")) g.vis = Rng(unsigned(std::atoi(v))); g.start(skill); g.god = god; Bot b; b.rng = Rng(seed + 1); float next = every; double t1 = secs(), worst = 0; vec3 anchor = g.pl.pos; float still = 0; int deaths = 0, frames = 0; const float dt = 1 / 60.f; float tt = 0, lg = 0;
        while (tt < botT && !g.won) { Input in = b.step(g, dt); double s0 = secs(); g.tick(in, dt); worst = std::max(worst, secs() - s0); tt += dt; frames++; lg -= dt; if (lg <= 0) { lg = 5; std::printf("t=%5.0f %-10s pos %6.1f %5.1f %6.1f hp %3.0f ar %3.0f kills %d/%d ammo %d/%d/%d/%d stuck %.1f\n", tt, b.status.c_str(), g.pl.pos.x, g.pl.pos.y, g.pl.pos.z, g.pl.hp, g.pl.armor, g.stats.kills, g.stats.total, g.pl.ammo[1], g.pl.ammo[2], g.pl.ammo[3], g.pl.ammo[4], b.stuck); } if (length(g.pl.pos - anchor) > 2.5f) { anchor = g.pl.pos; still = 0; } else if ((still += dt) > 45) { std::printf("  STALLED at %.1f %.1f %.1f going for %s, goal %.1f %.1f %.1f\n", anchor.x, anchor.y, anchor.z, b.status.c_str(), b.goal.x, b.goal.y, b.goal.z); std::printf("  %s\n", b.note.c_str()); std::printf("  height %.2f crouched %d ground %d vel %.2f %.2f %.2f\n", g.pl.height, g.pl.crouched, g.pl.ground, g.pl.vel.x, g.pl.vel.y, g.pl.vel.z); auto near = [&](const std::vector<AABB>& v, const char* n) { for (auto& d : v) if (d.lo.x < g.pl.pos.x + 0.45f && d.hi.x > g.pl.pos.x - 0.45f && d.lo.z < g.pl.pos.z + 0.45f && d.hi.z > g.pl.pos.z - 0.45f && d.lo.y < g.pl.pos.y + 1.9f && d.hi.y > g.pl.pos.y + 0.02f) std::printf("  near %s %.2f %.2f %.2f .. %.2f %.2f %.2f\n", n, d.lo.x, d.lo.y, d.lo.z, d.hi.x, d.hi.y, d.hi.z); }; near(a.world.solids, "wall"); near(a.world.dyn, "object"); break; }
            if (g.pl.hp <= 0 && g.pl.dead > 1) { deaths++; std::printf("  died at %.0f, checkpoint\n", tt); g.retry(); if (deaths > 25) break; }
            if (every > 0 && tt >= next) { next += every; a.scr = SCR_PLAY; a.map = mapOn; a.frame.clear(); g.view(a.frame); a.capture(out + std::to_string(int(tt * 10)) + ".bmp"); } }
        std::printf("bot: %s  t=%.0f  kills %d/%d  secrets %d  deaths %d  sim %.2f ms avg, %.1f ms worst\n", g.won ? "FINISHED" : "not finished", tt, g.stats.kills, g.stats.total, g.stats.secrets, deaths, (secs() - t1) * 1000 / std::max(1, frames), worst * 1000); rc = g.won ? 0 : 2;
    }
    if (scene == "bench") { // GPU cost of a busy street view at full resolution
        a.game.start(1); for (int i = 0; i < 40; i++) a.game.tick(Input(), 1 / 60.f); const Cam C[] = {{{-50, 1.8f, 0}, -90, 0}, {{20, 1.8f, 6}, 45, 0}, {{-30, 1.8f, 1}, -88, 0}, {{44, 32, -24}, 60, -5}, {{-5, 1.8f, -13}, 0, 0}};
        for (auto& c : C) { a.frame.clear(); a.frame.eye = c.p; a.frame.yaw = c.yaw * DEG; a.frame.pitch = c.pitch * DEG; double b0 = secs(); a.game.sceneOnly(a.frame); double b1 = secs(); a.scr = SCR_WIN; unsigned px = a.ren.captureTarget(a.W, a.H); a.render(px); a.ren.finish(); double best = 1e9, from = secs(); while (secs() - from < 1.6) { double b2 = secs(); for (int i = 0; i < 20; i++) a.render(px); a.ren.finish(); best = std::min(best, (secs() - b2) * 50); }  /* long enough for the graphics chip to reach full speed */ std::printf("view %.0f,%.0f: build %.2f ms, frame %.2f ms, %zu dynamic verts\n", c.p.x, c.p.z, (b1 - b0) * 1000, best, a.frame.solid.v.size()); }
    } else if (scene == "guns") { Game& g = a.game; g.start(1); g.foes.clear(); g.pl.pos = {-30, 0.03f, 1}; g.pl.yaw = -88 * DEG; g.pl.fuel = 60; for (int k = 0; k < W_COUNT; k++) { g.pl.has[k] = true; g.pl.ammo[k] = 20; } int n = 0; a.scr = SCR_PLAY; for (int k = 0; k < W_COUNT; k++) for (int f = 0; f < 2; f++) { Input in; in.slot = k; g.tick(in, 1 / 60.f); in.slot = -1; for (int i = 0; i < 70; i++) g.tick(in, 1 / 60.f); g.msgT = g.capT = 0; if (f) { if (k == W_BOOT) { in.kick = true; g.tick(in, 1 / 60.f); in.kick = false; for (int i = 0; i < 7; i++) g.tick(in, 1 / 60.f); } else { in.fire = true; int c = k == W_CHAINGUN ? 30 : 1; for (int i = 0; i < c || (k == W_CHAINGUN && g.pl.sinceFire > 0.02f && i < 60); i++) g.tick(in, 1 / 60.f); if (k == W_PIPE) for (int i = 0; i < 40; i++) g.tick(Input(), 1 / 60.f); } } a.frame.clear(); g.view(a.frame); a.capture(out + std::to_string(n++) + ".bmp"); } }
    else if (scene == "pose") {  // --pose "type,turn,distance,eye height,look height,step,speed,attack,dead,heading,aim;..." one creature under a street lamp. For the dead: step is the height of the shot, heading where it came from. An attack of 2 or more is a hit that many seconds after 2.
        Game& g = a.game; g.start(1); auto all = g.foes; int n = 0, used; const char* s = poses.c_str(); int t; float v[10];
        while (std::sscanf(s, "%d,%f,%f,%f,%f,%f,%f,%f,%f%n", &t, v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6, v + 7, &used) == 9) {
            s += used; v[8] = v[9] = 0; if (*s == ',' && std::sscanf(s, ",%f%n", v + 8, &used) == 1) { s += used; if (*s == ',' && std::sscanf(s, ",%f%n", v + 9, &used) == 1) s += used; } if (*s == ';') s++; g.foes.clear(); for (auto& e : all) if (e.type == t) { auto q = e; q.pos = {-25.5f, t == E_WATCHER ? 1.0f : 0.03f, 1.5f}; q.yaw = 90 * DEG + v[0] * DEG; q.move = v[5]; q.attack = v[6]; q.aim = v[9]; q.gait = {}; q.gait.raise = v[6] > 0 ? 1.f : 0.f;
                { const float dt = 1 / 120.f, a = q.yaw + v[8], sp = v[5] * ENEMIES[t].speed; const vec3 to = q.pos, vel{-std::sin(a) * sp, 0, -std::cos(a) * sp}; vec3 at = to; const float want = v[4] / (2 * PI) - std::floor(v[4] / (2 * PI));
                  if (v[7] <= 0) { for (int k = 0; k < 1200; k++) { at += vel * dt; const float was = q.gait.phase; gaitTick(g.w, q.gait, q.type, at, q.yaw, vel, q.scale, true, dt); if (k > 240 && (sp <= 0 || (was <= want && q.gait.phase >= want) || (was > q.gait.phase && (want >= was || want <= q.gait.phase)))) break; } for (auto& f : q.gait.foot) f.at += to - at; if (v[6] >= 1) q.gait.kick = 0.8f; if (v[6] >= 2) { q.attack = 0; q.gait.kick = 0; q.pain = q.gait.hurt = 1 - (v[6] - 2) * 2.2f; const mat4 in = mRotY(-q.yaw); const vec3 dir{std::sin(q.yaw + v[8]), 0, std::cos(q.yaw + v[8])}; gaitHit(q.gait, in.pt(vec3{0.12f, 1.45f - ENEMIES[t].h * 0.45f, 0} - dir * 0.2f), in.pt(dir) * 14.f); for (float k = 0; k < v[6] - 2; k += dt) gaitTick(g.w, q.gait, q.type, q.pos, q.yaw, {}, q.scale, true, dt); } } }
                g.foes.push_back(q); if (v[7] > 0) { Enemy& d = g.foes.back(); gaitTick(g.w, d.gait, d.type, d.pos, d.yaw, {}, 1, true, 0.01f); const vec3 dir{std::sin(d.yaw + v[8]), 0, std::cos(d.yaw + v[8])}; d.phase = v[6]; d.vel = dirFromAngles(d.yaw, 0) * (v[5] * ENEMIES[t].speed); d.hp = 5; d.attack = 0.3f; g.hurt(0, 12, dir, d.pos + vec3{0, v[4], 0} - dir * 0.2f, false); for (float k = 0; k < v[7]; k += 1 / 60.f) { ragTick(g.w, d.rag, d.type, 1 / 60.f); d.t += 1 / 60.f; } g.parts.clear(); g.tracers.clear(); g.picks.clear(); d.flash = 0; if (d.rag.on) d.pos = {d.rag.p[R_WAIST].x, d.pos.y, d.rag.p[R_WAIST].z}; }
                a.frame.clear(); a.frame.eye = {g.foes[0].pos.x - v[1], v[2], g.foes[0].pos.z}; a.frame.yaw = -90 * DEG; a.frame.pitch = std::atan2(v[3] - v[2], v[1]); a.frame.fov = 50; g.sceneOnly(a.frame); if (std::getenv("NB_LAMP")) { a.frame.lights.resize(std::min<size_t>(a.frame.lights.size(), 22)); a.frame.lights.push_back({{-28.5f, 3.0f, 0.0f}, 12, vec3{1, 0.9f, 0.75f} * 6}); a.frame.lights.push_back({{-26.5f, 2.2f, 5.0f}, 12, vec3{0.6f, 0.75f, 1} * 5}); } a.size(); a.ui.clear(); unsigned px = a.ren.captureTarget(w, h); a.ren.draw(a.frame, a.ui, w, h, px); a.ren.saveBmp((out + std::to_string(n++) + ".bmp").c_str(), w, h); break; }
        }
    }
    else if (scene == "people") {  // --pose "look,act,turn,distance,eye height,look height,time,duck;..." one of the townspeople under a street lamp
        Game& g = a.game; g.start(1); g.foes.clear(); int n = 0, used; const char* s = poses.c_str(); float v[8]; const auto all = a.world.guests; a.world.guests.assign(1, GuestDef{}); g.guests.assign(1, Guest{});
        while (std::sscanf(s, "%f,%f,%f,%f,%f,%f,%f,%f%n", v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6, v + 7, &used) == 8) {
            s += used; if (*s == ';') s++; a.world.guests[0] = {{-25.5f, 0.03f, 1.5f}, 90 * DEG + v[2] * DEG, int(v[0]), int(v[1])}; g.guests[0].duck = v[7]; g.time = v[6];
            a.frame.clear(); a.frame.eye = {-25.5f - v[3], v[4], 1.5f}; a.frame.yaw = -90 * DEG; a.frame.pitch = std::atan2(v[5] - v[4], v[3]); a.frame.fov = 50; g.sceneOnly(a.frame); if (std::getenv("NB_LAMP")) { a.frame.lights.resize(std::min<size_t>(a.frame.lights.size(), 22)); a.frame.lights.push_back({{-28.5f, 3.0f, 0.0f}, 12, vec3{1, 0.9f, 0.75f} * 6}); a.frame.lights.push_back({{-26.5f, 2.2f, 5.0f}, 12, vec3{0.6f, 0.75f, 1} * 5}); }
            a.size(); a.ui.clear(); unsigned px = a.ren.captureTarget(w, h); a.ren.draw(a.frame, a.ui, w, h, px); a.ren.saveBmp((out + std::to_string(n++) + ".bmp").c_str(), w, h);
        }
    }
    else if (scene == "fx") {  // --pose "what,seconds after,distance;..."  what: 0 blast, 1 hit on flesh, 2 shot into brick, 3 into metal, 4 glass, 5 bolts and tracers, 6 kill
        Game& g = a.game; g.start(1); g.foes.clear(); const char* s = poses.c_str(); int n = 0, used = 0, what; float at, dist;
        while (std::sscanf(s, "%d,%f,%f%n", &what, &at, &dist, &used) == 3) {
            s += used; if (*s == ';') s++; g.parts.clear(); g.decals.clear(); g.tracers.clear(); g.projs.clear(); g.flashes.clear(); g.gibs.clear(); const vec3 eye{-30, 1.6f, 1.5f}, p = eye + vec3{dist, what == 0 ? -0.6f : -0.15f, 0}, back{-1, 0, 0};
            FxViewer::play(g, what, at, eye, p, back);
            a.frame.clear(); a.frame.eye = eye; a.frame.yaw = -90 * DEG; a.frame.pitch = -0.05f; a.frame.fov = 75; a.frame.time = at; g.sceneOnly(a.frame); a.size(); a.ui.clear(); unsigned px = a.ren.captureTarget(w, h); a.ren.draw(a.frame, a.ui, w, h, px); a.ren.saveBmp((out + std::to_string(n++) + ".bmp").c_str(), w, h);
        }
    }
    else if (scene == "foes") { // every enemy up close under a street lamp, three-quarter front and side
        Game& g = a.game; g.start(1); auto all = g.foes; g.foes.clear(); int n = 0; for (int t = 0; t < 5; t++) for (float turn : {0.5f, 1.7f}) { g.foes.clear(); for (auto& e : all) if (e.type == t) { auto q = e; bool big = t == E_BOSS; q.pos = {-25.5f, t == E_WATCHER ? 1.0f : 0.03f, 1.5f}; q.yaw = 88 * DEG + turn; q.walk = 1.1f; q.move = 0.6f; q.aim = 0; g.foes.push_back(q); a.frame.clear(); a.frame.eye = {big ? -32.f : -28.6f, 1.5f, 1.5f}; a.frame.yaw = -90 * DEG; a.frame.pitch = big ? 0.12f : t == E_CRAWLER ? -0.33f : -0.13f; a.frame.fov = 75; g.sceneOnly(a.frame); a.size(); a.ui.clear(); unsigned px = a.ren.captureTarget(w, h); a.ren.draw(a.frame, a.ui, w, h, px); a.ren.saveBmp((out + std::to_string(n++) + ".bmp").c_str(), w, h); break; } }
    } else if (!scene.empty()) { a.game.start(1); a.t = 3; for (auto& [n, s] : std::vector<std::pair<std::string, Screen_>>{{"title", SCR_TITLE}, {"skill", SCR_SKILL}, {"options", SCR_OPTIONS}, {"help", SCR_HELP}, {"win", SCR_WIN}, {"map", SCR_PLAY}}) { a.scr = s; a.map = n == "map"; a.frame.clear(); if (n == "map") a.game.view(a.frame); else { a.titleCam(12); a.game.sceneOnly(a.frame); } a.capture(out + n + ".bmp"); }
        a.size(); a.loadingUi(0.7f, "BAKING LIGHT"); unsigned px = a.ren.captureTarget(w, h); a.ren.drawUi(a.ui, w, h, px, true); a.ren.saveBmp((out + "zload.bmp").c_str(), w, h);
    }
    std::fflush(nullptr); std::_Exit(rc);
}
