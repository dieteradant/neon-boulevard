// Detailed surfaces. Each one has colour, height (in texels), roughness and metalness, and wraps at its edges.
#include "textures.h"
#include "type.h"
#include "scans.h"

namespace {
constexpr int N = TEX_SIZE;  // the grid all recipes count in: 512 steps across a tile
int K = 1, M = N;            // painted pixels per step, and across a tile

float vn(float x, float y, int px, int py, uint32_t s) {
    int xi = int(std::floor(x)), yi = int(std::floor(y)); float fx = x - xi, fy = y - yi;
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    auto w = [](int v, int p) { v %= p; return v < 0 ? v + p : v; };
    int x0 = w(xi, px), x1 = w(xi + 1, px), y0 = w(yi, py), y1 = w(yi + 1, py);
    return lerp(lerp(hashf(x0, y0, s), hashf(x1, y0, s), fx), lerp(hashf(x0, y1, s), hashf(x1, y1, s), fx), fy);
}
float fb(float u, float v, int cx, int cy, uint32_t s, int oct = 4) {
    float r = 0, a = 0.5f, n = 0; for (int o = 0; o < oct; o++) { r += a * vn(u * cx, v * cy, cx, cy, s + o * 31); n += a; a *= 0.5f; cx *= 2; cy *= 2; }
    return r / n;
}
// Same noise stretched to use the whole 0..1 range.
float fc(float u, float v, int cx, int cy, uint32_t s, int oct = 4) { return smooth(0.28f, 0.72f, fb(u, v, cx, cy, s, oct)); }
struct Wo { float f1, f2; uint32_t id; };
Wo worley(float u, float v, int cx, int cy, uint32_t s) {
    float x = u * cx, y = v * cy; int xi = int(std::floor(x)), yi = int(std::floor(y)); Wo o{9, 9, 0};
    for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {
        int gx = ((xi + i) % cx + cx) % cx, gy = ((yi + j) % cy + cy) % cy; uint32_t h = hash2(gx, gy, s);
        float dx = xi + i + (h & 1023) / 1023.f - x, dy = yi + j + ((h >> 10) & 1023) / 1023.f - y, d = std::sqrt(dx * dx + dy * dy);
        if (d < o.f1) { o.f2 = o.f1; o.f1 = d; o.id = h; } else if (d < o.f2) o.f2 = d;
    }
    return o;
}
struct Cell { float x, y, ex, ey; int ix, iy; };  // local position 0..1, distance to the nearest edge in texels
Cell cell(float u, float v, int nx, int ny, float shift) {
    Cell c; float fy = v * ny; int iy = int(std::floor(fy)); float fx = u * nx + (iy & 1) * shift; int ix = int(std::floor(fx));
    c.x = fx - ix; c.y = fy - iy; c.ex = std::min(c.x, 1 - c.x) * N / nx; c.ey = std::min(c.y, 1 - c.y) * N / ny; c.ix = ((ix % nx) + nx) % nx; c.iy = ((iy % ny) + ny) % ny; return c;
}
float bits(uint32_t h, int k) { return ((h >> k) & 255) / 255.f; }
vec3 mixc(vec3 a, vec3 b, float t) { return lerp(a, b, sat(t)); }

struct S { vec3 c; float h = 0, r = 0.85f, m = 0, a = 0.5f, sx = 0, sy = 0; };  // sx, sy: extra slope from a photo
struct Surf {
    std::vector<S> p; Rng rng; uint32_t seed;
    explicit Surf(uint32_t s) : p(size_t(M) * M), rng(s), seed(s) {}
    S& at(int x, int y) { return p[size_t(y & (M - 1)) * M + (x & (M - 1))]; }  // in pixels
    // Every pixel of a rectangle given in steps; f gets the pixel and its place in steps.
    template <class F> void area(float x0, float y0, float x1, float y1, F f) { for (int y = int(std::floor(y0 * K)); y < int(y1 * K); y++) for (int x = int(std::floor(x0 * K)); x < int(x1 * K); x++) f(at(x, y), (x + 0.5f) / K, (y + 0.5f) / K); }
    template <class F> void each(F f) { for (int y = 0; y < M; y++) for (int x = 0; x < M; x++) p[size_t(y) * M + x] = f((x + 0.5f) / M, (y + 0.5f) / M); }
    template <class F> void mod(F f) { for (int y = 0; y < M; y++) for (int x = 0; x < M; x++) f(p[size_t(y) * M + x], (x + 0.5f) / M, (y + 0.5f) / M); }
    void crack(float x, float y, float a, int len, float wd, float deep, float dark, int depth = 0) {
        const float a0 = a;
        for (int k = 0; k < len; k++) {
            const float w = wd * (1 - 0.7f * k / len) * K * (K > 1 ? 0.8f : 1.f); const int r = int(std::ceil(w)) + 1;
            for (int b = 0; b < K; b++) { const float X = (x + std::cos(a) * b / K) * K, Y = (y + std::sin(a) * b / K) * K; const int xi = int(std::floor(X)), yi = int(std::floor(Y));
                for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) { const float d = K > 1 ? std::hypot(xi + i + 0.5f - X, yi + j + 0.5f - Y) : std::sqrt(float(i * i + j * j)); if (d > w + 0.7f) continue; float t = sat(w + 0.7f - d); S& q = at(xi + i, yi + j); q.c = q.c * lerp(1, dark, t * 0.6f / K); q.h = std::min(q.h, -deep * t); q.r = std::max(q.r, 0.9f); } }
            x += std::cos(a); y += std::sin(a); a += rng.range(-0.42f, 0.42f) + (a0 - a) * 0.07f;
            if (depth < 2 && rng.f() < 0.012f) crack(x, y, a + (rng.f() < 0.5f ? 0.9f : -0.9f), int(len * 0.45f), wd * 0.7f, deep * 0.8f, dark, depth + 1);
        }
    }
    void cracks(int n, int len, float wd = 0.9f, float deep = 1.6f, float dark = 0.35f) { for (int i = 0; i < n; i++) crack(rng.range(0, N), rng.range(0, N), rng.range(0, 2 * PI), len + rng.irange(-len / 3, len / 3), wd, deep, dark); }
    // Fine lines. to = colour they show, amt = strength, dh = height change.
    void scratches(int n, float len, vec3 to, float amt, float dh, float ang = -9, float spread = 0.2f) {
        for (int i = 0; i < n; i++) {
            float x = rng.range(0, N), y = rng.range(0, N), a = ang < -8 ? rng.range(0, 2 * PI) : ang + rng.range(-spread, spread), l = len * rng.range(0.3f, 1.3f), k0 = amt * rng.range(0.4f, 1.0f);
            for (float t = 0; t < l; t += 0.7f / K) { float k = k0 * std::sin(PI * t / l); for (int b = 0; b < (i % 3 ? 1 : K); b++) { S& q = at(int((x + std::cos(a) * t) * K) + b, int((y + std::sin(a) * t) * K)); q.c = mixc(q.c, to, k * 0.5f); q.h += dh * k * 0.5f / K; } }
        }
    }
    void drip(float x, float y, float len, float wd, vec3 tint, float amt, float dr = 0) {
        for (int j = 0; j < int(len * K); j++) { float t = j / (len * K), w = wd * K * (0.6f + 0.6f * t), k = amt * (1 - t) * std::min(1.f, j / (4.f * K)); for (int i = -int(w) - 1; i <= int(w) + 1; i++) { float e = sat(1 - std::fabs(float(i)) / (w + 0.5f)); S& q = at(int((x + 1.5f * std::sin(j * 0.03f / K)) * K) + i, int(y * K) + j); q.c = mixc(q.c, q.c * tint, k * e); q.r += dr * k * e; } }
    }
    void drips(int n, float y0, float y1, float len, vec3 tint, float amt) { for (int i = 0; i < n; i++) drip(rng.range(0, N), rng.range(y0, y1), len * rng.range(0.4f, 1.3f), rng.range(1, 5), tint, amt * rng.range(0.4f, 1)); }
    void blot(float cx, float cy, float r, vec3 tint, float amt, float dr = 0, float ring = 0) {
        uint32_t s = rng.next(); r *= K; cx *= K; cy *= K; int R = int(r * 1.75f) + 1;
        for (int j = -R; j <= R; j++) for (int i = -R; i <= R; i++) {
            int x = int(cx) + i, y = int(cy) + j; float u = (x & (M - 1)) / float(M), v = (y & (M - 1)) / float(M), d = std::sqrt(float(i * i + j * j)) / r; if (d > 1.7f) continue; d += (fb(u, v, 16, 16, s, 3 + K) - 0.5f) * 1.3f; float k = 1 - smooth(0.7f, 1.0f, d); if (k <= 0) continue;
            if (ring > 0) k *= lerp(0.45f, 1.0f, smooth(1 - ring, 0.92f, d)); S& q = at(x, y); q.c = mixc(q.c, q.c * tint, k * amt); q.r += dr * k;
        }
    }
    void blots(int n, float r, vec3 tint, float amt, float dr = 0, float ring = 0) { for (int i = 0; i < n; i++) blot(rng.range(0, N), rng.range(0, N), r * rng.range(0.4f, 1.3f), tint, amt * rng.range(0.4f, 1), dr, ring); }
    void screw(float x, float y, float r, vec3 c, float metal = 0.9f) {
        const float a = rng.range(0, PI);
        area(x - r - 2, y - r - 2, x + r + 2, y + r + 2, [&](S& q, float X, float Y) { const float i = X - x, j = Y - y, d = std::hypot(i, j); if (d > r + 1.5f) return; if (d > r) { q.c = q.c * 0.5f; q.h -= 0.6f; return; } q.c = c * (0.85f + 0.3f * (1 - d / r)); q.h += 1.6f * std::sqrt(std::max(0.f, 1 - d * d / (r * r))); q.r = 0.4f; q.m = metal; if (std::fabs(i * std::sin(a) - j * std::cos(a)) < 0.7f) { q.h -= 1.4f; q.c = q.c * 0.35f; } });
    }
    // Raised (dh > 0) or sunken rectangle with a soft edge.
    void panel(float x0, float y0, float x1, float y1, float edge, float dh, float shade = 1) {
        area(x0, y0, x1, y1, [&](S& q, float x, float y) { const float d = std::min(std::min(x - x0, x1 - x), std::min(y - y0, y1 - y)), k = smooth(0, edge, d); q.h += dh * k; q.c = q.c * lerp(0.72f, shade, smooth(0, edge * 0.7f, d)); });
    }
};

const vec3 SOOT{0.42f, 0.38f, 0.35f}, RUSTY{0.62f, 0.36f, 0.20f}, GREASE{0.45f, 0.40f, 0.32f};

// ---------------------------------------------------------------- shared recipes
struct Brick { int nx, ny; vec3 pal[4]; vec3 mortar; float round = 1.6f, joint = 0.9f; };
S brick(const Brick& b, float u, float v, uint32_t s) {
    float wob = (fb(u, v, 24, 24, s + 5, 2) - 0.5f) * 0.004f; Cell c = cell(u + wob, v + wob, b.nx, b.ny, 0.5f); uint32_t h = hash2(c.ix, c.iy, s);
    float n = fb(u, v, 90, 90, s + 9, 2), d = std::min(c.ex, c.ey) - b.joint + (n - 0.5f) * 1.2f, k = smooth(0, b.round, d);
    vec3 col = b.pal[h & 3] * (0.78f + 0.44f * bits(h, 8)) * (0.72f + 0.56f * n); if (((h >> 16) & 31) == 0) col = col * 0.45f; if (((h >> 21) & 31) == 0) col = mixc(col, {0.55f, 0.5f, 0.45f}, 0.45f);
    float chip = smooth(0.80f, 0.88f, fb(u, v, 40, 40, s + 77, 3)) * k;
    vec3 mo = b.mortar * (0.65f + 0.6f * n);
    S o; o.c = mixc(mo, col, k); o.c = mixc(o.c, col * 1.25f, chip * 0.6f); o.h = k * (1.5f + 0.7f * bits(h, 12)) + (n - 0.5f) * 1.1f - chip * 1.0f; o.r = lerp(0.95f, 0.8f, k);
    float soot = fc(u, v, 3, 3, s + 40, 4); o.c = o.c * mixc({1.05f, 1.02f, 1}, SOOT * 1.35f, soot * 0.55f); return o;
}
S concrete(float u, float v, uint32_t s, vec3 base, float rough = 0.88f) {
    float a = fc(u, v, 3, 3, s, 5), b = fb(u, v, 24, 24, s + 3, 3), n = fb(u, v, 110, 110, s + 7, 2); Wo w = worley(u, v, 46, 46, s + 11); float pit = (bits(w.id, 4) > 0.95f) ? 0.8f * (1 - smooth(0.05f, 0.15f, w.f1)) : 0;
    S o; o.c = base * (0.74f + 0.36f * a) * (0.86f + 0.28f * b) * (0.88f + 0.24f * n) * (1 - 0.55f * pit); o.c = mixc(o.c, o.c * vec3{1.0f, 0.93f, 0.82f}, fc(u, v, 5, 5, s + 21)); o.h = (n - 0.5f) * 0.9f + (b - 0.5f) * 0.8f - pit * 1.8f; o.r = rough; return o;
}
S ceramic(float u, float v, int nx, int ny, vec3 a, vec3 b, vec3 grout, uint32_t s, float shift = 0, float rough = 0.18f, bool checker = false) {
    Cell c = cell(u, v, nx, ny, shift); uint32_t h = hash2(c.ix, c.iy, s); float n = fb(u, v, 70, 70, s + 1, 2), chip = bits(h, 9) > 0.88f && (c.x > 0.5f) == ((h >> 26) & 1) && (c.y > 0.5f) == ((h >> 27) & 1) ? 2.6f * smooth(3.4f, 0.4f, std::hypot(c.ex, c.ey)) : 0, d = std::min(c.ex, c.ey) - 0.40f - chip, k = smooth(0, 0.8f, d), damp = fc(u, v, 6, 6, s + 9, 4);
    bool odd = (c.ix + c.iy) & 1; vec3 col = checker ? (odd ? a : b) : mixc(a, b, bits(h, 3)); col = col * (0.86f + 0.22f * bits(h, 10)); float worn = fc(u, v, 4, 4, s + 4, 5);
    S o; o.c = mixc(grout * (1.15f - 0.75f * damp) * (0.75f + 0.5f * n), col * (0.94f + 0.10f * n), k); o.c = o.c * mixc({1, 1, 1}, {0.66f, 0.60f, 0.48f}, worn * 0.45f + (1 - smooth(0.2f, 3.2f, d)) * 0.30f * (0.4f + damp));
    o.h = k * 0.9f + 0.35f * smooth(0.6f, 3, d) + ((c.x - 0.5f) * (bits(h, 14) - 0.5f) + (c.y - 0.5f) * (bits(h, 20) - 0.5f)) * 1.6f * k + (n - 0.5f) * 0.10f; o.r = lerp(0.92f, rough + 0.25f * worn + 0.06f * (n - 0.5f), k);
    if (((h >> 5) & 63) == 0) { o.c = vec3{0.36f, 0.33f, 0.29f} * (0.6f + 0.6f * n); o.h = (n - 0.5f) * 1.2f; o.r = 0.95f; } return o;
}
S planks(float u, float v, int n, bool vert, vec3 base, float rough, uint32_t s, float gap = 1.0f) {
    float ac = vert ? u : v, al = vert ? v : u; float f = ac * n; int i = int(std::floor(f)); float x = f - i, e = std::min(x, 1 - x) * N / n; uint32_t h = hash2(i % n, 3, s); float off = bits(h, 4), a2 = al + off; a2 -= std::floor(a2);
    float warp = fb(a2, x * 0.35f + i * 0.37f, 3, 7, s + 20 + i % 3, 3), ring = std::fabs(std::sin((x * 2.2f + warp * 5.5f + bits(h, 12) * 6) * PI)), fine = vn(al * 24, ac * int(M * 0.62f), 24, int(M * 0.62f), s + 2), pore = vn(al * 60, ac * N * 0.5f, 60, N / 2, s + 6);
    float je = std::min(a2, 1 - a2) * N; float k = smooth(gap * 0.4f, gap + std::min(1.3f, gap * 1.8f), std::min(e, je)); vec3 col = base * (0.62f + 0.6f * bits(h, 20)) * (0.74f + 0.34f * ring) * (0.80f + 0.36f * fine); if (pore > 0.8f) col = col * 0.72f;
    float wear = fc(u, v, 4, 4, s + 30, 5); S o; o.c = mixc(base * 0.10f, col, k); o.c = o.c * mixc({1.05f, 1.03f, 1}, SOOT * 1.3f, wear * 0.6f); o.h = k * 2.0f + (fine - 0.5f) * 0.6f / K + (ring - 0.5f) * 0.3f + (bits(h, 8) - 0.5f) * 0.8f; o.r = rough + 0.28f * wear + (1 - k) * 0.3f; return o;
}
S steel(float u, float v, vec3 c, uint32_t s, float rough, float metal, float brush = 0.2f, bool vert = true) {
    const int fine = int(M * 0.7f); float b = vert ? vn(u * fine, v * 10, fine, 10, s) : vn(u * 10, v * fine, 10, fine, s), a = fc(u, v, 4, 4, s + 3, 5), n = fb(u, v, 80, 80, s + 8, 2); S o; o.c = c * (1 - brush * 0.5f + brush * b) * (0.80f + 0.28f * a) * (0.92f + 0.16f * n); o.h = (b - 0.5f) * brush * 1.2f / K + (n - 0.5f) * 0.25f; o.r = rough + 0.22f * (1 - a) + (b - 0.5f) * 0.05f; o.m = metal; return o;
}
// Rust eats in from noise; lo..hi is the threshold range.
void rust(Surf& s, float lo, float hi, float bump = 1.2f) {
    uint32_t q = s.seed + 900; s.mod([&](S& o, float u, float v) { float n = fb(u, v, 5, 5, q, 5) * 0.75f + fb(u, v, 60, 60, q + 2, 2) * 0.25f, k = smooth(lo, hi, n); if (k <= 0) return; float g = fb(u, v, 70, 70, q + 4, 2); vec3 r = mixc({0.085f, 0.048f, 0.031f}, {0.235f, 0.130f, 0.070f}, g * 1.3f - 0.2f); o.c = mixc(o.c, r, k); o.h += k * (g - 0.35f) * bump * 1.6f; o.r = lerp(o.r, 0.95f, k); o.m = lerp(o.m, 0.05f, k); });
}
S carpet(float u, float v, vec3 c, uint32_t s) { float t = hashf(int(u * M), int(v * M), s), t2 = vn(u * 170, v * 170, 170, 170, s + 2), w = fc(u, v, 3, 3, s + 5, 5), pile = fb(u, v, 20, 20, s + 8, 3); S o; o.c = c * (0.62f + 0.40f * t + 0.25f * t2) * (0.78f + 0.3f * pile) * mixc({1.02f, 1, 1}, {0.62f, 0.57f, 0.52f}, w * 0.7f); o.h = t * 1.3f / K + t2 * 1.0f + pile; o.r = 1; return o; }
S cloth(float u, float v, vec3 c, uint32_t s, float rough = 0.95f, float soil = 1) { int x = int(u * M), y = int(v * M); float weave = ((x + y) & 1) ? 0.9f : 1.06f, t = hashf(x, y, s), f = fc(u, v, 4, 4, s + 3, 4); S o; o.c = c * weave * (0.86f + 0.2f * t) * lerp(0.96f, 0.8f + 0.25f * f, soil); o.h = (((x & 1) ^ (y & 1)) * 0.5f + t * 0.4f) / K + f * 1.5f * soil; o.r = rough; return o; }
S hide(float u, float v, vec3 c, uint32_t s, int cells, float rough) { Wo w = worley(u, v, cells, cells, s); float e = smooth(0.02f, 0.22f, w.f2 - w.f1), f = fc(u, v, 5, 5, s + 3, 4), n = fb(u, v, 70, 70, s + 4, 2); S o; o.c = c * (0.55f + 0.55f * e) * (0.72f + 0.42f * f) * (0.85f + 0.3f * n); o.h = e * 1.3f + f * 2.0f; o.r = rough + (1 - e) * 0.25f; return o; }

// Walls behind the facade windows, then glass and frames. style: 0 brick, 1 glass tower, 2 deco, 3 concrete bands, 4 tan
void facade(Surf& s, int style) {
    uint32_t q = s.seed; const Brick red{18, 52, {{0.40f, 0.17f, 0.12f}, {0.34f, 0.14f, 0.10f}, {0.45f, 0.21f, 0.15f}, {0.30f, 0.13f, 0.11f}}, {0.33f, 0.29f, 0.26f}}, tan{18, 52, {{0.52f, 0.42f, 0.29f}, {0.46f, 0.36f, 0.25f}, {0.57f, 0.47f, 0.33f}, {0.42f, 0.34f, 0.25f}}, {0.38f, 0.34f, 0.29f}};
    s.each([&](float u, float v) -> S { switch (style) { case 0: return brick(red, u, v, q); case 4: return brick(tan, u, v, q); case 1: return steel(u, v, {0.10f, 0.11f, 0.13f}, q, 0.35f, 0.7f, 0.1f); case 2: return concrete(u, v, q, {0.46f, 0.40f, 0.35f}); default: return concrete(u, v, q, {0.42f, 0.41f, 0.39f}); } });
    if (style == 2) for (int x0 = 0; x0 < N; x0 += 256) s.area(x0, 0, x0 + 22, N, [&](S& o, float x, float) { const float i = x - x0, k = 1 - std::pow(std::fabs(i / 11 - 1), 6.f); o.h += 4 * k; o.c = o.c * (std::fmod(i, 7.f) < 2 ? 0.7f : 1.1f); });
    if (style == 3) s.area(0, 0, N, N, [&](S& o, float x, float y) { if (y > 358 && y < 372) { o.c = o.c * 0.45f; o.h -= 3; } if (y > 126 && y < 138) { o.c = o.c * 0.55f; o.h -= 2; } if (std::fabs(std::fmod(y, 128.f) - 2.5f) < 0.55f || std::fabs(std::fmod(x, 256.f) - 2.5f) < 0.55f) { o.c = o.c * 0.6f; o.h -= 1.4f; } });
    for (int i = 0; i < 2; i++) {
        float x0 = i * 256 + 48, x1 = i * 256 + 208, y0 = 112, y1 = 392; if (style == 1) { x0 = i * 256 + 5; x1 = i * 256 + 251; y0 = 60; y1 = 506; } if (style == 2) { x0 = i * 256 + 68; x1 = i * 256 + 188; y0 = 80; y1 = 432; } if (style == 3) { x0 = i * 256 + 4; x1 = i * 256 + 252; y0 = 140; y1 = 360; }
        bool metal = style == 1 || style == 3; S fr; fr.c = metal ? vec3{0.13f, 0.13f, 0.14f} : style == 0 ? vec3{0.36f, 0.33f, 0.28f} : vec3{0.24f, 0.20f, 0.16f}; fr.r = metal ? 0.4f : 0.7f; fr.m = metal ? 0.6f : 0; fr.h = -3;
        float t = metal ? 5 : 9;
        s.area(x0 - t, y0 - t, x1 + t, y1 + t, [&](S& o, float x, float y) { if (x >= x0 && x < x1 && y >= y0 && y < y1) { o.c = {0.9f, 0.9f, 0.9f}; o.h = -5; o.r = 0.06f; o.m = 0; o.a = 0.93f; } else { float g = 0.8f + 0.4f * fb(x / N, y / N, 60, 60, q + 3, 2); o = fr; o.c = o.c * g; } });
        auto bar = [&](float a, float b, float c, float d) { s.area(a, b, c, d, [&](S& o, float, float) { o = fr; o.h = -3.5f; }); };
        if (style == 1) { bar(x0 + 120, y0, x0 + 125, y1); bar(x0, y0 + 330, x1, y0 + 336); } else if (style == 3) { bar(x0 + 122, y0, x0 + 128, y1); } else { bar((x0 + x1) / 2 - 3, y0, (x0 + x1) / 2 + 3, y1); bar(x0, (y0 + y1) / 2 - 4, x1, (y0 + y1) / 2 + 4); }
        if (!metal) {  // stone sill and lintel, then the streaks that run down from them
            s.area(x0 - 20, y1 + t, x1 + 20, y1 + t + 16, [&](S& o, float x, float y) { o = concrete(x / N, y / N, q + 50, {0.44f, 0.41f, 0.36f}); o.h += 4; if (y > y1 + t + 14) { o.c = o.c * 0.5f; o.h -= 3; } });
            s.area(x0 - 14, y0 - t - 20, x1 + 14, y0 - t, [&](S& o, float x, float y) { o = concrete(x / N, y / N, q + 51, {0.40f, 0.37f, 0.32f}); o.h += 2.5f; });
            for (int k = 0; k < 10; k++) s.drip(s.rng.range(x0 - 16, x1 + 16), y1 + t + 16, s.rng.range(40, 100), s.rng.range(1, 5), {0.38f, 0.34f, 0.30f}, 0.8f);
        }
    }
}

bool paintSurface(int id, Surf& s) {
    const uint32_t q = s.seed; Rng& R = s.rng;
    switch (id) {
    case T_ASPHALT:
        s.each([&](float u, float v) { Wo w = worley(u, v, 172, 172, q); float st = 1 - smooth(0.25f, 0.5f, w.f1), n = fb(u, v, 6, 6, q + 3, 5), l = bits(w.id, 9); S o; o.c = vec3{0.150f, 0.148f, 0.152f} * (0.62f + 0.55f * n) * (0.75f + 0.25f * hashf(int(u * M), int(v * M), q)); o.c = mixc(o.c, vec3{0.34f, 0.325f, 0.30f} * (0.35f + 0.9f * l), st * 0.42f * smooth(0.35f, 0.6f, n)); o.h = st * 0.42f * (0.5f + l) + (n - 0.5f) * 2; o.r = 0.86f; return o; });
        s.cracks(5, 260, 1.0f, 2.2f, 0.25f); for (int i = 0; i < 2; i++) { float a = R.range(0, 6.3f), x = R.range(0, N), y = R.range(0, N); s.crack(x, y, a, 420, 2.6f, 0.2f, 0.42f, 2); }  // tar-sealed seams
        s.blots(4, 34, {0.42f, 0.40f, 0.42f}, 0.75f, -0.35f); s.blots(6, 14, {0.35f, 0.33f, 0.35f}, 0.8f, -0.4f); break;
    case T_SIDEWALK:
        s.each([&](float u, float v) { S o = concrete(u, v, q, {0.37f, 0.36f, 0.345f}); Cell c = cell(u, v, 2, 2, 0); uint32_t h = hash2(c.ix, c.iy, q); float e = std::min(c.ex, c.ey), k = smooth(1.0f, 4.5f, e), t = smooth(4, 12, e); o.c = o.c * (0.84f + 0.3f * bits(h, 5)); o.c = o.c * (0.25f + 0.75f * k); o.h += k * 3.5f + t * 0.8f + (c.x - 0.5f) * (bits(h, 9) - 0.5f) * 5; return o; });
        s.mod([&](S& o, float u, float v) { float g = hashf(int(u * M), int(v * M), q + 60), a = fb(u, v, 170, 170, q + 61, 1), w = fc(u, v, 2, 2, q + 62, 6), edge = fb(u, v, 30, 30, q + 63, 3); Cell c = cell(u, v, 2, 2, 0); float e = std::min(c.ex, c.ey); o.c = o.c * (0.86f + 0.28f * g) * (0.90f + 0.22f * a); o.c = mixc(o.c, o.c * vec3{0.60f, 0.56f, 0.52f}, w * 0.75f); o.c = o.c * lerp(0.62f, 1.f, smooth(2, 26, e + (edge - 0.5f) * 30)); if (e < 7 && edge > 0.66f) { o.h -= 2.6f; o.c = o.c * 0.72f; } o.r = 0.90f - 0.10f * w; });
        s.cracks(2, 230, 0.6f, 2.0f, 0.30f); for (int i = 0; i < 7; i++) s.blot(R.range(0, N), R.range(0, N), R.range(1.2f, 2.6f), {0.62f, 0.60f, 0.60f}, 0.6f, -0.1f); s.blots(5, 54, SOOT * 1.45f, 0.6f, -0.2f, 0.4f); s.blots(2, 30, GREASE, 0.6f, -0.3f); break;
    case T_CONCRETE: s.each([&](float u, float v) { return concrete(u, v, q, {0.40f, 0.39f, 0.37f}); }); s.cracks(3, 200, 0.7f, 1.6f, 0.45f); s.blots(5, 46, SOOT * 1.4f, 0.6f, 0, 0.3f); s.drips(14, 0, N, 150, {0.62f, 0.56f, 0.48f}, 0.5f); break;
    case T_CONCRETE_PANEL:
        s.each([&](float u, float v) { S o = concrete(u, v, q, {0.43f, 0.42f, 0.395f}); float e = std::min(std::min(u, 1 - u), std::min(v, 1 - v)) * N, k = smooth(1, 5, e); o.h += k * 4; o.c = o.c * (0.35f + 0.65f * k); o.h += 0.5f * std::sin(v * N * 0.196f); return o; });
        for (int i = 0; i < 4; i++) { float x = 80 + (i & 1) * 352, y = 80 + (i >> 1) * 352; s.area(x - 9, y - 9, x + 9, y + 9, [&](S& o, float a, float b) { if ((a - x) * (a - x) + (b - y) * (b - y) < 70) { o.h = -5; o.c = o.c * 0.35f; } }); s.drip(x, y + 8, 110, 4, {0.45f, 0.38f, 0.30f}, 0.8f); }
        s.drips(20, 0, 30, 220, {0.55f, 0.50f, 0.43f}, 0.7f); s.cracks(2, 160, 0.7f); break;
    case T_CINDER: {  // blocks of pressed grit, painted over more than once: they differ little, and only the joints and a few open pores show
        s.each([&](float u, float v) { const float wob = (fb(u, v, 24, 24, q + 5, 2) - 0.5f) * 0.0016f; const Cell c = cell(u + wob, v + wob, 10, 20, 0.5f); const uint32_t id2 = hash2(c.ix, c.iy, q); const float n = fb(u, v, 120, 120, q + 9, 2), big = fc(u, v, 3, 3, q + 40, 4), e = std::min(c.ex, c.ey) - 1.5f + (n - 0.5f) * 0.7f, k = smooth(0, 1.7f, e); const Wo w = worley(u, v, 230, 230, q + 6); const float pore = bits(w.id, 3) > 0.90f ? 1 - smooth(0.12f, 0.30f, w.f1) : 0;
            S o; o.c = vec3{0.392f, 0.388f, 0.362f} * (0.94f + 0.12f * bits(id2, 8)) * (0.86f + 0.24f * n) * (0.84f + 0.26f * big); o.c = o.c * lerp(0.74f, 1.f, k) * (1 - 0.38f * pore); o.h = k * (2.0f + 0.35f * bits(id2, 12)) + (n - 0.5f) * 0.7f - pore * 0.6f; o.r = 0.84f; return o; }); s.drips(16, 0, N, 160, {0.55f, 0.50f, 0.42f}, 0.55f); s.cracks(2, 140); break; }
    case T_BRICK_RED: case T_CRACK: { Brick b{18, 52, {{0.40f, 0.165f, 0.115f}, {0.33f, 0.135f, 0.10f}, {0.45f, 0.21f, 0.145f}, {0.29f, 0.125f, 0.105f}}, {0.34f, 0.30f, 0.265f}}; s.each([&](float u, float v) { return brick(b, u, v, id == T_CRACK ? 100u * 7 + T_BRICK_RED : q); }); s.drips(16, 0, N, 170, {0.50f, 0.46f, 0.42f}, 0.6f); s.blots(3, 40, {1.5f, 1.45f, 1.4f}, 0.35f);
        if (id == T_CRACK) { for (int i = 0; i < 8; i++) s.crack(256, 256, i * 0.785f + R.range(-0.25f, 0.25f), 210, 2.6f, 5, 0.14f, 2); s.blot(256, 256, 34, {0.1f, 0.09f, 0.09f}, 1); } break; }
    case T_BRICK_TAN: { Brick b{18, 52, {{0.50f, 0.40f, 0.27f}, {0.44f, 0.34f, 0.23f}, {0.55f, 0.45f, 0.31f}, {0.40f, 0.32f, 0.23f}}, {0.36f, 0.32f, 0.27f}}; s.each([&](float u, float v) { return brick(b, u, v, q); }); s.drips(20, 0, N, 180, {0.48f, 0.43f, 0.37f}, 0.65f); break; }
    case T_BRICK_DARK: { Brick b{18, 52, {{0.205f, 0.135f, 0.12f}, {0.17f, 0.12f, 0.112f}, {0.235f, 0.155f, 0.135f}, {0.15f, 0.108f, 0.105f}}, {0.17f, 0.155f, 0.145f}}; s.each([&](float u, float v) { return brick(b, u, v, q); }); s.drips(14, 0, N, 170, {0.5f, 0.46f, 0.42f}, 0.6f); s.blots(4, 30, {1.5f, 1.45f, 1.4f}, 0.4f, 0, 0.5f); break; }
    case T_STONE: { Brick b{8, 16, {{0.42f, 0.38f, 0.32f}, {0.38f, 0.345f, 0.295f}, {0.46f, 0.42f, 0.355f}, {0.36f, 0.335f, 0.295f}}, {0.22f, 0.20f, 0.18f}, 4, 1.2f}; s.each([&](float u, float v) { S o = brick(b, u, v, q); o.h += (fb(u, v, 30, 30, q + 8, 3) - 0.5f) * 4; return o; }); s.drips(18, 0, N, 190, {0.5f, 0.45f, 0.38f}, 0.6f); break; }
    case T_STUCCO: s.each([&](float u, float v) { Wo w = worley(u, v, 300, 300, q); const float sand = (1 - smooth(0.05f, 0.6f, w.f1)) * bits(w.id, 4), n = fb(u, v, 90, 90, q, 4), a = fc(u, v, 3, 3, q + 2, 6), b = fb(u, v, 11, 17, q + 5, 5); S o; o.c = vec3{0.60f, 0.575f, 0.53f} * (0.72f + 0.30f * a) * (0.90f + 0.13f * n + 0.11f * sand) * (0.93f + 0.14f * b); o.c = o.c * mixc({1, 1, 1}, {0.55f, 0.50f, 0.42f}, smooth(0.72f, 1.0f, v) * (0.5f + 0.5f * n)); o.h = sand * 0.42f + n * 0.45f + b * 3.0f; o.r = 0.93f; return o; }); s.cracks(3, 150, 0.35f, 1.3f, 0.55f); s.drips(26, 0, N, 190, {0.58f, 0.52f, 0.44f}, 0.55f); s.blots(2, 34, {0.62f, 0.60f, 0.58f}, 0.8f); break;
    case T_ROOF_GRAVEL: s.each([&](float u, float v) { Wo w = worley(u, v, 74, 74, q); float st = std::sqrt(std::max(0.f, 1 - w.f1 * w.f1 * 2.2f)), l = bits(w.id, 6); S o; o.c = vec3{0.33f, 0.315f, 0.295f} * (0.45f + 0.95f * l) * (0.35f + 0.65f * st); o.h = st * 4; o.r = 0.92f; return o; }); s.blots(6, 60, SOOT, 0.5f); break;
    case T_ROOF_TAR: s.each([&](float u, float v) { S o; float n = fb(u, v, 60, 60, q, 3), a = fc(u, v, 4, 4, q + 1, 5), e = std::fabs(v * 2 - std::floor(v * 2) - 0.02f) * N / 2; o.c = vec3{0.105f, 0.10f, 0.10f} * (0.6f + 0.6f * a) * (0.7f + 0.6f * n); o.h = n * 2 + (e < 5 ? 2 * (1 - e / 5) : 0) + a * 2; o.r = 0.7f + 0.25f * n; return o; }); s.blots(7, 40, {1.7f, 1.6f, 1.5f}, 0.35f, 0, 0.4f); break;
    case T_METAL: s.each([&](float u, float v) { S o = steel(u, v, {0.36f, 0.365f, 0.36f}, q, 0.5f, 0.35f, 0.1f); float e = std::min(std::min(u, 1 - u), std::min(v, 1 - v)) * N; o.h += smooth(1, 6, e) * 3.5f; o.c = o.c * (0.35f + 0.65f * smooth(0, 4, e)); return o; });
        s.scratches(60, 46, {0.62f, 0.62f, 0.60f}, 0.7f, -0.5f); rust(s, 0.60f, 0.72f); for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) s.screw(64 + i * 128, 64 + j * 128, 4, {0.42f, 0.42f, 0.40f}); s.drips(12, 0, N, 100, RUSTY, 0.7f); break;
    case T_METAL_DARK: s.each([&](float u, float v) { S o = steel(u, v, {0.145f, 0.15f, 0.155f}, q, 0.42f, 0.6f, 0.14f); float e = std::min(std::min(u, 1 - u), std::min(v, 1 - v)) * N; o.h += smooth(1, 6, e) * 2.5f; o.c = o.c * (0.5f + 0.5f * smooth(0, 4, e)); return o; }); s.scratches(70, 40, {0.40f, 0.39f, 0.37f}, 0.6f, -0.4f); rust(s, 0.70f, 0.80f, 0.7f); break;
    case T_CORRUGATED: s.each([&](float u, float v) { S o = steel(u, v, {0.37f, 0.375f, 0.365f}, q, 0.45f, 0.6f, 0.1f); float x = std::sin(u * 2 * PI * 32); o.h += x * 3.2f; o.c = o.c * (0.78f + 0.22f * x); return o; }); rust(s, 0.52f, 0.66f); s.drips(30, 0, N, 180, RUSTY, 0.8f); break;
    case T_SHUTTER: s.each([&](float u, float v) { S o = steel(u, v, {0.33f, 0.34f, 0.34f}, q, 0.42f, 0.6f, 0.12f, false); float f = v * 32; f -= std::floor(f); o.h += (f < 0.12f ? -3.5f : std::sin((f - 0.12f) / 0.88f * PI) * 3); o.c = o.c * (f < 0.12f ? 0.3f : 0.75f + 0.3f * std::sin((f - 0.12f) / 0.88f * PI)); return o; }); rust(s, 0.58f, 0.7f); s.drips(24, 0, N, 130, RUSTY, 0.7f); s.scratches(30, 60, {0.6f, 0.6f, 0.58f}, 0.6f, -0.4f, 0); break;
    case T_CHROME: s.each([&](float u, float v) { S o = steel(u, v, {0.60f, 0.61f, 0.62f}, q, 0.20f, 0.95f, 0.10f, false); float f = v * 24; f -= std::floor(f); o.h += std::sin(f * PI) * 3.2f - (f < 0.1f || f > 0.9f ? 2.f : 0.f); o.c = o.c * (0.62f + 0.38f * std::sin(f * PI)); return o; }); s.scratches(50, 60, {0.8f, 0.8f, 0.8f}, 0.35f, -0.25f, 0, 0.1f); s.drips(18, 0, N, 160, {0.6f, 0.55f, 0.47f}, 0.5f); s.blots(6, 16, {0.65f, 0.58f, 0.48f}, 0.6f, 0.3f); break;
    case T_STEEL: s.each([&](float u, float v) { return steel(u, v, {0.50f, 0.505f, 0.51f}, q, 0.27f, 0.92f, 0.10f, false); }); s.scratches(70, 40, {0.72f, 0.72f, 0.72f}, 0.3f, -0.2f, 0, 0.5f); s.blots(6, 26, {0.70f, 0.64f, 0.54f}, 0.45f, 0.25f); break;
    case T_RUST: s.each([&](float u, float v) { return steel(u, v, {0.22f, 0.22f, 0.22f}, q, 0.6f, 0.5f, 0.1f); }); rust(s, 0.38f, 0.52f, 2.0f); s.drips(20, 0, N, 120, RUSTY, 0.6f); break;
    case T_DIAMOND: s.each([&](float u, float v) { S o = steel(u, v, {0.30f, 0.305f, 0.31f}, q, 0.42f, 0.8f, 0.08f); Cell c = cell(u, v, 24, 24, 0); bool f = (c.ix + c.iy) & 1; float x = c.x - 0.5f, y = c.y - 0.5f, a = f ? x + y : x - y, b = f ? x - y : x + y, d = 1 - smooth(0.6f, 1.0f, std::sqrt(a * a * 5.2f + b * b * 60)); o.h += d * 3; o.c = mixc(o.c, vec3{0.52f, 0.52f, 0.51f}, d * 0.55f); o.r -= 0.12f * d; return o; }); s.blots(7, 40, SOOT, 0.7f, 0.2f); rust(s, 0.64f, 0.74f); break;
    case T_WOOD_FLOOR: s.each([&](float u, float v) { return planks(u, v, 24, false, {0.285f, 0.185f, 0.112f}, 0.34f, q, 0.40f); }); s.scratches(80, 50, {0.42f, 0.31f, 0.21f}, 0.45f, -0.4f); break;
    case T_WOOD_PANEL: s.each([&](float u, float v) { return planks(u, v, 16, true, {0.205f, 0.128f, 0.078f}, 0.36f, q, 0.75f); }); break;
    case T_WOOD_PLANK: s.each([&](float u, float v) { return planks(u, v, 14, false, {0.40f, 0.31f, 0.205f}, 0.82f, q, 1.8f); }); s.blots(8, 30, SOOT, 0.5f); break;
    case T_WOOD_DARK: s.each([&](float u, float v) { return planks(u, v, 6, true, {0.165f, 0.095f, 0.058f}, 0.34f, q, 0.8f); }); s.scratches(40, 40, {0.32f, 0.22f, 0.15f}, 0.4f, -0.3f); break;
    case T_CARPET_CINEMA: s.each([&](float u, float v) { float a = std::sin(u * 2 * PI * 8) + std::sin(v * 2 * PI * 8), b = std::sin((u + v) * 2 * PI * 8) * std::sin((u - v) * 2 * PI * 8); vec3 c{0.27f, 0.035f, 0.045f}; if (std::fabs(a) < 0.11f) c = {0.40f, 0.29f, 0.12f}; else if (b > 0.8f) c = {0.12f, 0.05f, 0.09f}; return carpet(u, v, c, q); }); s.blots(8, 34, {0.5f, 0.45f, 0.42f}, 0.8f); break;
    case T_CARPET_GREY: s.each([&](float u, float v) { Cell c = cell(u, v, 8, 8, 0); float e = std::min(c.ex, c.ey); S o = carpet(u, v, vec3{0.205f, 0.212f, 0.225f} * (((c.ix + c.iy) & 1) ? 0.95f : 1.03f), q); if (e < 0.6f) { o.c = o.c * 0.80f; o.h -= 0.6f; } return o; }); s.blots(8, 30, {0.5f, 0.45f, 0.4f}, 0.8f); break;
    case T_CARPET_HOTEL: s.each([&](float u, float v) { float x = u * 8, y = v * 8; x = std::fabs(x - std::floor(x) - 0.5f); y = std::fabs(y - std::floor(y) - 0.5f); float d = x + y; vec3 c{0.215f, 0.095f, 0.075f}; if (d > 0.42f && d < 0.48f) c = {0.36f, 0.26f, 0.13f}; else if (d < 0.13f) c = {0.10f, 0.15f, 0.12f}; return carpet(u, v, c, q); }); s.blots(8, 36, {0.5f, 0.45f, 0.42f}, 0.75f); break;
    case T_CARPET_BLUE: s.each([&](float u, float v) { Wo w = worley(u, v, 14, 14, q + 9); vec3 c{0.075f, 0.09f, 0.17f}; if (w.f1 < 0.10f) c = bits(w.id, 3) < 0.35f ? vec3{0.42f, 0.34f, 0.13f} : vec3{0.13f, 0.19f, 0.34f}; return carpet(u, v, c, q); }); s.blots(9, 34, {0.5f, 0.46f, 0.44f}, 0.8f); break;
    case T_TILE_CHECK: s.each([&](float u, float v) { return ceramic(u, v, 13, 13, {0.60f, 0.575f, 0.52f}, {0.055f, 0.053f, 0.055f}, {0.24f, 0.22f, 0.195f}, q, 0, 0.2f, true); }); s.scratches(60, 40, {0.4f, 0.38f, 0.35f}, 0.35f, -0.3f); s.blots(6, 28, GREASE, 0.5f, 0.2f); break;
    case T_TILE_WHITE: s.each([&](float u, float v) { return ceramic(u, v, 26, 26, {0.62f, 0.645f, 0.62f}, {0.56f, 0.59f, 0.565f}, {0.44f, 0.42f, 0.37f}, q); }); s.drips(16, 0, N, 130, {0.62f, 0.53f, 0.38f}, 0.6f); break;
    case T_TILE_SUBWAY: s.each([&](float u, float v) { S o = ceramic(u, v, 20, 40, {0.62f, 0.61f, 0.54f}, {0.555f, 0.545f, 0.48f}, {0.30f, 0.28f, 0.24f}, q, 0.5f, 0.14f); if (v > 0.4375f && v < 0.5625f) o.c = o.c * vec3{0.10f, 0.34f, 0.27f}; return o; }); s.drips(26, 0, N, 200, {0.50f, 0.42f, 0.30f}, 0.7f); s.cracks(3, 120, 0.6f, 0.8f, 0.4f); s.blots(5, 34, SOOT, 0.6f, 0.3f); break;
    case T_LINO: s.each([&](float u, float v) { S o = ceramic(u, v, 13, 13, {0.46f, 0.42f, 0.34f}, {0.41f, 0.375f, 0.305f}, {0.27f, 0.245f, 0.205f}, q, 0, 0.34f); float n = fb(u, v, 50, 50, q + 70, 2); o.c = o.c * (0.8f + 0.4f * n); return o; }); s.scratches(110, 44, {0.24f, 0.22f, 0.19f}, 0.55f, -0.2f); s.blots(8, 32, GREASE * 1.2f, 0.6f, 0.15f); break;
    case T_MARBLE: case T_MARBLE_DARK: { bool w = id == T_MARBLE; vec3 a = w ? vec3{0.56f, 0.535f, 0.49f} : vec3{0.062f, 0.064f, 0.070f}, b = w ? vec3{0.30f, 0.27f, 0.245f} : vec3{0.30f, 0.265f, 0.20f};
        s.each([&](float u, float v) { float n = fb(u, v, 4, 4, q, 6), t = std::pow(1 - std::fabs(std::sin((u + v) * 2 * PI + n * 10)), 9.f), t2 = std::pow(1 - std::fabs(std::sin((u * 2 - v) * 2 * PI + n * 17)), 16.f); Cell c = cell(u, v, 4, 4, 0); uint32_t h = hash2(c.ix, c.iy, q); float e = std::min(c.ex, c.ey), k = smooth(0.3f, 1.6f, e); S o; o.c = mixc(a * (0.72f + 0.5f * n) * (0.9f + 0.2f * bits(h, 7)), b, t * 0.65f + t2 * 0.35f); o.c = o.c * (0.35f + 0.65f * k); o.h = k * 1.0f + ((c.x - 0.5f) * (bits(h, 14) - 0.5f) + (c.y - 0.5f) * (bits(h, 20) - 0.5f)) * 1.4f; o.r = 0.115f + 0.035f * fc(u, v, 5, 5, q + 4, 4) + (1 - k) * 0.5f; return o; }); s.scratches(50, 40, w ? vec3{0.35f, 0.33f, 0.3f} : vec3{0.2f, 0.2f, 0.2f}, 0.3f, -0.15f); break; }
    case T_WALLPAPER: s.each([&](float u, float v) { float n = fb(u, v, 90, 90, q, 2), a = fc(u, v, 3, 3, q + 2, 5); float x = u * 24; int i = int(x); x -= i; vec3 c = (i & 1) ? vec3{0.42f, 0.355f, 0.225f} : vec3{0.365f, 0.295f, 0.18f}; if (x < 0.06f) c = {0.25f, 0.17f, 0.10f};
            float cx = u * 12, cy = v * 16 + (int(cx) & 1) * 0.5f; cx = cx - std::floor(cx) - 0.5f; cy = cy - std::floor(cy) - 0.5f; float an = std::atan2(cy, cx), r = std::sqrt(cx * cx + cy * cy * 0.6f), pet = 0.15f + 0.06f * std::cos(an * 6); if (r < pet) c = mixc(c, {0.30f, 0.115f, 0.085f}, 0.75f); if (r < 0.05f) c = {0.44f, 0.33f, 0.14f}; if (std::fabs(r - 0.30f - 0.05f * std::cos(an * 4)) < 0.018f) c = mixc(c, {0.22f, 0.16f, 0.09f}, 0.6f);
            S o; o.c = c * (0.70f + 0.36f * a) * (0.84f + 0.3f * n); o.h = n * 0.7f; o.r = 0.8f; if (v > 0.914f) { S w = planks(u, v, 32, false, {0.215f, 0.125f, 0.07f}, 0.4f, q + 9); float t = (v - 0.914f) / 0.086f; w.h = 5 * std::sin(std::min(1.f, t * 3) * PI / 2); w.c = w.c * (t < 0.08f ? 0.4f : 1); return w; } return o; });
        s.drips(16, 0, 380, 200, {0.62f, 0.50f, 0.34f}, 0.65f); s.blots(5, 46, {0.66f, 0.55f, 0.40f}, 0.75f, 0, 0.35f); break;
    case T_WALLPAPER2: s.each([&](float u, float v) { float x = u * 22, y = v * 22; int i = int(x), j = int(y); x -= i + 0.5f; y -= j + 0.5f; float r = std::sqrt(x * x + y * y), n = fb(u, v, 90, 90, q, 2), a = fc(u, v, 3, 3, q + 2, 5); bool odd = (i + j) & 1; vec3 A{0.215f, 0.215f, 0.150f}, B{0.275f, 0.258f, 0.168f}, C{0.275f, 0.180f, 0.105f}, c = r > 0.475f ? A * 0.85f : r > 0.34f ? B : r > 0.20f ? A : odd ? C : B; const float an = std::atan2(y, x), pet = 0.115f + 0.050f * std::cos(an * 8), line = std::min(std::min(std::fabs(r - 0.475f), std::fabs(r - 0.34f)), std::fabs(r - 0.20f)); if (r < pet) c = mixc(c, odd ? vec3{0.36f, 0.27f, 0.12f} : vec3{0.17f, 0.145f, 0.085f}, 0.8f); if (r < 0.035f) c = {0.13f, 0.09f, 0.05f}; if (r > 0.34f && r < 0.475f) c = c * (0.90f + 0.14f * (std::cos(an * 24) > 0)); c = c * lerp(0.62f, 1.f, smooth(0.004f, 0.012f, line)); const float seam = std::fabs(u * 4 - std::round(u * 4)) * N / 4, emb = vn(u * M * 0.5f, v * 60, M / 2, 60, q + 11); c = c * (0.94f + 0.12f * emb) * lerp(0.80f, 1.f, smooth(0.1f, 0.9f, seam)); S o; o.c = c * (0.68f + 0.4f * a) * (0.84f + 0.3f * n); o.h = n * 0.5f + emb * 0.12f + (r < 0.475f ? 0.10f : 0) - 0.5f * (1 - smooth(0.1f, 0.9f, seam)); o.r = 0.75f - (r < 0.475f && r > 0.34f ? 0.16f : 0); return o; }); s.drips(18, 0, N, 190, {0.60f, 0.52f, 0.38f}, 0.6f); s.blots(6, 34, GREASE * 1.2f, 0.6f, 0, 0.3f); break;
    case T_PLASTER: s.each([&](float u, float v) { float n = fb(u, v, 50, 50, q, 3), a = fc(u, v, 3, 3, q + 2, 5), f = fb(u, v, 210, 210, q + 4, 2); S o; o.c = vec3{0.535f, 0.505f, 0.44f} * (0.86f + 0.14f * a) * (0.94f + 0.11f * n); o.h = n * 0.24f + f * 0.30f; o.r = 0.82f + 0.10f * n; return o; }); s.cracks(2, 110, 0.25f, 0.8f, 0.66f); s.drips(5, 0, N, 150, {0.70f, 0.62f, 0.50f}, 0.35f); s.blots(2, 34, {0.78f, 0.70f, 0.57f}, 0.5f, 0, 0.35f); s.scratches(40, 26, {0.25f, 0.23f, 0.21f}, 0.5f, -0.4f); break;
    case T_CEILING: s.each([&](float u, float v) { Cell c = cell(u, v, 6, 6, 0); uint32_t h = hash2(c.ix, c.iy, q); float e = std::min(c.ex, c.ey), k = smooth(2.5f, 4.5f, e), n = fb(u, v, 80, 80, q, 2); Wo w = worley(u, v, 90, 90, q + 3); float p = bits(w.id, 5) > 0.45f ? 1 - smooth(0.12f, 0.26f, w.f1) : 0; S o; o.c = vec3{0.53f, 0.52f, 0.475f} * (0.82f + 0.22f * bits(h, 6)) * (0.86f + 0.24f * n) * (1 - 0.62f * p); o.h = (k > 0 ? -2.5f * k : 0) - p * 2 + n + (c.x - 0.5f) * (bits(h, 13) - 0.5f) * 3; if (k < 0.5f) { o.c = vec3{0.50f, 0.49f, 0.46f}; o.r = 0.5f; o.h = 0.5f; } else o.r = 0.96f; if (((h >> 3) & 63) == 1) { o.c = {0.018f, 0.018f, 0.018f}; o.h = -6; } return o; }); s.blots(7, 34, {0.62f, 0.45f, 0.26f}, 0.85f, 0, 0.45f); break;
    case T_FAC_BRICK: facade(s, 0); break;
    case T_FAC_GLASS: facade(s, 1); break;
    case T_FAC_DECO: facade(s, 2); break;
    case T_FAC_CONCRETE: facade(s, 3); break;
    case T_FAC_TAN: facade(s, 4); break;
    case T_DOOR_WOOD: s.each([&](float u, float v) { return planks(u, v, 3, true, {0.25f, 0.14f, 0.075f}, 0.42f, q, 0.4f); }); for (int i = 0; i < 2; i++) for (int j = 0; j < 2; j++) { float x = 56 + i * 216, y = 48 + j * 232; s.panel(x, y, x + 184, y + 184, 12, -6, 0.92f); s.panel(x + 30, y + 30, x + 154, y + 154, 14, 5, 1.12f); } s.scratches(60, 40, {0.40f, 0.29f, 0.2f}, 0.5f, -0.4f); s.blot(454, 270, 34, {0.5f, 0.42f, 0.35f}, 0.8f, -0.1f); s.screw(460, 272, 17, {0.52f, 0.40f, 0.19f}); break;
    case T_DOOR_METAL: s.each([&](float u, float v) { S o = steel(u, v, {0.205f, 0.235f, 0.235f}, q, 0.48f, 0.2f, 0.08f); float e = std::min(std::min(u, 1 - u), std::min(v, 1 - v)) * N; o.h += smooth(2, 12, e) * 3; o.c = o.c * (0.5f + 0.5f * smooth(0, 6, e)); return o; });
        s.panel(120, 50, 392, 200, 8, -2.5f); s.area(10, 404, 502, 490, [&](S& o, float x, float y) { o = steel(x / N, y / N, {0.42f, 0.42f, 0.41f}, q + 5, 0.34f, 0.9f, 0.2f, false); o.h += 4; }); s.area(56, 238, 456, 268, [&](S& o, float x, float y) { o = steel(x / N, y / N, {0.50f, 0.50f, 0.49f}, q + 6, 0.28f, 0.95f, 0.15f, false); o.h = 5 + 7 * std::sin((y - 238) / 30.f * PI); }); s.scratches(110, 60, {0.42f, 0.41f, 0.39f}, 0.7f, -0.6f); s.blots(6, 30, SOOT, 0.7f, 0.1f); rust(s, 0.62f, 0.72f); break;
    case T_ELEV_DOOR:  // two leaves of brushed bronze, a chevron engraved across them, darker where hands never polish it
        s.each([&](float u, float v) { S o = steel(u, v, {0.265f, 0.205f, 0.130f}, q, 0.27f, 0.95f, 0.34f); const float k = std::fabs(u - 0.5f), d = k * N, tarn = fc(u, v, 3, 5, q + 21, 5), edge = std::min(std::min(u, 1 - u), std::min(v, 1 - v)) * N; o.c = o.c * (0.74f + 0.42f * tarn) * lerp(0.80f, 1.f, smooth(0, 46, edge)); o.r += 0.16f * (1 - tarn); float cut = std::max(1 - smooth(1.0f, 2.2f, std::fabs(edge - 20)), 1 - smooth(1.0f, 2.2f, std::fabs(d - 14))); for (int i = 0; i < 5; i++) { const float t = std::fabs((v - 0.20f - i * 0.115f) - k * 0.62f) * N; if (d > 14 && edge > 20) cut = std::max(cut, 1 - smooth(1.2f, 2.6f, t)); } o.c = o.c * (1 - 0.62f * cut); o.h -= 1.5f * cut; o.r += 0.2f * cut; if (d < 2.5f) { o.c = o.c * 0.10f; o.h = -5; o.r = 0.8f; } return o; });
        s.scratches(46, 50, {0.42f, 0.35f, 0.24f}, 0.3f, -0.15f); s.blots(5, 26, {0.72f, 0.66f, 0.56f}, 0.5f, 0.15f); break;
    case T_CURTAIN: s.each([&](float u, float v) { float f = 0.5f + 0.5f * std::sin(u * 2 * PI * 16 + 0.9f * std::sin(u * 2 * PI * 3) + 0.6f * std::sin(v * 2 * PI)); S o = cloth(u, v, vec3{0.30f, 0.028f, 0.04f} * (0.30f + 0.85f * f), q); o.h += f * 14; o.r = 0.9f; return o; }); break;
    case T_SEAT_RED: s.each([&](float u, float v) { S o = cloth(u, v, {0.285f, 0.04f, 0.05f}, q); float e = std::min(std::min(u, 1 - u), std::min(v, 1 - v)) * N; o.h += std::min(e, 50.f) * 0.18f; o.c = o.c * (0.5f + 0.5f * smooth(0, 30, e)); return o; }); s.blots(7, 40, {0.55f, 0.48f, 0.45f}, 0.8f); break;
    case T_LEATHER_RED: s.each([&](float u, float v) { S o = hide(u, v, {0.33f, 0.035f, 0.042f}, q, 230, 0.28f); const float worn = fb(u, v, 6, 6, q + 9, 4); o.h = o.h * 0.22f + (worn - 0.5f) * 3; o.c = o.c * (0.82f + 0.36f * worn); o.r += 0.16f * (1 - worn); float x = u * 8; x = std::fabs(x - std::floor(x) - 0.5f) * 2, x = 1 - x; float f = std::pow(x, 0.35f); o.h += f * 7; o.c = o.c * (0.4f + 0.65f * f); return o; }); s.cracks(8, 60, 0.5f, 0.6f, 0.5f); s.scratches(40, 30, {0.44f, 0.25f, 0.22f}, 0.5f, -0.3f); break;
    case T_FABRIC: s.each([&](float u, float v) { return cloth(u, v, {0.60f, 0.595f, 0.58f}, q, 0.95f, 0.15f); }); break;
    case T_COUNTER: s.each([&](float u, float v) { Wo w = worley(u, v, 230, 230, q); float n = fb(u, v, 6, 6, q + 2, 4), l = bits(w.id, 5); S o; o.c = vec3{0.50f, 0.465f, 0.41f} * (l > 0.86f ? 0.42f : l < 0.10f ? 1.35f : 0.86f + 0.22f * l) * (0.8f + 0.3f * n); o.h = 0; o.r = 0.2f + 0.2f * n; return o; }); s.scratches(110, 40, {0.62f, 0.6f, 0.56f}, 0.4f, -0.3f); s.blots(9, 15, {0.6f, 0.48f, 0.34f}, 0.7f, 0.15f, 0.25f); break;
    case T_GRASS: s.each([&](float u, float v) { float n = fb(u, v, 6, 6, q, 5), b = vn(u * 256, v * 60, 256, 60, q + 3), d = hashf(int(u * M), int(v * M), q); S o; o.c = mixc({0.15f, 0.115f, 0.07f}, vec3{0.10f, 0.15f, 0.055f} * (0.6f + 0.8f * b), smooth(0.36f, 0.5f, n)) * (0.7f + 0.5f * d); o.h = b * 4 + d * 2 / K; o.r = 1; return o; }); break;
    case T_DIRT: s.each([&](float u, float v) { Wo w = worley(u, v, 40, 40, q); float n = fb(u, v, 6, 6, q + 1, 6), st = bits(w.id, 4) > 0.7f ? 1 - smooth(0.2f, 0.35f, w.f1) : 0; S o; o.c = vec3{0.215f, 0.155f, 0.105f} * (0.5f + 0.9f * n); o.c = mixc(o.c, vec3{0.30f, 0.27f, 0.23f} * (0.6f + 0.6f * bits(w.id, 12)), st); o.h = n * 9 + st * 3; o.r = 1; return o; }); break;
    case T_HEDGE: s.each([&](float u, float v) { Wo w = worley(u, v, 44, 44, q); float l = bits(w.id, 7), k = 1 - smooth(0.2f, 0.7f, w.f1); S o; o.c = vec3{0.085f, 0.14f, 0.055f} * (0.25f + 1.2f * l) * (0.25f + 0.85f * k); o.h = k * 7 * (0.4f + l); o.r = 0.75f; return o; }); break;
    case T_PALM_BARK: s.each([&](float u, float v) { // grey trunk: narrow scars where fronds fell, split along the grain
        float t = v * 27 + 0.55f * (fb(u, v, 7, 5, q, 3) - 0.5f) + 0.10f * std::sin(u * 2 * PI * 2); int i = int(std::floor(t)); float f = t - i, scar = 1 - smooth(0.02f, 0.13f + 0.10f * hashf(i % 27, 1, q), f), fib = vn(u * 210, v * 9, 210, 9, q + 2), split = 1 - smooth(0.0f, 0.07f, std::fabs(fb(u, v, 22, 4, q + 5, 3) - 0.5f)), n = fb(u, v, 90, 90, q + 7, 2), old = fc(u, v, 3, 4, q + 9, 5);
        S o; o.c = vec3{0.235f, 0.205f, 0.170f} * (0.62f + 0.40f * fib) * (0.72f + 0.5f * n) * (0.80f + 0.35f * hashf(i % 27, 0, q)); o.c = mixc(o.c, o.c * vec3{0.62f, 0.60f, 0.58f}, old * 0.8f); o.c = o.c * (1 - 0.55f * scar) * (1 - 0.62f * split); o.h = (1 - scar) * 1.7f + f * 0.8f + fib * 0.9f - split * 2.4f; o.r = 0.95f; return o; }); break;
    case T_CARDBOARD: s.each([&](float u, float v) { float f = 0.5f + 0.5f * std::sin(u * 2 * PI * 64), n = fb(u, v, 5, 5, q, 5), e = std::min(std::min(u, 1 - u), std::min(v, 1 - v)) * N; S o; o.c = vec3{0.385f, 0.285f, 0.175f} * (0.72f + 0.4f * n) * (0.95f + 0.07f * f) * (0.55f + 0.45f * smooth(0, 9, e)); if (v > 0.455f && v < 0.545f) { o.c = mixc(o.c, {0.43f, 0.345f, 0.22f}, 0.7f); o.r = 0.35f; } o.h = f * 0.5f + n * 3; return o; }); s.cracks(4, 80, 0.5f, 1, 0.6f); s.blots(4, 40, {0.6f, 0.52f, 0.42f}, 0.7f, 0, 0.4f); break;
    case T_CRATE: s.each([&](float u, float v) { return planks(u, v, 5, false, {0.33f, 0.225f, 0.125f}, 0.85f, q, 2.4f); }); s.area(0, 0, N, N, [&](S& to, float x, float y) { const float ex = std::min(x, N - x), ey = std::min(y, N - y), e = std::min(ex, ey), dg = std::fabs(x - y) * 0.7071f; bool fr = e < 58, di = dg < 27 && !fr; if (!fr && !di) return; bool vert = fr && ex < 58 && ex <= ey; float ee = fr ? std::min(e, 58 - e) : 27 - dg; S o = planks(x / N, y / N, 1, vert, {0.36f, 0.25f, 0.14f}, 0.85f, q + 3 + di, 0); o.h += (fr ? 9 : 6) * smooth(0, 3, ee) ; o.c = o.c * (0.35f + 0.75f * smooth(0, 5, ee)); to = o; }); for (int i = 0; i < 4; i++) for (int k = 0; k < 4; k++) s.screw((i & 1) ? 484 : 28, 60 + k * 130, 5, {0.25f, 0.22f, 0.19f}); s.blots(5, 40, SOOT, 0.6f); break;
    case T_BARREL: s.each([&](float u, float v) { S o = steel(u, v, {0.33f, 0.06f, 0.035f}, q, 0.42f, 0.15f, 0.08f); for (float r : {0.0f, 0.33f, 0.67f, 1.0f}) { float d = (v - r) * N; if (std::fabs(d) < 11) { o.h += 6 * std::cos(d / 11 * PI / 2); o.c = o.c * (0.8f + 0.3f * std::cos(d / 11 * PI / 2)); } } float tx = u * 2; tx = (tx - std::floor(tx)) * 256 - 128; float ty = v * N; if (ty > 188 && ty < 326) { float hw = (ty - 188) / 138 * 72; if (std::fabs(tx) < hw) { bool in = std::fabs(tx) < hw - 12 && ty < 316 && ty > 210; o.c = in ? vec3{0.50f, 0.38f, 0.05f} : vec3{0.05f, 0.045f, 0.04f}; if (in && std::fabs(tx) < 6 && ((ty > 235 && ty < 284) || (ty > 294 && ty < 306))) o.c = {0.05f, 0.045f, 0.04f}; } } return o; }); s.scratches(90, 36, {0.42f, 0.36f, 0.33f}, 0.75f, -0.5f); rust(s, 0.57f, 0.68f); s.drips(16, 0, N, 100, RUSTY, 0.7f); break;
    case T_HAZARD: s.each([&](float u, float v) { float t = (u + v) * 8; t -= std::floor(t); float n = fb(u, v, 60, 60, q, 3), w = fb(u, v, 9, 9, q + 2, 5); S o = concrete(u, v, q + 5, {0.33f, 0.32f, 0.30f}); if (w < 0.6f) { vec3 c = t < 0.5f ? vec3{0.52f, 0.38f, 0.045f} : vec3{0.05f, 0.048f, 0.045f}; o.c = c * (0.7f + 0.5f * n); o.h += 0.8f; o.r = 0.55f; } return o; }); s.scratches(60, 40, {0.35f, 0.33f, 0.31f}, 0.5f, -0.4f); s.blots(6, 34, SOOT, 0.7f); break;
    case T_TIRE: s.each([&](float u, float v) { float x = (u - 0.5f) * 2, y = (v - 0.5f) * 2, r = std::sqrt(x * x + y * y), a = std::atan2(y, x), n = fb(u, v, 60, 60, q, 3); S o; o.c = vec3{0.038f, 0.037f, 0.037f} * (0.7f + 0.6f * n); o.r = 0.85f; o.h = 3 * std::cos((r - 0.8f) * 9); if (r > 0.72f && r < 0.78f) o.h -= 1.5f; if (r < 0.62f) { float sp = std::cos(a * 5), k = smooth(0.1f, 0.45f, sp); bool rim = r > 0.53f, hub = r < 0.17f, on = rim || hub || k > 0.5f; o.c = on ? vec3{0.42f, 0.42f, 0.42f} * (0.7f + 0.4f * n) : vec3{0.03f, 0.03f, 0.03f}; o.m = on ? 0.9f : 0; o.r = on ? 0.32f : 0.9f; o.h = on ? 6 + (rim ? 3 * std::sin((r - 0.53f) / 0.09f * PI) : 3 * k) : -6; if (hub && r > 0.09f && std::cos(a * 5 + 0.6f) > 0.8f) { o.c = o.c * 0.3f; o.h -= 3; } } return o; }); s.blots(6, 40, {0.9f, 0.75f, 0.6f}, 0.5f, 0.2f); break;
    case T_MANHOLE: s.each([&](float u, float v) { float x = (u - 0.5f) * 2, y = (v - 0.5f) * 2, r = std::sqrt(x * x + y * y); S o = steel(u, v, {0.17f, 0.162f, 0.155f}, q, 0.42f, 0.85f, 0.05f); if (r > 0.95f) { o.a = 0; return o; } if (r > 0.85f) { o.h = 4 * std::sin((r - 0.85f) * 10 * PI); if (r < 0.87f) o.c = o.c * 0.2f; return o; } Cell c = cell(u, v, 14, 14, 0); float k = smooth(2, 6, std::min(c.ex, c.ey)); o.h = k * 5; o.c = o.c * (0.4f + 0.75f * k); return o; }); rust(s, 0.60f, 0.72f); break;
    case T_FELT: s.each([&](float u, float v) { S o = carpet(u, v, {0.03f, 0.165f, 0.09f}, q); o.h *= 0.4f; return o; }); break;
    case T_PLASTIC: s.each([&](float u, float v) { float n = fb(u, v, 110, 110, q, 2), a = fc(u, v, 4, 4, q + 1, 4), e = std::min(std::min(u, 1 - u), std::min(v, 1 - v)) * N; S o; o.c = vec3{0.50f, 0.47f, 0.395f} * (0.93f + 0.09f * a) * (0.965f + 0.035f * smooth(0, 14, e)); o.h = n * 0.30f; o.r = 0.46f + 0.10f * a; return o; }); s.scratches(22, 26, {0.40f, 0.37f, 0.32f}, 0.3f, -0.2f); break;
    case T_PLASTIC_BLACK: s.each([&](float u, float v) { float n = fb(u, v, 120, 120, q, 2), a = fc(u, v, 4, 4, q + 1, 4), e = std::min(std::min(u, 1 - u), std::min(v, 1 - v)) * N; S o; o.c = vec3{0.052f, 0.052f, 0.055f} * (0.8f + 0.4f * a); o.h = (n * 0.9f + smooth(0, 9, e) * 3) * 0.35f; o.r = 0.42f + 0.15f * a; return o; }); s.scratches(40, 28, {0.16f, 0.16f, 0.16f}, 0.5f, -0.3f); break;
    case T_CUBICLE: s.each([&](float u, float v) { S o = cloth(u, v, {0.285f, 0.29f, 0.30f}, q); if (v < 0.04f || u < 0.02f || u > 0.98f) { o = steel(u, v, {0.17f, 0.17f, 0.175f}, q + 2, 0.45f, 0.4f); o.h = 3; } return o; }); s.blots(2, 30, {0.80f, 0.76f, 0.70f}, 0.5f); break;
    case T_TRAIN: s.each([&](float u, float v) { // four metres of coach side: v runs down from the roof, fluted steel below the windows, two stripes under the glass
        const float h = (1 - v) * 4, pu = u * 2 - std::floor(u * 2), seam = std::min(pu, 1 - pu) * 2; S o = steel(u, v, {0.47f, 0.48f, 0.485f}, q, 0.27f, 0.9f, 0.10f, false); const float grime = fc(u, v, 5, 5, q + 7, 4);
        const bool ribs = (h > 0.10f && h < 0.68f) || (h > 2.06f && h < 2.46f); if (ribs) { float f = h / 0.058f; f -= std::floor(f); o.h += 3.4f * std::pow(std::sin(f * PI), 0.6f); o.c = o.c * (0.55f + 0.45f * std::sin(f * PI)); } else o.h += 2.6f;
        if (h > 0.70f && h < 0.82f) { o.c = vec3{0.52f, 0.17f, 0.045f} * (0.85f + 0.2f * grime); o.m = 0.1f; o.r = 0.36f; } if (h > 0.84f && h < 0.875f) { o.c = {0.05f, 0.09f, 0.23f}; o.m = 0.1f; o.r = 0.36f; }
        if (seam < 0.012f) { o.c = o.c * 0.35f; o.h -= 2.5f; } const float ry = h / 0.12f - std::floor(h / 0.12f); if (!ribs && std::hypot((seam - 0.045f), (ry - 0.5f) * 0.12f) < 0.010f) { o.h += 1.4f; o.c = o.c * 1.12f; }
        const float low = smooth(0.9f, 0.0f, h) * (0.35f + 0.65f * grime); o.c = mixc(o.c, vec3{0.13f, 0.095f, 0.065f}, low * 0.62f); o.r = lerp(o.r, 0.85f, low * 0.7f); return o; }); s.scratches(60, 60, {0.75f, 0.75f, 0.75f}, 0.3f, -0.25f, 0, 0.1f); s.drips(12, N * 0.35f, N * 0.6f, 150, {0.62f, 0.56f, 0.48f}, 0.4f); break;
    case T_PAINT: s.each([&](float u, float v) { float n = fb(u, v, 300, 9, q, 2) * 0.55f + fb(u, v, 230, 230, q + 6, 1) * 0.30f, a = fc(u, v, 4, 4, q + 1, 5); S o; o.c = vec3{0.76f, 0.76f, 0.76f} * (0.84f + 0.18f * a); o.h = n * 0.085f; o.r = 0.24f + 0.22f * (1 - a) + 0.05f * n; return o; }); s.scratches(26, 34, {0.5f, 0.48f, 0.45f}, 0.45f, -0.3f); s.blots(5, 50, {0.70f, 0.63f, 0.53f}, 0.5f, 0.3f); break;
    case T_CARGLASS: s.each([&](float u, float v) { float a = fc(u, v, 4, 4, q, 5), e = std::min(std::min(u, 1 - u), std::min(v, 1 - v)) * N; S o; o.c = vec3{0.022f, 0.026f, 0.030f} * (1 + 0.6f * a); o.r = 0.05f + 0.14f * a; if (e < 12) { o.c = {0.016f, 0.016f, 0.016f}; o.r = 0.7f; o.h = 1.5f; } return o; }); break;
    case T_SCALES: case T_SCALES_PURPLE: { vec3 a = id == T_SCALES ? vec3{0.185f, 0.225f, 0.085f} : vec3{0.215f, 0.115f, 0.165f}, b = id == T_SCALES ? vec3{0.32f, 0.295f, 0.155f} : vec3{0.34f, 0.20f, 0.215f};
        // pebbly hide: uneven plates with thin grooves, smaller grains in between
        s.each([&](float u, float v) { S o; float wx = u + 0.012f * (fb(u, v, 9, 9, q + 1, 2) - 0.5f), wy = v + 0.012f * (fb(u, v, 9, 9, q + 2, 2) - 0.5f), pat = fc(u, v, 3, 3, q + 4, 4); Wo w = worley(wx, wy, 34, 40, q), k = worley(wx, wy, 90, 100, q + 3); float e = smooth(0.03f, 0.30f, w.f2 - w.f1), g = smooth(0.02f, 0.3f, k.f2 - k.f1), n = fb(u, v, 60, 60, q + 8, 2);
            o.c = mixc(a, b, pat * 0.8f + 0.25f * (bits(w.id, 5) - 0.5f)) * (0.86f + 0.22f * bits(w.id, 12)) * (0.52f + 0.50f * e) * (0.90f + 0.10f * g) * (0.80f + 0.36f * n); o.h = e * 4.2f - w.f1 * 1.5f + g * 0.7f; o.r = 0.40f + 0.25f * (1 - e); return o; }); s.blots(5, 40, {0.45f, 0.42f, 0.38f}, 0.7f); break; }
    case T_EYE: s.each([&](float u, float v) { // bloodshot eyeball, amber iris, slit pupil
        float x = u * 2 - 1, y = v * 2 - 1, d = std::sqrt(x * x + y * y), a = std::atan2(y, x) / (2 * PI) + 0.5f; S o; float n = fb(u, v, 5, 5, q, 5), vein = 1 - smooth(0.0f, 0.07f, std::fabs(fb(u, v, 7, 7, q + 3, 5) - 0.5f)), vein2 = 1 - smooth(0.0f, 0.05f, std::fabs(fb(u, v, 13, 13, q + 5, 4) - 0.5f));
        o.c = mixc({0.60f, 0.52f, 0.38f}, {0.50f, 0.36f, 0.25f}, n); o.c = mixc(o.c, {0.42f, 0.045f, 0.03f}, sat(vein * 0.85f + vein2 * 0.45f) * smooth(0.42f, 0.95f, d)); o.c = o.c * (1 - 0.45f * smooth(0.55f, 1.05f, d)); o.h = vein * 1.2f; o.r = 0.12f;
        float R0 = 0.50f; if (d < R0 + 0.02f) { float t = d / R0, fib = fb(a, t * 0.2f, 60, 3, q + 7, 3), f2 = fb(a, t * 0.5f, 24, 4, q + 8, 3); vec3 i = mixc({0.80f, 0.42f, 0.05f}, {0.42f, 0.10f, 0.012f}, sat(fib * 1.2f - 0.15f + (t - 0.5f) * 0.6f)); i = i * (0.65f + 0.7f * f2) * (1 - 0.75f * smooth(0.80f, 1.0f, t)); float slit = std::pow(std::fabs(x) / 0.10f, 1.5f) + std::pow(std::fabs(y) / 0.42f, 2.f), pu = smooth(0.85f, 1.15f, slit); i = i * pu; float k = 1 - smooth(R0 - 0.02f, R0 + 0.02f, d); o.c = mixc(o.c, i, k); o.a = 0.5f + 0.16f * k * pu; o.h = o.h * (1 - k) + k * (2 - fib * 2 * pu); o.r = 0.07f; }
        return o; }); break;
    case T_FLESH: s.each([&](float u, float v) { float n = fb(u, v, 6, 6, q, 5), m = std::fabs(fb(u, v, 8, 8, q + 9, 4) - 0.5f) * 2; float ve = 1 - smooth(0, 0.10f, m); S o; o.c = mixc({0.26f, 0.045f, 0.04f}, {0.44f, 0.16f, 0.13f}, n * 1.4f - 0.3f); o.c = mixc(o.c, {0.15f, 0.015f, 0.035f}, ve * 0.7f); o.h = n * 8 + ve * 3; o.r = 0.16f + 0.2f * n; return o; }); break;
    case T_ARMOR: s.each([&](float u, float v) { S o = steel(u, v, {0.165f, 0.16f, 0.155f}, q, 0.42f, 0.8f, 0.1f); Cell c = cell(u, v, 2, 2, 0); float e = std::min(c.ex, c.ey), wear = smooth(0.35f, 0.7f, fb(u, v, 40, 40, q + 4, 3)); o.h += smooth(3, 13, e) * 7; float rim = (1 - smooth(6, 16, e)) * smooth(2, 6, e); o.c = mixc(o.c, {0.42f, 0.40f, 0.37f}, rim * wear * 0.8f); if (e < 4) o.c = o.c * 0.3f; return o; }); for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) s.screw((i / 2) * 256 + ((i & 1) ? 226 : 30), (j / 2) * 256 + ((j & 1) ? 226 : 30), 7, {0.34f, 0.31f, 0.26f}); s.scratches(110, 44, {0.46f, 0.44f, 0.41f}, 0.8f, -0.7f); rust(s, 0.64f, 0.74f); s.blots(4, 30, {0.35f, 0.32f, 0.3f}, 0.7f, 0.3f); break;
    case T_LEATHER: s.each([&](float u, float v) { S o = hide(u, v, {0.092f, 0.066f, 0.052f}, q, 56, 0.44f); return o; }); s.cracks(6, 70, 0.6f, 0.8f, 0.5f); s.scratches(60, 34, {0.22f, 0.17f, 0.13f}, 0.55f, -0.35f); for (int k = 0; k < 2; k++) s.area(236 + k * 40, 0, 237 + k * 40, N, [&](S& o, float, float y) { if (std::fmod(y, 14.f) < 9) { o.c = {0.24f, 0.21f, 0.17f}; o.h += 2; } else o.h -= 2; }); break;
    case T_GLOVE: s.each([&](float u, float v) { S o = hide(u, v, {0.078f, 0.062f, 0.052f}, q, 60, 0.50f); return o; }); s.scratches(50, 30, {0.18f, 0.145f, 0.115f}, 0.5f, -0.3f); break;
    case T_BONE: s.each([&](float u, float v) { float n = fb(u, v, 6, 6, q, 5), g = vn(u * 90, v * 12, 90, 12, q + 2); S o; o.c = vec3{0.50f, 0.44f, 0.32f} * (0.55f + 0.6f * n) * (0.8f + 0.3f * g); o.h = g * 1.6f + n * 3; o.r = 0.42f; return o; }); s.cracks(6, 90, 0.5f, 1, 0.4f); break;
    case T_GUNMETAL: s.each([&](float u, float v) { S o = steel(u, v, {0.085f, 0.087f, 0.092f}, q, 0.34f, 0.85f, 0.12f, false); float e = std::min(std::min(u, 1 - u), std::min(v, 1 - v)) * N, w = smooth(0.40f, 0.70f, fb(u, v, 30, 30, q + 4, 4)); o.c = mixc(o.c, {0.36f, 0.355f, 0.34f}, (1 - smooth(1, 14, e)) * w); return o; }); s.scratches(80, 36, {0.32f, 0.31f, 0.30f}, 0.55f, -0.3f); break;
    case T_SKIN: s.each([&](float u, float v) { Wo w = worley(u, v, 100, 100, q); float n = fb(u, v, 7, 7, q + 1, 5), p = 1 - smooth(0.1f, 0.35f, w.f1); S o; o.c = mixc({0.45f, 0.315f, 0.235f}, {0.53f, 0.365f, 0.285f}, n) * (0.78f + 0.3f * n) * (1 - 0.15f * p); o.h = n * 4 - p * 0.6f; o.r = 0.48f; return o; }); s.blots(5, 34, {0.62f, 0.52f, 0.45f}, 0.6f); break;
    case T_HUMAN: s.each([&](float u, float v) {  // people: pores and a fine net of lines, hardly any colour of its own
        const Wo w = worley(u, v, 120, 120, q), net = worley(u, v, 64, 64, q + 4); const float n = fb(u, v, 6, 6, q + 1, 4), red = fb(u, v, 26, 26, q + 2, 3), pore = 1 - smooth(0.08f, 0.30f, w.f1), line = 1 - smooth(0.0f, 0.10f, net.f2 - net.f1);
        S o; o.c = mixc({0.46f, 0.335f, 0.262f}, {0.49f, 0.318f, 0.248f}, red) * (0.95f + 0.10f * n) * (1 - 0.07f * pore); o.h = n * 1.2f - pore * 0.55f - line * 0.14f; o.r = 0.48f + 0.08f * n + 0.05f * pore; return o; }); break;
    case T_HAIR: s.each([&](float u, float v) {  // strands run up and down
        const float bend = (fb(u, v, 3, 3, q + 3, 3) - 0.5f) * 0.030f, a = vn((u + bend) * 230, v * 4, 230, 4, q), b = vn((u + bend) * 96, v * 3, 96, 3, q + 1), c = vn((u + bend) * 34, v * 2, 34, 2, q + 2);
        S o; o.c = vec3{0.30f, 0.29f, 0.28f} * (0.45f + 0.55f * a + 0.35f * b + 0.25f * c); o.h = a * 2.2f + b * 3.0f + c * 4.0f; o.r = 0.54f; return o; }); break;
    case T_CAMO: s.each([&](float u, float v) { float n = fb(u, v, 5, 5, q, 4), m = fb(u, v, 7, 7, q + 30, 4); vec3 c = m > 0.56f ? vec3{0.055f, 0.055f, 0.045f} : n < 0.44f ? vec3{0.135f, 0.10f, 0.062f} : n < 0.54f ? vec3{0.125f, 0.145f, 0.082f} : vec3{0.215f, 0.19f, 0.12f}; S o = cloth(u, v, c, q); o.h += fb(u, v, 8, 8, q + 5, 4) * 9; return o; }); s.blots(6, 44, SOOT, 0.7f); break;
    case T_VHS: case T_BOOKS: { // one metre of shelf, four boards. Tapes and books stand on them, some lean, some are out.
        const bool tape = id == T_VHS; s.each([&](float, float) { S o; o.c = tape ? vec3{0.022f, 0.021f, 0.020f} : vec3{0.030f, 0.020f, 0.012f}; o.h = -12; return o; });
        static const char* TAPE[] = {"LASER COP", "LASER COP 2", "LASER COP 3", "KUNG FU DENTIST", "MIDNIGHT MOTORIST", "ATTACK OF THE MALL", "SWAMP PROM", "TAX SEASON", "NIGHT SHIFT 9", "BIG HAIR", "DAD'S CANOE", "PIZZA ALIENS", "HOT TUB NINJA", "GOLF WARS", "CRAB ISLAND", "BEEPER", "ROLLER MOM", "LOVE, FAXED", "THE HOA", "MOTEL OF DOOM", "MR. BIG DOG", "COP & A HALF PIPE", "SAX TEACHER", "GATOR LAWYER"};
        static const char* BOOK[] = {"TAXES MADE FUN", "YOUR VCR & YOU", "DIET OF CHAMPIONS", "FLORIDA LAW", "WINNING AT PHONE", "THE LONG LUNCH", "FAX ETIQUETTE", "PASTA NIGHTS", "MODERN CARPETS", "WHO MOVED MY CAR", "ATLAS", "CROSSWORDS 12", "DAY TRADING", "COLD COFFEE", "SAILING ALONE", "GARDEN PESTS"};
        for (int r = 0; r < 4; r++) { const int y1 = r * 128 + 114; int x = 2; while (x < N - 18) {
                const int wd = tape ? R.irange(13, 15) : R.irange(8, 21), tall = tape ? R.irange(94, 98) : R.irange(74, 104); if (x + wd > N - 1) break; if (R.f() < 0.06f) { x += wd * R.irange(1, 2); continue; }
                const float h = R.f(), g = R.range(0.35f, 1.f); static const vec3 INKS[] = {{0.62f, 0.07f, 0.05f}, {0.08f, 0.12f, 0.36f}, {0.74f, 0.70f, 0.60f}, {0.70f, 0.46f, 0.08f}, {0.34f, 0.05f, 0.06f}, {0.10f, 0.24f, 0.17f}, {0.56f, 0.55f, 0.53f}, {0.14f, 0.22f, 0.42f}, {0.60f, 0.27f, 0.07f}}; const vec3 hue = INKS[int(h * 8.99f)]; vec3 c = lerp({0.30f, 0.28f, 0.25f}, hue, tape ? 0.88f : 0.55f) * (0.62f * g); if (R.f() < 0.38f) c = tape ? vec3{0.035f, 0.035f, 0.04f} : vec3{0.10f, 0.055f, 0.035f}; const bool light = c.x + c.y + c.z > 0.55f; const vec3 ink = light ? vec3{0.05f, 0.05f, 0.07f} : lerp(vec3{0.62f, 0.58f, 0.46f}, hue, 0.25f), band = lerp(INKS[R.irange(0, 8)], vec3{0.5f, 0.4f, 0.2f}, 0.3f) * 0.6f;
                Lettering l; const char* t = tape ? TAPE[R.irange(0, 23)] : BOOK[R.irange(0, 15)]; letter(t, R.f() < 0.5f ? F_NARROW : F_SANS, std::min(7.6f, wd * 0.52f) * K, 0.78f, 0, 0.02f * K, l); const float lw = float(l.w) / K, lh = float(l.h) / K, room = tall - 26.f, sq = lw > room ? lw / room : 1; const int back = R.irange(0, 4); const float ox = (wd - lh) * 0.5f, oy = 13 + std::max(0.f, (room - lw / sq) * R.range(0.f, 0.6f));
                s.area(x, y1 - tall, x + wd - 1, y1, [&](S& to, float X, float Y) { S o; const float i = X - x, y = Y - (y1 - tall), e = std::min(i, wd - 1 - i), round = smooth(-0.5f, tape ? 1.6f : 4.f, e); o.c = c; if (y < 10 && y > 3) o.c = tape ? band : (int(y) == 5 || int(y) == 8 ? band * 1.6f : c); if (y > tall - 10 && y < tall - 3) o.c = tape ? lerp(c, {0.55f, 0.53f, 0.48f}, 0.7f) : (int(y) == tall - 6 ? band * 1.6f : c);
                    const float a = (y - oy) * sq * K, bb = l.h - 1 - (i - ox) * K; if (a >= 0 && a < l.w - 1 && bb >= 0 && bb < l.h - 1) { int ia = int(a), ib = int(bb); float fa = a - ia, k = lerp(float(l.a[size_t(ib) * l.w + ia]), float(l.a[size_t(ib) * l.w + ia + 1]), fa) / 255.f; o.c = lerp(o.c, ink, k * 0.92f); }
                    o.c = o.c * (0.62f + 0.38f * round) * (0.88f + 0.24f * hashf(int(X * K), int(Y * K), q)); if (y < 2) o.c = o.c * 1.3f; o.h = 1.6f * round - back * 0.5f; o.r = tape ? 0.32f : 0.62f; to = o; });
                x += wd; }
            s.area(0, y1, N, y1 + 14, [&](S& o, float xx, float y) { o = planks(xx / N, y / N, 8, false, {0.25f, 0.165f, 0.095f}, 0.5f, q + 4, 0); o.h = 3.2f + 1.2f * std::sin((y - y1) / 14.f * PI); if (y > y1 + 13) o.c = o.c * 0.3f; }); } } break;
    case T_BULLETHOLE: {  // a hole, the crater the bullet broke out around it, and a few hairline cracks
        Rng R(q + 31); float ca[5], cl[5]; for (int i = 0; i < 5; i++) { ca[i] = R.range(0, 6.283f); cl[i] = R.range(0.55f, 0.92f); }
        s.each([&](float u, float v) { const float x = (u - 0.5f) * 2, y = (v - 0.5f) * 2, d = std::sqrt(x * x + y * y), n = fb(u, v, 7, 7, q + 3, 4) - 0.5f, m = fb(u, v, 26, 26, q + 6, 2) - 0.5f, a = std::atan2(y, x); S o; o.a = 0; o.r = 0.95f;
            const float hole = 0.135f + 0.05f * n, rim = 0.40f + 0.34f * n + 0.12f * m; bool crack = false; for (int i = 0; i < 5; i++) { float t = a - ca[i] + 1.6f * m + 0.9f * n; t = std::fabs(t - 6.283f * std::round(t / 6.283f)); if (d < cl[i] * 0.8f && d * t < 0.009f * (1.05f - d)) crack = true; }
            if (d < rim || crack) { o.a = 0.5f; const float k = smooth(hole, rim, d); o.c = d < hole ? vec3{0.006f, 0.006f, 0.006f} : crack && d >= rim ? vec3{0.035f, 0.033f, 0.031f} : mixc({0.055f, 0.052f, 0.048f}, {0.47f, 0.455f, 0.43f}, std::pow(k, 0.75f)) * (0.72f + 0.56f * (m + 0.5f)); o.h = d < hole ? -14 : crack && d >= rim ? -3 : -10 * (1 - k) + 5 * m; }
            return o; }); break; }
    case T_BLOOD: {  // what the visitors bleed: thick and dark in the middle, thin at the rim, with drops thrown outwards
        struct B { float x, y, r; }; std::vector<B> all; Rng R(q + 77); const float C = N * 0.5f;
        for (int i = 0; i < 9; i++) { const float a = R.range(0, 6.283f), d = R.range(0, 62); all.push_back({C + d * std::cos(a), C + d * std::sin(a), R.range(20, 46)}); }
        for (int i = 0; i < 30; i++) { const float a = R.range(0, 6.283f), d = 92 + 128 * std::pow(R.f(), 1.4f), r = R.range(3.f, 13.f) * (1.15f - d / 300), l = R.range(0.8f, 3.2f) * r; for (int k = 0; k < 5; k++) all.push_back({C + (d - l * k / 4) * std::cos(a), C + (d - l * k / 4) * std::sin(a), r * (1 - 0.16f * k)}); }
        s.each([&](float u, float v) { const float x = u * N, y = v * N, wob = (fb(u, v, 14, 14, q + 3, 3) - 0.5f) * 0.5f; float f = wob; for (auto& b : all) { const float dx = x - b.x, dy = y - b.y; const float d2 = dx * dx + dy * dy, m = b.r * b.r; if (d2 < m * 9) { const float t = 1 - d2 / (m * 9); f += 1.42f * t * t * t * t; } }
            S o; const float k = smooth(0.95f, 2.6f, f); o.a = f > 0.9f ? 0.5f : 0; o.c = mixc({0.105f, 0.0125f, 0.0085f}, {0.026f, 0.0040f, 0.0030f}, k) * (0.8f + 0.4f * fb(u, v, 40, 40, q + 5, 2)); o.h = 9 * std::sqrt(clampv(f - 0.9f, 0.f, 1.2f)); o.r = 0.10f + 0.10f * (1 - k); return o; }); break; }
    default: return false;
    }
    return true;
}

// Tiles that still come from the 256 px painter: how rough, how metallic, how much relief to read from the drawing.
struct Look { float r = 0.6f, m = 0, bump = 3, age = 1; };
Look lookOf(int id) {
    switch (id) {
    case T_LIGHT_PANEL: case T_LIGHT_WARM: case T_LED: case T_GLOW: case T_WHITE: case T_SHADOW: return {0.5f, 0, 0, 0};
    case T_DOOR_GLASS: return {0.3f, 0.8f, 4, 1}; case T_COOLER: case T_POPCORN: case T_JUKEBOX: case T_VENDING: case T_VENDING2: return {0.22f, 0, 2, 0.6f};
    case T_GLASS: return {0.05f, 0, 0, 0}; case T_CAR_FRONT: case T_CAR_REAR: return {0.3f, 0, 4, 0.7f}; case T_TRAIN: return {0.32f, 0.7f, 5, 1};
    case T_CHAINLINK: case T_RAIL: case T_GRATE: return {0.45f, 0.7f, 5, 1}; case T_PALM_LEAF: return {0.55f, 0, 5, 1}; case T_EYE: return {0.06f, 0, 1, 0}; case T_SERVER: return {0.4f, 0.5f, 4, 0.5f};
    case T_BLOOD: return {0.08f, 0, 5, 0}; case T_SCORCH: return {0.95f, 0, 1, 0}; case T_BULLETHOLE: return {0.9f, 0, 7, 0}; case T_PAPER: case T_NEWS: return {0.9f, 0, 1, 1}; case T_MEDKIT: case T_AMMO: return {0.45f, 0, 3, 1}; case T_GRAFFITI1: case T_GRAFFITI2: return {0.6f, 0, 0.6f, 0};
    default: return {};
    }
}
// Lays a photo over the finished paint. The broad stains and streaks of the paint stay, so no two metres look the same.
void layScan(Surf& s, const Scan& f) {
    const vec3 Y{0.3f, 0.59f, 0.11f}; const ScanUse& u = f.use; vec3 mean; for (auto& o : s.p) mean += o.c; mean = mean / float(s.p.size()); const float lum = std::max(0.02f, dot(mean, Y));
    if (!u.swap) { const vec3 fm = f.mean; s.mod([&](S& o, float x, float y) { if (o.a < 0.3f) return; const ScanDot& d = f.p[size_t(y * M) * M + size_t(x * M)]; const float em = sat((o.a - 0.5f) * 2), k = u.grain * (1 - em), g = dot(d.c, Y) / f.lum; const vec3 t{d.c.x / std::max(0.02f, fm.x), d.c.y / std::max(0.02f, fm.y), d.c.z / std::max(0.02f, fm.z)}; const vec3 w = lerp(vec3{g, g, g}, t, 0.35f); o.c = o.c * lerp(vec3{1, 1, 1}, w, k) * lerp(1, d.ao, 0.5f * k); o.r = sat(o.r + (d.r - f.rough) * 0.8f * k); o.sx += d.dx * u.slope * (1 - em); o.sy += d.dy * u.slope * (1 - em); }); return; }
    constexpr int C = 32; std::vector<vec3> a(C * C), b(C * C); const int step = M / C; for (int y = 0; y < M; y++) for (int x = 0; x < M; x++) a[size_t(y / step) * C + x / step] += s.p[size_t(y) * M + x].c / float(step * step);
    for (int k = 0; k < 2; k++) { for (int y = 0; y < C; y++) for (int x = 0; x < C; x++) { vec3 t; float n = 0; for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) { const float w = (i ? 1.f : 2.f) * (j ? 1.f : 2.f); t += a[size_t((y + j) & (C - 1)) * C + ((x + i) & (C - 1))] * w; n += w; } b[size_t(y) * C + x] = t / n; } a.swap(b); }
    const float lift = lum / f.lum * u.light; const vec3 tint = lerp(vec3{1, 1, 1}, vec3{mean.x / lum * f.lum / std::max(0.02f, f.mean.x), mean.y / lum * f.lum / std::max(0.02f, f.mean.y), mean.z / lum * f.lum / std::max(0.02f, f.mean.z)}, u.hue);
    s.mod([&](S& o, float x, float y) {
        const ScanDot& d = f.p[size_t(y * M) * M + size_t(x * M)]; float fx = x * C - 0.5f, fy = y * C - 0.5f; const int xi = int(std::floor(fx)), yi = int(std::floor(fy)); fx -= xi; fy -= yi; auto P = [&](int i, int j) { return a[size_t(j & (C - 1)) * C + (i & (C - 1))]; }; const vec3 st = lerp(lerp(P(xi, yi), P(xi + 1, yi), fx), lerp(P(xi, yi + 1), P(xi + 1, yi + 1), fx), fy);
        const vec3 stain{st.x / std::max(0.02f, mean.x), st.y / std::max(0.02f, mean.y), st.z / std::max(0.02f, mean.z)}; const vec3 c = f.mean + (d.c - f.mean) * u.grain; o.c = vec3{std::max(0.f, c.x * tint.x), std::max(0.f, c.y * tint.y), std::max(0.f, c.z * tint.z)} * lift * stain * lerp(1, d.ao, 0.6f);
        o.h = d.h * u.relief; o.sx = d.dx * u.slope; o.sy = d.dy * u.slope; o.r = lerp(o.r, d.r, 0.7f); });
}
}  // namespace

// Which surfaces are drawn with real depth, and how much of their relief to use.
static float deepOf(int id) {
    switch (id) {
    case T_BRICK_RED: case T_BRICK_TAN: case T_BRICK_DARK: case T_CRACK: return 1.25f; case T_CINDER: return 0.75f; case T_STONE: case T_CONCRETE_PANEL: return 1.3f; case T_SIDEWALK: return 1.2f; case T_ASPHALT: return 1.0f;
    case T_FAC_BRICK: case T_FAC_TAN: case T_FAC_DECO: case T_FAC_CONCRETE: case T_FAC_GLASS: return 1; case T_CORRUGATED: case T_SHUTTER: return 1; case T_TILE_WHITE: return 0.45f; case T_TILE_SUBWAY: case T_TILE_CHECK: return 0.8f;
    case T_WOOD_PLANK: case T_CRATE: return 1.2f; case T_WOOD_PANEL: return 0.30f; case T_WOOD_FLOOR: return 0.22f; case T_ROOF_GRAVEL: case T_DIRT: return 1.6f; case T_CEILING: case T_DIAMOND: case T_MANHOLE: case T_VHS: case T_BOOKS: return 1; case T_PALM_BARK: return 1; default: return 0;
    }
}
int detailOf(int id) {
    switch (id) {
    case T_BRICK_RED: case T_BRICK_TAN: case T_BRICK_DARK: case T_CRACK: case T_CINDER: case T_STONE: case T_FAC_BRICK: case T_FAC_TAN: return DET_BRICK; case T_ASPHALT: case T_ROOF_GRAVEL: case T_ROOF_TAR: case T_DIRT: return DET_ASPHALT;
    case T_METAL: case T_METAL_DARK: case T_CORRUGATED: case T_SHUTTER: case T_CHROME: case T_STEEL: case T_RUST: case T_DIAMOND: case T_ELEV_DOOR: case T_DOOR_METAL: case T_BARREL: case T_MANHOLE: case T_GUNMETAL: case T_ARMOR: case T_TRAIN: case T_FAC_GLASS: case T_SERVER: case T_HAZARD: case T_GRATE: case T_RAIL: return DET_METAL;
    case T_WOOD_FLOOR: case T_WOOD_PANEL: case T_WOOD_PLANK: case T_WOOD_DARK: case T_DOOR_WOOD: case T_CRATE: case T_CARDBOARD: case T_PALM_BARK: case T_PAPER: case T_BOOKS: return DET_FIBRE;
    case T_CARPET_CINEMA: case T_CARPET_ARCADE: case T_CARPET_GREY: case T_CARPET_HOTEL: case T_CARPET_BLUE: case T_CUBICLE: case T_FELT: case T_GRASS: case T_HEDGE: return DET_CLOTH;
    case T_PLASTER: case T_TILE_CHECK: case T_TILE_WHITE: case T_TILE_SUBWAY: case T_LINO: case T_MARBLE: case T_MARBLE_DARK: case T_COUNTER: case T_PAINT: case T_PLASTIC: case T_PLASTIC_BLACK: case T_LEATHER_RED: case T_WALLPAPER: case T_WALLPAPER2: case T_COOLER: case T_SNACKS: case T_VHS: case T_VHS_COVERS: case T_VENDING: case T_VENDING2: case T_CAB_SIDE: case T_CAB_PANEL: case T_GLASS: case T_PACKS: case T_DRINKS: case T_WHITE: case T_HUMAN: case T_HAIR: return DET_SMOOTH;
    case T_FABRIC: case T_CAMO: case T_CURTAIN: case T_SEAT_RED: return DET_WEAVE; case T_SKIN: case T_LEATHER: case T_GLOVE: case T_SCALES: case T_SCALES_PURPLE: case T_FLESH: case T_BONE: return DET_HIDE;
    default: return DET_MINERAL;
    }
}
// What the eye finds within half a metre: sand and pores, stones in tar, brush marks, fibres, loops of yarn.
void buildDetail(int kind, uint8_t* out) {
    std::vector<float> h(size_t(N) * N), l(h.size()), r(h.size()); const uint32_t q = 5000 + uint32_t(kind) * 77;
    parallelFor(N, 8, [&](int y) { for (int x = 0; x < N; x++) {
        const float u = (x + 0.5f) / N, v = (y + 0.5f) / N; float H = 0, L = 0.5f, G = 0.5f; const float g = hashf(x, y, q);
        switch (kind) {
        case DET_MINERAL: { Wo w = worley(u, v, 90, 90, q), p = worley(u, v, 26, 26, q + 3); float grain = 1 - smooth(0.1f, 0.6f, w.f1), pore = bits(p.id, 5) > 0.62f ? 1 - smooth(0.04f, 0.16f + 0.12f * bits(p.id, 12), p.f1) : 0, n = fb(u, v, 14, 14, q + 5, 5); H = grain * 1.3f * bits(w.id, 3) + n * 3 - pore * 3.4f + g * 0.5f; L = 0.5f + (bits(w.id, 9) - 0.5f) * 0.34f * grain + (n - 0.5f) * 0.5f - pore * 0.34f; G = 0.5f + (n - 0.5f) * 0.4f; break; }
        case DET_BRICK: { Wo w = worley(u, v, 52, 52, q); float n = fb(u, v, 11, 11, q + 2, 6), c = 1 - smooth(0.0f, 0.05f, std::fabs(fb(u, v, 7, 7, q + 4, 4) - 0.5f)), pit = bits(w.id, 4) > 0.7f ? 1 - smooth(0.1f, 0.35f, w.f1) : 0; H = n * 6 - pit * 2.6f - c * 1.6f + g * 0.8f; L = 0.5f + (n - 0.5f) * 0.75f - pit * 0.22f - c * 0.10f + (g - 0.5f) * 0.18f; G = 0.55f; break; }
        case DET_ASPHALT: { Wo w = worley(u, v, 54, 54, q), t = worley(u, v, 120, 120, q + 9); float st = 1 - smooth(0.28f, 0.52f, w.f1), f = 1 - smooth(0.2f, 0.5f, t.f1), n = fb(u, v, 8, 8, q + 2, 4), up = smooth(0.25f, 0.7f, bits(w.id, 11)); H = st * 3.6f * (0.4f + up) + f * 0.9f + n * 2; L = 0.36f + st * up * (0.10f + 0.42f * bits(w.id, 3)) + (n - 0.5f) * 0.25f + (g - 0.5f) * 0.10f; G = 0.62f - 0.25f * st * up; break; }
        case DET_METAL: { float b = vn(u * N * 0.5f, v * 6, N / 2, 6, q), n = fb(u, v, 10, 10, q + 2, 5), o = fb(u, v, 60, 60, q + 6, 1); Wo w = worley(u, v, 22, 22, q + 4); float pit = bits(w.id, 7) > 0.84f ? 1 - smooth(0.03f, 0.13f, w.f1) : 0; H = o * 0.7f + (b - 0.5f) * 0.10f - pit * 1.6f; L = 0.5f + (n - 0.5f) * 0.35f - pit * 0.25f + (b - 0.5f) * 0.10f; G = 0.5f + (n - 0.5f) * 0.9f + (b - 0.5f) * 0.25f; break; }
        case DET_FIBRE: { float b = vn(u * 14, v * N * 0.45f, 14, int(N * 0.45f), q), c = vn(u * 22, v * 90, 22, 90, q + 2), n = fb(u, v, 9, 9, q + 4, 4); H = b * 1.3f + c * 1.3f + n; L = 0.5f + (b - 0.5f) * 0.32f + (c - 0.5f) * 0.32f + (n - 0.5f) * 0.25f; G = 0.5f + (n - 0.5f) * 0.4f; break; }
        case DET_CLOTH: { Wo w = worley(u, v, 84, 84, q); float loop = std::sqrt(std::max(0.f, 1 - w.f1 * w.f1 * 2.4f)), n = fb(u, v, 8, 8, q + 2, 4); H = loop * 3.2f + n * 3 + g * 0.6f; L = 0.30f + 0.32f * loop + (bits(w.id, 6) - 0.5f) * 0.24f + (n - 0.5f) * 0.35f; G = 0.6f; break; }
        case DET_WEAVE: { // twill: every thread passes over two and under two, each row one further along
            const int C = 64; float wob = 0.35f * (fb(u, v, 9, 9, q + 1, 3) - 0.5f), X = u * C + wob, Y = v * C - wob; int ix = int(std::floor(X)), iy = int(std::floor(Y)); float fx = X - ix - 0.5f, fy = Y - iy - 0.5f; bool over = (((ix + iy) % 4) + 4) % 4 < 2; float t = over ? fx : fy, al = over ? fy : fx, id = hashf(over ? (ix & (C - 1)) : 900 + (iy & (C - 1)), 1, q); float cord = std::sqrt(std::max(0.f, 1 - 3.6f * t * t)), n = fb(u, v, 7, 7, q + 2, 5);
            H = cord * 2.3f * (1 - 0.8f * al * al) + n * 4 + g * 0.6f; L = 0.36f + 0.20f * cord + (id - 0.5f) * 0.14f + (n - 0.5f) * 0.55f; G = 0.58f; break; }
        case DET_HIDE: { Wo w = worley(u, v, 62, 62, q), p = worley(u, v, 150, 150, q + 3); float n = fb(u, v, 9, 9, q + 5, 5), gr = smooth(0.0f, 0.22f, w.f2 - w.f1), fold = 1 - smooth(0.0f, 0.05f, std::fabs(fb(u, v, 10, 6, q + 7, 4) - 0.5f)); H = gr * 1.5f + n * 3.5f - fold * 1.8f - (1 - smooth(0.05f, 0.3f, p.f1)) * 0.8f; L = 0.42f + 0.10f * gr + (n - 0.5f) * 0.5f - fold * 0.10f + (bits(w.id, 5) - 0.5f) * 0.10f; G = 0.5f + (n - 0.5f) * 0.6f - 0.12f * gr; break; }
        default: { float n = fb(u, v, 6, 6, q + 2, 5), o = fb(u, v, 40, 40, q + 6, 1); H = o * 0.30f + n * 0.5f; L = 0.5f + (n - 0.5f) * 0.12f; G = 0.45f + (n - 0.5f) * 1.1f; break; }
        }
        const size_t i = size_t(y) * N + x; h[i] = H; l[i] = L; r[i] = G; } });
    if (kind == DET_METAL || kind == DET_SMOOTH) { Rng R(q); for (int k = 0; k < (kind == DET_METAL ? 260 : 150); k++) { float x = R.range(0, N), y = R.range(0, N), a = R.range(0, 6.3f), len = R.range(20, 170), bend = R.range(-0.004f, 0.004f), am = R.range(0.2f, 1) * (kind == DET_METAL ? 0.8f : 0.35f); for (float t = 0; t < len; t += 0.7f) { size_t i = size_t(int(y) & (N - 1)) * N + (int(x) & (N - 1)); h[i] -= am * 0.5f; l[i] += am * 0.10f; r[i] += am * 0.22f; x += std::cos(a) * 0.7f; y += std::sin(a) * 0.7f; a += bend; } } }
    for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) { auto H = [&](int i, int j) { return h[size_t(j & (N - 1)) * N + (i & (N - 1))]; }; float dx = (H(x + 1, y) - H(x - 1, y)) * 0.32f, dy = (H(x, y + 1) - H(x, y - 1)) * 0.32f, il = 1 / std::sqrt(dx * dx + dy * dy + 1); size_t i = size_t(y) * N + x; auto b = [](float v) { return uint8_t(sat(v) * 255 + 0.5f); }; out[i * 4] = b(-dx * il * 0.5f + 0.5f); out[i * 4 + 1] = b(-dy * il * 0.5f + 0.5f); out[i * 4 + 2] = b(l[i]); out[i * 4 + 3] = b(r[i]); }
}

void surfaceSize(int pixels) { M = pixels; K = std::max(1, M / N); }
float buildSurface(int id, const std::vector<float>& painted, uint8_t* rgba, uint8_t* nrm, uint8_t* high) {
    Surf s(700 + id);
    if (!paintSurface(id, s)) {
        // Enlarge the drawing, then age it: fine grain, dirt and scratches the original has no room for.
        Look k = lookOf(id); const int D = N / 2; const float up = float(M) / D;
        auto P = [&](int x, int y, int c) { return painted[(size_t((y + D) % D) * D + (x + D) % D) * 4 + c]; };
        for (int y = 0; y < M; y++) for (int x = 0; x < M; x++) {
            float fx = (x + 0.5f) / up - 0.5f, fy = (y + 0.5f) / up - 0.5f; int xi = int(std::floor(fx)), yi = int(std::floor(fy)); fx -= xi; fy -= yi; if (K > 1) { fx = sat((fx - 0.5f) * 1.7f + 0.5f); fy = sat((fy - 0.5f) * 1.7f + 0.5f); } float v[4];
            for (int c = 0; c < 4; c++) v[c] = lerp(lerp(P(xi, yi, c), P(xi + 1, yi, c), fx), lerp(P(xi, yi + 1, c), P(xi + 1, yi + 1, c), fx), fy);
            S& o = s.at(x, y); o.c = {v[0], v[1], v[2]}; o.a = v[3]; o.h = (v[0] * 0.3f + v[1] * 0.5f + v[2] * 0.2f) * k.bump * 1.6f; o.r = k.r; o.m = k.m;
        }
        if (k.age > 0) { uint32_t q = s.seed; s.mod([&](S& o, float u, float v) { if (o.a < 0.3f) return; float n = fb(u, v, 100, 100, q, 2), a = fc(u, v, 4, 4, q + 2, 5), l = dot(o.c, {0.3f, 0.55f, 0.15f}); float em = sat((o.a - 0.5f) * 2); float g = k.age * (1 - em); o.c = lerp(o.c, {l, l, l}, 0.28f * g) * (1 - g * (0.34f - 0.18f * a)) * (1 + g * (n - 0.5f) * 0.3f); o.c = o.c * lerp(vec3{1, 1, 1}, vec3{0.78f, 0.70f, 0.60f}, a * 0.45f * g); o.h += (n - 0.5f) * 0.5f; o.r = sat(o.r + 0.2f * a * g); }); s.scratches(40, 34, {0.4f, 0.38f, 0.36f}, 0.4f * k.age, -0.3f); }
    }
    bool relief = false; { Scan f; if (loadScan(id, M, f)) { layScan(s, f); relief = f.use.swap; } }  // a swapped surface brings its slopes along
    for (int y = 0; y < M; y++) for (int x = 0; x < M; x++) {
        const S& o = s.at(x, y); float dx = clampv((relief ? 0 : (s.at(x + 1, y).h - s.at(x - 1, y).h) * 0.5f * K) + o.sx, -1.8f, 1.8f), dy = clampv((relief ? 0 : (s.at(x, y + 1).h - s.at(x, y - 1).h) * 0.5f * K) + o.sy, -1.8f, 1.8f), il = 1 / std::sqrt(dx * dx + dy * dy + 1);
        float cav = o.h - 0.25f * (s.at(x + 3 * K, y).h + s.at(x - 3 * K, y).h + s.at(x, y + 3 * K).h + s.at(x, y - 3 * K).h), sh = clampv(1 + cav * 0.055f, 0.6f, 1.12f); vec3 c = o.a > 0.55f ? o.c : o.c * sh;
        size_t i = (size_t(y) * M + x) * 4; auto b = [](float v) { return uint8_t(sat(v) * 255 + 0.5f); };
        rgba[i] = b(c.x); rgba[i + 1] = b(c.y); rgba[i + 2] = b(c.z); rgba[i + 3] = b(o.a); nrm[i] = b(-dx * il * 0.5f + 0.5f); nrm[i + 1] = b(-dy * il * 0.5f + 0.5f); nrm[i + 2] = b(clampv(o.r, 0.04f, 1.f)); nrm[i + 3] = b(o.m);
    }
    const float use = deepOf(id); if (use <= 0) return 0;
    const bool wall = id == T_FAC_BRICK || id == T_FAC_TAN || id == T_FAC_DECO || id == T_FAC_CONCRETE || id == T_FAC_GLASS; const bool shelf = id == T_VHS || id == T_BOOKS; auto hh = [&](float h) { return shelf && h < -6 ? -84.f : wall && h < -2.4f ? -2.4f + (h + 2.4f) * 6.5f : h; };
    float lo = 1e9f, hi = -1e9f; for (auto& o : s.p) { float h = hh(o.h); lo = std::min(lo, h); hi = std::max(hi, h); } const float range = std::max(0.01f, hi - lo); for (size_t i = 0; i < s.p.size(); i++) high[i] = uint8_t(clampv((hh(s.p[i].h) - lo) / range, 0.f, 1.f) * 255 + 0.5f);
    return range * use / N;
}

// One shared noise texture for the shader: r broad stains, g water streaks, b fine grain, a hairline cracks.
void buildNoise(std::vector<uint8_t>& out) {
    out.resize(size_t(N) * N * 4);
    parallelFor(N, 8, [&](int y) { for (int x = 0; x < N; x++) { float u = (x + 0.5f) / N, v = (y + 0.5f) / N; Wo w = worley(u + (fb(u, v, 12, 12, 5, 3) - 0.5f) * 0.05f, v + (fb(u, v, 12, 12, 6, 3) - 0.5f) * 0.05f, 9, 9, 3); auto b = [](float k) { return uint8_t(sat(k) * 255 + 0.5f); }; size_t i = (size_t(y) * N + x) * 4;
        out[i] = b(fc(u, v, 4, 4, 11, 6)); out[i + 1] = b(fc(u, v, 40, 3, 12, 4)); out[i + 2] = b(0.5f * hashf(x, y, 4) + 0.5f * fc(u, v, 90, 90, 14, 2)); out[i + 3] = b(1 - smooth(0, 0.05f, w.f2 - w.f1)); } });
}
