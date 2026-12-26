// What the shops sell: printed fronts, sixteen to a surface, four by four. First bags, boxes, tin labels, bottle labels; then drinks. None of these brands exist.
#include "img.h"
#include "textures.h"

namespace {
constexpr int C = 256;  // one front, drawn in this many pixels across
using V = vec3;
struct Front { Img m{C, C, 1}; std::vector<float> h = std::vector<float>(size_t(C) * C, 0.f); float rough = 0.5f; };

V mixv(V a, V b, float k) { return lerp(a, b, sat(k)); }
// Rays from a point, the way packets shout.
void rays(Img& m, float cx, float cy, int n, V a, V b) { for (int y = 0; y < C; y++) for (int x = 0; x < C; x++) { const float t = std::atan2(y - cy, x - cx) / (2 * PI) * n, d = std::hypot(x - cx, y - cy) / C, k = smooth(0.42f, 0.58f, std::fabs(t - std::floor(t) - 0.5f) * 2); m.p[size_t(y) * C + x].c = lerp(a, b, k) * (1.12f - 0.42f * d); } }
void swoosh(Img& m, float y0, float y1, float bow, float th, V c) { for (int x = 0; x < C; x++) { const float u = x / float(C), mid = lerp(y0, y1, u) - bow * std::sin(PI * u), t = th * (0.45f + 0.55f * u); for (int y = int(mid - t) - 1; y <= int(mid + t) + 1; y++) if (y >= 0 && y < C) { const float k = sat(t - std::fabs(y - mid) + 0.5f); Px& q = m.p[size_t(y) * C + x]; q.c = lerp(q.c, c * (1.1f - 0.3f * (y - mid + t) / (2 * t)), k); } } }
void star(Img& m, float cx, float cy, float r, int n, V c) { for (int y = int(cy - r); y <= cy + r; y++) for (int x = int(cx - r); x <= cx + r; x++) if (x >= 0 && y >= 0 && x < C && y < C) { const float a = std::atan2(y - cy, x - cx) / (2 * PI) * n, e = r * (0.80f + 0.20f * std::fabs(a - std::floor(a) - 0.5f) * 2), k = sat(e - std::hypot(x - cx, y - cy)); Px& q = m.p[size_t(y) * C + x]; q.c = lerp(q.c, c, k); } }
// A brand name: dark edge, light edge, face with a gradient.
void logo(Img& m, const char* s, Face f, float x0, float y0, float x1, float y1, V top, V bot, V edge, float shear = 0, float fat = 5) {
    for (int i = 0; i < 16; i++) { const float a = i * PI / 8; m.fit(s, f, x0 + fat * std::cos(a) + 2, y0 + fat * std::sin(a) + 3, x1 + fat * std::cos(a) + 2, y1 + fat * std::sin(a) + 3, edge, 0.5f, 0, shear); }
    Img g(C, C, 3); g.fill({0, 0, 0}); g.fit(s, f, x0, y0, x1, y1, {1, 1, 1}, 0.5f, 0, shear);
    for (int y = 0; y < C; y++) for (int x = 0; x < C; x++) { const float k = g.p[size_t(y) * C + x].c.x; if (k > 0) { Px& q = m.p[size_t(y) * C + x]; q.c = lerp(q.c, lerp(top, bot, sat((y - y0) / (y1 - y0))), k); } }
}
// One shaded piece of food. kind: 0 wavy crisp, 1 corn triangle, 2 pretzel, 3 puff, 4 cracker, 5 popcorn, 6 strip of meat, 7 bean
void piece(Img& m, int kind, float cx, float cy, float r, float turn, V col, uint32_t seed) {
    const float ct = std::cos(turn), st = std::sin(turn);
    for (int y = int(cy - r * 1.5f); y <= cy + r * 1.5f; y++) for (int x = int(cx - r * 1.5f); x <= cx + r * 1.5f; x++) {
        if (x < 0 || y < 0 || x >= C || y >= C) continue;
        const float dx = (x - cx) / r, dy = (y - cy) / r, u = dx * ct + dy * st, v = -dx * st + dy * ct; float d = 9, l = 0; V c = col;
        const float n = vnoise(x * 0.35f, y * 0.35f, 4096, seed);
        switch (kind) {
        case 0: d = std::hypot(u, v * 1.45f) - 0.95f; l = 0.30f * std::sin(u * 11) - 0.35f * v; if (d > -0.22f) c = c * 0.86f; break;
        case 1: d = std::max(v - 0.62f, std::max(-0.866f * u - 0.5f * v, 0.866f * u - 0.5f * v) - 0.62f); l = -0.35f * v + 0.45f * (n - 0.5f); if (n > 0.80f) c = c * 0.62f; break;
        case 2: { const float a = std::fabs(std::hypot(std::fabs(u) - 0.42f, v * 1.05f + 0.12f) - 0.40f), b = std::fabs(std::hypot(u, v - 0.18f) - 0.62f) + (v < 0.1f ? 0.3f : 0.f); d = std::min(a, b) - 0.17f; l = 0.5f * (0.17f - std::min(a, b)) / 0.17f - 0.2f * v; if (n > 0.86f) c = {0.86f, 0.84f, 0.78f}; break; }
        case 3: { const float b = 0.28f * std::sin(u * 1.7f); d = std::hypot(std::max(std::fabs(u) - 0.65f, 0.f), v - b) - 0.36f; l = -1.1f * (v - b) + 0.5f * (n - 0.5f); break; }
        case 4: d = std::max(std::fabs(u), std::fabs(v)) - 0.70f; l = -0.15f * v; { const float a = std::fmod(std::fabs(u) + 0.12f, 0.36f) - 0.12f, b = std::fmod(std::fabs(v) + 0.12f, 0.36f) - 0.12f; if (std::hypot(a, b) < 0.065f) c = c * 0.45f; } if (d > -0.09f) c = c * 0.80f; break;
        case 5: { const float a = std::atan2(v, u); d = std::hypot(u, v) - 0.62f - 0.17f * std::sin(a * 3 + 1) - 0.09f * std::sin(a * 5); l = 0.9f * (n - 0.45f) - 0.35f * v; if (std::hypot(u, v) < 0.22f) c = {0.62f, 0.42f, 0.12f}; break; }
        case 6: d = std::max(std::fabs(u) - 1.15f, std::fabs(v + 0.09f * std::sin(u * 5)) - 0.27f); l = 0.9f * (vnoise(u * 3, v * 16 + 9, 64, seed) - 0.5f) - 0.4f * v; break;
        default: d = std::hypot(u, (v - 0.18f * u * u) * 1.6f) - 0.72f; l = -0.8f * v; if (std::hypot(u + 0.2f, v + 0.24f) < 0.12f) l = 1.2f; break;
        }
        const float px = d * r, in = sat(0.5f - px), rim = sat(2.6f - px); Px& q = m.p[size_t(y) * C + x]; q.c = lerp(q.c, col * 0.18f, rim * 0.75f); q.c = lerp(q.c, c * clampv(0.92f + l, 0.35f, 1.55f), in);
    }
}
void heap(Img& m, int kind, float cx, float cy, float w, float h, int n, float r, V col, uint32_t seed) {
    Rng R(seed); struct P { float x, y, r, a, t; }; std::vector<P> all; for (int i = 0; i < n; i++) { float a = R.range(0, 2 * PI), d = std::sqrt(R.f()); all.push_back({cx + w * d * std::cos(a), cy + h * d * std::sin(a), r * R.range(0.85f, 1.12f), R.range(-1.4f, 1.4f), R.range(0.82f, 1.14f)}); }
    std::sort(all.begin(), all.end(), [](const P& a, const P& b) { return a.y < b.y; }); uint32_t k = seed; for (auto& p : all) piece(m, kind, p.x, p.y, p.r, p.a, col * p.t, k += 7);
}
void bowlOf(Img& m, float cx, float cy, float r, V dish, V food) {  // seen from the front and a little above
    for (int y = int(cy - r * 0.5f); y < cy + r * 0.9f; y++) for (int x = int(cx - r); x <= cx + r; x++) { if (x < 0 || y < 0 || x >= C || y >= C) continue; const float u = (x - cx) / r, v = (y - cy) / r; Px& q = m.p[size_t(y) * C + x]; if (v > 0 && std::hypot(u, v * 1.25f) < 1) q.c = dish * (0.95f - 0.6f * std::fabs(u + 0.25f)); const float e = std::hypot(u, v * 3.2f); if (e < 1) q.c = dish * 1.15f; if (e < 0.92f) q.c = food * (0.75f + 0.5f * vnoise(x * 0.25f, y * 0.5f, 4096, 5)); }
}
void small(Img& m, const char* s, float x0, float y0, float x1, float y1, V c, int al = 0) { m.fit(s, F_NARROW, x0, y0, x1, y1, c, 0.5f, al); }

void paint(int k, Front& f) {
    Img& m = f.m; const V cream{0.80f, 0.75f, 0.62f}, ink{0.05f, 0.045f, 0.05f}, yellow{0.86f, 0.66f, 0.13f}, red{0.66f, 0.07f, 0.05f};
    switch (k) {
    // --- bags
    case 0: rays(m, 128, 168, 22, {0.74f, 0.50f, 0.06f}, {0.82f, 0.62f, 0.13f}); swoosh(m, 118, 96, 10, 40, red); logo(m, "CORNOS", F_BLACK, 20, 76, 236, 122, {0.98f, 0.92f, 0.72f}, {0.95f, 0.74f, 0.20f}, {0.20f, 0.02f, 0.02f}, 0.12f); heap(m, 1, 128, 184, 66, 24, 24, 27, {0.80f, 0.50f, 0.13f}, 11); small(m, "CORN CHIPS", 72, 134, 184, 146, {0.30f, 0.03f, 0.02f}); break;
    case 1: rays(m, 128, 160, 18, {0.05f, 0.25f, 0.13f}, {0.08f, 0.32f, 0.17f}); m.rect(0, 58, C, 64, yellow); m.rect(0, 126, C, 132, yellow); logo(m, "SWAMP", F_IMPACT, 24, 28, 232, 78, {0.92f, 0.95f, 0.70f}, {0.55f, 0.80f, 0.24f}, {0.01f, 0.08f, 0.04f}, 0); logo(m, "CRISPS", F_IMPACT, 40, 86, 216, 122, {0.97f, 0.93f, 0.80f}, {0.90f, 0.80f, 0.50f}, {0.01f, 0.08f, 0.04f}, 0, 4); heap(m, 0, 128, 186, 68, 26, 22, 26, {0.86f, 0.68f, 0.28f}, 23); small(m, "SOUR CREAM & ALGAE", 46, 140, 210, 151, {0.90f, 0.86f, 0.70f}); break;
    case 2: m.vgrad({0.08f, 0.13f, 0.34f}, {0.03f, 0.06f, 0.19f}); star(m, 128, 82, 86, 40, {0.14f, 0.22f, 0.48f}); swoosh(m, 92, 72, 8, 34, {0.76f, 0.72f, 0.62f}); logo(m, "TWISTOS", F_ROUND, 24, 58, 232, 98, {0.74f, 0.10f, 0.07f}, {0.48f, 0.04f, 0.04f}, {0.96f, 0.93f, 0.84f}, 0.06f, 4); heap(m, 2, 128, 180, 70, 30, 17, 31, {0.52f, 0.25f, 0.08f}, 31); small(m, "OLD TIME PRETZELS", 52, 126, 204, 138, yellow); break;
    case 3: rays(m, 128, 176, 26, {0.72f, 0.18f, 0.03f}, {0.80f, 0.32f, 0.05f}); star(m, 128, 78, 92, 15, {0.12f, 0.03f, 0.03f}); logo(m, "HOT", F_IMPACT, 74, 14, 182, 60, {1, 0.90f, 0.40f}, {0.95f, 0.50f, 0.08f}, {0.30f, 0.02f, 0.01f}, 0.1f); logo(m, "PUFFS", F_IMPACT, 40, 68, 216, 122, {1, 0.90f, 0.40f}, {0.92f, 0.36f, 0.05f}, {0.30f, 0.02f, 0.01f}, 0.1f); heap(m, 3, 128, 188, 68, 26, 24, 25, {0.90f, 0.42f, 0.06f}, 43); break;
    // --- boxes
    case 4: m.vgrad({0.34f, 0.10f, 0.36f}, {0.20f, 0.05f, 0.25f}); star(m, 190, 58, 60, 12, {0.88f, 0.70f, 0.16f}); star(m, 190, 58, 50, 12, {0.82f, 0.34f, 0.08f}); logo(m, "SUGAR", F_ROUND, 14, 22, 176, 62, {1, 0.95f, 0.5f}, {0.95f, 0.72f, 0.12f}, {0.12f, 0.02f, 0.14f}, 0); logo(m, "LUMPS", F_ROUND, 14, 72, 206, 118, {1, 0.95f, 0.5f}, {0.95f, 0.72f, 0.12f}, {0.12f, 0.02f, 0.14f}, 0); bowlOf(m, 128, 176, 78, {0.72f, 0.74f, 0.76f}, {0.80f, 0.78f, 0.72f}); heap(m, 5, 128, 172, 56, 10, 26, 12, {0.86f, 0.70f, 0.38f}, 53); small(m, "9 KINDS OF SUGAR", 40, 236, 216, 247, cream); break;
    case 5: m.fill({0.76f, 0.72f, 0.62f}); m.rect(0, 0, C, 26, red); m.rect(0, 118, C, 128, red); m.rect(0, 130, C, 134, {0.12f, 0.16f, 0.34f}); logo(m, "SALTIES", F_SLAB, 20, 46, 236, 96, {0.72f, 0.08f, 0.06f}, {0.52f, 0.04f, 0.04f}, {0.90f, 0.87f, 0.78f}, 0, 3); small(m, "SODA CRACKERS", 60, 102, 196, 113, {0.12f, 0.16f, 0.34f}); heap(m, 4, 128, 190, 74, 26, 14, 34, {0.80f, 0.63f, 0.36f}, 61); small(m, "NOW WITH SALT", 84, 8, 172, 19, cream); break;
    case 6: { m.vgrad({0.17f, 0.075f, 0.035f}, {0.09f, 0.035f, 0.02f}); for (int y = 0; y < C; y++) for (int x = 0; x < C; x++) m.p[size_t(y) * C + x].c *= 0.8f + 0.5f * vnoise(x * 0.02f, y * 0.35f, 4096, 9); m.frame(10, 10, 246, 246, 3, {0.70f, 0.52f, 0.22f}); logo(m, "BEEF", F_SLAB, 40, 30, 216, 72, {0.90f, 0.76f, 0.46f}, {0.68f, 0.44f, 0.16f}, {0.05f, 0.02f, 0.01f}); logo(m, "UNCLE", F_SLAB, 40, 82, 216, 122, {0.90f, 0.76f, 0.46f}, {0.68f, 0.44f, 0.16f}, {0.05f, 0.02f, 0.01f}); heap(m, 6, 128, 184, 50, 34, 13, 42, {0.36f, 0.12f, 0.07f}, 71); small(m, "MOSTLY JERKY", 72, 130, 184, 142, red * 1.2f); break; }
    case 7: rays(m, 128, 120, 14, {0.10f, 0.20f, 0.46f}, {0.13f, 0.26f, 0.56f}); m.rect(0, 0, C, 14, yellow); m.rect(0, 242, C, C, yellow); logo(m, "MICRO", F_BLACK, 34, 28, 222, 66, {0.96f, 0.94f, 0.86f}, {0.80f, 0.78f, 0.70f}, {0.03f, 0.05f, 0.18f}, 0.08f); logo(m, "POP!", F_BLACK, 40, 76, 216, 130, {1, 0.86f, 0.26f}, {0.93f, 0.56f, 0.08f}, {0.45f, 0.05f, 0.03f}, 0.08f); heap(m, 5, 128, 192, 74, 28, 40, 17, {0.88f, 0.82f, 0.62f}, 83); break;
    // --- tins: the drawing goes half way round
    case 8: m.fill({0.56f, 0.06f, 0.04f}); m.rect(0, 0, C, 20, yellow * 0.9f); m.rect(0, 236, C, C, yellow * 0.9f); logo(m, "CHILI", F_SLAB, 66, 44, 190, 106, {0.98f, 0.90f, 0.62f}, {0.92f, 0.62f, 0.16f}, {0.16f, 0.01f, 0.01f}); bowlOf(m, 128, 164, 76, {0.20f, 0.17f, 0.16f}, {0.40f, 0.10f, 0.04f}); heap(m, 7, 128, 166, 54, 9, 16, 11, {0.46f, 0.14f, 0.07f}, 91); break;
    case 9: m.fill({0.12f, 0.27f, 0.36f}); m.rect(0, 0, C, 16, cream); m.rect(0, 240, C, C, cream); star(m, 128, 78, 74, 48, {0.78f, 0.74f, 0.62f}); logo(m, "BEANS", F_COPPER, 66, 56, 190, 100, {0.10f, 0.20f, 0.30f}, {0.05f, 0.12f, 0.20f}, {0.88f, 0.84f, 0.72f}, 0, 2); heap(m, 7, 128, 190, 66, 24, 32, 17, {0.62f, 0.26f, 0.08f}, 101); break;
    case 10: m.fill({0.72f, 0.69f, 0.60f}); m.rect(0, 0, C, 120, {0.13f, 0.30f, 0.12f}); m.rect(0, 118, C, 124, yellow); logo(m, "PEA SOUP", F_SCRIPT, 62, 38, 194, 88, {0.95f, 0.92f, 0.80f}, {0.86f, 0.82f, 0.66f}, {0.02f, 0.08f, 0.02f}, 0, 3); bowlOf(m, 128, 172, 74, {0.62f, 0.62f, 0.60f}, {0.34f, 0.46f, 0.12f}); small(m, "CONDENSED", 80, 100, 176, 112, cream); break;
    case 11: m.fill({0.80f, 0.52f, 0.08f}); m.rect(0, 150, C, C, {0.14f, 0.09f, 0.06f}); logo(m, "BIG DOG", F_IMPACT, 64, 34, 192, 96, {0.30f, 0.05f, 0.03f}, {0.18f, 0.02f, 0.02f}, {0.95f, 0.86f, 0.60f}, 0, 3); small(m, "DOG FOOD WITH DOG FLAVOR", 62, 114, 194, 126, ink); heap(m, 6, 128, 200, 60, 20, 10, 32, {0.42f, 0.19f, 0.09f}, 113); break;
    // --- bottle labels
    case 12: m.fill({0.64f, 0.55f, 0.38f}); m.frame(8, 8, 248, 248, 5, {0.10f, 0.06f, 0.04f}); m.frame(18, 18, 238, 238, 2, {0.10f, 0.06f, 0.04f}); m.fit("OLD", F_COPPER, 88, 34, 168, 60, ink); m.fit("GATOR", F_COPPER, 30, 74, 226, 122, {0.42f, 0.05f, 0.03f}); m.line(40, 138, 216, 138, 2, ink); m.fit("KENTUCKY-ISH", F_SERIF, 50, 150, 206, 168, ink); m.fit("BOURBON", F_COPPER, 56, 180, 200, 206, ink); small(m, "80 PROOF  750 ML", 70, 216, 186, 227, ink); break;
    case 13: m.fill({0.62f, 0.64f, 0.66f}); m.rect(0, 0, C, 70, {0.08f, 0.13f, 0.34f}); star(m, 128, 36, 26, 5, {0.72f, 0.74f, 0.76f}); logo(m, "VODKOV", F_GEOC, 22, 92, 234, 150, {0.62f, 0.06f, 0.05f}, {0.40f, 0.03f, 0.03f}, {0.78f, 0.80f, 0.82f}, 0, 2); m.fit("DISTILLED TWICE, SORT OF", F_GEO, 24, 172, 232, 184, {0.08f, 0.13f, 0.34f}); m.rect(0, 210, C, C, {0.62f, 0.06f, 0.05f}); break;
    case 14: m.fill({0.035f, 0.030f, 0.028f}); m.frame(10, 10, 246, 246, 4, {0.62f, 0.46f, 0.16f}); m.fit("CAPTAIN", F_BODONI, 44, 34, 212, 64, {0.72f, 0.55f, 0.22f}); logo(m, "DAD", F_BODONI, 48, 80, 208, 146, {0.86f, 0.68f, 0.30f}, {0.58f, 0.40f, 0.12f}, {0.20f, 0.02f, 0.02f}, 0, 3); m.fit("SPICED RUM", F_BODONI, 50, 168, 206, 190, {0.70f, 0.66f, 0.56f}); small(m, "ASK YOUR MOTHER", 70, 210, 186, 222, {0.62f, 0.46f, 0.16f}); break;
    // --- cans, each drawing goes half way round
    case 16: m.fill({0.60f, 0.035f, 0.03f}); swoosh(m, 196, 150, 26, 20, cream); swoosh(m, 226, 184, 26, 5, cream); logo(m, "Zip Cola", F_SCRIPT, 58, 52, 198, 118, {0.96f, 0.94f, 0.88f}, {0.86f, 0.84f, 0.78f}, {0.24f, 0.01f, 0.01f}, 0.05f, 3); small(m, "40% MORE SUGAR", 84, 230, 172, 241, cream); break;
    case 17: m.fill({0.60f, 0.61f, 0.62f}); swoosh(m, 196, 150, 26, 20, {0.60f, 0.035f, 0.03f}); logo(m, "Zip", F_SCRIPT, 78, 34, 178, 92, red, red * 0.8f, {0.86f, 0.87f, 0.88f}, 0.05f, 2); m.fit("DIET", F_BLACK, 86, 106, 170, 130, ink); small(m, "ALMOST NO TASTE", 82, 230, 174, 241, ink); break;
    case 18: rays(m, 128, 120, 20, {0.10f, 0.42f, 0.07f}, {0.24f, 0.56f, 0.09f}); logo(m, "GATOR", F_IMPACT, 66, 46, 190, 94, {0.98f, 0.95f, 0.45f}, {0.92f, 0.78f, 0.12f}, {0.01f, 0.12f, 0.03f}, 0.12f, 4); logo(m, "FIZZ", F_IMPACT, 76, 106, 180, 160, {0.95f, 0.97f, 0.95f}, {0.70f, 0.86f, 0.74f}, {0.01f, 0.12f, 0.03f}, 0.12f, 4); small(m, "LEMON LIME & POND", 74, 222, 182, 234, cream); break;
    case 19: rays(m, 128, 150, 16, {0.86f, 0.34f, 0.02f}, {0.93f, 0.48f, 0.04f}); star(m, 128, 172, 50, 22, {0.96f, 0.70f, 0.10f}); logo(m, "SQUINT", F_BLACK, 60, 58, 196, 104, {0.98f, 0.96f, 0.88f}, {0.94f, 0.86f, 0.66f}, {0.10f, 0.16f, 0.42f}, 0.1f, 4); small(m, "ORANGE SODA", 84, 230, 172, 241, {0.10f, 0.16f, 0.42f}); break;
    case 20: m.vgrad({0.30f, 0.05f, 0.42f}, {0.13f, 0.02f, 0.22f}); for (int i = 0; i < 12; i++) star(m, 128.f + 22 * ((i * 7) % 5 - 2), 160.f + 17 * ((i * 3) % 4), 15, 40, V{0.42f, 0.14f, 0.55f} * (0.8f + 0.05f * i)); logo(m, "BRUISE", F_ROUND, 62, 56, 194, 104, {0.95f, 0.86f, 0.98f}, {0.76f, 0.56f, 0.86f}, {0.08f, 0.01f, 0.12f}, 0, 4); small(m, "GRAPE FLAVORED", 80, 112, 176, 124, cream); break;
    case 21: m.vgrad({0.24f, 0.11f, 0.05f}, {0.12f, 0.05f, 0.025f}); m.frame(56, 40, 200, 190, 4, {0.72f, 0.54f, 0.24f}); logo(m, "MOOSE", F_SLAB, 66, 66, 190, 114, {0.92f, 0.80f, 0.54f}, {0.74f, 0.52f, 0.22f}, {0.05f, 0.02f, 0.01f}, 0, 3); m.fit("ROOT BEER", F_SLAB, 74, 134, 182, 154, cream); small(m, "MADE WITH REAL ROOT", 72, 222, 184, 234, cream); break;
    case 22: rays(m, 128, 110, 18, {0.92f, 0.78f, 0.05f}, {0.84f, 0.62f, 0.03f}); m.rect(0, 176, C, C, ink); logo(m, "BUZZ!", F_BLACK, 60, 66, 196, 132, {0.12f, 0.10f, 0.10f}, {0.03f, 0.03f, 0.03f}, {0.97f, 0.95f, 0.80f}, 0.18f, 4); m.fit("TWICE THE CAFFEINE", F_NARROW, 70, 194, 186, 210, yellow); break;
    case 23: m.fill({0.66f, 0.65f, 0.60f}); m.rect(0, 0, C, 34, {0.10f, 0.17f, 0.40f}); m.rect(0, 214, C, C, {0.10f, 0.17f, 0.40f}); m.rect(0, 36, C, 41, yellow); m.rect(0, 207, C, 212, yellow); logo(m, "MILL", F_BODONI, 78, 66, 178, 106, red, red * 0.8f, cream, 0, 2); logo(m, "CREEK", F_BODONI, 66, 114, 190, 152, red, red * 0.8f, cream, 0, 2); small(m, "A BEER, TECHNICALLY", 72, 174, 184, 187, {0.10f, 0.17f, 0.40f}); break;
    // --- bands round bottles, then cartons, then a beer label
    case 24: m.fill({0.60f, 0.035f, 0.03f}); swoosh(m, 226, 206, 14, 10, cream); logo(m, "Zip Cola", F_SCRIPT, 56, 60, 200, 176, {0.96f, 0.94f, 0.88f}, {0.86f, 0.84f, 0.78f}, {0.24f, 0.01f, 0.01f}, 0.05f, 3); break;
    case 25: rays(m, 128, 128, 20, {0.10f, 0.42f, 0.07f}, {0.24f, 0.56f, 0.09f}); logo(m, "GATOR FIZZ", F_IMPACT, 58, 74, 198, 180, {0.98f, 0.95f, 0.45f}, {0.92f, 0.78f, 0.12f}, {0.01f, 0.12f, 0.03f}, 0.08f, 4); break;
    case 26: rays(m, 128, 128, 16, {0.86f, 0.34f, 0.02f}, {0.93f, 0.48f, 0.04f}); logo(m, "SQUINT", F_BLACK, 58, 80, 198, 172, {0.98f, 0.96f, 0.88f}, {0.94f, 0.86f, 0.66f}, {0.10f, 0.16f, 0.42f}, 0.08f, 4); break;
    case 27: m.vgrad({0.74f, 0.82f, 0.88f}, {0.10f, 0.28f, 0.56f}); logo(m, "TAP", F_GEO, 74, 60, 182, 138, {0.08f, 0.22f, 0.50f}, {0.05f, 0.14f, 0.36f}, {0.90f, 0.94f, 0.96f}, 0, 3); m.fit("GENUINE WATER", F_NARROW, 70, 168, 186, 188, cream); break;
    case 28: m.fill({0.78f, 0.62f, 0.18f}); m.rect(0, 0, C, 26, {0.10f, 0.28f, 0.12f}); m.rect(0, 230, C, C, {0.10f, 0.28f, 0.12f}); logo(m, "PORCH", F_COPPER, 62, 66, 194, 130, {0.36f, 0.13f, 0.04f}, {0.24f, 0.08f, 0.03f}, {0.94f, 0.86f, 0.60f}, 0, 2); m.fit("ICED TEA", F_COPPER, 76, 156, 180, 184, {0.10f, 0.28f, 0.12f}); break;
    case 29: m.fill({0.80f, 0.80f, 0.76f}); m.rect(0, 0, C, 40, {0.14f, 0.30f, 0.60f}); m.rect(0, 206, C, C, {0.14f, 0.30f, 0.60f}); for (int i = 0; i < 5; i++) star(m, 40.f + 47 * i, 176.f - 9 * (i & 1), 17.f + 4 * (i % 3), 40, {0.05f, 0.05f, 0.05f}); logo(m, "MOO", F_ROUND, 40, 62, 216, 136, {0.14f, 0.30f, 0.60f}, {0.08f, 0.18f, 0.42f}, {0.92f, 0.92f, 0.88f}, 0, 3); m.fit("WHOLE MILK", F_BLACK, 48, 220, 208, 240, cream); break;
    case 30: rays(m, 128, 196, 22, {0.92f, 0.60f, 0.08f}, {0.95f, 0.72f, 0.18f}); star(m, 128, 190, 48, 40, {0.90f, 0.40f, 0.03f}); star(m, 128, 190, 40, 9, {0.96f, 0.62f, 0.12f}); logo(m, "SUNNY-ISH", F_ROUND, 18, 50, 238, 104, {0.98f, 0.97f, 0.90f}, {0.95f, 0.90f, 0.72f}, {0.08f, 0.30f, 0.08f}, 0, 4); m.fit("ORANGE DRINK", F_BLACK, 50, 116, 206, 134, {0.08f, 0.30f, 0.08f}); break;
    case 31: m.fill({0.62f, 0.56f, 0.40f}); m.frame(8, 8, 248, 248, 5, red); m.fit("OLD", F_COPPER, 96, 36, 160, 58, ink); logo(m, "LAGER", F_BODONI, 30, 76, 226, 140, red, red * 0.75f, cream, 0, 2); m.line(40, 158, 216, 158, 2, ink); m.fit("SINCE LAST SUMMER", F_SERIF, 44, 176, 212, 194, ink); break;
    default: m.vgrad({0.70f, 0.60f, 0.30f}, {0.62f, 0.32f, 0.12f}); star(m, 128, 104, 66, 24, {0.78f, 0.62f, 0.18f}); m.rect(0, 150, C, C, {0.16f, 0.26f, 0.10f}); m.fit("LA SIESTA", F_SLAB, 22, 80, 234, 118, {0.36f, 0.05f, 0.03f}); m.fit("TEQUILA", F_SLAB, 50, 172, 206, 206, cream); small(m, "WORM SOLD SEPARATELY", 40, 220, 216, 232, cream * 0.8f); break;
    }
    if (k < 8) { star(m, 214, 226, 24, 14, yellow); m.fit(k & 1 ? ".99" : "NEW", F_BLACK, 196, 219, 232, 233, red); small(m, k < 4 ? "NET WT 6 OZ" : "NET WT 14 OZ", 12, 238, 70, 247, k == 5 ? ink : cream, -1); }
    // Foil creases and card, wear at the edges, colours that have hung under tubes for a while.
    f.rough = k >= 29 ? 0.55f : k >= 24 ? 0.34f : k >= 16 ? 0.24f : k < 4 ? 0.30f : k < 8 ? 0.48f : k < 12 ? 0.36f : 0.72f; Rng r(uint32_t(k) + 5);
    for (int y = 0; y < C; y++) for (int x = 0; x < C; x++) {
        const float u = x / float(C), v = y / float(C), e = std::min(std::min(u, 1 - u), std::min(v, 1 - v)); float h = 0;
        if (k < 4) { auto ridge = [&](float a, float b, uint32_t s) { return 1 - std::fabs(vnoise(a, b, 4096, s) - 0.5f) * 2; }; const float a = ridge(u * 7 + v * 3, v * 6 - u * 2, uint32_t(k) + 40), b = ridge(u * 15 - v * 4, v * 13 + u * 5, uint32_t(k) + 60); h = 7 * a * a + 2.6f * b * b; if (v < 0.05f || v > 0.95f) h = 1.6f * std::sin(y * 1.6f); }
        else h = 0.5f * vnoise(x * 0.5f, y * 0.5f, 4096, 77);
        f.h[size_t(y) * C + x] = h; V& c = m.p[size_t(y) * C + x].c; const float l = dot(c, {0.3f, 0.55f, 0.15f}); c = lerp(c, V{l, l * 0.98f, l * 0.92f}, 0.12f) * (0.92f + 0.10f * vnoise(x * 0.05f, y * 0.05f, 4096, 3)); if (k >= 4 && k < 8) c = mixv(c, {0.55f, 0.52f, 0.46f}, 0.5f * smooth(0.012f, 0.0f, e));
    }
}
}  // namespace

// Fills one tile: colour, normals and roughness.
void paintPacks(uint8_t* rgba, uint8_t* nrm, int first) {
    const int cell = TILE_SIZE / 4; std::vector<Front> all(16); for (int k = 0; k < 16; k++) paint(first + k, all[size_t(k)]);  // lettering is not made for several threads
    parallelFor(TILE_SIZE, 16, [&](int y) { for (int x = 0; x < TILE_SIZE; x++) {
        const Front& f = all[size_t(y / cell * 4 + x / cell)]; const int s = C / cell, i = x % cell * s, j = y % cell * s; vec3 c; float d[2] = {0, 0};
        for (int b = 0; b < s; b++) for (int a = 0; a < s; a++) c += f.m.p[size_t(j + b) * C + i + a].c * (1.f / float(s * s));
        auto H = [&](int a, int b) { return f.h[size_t(clampv(b, 0, C - 1)) * C + clampv(a, 0, C - 1)]; }; d[0] = clampv((H(i + 2, j) - H(i - 2, j)) * 0.55f, -1.2f, 1.2f); d[1] = clampv((H(i, j + 2) - H(i, j - 2)) * 0.55f, -1.2f, 1.2f);
        const float il = 1 / std::sqrt(d[0] * d[0] + d[1] * d[1] + 1); const size_t o = (size_t(y) * TILE_SIZE + x) * 4; auto q = [](float v) { return uint8_t(sat(v) * 255 + 0.5f); };
        rgba[o] = q(c.x); rgba[o + 1] = q(c.y); rgba[o + 2] = q(c.z); rgba[o + 3] = 128; nrm[o] = q(-d[0] * il * 0.5f + 0.5f); nrm[o + 1] = q(-d[1] * il * 0.5f + 0.5f); nrm[o + 2] = q(f.rough); nrm[o + 3] = 0;
    } });
}
