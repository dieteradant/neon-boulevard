#include "textures.h"
#include "scans.h"
#include "cars.h"
#include <cstdio>
#include <cstring>
#include <random>

// Alpha encoding used by the shaders: 0 = hole, 0.5 = solid, 0.5..1 = emissive strength.
namespace {

void metalBase(Img& m, vec3 c, float streak) {
    for (int y = 0; y < m.h; y++) for (int x = 0; x < m.w; x++) m.at(x, y) = {c * (1 + streak * (vnoise(x * 0.5f, y / 32.f, 128, m.seed) - 0.5f)), 0.5f};
    m.grain(0.1f, 4);
}
void carpet(Img& m, vec3 a) { m.fill(a); m.speckle(0.25f); m.grain(0.08f, 8); }

static float speck(float x, float y, uint32_t s) { int i = int(std::floor(x)), j = int(std::floor(y)); float u = x - i, v = y - j; return lerp(lerp(hashf(i, j, s), hashf(i + 1, j, s), u), lerp(hashf(i, j + 1, s), hashf(i + 1, j + 1, s), u), v); }
// Spray paint: soft edged letters, a darker outline, drips.
// Lettering from a spray can: a wandering hand, uneven cover, a halo of fine drops and paint that ran. fat = half the width of the stroke, in letter heights.
static void spray(Img& m, const char* t, float x0, float y0, float size, float rise, float fat, vec3 fill, vec3 line, uint32_t seed) {
    Rng r(seed); const BigFont& f = bigFont(); std::vector<float> D(m.p.size(), 1e9f); float x = x0; int n = 0;
    for (const char* c = t; *c; c++, n++) {
        const int g = BigFont::index(*c); const float k = size * r.range(0.92f, 1.12f), a = rise + r.range(-0.07f, 0.07f), ca = std::cos(a), sa = std::sin(a), sh = 0.16f + r.range(-0.05f, 0.05f), oy = y0 + (x - x0) * rise + r.range(-0.05f, 0.05f) * size;
        for (int py = 0; py < m.h; py++) for (int px = 0; px < m.w; px++) { const float wx = (vnoise(px * 0.05f, py * 0.05f, 64, seed + 5) - 0.5f) * size * 0.07f, wy = (vnoise(px * 0.05f, py * 0.05f, 64, seed + 6) - 0.5f) * size * 0.07f; const float dx = px + wx - x, dy = py + wy - oy, v = (-dx * sa + dy * ca) / k, u = (dx * ca + dy * sa) / (k * 0.86f) + (v - 0.5f) * sh; if (u < -0.6f || u > 1.6f || v < -0.6f || v > 1.6f) continue; float& d = D[size_t(py) * m.w + px]; d = std::min(d, f.exact(g, u, v) * k); }
        x += k * 0.86f * (fat > 0.08f ? 0.84f : 0.80f);
    }
    const float R = fat * size, edge = fat > 0.08f ? size * 0.034f : 0.f; auto put = [&](int px, int py, vec3 c) { if (px >= 0 && py >= 0 && px < m.w && py < m.h) m.p[size_t(py) * m.w + px] = {c, 0.5f}; };
    for (int py = 0; py < m.h; py++) for (int px = 0; px < m.w; px++) {
        const float d = D[size_t(py) * m.w + px], h = hashf(px, py, seed + 40), cover = 0.72f + 0.45f * vnoise(px * 0.09f, py * 0.03f, 64, seed + 8);
        if (d < R - edge) put(px, py, fill * (cover * (1 - 0.10f * h)));
        else if (d < R + edge + (h - 0.5f) * 1.6f) put(px, py, line);
        else { const float o = (d - R - edge) / (size * 0.10f); if (h < 0.20f * std::exp(-o * 2.4f)) put(px, py, line * (0.9f + 0.3f * h)); }
    }
    for (int i = 0; i < 5 + n; i++) for (int tries = 0; tries < 60; tries++) {  // runs start under the lower edge of a stroke
        const int px = r.irange(4, m.w - 5), py = r.irange(4, m.h - 40); if (D[size_t(py) * m.w + px] > R + edge || D[size_t(py + 3) * m.w + px] < R + edge) continue;
        const int len = r.irange(8, int(size * 0.55f)); const float w0 = r.range(0.7f, 1.5f); for (int k = 0; k < len; k++) { const float w = w0 * (1 - 0.45f * k / len); for (int e = int(-w); e <= int(w); e++) put(px + e, py + k, line); } for (int e = -1; e <= 1; e++) for (int q = 0; q < 3; q++) put(px + e, py + len + q, line); break;
    }
}
void paintTile(int id, Img& m) {
    switch (id) {
    case T_CARPET_ARCADE: { carpet(m, {0.085f, 0.080f, 0.105f});  // confetti pattern, trodden grey
        for (int i = 0; i < 190; i++) { static const vec3 INK[4] = {{0.34f, 0.10f, 0.09f}, {0.08f, 0.20f, 0.22f}, {0.32f, 0.24f, 0.09f}, {0.17f, 0.10f, 0.24f}}; const vec3 c = INK[m.rng.irange(0, 3)] * m.rng.range(0.9f, 1.9f); const float x = m.rng.range(4, 252), y = m.rng.range(4, 252), a = m.rng.range(0, 6.28f), l = m.rng.range(1.5f, 4.5f); if (i % 5 == 0) m.disc(x, y, 1.6f, c, 0.5f); else m.line(x - l * std::cos(a), y - l * std::sin(a), x + l * std::cos(a), y + l * std::sin(a), 1.7f, c, 0.5f); }
        m.speckle(0.35f); break; }
    case T_LIGHT_PANEL: m.fill({0.92f, 0.96f, 1.0f}, 1.0f); m.frame(0, 0, 256, 256, 14, {0.6f, 0.62f, 0.65f}); for (int i = 1; i < 4; i++) m.rect(i * 64 - 2, 14, i * 64 + 2, 242, {0.75f, 0.8f, 0.85f}, 0.8f); break;
    case T_LIGHT_WARM: m.fill({1.0f, 0.82f, 0.52f}, 1.0f); m.frame(0, 0, 256, 256, 10, {0.5f, 0.4f, 0.25f}); break;
    case T_DOOR_GLASS: m.fill({0, 0, 0}, 0.0f); m.frame(0, 0, 256, 256, 20, {0.62f, 0.64f, 0.68f}); m.rect(0, 122, 256, 138, {0.75f, 0.77f, 0.8f}); m.bevel(0, 122, 256, 138, 3, 0.3f); break;
    case T_VHS_COVERS: m.fill({0.12f, 0.1f, 0.1f}); for (int r = 0; r < 4; r++) for (int c = 0; c < 6; c++) { float x = c * 42 + 4, y = r * 64 + 4; float h = m.rng.f(); vec3 a = hsv(h, 0.8f, 0.8f), b = hsv(h + 0.4f, 0.7f, 0.35f); for (int j = 0; j < 50; j++) m.rect(x, y + j, x + 34, y + j + 1, lerp(a, b, j / 50.f)); int k = m.rng.irange(0, 2); vec3 q = hsv(h + 0.15f, 0.4f, 1); if (k == 0) m.disc(x + 17, y + 24, 9, q); else if (k == 1) m.tri({x + 6, y + 40}, {x + 28, y + 40}, {x + 17, y + 12}, q); else { m.disc(x + 17, y + 18, 6, {0.9f, 0.7f, 0.55f}); m.rect(x + 9, y + 25, x + 25, y + 42, q * 0.6f); } m.rect(x + 3, y + 4, x + 31, y + 9, {1, 0.95f, 0.5f}); m.rect(x + 3, y + 43, x + 24, y + 46, {0.9f, 0.9f, 0.9f}); } break;
    case T_COOLER: m.fill({0.75f, 0.85f, 0.95f}, 0.72f); for (int r = 0; r < 5; r++) { for (int x = 6; x < 250; x += 12) { vec3 c = hsv(float(hash2(x / 36, r, m.seed) % 100) / 100, 0.85f, 0.85f); m.rect(x, r * 50 + 14, x + 9, r * 50 + 44, c, 0.66f); m.rect(x + 2, r * 50 + 8, x + 7, r * 50 + 14, c * 0.7f, 0.6f); m.rect(x, r * 50 + 24, x + 9, r * 50 + 32, {0.95f, 0.95f, 0.95f}, 0.66f); } m.rect(0, r * 50 + 44, 256, r * 50 + 48, {0.4f, 0.45f, 0.5f}); } m.frame(0, 0, 256, 256, 8, {0.3f, 0.32f, 0.35f}); m.rect(126, 0, 130, 256, {0.3f, 0.32f, 0.35f}); break;
    case T_SNACKS: m.fill({0.14f, 0.13f, 0.13f}); for (int r = 0; r < 4; r++) { for (int x = 2; x < 250; x += 18) { vec3 c = hsv(float(hash2(x / 36, r, m.seed) % 100) / 100, 0.9f, 0.9f); m.rect(x, r * 64 + 16, x + 16, r * 64 + 54, c); m.disc(x + 8, r * 64 + 34, 5, {1, 0.95f, 0.6f}); m.rect(x, r * 64 + 16, x + 16, r * 64 + 19, c * 1.2f); } m.rect(0, r * 64 + 54, 256, r * 64 + 64, {0.75f, 0.75f, 0.72f}); for (int x = 4; x < 250; x += 36) m.rect(x, r * 64 + 56, x + 14, r * 64 + 62, {1, 0.9f, 0.2f}); } break;
    case T_KEYBOARD: m.fill({0.7f, 0.66f, 0.56f}); for (int r = 0; r < 5; r++) for (int c = 0; c < 15; c++) { float x = 8 + c * 16, y = 20 + r * 44; m.rect(x, y, x + 14, y + 38, {0.86f, 0.83f, 0.74f}); m.bevel(x, y, x + 14, y + 38, 2, 0.2f); } break;
    case T_PAPER: m.fill({0.9f, 0.89f, 0.84f}); for (int y = 24; y < 236; y += 14) m.rect(24, y, 24 + m.rng.range(120, 208), y + 4, {0.35f, 0.35f, 0.4f}); break;
    case T_BOOKS: m.fill({0.22f, 0.12f, 0.07f}); for (int r = 0; r < 4; r++) { int x = 2; while (x < 250) { int wd = m.rng.irange(6, 15); if (m.rng.f() < 0.9f) { vec3 c = hsv(m.rng.f(), 0.55f, m.rng.range(0.25f, 0.65f)); int t = r * 64 + m.rng.irange(6, 20); m.rect(x, t, x + wd - 1, r * 64 + 58, c); m.rect(x, t + 8, x + wd - 1, t + 10, c * 1.6f); } x += wd; } m.rect(0, r * 64 + 58, 256, r * 64 + 64, {0.4f, 0.24f, 0.13f}); } break;
    case T_PALM_LEAF: m.fill({0.105f, 0.135f, 0.060f}, 0); m.rect(0, 125, 256, 131, {0.17f, 0.15f, 0.075f});
        for (float x = 4; x < 248; x += 5.2f) for (int k = -1; k <= 1; k += 2) { float l = 120 * std::pow(std::sin(PI * std::pow(x / 262.f, 0.62f)), 0.8f) * m.rng.range(0.70f, 1.05f) + 5, tip = std::min(255.f, x + l * m.rng.range(0.42f, 0.75f)); if (m.rng.f() < 0.07f) continue; vec3 c = lerp(vec3{0.085f, 0.120f, 0.050f}, vec3{0.150f, 0.145f, 0.070f}, m.rng.f()) * m.rng.range(0.7f, 1.25f); float mx = lerp(x, tip, 0.5f) + 3, my = 128 + k * l * 0.55f; m.line(x, 128, mx, my, 3.4f, c); m.line(mx, my, tip, 128 + k * l, 2.2f, c * 1.1f); } break;
    case T_CHAINLINK: m.fill({0.6f, 0.62f, 0.64f}, 0); for (int y = 0; y < 256; y++) for (int x = 0; x < 256; x++) { int a = (x + y) % 16, b = ((x - y) % 16 + 16) % 16; if (a < 2 || b < 2) m.at(x, y) = {vec3{0.6f, 0.62f, 0.64f} * (a < 2 ? 1.f : 0.8f), 0.5f}; } m.rect(0, 0, 256, 6, {0.6f, 0.62f, 0.65f}); m.rect(0, 0, 6, 256, {0.6f, 0.62f, 0.65f}); break;
    case T_RAIL: m.fill({0.2f, 0.2f, 0.22f}, 0); for (int x = 0; x < 256; x += 32) m.rect(x, 0, x + 6, 256, {0.17f, 0.17f, 0.19f}); m.rect(0, 0, 256, 16, {0.24f, 0.24f, 0.27f}); m.rect(0, 226, 256, 238, {0.2f, 0.2f, 0.22f}); break;
    case T_GRATE: m.fill({0.26f, 0.26f, 0.28f}, 0); for (int i = 0; i < 256; i += 16) { m.rect(i, 0, i + 6, 256, {0.28f, 0.28f, 0.3f}); m.rect(0, i, 256, i + 3, {0.22f, 0.22f, 0.24f}); } break;
    case T_CAR_FRONT: m.fill({0.9f, 0.9f, 0.9f}); m.rect(0, 150, 256, 226, {0.16f, 0.16f, 0.17f}); m.rect(70, 60, 186, 130, {0.07f, 0.07f, 0.08f}); for (int x = 74; x < 184; x += 8) m.rect(x, 62, x + 3, 128, {0.55f, 0.56f, 0.58f}); m.rect(8, 60, 64, 116, {1, 0.96f, 0.8f}, 1.0f); m.rect(192, 60, 248, 116, {1, 0.96f, 0.8f}, 1.0f); m.rect(8, 120, 64, 136, {0.95f, 0.5f, 0.1f}, 0.6f); m.rect(192, 120, 248, 136, {0.95f, 0.5f, 0.1f}, 0.6f); m.rect(96, 170, 160, 206, {0.85f, 0.87f, 0.9f}); m.text("NB 96", 99, 180, 15, {0.1f, 0.15f, 0.5f}); break;
    case T_CAR_REAR: m.fill({0.9f, 0.9f, 0.9f}); m.rect(0, 160, 256, 230, {0.16f, 0.16f, 0.17f}); m.rect(6, 64, 74, 120, {0.85f, 0.05f, 0.04f}, 0.85f); m.rect(182, 64, 250, 120, {0.85f, 0.05f, 0.04f}, 0.85f); m.rect(60, 90, 74, 120, {0.95f, 0.9f, 0.85f}); m.rect(182, 90, 196, 120, {0.95f, 0.9f, 0.85f}); m.rect(96, 100, 160, 136, {0.85f, 0.87f, 0.9f}); m.text("VICE 1", 97, 110, 13, {0.5f, 0.1f, 0.1f}); break;
    case T_GRAFFITI1: m.fill({0.05f, 0.05f, 0.05f}, 0); spray(m, "VICE", 16, 38, 80, -0.08f, 0.115f, {0.60f, 0.61f, 0.58f}, {0.045f, 0.045f, 0.055f}, 3); spray(m, "LIVES", 38, 152, 56, 0.05f, 0.036f, {0.44f, 0.07f, 0.055f}, {0.44f, 0.07f, 0.055f}, 9); break;
    case T_GRAFFITI2: m.fill({0.05f, 0.05f, 0.05f}, 0); spray(m, "GO", 70, 34, 80, -0.07f, 0.045f, {0.05f, 0.05f, 0.06f}, {0.05f, 0.05f, 0.06f}, 17); spray(m, "HOME", 24, 140, 74, -0.05f, 0.045f, {0.05f, 0.05f, 0.06f}, {0.05f, 0.05f, 0.06f}, 23); break;
    case T_CAB_SIDE: { // vinyl art in greys, tinted per game: a striped sun over a grid that runs to the horizon. Drawn squat, because the side board is over twice as high as wide.
        m.vgrad({0.10f, 0.10f, 0.11f}, {0.030f, 0.030f, 0.034f}); for (int i = 0; i < 26; i++) { const float x = m.rng.range(6, 250), y = m.rng.range(4, 96), r = m.rng.range(0.7f, 1.8f); m.line(x - r * 2, y, x + r * 2, y, 0.6f, {0.9f, 0.9f, 0.9f}, 0.5f); m.line(x, y - r, x, y + r, 0.8f, {0.9f, 0.9f, 0.9f}, 0.5f); } const float cx = 118, cy = 92, rx = 84, ry = 38; for (int k = -38; k < 38; k++) { const float f = (k + 0.5f) / ry; if (k > -4 && (k + 4) % 8 < 1 + (k + 4) / 9) continue; const float hw = rx * std::sqrt(std::max(0.f, 1 - f * f)), g = 1.05f - 0.55f * (k + 38) / 76; m.rect(cx - hw, cy + k, cx + hw, cy + k + 1, {g, g, g}); }
        for (int x = 0; x < 9; x++) { const float h = 14.f + 9.f * float((x * 7) % 5); m.rect(x * 30 - 6, 132 - h * 0.5f, x * 30 + 20, 132, {0.035f, 0.035f, 0.040f}); } m.rect(0, 130, 256, 133, {0.95f, 0.95f, 0.95f}); for (int i = -9; i <= 9; i++) m.line(cx + i * 10.f, 132, cx + i * 62.f, 256, 1.3f, {0.50f, 0.50f, 0.50f}, 0.5f); for (int i = 1; i < 9; i++) { const float y = 132 + 124 * std::pow(i / 9.f, 1.9f); m.line(0, y, 256, y, 1.0f, {0.50f, 0.50f, 0.50f}, 0.5f); }
        for (int i = 0; i < 46; i++) { float x = m.rng.range(0, 256), y = m.rng.range(120, 256), l = m.rng.range(3, 22); m.line(x, y, x + l, y + m.rng.range(-3, 3), 0.7f, vec3{0.10f, 0.10f, 0.10f} * m.rng.range(0.3f, 1.8f), 0.5f); } m.speckle(0.15f); break; }
    case T_CAB_PANEL: m.vgrad({0.050f, 0.050f, 0.056f}, {0.030f, 0.030f, 0.034f}); for (int i = 0; i < 7; i++) m.line(-10, 40.f + i * 44, 266, -30.f + i * 44, 3.0f - 0.3f * i, vec3{0.20f, 0.20f, 0.22f} * (1 - 0.09f * i), 0.5f); m.rect(0, 0, 256, 7, {0.30f, 0.30f, 0.32f}); m.text("1UP", 26, 26, 22, {0.45f, 0.45f, 0.42f}, 0.5f); m.text("2UP", 152, 26, 22, {0.45f, 0.45f, 0.42f}, 0.5f); for (int i = 0; i < 30; i++) { float x = m.rng.range(0, 256), y = m.rng.range(150, 256); m.line(x, y, x + m.rng.range(-12, 12), y + m.rng.range(-8, 8), 0.8f, {0.13f, 0.12f, 0.11f}, 0.5f); } m.speckle(0.25f); break;
    case T_JUKEBOX: m.fill({0.3f, 0.12f, 0.06f}); for (int r = 120; r > 60; r -= 4) m.ring(128, 128, r, 4, hsv(r / 60.f, 0.85f, 1), 0.95f); m.rect(8, 128, 248, 256, {0.3f, 0.12f, 0.06f}); m.rect(8, 128, 24, 250, {1, 0.5f, 0.1f}, 0.9f); m.rect(232, 128, 248, 250, {1, 0.5f, 0.1f}, 0.9f); m.rect(60, 80, 196, 140, {0.95f, 0.85f, 0.6f}, 0.75f); for (int i = 0; i < 6; i++) { m.rect(66, 84 + i * 9, 126, 90 + i * 9, {0.9f, 0.3f, 0.25f}, 0.6f); m.rect(130, 84 + i * 9, 190, 90 + i * 9, {0.3f, 0.4f, 0.8f}, 0.6f); } m.rect(44, 160, 212, 236, {0.75f, 0.65f, 0.4f}); for (int x = 48; x < 210; x += 8) m.rect(x, 162, x + 3, 234, {0.2f, 0.1f, 0.05f}); break;
    case T_VENDING: case T_VENDING2: { bool c = id == T_VENDING; m.fill(c ? vec3{0.8f, 0.06f, 0.08f} : vec3{0.08f, 0.2f, 0.65f}, 0.66f);
        if (c) { for (int x = 0; x < 256; x++) { const float y = 196 + 15 * std::sin(x * 0.026f), h = 13 + 6 * std::sin(x * 0.026f + 1.1f); m.rect(x, y - h, x + 1, y + h, {0.95f, 0.95f, 0.95f}, 0.8f); m.rect(x, y + h + 4, x + 1, y + h + 7, {0.95f, 0.95f, 0.95f}, 0.8f); } m.text("ZIP", 20, 18, 84, {1, 1, 1}, 0.95f, 1, 0.2f); m.text("COLA", 22, 104, 58, {1, 1, 1}, 0.95f, 1, 0.2f); m.rect(200, 30, 244, 170, {0.045f, 0.045f, 0.05f}); for (int i = 0; i < 6; i++) { m.rect(205, 38 + i * 15, 239, 49 + i * 15, i % 3 == 1 ? vec3{0.16f, 0.42f, 0.14f} : i % 3 == 2 ? vec3{0.75f, 0.42f, 0.05f} : vec3{0.70f, 0.08f, 0.08f}, 0.66f); m.rect(208, 43 + i * 15, 226, 45 + i * 15, {0.95f, 0.95f, 0.9f}, 0.7f); } m.rect(216, 136, 228, 139, {0.35f, 0.35f, 0.35f}); m.rect(208, 148, 236, 160, {0.16f, 0.16f, 0.17f}); break; }
        m.vgrad({0.05f, 0.12f, 0.42f}, {0.03f, 0.06f, 0.26f}, 0.66f); m.text("SNAX", 78, 8, 44, {1, 0.86f, 0.18f}, 0.95f); m.rect(14, 28, 50, 31, {1, 0.86f, 0.18f}, 0.9f); m.rect(206, 28, 242, 31, {1, 0.86f, 0.18f}, 0.9f); m.rect(196, 66, 256, 256, {0.075f, 0.075f, 0.082f}); m.rect(204, 84, 248, 100, {0.02f, 0.10f, 0.05f}, 0.6f); m.text("0.75", 209, 86, 12, {0.2f, 1, 0.4f}, 0.95f); for (int i = 0; i < 12; i++) { const int x = 205 + (i % 3) * 15, y = 110 + (i / 3) * 13; m.rect(x, y, x + 12, y + 10, {0.42f, 0.42f, 0.40f}); m.rect(x + 4, y + 3, x + 8, y + 7, {0.05f, 0.05f, 0.05f}); } m.rect(218, 172, 234, 175, {0.4f, 0.4f, 0.4f}); m.rect(206, 186, 246, 198, {0.02f, 0.02f, 0.02f}); m.rect(206, 184, 246, 187, {0.10f, 0.40f, 0.14f}, 0.6f); m.rect(210, 218, 242, 240, {0.02f, 0.02f, 0.02f}); break; }
    case T_NEWS: m.fill({0.12f, 0.22f, 0.6f}); m.rect(20, 30, 236, 150, {0.9f, 0.88f, 0.8f}); m.text("VICE TIMES", 30, 36, 22, {0.05f, 0.05f, 0.05f}); m.text("THEY'RE", 40, 62, 30, {0.05f, 0.05f, 0.05f}); m.text("HERE!", 60, 94, 36, {0.7f, 0.05f, 0.05f}); m.rect(30, 134, 226, 140, {0.4f, 0.4f, 0.4f}); m.text("25C", 90, 180, 30, {1, 1, 1}); break;
    case T_POPCORN: m.vgrad({0.42f, 0.33f, 0.17f}, {0.20f, 0.13f, 0.06f}, 0.60f); for (int i = 0; i < 1100; i++) m.disc(m.rng.range(0, 256), 256 - 170 * std::pow(m.rng.f(), 0.8f), m.rng.range(3, 5.5f), vec3{0.66f, 0.57f, 0.36f} * m.rng.range(0.35f, 1), 0.60f); m.frame(0, 0, 256, 256, 14, {0.30f, 0.035f, 0.03f}); break;
    case T_GLASS: m.fill({0.55f, 0.60f, 0.62f}); break;
    case T_LED: m.fill({1, 1, 1}, 1.0f); break;
    case T_WHITE: m.fill({1, 1, 1}); break;
    case T_GLOW: m.fill({1, 1, 1}, 0.9f); break;
    case T_EYE: m.fill({0.9f, 0.85f, 0.75f}); for (int i = 0; i < 24; i++) { float a = i * PI / 12; m.line(128 + 120 * std::cos(a), 128 + 120 * std::sin(a), 128 + 75 * std::cos(a + 0.2f), 128 + 75 * std::sin(a + 0.2f), 3, {0.75f, 0.15f, 0.12f}); } m.disc(128, 128, 62, {0.95f, 0.55f, 0.05f}, 0.85f); m.ring(128, 128, 62, 6, {0.4f, 0.1f, 0.02f}); m.rect(116, 78, 140, 178, {0.02f, 0.01f, 0.01f}); break;
    case T_MEDKIT: m.fill({0.92f, 0.92f, 0.9f}); m.bevel(0, 0, 256, 256, 8, 0.12f); m.rect(104, 50, 152, 206, {0.85f, 0.05f, 0.05f}, 0.62f); m.rect(50, 104, 206, 152, {0.85f, 0.05f, 0.05f}, 0.62f); break;
    case T_AMMO: m.fill({0.26f, 0.3f, 0.16f}); m.grain(0.15f, 6); m.bevel(0, 0, 256, 256, 10, 0.3f); m.rect(20, 90, 236, 170, {0.85f, 0.7f, 0.15f}); m.text("AMMO", 40, 104, 50, {0.08f, 0.08f, 0.05f}); break;
    case T_KEYCARD: m.fill({0.95f, 0.95f, 0.95f}, 0.7f); m.rect(0, 40, 256, 80, {0.1f, 0.1f, 0.1f}); m.rect(30, 120, 110, 220, {0.7f, 0.7f, 0.72f}); m.disc(70, 155, 20, {0.3f, 0.3f, 0.35f}); m.rect(40, 180, 100, 220, {0.3f, 0.3f, 0.35f}); for (int i = 0; i < 4; i++) m.rect(130, 126 + i * 24, 230 - i * 12, 136 + i * 24, {0.2f, 0.2f, 0.25f}); break;
    case T_SCORCH: m.fill({0.05f, 0.045f, 0.04f}, 0); for (int y = 0; y < 256; y++) for (int x = 0; x < 256; x++) { float r = std::hypot(x - 128.f, y - 128.f) / 128, n = m.fbm(x, y, 12, 0, 3); if (r < 0.35f + 0.6f * n) m.at(x, y).a = 0.5f; } break;
    case T_SHADOW: m.fill({0, 0, 0}); break;
    case T_WINDOW_FAKE: m.fill({0.95f, 0.72f, 0.4f}, 0.85f); for (int y = 0; y < 256; y++) for (int x = 0; x < 256; x++) if (x < 70 || x > 186) m.at(x, y) = {vec3{0.75f, 0.42f, 0.25f} * (0.75f + 0.25f * std::sin(x * 0.4f)), 0.72f}; m.frame(0, 0, 256, 256, 14, {0.8f, 0.78f, 0.72f}); m.rect(0, 122, 256, 134, {0.8f, 0.78f, 0.72f}); m.rect(122, 0, 134, 256, {0.8f, 0.78f, 0.72f}); break;
    case T_GAUGE: m.fill({0.060f, 0.060f, 0.062f}); m.frame(0, 0, 256, 256, 5, {0.22f, 0.22f, 0.21f});  // number rollers of a petrol pump
        { static const char* const ROW[3][2] = {{"SALE $", "11.47"}, {"GALLONS", "10.25"}, {"PRICE", "1.119"}}; for (int i = 0; i < 3; i++) { const float y = 20.f + i * 76; m.text(ROW[i][0], 16, y, 13, {0.55f, 0.54f, 0.50f}, 0.5f); m.rect(14, int(y) + 18, 228, 44, {0.62f, 0.60f, 0.52f}); m.text(ROW[i][1], 84, y + 24, 32, {0.03f, 0.03f, 0.03f}, 0.5f); m.rect(14, int(y) + 18, 228, 5, {0.25f, 0.24f, 0.21f}); } } m.speckle(0.2f); break;
    case T_SERVER: m.fill({0.1f, 0.1f, 0.12f}); for (int r = 0; r < 8; r++) { m.rect(10, r * 32 + 3, 246, r * 32 + 29, {0.2f, 0.21f, 0.24f}); m.bevel(10, r * 32 + 3, 246, r * 32 + 29, 2, 0.4f); for (int i = 0; i < 9; i++) if (m.rng.f() < 0.7f) m.rect(20 + i * 12, r * 32 + 12, 26 + i * 12, r * 32 + 18, m.rng.f() < 0.75f ? vec3{0.2f, 1, 0.3f} : vec3{1, 0.4f, 0.1f}, 1); for (int x = 150; x < 236; x += 6) m.rect(x, r * 32 + 8, x + 3, r * 32 + 24, {0.05f, 0.05f, 0.05f}); } break;
    case T_TRAIN: metalBase(m, {0.68f, 0.7f, 0.73f}, 0.25f); for (int y = 0; y < 256; y += 8) m.rect(0, y, 256, y + 1, {0.5f, 0.52f, 0.55f}); m.rect(0, 150, 256, 178, {0.8f, 0.3f, 0.08f}); m.rect(0, 180, 256, 190, {0.12f, 0.25f, 0.6f}); break;
    case T_MAP: {  // the lines of the metro behind scratched perspex
        const vec3 INK{0.07f, 0.07f, 0.075f}, SEA{0.60f, 0.70f, 0.74f}, LINE[4] = {{0.70f, 0.11f, 0.09f}, {0.10f, 0.24f, 0.52f}, {0.13f, 0.40f, 0.21f}, {0.80f, 0.50f, 0.07f}}; m.fill({0.80f, 0.785f, 0.72f}, 0.55f);
        { const float R[][4] = {{250, 40, 226, 96}, {226, 96, 236, 140}, {236, 140, 206, 196}, {206, 196, 214, 250}}; for (auto& r : R) m.line(r[0], r[1], r[2], r[3], 26, SEA, 0.55f); m.rect(232, 38, 250, 246, SEA, 0.55f); } m.rect(96, 128, 130, 150, {0.64f, 0.71f, 0.55f}, 0.55f); for (int k = 0; k < 9; k++) { m.rect(6, 48 + k * 23, 250, 48.6f + k * 23, {0.73f, 0.715f, 0.66f}, 0.55f); m.rect(20 + k * 26, 38, 20.6f + k * 26, 246, {0.73f, 0.715f, 0.66f}, 0.55f); }
        struct Leg { int c; std::vector<vec2> p; }; static const Leg LEGS[] = {{1, {{34, 52}, {34, 118}, {78, 162}, {78, 214}, {104, 236}}}, {2, {{196, 48}, {196, 84}, {118, 162}, {118, 236}}}, {3, {{22, 176}, {140, 176}, {196, 120}, {216, 120}}}, {0, {{16, 92}, {92, 92}, {118, 118}, {118, 118}, {168, 118}, {168, 210}}}};
        for (auto& l : LEGS) for (size_t k = 0; k + 1 < l.p.size(); k++) m.line(l.p[k].x, l.p[k].y, l.p[k + 1].x, l.p[k + 1].y, 4.2f, LINE[l.c], 0.55f);
        struct Stop { float x, y; const char* n; bool big; float dx = 6, dy = -9.5f; }; static const Stop STOPS[] = {{34, 58, "HARBOR", false}, {34, 92, "UNION SQ", true, 6, -11}, {56, 140, "MILL ST", false}, {78, 176, "CIVIC CTR", true, 6, 3}, {78, 206, "ZOO", false}, {70, 92, "8TH AVE", false, -8, 4}, {118, 118, "FAIRVIEW", true, -20, -15}, {168, 148, "5TH STREET", true, 13, -9.5f}, {168, 200, "AIRPORT", false}, {196, 60, "NORTH BCH", false}, {157, 123, "", false}, {118, 176, "MARKET", true}, {118, 214, "DOCKS", false}, {30, 176, "WEST END", false}, {208, 120, "PIER", false}};
        for (auto& t : STOPS) { if (t.n[0]) { m.disc(t.x, t.y, t.big ? 4.6f : 3.2f, INK, 0.55f); m.disc(t.x, t.y, t.big ? 3.0f : 1.9f, {0.88f, 0.87f, 0.82f}, 0.55f); m.text(t.n, t.x + t.dx, t.y + t.dy, t.big ? 8.5f : 7.f, INK, 0.55f); } }
        m.rect(0, 0, 256, 34, INK, 0.55f); m.text("VICE METRO", 12, 7, 20, {0.84f, 0.83f, 0.78f}, 0.55f); for (int k = 0; k < 4; k++) m.disc(176 + k * 20.f, 17, 7.5f, LINE[k], 0.55f); m.disc(168, 148, 9.5f, {0.78f, 0.12f, 0.09f}, 0.55f); m.disc(168, 148, 7.4f, {0.80f, 0.785f, 0.72f}, 0.55f); m.disc(168, 148, 4.6f, {0.78f, 0.12f, 0.09f}, 0.55f); m.text("YOU ARE HERE", 181, 149, 7.5f, {0.70f, 0.10f, 0.08f}, 0.55f); m.frame(0, 0, 256, 256, 4, {0.20f, 0.20f, 0.21f}); m.grain(0.10f, 5); break; }
    default: break;  // painted in surfaces.cpp
    }
}

void store(const Img& m, uint8_t* out) {
    for (size_t i = 0; i < m.p.size(); i++) {
        out[i * 4 + 0] = uint8_t(sat(m.p[i].c.x) * 255 + 0.5f); out[i * 4 + 1] = uint8_t(sat(m.p[i].c.y) * 255 + 0.5f);
        out[i * 4 + 2] = uint8_t(sat(m.p[i].c.z) * 255 + 0.5f); out[i * 4 + 3] = uint8_t(sat(m.p[i].a) * 255 + 0.5f);
    }
}
}  // namespace

void paintSign(int id, Img& m);  // signs.cpp
void ageSign(int id, Img& m);
void paintPoster(int k, Img& m);
void paintPacks(uint8_t* rgba, uint8_t* nrm, int first = 0);  // packs.cpp

// Shop shelves, painted at full tile size (512 pixels = 2 metres): real packaging shapes, small print, the cinema posters shrunk to tape boxes.
static void stock(int id, Img& m, const TextureData& t, uint8_t* high) {
    Rng& r = m.rng; const int N = m.w; uint8_t level = 225; std::memset(high, 0, size_t(N) * N);  // how far things stand out from the back of the shelf
    auto put = [&](int x, int y, vec3 c, float a) { if (x >= 0 && y >= 0 && x < N && y < N) { m.at(x, y) = {c, a}; high[y * N + x] = level; } };
    if (id == T_VHS_COVERS) {
        m.fill({0.030f, 0.027f, 0.025f});
        for (int row = 0; row < 4; row++) {
            const int base = row * 128 + 114; level = 255; for (int y = base; y < base + 14; y++) for (int x = 0; x < N; x++) put(x, y, vec3{0.15f, 0.10f, 0.06f} * (y < base + 2 ? 1.5f : y > base + 11 ? 0.4f : 0.85f + 0.2f * speck(x * 0.05f, y * 0.7f, 8)), 0.5f);
            level = 225; int k = r.irange(0, 5), left = 0; vec3 tone{1, 1, 1}; float cx = 0, cy = 0, cw = 1;
            for (int col = 0; col < 12; col++) {
                if (left-- <= 0) { left = r.irange(1, 3); k = (k + r.irange(1, 5)) % 6; float g = r.range(0.45f, 0.95f); tone = vec3{g * r.range(0.75f, 1.1f), g * r.range(0.8f, 1.05f), g * r.range(0.75f, 1.1f)}; cw = r.range(0.62f, 1.f); cx = r.range(0, 1 - cw); cy = r.range(0, (1 - cw)); }
                if (r.f() < 0.06f) continue; const int w = 35, h = 68 + (r.f() < 0.2f ? 6 : 0), x0 = col * 42 + 4 + r.irange(-1, 1), y0 = base - h; const uint8_t* src = &t.posters[size_t(k) * POSTER_W * POSTER_H * 4];
                for (int y = -1; y < h; y++) for (int x = -1; x <= w; x++) {
                    if (x < 1 || y < 1 || x >= w - 1 || y >= h - 1) { put(x0 + x, y0 + y, {0.02f, 0.02f, 0.02f}, 0.5f); continue; }
                    vec3 c; const int q = 6; for (int j = 0; j < q; j++) for (int i = 0; i < q; i++) { int u = clampv(int((cx + cw * (x + (i + 0.5f) / q) / w) * POSTER_W), 0, POSTER_W - 1), v = clampv(int((cy + cw * (y + (j + 0.5f) / q) / h) * POSTER_H), 0, POSTER_H - 1); const uint8_t* e = src + (size_t(v) * POSTER_W + u) * 4; c += vec3{e[0] / 255.f, e[1] / 255.f, e[2] / 255.f}; }
                    float sheen = 1 + 0.35f * smooth(5, 0, std::fabs(x - w * 0.25f - y * 0.15f)); put(x0 + x, y0 + y, c * tone * (sheen / (q * q)), 0.5f);
                }
            }
        }
    } else if (id == T_COOLER) {
        m.fill({0.20f, 0.21f, 0.21f}, 0.60f);
        for (int row = 0; row < 5; row++) {
            const int base = row * 102 + 92; level = 0; for (int y = row * 102; y < base; y++) for (int x = 0; x < N; x++) { float f = (y - row * 102) / 92.f; put(x, y, vec3{0.34f, 0.37f, 0.37f} * (0.95f - 0.75f * f), 0.62f); }
            level = 215; int left = 0, kind = 0; vec3 body, label, cap; float tall = 60;
            for (int x0 = 5; x0 < N - 18; x0 += 18) {
                if (left-- <= 0) { left = r.irange(2, 5); kind = r.irange(0, 3); static const vec3 B[] = {{0.10f, 0.045f, 0.02f}, {0.055f, 0.13f, 0.06f}, {0.30f, 0.16f, 0.045f}, {0.33f, 0.35f, 0.34f}, {0.09f, 0.035f, 0.02f}, {0.26f, 0.05f, 0.04f}}, L[] = {{0.46f, 0.44f, 0.38f}, {0.42f, 0.07f, 0.05f}, {0.08f, 0.13f, 0.24f}, {0.50f, 0.36f, 0.10f}, {0.09f, 0.20f, 0.12f}}; body = B[r.irange(0, 5)]; label = L[r.irange(0, 4)]; cap = r.f() < 0.5f ? vec3{0.45f, 0.44f, 0.40f} : label * 0.8f; tall = kind == 0 ? 33.f : r.range(58, 70); if (kind == 0) body = label; }
                if (r.f() < 0.05f) continue; const float cx = x0 + 8.5f + r.range(-0.5f, 0.5f), dim = r.range(0.78f, 1.05f);
                for (int y = 0; y < int(tall); y++) { float f = y / tall, hw = kind == 0 ? (f < 0.06f || f > 0.95f ? 6.2f : 7.2f) : f < 0.30f ? 2.6f : f < 0.48f ? lerp(2.6f, 7.4f, smooth(0.30f, 0.48f, f)) : 7.4f; bool lab = kind == 0 ? (f > 0.1f && f < 0.92f) : f > 0.55f && f < 0.84f, top = kind == 0 ? f < 0.06f : f < 0.07f;
                    for (int x = -8; x <= 8; x++) { float d = std::fabs(float(x)) / hw; if (d > 1) continue; float sh = std::sqrt(1 - d * d); vec3 c = top ? cap : lab ? label * (std::fmod(f * tall, 7.f) < 1.6f && d < 0.7f && hashf(x0, y / 2, 5) > 0.25f ? 2.2f : 1.f) : body * (0.7f + 0.9f * (1 - d)); c = c * (0.30f + 0.80f * sh) + vec3{1, 1, 0.95f} * (0.32f * std::exp(-(x / hw + 0.45f) * (x / hw + 0.45f) * 60)); put(int(cx) + x, base - int(tall) + y, c * dim, lab || top ? 0.56f : 0.60f); } }
            }
            level = 255; for (int y = base; y < base + 10; y++) for (int x = 0; x < N; x++) put(x, y, vec3{0.34f, 0.34f, 0.32f} * (y == base ? 1.5f : y > base + 7 ? 0.4f : 0.8f), 0.5f);
            for (int x = 10; x < N; x += r.irange(34, 70)) m.rect(x, base + 2, x + 16, base + 8, {0.55f, 0.53f, 0.46f});
        }
    } else {
        m.fill({0.035f, 0.033f, 0.032f}); static const char* NAME[] = {"CRISPS", "CORNOS", "SALTIES", "TWISTS", "PEANUTS", "JERKY", "PUFFS", "PRETZELS"};
        static const vec3 C[] = {{0.40f, 0.055f, 0.04f}, {0.44f, 0.31f, 0.07f}, {0.07f, 0.10f, 0.22f}, {0.09f, 0.20f, 0.10f}, {0.34f, 0.32f, 0.27f}, {0.17f, 0.08f, 0.04f}, {0.36f, 0.16f, 0.04f}};
        for (int row = 0; row < 4; row++) {
            level = 215; const int base = row * 128 + 112; int left = 0, k = 0, n = 0; bool bag = true; float h = 60;
            for (int x0 = 3; x0 < N - 40; x0 += 42) {
                if (left-- <= 0) { left = r.irange(1, 3); k = r.irange(0, 6); n = r.irange(0, 7); bag = r.f() < 0.7f; h = bag ? r.range(56, 66) : r.range(44, 72); }
                const float w = 39, tilt = r.range(-0.05f, 0.05f), dim = r.range(0.7f, 1.05f); const uint32_t hs = r.next();
                Lettering l; letter(NAME[n], F_BLACK, 8.5f, 0.72f, 0, 0, l); const float lx = (w - l.w) / 2, ly = h * 0.36f;
                for (int y = 0; y < int(h); y++) for (int x = 0; x < int(w); x++) {
                    float u = x / w, v = y / h, edge = std::min(u, 1 - u) * w, crimp = std::min(y, int(h) - y); vec3 c = C[k]; float puff = bag ? std::pow(sat(std::sin(PI * u)), 0.55f) * std::pow(sat(std::sin(PI * v)), 0.35f) : 0.92f;
                    if (v > 0.62f && v < 0.90f) { float e = std::hypot((u - 0.5f) * 2.4f, (v - 0.76f) * 7); if (e < 1) c = lerp(vec3{0.42f, 0.27f, 0.09f}, vec3{0.55f, 0.40f, 0.17f}, speck(x * 0.5f, y * 0.5f, hs)); } if (v > 0.30f && v < 0.56f && bag) c = lerp(c, C[(k + 3) % 7] * 0.8f, 0.8f);
                    int a = int(x - lx), b = int(y - ly); if (a >= 0 && b >= 0 && a < l.w && b < l.h) c = lerp(c, vec3{0.62f, 0.60f, 0.53f}, l.a[size_t(b) * l.w + a] / 255.f);
                    float fold = bag ? 0.75f + 0.5f * speck(u * 5 + v * 2, v * 6, hs) : 1; if (bag && crimp < 5) { fold = (x & 1) ? 0.7f : 1.0f; puff = 0.7f; } if (edge < 1.2f) puff *= 0.5f;
                    c = c * (dim * (0.25f + 0.8f * puff) * fold); if (bag) c += vec3{0.30f, 0.30f, 0.29f} * (std::pow(sat(speck(u * 7 + v * 3, v * 4, hs + 9) * 1.25f - 0.25f), 6.f) * puff);
                    put(x0 + x + int(tilt * (h - y)), base - int(h) + y, c, 0.5f);
                }
            }
            level = 255; for (int y = base; y < base + 16; y++) for (int x = 0; x < N; x++) put(x, y, vec3{0.30f, 0.29f, 0.27f} * (y == base ? 1.5f : y > base + 13 ? 0.35f : 0.85f), 0.5f);
            for (int x = 6; x < N - 30; x += r.irange(40, 60)) { m.rect(x, base + 3, x + 24, base + 13, {0.58f, 0.55f, 0.44f}); char b[8]; std::snprintf(b, sizeof b, ".%d9", r.irange(3, 9)); m.fit(b, F_SANS, x + 2, base + 5, x + 22, base + 12, {0.06f, 0.05f, 0.05f}); }
        }
    }
}

// Posters and car drawings as runs of equal pixels: car drawings are mostly flat, so this makes them tiny.
static bool loadSlow(const std::string& file, uint64_t key, const std::vector<std::pair<uint8_t*, size_t>>& parts) {
    FILE* f = key ? std::fopen(file.c_str(), "rb") : nullptr; if (!f) return false;
    uint64_t k = 0; bool ok = std::fread(&k, 8, 1, f) == 1 && k == key; std::vector<uint32_t> runs;
    for (auto& [data, bytes] : parts) {
        uint32_t n = 0; ok = ok && std::fread(&n, 4, 1, f) == 1 && n <= bytes / 4; if (!ok) break; runs.resize(size_t(n) * 2); ok = std::fread(runs.data(), 8, n, f) == n; size_t at = 0;
        for (size_t i = 0; ok && i < runs.size(); i += 2) { if (runs[i] > bytes / 4 - at) { ok = false; break; } for (uint32_t c = 0; c < runs[i]; c++, at++) std::memcpy(data + at * 4, &runs[i + 1], 4); }
        ok = ok && at == bytes / 4;
    }
    std::fclose(f); return ok;
}
static void saveSlow(const std::string& file, uint64_t key, const std::vector<std::pair<uint8_t*, size_t>>& parts) {
    if (!key) return; const std::string tmp = file + "." + std::to_string(std::random_device{}()); FILE* f = std::fopen(tmp.c_str(), "wb"); if (!f) return;
    bool ok = std::fwrite(&key, 8, 1, f) == 1;
    for (auto& [data, bytes] : parts) {
        std::vector<uint32_t> runs; for (size_t i = 0; i < bytes; i += 4) { uint32_t q; std::memcpy(&q, data + i, 4); if (!runs.empty() && runs.back() == q) runs[runs.size() - 2]++; else { runs.push_back(1); runs.push_back(q); } }
        const uint32_t n = uint32_t(runs.size() / 2); ok = ok && std::fwrite(&n, 4, 1, f) == 1 && std::fwrite(runs.data(), 8, n, f) == n;
    }
    ok = std::fclose(f) == 0 && ok; if (!ok || std::rename(tmp.c_str(), file.c_str()) != 0) std::remove(tmp.c_str());
}
// Shelves are drawn on the 512 grid; this makes them bigger with curves instead of straight blends, so print stays crisp.
static void enlarge(const Img& m, const std::vector<uint8_t>& hs, uint8_t* out, uint8_t* high) {
    const float up = float(TILE_SIZE) / TEX_SIZE; const int W = TEX_SIZE - 1;
    parallelFor(TILE_SIZE, 16, [&](int y) { for (int x = 0; x < TILE_SIZE; x++) {
        float fx = (x + 0.5f) / up - 0.5f, fy = (y + 0.5f) / up - 0.5f; const int xi = int(std::floor(fx)), yi = int(std::floor(fy)); fx -= xi; fy -= yi;
        auto w = [](float t, float* o) { o[0] = ((-0.5f * t + 1) * t - 0.5f) * t; o[1] = (1.5f * t - 2.5f) * t * t + 1; o[2] = ((-1.5f * t + 2) * t + 0.5f) * t; o[3] = (0.5f * t - 0.5f) * t * t; }; float a[4], b[4]; w(fx, a); w(fy, b); vec3 c;
        for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) c += m.p[size_t((yi + j - 1) & W) * TEX_SIZE + ((xi + i - 1) & W)].c * (a[i] * b[j]);
        const size_t n = size_t((yi + (fy > 0.5f)) & W) * TEX_SIZE + ((xi + (fx > 0.5f)) & W), k = size_t(y) * TILE_SIZE + x; auto q = [](float v) { return uint8_t(sat(v) * 255 + 0.5f); };
        out[k * 4] = q(c.x); out[k * 4 + 1] = q(c.y); out[k * 4 + 2] = q(c.z); out[k * 4 + 3] = q(m.p[n].a); high[k] = hs[n];
    } });
}
void generateTextures(TextureData& t, const std::string& cache, uint64_t key) {
    bigFont();
    surfaceSize(TILE_SIZE); const size_t tile = size_t(TILE_SIZE) * TILE_SIZE * 4, fine = size_t(TEX_SIZE) * TEX_SIZE * 4;
    t.tiles.resize(T_COUNT * tile); t.norm.resize(T_COUNT * tile); t.high.assign(T_COUNT * tile / 4, 255); t.layer.assign(T_COUNT * 2, 0.f); t.detail.resize(DETAILS * fine); parallelFor(DETAILS, 1, [&](int i) { buildDetail(i, &t.detail[size_t(i) * fine]); }); t.signs.resize(size_t(SIGN_COUNT + CAR_LAYERS) * SIGN_W * SIGN_H * 4);
    t.posters.resize(size_t(POSTERS) * POSTER_W * POSTER_H * 4);
    t.avg.assign(T_COUNT, {0.5f, 0.5f, 0.5f});
    const size_t firstCar = size_t(SIGN_COUNT) * SIGN_W * SIGN_H * 4; const std::vector<std::pair<uint8_t*, size_t>> slow = {{t.posters.data(), t.posters.size()}, {t.signs.data() + firstCar, t.signs.size() - firstCar}};
    const bool kept = loadSlow(cache, key, slow);
    parallelFor(POSTERS + T_COUNT + SIGN_COUNT + CAR_LAYERS, 1, [&](int i) {
        if (kept && (i < POSTERS || i >= POSTERS + T_COUNT + SIGN_COUNT)) return;
        if (i < POSTERS) { Img m(POSTER_W, POSTER_H, 900 + i); paintPoster(i, m); store(m, &t.posters[size_t(i) * POSTER_W * POSTER_H * 4]); return; }
        i -= POSTERS;
        if (i < T_COUNT) {
            Img m(TEX_SIZE / 2, TEX_SIZE / 2, 100 + i); paintTile(i, m);
            // Print and paint that has sat under tube light for years: less colour, less white.
            float dull = i == T_VENDING || i == T_VENDING2 ? 0.50f : i == T_GRAFFITI1 || i == T_GRAFFITI2 ? 0.40f : i == T_BOOKS || i == T_MEDKIT ? 0.3f : 0.f;
            if (dull > 0) for (auto& q : m.p) { float l = dot(q.c, {0.3f, 0.59f, 0.11f}); q.c = lerp(q.c, vec3{l * 1.02f, l * 0.98f, l * 0.90f}, dull) * 0.74f; }
            std::vector<float> f(m.p.size() * 4); for (size_t k = 0; k < m.p.size(); k++) { f[k * 4] = m.p[k].c.x; f[k * 4 + 1] = m.p[k].c.y; f[k * 4 + 2] = m.p[k].c.z; f[k * 4 + 3] = m.p[k].a; }
            uint8_t* c = &t.tiles[i * tile]; t.layer[size_t(i) * 2] = buildSurface(i, f, c, &t.norm[i * tile], &t.high[i * tile / 4]); t.layer[size_t(i) * 2 + 1] = float(detailOf(i)) + (scanned(i) ? 0.3f : 0.f);  // the fraction tells the shader that a photo already brings fine detail
            vec3 s; float n = 0; for (size_t k = 0; k < tile; k += 4) if (c[k + 3] > 64) { s += vec3{std::pow(c[k] / 255.f, 2.2f), std::pow(c[k + 1] / 255.f, 2.2f), std::pow(c[k + 2] / 255.f, 2.2f)}; n++; }
            if (n > 0) t.avg[i] = s / n;
        } else if (i >= T_COUNT + SIGN_COUNT) {
            Img m(SIGN_W, SIGN_H, 500 + i); paintCar(i - T_COUNT - SIGN_COUNT, m); store(m, &t.signs[size_t(i - T_COUNT) * SIGN_W * SIGN_H * 4]);
        } else {
            Img m(SIGN_W, SIGN_H, 500 + i); paintSign(SIGN_BASE + i - T_COUNT, m); ageSign(SIGN_BASE + i - T_COUNT, m);
            store(m, &t.signs[size_t(i - T_COUNT) * SIGN_W * SIGN_H * 4]);
        }
    });
    if (!kept) saveSlow(cache, key, slow);
    for (int id : {int(T_VHS_COVERS), int(T_COOLER), int(T_SNACKS)}) {
        Img m(TEX_SIZE, TEX_SIZE, 700 + id); std::vector<uint8_t> hs(size_t(TEX_SIZE) * TEX_SIZE); stock(id, m, t, hs.data()); t.layer[size_t(id) * 2] = id == T_COOLER ? 0.09f : 0.12f; uint8_t *c = &t.tiles[id * tile], *n = &t.norm[id * tile]; vec3 sum; if (TILE_SIZE == TEX_SIZE) { store(m, c); std::copy(hs.begin(), hs.end(), &t.high[id * tile / 4]); } else enlarge(m, hs, c, &t.high[id * tile / 4]);
        for (size_t k = 0; k < tile; k += 4) { n[k] = n[k + 1] = 128; n[k + 2] = id == T_COOLER ? 60 : 92; n[k + 3] = 0; sum += vec3{std::pow(c[k] / 255.f, 2.2f), std::pow(c[k + 1] / 255.f, 2.2f), std::pow(c[k + 2] / 255.f, 2.2f)}; } t.avg[id] = sum / float(tile / 4);
    }
    paintPacks(&t.tiles[T_PACKS * tile], &t.norm[T_PACKS * tile]); t.layer[T_PACKS * 2] = 0; t.avg[T_PACKS] = {0.10f, 0.07f, 0.04f};
    paintPacks(&t.tiles[T_DRINKS * tile], &t.norm[T_DRINKS * tile], 16); t.layer[T_DRINKS * 2] = 0; t.avg[T_DRINKS] = {0.10f, 0.08f, 0.06f};
    buildNoise(t.noise);
}
// 10 x 10 cells of 100 pixels holding distances: capitals stand 58 pixels tall on a line 76 pixels down.
float UI_ADV[128];
void fontAtlas(std::vector<uint8_t>& out) {
    out.assign(1024 * 1024, 0); for (float& a : UI_ADV) a = 0.36f;
    for (int c = 33; c < 127; c++) {
        const int cx = ((c - 32) % 10) * 100, cy = ((c - 32) / 10) * 100; char s[2] = {char(c), 0}; Lettering l;
        if (letter(s, F_DIN, 58, 0.92f, 0, 0, l)) {
            std::vector<uint8_t> a(100 * 100, 0); const int ox = 14 + int(std::floor(l.left + 0.5f)), oy = 76 - int(l.base + 0.5f);
            for (int y = 0; y < l.h; y++) for (int x = 0; x < l.w; x++) if (x + ox >= 0 && x + ox < 100 && y + oy >= 0 && y + oy < 100) a[size_t(y + oy) * 100 + x + ox] = l.a[size_t(y) * l.w + x];
            auto d = outlineDistance(a, 100, 100); for (int y = 0; y < 100; y++) for (int x = 0; x < 100; x++) out[size_t(cy + y) * 1024 + cx + x] = uint8_t(sat(0.5f - d[size_t(y) * 100 + x] / 20) * 255);
            UI_ADV[c] = l.adv / 58;
        } else {
            const int g = (c >= 'a' && c <= 'z' ? c - 32 : c) - 32; if (g >= 64) continue; UI_ADV[c] = 1.0f;
            for (int y = 0; y < 100; y++) for (int x = 0; x < 100; x++) { int u = int((x - 14) / 58.f * 64), v = int((y - 14) / 64.f * 64); if (u >= 0 && v >= 0 && u < 64 && v < 64) out[size_t(cy + y) * 1024 + cx + x] = uint8_t(sat(0.5f + (BigFont::HALF * 1.12f - bigFont().d[g][v * 64 + u]) * 9) * 255); }
        }
    }
}
vec3 textureAverage(const TextureData& t, int tex) { return tex >= 0 && tex < T_COUNT ? t.avg[tex] : vec3{0.3f, 0.3f, 0.3f}; }
