// The long weapons, sculpted: hard edges with the paint worn off, ribs, clamps, bolts and stencilled letters.
// Weapon space: x right, y up, the muzzle towards -z, the origin in the pistol grip.
#include "bodies.h"

namespace {
using V = vec3; using Part = Sculptor::Part; using Spot = Sculptor::Spot;
float len2(float x, float y) { return std::sqrt(x * x + y * y); }
float ease(float t) { return t * t * (3 - 2 * t); }
float slab(V p, V c, V half, float round) { const V q = p - c; const V d{std::fabs(q.x) - half.x + round, std::fabs(q.y) - half.y + round, std::fabs(q.z) - half.z + round}; return length(vmax(d, {0, 0, 0})) + std::min(std::max({d.x, d.y, d.z}), 0.f) - round; }
// Flat-ended rod along z between z0 and z1, with a rounded rim. rad: distance from its axis.
float rod(float rad, float z, float z0, float z1, float r, float round) { const float a = rad - r + round, b = std::fabs(z - (z0 + z1) * 0.5f) - (z1 - z0) * 0.5f + round; return len2(std::max(a, 0.f), std::max(b, 0.f)) + std::min(std::max(a, b), 0.f) - round; }
float weld(float a, float b, float k) { const float h = std::max(k - std::fabs(a - b), 0.f) / k; return std::min(a, b) - h * h * k * 0.25f; }
float cut(float a, float b, float k) { return -weld(-a, b, k); }  // a without b
float bolt(V p, V c, V n, float r, float h) { const V q = p - c; const float up = dot(q, n), out = length(q - n * up); return std::max(out - r, std::fabs(up) - h) * 0.9f; }

// Stencil letters as strokes on a grid 4 wide and 6 high. Distance in grid steps to the nearest stroke.
float stencil(const char* text, float x, float y) {
    struct Glyph { char c; const char* s; };  // pairs of corners, each a column 0..4 and a row 0..6
    static const Glyph G[] = {{'A', "00040426264444400343"}, {'B', "0006063636454544443303333342424141303000"}, {'C', "460606000040"}, {'E', "4606060000400333"}, {'H', "000640460343"}, {'K', "000603460340"}, {'L', "06000040"}, {'M', "0006062323464640"}, {'P', "0006064646434303"}, {'R', "00060646464343032340"}, {'S', "46060603034343404000"}, {'T', "06462620"}, {'8', "00060646464040000343"}, {'4', "260202423034"}, {'-', "1333"}, {'1', "05262620"}, {'2', "06464643430303000040"}, {'X', "00460640"}};
    float best = 9; for (int i = 0; text[i]; i++) {
        const float u = x - float(i) * 5.6f; if (u < -2 || u > 6) continue; for (auto& g : G) if (g.c == text[i]) { const std::string s = g.s; for (size_t k = 0; k + 3 < s.size(); k += 4) { const float ax = float(s[k] - '0'), ay = float(s[k + 1] - '0'), bx = float(s[k + 2] - '0') - ax, by = float(s[k + 3] - '0') - ay, l = bx * bx + by * by; if (l < 0.01f) continue; const float t = sat(((u - ax) * bx + (y - ay) * by) / l); best = std::min(best, len2(u - ax - bx * t, y - ay - by * t)); } }
    }
    return best;
}
// Paint over metal: chipped where edges catch, scratched, dusty in the corners.
V worn(const Spot& s, V paint, V bare, float wear) {
    const float n = fbm3(s.p * 46, 4, 3), f = fbm3(s.p * 190, 3, 5), big = fbm3(s.p * 9, 3, 7); const float edge = smooth(0.42f, 0.95f, s.cav * (0.25f + 1.5f * n) * wear), chip = smooth(0.70f, 0.75f, n * 0.62f + f * 0.38f + 0.10f * edge) * wear * smooth(0.02f, 0.16f, s.cav);
    const float scratch = smooth(0.965f, 0.985f, noise3({s.p.x * 420 + s.p.y * 300, s.p.y * 420, s.p.z * 26}, 11)) * wear * 0.5f; V c = paint * (0.78f + 0.30f * big + 0.16f * (f - 0.5f)); c = lerp(c, V{0.115f, 0.100f, 0.080f}, 0.22f * smooth(0.f, -0.35f, s.cav) + 0.10f * smooth(0.45f, 0.75f, big));
    return lerp(c, bare * (0.7f + 0.5f * f), sat(std::max({edge * 0.75f, chip * 0.8f, scratch * 0.45f})));
}
// Signed distance to a closed outline in the side view: u forward, v up.
float outline(const std::vector<vec2>& o, float u, float v) {
    float d = 1e9f; bool in = false; for (size_t i = 0, j = o.size() - 1; i < o.size(); j = i++) { const float ax = o[j].x, ay = o[j].y, bx = o[i].x - ax, by = o[i].y - ay, t = sat(((u - ax) * bx + (v - ay) * by) / (bx * bx + by * by)); d = std::min(d, len2(u - ax - bx * t, v - ay - by * t)); if ((o[i].y > v) != (o[j].y > v) && u < (o[j].x - o[i].x) * (v - o[i].y) / (o[j].y - o[i].y) + o[i].x) in = !in; }
    return in ? -d : d;
}
// That outline with a thickness and round edges.
float plank(const std::vector<vec2>& o, V p, float half, float round) { const float a = outline(o, -p.z, p.y) + round, b = std::fabs(p.x) - half + round; return len2(std::max(a, 0.f), std::max(b, 0.f)) + std::min(std::max(a, b), 0.f) - round; }
V walnut(V p) { const float w = 0.010f * fbm3(p * 14, 2, 53), g = fbm3({(p.x + w) * 210, (p.y + w) * 210, p.z * 11}, 3, 51), f = noise3({p.x * 900, p.y * 900, p.z * 40}, 57), big = fbm3({p.x * 30, p.y * 30, p.z * 5}, 2, 59); return lerp(V{0.040f, 0.017f, 0.008f}, V{0.150f, 0.066f, 0.026f}, sat(1.5f * g - 0.25f)) * (0.72f + 0.38f * f) * (0.75f + 0.5f * big); }
}  // namespace

SculptMesh launcherBody() {
    mat4 b[1]; Sculptor o(b, 1); constexpr float AX = 0.105f;  // height of the tube
    // the tube with its ribbed heat guard
    Part& t = o.part(T_PLASTIC_BLACK, 7, 0.0012f); t.box(0, {0, AX, 0}, {0.066f, 0.066f, 0.445f}, 0);
    t.shape = [](V p) {
        const float y = p.y - AX, r = len2(p.x, y), z = p.z; float d = rod(r, z, -0.440f, 0.425f, 0.0525f, 0.002f);
        const float rib = 0.0585f + 0.0016f * clampv(2.2f * std::sin(z * 2 * PI / 0.0135f), -1.f, 1.f); d = weld(d, rod(r, z, -0.305f, -0.105f, rib, 0.002f), 0.003f);       // heat guard
        d = weld(d, rod(r, z, 0.110f, 0.300f, 0.0555f, 0.003f), 0.003f); for (float a : {-1.75f, 1.75f}) d = weld(d, slab({p.x * std::cos(a) + y * std::sin(a), y * std::cos(a) - p.x * std::sin(a), z}, {0, 0.0550f, 0.205f}, {0.0045f, 0.0035f, 0.080f}, 0.002f), 0.003f);  // thicker chamber with two stiffening bars
        d = cut(d, rod(r, z, -0.60f, -0.400f, 0.0462f, 0.001f), 0.002f); const float dent = length(V{p.x + 0.030f, y - 0.052f, (z - 0.055f) * 0.7f}) - 0.0170f; return cut(d, dent, 0.010f); };
    t.paint = [](const Spot& s) {
        const float y = s.p.y - AX, r = len2(s.p.x, y), a = std::atan2(-s.p.x, y), arc = a * 0.0525f; V c{0.070f, 0.075f, 0.040f}; float wear = 1;
        if (r < 0.0500f) return V{0.012f, 0.012f, 0.012f} * (0.6f + 0.8f * fbm3(s.p * 40, 3, 9));  // inside
        const float spray = 0.22f * (fbm3(s.p * 260, 2, 21) - 0.5f);
        auto text = [&](const char* w, float z0, float a0, float size, V ink) { const float d = stencil(w, (s.p.z - z0) / size, (a0 - arc) / size + 3) + spray; c = lerp(ink, c, smooth(0.40f, 0.62f, d)); };
        if (s.p.z > -0.400f && s.p.z < -0.378f) c = lerp(c, V{0.42f, 0.27f, 0.025f}, smooth(0.30f, 0.45f, fbm3(s.p * 60, 3, 23) + 0.15f)); if (s.p.z > -0.372f && s.p.z < -0.366f) c = V{0.30f, 0.045f, 0.025f};
        text("84MM", -0.066f, 0.0330f, 0.0031f, {0.40f, 0.36f, 0.22f}); text("BACK", 0.116f, 0.0120f, 0.0029f, {0.46f, 0.30f, 0.035f}); text("BLAST", 0.116f, 0.0360f, 0.0029f, {0.46f, 0.30f, 0.035f});
        if (s.p.z > 0.330f && s.p.z < 0.400f) c = std::fmod(s.p.z * 1.0f + arc + 1, 0.030f) < 0.015f ? V{0.42f, 0.27f, 0.025f} : V{0.020f, 0.020f, 0.018f};
        return worn(s, c, {0.20f, 0.19f, 0.17f}, wear); };
    // clamps, blast cone, sight bracket, sling loops: bare dark steel
    Part& m = o.part(T_GUNMETAL, 5, 0.0019f); m.box(0, {-0.012f, AX + 0.010f, 0.02f}, {0.090f, 0.092f, 0.500f}, 0);
    m.shape = [](V p) {
        const float y = p.y - AX, r = len2(p.x, y), z = p.z; float d = 1; for (float c : {-0.330f, -0.080f, 0.088f, 0.320f}) { d = std::min(d, rod(r, z, c - 0.0085f, c + 0.0085f, 0.0600f, 0.0015f)); d = weld(d, slab(p, {-0.0410f, AX - 0.0500f, c}, {0.0130f, 0.0100f, 0.0085f}, 0.002f), 0.003f); d = std::min(d, bolt(p, {-0.0545f, AX - 0.0500f, c}, {1, 0, 0}, 0.0048f, 0.0030f)); }
        const float cone = lerp(0.0540f, 0.0740f, smooth(0.422f, 0.482f, z)); float f = rod(r, z, 0.420f, 0.488f, cone, 0.002f) * 0.9f; f = cut(f, rod(r, z, 0.4285f, 0.60f, cone - 0.0055f, 0.001f) * 0.9f, 0.002f); d = std::min(d, f);
        d = std::min(d, slab(p, {-0.0660f, AX + 0.0230f, -0.100f}, {0.0110f, 0.0060f, 0.0450f}, 0.002f)); d = weld(d, slab(p, {-0.0600f, AX + 0.0300f, -0.100f}, {0.0040f, 0.0120f, 0.0380f}, 0.002f), 0.003f);  // arm that carries the sight
        d = std::min(d, slab(p, {0, AX + 0.0605f, -0.1f}, {0.0090f, 0.0045f, 0.0950f}, 0.0015f)); for (int i = 0; i < 9; i++) d = cut(d, slab(p, {0, AX + 0.0665f, -0.180f + 0.020f * i}, {0.02f, 0.0032f, 0.0040f}, 0.0005f), 0.001f);  // rail on top
        const V l = p - V{-0.0440f, AX - 0.0640f, 0.088f}; const float ring = len2(l.x, l.y); d = std::min(d, len2(ring - 0.0110f, l.z) - 0.0021f); const V k = p - V{-0.0440f, AX - 0.0640f, 0.320f}; d = std::min(d, len2(len2(k.x, k.y) - 0.0110f, k.z) - 0.0021f); return d; };
    m.paint = [](const Spot& s) { const float r = len2(s.p.x, s.p.y - AX); V c{0.019f, 0.0195f, 0.021f}; if (s.p.z > 0.425f) c = lerp(c, V{0.017f, 0.013f, 0.011f}, 0.8f) * (r < 0.066f ? 0.45f : 1.f); return worn(s, c, {0.125f, 0.122f, 0.115f}, 1.0f); };
    // rubber muzzle ring, sight with its hood, shoulder pad, firing cable
    Part& q = o.part(T_PLASTIC_BLACK, 9, 0.0017f); q.box(0, {-0.010f, AX + 0.005f, -0.03f}, {0.092f, 0.110f, 0.460f}, 0);
    q.shape = [](V p) {
        const float y = p.y - AX, r = len2(p.x, y), z = p.z; float d = rod(r, z, -0.482f, -0.428f, 0.0640f - 0.0022f * (std::fabs(std::fmod(std::fabs(z) * 1000, 14.f) - 7) < 2.2f ? 1.f : 0.f), 0.006f); d = cut(d, rod(r, z, -0.60f, -0.380f, 0.0470f, 0.001f), 0.004f);
        float s = slab(p, {-0.0740f, AX + 0.0450f, -0.115f}, {0.0205f, 0.0200f, 0.0550f}, 0.006f); s = weld(s, rod(len2(p.x + 0.0740f, y - 0.0450f), z, -0.186f, -0.160f, 0.0185f, 0.002f), 0.004f); s = weld(s, rod(len2(p.x + 0.0740f, y - 0.0450f), z, -0.070f, -0.030f, 0.0160f - 0.0010f * (std::sin(z * 900) > 0.3f), 0.003f), 0.004f);
        s = cut(s, rod(len2(p.x + 0.0740f, y - 0.0450f), z, -0.30f, -0.178f, 0.0150f, 0.001f), 0.002f); s = cut(s, rod(len2(p.x + 0.0740f, y - 0.0450f), z, -0.037f, 0.2f, 0.0118f, 0.001f), 0.002f); s = std::min(s, bolt(p, {-0.0740f, AX + 0.0670f, -0.110f}, {0, 1, 0}, 0.0085f, 0.0042f)); d = std::min(d, s);
        d = std::min(d, std::max(rod(r, z, 0.155f, 0.265f, 0.0660f, 0.005f), y + 0.022f));  // pad under the chamber
        const float a = std::atan2(-p.x, -y), sag = 0.010f * std::sin(clampv((z + 0.30f) / 0.37f, 0.f, 1.f) * PI * 3); if (z > -0.02f && z < 0.44f) d = std::min(d, (len2((a - 1.05f) * 0.058f - sag, r - 0.0565f) - 0.0033f) * 0.85f); return d; };
    q.paint = [](const Spot& s) { const float n = fbm3(s.p * 60, 3, 31); if (s.p.x < -0.052f && s.p.y > AX + 0.055f && s.p.y < AX + 0.075f && s.p.z < -0.098f && s.p.z > -0.122f) return V{0.16f, 0.15f, 0.12f} * (0.8f + 0.4f * n); return lerp(V{0.021f, 0.021f, 0.022f} * (0.75f + 0.5f * n), V{0.075f, 0.070f, 0.062f}, 0.55f * smooth(0.15f, 0.5f, s.cav * (0.5f + n))); };
    return o.build();
}

SculptMesh rotaryBody() {
    mat4 b[1]; Sculptor o(b, 1); constexpr float AX = 0.098f;  // height of the barrels
    Part& m = o.part(T_GUNMETAL, 5, 0.0018f); m.box(0, {-0.006f, 0.125f, 0.035f}, {0.072f, 0.088f, 0.250f}, 0);
    m.shape = [](V p) {
        const float r = len2(p.x, p.y - AX), z = p.z, side = std::fabs(p.x); float d = slab(p, {0, 0.098f, 0.022f}, {0.0420f, 0.0500f, 0.176f}, 0.007f);
        d = cut(d, slab({side, p.y, z}, {0.0440f, 0.070f, 0.020f}, {0.0045f, 0.0125f, 0.150f}, 0.002f), 0.003f);                                     // a long step along the lower edge
        float lid = slab(p, {0, 0.1490f, 0.010f}, {0.0345f, 0.0080f, 0.1250f}, 0.0035f); for (int i = 0; i < 6; i++) lid = weld(lid, slab(p, {0, 0.1575f, -0.085f + 0.034f * i}, {0.0290f, 0.0026f, 0.0050f}, 0.0018f), 0.003f); d = weld(d, lid, 0.0025f);
        d = std::min(d, rod(len2(p.x + 0.0400f, p.y - 0.1485f), z, -0.105f, 0.125f, 0.0052f - 0.0014f * (std::fabs(std::fmod(z + 1, 0.046f) - 0.023f) < 0.0016f), 0.001f));   // hinge of the lid
        float feed = slab(p, {-0.0470f, 0.1120f, -0.045f}, {0.0150f, 0.0270f, 0.0450f}, 0.004f); feed = cut(feed, slab(p, {-0.0640f, 0.1110f, -0.045f}, {0.0110f, 0.0170f, 0.0310f}, 0.002f), 0.002f); d = weld(d, feed, 0.003f);                    // where the belt goes in
        for (int i = 0; i < 6; i++) d = cut(d, slab({side, p.y, z}, {0.0430f, 0.1130f, 0.052f + 0.0165f * i}, {0.0065f, 0.0170f, 0.0040f}, 0.002f), 0.0015f);  // cooling slots
        for (float y : {0.0850f, 0.1360f}) for (float c : {0.036f, 0.150f}) d = std::min(d, bolt({side, p.y, z}, {0.0425f, y, c}, {1, 0, 0}, 0.0046f, 0.0028f));
        float ring = rod(r, z, -0.212f, -0.146f, 0.0540f, 0.003f); ring = cut(ring, rod(std::fabs(r - 0.0540f), z, -0.186f, -0.174f, 0.0035f, 0.001f), 0.001f); d = weld(d, ring, 0.004f); d = cut(d, rod(r, z, -0.30f, -0.206f, 0.0440f, 0.001f), 0.002f);
        for (int i = 0; i < 8; i++) { const float a = i * PI / 4 + 0.39f; d = std::min(d, bolt(p, {0.0490f * std::cos(a), AX + 0.0490f * std::sin(a), -0.2125f}, {0, 0, 1}, 0.0032f, 0.0022f)); }
        float motor = rod(r, z, 0.190f, 0.268f, 0.0410f - 0.0030f * (std::sin(z * 2 * PI / 0.0095f) > 0 && z > 0.205f && z < 0.255f), 0.003f); d = weld(d, motor, 0.004f);
        for (float c : {-0.062f, 0.092f}) { d = weld(d, slab(p, {0, 0.1780f, c}, {0.0085f, 0.0270f, 0.0085f}, 0.003f), 0.006f); } return d; };
    m.paint = [](const Spot& s) {
        V c{0.0165f, 0.017f, 0.0185f}; const float side = -s.p.x; if (s.p.z > -0.172f && s.p.z < -0.156f && len2(s.p.x, s.p.y - AX) > 0.0520f) c = std::fmod(std::atan2(s.p.x, s.p.y - AX) + 7, 0.42f) < 0.21f ? V{0.20f, 0.125f, 0.012f} : V{0.010f, 0.010f, 0.010f};
        if (side > 0.0385f && s.p.z > 0.02f) { const float d = stencil("M-88", (s.p.z - 0.062f) / 0.0025f, (s.p.y - 0.0620f) / 0.0025f) + 0.35f * (fbm3(s.p * 260, 2, 21) - 0.5f); c = lerp(V{0.16f, 0.155f, 0.135f}, c, smooth(0.50f, 0.78f, d)); }
        if (side > 0.0560f) c = c * 0.7f; return worn(s, c, {0.135f, 0.132f, 0.126f}, 1.0f); };
    // rubber sleeve on the handle, cable from the motor
    Part& q = o.part(T_PLASTIC_BLACK, 9, 0.0017f); q.box(0, {-0.012f, 0.150f, 0.10f}, {0.070f, 0.080f, 0.190f}, 0);
    q.shape = [](V p) {
        const float r = len2(p.x, p.y - 0.2050f); float d = rod(r, p.z, -0.082f, 0.112f, 0.0118f + 0.0011f * clampv(2 * std::sin(p.z * 2 * PI / 0.0085f), -1.f, 1.f) * (p.z > -0.045f && p.z < 0.075f ? 1.f : 0.f), 0.004f);
        const float t = sat((p.z - 0.060f) / 0.170f), y = lerp(0.052f, 0.086f, ease(t)), x = -0.0465f + 0.010f * ease(sat((t - 0.72f) / 0.28f)); if (p.z > 0.055f && p.z < 0.236f) d = std::min(d, (len2(p.x - x, p.y - y) - 0.0042f) * 0.9f); return d; };
    q.paint = [](const Spot& s) { const float n = fbm3(s.p * 60, 3, 31); if (s.p.y < 0.12f) return V{0.115f, 0.020f, 0.014f} * (0.7f + 0.6f * n); return lerp(V{0.020f, 0.020f, 0.021f} * (0.75f + 0.5f * n), V{0.070f, 0.066f, 0.060f}, 0.5f * smooth(0.15f, 0.5f, s.cav * (0.5f + n))); };
    return o.build();
}

SculptMesh pumpGunBody() {  // everything of the shotgun but its barrel, tube and slide
    mat4 b[1]; Sculptor o(b, 1); static const std::vector<vec2> FRAME{{-0.112f, 0.036f}, {0.124f, 0.034f}, {0.133f, 0.044f}, {0.133f, 0.094f}, {0.112f, 0.1065f}, {-0.058f, 0.1065f}, {-0.092f, 0.098f}, {-0.112f, 0.082f}},
        STOCK{{-0.106f, 0.040f}, {-0.103f, 0.081f}, {-0.150f, 0.066f}, {-0.200f, 0.062f}, {-0.360f, 0.056f}, {-0.372f, 0.046f}, {-0.372f, -0.074f}, {-0.360f, -0.078f}, {-0.170f, 0.000f}, {-0.110f, -0.026f}, {-0.066f, -0.042f}, {-0.034f, -0.044f}, {-0.026f, -0.030f}, {-0.040f, 0.006f}, {-0.030f, 0.036f}};
    Part& m = o.part(T_GUNMETAL, 5, 0.0013f); m.box(0, {0, 0.065f, -0.250f}, {0.026f, 0.070f, 0.390f}, 0);
    m.shape = [](V p) {
        const float z = p.z, side = std::fabs(p.x), top = smooth(0.074f, 0.092f, p.y); float d = plank(FRAME, p, 0.0208f, lerp(0.0045f, 0.0135f, top));
        d = cut(d, slab({side, p.y, z}, {0.0222f, 0.0690f, -0.012f}, {0.0022f, 0.0165f, 0.066f}, 0.002f), 0.001f);  // a shallow field on each side
        d = cut(d, slab(p, {0.0200f, 0.0840f, -0.052f}, {0.0090f, 0.0115f, 0.0400f}, 0.003f), 0.0015f); d = std::min(d, slab(p, {0.0125f, 0.0840f, -0.052f}, {0.0060f, 0.0098f, 0.0370f}, 0.003f));  // port and the bolt in it
        for (int i = -3; i <= 3; i++) d = cut(d, slab(p, {0.0022f * i, 0.1070f, 0.0f}, {0.00055f, 0.0011f, 0.095f}, 0.0003f) * 0.9f, 0.0005f);  // lines cut along the top against glare
        for (V c : {V{0.0204f, 0.0460f, 0.030f}, V{0.0204f, 0.0460f, -0.086f}}) { d = cut(d, bolt({side, p.y, z}, c, {1, 0, 0}, 0.0040f, 0.0010f), 0.0005f); d = std::min(d, bolt({side, p.y, z}, c, {1, 0, 0}, 0.0033f, 0.0012f)); }
        const float u = -z, v = p.y; float guard = std::max(std::fabs(outline({{0.012f, 0.040f}, {0.014f, 0.010f}, {0.030f, -0.001f}, {0.066f, 0.0f}, {0.082f, 0.012f}, {0.088f, 0.040f}}, u, v)) - 0.0021f, side - 0.0060f) * 0.85f; if (v > 0.0385f) guard = 1; d = weld(d, guard, 0.003f); d = std::min(d, bolt({side, p.y, z}, {0.0062f, 0.0330f, -0.004f}, {1, 0, 0}, 0.0045f, 0.0075f));
        const float y = p.y - 0.0985f; float rib = slab(p, {0, 0.1003f, -0.3750f}, {0.0036f, 0.0011f, 0.2460f}, 0.0006f); if (std::fabs(z + 0.375f) < 0.246f) rib = std::min(rib, slab({p.x, p.y, std::fmod(-z + 0.005f, 0.0360f) - 0.0180f}, {0, 0.0970f, 0}, {0.0016f, 0.0040f, 0.0042f}, 0.0005f)); (void)y; return std::min(d, rib); };
    m.paint = [](const Spot& s) {
        V c{0.0155f, 0.0160f, 0.0180f}; if (s.p.x > 0.0100f && s.p.y > 0.073f && s.p.y < 0.095f && s.p.z < -0.014f && s.p.z > -0.090f && std::fabs(s.p.x) < 0.0192f) c = V{0.10f, 0.10f, 0.102f};
        if (s.p.x < -0.0180f) { const float ink = std::min(stencil("12 M-88", (s.p.z + 0.066f) / 0.0021f, (s.p.y - 0.0640f) / 0.0021f), 9.f); c = lerp(V{0.075f, 0.073f, 0.066f}, c, smooth(0.35f, 0.60f, ink)); }
        return worn(s, c, {0.070f, 0.068f, 0.064f}, 0.9f); };
    Part& w = o.part(T_PLASTIC_BLACK, 8, 0.0015f); w.box(0, {0, -0.010f, 0.200f}, {0.030f, 0.100f, 0.185f}, 0);
    w.shape = [](V p) { const float back = smooth(0.10f, 0.30f, p.z), half = lerp(0.0168f, 0.0215f, back); float d = plank(STOCK, p, half, half * 0.82f); d = cut(d, std::fabs(p.z - 0.350f) - 0.0008f, 0.0008f); return d; };
    w.bump = [](V p) { const float in = smooth(0.062f, 0.070f, p.z) * (1 - smooth(0.128f, 0.136f, p.z)) * smooth(0.034f, 0.028f, p.y); if (in <= 0) return 0.f; const float a = std::fabs(std::sin((p.z + p.y * 1.7f) * PI / 0.0046f)), c = std::fabs(std::sin((p.z - p.y * 1.7f) * PI / 0.0046f)); return -0.0009f * in * (1 - smooth(0.f, 0.55f, std::min(a, c))); };  // checkered grip
    w.paint = [](const Spot& s) { if (s.p.z > 0.350f) return V{0.020f, 0.019f, 0.018f} * (0.7f + 0.6f * fbm3(s.p * 90, 2, 61)); V c = walnut(s.p) * (1 + 0.7f * s.cav); return lerp(c, V{0.21f, 0.115f, 0.055f}, 0.7f * smooth(0.45f, 0.9f, s.cav * (0.3f + 1.3f * fbm3(s.p * 46, 3, 63)))); };
    return o.build();
}

SculptMesh pumpGunSlide() {
    mat4 b[1]; Sculptor o(b, 1); Part& w = o.part(T_PLASTIC_BLACK, 8, 0.0013f); w.box(0, {0, 0.049f, -0.349f}, {0.031f, 0.034f, 0.105f}, 0);
    w.shape = [](V p) {
        const float fwd = -p.z, x = p.x / 1.08f, y = p.y - 0.0500f, r = len2(x, y * (y > 0 ? 1.12f : 0.98f)), swell = 0.0262f - 0.0016f * smooth(0.300f, 0.350f, fwd) * smooth(0.400f, 0.350f, fwd); float d = rod(r, p.z, -0.446f, -0.254f, swell, 0.0070f);
        if (fwd > 0.274f && fwd < 0.424f) d += 0.0021f * (1 - smooth(0.f, 0.42f, std::fabs(std::fmod(fwd - 0.274f, 0.0125f) / 0.0125f - 0.5f) * 2)) * smooth(0.012f, 0.004f, y) * smooth(0.274f, 0.282f, fwd) * smooth(0.424f, 0.416f, fwd);
        d = cut(d, slab(p, {0, 0.0860f, -0.350f}, {0.0150f, 0.0190f, 0.2f}, 0.004f), 0.002f); return cut(d, rod(len2(p.x, p.y - 0.052f), p.z, -0.50f, -0.20f, 0.0134f, 0.001f), 0.001f); };
    w.paint = [](const Spot& s) { V c = walnut(s.p + V{0.03f, 0.2f, 0}) * (s.cav < 0 ? 1 + 0.6f * s.cav : 1 + 0.4f * s.cav); return lerp(c, V{0.21f, 0.115f, 0.055f}, 0.7f * smooth(0.45f, 0.9f, s.cav * (0.3f + 1.3f * fbm3(s.p * 46, 3, 63)))); };
    Part& m = o.part(T_GUNMETAL, 5, 0.0014f); m.box(0, {0, 0.050f, -0.190f}, {0.016f, 0.010f, 0.075f}, 0); m.shape = [](V p) { return slab({std::fabs(p.x), p.y, p.z}, {0.0132f, 0.0500f, -0.192f}, {0.0014f, 0.0062f, 0.068f}, 0.0006f); }; m.paint = [](const Spot& s) { return worn(s, {0.030f, 0.030f, 0.032f}, {0.13f, 0.127f, 0.12f}, 1.3f); };
    return o.build();
}

SculptMesh shrinkBody() {  // the housing; the gas cell, the coils and the emitter stay loose, they glow
    mat4 b[1]; Sculptor o(b, 1); constexpr float CY = 0.140f; static const std::vector<vec2> CASE{{-0.150f, 0.054f}, {-0.112f, 0.043f}, {0.188f, 0.043f}, {0.205f, 0.056f}, {0.205f, 0.098f}, {0.150f, 0.1125f}, {-0.100f, 0.1125f}, {-0.150f, 0.094f}};
    Part& h = o.part(T_PLASTIC_BLACK, 7, 0.0015f); h.box(0, {0, 0.079f, -0.028f}, {0.034f, 0.040f, 0.182f}, 0);
    h.shape = [](V p) {
        const float side = std::fabs(p.x), z = p.z; float d = plank(CASE, p, 0.0305f, 0.0075f); d = cut(d, slab({side, p.y, z}, {0.0325f, 0.0790f, -0.066f}, {0.0036f, 0.0220f, 0.1010f}, 0.003f), 0.002f);  // sunk side panels
        for (int i = 0; i < 7; i++) d = cut(d, slab({side, p.y - (z + 0.110f) * 0.0f, z}, {0.0300f, 0.0790f, -0.078f - 0.0125f * i}, {0.0080f, 0.0145f, 0.0032f}, 0.0022f), 0.0012f);  // air slots
        for (float c : {0.062f, 0.063f}) d = cut(d, std::fabs(z - c) - 0.0006f, 0.0008f); return cut(d, slab(p, {0, 0.1150f, -0.010f}, {0.0165f, 0.0050f, 0.094f}, 0.002f), 0.002f); };
    h.paint = [](const Spot& s) {
        V c{0.052f, 0.057f, 0.052f}; const float side = std::fabs(s.p.x), n = 0.22f * (fbm3(s.p * 260, 2, 21) - 0.5f); if (s.p.z > 0.0626f && s.p.z < 0.150f && s.p.y > 0.060f && s.p.y < 0.096f && side > 0.029f) c = std::fmod(s.p.z + s.p.y + 1, 0.026f) < 0.013f ? V{0.34f, 0.205f, 0.018f} : V{0.015f, 0.015f, 0.014f};
        if (s.p.x < -0.026f && s.p.z < 0.045f && s.p.z > -0.060f) { const float d = stencil("X-88", (s.p.z + 0.044f) / 0.0036f, (s.p.y - 0.0685f) / 0.0036f) + n; c = lerp(V{0.36f, 0.34f, 0.27f}, c, smooth(0.42f, 0.66f, d)); }
        return worn(s, c, {0.20f, 0.195f, 0.18f}, 1.0f); };
    // caps and saddles of the cell, a gauge, bolts
    Part& m = o.part(T_GUNMETAL, 5, 0.0012f); m.box(0, {0, 0.128f, -0.010f}, {0.035f, 0.044f, 0.170f}, 0);
    m.shape = [](V p) {
        const float r = len2(p.x, p.y - CY), z = p.z, side = std::fabs(p.x), a = std::atan2(p.x, p.y - CY); float d = rod(r, z, 0.074f, 0.106f, 0.0262f - 0.0012f * (std::sin(a * 30) > 0 && z > 0.080f && z < 0.100f), 0.002f); d = cut(d, rod(r, z, 0.0995f, 0.2f, 0.0205f, 0.001f), 0.0015f); d = std::min(d, rod(r, z, 0.09f, 0.1050f, 0.0072f, 0.0015f)); d = cut(d, slab(p, {0, CY, 0.1060f}, {0.0052f, 0.0011f, 0.0020f}, 0.0003f), 0.0004f);
        for (int i = 0; i < 5; i++) { const float t = i * 2 * PI / 5 + 0.3f; d = std::min(d, bolt(p, {0.0144f * std::cos(t), CY + 0.0144f * std::sin(t), 0.1000f}, {0, 0, 1}, 0.0026f, 0.0022f)); } d = std::min(d, rod(r, z, -0.100f, -0.078f, 0.0258f, 0.002f));
        for (float c : {-0.085f, 0.004f, 0.084f}) d = weld(d, slab(p, {0, 0.1150f, c}, {0.0225f, 0.0050f, 0.0085f}, 0.002f), 0.003f); d = std::min(d, std::max(std::fabs(r - 0.0243f) - 0.0014f, std::fabs(z - 0.004f) - 0.0060f));
        const V n = normalize(V{0, 0.94f, 0.342f}), g = p - V{0, 0.1085f, 0.1270f}; const float up = dot(g, n), out = length(g - n * up); float dial = std::max(out - 0.0165f, std::fabs(up) - 0.0065f); dial = cut(dial, std::max(out - 0.0136f, 0.0035f - up), 0.0008f); d = std::min(d, dial);
        for (float c : {0.140f, 0.056f, -0.180f}) for (float y : {0.0560f, 0.0980f}) d = std::min(d, bolt({side, p.y, z}, {0.0306f, y - (c > 0.1f && y > 0.09f ? 0.012f : 0.f), c}, {1, 0, 0}, 0.0034f, 0.0020f)); return d; };
    m.paint = [](const Spot& s) {
        const V n = normalize(V{0, 0.94f, 0.342f}), g = s.p - V{0, 0.1085f, 0.1270f}; const float up = dot(g, n); const V flat = g - n * up; const float out = length(flat);
        if (out < 0.0132f && up > 0 && up < 0.0050f) { const float a = std::atan2(flat.x, -flat.z), tick = std::fabs(std::fmod(a + 10, 0.42f) - 0.21f); if (out < 0.0022f) return V{0.02f, 0.02f, 0.02f}; if (std::fabs(a - 0.55f) * out < 0.0007f && std::fabs(a) < 2 && out < 0.0110f) return V{0.36f, 0.030f, 0.015f}; if (a > 0.95f && a < 2.2f && out > 0.0085f && out < 0.0110f) return V{0.30f, 0.045f, 0.025f}; if (out > 0.0092f && out < 0.0124f && tick < 0.055f && std::fabs(a) < 2.4f) return V{0.02f, 0.02f, 0.02f}; return V{0.33f, 0.315f, 0.25f}; }
        return worn(s, {0.0175f, 0.0180f, 0.0195f}, {0.130f, 0.127f, 0.120f}, 1.1f); };
    return o.build();
}
