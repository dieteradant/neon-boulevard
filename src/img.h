// A small paint box: pixels, shapes, noise and lettering. Alpha: 0 = hole, 0.5 = solid, 0.5..1 = emissive strength.
#pragma once
#include "core.h"
#include "type.h"

struct Px { vec3 c; float a = 0.5f; };

inline float vnoise(float x, float y, int period, uint32_t seed) {
    int xi = int(std::floor(x)), yi = int(std::floor(y));
    float fx = x - xi, fy = y - yi;
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    auto w = [&](int v) { v %= period; return v < 0 ? v + period : v; };
    float a = hashf(w(xi), w(yi), seed), b = hashf(w(xi + 1), w(yi), seed);
    float c = hashf(w(xi), w(yi + 1), seed), d = hashf(w(xi + 1), w(yi + 1), seed);
    return lerp(lerp(a, b, fx), lerp(c, d, fx), fy);
}

// Letters are strokes on a 4 x 6 grid. '~' starts a curved stroke, '|' a straight one, 'o' a closed curve.
inline const char* const STROKES[64] = {
    "", "|2,0 2,3.9|1.95,5.8 2.05,5.8", "|1.2,0 1.2,1.5|2.8,0 2.8,1.5", "|1.3,0 0.7,6|3.3,0 2.7,6|0,2 4,2|0,4 4,4", "~3.9,1.4 3.9,0.5 2,0.5 0,0.5 0,3 2,3 4,3 4,5.5 2,5.5 0,5.5 0,4.6|2,-0.4 2,6.4", "|3.8,0 0.2,6o0.9,0 1.8,0 1.8,1.8 0,1.8 0,0 0.9,0o3.1,4.2 4,4.2 4,6 2.2,6 2.2,4.2 3.1,4.2",
    "~4,6 0.6,2 0.6,0 2,0 3.3,0 3.3,1.9 0,3.4 0,6 2,6 4,5.2 4,3.4", "|2,0 2,1.5", "~3,-0.3 1.3,1 1.3,5 3,6.3", "~1,-0.3 2.7,1 2.7,5 1,6.3", "|2,1.2 2,4.8|0.4,2.1 3.6,3.9|3.6,2.1 0.4,3.9", "|2,1.2 2,4.8|0.3,3 3.7,3", "|2.1,5.6 1.6,6.7", "|0.8,3 3.2,3", "|1.95,5.8 2.05,5.8", "|0.4,6.3 3.6,-0.3",
    "o2,0 4,0 4,3 4,6 2,6 0,6 0,3 0,0 2,0", "|0.8,1.2 2.2,0 2.2,6|0.8,6 3.6,6", "~0,1.4 0,0 2,0 4,0 4,2.5 2.2,4 0,6|0,6 4,6", "~0,1.1 0.2,0 2,0 3.8,0 3.8,2.9 2.2,2.9 1.4,2.9~1.4,2.9 2.2,2.9 4,2.9 4,6 2,6 0,6 0,4.8", "|3,6 3,0 0,4.2 4.2,4.2", "|3.8,0 0.5,0 0.3,2.7~0.3,2.7 1.2,2.2 4,2.2 4,6 2,6 0.1,6 0,4.8", "~3.7,0.7 3.2,0 0,0 0,3 0,6 2,6 4,6 4,2.6 2,2.6 0,2.6 0,4", "|0,0 4,0 1.5,6",
    "o2,0 3.8,0 3.8,2.9 2,2.9 0.2,2.9 0.2,0 2,0o2,2.9 4,2.9 4,6 2,6 0,6 0,2.9 2,2.9", "~0.3,5.3 0.8,6 4,6 4,3 4,0 2,0 0,0 0,3.4 2,3.4 4,3.4 4,2", "|1.95,1.8 2.05,1.8|1.95,4.8 2.05,4.8", "|1.95,1.8 2.05,1.8|2.1,4.8 1.6,6", "|3.5,0.8 0.6,3 3.5,5.2", "|0.5,2 3.5,2|0.5,4 3.5,4", "|0.5,0.8 3.4,3 0.5,5.2", "~0.2,1.4 0.2,0 2,0 3.8,0 3.8,2.8 2,2.8 2,4|1.95,5.8 2.05,5.8",
    "~3,4 3,2 1.2,2 1.2,4 3,4 4,4 4,0 2,0 0,0 0,6 2,6 3.6,6", "|0,6 2,0 4,6|0.75,4 3.25,4", "|0,0 0,6~0,0 2.4,0 3.7,0 3.7,2.9 2.4,2.9 0,2.9~0,2.9 2.6,2.9 4,2.9 4,6 2.6,6 0,6", "~4,1.4 4,0 2,0 0,0 0,3 0,6 2,6 4,6 4,4.6", "|0,0 0,6~0,0 2,0 4,0 4,3 4,6 2,6 0,6", "|4,0 0,0 0,6 4,6|0,3 3.2,3", "|4,0 0,0 0,6|0,3 3.2,3", "~4,1.4 4,0 2,0 0,0 0,3 0,6 2,6 4,6 4,4.6 4,3.3|4,3.3 2.4,3.3",
    "|0,0 0,6|4,0 4,6|0,3 4,3", "|2,0 2,6|0.9,0 3.1,0|0.9,6 3.1,6", "~3.4,0 3.4,3.8 3.4,6 1.7,6 0,6 0,4.4", "|0,0 0,6|4,0 0,3.6|1.4,2.4 4,6", "|0,0 0,6 4,6", "|0,6 0,0 2,3.4 4,0 4,6", "|0,6 0,0 4,6 4,0", "o2,0 4,0 4,3 4,6 2,6 0,6 0,3 0,0 2,0",
    "|0,6 0,0~0,0 2.4,0 4,0 4,3.3 2.4,3.3 0,3.3", "o2,0 4,0 4,3 4,6 2,6 0,6 0,3 0,0 2,0|2.4,4.3 4.1,6.3", "|0,6 0,0~0,0 2.4,0 4,0 4,3.2 2.4,3.2 0,3.2|2,3.2 4,6", "~3.9,1.3 3.9,0 2,0 0.1,0 0.1,2.9 2,2.9 4,3 4,6 2,6 0,6 0,4.7", "|0,0 4,0|2,0 2,6", "~0,0 0,3.5 0,6 2,6 4,6 4,3.5 4,0", "|0,0 2,6 4,0", "|0,0 1,6 2,1.8 3,6 4,0",
    "|0,0 4,6|4,0 0,6", "|0,0 2,3.1 4,0|2,3.1 2,6", "|0,0 4,0 0,6 4,6", "|3,-0.3 1.4,-0.3 1.4,6.3 3,6.3", "|0.4,-0.3 3.6,6.3", "|1,-0.3 2.6,-0.3 2.6,6.3 1,6.3", "|0.6,2 2,0 3.4,2", "|0,6.4 4,6.4"};
struct BigFont {
    static constexpr float HALF = 0.062f;       // half the stroke width, in letter cells
    std::vector<vec2> seg[64]; std::vector<float> d[64];  // stroke ends in pairs, and a 64 x 64 distance field
    BigFont() {
        parallelFor(64, 4, [&](int c) {
            for (const char* s = STROKES[c]; *s;) {
                char kind = *s++; std::vector<vec2> p; while (*s && *s != '~' && *s != '|' && *s != 'o') { char* e; float x = std::strtof(s, &e); s = e + 1; float y = std::strtof(s, &e); s = e; if (*s == ' ') s++; p.push_back({0.115f + x * 0.155f, 0.12f + y * 0.122f}); }
                if (kind != '|') for (int it = 0; it < 3; it++) { std::vector<vec2> q; bool open = kind == '~'; if (open) q.push_back(p[0]); for (size_t i = 0; i + 1 < p.size(); i++) { q.push_back(p[i] * 0.75f + p[i + 1] * 0.25f); q.push_back(p[i] * 0.25f + p[i + 1] * 0.75f); } q.push_back(open ? p.back() : q[0]); p.swap(q); }
                for (size_t i = 0; i + 1 < p.size(); i++) { seg[c].push_back(p[i]); seg[c].push_back(p[i + 1]); }
            }
            d[c].resize(64 * 64); for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) d[c][y * 64 + x] = exact(c, (x + 0.5f) / 64, (y + 0.5f) / 64);
        });
    }
    static int index(char ch) { if (ch >= 'a' && ch <= 'z') ch -= 32; int c = ch - 32; return c < 0 || c >= 64 ? 0 : c; }
    // Distance from a point to the middle of the nearest stroke.
    float exact(int c, float x, float y) const {
        float best = 9; for (size_t i = 0; i + 1 < seg[c].size(); i += 2) { vec2 a = seg[c][i], b = seg[c][i + 1] - a; float px = x - a.x, py = y - a.y, k = sat((px * b.x + py * b.y) / std::max(1e-9f, b.x * b.x + b.y * b.y)); px -= b.x * k; py -= b.y * k; best = std::min(best, px * px + py * py); }
        return std::sqrt(best);
    }
    float dist(int c, float u, float v) const {
        float x = clampv(u * 64 - 0.5f, 0.f, 62.99f), y = clampv(v * 64 - 0.5f, 0.f, 62.99f); int i = int(x), j = int(y); x -= i; y -= j; const float* p = &d[c][j * 64 + i]; return lerp(lerp(p[0], p[1], x), lerp(p[64], p[65], x), y);
    }
};
inline const BigFont& bigFont() { static BigFont f; return f; }

struct Img {
    int w, h; std::vector<Px> p; uint32_t seed; Rng rng;
    Img(int w_, int h_, uint32_t s) : w(w_), h(h_), p(w_ * h_), seed(s), rng(s) {}
    Px& at(int x, int y) { x = ((x % w) + w) % w; y = ((y % h) + h) % h; return p[y * w + x]; }
    void fill(vec3 c, float a = 0.5f) { for (auto& q : p) q = {c, a}; }
    void rect(float x0, float y0, float x1, float y1, vec3 c, float a = 0.5f) {
        for (int y = std::max(0, int(y0)); y < std::min(h, int(y1)); y++)
            for (int x = std::max(0, int(x0)); x < std::min(w, int(x1)); x++) p[y * w + x] = {c, a};
    }
    void frame(float x0, float y0, float x1, float y1, float t, vec3 c, float a = 0.5f) {
        rect(x0, y0, x1, y0 + t, c, a); rect(x0, y1 - t, x1, y1, c, a);
        rect(x0, y0, x0 + t, y1, c, a); rect(x1 - t, y0, x1, y1, c, a);
    }
    void bevel(float x0, float y0, float x1, float y1, float t, float amt) {
        for (int y = std::max(0, int(y0)); y < std::min(h, int(y1)); y++)
            for (int x = std::max(0, int(x0)); x < std::min(w, int(x1)); x++) {
                if (x - x0 < t || y - y0 < t) p[y * w + x].c *= 1 + amt;
                else if (x1 - x <= t || y1 - y <= t) p[y * w + x].c *= 1 - amt;
            }
    }
    // Multiply the colour by tileable fractal noise in [1-amt, 1+amt].
    void grain(float amt, int cells, uint32_t s = 0, int oct = 3) {
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) p[y * w + x].c *= 1 + amt * (fbm(x, y, cells, s, oct) * 2 - 1);
    }
    void speckle(float amt, uint32_t s = 7) { for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) p[y * w + x].c *= 1 + amt * (hashf(x, y, seed + s) * 2 - 1); }
    float fbm(float x, float y, int cells, uint32_t s = 0, int oct = 3) {
        float v = 0, a = 0.5f, n = 0;
        for (int o = 0; o < oct; o++) { v += a * vnoise(x / w * cells, y / w * cells, cells, seed + s + o * 17); n += a; a *= 0.5f; cells *= 2; }
        return v / n;
    }
    void disc(float cx, float cy, float r, vec3 c, float a = 0.5f) {
        for (int y = int(cy - r - 1); y <= cy + r + 1; y++) for (int x = int(cx - r - 1); x <= cx + r + 1; x++)
            if (x >= 0 && y >= 0 && x < w && y < h && (x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r) p[y * w + x] = {c, a};
    }
    void ring(float cx, float cy, float r, float t, vec3 c, float a = 0.5f) {
        for (int y = int(cy - r - 1); y <= cy + r + 1; y++) for (int x = int(cx - r - 1); x <= cx + r + 1; x++) {
            if (x < 0 || y < 0 || x >= w || y >= h) continue;
            float d = std::sqrt((x - cx) * (x - cx) + (y - cy) * (y - cy));
            if (d <= r && d >= r - t) p[y * w + x] = {c, a};
        }
    }
    void line(float x0, float y0, float x1, float y1, float t, vec3 c, float a = 0.5f) {
        float dx = x1 - x0, dy = y1 - y0, L = std::max(1e-4f, dx * dx + dy * dy);
        for (int y = std::max(0, int(std::min(y0, y1) - t)); y <= std::min(h - 1, int(std::max(y0, y1) + t)); y++)
            for (int x = std::max(0, int(std::min(x0, x1) - t)); x <= std::min(w - 1, int(std::max(x0, x1) + t)); x++) {
                float k = sat(((x - x0) * dx + (y - y0) * dy) / L), ex = x - x0 - dx * k, ey = y - y0 - dy * k;
                if (ex * ex + ey * ey <= t * t * 0.25f) p[y * w + x] = {c, a};
            }
    }
    void tri(vec2 a, vec2 b, vec2 c, vec3 col, float al = 0.5f) {
        auto e = [](vec2 p, vec2 q, float x, float y) { return (q.x - p.x) * (y - p.y) - (q.y - p.y) * (x - p.x); };
        int x0 = std::max(0.f, std::min({a.x, b.x, c.x})), x1 = std::min(float(w - 1), std::max({a.x, b.x, c.x}));
        int y0 = std::max(0.f, std::min({a.y, b.y, c.y})), y1 = std::min(float(h - 1), std::max({a.y, b.y, c.y}));
        for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
            float u = e(a, b, x, y), v = e(b, c, x, y), q = e(c, a, x, y);
            if ((u >= 0 && v >= 0 && q >= 0) || (u <= 0 && v <= 0 && q <= 0)) p[y * w + x] = {col, al};
        }
    }
    void vgrad(vec3 top, vec3 bot, float a = 0.5f) { for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) p[y * w + x] = {lerp(top, bot, y / float(h)), a}; }
    static float textW(const char* s, float size, float asp = 1) { return std::strlen(s) * size * asp * 0.86f; }
    void blend(Px& q, vec3 c, float a, float k) { q.c = lerp(q.c, c, k); q.a = lerp(q.a, a, k); }
    void strokes(const char* s, float x, float y, float size, vec3 c, float a = 0.5f, float asp = 1, float shear = 0) {
        const BigFont& f = bigFont(); float gw = size * asp, unit = size * std::min(1.f, asp), m = size * std::fabs(shear) * 0.5f;
        for (; *s; s++, x += gw * 0.86f) {
            int g = BigFont::index(*s); if (f.seg[g].empty()) continue;
            for (int j = std::max(0, int(y)); j < std::min(h, int(y + size) + 1); j++) for (int i = std::max(0, int(x - m)); i < std::min(w, int(x + gw + m) + 1); i++) {
                float v = (j + 0.5f - y) / size, u = (i + 0.5f - x - shear * size * (0.5f - v)) / gw; if (u < 0 || v < 0 || u >= 1 || v >= 1) continue;
                float k = sat(0.5f + (BigFont::HALF - f.dist(g, u, v)) * unit); if (k > 0) blend(p[size_t(j) * w + i], c, a, k);
            }
        }
    }
    float ax = 1;  // how much wider than tall one pixel is on the finished sign
    // One line of real lettering. `y` is the top of the capitals, `al` -1 left, 0 centred, 1 right. Returns the width.
    float write(const char* s, Face f, float x, float y, float cap, vec3 c, float a = 0.5f, int al = 0, float shear = 0, float track = 0, float sx = 1, float k = 1) {
        Lettering l; if (!letter(s, f, cap, sx / ax, shear, track, l)) { float z = cap / 0.73f, asp = 0.75f * sx / ax, tw = textW(s, z, asp); strokes(s, x - tw * (al + 1) * 0.5f, y - z * 0.12f, z, c, a, asp, shear); return tw; }
        int ox = int(std::lround(x - l.adv * (al + 1) * 0.5f + l.left)), oy = int(std::lround(y + cap - l.base));
        for (int j = std::max(0, -oy); j < std::min(l.h, h - oy); j++) for (int i = std::max(0, -ox); i < std::min(l.w, w - ox); i++) { float q = l.a[size_t(j) * l.w + i] / 255.f * k; if (q > 0) blend(p[size_t(oy + j) * w + ox + i], c, a, q); }
        return l.adv;
    }
    // Shrinks a line until it fits a box: first narrower letters, then smaller ones.
    struct Fit { float y, cap, sx; };
    Fit measure(const char* s, Face f, float x0, float y0, float x1, float y1, float shear, float track) const {
        Fit r{y0, y1 - y0, 1}; Lettering l; float need = letter(s, f, r.cap, 1 / ax, shear, track, l) ? l.adv : textW(s, r.cap / 0.73f, 0.75f / ax), k = (x1 - x0) / std::max(1.f, need);
        if (k < 1) { r.sx = std::max(k, 0.80f); float q = k / r.sx; r.y += r.cap * (1 - q) * 0.5f; r.cap *= q; }
        return r;
    }
    void fit(const char* s, Face f, float x0, float y0, float x1, float y1, vec3 c, float a = 0.5f, int al = 0, float shear = 0, float track = 0, float k = 1) {
        Fit r = measure(s, f, x0, y0, x1, y1, shear, track); write(s, f, al < 0 ? x0 : al > 0 ? x1 : (x0 + x1) / 2, r.y, r.cap, c, a, al, shear, track, r.sx, k);
    }
    // Letters that stand off the wall: a shadow below, a dark edge, then the face.
    void raised(const char* s, Face f, float x0, float y0, float x1, float y1, vec3 c, float a = 0.5f, float d = 5, float shear = 0, float track = 0) {
        for (int i = int(d) + 4; i > int(d); i--) fit(s, f, x0 + i / ax, y0 + i * 1.3f, x1 + i / ax, y1 + i * 1.3f, {0, 0, 0}, 0.5f, 0, shear, track, 0.22f);
        for (int i = int(d); i > 0; i--) fit(s, f, x0 + i * 0.6f / ax, y0 + i, x1 + i * 0.6f / ax, y1 + i, c * 0.22f, 0.5f, 0, shear, track);
        fit(s, f, x0, y0, x1, y1, c, a, 0, shear, track);
    }
    // Bent glass along the lines where `near` is zero, on whatever is painted already.
    void tubes(const std::vector<float>& near, float r, float spill, vec3 c, float on = 1) {
        for (size_t i = 0; i < p.size(); i++) {
            float d = near[i]; if (d > spill * 5) continue; Px& q = p[i]; float g = std::exp(-d / spill) * 0.42f * on, t = sat(r + 0.5f - d), core = sat(r * 0.55f + 0.5f - d);
            q.c = lerp(q.c, c * 0.8f, g); q.a = std::max(q.a, 0.5f + 0.24f * g); if (on > 0) { blend(q, c, 0.95f, t); q.c = lerp(q.c, lerp(c, {1, 1, 1}, 0.62f), core); } else q.c = lerp(q.c, {0.36f, 0.35f, 0.33f}, t * 0.8f);
        }
    }
    // Neon letters. Outlined: tube just inside the edge of a painted metal letter. Single: the letter itself is the tube.
    void neon(const char* s, Face f, float x0, float y0, float x1, float y1, vec3 c, bool outlined = true, float shear = 0, float track = 0, float on = 1) {
        Fit r = measure(s, f, x0, y0, x1, y1, shear, track); Lettering l; float cx = (x0 + x1) / 2; if (!letter(s, f, r.cap, r.sx / ax, shear, track, l)) { fit(s, f, x0, y0, x1, y1, c, 0.95f, 0, shear, track); return; }
        std::vector<uint8_t> a(p.size(), 0); int ox = int(std::lround(cx - l.adv * 0.5f + l.left)), oy = int(std::lround(r.y + r.cap - l.base));
        for (int j = std::max(0, -oy); j < std::min(l.h, h - oy); j++) for (int i = std::max(0, -ox); i < std::min(l.w, w - ox); i++) a[size_t(oy + j) * w + ox + i] = l.a[size_t(j) * l.w + i];
        std::vector<float> d = outlineDistance(a, w, h); float in = std::max(3.5f, r.cap * 0.055f), rad = clampv(r.cap * 0.017f, 1.5f, 3.4f);
        if (outlined) for (size_t i = 0; i < p.size(); i++) { float k = sat(0.5f - d[i]); if (k > 0) { p[i].c = lerp(p[i].c, c * 0.10f + vec3{0.035f, 0.035f, 0.035f}, k); p[i].a = lerp(p[i].a, 0.5f, k); } float e = sat(1.8f - std::fabs(d[i] - 1.f)); p[i].c = lerp(p[i].c, {0.20f, 0.19f, 0.18f}, e * 0.7f); }
        for (auto& v : d) v = outlined ? std::fabs(v + in) : std::max(0.f, v + rad * 0.6f);
        tubes(d, rad, r.cap * 0.085f, c, on);
    }
    // Neon along straight and bent lines, in pixels.
    void wire(const std::vector<std::vector<vec2>>& lines, float r, vec3 c, float on = 1) {
        std::vector<float> d(p.size(), 1e9f);
        for (auto& ln : lines) for (size_t k = 0; k + 1 < ln.size(); k++) { vec2 a = ln[k], b = ln[k + 1] - a; float L = std::max(1e-6f, b.x * b.x + b.y * b.y); for (int y = std::max(0, int(std::min(a.y, a.y + b.y) - 60)); y < std::min(float(h), std::max(a.y, a.y + b.y) + 60); y++) for (int x = std::max(0, int(std::min(a.x, a.x + b.x) - 60)); x < std::min(float(w), std::max(a.x, a.x + b.x) + 60); x++) { float px = x + 0.5f - a.x, py = y + 0.5f - a.y, t = sat((px * b.x + py * b.y) / L); px -= b.x * t; py -= b.y * t; float& o = d[size_t(y) * w + x]; o = std::min(o, std::sqrt(px * px + py * py)); } }
        tubes(d, r, 9, c, on);
    }
    // Older call: a line of text in a box `size` high. Kept for small labels on props.
    void text(const char* s, float x, float y, float size, vec3 c, float a = 0.5f, float asp = 1, float shear = 0) { float tw = textW(s, size, asp); fit(s, F_NARROW, x + size * 0.06f, y + size * 0.13f, x + tw, y + size * 0.86f, c, a, -1, shear); }
    void textC(const char* s, float cx, float y, float size, vec3 c, float a = 0.5f, float asp = 1, float shear = 0) { float tw = textW(s, size, asp); fit(s, F_NARROW, cx - tw / 2, y + size * 0.13f, cx + tw / 2, y + size * 0.86f, c, a, 0, shear); }
};

inline vec3 hsv(float h, float s, float v) {
    h = (h - std::floor(h)) * 6; int i = int(h); float f = h - i, p = v * (1 - s), q = v * (1 - s * f), t = v * (1 - s * (1 - f));
    switch (i % 6) { case 0: return {v, t, p}; case 1: return {q, v, p}; case 2: return {p, v, t}; case 3: return {p, q, v}; case 4: return {t, p, v}; }
    return {v, p, q};
}

