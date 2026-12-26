// Helpers shared by bodies.cpp and creatures.cpp.
#pragma once
#include "bodies.h"

namespace {  // each file keeps its own copy
using V = vec3; using Part = Sculptor::Part; using Spot = Sculptor::Spot;
[[maybe_unused]] mat4 T(float x, float y, float z) { return mTranslate({x, y, z}); }
[[maybe_unused]] mat4 T(V p) { return mTranslate(p); }

[[maybe_unused]] mat4 boneTo(V a, V b, V x) { V y = normalize(a - b), z = normalize(cross(x, y)); x = cross(y, z); mat4 m; for (int i = 0; i < 3; i++) { m.m[i] = x[i]; m.m[4 + i] = y[i]; m.m[8 + i] = z[i]; m.m[12 + i] = a[i]; } return m; }
// Bend an arm so that its end lands on t. The elbow leans towards pole.
[[maybe_unused]] void reach(V s, V t, V pole, float l0, float l1, mat4& u, mat4& f) {
    V d = t - s; float l = length(d), L = std::min(l, (l0 + l1) * 0.998f); V n = d / l; t = s + n * L; float c = clampv((l0 * l0 + L * L - l1 * l1) / (2 * l0 * L), -1.f, 1.f);
    V p = normalize(pole - n * dot(pole, n)), e = s + n * (l0 * c) + p * (l0 * std::sqrt(1 - c * c)), x = normalize(cross(e - s, t - e)); u = boneTo(s, e, x); f = boneTo(e, t, x);
}
// A second pose for the parts of a fall.
[[maybe_unused]] mat4 mix(const mat4& a, const mat4& b, float k) { if (k <= 0) return a; mat4 r; V c[4]; for (int i = 0; i < 4; i++) c[i] = lerp(V{a.m[i * 4], a.m[i * 4 + 1], a.m[i * 4 + 2]}, V{b.m[i * 4], b.m[i * 4 + 1], b.m[i * 4 + 2]}, k); c[0] = normalize(c[0]); c[2] = normalize(cross(c[0], c[1])); c[1] = cross(c[2], c[0]); for (int i = 0; i < 4; i++) for (int j = 0; j < 3; j++) r.m[i * 4 + j] = c[i][j]; return r; }

// ---------------------------------------------------------------- surface finish
[[maybe_unused]] std::function<V(const Spot&)> finish(V base, float mottle, float wear, float mud = 0, V alt = {-1, 0, 0}) {
    return [=](const Spot& s) {
        float n = fbm3(s.p * 7, 4, 5), m = fbm3(s.p * 46, 2, 9); V c = alt.x < 0 ? base : lerp(base, alt, smooth(0.42f, 0.60f, fbm3(s.p * 13, 3, 21)));
        c = c * (1 + mottle * (n * 2 - 1)) * (0.86f + 0.28f * m); c = c * (s.cav < 0 ? 1 + 0.45f * s.cav : 1 + wear * s.cav); c = c * lerp(0.60f, 1.0f, smooth(0.15f, 0.85f, s.ao));
        if (mud > 0) { float g = (1 - smooth(0.02f, mud, s.p.y)) * smooth(0.25f, 0.6f, fbm3(s.p * 17, 3, 33) + 0.12f); c = lerp(c, V{0.115f, 0.092f, 0.066f} * (0.5f + 0.7f * m), g * 0.75f); }
        return vmax(c, {0.004f, 0.004f, 0.004f});
    };
}
// Woven cloth: even in colour, dark in the creases, faded on the ridges. camo prints the four-colour woodland pattern of the time.
[[maybe_unused]] std::function<V(const Spot&)> fabric(V base, bool camo, float mud = 0) {
    return [=](const Spot& s) {
        V c = base; const float m = fbm3(s.p * 60, 2, 9);
        if (camo) {  // each colour is a layer of blobs with a crisp edge, wider than it is high
            const V q{s.p.x * 1.0f, s.p.y * 1.45f, s.p.z}, w = q + V{fbm3(q * 22, 2, 71) - 0.5f, fbm3(q * 22, 2, 73) - 0.5f, fbm3(q * 22, 2, 79) - 0.5f} * 0.05f; auto blob = [&](float f, uint32_t seed, float cut) { return smooth(cut - 0.008f, cut + 0.008f, fbm3(w * f, 2, seed)); };
            c = V{0.118f, 0.108f, 0.072f}; c = lerp(c, V{0.047f, 0.062f, 0.032f}, blob(8.5f, 41, 0.46f)); c = lerp(c, V{0.060f, 0.040f, 0.025f}, blob(9.5f, 43, 0.56f)); c = lerp(c, V{0.013f, 0.014f, 0.012f}, blob(12.0f, 47, 0.63f));
        }
        c = c * (0.90f + 0.20f * m) * (0.94f + 0.12f * fbm3(s.p * 6, 2, 5)); c = c * (s.cav < 0 ? std::max(0.22f, 1 + 0.95f * s.cav) : 1 + 0.55f * s.cav); c = c * lerp(0.42f, 1.0f, smooth(0.12f, 0.85f, s.ao));
        if (mud > 0) { const float g = (1 - smooth(0.02f, mud, s.p.y)) * smooth(0.25f, 0.6f, fbm3(s.p * 17, 3, 33) + 0.12f); c = lerp(c, V{0.115f, 0.092f, 0.066f} * (0.5f + 0.7f * m), g * 0.65f); }
        return vmax(c, {0.004f, 0.004f, 0.004f});
    };
}
[[maybe_unused]] float near(V p, V c, float r) { return 1 - smooth(r * 0.35f, r, length(p - c)); }

// ---------------------------------------------------------------- hands
// The hand's frame is the thing it holds: trigger and wrap close round an upright grip, cup lies under a bar along z.
[[maybe_unused]] void hand(Part& o, int bone, float side, int pose, float s, float fat, float k = 0.011f) {
    auto P = [&](float x, float y, float z) { return V{x * side, y, z} * s; }; const float f = 0.0092f * fat;
    auto finger = [&](V a, V b, V c, V d, float r) { a = P(a.x, a.y, a.z); b = P(b.x, b.y, b.z); c = P(c.x, c.y, c.z); d = P(d.x, d.y, d.z); r *= s; o.cone(bone, a, b, r * 1.10f, r * 0.98f, k * 0.55f * s); o.ell(bone, b, V{1, 1, 1} * (r * 1.06f), 0.004f * s); o.cone(bone, b, c, r * 0.96f, r * 0.90f, 0.003f * s); o.ell(bone, c, V{1, 1, 1} * (r * 0.96f), 0.003f * s); o.cone(bone, c, d, r * 0.88f, r * 0.74f, 0.003f * s); };
    if (pose == HP_CUP) {
        const float z[4] = {-0.034f, -0.0115f, 0.011f, 0.032f}; const V w = WRIST[HP_CUP];
        for (int i = 0; i < 4; i++) o.cone(bone, P(w.x + 0.010f, w.y, w.z + (i - 1.5f) * 0.012f), P(0.010f, -0.043f - 0.002f * std::fabs(i - 1.2f), z[i]), 0.0150f * s * fat, 0.0122f * s * fat, k * 1.3f * s);
        for (int i = 0; i < 4; i++) { float r = f * (i == 3 ? 0.86f : i == 1 ? 1.03f : 1); finger({0.012f, -0.043f, z[i]}, {0.043f, -0.027f, z[i] * 0.98f - 0.002f}, {0.0455f, -0.003f, z[i] * 0.95f - 0.002f}, {0.034f, 0.014f, z[i] * 0.93f}, r); o.ell(bone, P(0.012f, -0.046f, z[i]), V{1, 1, 1} * (0.0118f * s * fat), 0.006f * s); }
        o.cone(bone, P(w.x + 0.004f, w.y + 0.006f, 0.022f), P(-0.043f, -0.020f, -0.012f), 0.0175f * s * fat, 0.0135f * s * fat, k * 1.5f * s); o.cone(bone, P(-0.043f, -0.020f, -0.012f), P(-0.041f, 0.004f, -0.024f), 0.0122f * s * fat, 0.0108f * s * fat, 0.005f * s); o.cone(bone, P(-0.041f, 0.004f, -0.024f), P(-0.031f, 0.021f, -0.031f), 0.0108f * s * fat, 0.0086f * s * fat, 0.003f * s);
        return;
    }
    const float y[4] = {0.031f, 0.0100f, -0.0110f, -0.0310f}; const V w = WRIST[pose];
    for (int i = 0; i < 4; i++) o.cone(bone, P(w.x + 0.003f, w.y + (1.5f - i) * 0.0125f, w.z - 0.006f), P(0.0295f, y[i], -0.008f), 0.0155f * s * fat, 0.0122f * s * fat, k * 1.3f * s);
    for (int i = 0; i < 4; i++) {
        float r = f * (i == 3 ? 0.86f : i == 1 ? 1.03f : 1), c = i == 3 ? 0.92f : 1; o.ell(bone, P(0.0315f, y[i], -0.010f), V{1, 1, 1} * (0.0120f * s * fat), 0.006f * s);
        if (!i && pose == HP_TRIGGER) finger({0.0300f, 0.032f, -0.010f}, {0.0285f, 0.040f, -0.052f}, {0.018f, 0.0405f, -0.073f}, {0.001f, 0.0395f, -0.072f}, r);
        else finger({0.0300f, y[i], -0.010f}, {0.0235f * c, y[i] * 1.02f + 0.001f, -0.0455f * c}, {-0.0115f, y[i] * 1.02f + 0.002f, -0.0460f * c}, {-0.0270f, y[i] * 1.0f + 0.003f, -0.022f}, r);
    }
    o.cone(bone, P(0.006f, 0.004f, 0.056f), P(-0.0215f, 0.026f, 0.030f), 0.0190f * s * fat, 0.0140f * s * fat, k * 1.6f * s); o.ell(bone, P(0.010f, -0.012f, 0.040f), V{0.018f, 0.032f, 0.026f} * (s * fat), k * 1.4f * s);  // ball of the thumb, heel of the hand
    V t1 = pose == HP_WRAP ? V{-0.0300f, 0.016f, -0.006f} : V{-0.0310f, 0.036f, 0.000f}, t2 = pose == HP_WRAP ? V{-0.0230f, 0.004f, -0.034f} : V{-0.0300f, 0.037f, -0.030f};
    o.cone(bone, P(-0.0215f, 0.026f, 0.030f), P(t1.x, t1.y, t1.z), 0.0128f * s * fat, 0.0112f * s * fat, 0.005f * s); o.ell(bone, P(t1.x, t1.y, t1.z), V{1, 1, 1} * (0.0116f * s * fat), 0.003f * s); o.cone(bone, P(t1.x, t1.y, t1.z), P(t2.x, t2.y, t2.z), 0.0108f * s * fat, 0.0088f * s * fat, 0.003f * s);
}
[[maybe_unused]] void claws(Part& o, int bone, float side, int pose, float s) {
    auto P = [&](float x, float y, float z) { return V{x * side, y, z} * s; };
    if (pose == HP_CUP) { for (float z : {-0.032f, -0.011f, 0.010f, 0.030f}) o.cone(bone, P(0.034f, 0.014f, z), P(0.018f, 0.027f, z), 0.0052f * s, 0.0008f, 0.001f); return; }
    const float y[4] = {0.031f, 0.0100f, -0.0110f, -0.0310f}; for (int i = 1; i < 4; i++) o.cone(bone, P(-0.027f, y[i] + 0.003f, -0.022f), P(-0.031f, y[i] + 0.002f, -0.003f), 0.0052f * s, 0.0008f, 0.001f);
    o.cone(bone, P(0.001f, 0.0395f, -0.072f), P(-0.015f, 0.036f, -0.069f), 0.0050f * s, 0.0008f, 0.001f);
}

// ---------------------------------------------------------------- clothes
[[maybe_unused]] void boots(Sculptor& o, float s, float shin, float ankle, float wide = 1) {
    Part& b = o.part(T_LEATHER, 9, 0.0055f * s), &r = o.part(T_PLASTIC_BLACK, 5, 0.006f * s); const float y = -ankle, u = s;
    for (int i = 0; i < 2; i++) {
        int F = i ? FOOT_L : FOOT_R, S = i ? SHIN_L : SHIN_R;
        b.cone(S, {0, -shin + 0.182f * u, 0.008f * u}, {0, -shin + 0.02f * u, 0.004f * u}, 0.053f * u * wide, 0.050f * u * wide, 0.02f * u);
        b.ell(F, {0, y + 0.048f * u, 0.030f * u}, {0.041f * u * wide, 0.046f * u, 0.050f * u}, 0.035f * u); b.cone(F, {0, y + 0.062f * u, 0.0f}, {0, y + 0.042f * u, -0.115f * u}, 0.044f * u * wide, 0.036f * u * wide, 0.030f * u); b.ell(F, {0, y + 0.036f * u, -0.142f * u}, {0.048f * u * wide, 0.033f * u, 0.058f * u}, 0.022f * u);
        r.box(F, {0, y + 0.010f * u, -0.050f * u}, {0.043f * u * wide, 0.0125f * u, 0.095f * u}, 0.008f * u, 0.02f * u); r.ell(F, {0, y + 0.010f * u, -0.140f * u}, {0.052f * u * wide, 0.0145f * u, 0.066f * u}, 0.012f * u); r.box(F, {0, y + 0.012f * u, 0.042f * u}, {0.040f * u * wide, 0.0165f * u, 0.036f * u}, 0.008f * u, 0.004f * u);
    }
    b.bump = [=](V p) { float h = p.y / u; return u * (0.0045f * cloth3(p / u, {0.1f, 1, 0.35f}, 70, 3) * (1 - smooth(0.22f, 0.30f, h)) * smooth(0.05f, 0.09f, h) + 0.0012f * fbm3(p * (60 / u), 2, 4)); };
    b.paint = finish(V{0.048f, 0.040f, 0.034f}, 0.35f, 1.4f, 0.20f * s); r.paint = finish(V{0.032f, 0.031f, 0.030f}, 0.3f, 1.0f, 0.08f * s);
}
// Folds are drawn on a limb unrolled flat: the angle round the bone (0 in front, 90 outside, 180 behind) against the way down it.
struct Fold { float a0, h0, a1, h1, sag, w, d; };  // from one end to the other, how far the middle hangs, half width, height
struct Limb {
    mat4 up, low; float l0 = 0, side = 1, r = 0.07f; std::vector<Fold> folds;
    void at(V p, float& a, float& h) const { const V u = up.pt(p), l = low.pt(p); const float k = smooth(l0 - 0.03f, l0 + 0.03f, -u.y); h = lerp(-u.y, l0 - l.y, k); a = std::atan2(lerp(u.x, l.x, k) * side, -lerp(u.z, l.z, k)); }
    float off(V p) const { const V u = up.pt(p), l = low.pt(p); const float k = smooth(l0 - 0.03f, l0 + 0.03f, -u.y), x = lerp(u.x, l.x, k), z = lerp(u.z, l.z, k); return std::sqrt(x * x + z * z); }  // how far from the bone
    void fold(float a0, float h0, float a1, float h1, float sag, float w, float d) { folds.push_back({a0 * PI / 180, h0, a1 * PI / 180, h1, sag, w, d}); }
    void loosen(uint32_t seed, float s) { Rng g(seed); for (auto& f : folds) { f.a0 += g.range(-0.16f, 0.16f); f.a1 += g.range(-0.16f, 0.16f); f.h0 = (f.h0 + g.range(-0.007f, 0.007f)) * s; f.h1 = (f.h1 + g.range(-0.007f, 0.007f)) * s; f.sag *= s * g.range(0.7f, 1.4f); f.w *= s * g.range(0.85f, 1.2f); f.d *= s * g.range(0.75f, 1.2f); } }
    float height(float a, float h) const {  // a ridge with a tight crease along its lower side
        float v = 0;
        for (const Fold& f : folds) {
            if (h < std::min(f.h0, f.h1) - std::fabs(f.sag) - 3 * f.w || h > std::max(f.h0, f.h1) + std::fabs(f.sag) + 3 * f.w) continue;
            float b = a - (f.a0 + f.a1) * 0.5f; b -= 2 * PI * std::round(b / (2 * PI)); const float ex = (f.a1 - f.a0) * r, ey = f.h1 - f.h0, l2 = ex * ex + ey * ey, x = b * r, y = h - (f.h0 + f.h1) * 0.5f, t = clampv((x * ex + y * ey) / l2 + 0.5f, 0.f, 1.f), l = std::sqrt(l2);
            float d = ((y - f.sag * (4 * t * (1 - t) - 0.5f)) * std::fabs(ex) - x * ey * (ex < 0 ? -1.f : 1.f)) / l / f.w; if (d < -3 || d > 4) continue;
            const float c = (d - 1.5f) / 0.62f; v += f.d * smooth(0, 0.22f, t) * smooth(1, 0.78f, t) * (std::exp(-d * d) - 0.62f * std::exp(-c * c));
        }
        return v;
    }
};
[[maybe_unused]] float edge(float x, float hx, float y, float hy) { return std::min(hx - std::fabs(x), hy - std::fabs(y)); }  // distance inside a rectangle
// Trousers: pulled from the crotch, bunched behind the knees, stacked above the boots, with cargo pockets and knee patches.
[[maybe_unused]] void trousers(Sculptor& o, const Frame_& f, float s, float thigh, float shin, float belly, V col, bool camo = false, int tex = T_FABRIC, bool plain = false) {
    Part& t = o.part(tex, 7, 0.0054f * s, 0.06f * s);
    t.ell(PELVIS, {0, 0.035f * s, 0.004f * s}, {(f.hipW + thigh * 0.72f), 0.115f * s, belly}, 0.03f * s); t.cone(PELVIS, {0, 0.03f * s, 0}, {0, 0.14f * s, 0}, belly * 1.02f, belly * 1.0f, 0.05f * s, {1.22f, 1, 1});
    const float hem = f.thigh + f.shin - (plain ? 0.016f : 0.172f) * s; Limb leg[2];  // plain: jeans and slacks, down to the shoe and without the pockets
    for (int i = 0; i < 2; i++) {
        float d = i ? -1.f : 1.f; int H = i ? THIGH_L : THIGH_R, S = i ? SHIN_L : SHIN_R;
        t.cone(H, {0, -0.030f * s, 0.006f * s}, {0, -f.thigh * 0.55f, -0.004f * s}, thigh * 0.985f, thigh * 0.85f, 0.05f * s); t.cone(H, {0, -f.thigh * 0.55f, -0.004f * s}, {0, -f.thigh, -0.002f * s}, thigh * 0.85f, thigh * 0.735f, 0.03f * s); t.ell(H, {-0.02f * d * s, -0.045f * s, thigh * 0.42f}, {thigh * 0.95f, thigh * 1.0f, thigh * 0.85f}, 0.05f * s);
        t.cone(S, {0, 0, -0.002f * s}, {0, -f.shin * 0.30f, 0.014f * s}, thigh * 0.735f, shin * 1.13f, 0.03f * s); t.cone(S, {0, -f.shin * 0.30f, 0.014f * s}, {0, -f.shin + 0.21f * s, 0.008f * s}, shin * 1.13f, shin * 1.06f, 0.03f * s); if (plain) t.cone(S, {0, -f.shin + 0.21f * s, 0.008f * s}, {0, -f.shin + 0.006f, 0.004f}, shin * 1.06f, shin * 1.16f, 0.03f * s).box(S, {0, -f.shin - 0.105f, 0}, {0.12f, 0.10f, 0.12f}, 0.003f, 0.004f).carve(); else t.ell(S, {0, -f.shin + 0.212f * s, 0.008f * s}, {shin * 1.24f, 0.036f * s, shin * 1.24f}, 0.03f * s);
        Limb& l = leg[i]; l.up = rigidInverse(o.rest[H]); l.low = rigidInverse(o.rest[S]); l.l0 = f.thigh; l.side = d; l.r = thigh * 0.86f; const float T = f.thigh / s, E = hem / s;
        l.fold(-80, 0.030f, 20, 0.052f, 0.010f, 0.0095f, 0.0062f); l.fold(-82, 0.068f, 30, 0.122f, 0.012f, 0.0105f, 0.0070f); l.fold(-78, 0.112f, 8, 0.215f, 0.010f, 0.0110f, 0.0052f); l.fold(100, 0.015f, 38, 0.085f, 0.006f, 0.0100f, 0.0045f);  // pulled from the crotch and the hip
        l.fold(262, 0.055f, 165, 0.088f, 0.014f, 0.0105f, 0.0072f); l.fold(258, 0.098f, 140, 0.150f, 0.012f, 0.0110f, 0.0066f); l.fold(250, 0.150f, 170, 0.232f, 0.010f, 0.0115f, 0.0045f);  // under the seat
        l.fold(-55, T - 0.092f, 58, T - 0.070f, 0.014f, 0.0100f, 0.0042f); l.fold(-68, T + 0.046f, 62, T + 0.058f, 0.018f, 0.0100f, 0.0068f); l.fold(-72, T + 0.082f, 48, T + 0.104f, 0.016f, 0.0105f, 0.0050f);  // round the kneecap
        l.fold(102, T - 0.050f, 256, T - 0.022f, -0.012f, 0.0095f, 0.0080f); l.fold(112, T - 0.010f, 262, T - 0.034f, 0.012f, 0.0090f, 0.0078f); l.fold(100, T + 0.022f, 250, T + 0.034f, -0.010f, 0.0095f, 0.0086f); l.fold(116, T + 0.064f, 262, T + 0.046f, 0.012f, 0.0100f, 0.0070f);  // behind the knee
        l.fold(98, T + 0.096f, 214, T + 0.172f, 0.010f, 0.0105f, 0.0056f); l.fold(-104, T + 0.110f, -18, T + 0.180f, 0.010f, 0.0105f, 0.0050f);
        for (int k = 0; k < 4; k++) { const float y = E - 0.010f - 0.027f * k, q = 0.0082f - 0.0014f * k, a = (k & 1 ? 95.f : -20.f) + 31 * k; l.fold(a, y, a + 172, y - 0.010f, k & 1 ? 0.010f : -0.010f, 0.0092f, q); l.fold(a + 160, y - 0.008f, a + 330, y + 0.004f, k & 1 ? -0.008f : 0.010f, 0.0092f, q * 0.9f); }  // stacked on the boot
        l.loosen(i ? 911u : 317u, s);
    }
    const mat4 toHips = rigidInverse(o.rest[PELVIS]);
    auto side = [=](V p, const Limb& l) {
        const V q = p / s; float a, h; l.at(p, a, h); const float x = 1 / s, out = a - PI / 2 - 2 * PI * std::round((a - PI / 2) / (2 * PI)), arc = out * l.r * x, y = (h - f.thigh * 0.56f) * x;
        const float pocket = edge(arc, 0.060f, y, 0.082f), flap = edge(arc, 0.064f, y + 0.058f, 0.030f - 0.010f * std::fabs(arc) / 0.06f), patch = edge(a * l.r * x, 0.055f, (h - f.thigh) * x, 0.105f), on = plain ? 0.f : smooth(0, 0.006f, pocket);
        float v = l.height(a, h) * x * (plain ? 0.62f : 1 - 0.65f * on) + 0.0046f * (cloth3(q, {0.7f, 0.6f, -0.5f}, 40, 17) - 0.5f) * (0.6f + 0.5f * noise3(q * 7, 19)) + 0.0025f * (fbm3(q * 9, 2, 6) - 0.5f);
        if (plain) return s * (v - 0.0018f * std::exp(-std::pow((arc - 0.004f) / 0.0040f, 2.f)));
        v += 0.0070f * on + 0.0045f * smooth(0, 0.045f, pocket) + 0.0040f * smooth(0, 0.005f, flap) - 0.0016f * std::exp(-std::pow((flap - 0.010f) / 0.0035f, 2.f)) + 0.0020f * smooth(0, 0.005f, patch) - 0.0014f * std::exp(-std::pow((patch - 0.009f) / 0.0035f, 2.f));
        if (pocket < 0) { v += 0.0020f * std::exp(-std::pow((arc + 0.004f) / 0.0045f, 2.f)) - 0.0022f * std::exp(-std::pow((arc - 0.004f) / 0.0035f, 2.f)); }  // the outer seam
        return s * v;
    };
    // The legs belong to their own bones; between them the two patterns fade into each other.
    t.bump = [=](V p) { const V a = o.rest[THIGH_R].pt({0, -0.5f * f.thigh, 0}), b = o.rest[THIGH_L].pt({0, -0.5f * f.thigh, 0}), c = toHips.pt(p); const float low = smooth(-0.05f * s, -0.16f * s, c.y), x = lerp(c.x, (length(p - b) - length(p - a)) * 0.5f, low), k = smooth(-0.035f * s, 0.035f * s, x); return k <= 0 ? side(p, leg[1]) : k >= 1 ? side(p, leg[0]) : lerp(side(p, leg[1]), side(p, leg[0]), k); };
    t.paint = fabric(col, camo, 0.42f * s);
}
// Folds of a sleeve: tight in the crook of the elbow, long ones winding down from the shoulder.
[[maybe_unused]] Limb sleeve(const Sculptor& o, const Frame_& f, int i, float r, float end, float s) {
    const int A = i ? ARM_L : ARM_R; Limb l; l.up = rigidInverse(o.rest[A]); l.low = rigidInverse(o.rest[A + 1]); l.l0 = f.arm; l.side = i ? -1.f : 1.f; l.r = r; const float E = end / s;
    l.fold(-78, E - 0.030f, 70, E - 0.018f, 0.012f, 0.0085f, 0.0068f); l.fold(-60, E - 0.060f, 82, E - 0.070f, -0.010f, 0.0090f, 0.0062f); l.fold(-84, E - 0.098f, 48, E - 0.082f, 0.012f, 0.0095f, 0.0050f);
    l.fold(168, 0.020f, 62, 0.112f, 0.008f, 0.0105f, 0.0062f); l.fold(-172, 0.060f, -62, 0.150f, 0.010f, 0.0105f, 0.0056f); l.fold(200, 0.090f, 96, 0.170f, 0.008f, 0.0100f, 0.0045f); l.fold(-52, 0.010f, 44, 0.048f, 0.014f, 0.0100f, 0.0055f);
    l.loosen(i ? 1511u : 1217u, s); return l;
}
}  // namespace
