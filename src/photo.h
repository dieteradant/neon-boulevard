// A tiny studio for the pictures on posters and billboards: sphere-traced shapes, three soft lamps, a lens and film grain.
#pragma once
#include "img.h"

struct Surf { vec3 col{0.5f, 0.5f, 0.5f}; float rough = 0.5f, metal = 0; vec3 glow{}; };
struct Lamp { vec3 p; vec3 c; float size = 0.5f; };
struct Studio { vec3 eye{0, 0, -3}, at{}; float fov = 34; std::vector<Lamp> lamps; vec3 ambient{0.02f, 0.02f, 0.02f}; vec3 fog{}; float fogK = 0; float expose = 1, reach = 40; };

namespace sd {
inline float len(vec3 p) { return std::sqrt(dot(p, p)); }
inline float ball(vec3 p, float r) { return len(p) - r; }
inline float egg(vec3 p, vec3 r) { float a = len({p.x / r.x, p.y / r.y, p.z / r.z}), b = len({p.x / (r.x * r.x), p.y / (r.y * r.y), p.z / (r.z * r.z)}); return a < 1e-4f ? -std::min(r.x, std::min(r.y, r.z)) : a * (a - 1) / b; }
inline float brick(vec3 p, vec3 h, float r) { vec3 q{std::fabs(p.x) - h.x + r, std::fabs(p.y) - h.y + r, std::fabs(p.z) - h.z + r}; return len({std::max(q.x, 0.f), std::max(q.y, 0.f), std::max(q.z, 0.f)}) + std::min(0.f, std::max(q.x, std::max(q.y, q.z))) - r; }
inline float rod(vec3 p, vec3 a, vec3 b, float ra, float rb) { vec3 d = b - a; float t = sat(dot(p - a, d) / dot(d, d)); return len(p - a - d * t) - lerp(ra, rb, t); }
inline float drum(vec3 p, float r, float h, float e) { float x = std::hypot(p.x, p.z) - r + e, y = std::fabs(p.y) - h + e; return std::hypot(std::max(x, 0.f), std::max(y, 0.f)) + std::min(0.f, std::max(x, y)) - e; }
inline float hoop(vec3 p, float R, float r) { return std::hypot(std::hypot(p.x, p.z) - R, p.y) - r; }
inline float melt(float a, float b, float k) { float h = std::max(k - std::fabs(a - b), 0.f) / k; return std::min(a, b) - h * h * k * 0.25f; }
inline vec3 turnY(vec3 p, float a) { float c = std::cos(a), s = std::sin(a); return {c * p.x + s * p.z, p.y, c * p.z - s * p.x}; }
inline vec3 turnX(vec3 p, float a) { float c = std::cos(a), s = std::sin(a); return {p.x, c * p.y + s * p.z, c * p.z - s * p.y}; }
inline vec3 turnZ(vec3 p, float a) { float c = std::cos(a), s = std::sin(a); return {c * p.x + s * p.y, c * p.y - s * p.x, p.z}; }
}  // namespace sd

// Where a point of the scene lands in a w x h picture.
inline vec2 lands(const Studio& st, vec3 p, float w, float h) { vec3 f = normalize(st.at - st.eye), r = normalize(cross(vec3{0, 1, 0}, f)), u = cross(f, r), d = p - st.eye; float z = dot(d, f) * std::tan(st.fov * DEG / 2); return {w * 0.5f + dot(d, r) / z * h * 0.5f, h * 0.5f - dot(d, u) / z * h * 0.5f}; }
// `map(p, id)` gives the distance and sets a material number, `mat(p, id, n)` describes it and may bend the normal, `sky(d)` is what lies behind and what shiny things mirror.
// Traced at half size and enlarged, which also gives the softness of a printed photograph. Draws over [x0,x1) x [y0,y1); `cover` below 1 blends.
template <class Map, class Mat, class Sky> void photograph(Img& m, int x0, int y0, int x1, int y1, const Studio& st, const Map& map, const Mat& mat, const Sky& sky, float a = 0.52f, float grain = 0.05f) {
    int w = (x1 - x0) / 2 + 1, h = (y1 - y0) / 2 + 1; std::vector<vec3> px(size_t(w) * h);
    vec3 f = normalize(st.at - st.eye), r = normalize(cross(vec3{0, 1, 0}, f)), u = cross(f, r); float t = std::tan(st.fov * DEG / 2);  // +x is to the right of the picture
    auto shadow = [&](vec3 o, vec3 d, float far, float soft) { float k = 1, z = 0.03f; int id = 0; for (int i = 0; i < 28 && z < far; i++) { float q = map(o + d * z, id); k = std::min(k, 0.5f + 0.5f * q / (soft * z)); if (k <= 0) return 0.f; z += clampv(q, 0.02f, 0.6f); } return k * k * (3 - 2 * k); };
    auto trace = [&](float X, float Y) {
        float sx = (2 * X / w - 1) * t * w / h, sy = (1 - 2 * Y / h) * t; vec3 d = normalize(f + r * sx + u * sy); float z = 0; int id = -1; bool hit = false;
        for (int i = 0; i < 110 && z < st.reach; i++) { int k = 0; float q = map(st.eye + d * z, k); if (q < 0.0008f * (1 + z)) { hit = true; id = k; break; } z += q * 0.85f; }
        vec3 c = sky(d);
        if (hit) {
            vec3 p = st.eye + d * z; float e = 0.0015f * (1 + z); int k; auto M = [&](vec3 q) { return map(q, k); };
            vec3 n = normalize(vec3{M(p + vec3{e, 0, 0}) - M(p - vec3{e, 0, 0}), M(p + vec3{0, e, 0}) - M(p - vec3{0, e, 0}), M(p + vec3{0, 0, e}) - M(p - vec3{0, 0, e})}); Surf s = mat(p, id, n); n = normalize(n);
            float ao = 1; for (int i = 1; i <= 4; i++) { float q = 0.05f * i * (1 + z * 0.1f); ao -= std::max(0.f, q - M(p + n * q)) * (1.6f / (i * (1 + z * 0.1f))); } ao = clampv(ao, 0.15f, 1.f);
            vec3 F0 = lerp(vec3{0.045f, 0.045f, 0.045f}, s.col, s.metal), df = s.col * (1 - s.metal), v = -d; c = s.glow + df * st.ambient * ao; float al = std::max(0.003f, s.rough * s.rough);
            for (auto& L : st.lamps) {
                vec3 l = L.p - p; float d2 = dot(l, l), dl = std::sqrt(d2); l = l * (1 / dl); float nl = dot(n, l); if (nl <= 0) continue; float sh = shadow(p + n * 0.01f, l, dl, L.size / dl); if (sh <= 0) continue;
                vec3 hv = normalize(l + v); float A = std::min(1.f, al + L.size / dl * 0.35f), nh = std::max(0.f, dot(n, hv)), q = nh * nh * (A * A - 1) + 1, D = A * A / (PI * q * q), vh = std::max(0.f, dot(v, hv)); vec3 F = F0 + (vec3{1, 1, 1} - F0) * std::pow(1 - vh, 5.f);
                c += L.c * (sh * nl / d2) * (df + F * (D * 0.25f / std::max(0.15f, vh * vh)));
            }
            vec3 R = d - n * (2 * dot(d, n)); float fr = std::pow(1 - std::max(0.f, dot(n, v)), 5.f); vec3 F = F0 + (vec3{1, 1, 1} - F0) * fr * (1 - s.rough); c += sky(R) * F * (ao * (1 - 0.75f * s.rough));
            if (st.fogK > 0) c = lerp(st.fog, c, std::exp(-z * st.fogK));
        }
        return c * st.expose;
    };
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) px[size_t(y) * w + x] = trace(x + 0.5f, y + 0.5f);
    std::vector<vec3> first = px; auto tone = [&](int x, int y) { vec3 c = first[size_t(clampv(y, 0, h - 1)) * w + clampv(x, 0, w - 1)]; return std::sqrt(std::max(0.f, dot(c, {0.3f, 0.6f, 0.1f}))); };
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) if (std::fabs(tone(x + 1, y) - tone(x - 1, y)) + std::fabs(tone(x, y + 1) - tone(x, y - 1)) > 0.10f) { vec3 c; for (int k = 0; k < 4; k++) { vec3 q = trace(x + 0.125f + 0.5f * (k & 1) + 0.25f * (k >> 1), y + 0.125f + 0.5f * (k >> 1) + 0.25f * (1 - (k & 1))); for (int j = 0; j < 3; j++) q[j] = std::min(q[j], 2.5f); c += q; } px[size_t(y) * w + x] = c * 0.25f; }
    auto film = [](float v) { v = std::max(0.f, v); v = v * (2.51f * v + 0.03f) / (v * (2.43f * v + 0.59f) + 0.14f); return std::pow(sat(v), 1 / 2.2f); };
    for (int y = std::max(0, y0); y < std::min(m.h, y1); y++) for (int x = std::max(0, x0); x < std::min(m.w, x1); x++) {
        float X = clampv((x - x0) * 0.5f - 0.25f, 0.f, w - 1.001f), Y = clampv((y - y0) * 0.5f - 0.25f, 0.f, h - 1.001f); int i = int(X), j = int(Y); X -= i; Y -= j; auto P = [&](int a, int b) { return px[size_t(std::min(b, h - 1)) * w + std::min(a, w - 1)]; };
        vec3 c = lerp(lerp(P(i, j), P(i + 1, j), X), lerp(P(i, j + 1), P(i + 1, j + 1), X), Y); float g = 1 + grain * (hashf(x, y, 77) + hashf(x / 2, y / 2, 78) - 1);
        m.p[size_t(y) * m.w + x] = {{film(c.x) * g, film(c.y) * g, film(c.z) * g}, a};
    }
}
