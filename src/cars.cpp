#include "cars.h"
#include "photo.h"

namespace {
struct Spec {
    float L, W, belt, roof, tumble, bowF, bowR, wheel;  // half length, half width, window line, roof, how much the sides lean in, curve of nose and tail
    std::vector<vec2> low, cab;                          // side view, (z, y)
    std::vector<vec2> panes;                             // side windows, z from..to
    std::vector<float> doors;                            // shut lines
    float f0, r0;                                        // foot of the windscreen and of the rear window
    bool boxy, bed;
};
const Spec& spec(int s) {
    static const Spec S[CAR_SHAPES] = {
        // four-door sedan
        {2.42f, 0.90f, 0.92f, 1.41f, 0.215f, 0.150f, 0.090f, 0.325f,
         {{-2.36f, 0.30f}, {-2.39f, 0.52f}, {-2.36f, 0.66f}, {-2.26f, 0.735f}, {-1.80f, 0.79f}, {-0.96f, 0.875f}, {1.52f, 0.90f}, {2.20f, 0.875f}, {2.36f, 0.82f}, {2.39f, 0.56f}, {2.34f, 0.32f}, {2.0f, 0.24f}, {-2.0f, 0.23f}},
         {{-1.02f, 0.84f}, {-0.36f, 1.315f}, {-0.16f, 1.365f}, {0.30f, 1.385f}, {0.78f, 1.360f}, {0.98f, 1.300f}, {1.60f, 0.84f}}, {{-0.80f, 0.12f}, {0.19f, 0.98f}, {1.03f, 1.30f}}, {-0.80f, 0.155f, 1.06f}, -1.00f, 1.56f, false, false},
        // station wagon
        {2.44f, 0.90f, 0.92f, 1.44f, 0.190f, 0.150f, 0.060f, 0.325f,
         {{-2.36f, 0.30f}, {-2.39f, 0.52f}, {-2.36f, 0.66f}, {-2.26f, 0.735f}, {-1.80f, 0.79f}, {-0.96f, 0.875f}, {2.30f, 0.90f}, {2.38f, 0.80f}, {2.40f, 0.56f}, {2.36f, 0.32f}, {2.0f, 0.24f}, {-2.0f, 0.23f}},
         {{-1.02f, 0.84f}, {-0.36f, 1.335f}, {-0.16f, 1.390f}, {0.40f, 1.410f}, {1.80f, 1.395f}, {1.95f, 1.350f}, {2.33f, 0.84f}}, {{-0.80f, 0.12f}, {0.19f, 0.98f}, {1.06f, 1.98f}}, {-0.80f, 0.155f, 1.06f}, -1.00f, 2.32f, false, false},
        // panel van
        {2.42f, 0.94f, 1.12f, 2.05f, 0.110f, 0.110f, 0.030f, 0.335f,
         {{-2.36f, 0.32f}, {-2.39f, 0.60f}, {-2.36f, 0.86f}, {-2.24f, 0.97f}, {-1.80f, 1.08f}, {2.36f, 1.10f}, {2.38f, 0.60f}, {2.36f, 0.34f}, {2.0f, 0.28f}, {-2.0f, 0.27f}},
         {{-1.86f, 1.02f}, {-1.16f, 1.88f}, {-0.98f, 1.985f}, {0.0f, 2.020f}, {2.20f, 2.010f}, {2.32f, 1.93f}, {2.38f, 1.02f}}, {{-1.55f, -0.62f}}, {-1.46f, -0.50f, 0.62f}, -1.84f, 2.40f, true, false},
        // pickup truck
        {2.44f, 0.91f, 0.98f, 1.56f, 0.170f, 0.090f, 0.030f, 0.345f,
         {{-2.37f, 0.36f}, {-2.40f, 0.60f}, {-2.38f, 0.82f}, {-2.28f, 0.90f}, {-1.80f, 0.93f}, {-0.98f, 0.96f}, {2.38f, 0.97f}, {2.40f, 0.60f}, {2.38f, 0.40f}, {2.0f, 0.32f}, {-2.0f, 0.31f}},
         {{-1.04f, 0.90f}, {-0.44f, 1.440f}, {-0.26f, 1.510f}, {0.10f, 1.530f}, {0.48f, 1.510f}, {0.58f, 1.450f}, {0.70f, 0.90f}}, {{-0.80f, 0.38f}}, {-0.80f, 0.50f}, -1.02f, 0.72f, true, true},
        // two-door coupe
        {2.18f, 0.89f, 0.80f, 1.20f, 0.230f, 0.190f, 0.120f, 0.320f,
         {{-2.12f, 0.27f}, {-2.15f, 0.42f}, {-2.10f, 0.54f}, {-1.94f, 0.610f}, {-1.40f, 0.70f}, {-0.76f, 0.770f}, {1.56f, 0.82f}, {2.00f, 0.835f}, {2.13f, 0.79f}, {2.15f, 0.52f}, {2.10f, 0.30f}, {1.8f, 0.21f}, {-1.8f, 0.20f}},
         {{-0.80f, 0.74f}, {0.02f, 1.120f}, {0.24f, 1.165f}, {0.52f, 1.170f}, {0.86f, 1.120f}, {1.72f, 0.78f}}, {{-0.60f, 0.62f}, {0.70f, 1.14f}}, {-0.60f, 0.68f}, -0.78f, 1.70f, false, false}};
    return S[s];
}
float poly(const std::vector<vec2>& v, float x, float y) {
    float d = 1e9f, s = 1; size_t n = v.size();
    for (size_t i = 0, j = n - 1; i < n; j = i++) { vec2 e = v[j] - v[i]; float wx = x - v[i].x, wy = y - v[i].y, t = sat((wx * e.x + wy * e.y) / (e.x * e.x + e.y * e.y)), bx = wx - e.x * t, by = wy - e.y * t; d = std::min(d, bx * bx + by * by); bool a = y >= v[i].y, b = y < v[j].y, c = e.x * wy > e.y * wx; if ((a && b && c) || (!a && !b && !c)) s = -s; }
    return s * std::sqrt(d);
}
float both(float a, float b, float k) { return -sd::melt(-a, -b, k); }  // rounded intersection
float wheelZ(const Spec& c) { return c.L - 0.84f; }
float cabWide(const Spec& c, float y) { return c.W - 0.065f - c.tumble * std::pow(sat((y - c.belt) / (c.roof - c.belt)), 1.25f); }
float cabZ(const Spec& c, vec3 p) { float x = std::min(std::fabs(p.x), c.W); return p.z - 0.17f * x * x * smooth(c.f0 + 1.5f, c.f0 + 0.6f, p.z) * (c.boxy ? 0.7f : 1.f) + (c.boxy ? 0.03f : 0.13f) * x * x * smooth(c.r0 - 1.1f, c.r0 - 0.5f, p.z); }

// Half width of the body, tapering towards nose and tail.
float carWide(const Spec& c, float y, float z) { float h = (y - (c.boxy ? 0.70f : 0.60f)) / 0.36f; return c.W - 0.030f * h * h - 0.115f * std::pow(sat((std::fabs(z) - (c.L - 0.65f)) / 0.65f), 2.2f) * (c.boxy ? 0.55f : 1.f); }

float carField(const Spec& c, vec3 p) {
    const float x = std::fabs(p.x), wz = wheelZ(c), az = std::fabs(p.z) - wz, y = p.y;
    float z1 = p.z - c.bowF * x * x * smooth(-c.L + 1.3f, -c.L + 0.25f, p.z) + c.bowR * x * x * smooth(c.L - 1.0f, c.L - 0.2f, p.z);
    float wide = carWide(c, y, p.z);
    if (y < 0.42f) wide -= 0.10f * (0.42f - y);
    float cr = (y - (c.belt - 0.17f)) / 0.028f; wide += 0.011f * std::exp(-cr * cr) + 0.006f * smooth(0.60f, 0.585f, y) * smooth(0.50f, 0.515f, y);  // shoulder line, rubbing strip
    float ring = std::hypot(az, y - c.wheel), arch = c.wheel + 0.065f; if (x > c.W - 0.25f) wide += 0.020f * smooth(arch + 0.075f, arch + 0.01f, ring);
    float d = both(poly(c.low, z1, y) - 0.030f, x - wide, c.boxy ? 0.075f : 0.13f);
    if (y > c.belt - 0.25f) { float g = both(poly(c.cab, cabZ(c, p), y) - 0.028f, x - cabWide(c, y), 0.085f); d = sd::melt(d, g, 0.035f); }
    if (c.bed && p.z > 0.3f && y > 0.5f) d = both(d, -sd::brick({x, y - 1.10f, p.z - 1.56f}, {c.W - 0.105f, 0.52f, 0.77f}, 0.03f), 0.02f);
    // bumpers stand proud of the body, with a step above
    const float by = c.boxy ? 0.50f : c.L < 2.3f ? 0.40f : 0.46f; d = sd::melt(d, sd::brick({x, y - by, std::fabs(z1) - c.L - 0.012f}, {c.W - 0.055f, 0.092f, 0.070f}, 0.035f), 0.012f);
    if (p.z < 0) { float gy = c.boxy ? 0.755f : c.L < 2.3f ? 0.525f : 0.635f; d = std::max(d, -sd::brick({x, y - gy, z1 + c.L + 0.02f}, {c.L < 2.3f ? 0.26f : 0.39f, c.L < 2.3f ? 0.020f : 0.050f, 0.055f}, 0.012f)); }
    d = both(d, -std::max(ring - arch, (c.W - 0.30f) - x), 0.014f);
    // door mirror on its stalk
    vec3 mp = p - vec3{0, c.belt + 0.075f, c.f0 + 0.32f}; float mi = sd::brick({x - c.W - 0.035f, mp.y, mp.z}, {0.092f, 0.058f, 0.045f}, 0.034f); d = std::min(d, sd::melt(mi, sd::rod({x, mp.y, mp.z}, {c.W - 0.12f, -0.055f, 0.01f}, {c.W + 0.0f, -0.02f, 0}, 0.022f, 0.026f), 0.03f));
    // wheels: tyre with a rounded shoulder, dished rim, hub
    float wx = c.W - 0.125f, tx = std::fabs(x - wx), tyre = std::hypot(std::max(ring - (c.wheel - 0.045f), 0.f), std::max(tx - 0.065f, 0.f)) - 0.045f + std::min(0.f, std::max(ring - (c.wheel - 0.045f), tx - 0.065f));
    tyre = both(tyre, -std::max(ring - 0.205f, wx + 0.075f + 0.05f * smooth(0.10f, 0.0f, ring) - x), 0.012f);
    return std::min(d, tyre);
}

struct Look { float paint = 0, glass = 0, chrome = 0, lamp = 0; };  // nothing at all is black rubber
Look carLook(int kind, const Spec& c, vec3 p, vec3 n) {
    const Look PAINT{1, 0, 0, 0}, GLASS{0, 1, 0, 0}, CHROME{0, 0, 1, 0}, LAMP{0, 0, 0, 1}, AMBER{0, 0, 1, 1}, WHITE{1, 1, 0, 0}, RUBBER{};
    const float x = std::fabs(p.x), y = p.y, z = p.z, wz = wheelZ(c), dz = std::fabs(z) - wz, ring = std::hypot(dz, y - c.wheel), arch = c.wheel + 0.065f; const bool side = std::fabs(n.x) > 0.55f, sport = c.L < 2.3f;
    if (ring < arch - 0.004f && y < c.belt - 0.1f && x < c.W + 0.05f && (ring < c.wheel + 0.01f || x < c.W - 0.06f)) {
        if (ring > 0.212f || x < c.W - 0.16f) return RUBBER; float a = std::atan2(y - c.wheel, dz); Look r = CHROME; r.chrome = 0.50f; if (ring > 0.196f) { r.chrome = 0.64f; return r; }
        if (sport) { float s = std::fabs(std::fmod(a + 10 * PI, 2 * PI / 5) - PI / 5) * ring; if (ring > 0.055f && s > 0.030f + ring * 0.10f) return RUBBER; return r; }
        if (c.boxy) { float s = std::fmod(a + 10 * PI, 2 * PI / 8) - PI / 8; if (std::hypot(ring - 0.150f, s * 0.150f) < 0.024f) return RUBBER; if (ring < 0.06f) r.chrome = 0.6f; return r; }
        if (ring > 0.085f && ring < 0.172f && std::fabs(std::fmod(a + 10 * PI, 2 * PI / 14) - PI / 14) * ring > 0.016f + 0.05f * (ring - 0.085f)) return RUBBER; return r;
    }
    if (side && ring > arch - 0.006f && ring < arch + 0.011f && y < c.belt - 0.1f && y > 0.27f) return RUBBER;  // lip of the wheel arch
    if (y < 0.27f || (n.y < -0.6f && y < 0.6f)) return RUBBER;
    const bool mirror = x > c.W + 0.012f && y > c.belt - 0.02f; if (mirror) return n.z > 0.75f ? GLASS : c.boxy ? RUBBER : PAINT;
    auto pane = [&](float m) { return m > 0.014f ? GLASS : m > 0 ? RUBBER : PAINT; };
    if (y > c.belt - 0.03f && !(c.bed && z > c.r0 + 0.03f)) {
        if (side) { float in = -poly(c.cab, cabZ(c, p), y) + 0.028f - 0.066f, best = -1; for (auto& q : c.panes) best = std::max(best, std::min(z - q.x, q.y - z)); float m = std::min(std::min(in, best), y - c.belt - 0.012f); if (m > 0) return pane(m); if (y < c.belt + 0.004f && y > c.belt - 0.016f && z > c.panes[0].x && z < c.panes.back().y) return sport || c.boxy ? RUBBER : CHROME; }
        else if (n.y < 0.93f && y > c.belt - 0.01f) { bool front = n.z < 0; float m = std::min(std::min(cabWide(c, y) - 0.070f - x, c.roof - (c.boxy && !c.bed ? 0.21f : 0.062f) - y), y - c.belt - (front ? -0.004f : 0.02f)); if (!front && c.boxy && !c.bed) m = std::min(m, std::min(x - 0.055f, y - c.belt - 0.10f)); if (m > 0) return pane(m); }
    }
    // Lamps and bumpers run round the corners, where two drawings meet: they go by place, not by which way the skin faces.
    if (std::fabs(z) > c.L - 0.42f && ring > arch + 0.011f && y < c.belt) {
        const float by = c.boxy ? 0.50f : sport ? 0.40f : 0.46f, d = std::fabs(y - by); const bool f = z < 0, plate = f && x < 0.155f && d < 0.052f;
        if (!plate) { if (d < 0.023f) return RUBBER; if (d < 0.095f) return c.boxy ? CHROME : PAINT; if (std::fabs(y - by - 0.104f) < 0.008f) return RUBBER; }
        const float ly = f ? (c.boxy ? 0.755f : sport ? 0.525f : 0.635f) : c.boxy ? 0.80f : sport ? 0.665f : 0.735f, lh = f ? (sport ? 0.034f : 0.058f) : c.boxy ? 0.125f : sport ? 0.045f : 0.066f;
        const float l0 = f ? (sport ? 0.36f : 0.43f) : c.boxy ? c.W - 0.20f : 0.44f, l1 = c.W - 0.20f, back = std::fabs(z) - (c.L - (c.boxy ? 0.19f : 0.29f)), out = std::fabs(y - ly) - lh;
        if (x > l0 - 0.008f && out < 0.008f && back > -0.008f) {
            if (x < l0 || out > 0 || back < 0) return n.y > 0.55f ? PAINT : RUBBER;
            if (f) { if (std::fabs(x - l1) < 0.005f) return RUBBER; if (x > l1) return AMBER; return std::fabs(x - (l0 + l1) * 0.5f) < 0.005f && !c.boxy ? RUBBER : LAMP; }
            if (c.boxy ? y < ly - lh * 0.45f : x < l0 + 0.095f) return WHITE; return std::fabs(std::fmod(y - ly + 1, 0.036f) - 0.018f) > 0.0155f ? RUBBER : LAMP;
        }
    }
    if (side && y < c.belt) {
        float first = c.doors.front(), last = c.doors.back(), bottom = (c.boxy ? 0.42f : sport ? 0.30f : 0.35f);
        for (float q : c.doors) { float lean = q + (q == last && !c.boxy ? 0.10f * smooth(0.75f, 0.45f, y) * (last > 0.9f ? -1.f : 0.f) : 0.f); if (std::fabs(z - lean) < 0.0033f && y > bottom) return RUBBER; }
        if (std::fabs(y - bottom) < 0.0033f && z > first && z < last && ring > arch + 0.03f) return RUBBER;
        for (size_t i = 1; i < c.doors.size(); i++) { float hz = c.doors[i] - 0.13f; if (std::fabs(z - hz) < 0.078f && std::fabs(y - c.belt + 0.115f) < 0.017f) return sport ? RUBBER : std::fabs(y - c.belt + 0.115f) < 0.010f && std::fabs(z - hz) < 0.070f ? CHROME : RUBBER; if (std::hypot(z - hz - 0.085f, y - c.belt + 0.165f) < 0.009f) return CHROME; }
        if (!sport && y > 0.505f && y < 0.595f && ring > arch + 0.035f && std::fabs(z) < c.L - 0.16f) return y > 0.545f && y < 0.555f && !c.boxy ? CHROME : RUBBER;
        if (p.x > 0 && !sport) { float a = std::fabs(z - 2.02f) - 0.036f, b = std::fabs(y - c.belt + 0.115f) - 0.036f; if (std::fabs(std::hypot(std::max(a, 0.f), std::max(b, 0.f)) + std::min(std::max(a, b), 0.f) - 0.026f) < 0.0031f) return RUBBER; }
        if (c.boxy && !c.bed && std::fabs(y - 0.98f) < 0.012f && z > 0.62f && z < 2.0f && p.x > 0) return RUBBER;
    }
    if (std::fabs(n.z) > 0.42f && y < c.belt) {
        const float by = c.boxy ? 0.50f : sport ? 0.40f : 0.46f; const bool f = n.z < 0;
        if (f && x < 0.155f && std::fabs(y - by) < 0.052f) return x < 0.147f && std::fabs(y - by) < 0.045f ? WHITE : RUBBER;
        if (f) {
            const float gy = c.boxy ? 0.755f : sport ? 0.525f : 0.635f, gh = sport ? 0.020f : 0.055f, gw = sport ? 0.26f : 0.395f;
            if (x < gw + 0.012f && std::fabs(y - gy) < gh + 0.012f) { if (x > gw || std::fabs(y - gy) > gh) return sport ? RUBBER : CHROME; float bars = c.boxy ? std::fmod(x + 1, 0.10f) / 0.10f : std::fmod(y, 0.018f) / 0.018f; if (std::hypot(x, y - gy) < 0.022f) return CHROME; return bars < 0.32f ? Look{0, 0, 0.50f, 0} : RUBBER; }
        } else {
            const float ly = c.boxy ? 0.80f : sport ? 0.665f : 0.735f, lh = c.boxy ? 0.125f : sport ? 0.045f : 0.066f, l0 = c.boxy ? c.W - 0.20f : 0.44f;
            const float py = c.boxy ? (c.bed ? 0.72f : 0.80f) : ly; if (x < 0.165f && std::fabs(y - py) < 0.056f) return x < 0.150f && std::fabs(y - py) < 0.043f ? WHITE : RUBBER;
            if (!c.boxy && std::fabs(y - (ly - lh - 0.030f)) < 0.004f && x < c.W - 0.1f) return RUBBER; if (!c.boxy && c.r0 > c.L - 0.3f && std::fabs(x - c.W + 0.115f) < 0.0045f && y > ly + lh) return RUBBER; if (c.boxy && !c.bed && x < 0.005f) return RUBBER; if (c.bed && std::fabs(x - c.W + 0.215f) < 0.004f) return RUBBER; if (sport && y > ly - lh && y < ly + lh && x < l0) return RUBBER;
        }
    }
    if (c.boxy && !c.bed && n.z > 0.42f && x < 0.005f) return RUBBER;
    if (n.y > 0.45f) {
        if (z < c.f0 + 0.10f && y < c.belt + 0.06f) { float edge = cabZ(c, p) - c.f0; if (edge > -0.028f && edge < 0.03f && x < c.W - 0.15f) return RUBBER; if (std::fabs(x - (carWide(c, y, z) - 0.140f)) < 0.0056f && z > -c.L + 0.20f && edge < 0) return RUBBER; }
        if (!c.boxy && c.r0 < c.L - 0.3f && z > c.r0 - 0.16f && y < c.belt + 0.05f) { const float edge = cabZ(c, p) - c.r0, w = carWide(c, y, z) - 0.150f; if (edge > 0.045f && x < w + 0.0056f && (edge < 0.054f || x > w - 0.0056f)) return RUBBER; }
        if (std::fabs(x - cabWide(c, y) + 0.055f) < 0.0056f && !sport && z > c.panes.front().x + 0.42f && z < c.panes.back().y - 0.34f) return RUBBER;
        if (c.bed && z > c.r0 + 0.03f && x < c.W - 0.11f && y < 0.90f) return std::fmod(x + 0.02f, 0.10f) < 0.02f ? Look{0.10f, 0, 0, 0} : RUBBER;
    }
    if (c.bed && z > c.r0 + 0.02f && x < c.W - 0.09f && y > 0.57f && z < c.L - 0.12f) return RUBBER;
    (void)kind; return PAINT;
}
}  // namespace

int carShape(int kind) { switch (kind) { case CAR_KINDS: return CAR_SHAPES; case CAR_WAGON: return 1; case CAR_VAN: return 2; case CAR_PICKUP: return 3; case CAR_SPORT: return 4; default: return 0; } }
float carTall(int kind) { return kind == CAR_KINDS ? 0.55f : spec(carShape(kind)).roof + 0.06f; }

CarCab carCab(int kind) { const Spec& c = spec(carShape(kind)); const bool sport = c.L < 2.3f; return {c.f0, c.r0, c.belt, c.roof, c.boxy ? 0.50f : sport ? 0.40f : 0.46f, c.boxy ? (c.bed ? 0.72f : 0.80f) : sport ? 0.665f : 0.735f, c.W, c.L}; }

const std::vector<SculptMesh>& carBodies() {
    static const std::vector<SculptMesh> all = [] {
        std::vector<SculptMesh> v; mat4 id;
        for (int i = 0; i < CAR_SHAPES; i++) {
            const Spec& c = spec(i); Sculptor s(&id, 1); auto& p = s.part(T_PAINT, c.roof + 0.06f, 0.018f);
            p.box(0, {0, c.roof / 2 + 0.01f, 0}, {c.W + 0.14f, c.roof / 2 + 0.01f, c.L + 0.12f}, 0.01f); p.shape = [&c](vec3 q) { return carField(c, q); };
            v.push_back(s.build());
        }
        Sculptor s(&id, 1); auto& p = s.part(T_LEATHER, 5, 0.013f); p.ell(0, {0, 0.20f, 0}, {0.31f, 0.235f, 0.28f}).ell(0, {0.05f, 0.33f, 0.02f}, {0.19f, 0.16f, 0.18f}, 0.12f).cone(0, {0.04f, 0.42f, 0.01f}, {0.06f, 0.515f, 0.0f}, 0.050f, 0.024f, 0.05f).cone(0, {0.06f, 0.52f, 0}, {0.13f, 0.60f, 0.03f}, 0.020f, 0.046f, 0.012f, {1, 1, 0.6f}).cone(0, {0.06f, 0.52f, 0}, {0.01f, 0.59f, -0.04f}, 0.018f, 0.036f, 0.012f, {1, 1, 0.6f});
        p.bump = [](vec3 q) { float up = smooth(0.12f, 0.45f, q.y), a = std::atan2(q.z, q.x - 0.05f); return 0.050f * (noise3(q * 7.5f, 41) - 0.5f) + 0.026f * (cloth3(q, {0.6f, 0.3f, 0.7f}, 30, 43) - 0.5f) + 0.014f * up * std::sin(a * 11 + noise3(q * 9, 5) * 5) + 0.007f * (cloth3(q, {-0.5f, 0.8f, 0.3f}, 62, 47) - 0.5f) - std::max(0.f, 0.012f - q.y); }; p.paint = [](const auto&) { return vec3{0.021f, 0.021f, 0.023f}; }; v.push_back(s.build());
        return v; }();
    return all;
}

void paintCar(int layer, Img& m) {
    const int kind = layer / CAR_VIEWS, view = layer % CAR_VIEWS; const Spec& c = spec(carShape(kind)); const float tall = carTall(kind);
    Lettering big, small; float bs = 0, ss = 0; const bool cop = kind == CAR_POLICE, cab = kind == CAR_TAXI; if (view < 2 && (cop || cab)) { letter(cop ? "POLICE" : "BLVD CAB CO.", F_SANS, 100, 1, 0, cop ? 0.12f : 0.04f, big); letter(cop ? "TO PROTECT AND TO SERVE" : "555-0170   $1.50 FIRST 1/5 MILE", F_SANS, 60, 1, 0, 0.04f, small); bs = cop ? 0.150f : 0.080f; ss = cop ? 0.026f : 0.036f; }
    auto ink = [&](const Lettering& l, float cap, float px, float cz, float cy, vec3 p) { if (l.w == 0) return 0.f; float k = px / cap, u = (view == 0 ? cz - p.z : p.z - cz) * k + l.w * 0.5f, v = (cy - p.y) * k + l.h * 0.5f; return u < 0 || v < 0 || u >= l.w || v >= l.h ? 0.f : l.a[size_t(v) * l.w + int(u)] / 255.f; };
    auto shot = [&](float X, float Y) {
        float u = X / m.w, v = Y / m.h; vec3 o, d;
        if (view < 2) { o = {view ? -1.12f : 1.12f, (1 - v) * tall, (u - 0.5f) * CAR_SPAN}; d = {view ? 1.f : -1.f, 0, 0}; }
        else if (view == 2) { bool rear = u >= 0.5f; float q = rear ? u * 2 - 1 : u * 2; o = {(q - 0.5f) * CAR_WIDE, (1 - v) * tall, rear ? 2.6f : -2.6f}; d = {0, 0, rear ? -1.f : 1.f}; }
        else { o = {(v - 0.5f) * CAR_WIDE, tall + 0.05f, (u - 0.5f) * CAR_SPAN}; d = {0, -1, 0}; }
        float t = 0, f = 1; const float far = view < 2 ? 1.1f : view == 2 ? 2.6f : tall; for (int i = 0; i < 48 && t < far; i++) { f = carField(c, o + d * t); if (f < 0.0012f) break; t += f * 0.85f; }  // always from outside: a ray that started where its neighbour stopped once missed the wheels
        Look l{1, 0, 0, 0};
        if (f < 0.004f) {
            vec3 p = o + d * t; const float e = 0.004f; vec3 n = normalize(vec3{carField(c, p + vec3{e, 0, 0}) - carField(c, p - vec3{e, 0, 0}), carField(c, p + vec3{0, e, 0}) - carField(c, p - vec3{0, e, 0}), carField(c, p + vec3{0, 0, e}) - carField(c, p - vec3{0, 0, e})}); l = carLook(kind, c, p, n);
            if (l.paint > 0.5f && l.glass < 0.5f) {
                if (cop) { bool white = p.z > c.doors.front() && p.z < c.doors.back() && std::fabs(n.x) > 0.5f; if (p.y > c.roof - 0.1f) white = true; if (!white) l.chrome = 1; }  // coat and bright metal at once stands for gloss black

                if (view < 2 && std::fabs(n.x) > 0.5f) { float k = std::max(ink(big, bs, 100, cop ? 0.14f : 0.62f, 0.70f, p), ink(small, ss, 60, cop ? -0.32f : 0.62f, cop ? 0.445f : 0.44f, p)); l.paint *= 1 - 0.97f * k; }
            }
        }
        return l; };
    std::vector<Look> first(m.p.size()); for (int y = 0; y < m.h; y++) for (int x = 0; x < m.w; x++) first[size_t(y) * m.w + x] = shot(x + 0.5f, y + 0.5f);
    auto off = [](const Look& a, const Look& b) { return std::fabs(a.paint - b.paint) + std::fabs(a.glass - b.glass) + std::fabs(a.chrome - b.chrome) + std::fabs(a.lamp - b.lamp) > 0.04f; };
    for (int y = 0; y < m.h; y++) for (int x = 0; x < m.w; x++) {
        const size_t i = size_t(y) * m.w + x; Look l = first[i];
        if ((x && off(l, first[i - 1])) || (x + 1 < m.w && off(l, first[i + 1])) || (y && off(l, first[i - m.w])) || (y + 1 < m.h && off(l, first[i + m.w]))) { Look t{}; for (int k = 0; k < 9; k++) { Look q = shot(x + (k % 3 + 0.5f) / 3, y + (k / 3 + 0.5f) / 3); t.paint += q.paint / 9; t.glass += q.glass / 9; t.chrome += q.chrome / 9; t.lamp += q.lamp / 9; } l = t; }
        auto enc = [](float f) { return f <= 0.0031308f ? f * 12.92f : 1.055f * std::pow(f, 1 / 2.4f) - 0.055f; }; m.p[i] = {{enc(l.paint), enc(l.glass), enc(l.chrome)}, l.lamp};
    }
}
