// What the creatures and the player's hands look like: anatomy, clothing and kit, placed on the bones in bodies.cpp.
#include <atomic>
#include <thread>
#include "bodies.inl"
#include "people.h"

namespace {
const V ONE{1, 1, 1};
// Straps and pockets are stiff, so they follow one bone each.
void rib(Part& o, int bone, V a, V b, float w, float t, V up = {0, 1, 0}) {  // flat strap from a to b
    V d = b - a; float l = length(d); V z = normalize(d), x = normalize(cross(up, z)); float ry = std::atan2(z.x, z.z), rx = -std::asin(clampv(z.y, -1.f, 1.f)); (void)x; o.box(bone, (a + b) * 0.5f, {w, t, l * 0.5f + t}, t * 0.9f, 0.003f, {rx, ry, 0});
}

// Large raised scales, each a low dome with a groove round it. 0..1
float scute3(V p, uint32_t seed) {
    const int X = int(std::floor(p.x)), Y = int(std::floor(p.y)), Z = int(std::floor(p.z)); float f1 = 9, f2 = 9;
    for (int k = -1; k <= 1; k++) for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) { const int x = X + i, y = Y + j, z = Z + k; const V c{x + hashf(x + z * 57, y, seed), y + hashf(x + z * 57, y, seed + 1), z + hashf(x + z * 57, y, seed + 2)}, d = c - p; const float l = dot(d, d); if (l < f1) { f2 = f1; f1 = l; } else if (l < f2) f2 = l; }
    return smooth(0.02f, 0.42f, std::sqrt(f2) - std::sqrt(f1));
}
SculptMesh grunt() {
    EnemyPose p{}; p.attack = 0.2f; mat4 b[WALKER_BONES]; const Frame_& f = GRUNT; poseWalker(f, p, b); Sculptor o(b, WALKER_BONES);
    boots(o, 1, f.shin, f.ankle); trousers(o, f, 1, 0.088f, 0.056f, 0.108f, {0.112f, 0.112f, 0.082f}, true);
    // --- shirt, sleeves pushed up to the elbow
    Part& s = o.part(T_FABRIC, 7, 0.0055f, 0.07f);
    s.cone(PELVIS, {0, 0.07f, 0.002f}, {0, 0.16f, 0}, 0.108f, 0.112f, 0.05f, {1.24f, 1, 1}).ell(CHEST, {0, 0.20f, 0.0f}, {0.158f, 0.20f, 0.116f}, 0.07f).cone(CHEST, {-0.125f, 0.385f, 0.010f}, {0.125f, 0.385f, 0.010f}, 0.070f, 0.070f, 0.06f).ell(CHEST, {0, 0.32f, 0.055f}, {0.125f, 0.13f, 0.060f}, 0.05f).cone(NECK, {0, -0.065f, 0.012f}, {0, -0.010f, 0.004f}, 0.082f, 0.070f, 0.04f).box(PELVIS, {0, -0.138f, 0}, {0.35f, 0.20f, 0.35f}, 0.004f, 0.004f).carve();  // it ends behind the belt
    for (int i = 0; i < 2; i++) { float d = i ? -1.f : 1.f; int A = i ? ARM_L : ARM_R; (void)d; s.ell(A, {0, -0.015f, 0}, {0.064f, 0.076f, 0.066f}, 0.05f).cone(A, {0, -0.04f, 0}, {0, -f.arm + 0.045f, 0.002f}, 0.057f, 0.049f, 0.03f).ell(A, {0, -f.arm + 0.045f, 0.002f}, {0.056f, 0.022f, 0.056f}, 0.012f); }
    Limb arm[2]; for (int i = 0; i < 2; i++) { arm[i] = sleeve(o, f, i, 0.056f, f.arm - 0.030f, 1); for (int k = 0; k < 3; k++) { const float y = f.arm - 0.046f - 0.019f * k, a0 = 70.f * k + 40 * i; arm[i].fold(a0, y, a0 + 178, y - 0.006f, 0.005f, 0.0072f, 0.0064f - 0.0012f * k); arm[i].fold(a0 + 168, y - 0.004f, a0 + 345, y + 0.004f, -0.005f, 0.0072f, 0.0060f - 0.0012f * k); } }
    const mat4 toChest = rigidInverse(b[CHEST]);
    s.bump = [=](V q) {
        const V c = toChest.pt(q); const int i = c.x > 0 ? 0 : 1; float a, h; arm[i].at(q, a, h); const float on = smooth(0.105f, 0.150f, std::fabs(c.x)) * smooth(-0.060f, 0.0f, h), pit = near(q, b[CHEST].pt({i ? -0.15f : 0.15f, 0.33f, -0.03f}), 0.17f);
        return on * arm[i].height(a, h) - 0.0035f * on * std::exp(-std::pow((h - 0.012f - 0.012f * std::cos(a)) / 0.0045f, 2.f)) + 0.0085f * pit * (cloth3(q, {0.35f, 0.9f, 0.3f}, 34, 51) - 0.5f) + 0.0042f * (cloth3(q, {-0.6f, 0.7f, 0.4f}, 46, 57) - 0.5f);
    }; s.paint = fabric({0.112f, 0.112f, 0.082f}, true);
    // --- plate carrier, pouches, belt
    Part& v = o.part(T_FABRIC, 9, 0.0046f, 0.06f);
    v.box(CHEST, {0, 0.255f, -0.098f}, {0.128f, 0.148f, 0.030f}, 0.026f, 0.02f, {0.06f, 0, 0}).box(CHEST, {0, 0.265f, 0.095f}, {0.128f, 0.155f, 0.030f}, 0.026f, 0.02f, {-0.05f, 0, 0}).cone(CHEST, {0, 0.115f, 0}, {0, 0.215f, 0}, 0.128f, 0.128f, 0.02f, {1.30f, 1, 0.98f});
    for (float d : {-1.f, 1.f}) { rib(v, CHEST, {0.088f * d, 0.385f, -0.108f}, {0.092f * d, 0.462f, -0.030f}, 0.027f, 0.011f, {1, 0, 0}); rib(v, CHEST, {0.092f * d, 0.462f, -0.034f}, {0.092f * d, 0.458f, 0.050f}, 0.027f, 0.012f); rib(v, CHEST, {0.092f * d, 0.458f, 0.046f}, {0.088f * d, 0.395f, 0.105f}, 0.027f, 0.011f, {1, 0, 0}); }
    v.bump = [=](V q) {  // webbing is sewn down every four centimetres, so each stretch bows out a little
        const V c = toChest.pt(q); const float row = (c.y - 0.128f) / 0.034f, y = std::fabs(row - std::floor(row) - 0.5f), x = c.x / 0.040f, bow = std::fabs(x - std::floor(x) - 0.5f) * 2, on = smooth(0.070f, 0.085f, std::fabs(c.z)) * smooth(0.120f, 0.128f, c.y) * smooth(0.372f, 0.362f, c.y) * smooth(0.128f, 0.120f, std::fabs(c.x));
        return on * smooth(0.36f, 0.28f, y) * (0.0040f - 0.0026f * bow * bow * bow) + 0.0026f * (cloth3(q, {0.2f, 1, 0.1f}, 50, 61) - 0.5f) + 0.003f * (fbm3(q * 14, 2, 3) - 0.5f);
    }; v.paint = fabric({0.058f, 0.060f, 0.040f}, false);
    Part& bt = o.part(T_FABRIC, 10, 0.0046f, 0.05f); bt.cone(PELVIS, {0, 0.055f, 0}, {0, 0.095f, 0}, 0.128f, 0.128f, 0.002f, {1.25f, 1, 1}).box(PELVIS, {0, 0.297f, 0}, {0.3f, 0.20f, 0.3f}, 0.003f, 0.012f).carve().box(PELVIS, {0, -0.147f, 0}, {0.3f, 0.20f, 0.3f}, 0.003f, 0.012f).carve(); bt.paint = fabric({0.046f, 0.045f, 0.032f}, false);
    Part& k = o.part(T_FABRIC, 10, 0.0046f, 0.05f);
    for (int i = 0; i < 3; i++) { float x = -0.084f + i * 0.084f; k.box(CHEST, {x, 0.150f, -0.146f}, {0.036f, 0.062f, 0.021f}, 0.010f, 0.002f, {0.04f, 0, 0}); k.box(CHEST, {x, 0.192f, -0.150f}, {0.038f, 0.026f, 0.022f}, 0.007f, 0.001f, {0.04f, 0, 0}); }
    k.box(CHEST, {-0.078f, 0.300f, -0.143f}, {0.030f, 0.046f, 0.019f}, 0.008f, 0.002f).box(CHEST, {0.060f, 0.315f, -0.138f}, {0.050f, 0.022f, 0.008f}, 0.005f, 0.002f); k.box(PELVIS, {0.150f, 0.02f, 0.015f}, {0.022f, 0.062f, 0.046f}, 0.012f, 0.004f).box(PELVIS, {-0.146f, 0.040f, -0.010f}, {0.022f, 0.046f, 0.040f}, 0.012f, 0.004f);
    k.bump = [](V q) { return 0.0022f * (cloth3(q, {0.5f, 0.8f, 0.2f}, 66, 71) - 0.5f); }; k.paint = fabric({0.072f, 0.070f, 0.046f}, false);
    Part& pk = o.part(T_FABRIC, 8, 0.0052f, 0.05f);
    pk.box(CHEST, {0, 0.275f, 0.158f}, {0.112f, 0.110f, 0.044f}, 0.036f, 0.01f, {0.05f, 0, 0}).ell(CHEST, {0, 0.235f, 0.178f}, {0.106f, 0.086f, 0.050f}, 0.03f).box(CHEST, {0, 0.215f, 0.216f}, {0.066f, 0.050f, 0.020f}, 0.014f, 0.004f, {0.03f, 0, 0}); for (float d : {-1.f, 1.f}) pk.box(CHEST, {0.118f * d, 0.225f, 0.150f}, {0.022f, 0.056f, 0.032f}, 0.014f, 0.006f);
    pk.box(CHEST, {0, 0.382f, 0.158f}, {0.117f, 0.016f, 0.053f}, 0.014f, 0.005f, {0.10f, 0, 0}).box(CHEST, {0, 0.350f, 0.209f}, {0.110f, 0.040f, 0.007f}, 0.006f, 0.006f, {0.10f, 0, 0}).cone(CHEST, {-0.150f, 0.118f, 0.172f}, {0.150f, 0.118f, 0.172f}, 0.046f, 0.046f, 0.003f);
    pk.bump = [=](V q) { const V c = toChest.pt(q); const float roll = smooth(0.166f, 0.160f, c.y), a = std::atan2(c.y - 0.118f, c.z - 0.172f), rr = length(V{0, c.y - 0.118f, c.z - 0.172f}); return (1 - roll) * (0.0090f * (cloth3(q, {0.5f, 0.75f, 0.2f}, 36, 73) - 0.5f) + 0.0030f * (cloth3(q, {-0.5f, 0.6f, 0.3f}, 64, 77) - 0.5f)) + roll * (0.0040f * (cloth3(q, {1, 0.1f, 0.1f}, 42, 79) - 0.5f) + (std::fabs(c.x) > 0.146f ? 0.006f * std::sin(rr * 420 + a) : 0.f)); };
    pk.paint = [=](const Spot& q) { const V c = toChest.pt(q.p); return fabric(c.y < 0.163f ? V{0.036f, 0.042f, 0.030f} : V{0.066f, 0.065f, 0.043f}, false)(q); };
    Part& st = o.part(T_FABRIC, 12, 0.0036f, 0.03f);
    for (float d : {-1.f, 1.f}) { st.box(CHEST, {0.062f * d, 0.345f, 0.2195f}, {0.0125f, 0.052f, 0.0030f}, 0.0022f, 0.001f, {0.10f, 0, 0}).box(CHEST, {0.062f * d, 0.276f, 0.2290f}, {0.0125f, 0.034f, 0.0030f}, 0.0022f, 0.001f, {0.08f, 0, 0}); st.cone(CHEST, {0.079f * d, 0.118f, 0.172f}, {0.101f * d, 0.118f, 0.172f}, 0.0495f, 0.0495f, 0.001f).box(CHEST, {0.300f * d, 0.118f, 0.172f}, {0.197f, 0.1f, 0.1f}, 0.002f, 0.001f).carve(); }
    st.box(CHEST, {0, 0.118f, 0.172f}, {0.079f, 0.055f, 0.1f}, 0.002f, 0.001f).carve();
    st.paint = fabric({0.030f, 0.030f, 0.022f}, false);
    Part& r = o.part(T_PLASTIC_BLACK, 8, 0.004f); for (float d : {-1.f, 1.f}) r.box(CHEST, {0.062f * d, 0.302f, 0.2300f}, {0.0170f, 0.0120f, 0.0052f}, 0.003f, 0.001f, {0.08f, 0, 0}); r.box(CHEST, {-0.078f, 0.345f, -0.146f}, {0.024f, 0.030f, 0.014f}, 0.004f, 0.001f).cone(CHEST, {-0.094f, 0.360f, -0.142f}, {-0.100f, 0.480f, -0.130f}, 0.0042f, 0.0032f, 0.001f).box(PELVIS, {0, 0.075f, -0.124f}, {0.026f, 0.019f, 0.006f}, 0.003f, 0.001f); r.paint = finish({0.035f, 0.035f, 0.037f}, 0.2f, 0.8f);
    // --- head: a monitor lizard, broad at the jaw and flat on top
    const V hide{0.135f, 0.125f, 0.085f}, belly{0.33f, 0.28f, 0.19f};
    Part& h = o.part(T_SCALES, 5.5f, 0.0036f, 0.05f);
    h.cone(NECK, {0, -0.055f, 0.012f}, {0, 0.085f, 0.004f}, 0.070f, 0.062f).ell(HEAD, {0, 0.040f, 0.020f}, {0.071f, 0.062f, 0.090f}, 0.05f).cone(HEAD, {0, 0.046f, -0.030f}, {0, 0.026f, -0.180f}, 0.056f, 0.029f, 0.035f, {1.10f, 0.80f, 1}).ell(HEAD, {0, 0.022f, -0.178f}, {0.032f, 0.023f, 0.030f}, 0.018f);
    for (float d : {-1.f, 1.f}) {
        h.ell(HEAD, {0.052f * d, 0.006f, 0.012f}, {0.028f, 0.042f, 0.056f}, 0.035f);  // jaw muscle
        h.cone(HEAD, {0.044f * d, 0.082f, -0.020f}, {0.036f * d, 0.066f, -0.092f}, 0.0130f, 0.0090f, 0.018f); h.ell(HEAD, {0.054f * d, 0.057f, -0.058f}, {0.016f, 0.0118f, 0.0168f}, 0.006f).carve();
        h.cone(HEAD, {0.0555f * d, 0.0675f, -0.036f}, {0.0525f * d, 0.0675f, -0.078f}, 0.0062f, 0.0052f, 0.004f); h.cone(HEAD, {0.0565f * d, 0.0475f, -0.040f}, {0.0525f * d, 0.0485f, -0.078f}, 0.0052f, 0.0045f, 0.004f); h.cone(HEAD, {0.0565f * d, 0.050f, -0.038f}, {0.0560f * d, 0.065f, -0.037f}, 0.0044f, 0.0048f, 0.003f);  // lids
        h.cone(HEAD, {0.030f * d, 0.052f, -0.095f}, {0.018f * d, 0.040f, -0.165f}, 0.0085f, 0.0060f, 0.016f); h.ell(HEAD, {0.018f * d, 0.036f, -0.193f}, {0.0050f, 0.0045f, 0.0075f}, 0.004f).carve(); h.ell(HEAD, {0.071f * d, 0.040f, 0.030f}, {0.006f, 0.013f, 0.011f}, 0.007f).carve();
        h.cone(HEAD, {0.055f * d, 0.013f, -0.030f}, {0.028f * d, 0.010f, -0.172f}, 0.0100f, 0.0075f, 0.010f);  // upper lip
        h.cone(NECK, {0.045f * d, -0.05f, -0.02f}, {0.040f * d, 0.075f, 0.012f}, 0.024f, 0.022f, 0.03f);
    }
    h.ell(HEAD, {0, -0.012f, -0.100f}, {0.042f, 0.018f, 0.090f}, 0.006f).carve();  // roof of the mouth
    for (int i = 0; i < 11; i++) { const float t = i / 10.f, l = 0.010f + 0.008f * std::sin(PI * std::min(1.f, t * 1.3f)); if (i < 5) h.cone(HEAD, {0, 0.096f - 0.020f * t * t * 4, -0.005f + 0.115f * t}, {0, 0.096f - 0.020f * t * t * 4 + l, 0.010f + 0.125f * t}, 0.0085f, 0.0022f, 0.007f); else h.cone(NECK, {0, 0.135f - 0.185f * t, 0.052f + 0.022f * t}, {0, 0.135f - 0.185f * t + l * 0.55f, 0.056f + 0.022f * t + l * 0.8f}, 0.0085f, 0.0022f, 0.007f); }  // a low crest from the crown down the neck
    const mat4 toHead = rigidInverse(b[HEAD]), toNeck = rigidInverse(b[NECK]); auto plated = [=](V q) { const V l = toHead.pt(q), n = toNeck.pt(q); return std::max(smooth(0.045f, 0.075f, l.y) * smooth(-0.21f, -0.17f, l.z) * smooth(0.030f, 0.012f, std::fabs(l.y - 0.057f) + 0.35f * std::max(0.f, 0.040f - std::fabs(l.x))) , smooth(0.070f, 0.088f, l.y + 0.25f * std::max(0.f, -l.z - 0.05f)) ) + smooth(0.020f, 0.055f, n.z) * smooth(0.10f, 0.05f, n.y); };
    V nk = b[NECK].pt({0, 0.02f, 0}), hd = b[HEAD].pt({0, 0.05f, -0.02f}); h.bump = [=](V q) { float n = near(q, nk, 0.15f), m = near(q, hd, 0.14f); return 0.0048f * n * (cloth3(q, {0.15f, 1, 0.2f}, 64, 81) - 0.5f) + 0.0030f * m * (cloth3(q, {0.5f, 0.6f, 0.6f}, 95, 87) - 0.5f) + 0.0020f * (fbm3(q * 60, 2, 4) - 0.5f) + 0.0034f * (scute3(q * 62, 311) - 0.6f) * plated(q); };
    h.paint = [=](const Spot& q) { V l = rigidInverse(b[HEAD]).pt(q.p); V c = finish(hide, 0.35f, 0.8f, 0, hide * 0.60f)(q); const float pl = plated(q.p), sc = scute3(q.p * 62, 311); c = c * lerp(1.f, 0.45f + 0.62f * sc, pl * 0.85f); const float band = smooth(0.44f, 0.60f, 0.5f + 0.5f * std::sin(l.z * 95 + 2.4f * fbm3(q.p * 16, 2, 77))) * smooth(-0.02f, 0.03f, l.y); c = lerp(c, c * V{0.42f, 0.44f, 0.46f}, band * 0.75f); c = lerp(c, V{0.27f, 0.215f, 0.085f}, smooth(0.70f, 0.78f, fbm3(q.p * 44, 2, 78)) * 0.55f); float pale = smooth(0.030f, -0.01f, l.y) * smooth(0.05f, -0.02f, l.z); return lerp(c, finish(belly, 0.3f, 0.6f)(q), pale * 0.6f); };
    Part& j = o.part(T_SCALES, 5.5f, 0.0036f, 0.012f); j.cone(JAW, {0, -0.020f, 0.000f}, {0, -0.012f, -0.168f}, 0.046f, 0.0235f, 0.02f, {1.08f, 0.58f, 1}).ell(JAW, {0, -0.013f, -0.166f}, {0.027f, 0.014f, 0.026f}, 0.012f).ell(JAW, {0, 0.020f, -0.095f}, {0.036f, 0.026f, 0.085f}, 0.006f).carve(); for (float d : {-1.f, 1.f}) j.cone(JAW, {0.047f * d, -0.012f, -0.01f}, {0.024f * d, -0.006f, -0.163f}, 0.0095f, 0.0068f, 0.010f); j.ell(JAW, {0, -0.040f, 0.006f}, {0.044f, 0.030f, 0.060f}, 0.03f);
    j.bump = [](V q) { return 0.0032f * (cloth3(q, {0.3f, 0.5f, 0.8f}, 80, 91) - 0.5f) + 0.0024f * (fbm3(q * 60, 2, 4) - 0.5f); }; j.paint = finish(lerp(hide, belly, 0.55f), 0.40f, 0.7f);
    Part& g = o.part(T_FLESH, 9, 0.0045f, 0.012f); g.ell(JAW, {0, -0.004f, -0.080f}, {0.028f, 0.009f, 0.070f}, 0.01f).ell(HEAD, {0, 0.012f, -0.05f}, {0.040f, 0.022f, 0.070f}, 0.01f); g.paint = finish({0.26f, 0.095f, 0.085f}, 0.3f, 0.3f);
    Part& th = o.part(T_BONE, 12, 0.0019f, 0.01f); for (float d : {-1.f, 1.f}) for (int i = 0; i < 9; i++) { float z = -0.050f - i * 0.0152f, x = lerp(0.0480f, 0.0235f, i / 8.f), l = 0.0085f + 0.0035f * ((i * 7) % 3 == 0) + (i == 7 ? 0.003f : 0); th.cone(HEAD, {x * d, 0.009f, z}, {x * d * 0.99f, 0.005f - l, z + 0.002f}, 0.0027f, 0.0008f, 0.001f); if (i & 1) th.cone(JAW, {x * d * 0.88f, -0.002f, z}, {x * d * 0.88f, 0.0065f, z + 0.002f}, 0.0024f, 0.0008f, 0.001f); } th.paint = finish({0.50f, 0.42f, 0.27f}, 0.3f, 0.2f);
    Part& e = o.part(T_GLOW, 1, 0.0013f, 0.01f); for (float d : {-1.f, 1.f}) e.ell(HEAD, {0.0470f * d, 0.0570f, -0.058f}, {0.0135f, 0.0125f, 0.0145f}, 0); e.paint = [=](const Spot& q) { V l = rigidInverse(b[HEAD]).pt(q.p); float r = std::sqrt((l.y - 0.057f) * (l.y - 0.057f) + (l.z + 0.061f) * (l.z + 0.061f)); const float a = std::atan2(l.y - 0.057f, l.z + 0.061f), slit = std::fabs(l.z + 0.061f) - 0.0024f * std::sqrt(std::max(0.f, 1 - std::pow((l.y - 0.057f) / 0.0088f, 2.f))); V iris = lerp(V{0.30f, 0.165f, 0.028f}, V{0.13f, 0.045f, 0.010f}, smooth(0.0035f, 0.0098f, r)) * (0.70f + 0.60f * noise3({a * 9, r * 260, 3}, 12)); iris = lerp(iris, V{0.030f, 0.016f, 0.008f}, smooth(0.0098f, 0.0118f, r)); return lerp(V{0.003f, 0.003f, 0.003f}, iris, smooth(0.0002f, 0.0014f, slit)); };
    // --- forearms and hands
    Part& a = o.part(T_SCALES, 5.5f, 0.0040f, 0.045f); for (int i = 0; i < 2; i++) { int A = i ? ARM_L : ARM_R, F = A + 1, H = A + 2; a.cone(A, {0, -f.arm + 0.09f, 0}, {0, -f.arm, 0}, 0.044f, 0.040f).cone(F, {0, 0, 0}, {0, -f.fore * 0.35f, 0.004f}, 0.040f, 0.044f, 0.03f).cone(F, {0, -f.fore * 0.35f, 0.004f}, {0, -f.fore, 0}, 0.044f, 0.0265f, 0.03f).cone(F, {0.016f, -0.015f, -0.014f}, {0.006f, -f.fore * 0.78f, -0.008f}, 0.026f, 0.013f, 0.009f).cone(F, {-0.016f, -0.020f, -0.010f}, {-0.007f, -f.fore * 0.74f, -0.006f}, 0.024f, 0.012f, 0.009f).ell(F, {0, 0.004f, 0.030f}, {0.017f, 0.024f, 0.016f}, 0.014f); hand(a, H, 1, i ? HP_CUP : HP_TRIGGER, f.hand, 1.0f, 0.014f); }
    const mat4 toFore[2] = {rigidInverse(b[FORE_R]), rigidInverse(b[FORE_L])}; auto outer = [=](V q) { float m = 0; for (const mat4& t : toFore) { const V l = t.pt(q); if (l.y > 0.03f || l.y < -0.27f || std::fabs(l.x) > 0.09f || std::fabs(l.z) > 0.09f) continue; m = std::max(m, smooth(0.004f, 0.024f, l.z) * smooth(0.03f, 0.0f, l.y) * smooth(-0.27f, -0.22f, l.y)); } return m; };
    a.bump = [=](V q) { return 0.0030f * (cloth3(q, {0.4f, 0.8f, 0.4f}, 88, 93) - 0.5f) + 0.0024f * (fbm3(q * 55, 2, 4) - 0.5f) + 0.0036f * (scute3(q * 58, 313) - 0.6f) * outer(q); }; a.paint = [=](const Spot& q) { V c = finish(hide, 0.35f, 0.9f, 0, hide * 0.60f)(q); c = c * lerp(1.f, 0.45f + 0.62f * scute3(q.p * 58, 313), outer(q.p) * 0.85f); return lerp(c, V{0.27f, 0.215f, 0.085f}, smooth(0.70f, 0.78f, fbm3(q.p * 44, 2, 78)) * 0.45f); };
    Part& c = o.part(T_BONE, 10, 0.0026f, 0.02f); claws(c, HAND_R, 1, HP_TRIGGER, f.hand); claws(c, HAND_L, 1, HP_CUP, f.hand); c.paint = finish({0.060f, 0.050f, 0.040f}, 0.3f, 0.6f);
    return o.build();
}

SculptMesh brute() {
    EnemyPose p{}; p.type = E_BRUTE; p.attack = 0.2f; mat4 b[WALKER_BONES]; const Frame_& f = BRUTE; poseWalker(f, p, b); Sculptor o(b, WALKER_BONES);
    boots(o, 1.16f, f.shin, f.ankle, 1.12f); trousers(o, f, 1.12f, 0.128f, 0.082f, 0.182f, {0.052f, 0.056f, 0.072f});
    const V skin{0.185f, 0.130f, 0.102f}, raw{0.150f, 0.082f, 0.070f};
    // --- shirt over a heavy gut
    Part& s = o.part(T_FABRIC, 6, 0.0075f, 0.09f);
    s.cone(PELVIS, {0, 0.105f, 0}, {0, 0.17f, -0.01f}, 0.184f, 0.195f, 0.06f, {1.18f, 1, 1}).ell(CHEST, {0, 0.125f, -0.055f}, {0.232f, 0.190f, 0.205f}, 0.08f).ell(CHEST, {0, 0.340f, 0.020f}, {0.262f, 0.200f, 0.185f}, 0.10f).cone(CHEST, {-0.200f, 0.455f, 0.030f}, {0.200f, 0.455f, 0.030f}, 0.108f, 0.108f, 0.08f).cone(NECK, {0, -0.06f, 0.05f}, {0, 0.02f, 0.02f}, 0.150f, 0.128f, 0.08f).box(PELVIS, {0, -0.255f, 0}, {0.5f, 0.31f, 0.5f}, 0.004f, 0.004f).carve();
    Sculptor::Part body = s;  // the shirt without its sleeves
    for (int i = 0; i < 2; i++) { int A = i ? ARM_L : ARM_R; s.ell(A, {0, -0.020f, 0}, {0.093f, 0.104f, 0.098f}, 0.07f).cone(A, {0, -0.05f, 0}, {0, -0.190f, 0.004f}, 0.089f, 0.087f, 0.04f).box(A, {0, -0.395f, 0}, {0.2f, 0.20f, 0.2f}, 0.004f, 0.004f).carve(); }
    Limb arm[2]; for (int i = 0; i < 2; i++) arm[i] = sleeve(o, f, i, 0.094f, 0.205f, 1.12f);
    V ar[2] = {b[CHEST].pt({0.21f, 0.38f, -0.06f}), b[CHEST].pt({-0.21f, 0.38f, -0.06f})}, gut = b[CHEST].pt({0, 0.0f, -0.2f}); const mat4 toChest = rigidInverse(b[CHEST]);
    s.bump = [=](V q) {
        const V c = toChest.pt(q); const int i = c.x > 0 ? 0 : 1; float a, h; arm[i].at(q, a, h); const float on = smooth(0.180f, 0.240f, std::fabs(c.x)) * smooth(-0.090f, 0.0f, h), hem = 0.166f + 0.004f * std::sin(a * 2), waist = near(q, V{q.x, gut.y - 0.02f, q.z}, 0.16f);
        const float pit = std::max(near(q, ar[0], 0.22f), near(q, ar[1], 0.22f));
        return on * (1.15f * arm[i].height(a, h) - 0.0050f * std::exp(-std::pow((h - 0.014f - 0.016f * std::cos(a)) / 0.0060f, 2.f)) + 0.0045f * smooth(hem - 0.003f, hem + 0.003f, h) - 0.0024f * std::exp(-std::pow((h - hem - 0.007f) / 0.0040f, 2.f)))
            + 0.0135f * std::max(pit * 0.8f, waist) * (cloth3(q, {0.25f, 0.95f, 0.3f}, 32, 151) - 0.5f) + 0.0050f * (cloth3(q, {-0.6f, 0.7f, 0.4f}, 48, 157) - 0.5f);
    }; s.paint = fabric({0.070f, 0.084f, 0.122f}, false);
    // --- riot vest
    Part& v = o.part(T_FABRIC, 8, 0.0070f, 0.08f);
    v.cone(CHEST, {0, 0.045f, -0.050f}, {0, 0.150f, -0.066f}, 0.212f, 0.222f, 0.04f, {1.12f, 1, 1}).ell(CHEST, {0, 0.145f, -0.075f}, {0.244f, 0.185f, 0.213f}, 0.05f).ell(CHEST, {0, 0.330f, 0.005f}, {0.245f, 0.185f, 0.205f}, 0.09f).box(CHEST, {0, 0.25f, 0.340f}, {0.45f, 0.45f, 0.30f}, 0.006f, 0.008f).carve().box(CHEST, {0, 0.300f, 0.192f}, {0.170f, 0.190f, 0.038f}, 0.030f, 0.02f).box(CHEST, {0, 0.62f, 0}, {0.40f, 0.10f, 0.40f}, 0.02f, 0.02f).carve().box(CHEST, {0, -0.165f, 0}, {0.45f, 0.20f, 0.45f}, 0.006f, 0.008f).carve(); for (float d : {-1.f, 1.f}) { v.ell(CHEST, {0.300f * d, 0.445f, 0.0f}, {0.105f, 0.190f, 0.230f}, 0.02f).carve(); }
    v.bump = [=](V q) { V l = rigidInverse(b[CHEST]).pt(q); float seam = 0; for (float y : {0.04f, 0.14f, 0.24f, 0.34f}) seam = std::max(seam, 1 - smooth(0.002f, 0.010f, std::fabs(l.y - y))); return 0.0040f * (cloth3(q, {0.2f, 1, 0.1f}, 40, 161) - 0.5f) - 0.005f * seam; }; v.paint = fabric({0.030f, 0.031f, 0.034f}, false);
    { Sculptor::Part plate = v; plate.bump = nullptr; v.shape = [plate, body, toChest](V q) {  // where the belly pushes through, the vest follows the shirt a little further out
        const V l = toChest.pt(q), e{(std::fabs(l.x) - 0.300f) / 0.105f, (l.y - 0.445f) / 0.190f, l.z / 0.230f}; const float d0 = plate.dist(q), d1 = std::max({body.dist(q) - 0.020f, l.z - 0.040f, 0.037f - l.y, l.y - 0.400f, 0.105f * (1 - length(e))}), k = std::max(0.016f - std::fabs(d0 - d1), 0.f); return std::min(d0, d1) - k * k / 0.064f; }; }
    Part& ss = o.part(T_FABRIC, 11, 0.0055f, 0.09f); ss.s = s.s; ss.paint = fabric({0.034f, 0.034f, 0.036f}, false);  // shoulder straps: a band of the shirt's own surface, a little further out, so they bend with it
    ss.shape = [&s, toChest](V q) { const V l = toChest.pt(q); const float band = std::max(std::fabs(std::fabs(l.x) - 0.132f) - 0.034f, 0.415f - l.y), skin = s.full(q) - 0.011f, k = std::max(0.008f - std::fabs(band - skin), 0.0f); return std::max(band, skin) + k * k / 0.032f; };
    Part& w = o.part(T_FABRIC, 11, 0.0055f, 0.08f);  // side straps, tight round the body and under the back plate
    w.ell(CHEST, {0, 0.125f, -0.055f}, {0.247f, 0.205f, 0.220f}, 0.0f).ell(CHEST, {0, 0.340f, 0.020f}, {0.274f, 0.214f, 0.198f}, 0.11f).box(CHEST, {0, 0.2f, -0.300f}, {0.5f, 0.5f, 0.300f}, 0.002f, 0.002f).carve().box(CHEST, {0, 0.440f, 0}, {0.5f, 0.20f, 0.5f}, 0.002f, 0.002f).carve().box(CHEST, {0, 0.175f, 0}, {0.5f, 0.019f, 0.5f}, 0.002f, 0.002f).carve().box(CHEST, {0, -0.092f, 0}, {0.5f, 0.20f, 0.5f}, 0.002f, 0.002f).carve(); w.paint = fabric({0.034f, 0.034f, 0.036f}, false);
    Part& k = o.part(T_LEATHER, 6, 0.0060f, 0.05f); k.cone(PELVIS, {0, 0.040f, 0}, {0, 0.098f, 0}, 0.213f, 0.213f, 0.002f, {1.16f, 1, 1.0f}).box(PELVIS, {0, 0.302f, 0}, {0.4f, 0.21f, 0.4f}, 0.004f, 0.014f).carve().box(PELVIS, {0, -0.170f, 0}, {0.4f, 0.21f, 0.4f}, 0.004f, 0.014f).carve().box(PELVIS, {0, 0.066f, -0.210f}, {0.034f, 0.026f, 0.006f}, 0.004f, 0.001f).box(PELVIS, {0.249f, 0.01f, 0.0f}, {0.030f, 0.085f, 0.055f}, 0.014f, 0.004f).box(PELVIS, {-0.246f, 0.04f, -0.03f}, {0.028f, 0.052f, 0.046f}, 0.012f, 0.004f).box(PELVIS, {-0.232f, 0.04f, 0.075f}, {0.028f, 0.045f, 0.036f}, 0.012f, 0.004f); k.paint = finish({0.055f, 0.045f, 0.038f}, 0.3f, 1.3f);
    Part& sh = o.part(T_LEATHER, 6, 0.0050f, 0.05f); for (int i = 0; i < 6; i++) { float t = i / 5.f; sh.box(CHEST, {lerp(-0.155f, 0.150f, t), lerp(0.430f, 0.150f, t), -0.262f + 0.045f * std::fabs(t - 0.6f)}, {0.040f, 0.0085f, 0.024f}, 0.006f, 0.012f, {0, 0, -0.74f}); } for (int i = 0; i < 9; i++) { const float t = (i + 0.5f) / 9; sh.box(CHEST, {lerp(-0.155f, 0.150f, t), lerp(0.430f, 0.150f, t), -0.282f + 0.045f * std::fabs(t - 0.6f)}, {0.0135f, 0.0125f, 0.0125f}, 0.006f, 0.003f, {0, 0, -0.74f}); } sh.paint = finish({0.085f, 0.055f, 0.034f}, 0.3f, 1.2f);
    Part& rd = o.part(T_PAINT, 6, 0.0032f); for (int i = 0; i < 9; i++) { float t = (i + 0.5f) / 9; V c{lerp(-0.155f, 0.150f, t), lerp(0.430f, 0.150f, t), -0.279f + 0.045f * std::fabs(t - 0.6f)}, d = V{0.68f, 0.73f, 0} * 0.034f; rd.cone(CHEST, c - d, c + d, 0.0092f, 0.0092f, 0.0005f); } rd.paint = [=](const Spot& q) { V l = rigidInverse(b[CHEST]).pt(q.p); float t = (l.x + 0.155f) / 0.305f, y = l.y - lerp(0.430f, 0.150f, t); return y < -0.016f ? V{0.36f, 0.24f, 0.09f} : V{0.22f, 0.022f, 0.018f}; };
    // --- wild boar
    Part& h = o.part(T_SKIN, 5, 0.0048f, 0.07f);
    h.cone(NECK, {0, -0.10f, 0.036f}, {0, 0.06f, 0.0f}, 0.120f, 0.118f, 0.02f, {1.05f, 1, 1}).ell(HEAD, {0, 0.045f, -0.020f}, {0.108f, 0.112f, 0.125f}, 0.07f).cone(HEAD, {0, 0.030f, -0.075f}, {0, -0.022f, -0.262f}, 0.096f, 0.057f, 0.05f, {0.98f, 0.98f, 1}).cone(HEAD, {0, -0.024f, -0.262f}, {0, -0.029f, -0.288f}, 0.056f, 0.060f, 0.010f, {1.0f, 0.84f, 1}).ell(HEAD, {0, -0.027f, -0.338f}, {0.070f, 0.060f, 0.022f}, 0.004f).carve();
    for (float d : {-1.f, 1.f}) {
        h.ell(HEAD, {0.018f * d, -0.028f, -0.318f}, {0.0095f, 0.0130f, 0.018f}, 0.006f).carve(); h.ell(HEAD, {0.082f * d, -0.045f, -0.020f}, {0.052f, 0.072f, 0.082f}, 0.05f);  // jowl
        h.cone(HEAD, {0.072f * d, 0.108f, -0.080f}, {0.034f * d, 0.090f, -0.140f}, 0.022f, 0.016f, 0.03f); h.ell(HEAD, {0.072f * d, 0.066f, -0.118f}, {0.018f, 0.0130f, 0.022f}, 0.008f).carve(); h.cone(HEAD, {0.082f * d, 0.076f, -0.098f}, {0.056f * d, 0.077f, -0.134f}, 0.0075f, 0.0065f, 0.005f); h.cone(HEAD, {0.082f * d, 0.053f, -0.098f}, {0.056f * d, 0.055f, -0.134f}, 0.0070f, 0.0060f, 0.005f);
        h.cone(HEAD, {0.050f * d, 0.010f, -0.130f}, {0.034f * d, -0.012f, -0.240f}, 0.022f, 0.016f, 0.02f);
        h.cone(HEAD, {0.088f * d, 0.118f, 0.010f}, {0.150f * d, 0.150f, -0.015f}, 0.030f, 0.024f, 0.02f, {1, 1, 0.42f}).cone(HEAD, {0.150f * d, 0.150f, -0.015f}, {0.172f * d, 0.108f, -0.050f}, 0.028f, 0.008f, 0.02f, {1, 1, 0.42f});  // folded ear
    }
    h.ell(HEAD, {0, -0.068f, -0.180f}, {0.052f, 0.022f, 0.110f}, 0.006f).carve();
    V sn = b[HEAD].pt({0, 0.02f, -0.18f}), nk = b[NECK].pt({0, -0.02f, 0}); h.bump = [=](V q) { return 0.0068f * near(q, sn, 0.13f) * (cloth3(q, {0.1f, 0.5f, 0.9f}, 62, 171) - 0.5f) + 0.0075f * near(q, nk, 0.24f) * (cloth3(q, {0.1f, 1, 0.2f}, 38, 173) - 0.5f) + 0.0050f * (fbm3(q * 34, 3, 4) - 0.5f); };
    h.paint = [=](const Spot& q) { V l = rigidInverse(b[HEAD]).pt(q.p); V c = finish(skin * 0.62f, 0.45f, 0.5f, 0, skin * 0.36f)(q); float snout = smooth(-0.20f, -0.28f, l.z); return lerp(c, finish(raw * 0.75f, 0.4f, 0.4f)(q), snout * 0.8f); };
    Part& j = o.part(T_SKIN, 5, 0.0048f, 0.014f); j.cone(JAW, {0, -0.086f, -0.020f}, {0, -0.084f, -0.236f}, 0.072f, 0.041f, 0.02f, {1.08f, 0.68f, 1}).ell(JAW, {0, -0.105f, 0.0f}, {0.088f, 0.055f, 0.100f}, 0.05f).ell(JAW, {0, -0.050f, -0.180f}, {0.044f, 0.022f, 0.095f}, 0.006f).carve(); j.bump = [](V q) { return 0.0060f * (cloth3(q, {0.1f, 0.7f, 0.7f}, 48, 181) - 0.5f); }; j.paint = finish(skin * 0.60f, 0.45f, 0.5f, 0, raw * 0.55f);
    Part& g = o.part(T_FLESH, 7, 0.0060f, 0.02f); g.ell(JAW, {0, -0.066f, -0.150f}, {0.032f, 0.010f, 0.075f}, 0.01f); g.paint = finish({0.26f, 0.095f, 0.085f}, 0.3f, 0.3f);
    Part& t = o.part(T_BONE, 9, 0.0028f, 0.02f); for (float d : {-1.f, 1.f}) { t.cone(JAW, {0.040f * d, -0.070f, -0.188f}, {0.056f * d, -0.045f, -0.205f}, 0.0100f, 0.0085f, 0.004f).cone(JAW, {0.056f * d, -0.045f, -0.205f}, {0.060f * d, -0.008f, -0.198f}, 0.0085f, 0.0020f, 0.006f).cone(HEAD, {0.042f * d, -0.040f, -0.160f}, {0.060f * d, -0.048f, -0.172f}, 0.0085f, 0.0045f, 0.004f); for (int i = 0; i < 4; i++) t.cone(JAW, {0.024f * d, -0.066f, -0.215f + i * 0.004f}, {0.010f * d + 0.005f * i * d, -0.054f, -0.232f + i * 0.007f}, 0.0042f, 0.0028f, 0.001f); } t.paint = finish({0.44f, 0.36f, 0.22f}, 0.35f, 0.3f);
    Part& e = o.part(T_GLOW, 1, 0.0014f, 0.01f); for (float d : {-1.f, 1.f}) e.ell(HEAD, {0.0650f * d, 0.065f, -0.1135f}, {0.0128f, 0.0122f, 0.0132f}, 0);
    e.paint = [=](const Spot& q) { const V l = rigidInverse(b[HEAD]).pt(q.p); const float y = l.y - 0.0650f, z = l.z + 0.1165f, r = std::sqrt(y * y + z * z), ray = noise3({std::atan2(y, z) * 8, r * 200, 3}, 7), gy = y - 0.0030f, gz = z + 0.0022f; V c = lerp(V{0.20f, 0.115f, 0.085f}, lerp(V{0.150f, 0.058f, 0.016f} * (0.5f + 1.1f * ray), V{0.020f, 0.010f, 0.006f}, smooth(0.0052f, 0.0076f, r)), smooth(0.0088f, 0.0078f, r)); c = lerp(c, V{0.004f, 0.003f, 0.003f}, smooth(0.0036f, 0.0028f, r)); return lerp(c, V{0.9f, 0.9f, 0.9f}, smooth(0.0016f, 0.0009f, std::sqrt(gy * gy + gz * gz))); };
    // --- arms
    Part& a = o.part(T_SKIN, 5, 0.0052f, 0.06f); for (int i = 0; i < 2; i++) { int A = i ? ARM_L : ARM_R, F = A + 1; a.cone(A, {0, -0.175f, 0}, {0, -f.arm, 0}, 0.074f, 0.064f).ell(A, {0, -0.235f, -0.020f}, {0.060f, 0.075f, 0.056f}, 0.04f).cone(F, {0, 0, 0}, {0, -f.fore * 0.32f, 0.004f}, 0.060f, 0.062f, 0.03f).cone(F, {0, -f.fore * 0.32f, 0.004f}, {0, -f.fore, 0}, 0.062f, 0.038f, 0.04f).cone(F, {0.032f, -0.010f, -0.022f}, {0.012f, -f.fore * 0.70f, -0.012f}, 0.042f, 0.020f, 0.012f).cone(F, {-0.032f, -0.020f, -0.014f}, {-0.012f, -f.fore * 0.68f, -0.008f}, 0.040f, 0.019f, 0.012f).cone(F, {0.004f, -0.030f, 0.030f}, {0.0f, -f.fore * 0.66f, 0.016f}, 0.034f, 0.018f, 0.014f).ell(F, {0, 0.006f, 0.048f}, {0.028f, 0.034f, 0.024f}, 0.018f); }
    a.bump = [](V q) { float ve = 1 - smooth(0.0f, 0.05f, std::fabs(noise3(q * V{17, 8, 17}, 7) - 0.5f)); return 0.0021f * ve + 0.0036f * (fbm3(q * 30, 3, 4) - 0.5f) + 0.0016f * (fbm3(q * 95, 2, 8) - 0.5f); }; a.paint = finish(skin * 0.62f, 0.40f, 0.6f, 0, skin * 0.42f);
    Part& gl = o.part(T_GLOVE, 13, 0.0040f, 0.04f); for (int i = 0; i < 2; i++) { int F = i ? FORE_L : FORE_R; hand(gl, F + 1, 1, i ? HP_CUP : HP_TRIGGER, f.hand, 1.12f, 0.012f); gl.cone(F, {0, -f.fore + 0.070f, 0}, {0, -f.fore - 0.01f, 0}, 0.060f, 0.046f, 0.02f).ell(F, {0, -f.fore + 0.072f, 0}, {0.0635f, 0.0080f, 0.0635f}, 0.004f); } gl.bump = [](V q) { return 0.0030f * (cloth3(q, {0.4f, 0.8f, 0.4f}, 90, 193) - 0.5f); }; gl.paint = finish({0.045f, 0.040f, 0.037f}, 0.3f, 1.2f);
    SculptMesh m = o.build(); Fur fz{T_SKIN, 16000, 0.013f, 0.00034f, 0.34f}; fz.root = 0.55f; fz.tip = 0.95f; fz.curl = 0.10f; const mat4 head = rigidInverse(b[HEAD]);
    fz.flow = [=](V p, V) { return head.pt(p).y > -0.12f && std::fabs(head.pt(p).x) < 0.25f ? V{0, -0.35f, 1} : V{0, -1, 0.1f}; }; grow(m, fz);  // stiff short hair all over
    return m;
}

// A floating thing in a cracked shell. One eye, deep under lids of raw flesh.
SculptMesh watcher() {
    EnemyPose p{}; p.time = 0; mat4 b[MAX_BONES]; poseWatcher(p, b); Sculptor o(b, WATCHER_BONES);
    Part& s = o.part(T_BONE, 3.0f, 0.0065f, 0.05f);  // shell
    s.ell(0, {0, 0.045f, 0.060f}, {0.285f, 0.255f, 0.300f}, 0.02f).ell(0, {0, 0.150f, 0.120f}, {0.200f, 0.170f, 0.230f}, 0.08f).ell(0, {0, 0.02f, -0.275f}, {0.205f, 0.135f, 0.220f}, 0.03f).carve().box(0, {0, -0.330f, 0}, {0.5f, 0.20f, 0.5f}, 0.02f, 0.05f, {0.12f, 0, 0}).carve();
    for (float d : {-1.f, 1.f}) { s.cone(0, {0.150f * d, 0.170f, -0.150f}, {0.055f * d, 0.150f, -0.262f}, 0.050f, 0.028f, 0.05f).cone(0, {0.235f * d, 0.020f, -0.110f}, {0.150f * d, -0.075f, -0.215f}, 0.052f, 0.030f, 0.05f).cone(0, {0.250f * d, 0.060f, 0.060f}, {0.375f * d, 0.045f, 0.130f}, 0.070f, 0.026f, 0.06f).cone(0, {0.150f * d, 0.215f, 0.180f}, {0.200f * d, 0.300f, 0.300f}, 0.045f, 0.012f, 0.04f); } s.cone(0, {0, 0.26f, 0.05f}, {0, 0.315f, 0.24f}, 0.050f, 0.020f, 0.06f);
    s.bump = [](V q) { float c = std::fabs(fbm3(q * 7, 3, 201) - 0.5f), cr = 1 - smooth(0.0f, 0.028f, c); return 0.030f * (fbm3(q * 6, 4, 203) - 0.5f) - 0.011f * cr; };
    s.paint = [](const Spot& q) { V c = finish({0.150f, 0.135f, 0.112f}, 0.5f, 1.0f, 0, {0.085f, 0.078f, 0.070f})(q); float cr = 1 - smooth(0.0f, 0.030f, std::fabs(fbm3(q.p * 7, 3, 201) - 0.5f)); return lerp(c, V{0.10f, 0.022f, 0.018f}, cr * 0.8f); };
    Part& f = o.part(T_FLESH, 3.5f, 0.0060f, 0.05f);  // body
    f.ell(0, {0, -0.015f, 0.010f}, {0.245f, 0.205f, 0.245f}, 0.02f).ell(0, {0, -0.150f, 0.040f}, {0.170f, 0.110f, 0.190f}, 0.07f).ell(0, {0, 0.005f, -0.250f}, {0.098f, 0.080f, 0.120f}, 0.03f).carve(); for (int i = 0; i < 9; i++) { float a = 0.35f + i * 0.70f; f.cone(0, {0.110f * std::cos(a), 0.005f + 0.090f * std::sin(a), -0.205f}, {0.205f * std::cos(a), 0.010f + 0.165f * std::sin(a), -0.095f}, 0.016f, 0.026f, 0.02f); }
    f.bump = [](V q) { return 0.014f * (cloth3(q, {0.7f, 0.6f, 0.2f}, 34, 211) - 0.5f) + 0.010f * (fbm3(q * 22, 3, 213) - 0.5f); }; const V meat{0.200f, 0.092f, 0.080f}; f.paint = finish(meat, 0.5f, 0.4f, 0, {0.17f, 0.075f, 0.085f});
    Part& l = o.part(T_FLESH, 4.5f, 0.0042f, 0.02f); for (int i = 0; i < 2; i++) { float d = i ? -1.f : 1.f; for (int k = 0; k < 8; k++) { float t0 = (k / 8.f - 0.5f) * 2, t1 = ((k + 1) / 8.f - 0.5f) * 2; auto at = [&](float t) { return V{0.098f * t, d * (0.052f * std::sqrt(std::max(0.f, 1 - t * t)) + 0.004f), -0.098f - 0.030f * std::sqrt(std::max(0.f, 1 - t * t * 0.8f))}; }; l.cone(1 + i, at(t0), at(t1), 0.0200f, 0.0200f, 0.012f); } } l.bump = [](V q) { return 0.006f * (cloth3(q, {0.1f, 1, 0.4f}, 85, 221) - 0.5f); }; l.paint = finish(meat * 0.75f, 0.4f, 0.4f);
    Part& e = o.part(T_GLOW, 1, 0.0045f, 0.02f); e.ell(0, {0, 0.004f, -0.158f}, {0.088f, 0.088f, 0.088f}, 0);
    e.paint = [](const Spot& q) { V c = q.p - V{0, 0.554f, -0.158f}; float a = std::atan2(c.y, c.x), r = c.z < 0 ? std::sqrt(c.x * c.x + c.y * c.y) / 0.088f : 1, ve = 1 - smooth(0.0f, 0.05f, std::fabs(noise3(q.p * 60 + V{std::cos(a), std::sin(a), 0} * 2, 5) - 0.5f)); V w = lerp(V{0.34f, 0.27f, 0.18f}, V{0.24f, 0.030f, 0.022f}, smooth(0.45f, 1.0f, r) * 0.9f + ve * 0.45f * smooth(0.4f, 0.9f, r)), ir = lerp(V{0.185f, 0.110f, 0.030f}, V{0.055f, 0.026f, 0.010f}, noise3({a * 14, r * 2, 0}, 9)); V o2 = lerp(ir, w, smooth(0.42f, 0.47f, r)); return lerp(V{0.003f, 0.003f, 0.003f}, o2, smooth(0.17f, 0.21f, r)); };
    Part& t = o.part(T_FLESH, 5, 0.0050f, 0.05f); for (int i = 0; i < 3; i++) for (int k = 0; k < 4; k++) { float r = 0.034f - k * 0.0075f; t.cone(3 + i * 4 + k, {0, 0.02f, 0}, {0, -0.135f, 0}, r, r - 0.0072f, 0.02f); } t.bump = [](V q) { return 0.0045f * (cloth3(q, {0.1f, 1, 0.1f}, 75, 231) - 0.4f); }; t.paint = finish(meat * V{0.62f, 0.56f, 0.62f}, 0.4f, 0.5f);
    return o.build();
}

SculptMesh crawler() {
    EnemyPose p{}; mat4 b[MAX_BONES]; poseCrawler(p, b); Sculptor o(b, CRAWLER_BONES);
    Part& s = o.part(T_LEATHER, 6, 0.0040f, 0.03f);
    s.ell(0, {0, 0.02f, -0.02f}, {0.098f, 0.060f, 0.135f}, 0.02f).ell(0, {0, 0.018f, -0.150f}, {0.062f, 0.046f, 0.070f}, 0.03f).cone(0, {0, 0.02f, 0.10f}, {0, 0.025f, 0.15f}, 0.040f, 0.030f, 0.03f); for (float d : {-1.f, 1.f}) for (int i = 0; i < 4; i++) s.cone(0, {0.050f * d, 0.005f, -0.09f + i * 0.055f}, {0.105f * d, 0.0f, -0.115f + i * 0.072f}, 0.024f, 0.020f, 0.015f);
    s.ell(1, {0, 0.045f, 0.140f}, {0.145f, 0.118f, 0.185f}, 0.03f).ell(1, {0, 0.060f, 0.230f}, {0.105f, 0.090f, 0.120f}, 0.05f).cone(1, {0, 0.02f, 0.32f}, {0, 0.00f, 0.375f}, 0.030f, 0.012f, 0.03f);
    s.bump = [](V q) { return 0.0060f * (cloth3(q, {0.1f, 0.2f, 1}, 46, 241) - 0.5f) + 0.010f * (fbm3(q * 24, 3, 243) - 0.5f); }; const V shell{0.095f, 0.058f, 0.038f}; s.paint = finish(shell, 0.45f, 1.5f, 0, shell * 0.45f);
    Part& j = o.part(T_LEATHER, 8, 0.0032f, 0.02f); for (int i = 0; i < 2; i++) { float d = i ? -1.f : 1.f; j.cone(2 + i, {0, 0, 0}, {0.004f * d, -0.030f, -0.045f}, 0.020f, 0.017f, 0.01f).cone(2 + i, {0.004f * d, -0.030f, -0.045f}, {-0.012f * d, -0.095f, -0.040f}, 0.0110f, 0.0012f, 0.008f); j.cone(0, {0.046f * d, 0.0f, -0.17f}, {0.060f * d, -0.035f, -0.245f}, 0.0115f, 0.0085f, 0.01f).cone(0, {0.060f * d, -0.035f, -0.245f}, {0.044f * d, -0.085f, -0.262f}, 0.0088f, 0.0040f, 0.006f); } j.paint = finish({0.045f, 0.026f, 0.018f}, 0.3f, 1.3f);
    Part& e = o.part(T_GLOW, 1, 0.0024f, 0.01f); for (float d : {-1.f, 1.f}) { e.ell(0, {0.017f * d, 0.046f, -0.209f}, ONE * 0.0110f, 0).ell(0, {0.038f * d, 0.044f, -0.198f}, ONE * 0.0085f, 0).ell(0, {0.030f * d, 0.061f, -0.182f}, ONE * 0.0070f, 0).ell(0, {0.050f * d, 0.054f, -0.170f}, ONE * 0.0060f, 0); } e.paint = [](const Spot&) { return V{0.016f, 0.010f, 0.009f}; };
    Part& l = o.part(T_LEATHER, 7, 0.0036f, 0.035f);
    for (int i = 0; i < 4; i++) for (int k = 0; k < 2; k++) { int U = 4 + (i * 2 + k) * 2, L = U + 1; l.cone(U, {0, 0.01f, 0}, {0, -0.12f, 0}, 0.021f, 0.0235f, 0.01f).cone(U, {0, -0.12f, 0}, {0, -0.300f, 0}, 0.0235f, 0.0150f, 0.01f).ell(L, {0, 0, 0}, ONE * 0.0185f, 0.008f).cone(L, {0, 0, 0}, {0, -0.12f, 0}, 0.0150f, 0.0165f, 0.008f).cone(L, {0, -0.12f, 0}, {0, -0.280f, 0.004f}, 0.0165f, 0.0092f, 0.008f).cone(L, {0, -0.280f, 0.004f}, {0, -0.445f, -0.012f}, 0.0096f, 0.0020f, 0.004f); for (int q = 0; q < 6; q++) { float y = -0.03f - q * 0.042f, a = q * 2.4f; l.cone(L, {0, y, 0}, {0.030f * std::cos(a), y - 0.020f, 0.030f * std::sin(a)}, 0.0045f, 0.0008f, 0.003f); } }
    l.bump = [](V q) { return 0.0030f * (fbm3(q * 50, 2, 251) - 0.5f); }; l.paint = finish(shell * 0.75f, 0.4f, 1.4f, 0, shell * 0.35f);
    SculptMesh m = o.build(); Fur h{T_LEATHER, 17000, 0.021f, 0.00065f, 0.55f}; h.tip = 2.1f; h.root = 0.6f; h.curl = 0.12f; const mat4 back = rigidInverse(b[1]);
    h.flow = [back](V p, V) { return back.pt(p).z > 0 ? V{0, -0.15f, 1} : V{0, -1, 0.1f}; }; grow(m, h);  // a coat of bristles
    return m;
}

// Four metres of horned hide with cannons bolted on. The guns, plates and hoses are machinery and drawn elsewhere.
SculptMesh boss() {
    EnemyPose p{}; p.type = E_BOSS; mat4 b[WALKER_BONES]; const Frame_& f = BOSS; poseWalker(f, p, b); Sculptor o(b, WALKER_BONES); const float C = 0.014f; const V hide{0.155f, 0.115f, 0.088f}, dark = hide * 0.45f;
    Part& s = o.part(T_SCALES, 1.9f, C, 0.18f);
    s.cone(PELVIS, {0, -0.02f, 0}, {0, 0.24f, 0}, 0.36f, 0.34f, 0.1f, {1.22f, 1, 1}).ell(CHEST, {0, 0.22f, -0.05f}, {0.44f, 0.38f, 0.36f}, 0.16f).ell(CHEST, {0, 0.78f, 0.05f}, {0.56f, 0.46f, 0.42f}, 0.22f).cone(CHEST, {-0.46f, 1.04f, 0.08f}, {0.46f, 1.04f, 0.08f}, 0.27f, 0.27f, 0.2f).ell(CHEST, {0, 1.08f, 0.24f}, {0.42f, 0.36f, 0.34f}, 0.2f); for (float d : {-1.f, 1.f}) s.ell(CHEST, {0.24f * d, 0.84f, -0.27f}, {0.26f, 0.20f, 0.14f}, 0.08f);
    s.cone(NECK, {0, -0.16f, 0.10f}, {0, 0.18f, 0.0f}, 0.31f, 0.25f, 0.16f);
    for (int i = 0; i < 2; i++) {
        float d = i ? -1.f : 1.f; int H = i ? THIGH_L : THIGH_R, S = H + 1, F = H + 2, A = i ? ARM_L : ARM_R, R = A + 1; (void)d;
        s.cone(H, {0, -0.07f, 0}, {0, -f.thigh * 0.5f, -0.03f}, 0.268f, 0.255f, 0.12f).cone(H, {0, -f.thigh * 0.5f, -0.03f}, {0, -f.thigh, 0}, 0.255f, 0.185f, 0.08f).ell(H, {0.04f * d, -0.34f, -0.10f}, {0.20f, 0.36f, 0.20f}, 0.08f); s.cone(S, {0, 0, 0}, {0, -f.shin * 0.32f, 0.07f}, 0.185f, 0.205f, 0.08f).cone(S, {0, -f.shin * 0.32f, 0.07f}, {0, -f.shin, 0}, 0.205f, 0.125f, 0.08f).ell(S, {0, -0.02f, -0.09f}, {0.13f, 0.16f, 0.12f}, 0.05f);
        s.ell(F, {0, -0.10f, 0.05f}, {0.15f, 0.13f, 0.16f}, 0.10f).cone(F, {0, -0.09f, 0}, {0, -0.13f, -0.24f}, 0.14f, 0.12f, 0.08f); for (float x : {-0.12f, 0.f, 0.12f}) s.cone(F, {x * 0.8f, -0.13f, -0.20f}, {x * 1.25f, -0.145f, -0.40f + std::fabs(x) * 0.4f}, 0.076f, 0.060f, 0.04f);
        s.ell(A, {0.02f * d, -0.03f, 0}, {0.26f, 0.29f, 0.26f}, 0.16f).cone(A, {0, -0.10f, 0}, {0, -f.arm, 0}, 0.215f, 0.150f, 0.08f).ell(A, {0, -0.36f, -0.09f}, {0.155f, 0.24f, 0.14f}, 0.08f).cone(R, {0, 0, 0}, {0, -0.24f, 0}, 0.155f, 0.180f, 0.08f).cone(R, {0, -0.24f, 0}, {0, -f.fore + 0.36f, 0}, 0.180f, 0.150f, 0.08f);
    }
    s.bump = [](V q) { float cr = std::fabs(noise3(q * 5.5f, 261) - 0.5f); return 0.030f * (cloth3(q, {0.25f, 0.85f, 0.35f}, 13, 263) - 0.5f) + 0.034f * (fbm3(q * 5, 4, 265) - 0.5f) - 0.012f * (1 - smooth(0, 0.05f, cr)); }; s.paint = finish(hide, 0.5f, 0.8f, 0.5f, dark);
    Part& h = o.part(T_SCALES, 2.1f, 0.010f, 0.12f);
    h.ell(HEAD, {0, 0.10f, 0.03f}, {0.235f, 0.205f, 0.270f}, 0.05f).cone(HEAD, {0, 0.12f, -0.12f}, {0, 0.03f, -0.50f}, 0.185f, 0.115f, 0.12f, {1.10f, 0.85f, 1}).ell(HEAD, {0, 0.025f, -0.51f}, {0.125f, 0.090f, 0.085f}, 0.06f).cone(HEAD, {0, 0.21f, -0.14f}, {0, 0.13f, -0.45f}, 0.045f, 0.030f, 0.05f);
    for (float d : {-1.f, 1.f}) { h.ell(HEAD, {0.17f * d, -0.02f, 0.02f}, {0.095f, 0.15f, 0.18f}, 0.10f).cone(HEAD, {0.165f * d, 0.255f, -0.06f}, {0.105f * d, 0.185f, -0.29f}, 0.052f, 0.036f, 0.05f).ell(HEAD, {0.175f * d, 0.165f, -0.200f}, {0.055f, 0.040f, 0.065f}, 0.02f).carve(); h.cone(HEAD, {0.182f * d, 0.196f, -0.135f}, {0.160f * d, 0.190f, -0.262f}, 0.019f, 0.016f, 0.012f).cone(HEAD, {0.184f * d, 0.134f, -0.140f}, {0.160f * d, 0.137f, -0.262f}, 0.017f, 0.014f, 0.012f).ell(HEAD, {0.060f * d, 0.060f, -0.590f}, {0.022f, 0.018f, 0.034f}, 0.015f).carve(); h.cone(HEAD, {0.165f * d, 0.005f, -0.10f}, {0.095f * d, -0.012f, -0.49f}, 0.036f, 0.028f, 0.03f).cone(HEAD, {0.10f * d, 0.10f, -0.30f}, {0.075f * d, 0.06f, -0.47f}, 0.034f, 0.028f, 0.04f); }
    h.ell(HEAD, {0, -0.080f, -0.33f}, {0.130f, 0.055f, 0.26f}, 0.02f).carve(); h.bump = [](V q) { return 0.019f * (cloth3(q, {0.4f, 0.6f, 0.7f}, 24, 271) - 0.5f) + 0.018f * (fbm3(q * 11, 4, 273) - 0.5f); }; h.paint = finish(hide * 0.9f, 0.5f, 0.8f, 0, dark);
    Part& j = o.part(T_SCALES, 2.1f, 0.010f, 0.03f); j.cone(JAW, {0, -0.12f, -0.01f}, {0, -0.105f, -0.45f}, 0.160f, 0.074f, 0.04f, {1.08f, 0.56f, 1}).ell(JAW, {0, -0.17f, 0.03f}, {0.17f, 0.10f, 0.20f}, 0.10f).ell(JAW, {0, -0.040f, -0.32f}, {0.105f, 0.060f, 0.27f}, 0.02f).carve(); j.bump = [](V q) { return 0.018f * (cloth3(q, {0.2f, 0.6f, 0.8f}, 22, 281) - 0.5f); }; j.paint = finish(hide * 0.95f, 0.45f, 0.7f, 0, dark);
    Part& g = o.part(T_FLESH, 3, 0.012f, 0.03f); g.ell(JAW, {0, -0.075f, -0.25f}, {0.080f, 0.026f, 0.21f}, 0.01f); g.paint = finish({0.26f, 0.095f, 0.085f}, 0.3f, 0.3f);
    Part& t = o.part(T_BONE, 4, 0.0062f, 0.03f); for (float d : {-1.f, 1.f}) for (int i = 0; i < 7; i++) { float z = -0.16f - i * 0.054f, x = lerp(0.150f, 0.082f, i / 6.f), l = 0.045f + 0.030f * (i == 5) + 0.012f * ((i * 5) % 3 == 0); t.cone(HEAD, {x * d, -0.010f, z}, {x * d * 0.98f, -0.025f - l, z + 0.010f}, 0.0135f, 0.0025f, 0.002f); t.cone(JAW, {x * d * 0.86f, -0.070f, z + 0.024f}, {x * d * 0.86f, -0.030f + 0.018f * (i == 6), z + 0.030f}, 0.0120f, 0.0025f, 0.002f); }
    for (float d : {-1.f, 1.f}) { t.cone(HEAD, {0.155f * d, 0.24f, 0.05f}, {0.330f * d, 0.40f, 0.16f}, 0.078f, 0.060f, 0.02f).cone(HEAD, {0.330f * d, 0.40f, 0.16f}, {0.470f * d, 0.60f, 0.10f}, 0.060f, 0.040f, 0.05f).cone(HEAD, {0.470f * d, 0.60f, 0.10f}, {0.500f * d, 0.80f, -0.06f}, 0.040f, 0.006f, 0.05f); int F = d < 0 ? FOOT_L : FOOT_R; for (float x : {-0.12f, 0.f, 0.12f}) t.cone(F, {x * 1.22f, -0.140f, -0.40f + std::fabs(x) * 0.4f}, {x * 1.35f, -0.190f, -0.53f + std::fabs(x) * 0.4f}, 0.040f, 0.006f, 0.01f); }
    t.bump = [](V q) { return 0.006f * (cloth3(q, {0.4f, 0.8f, 0.4f}, 60, 291) - 0.5f); }; t.paint = finish({0.30f, 0.25f, 0.17f}, 0.45f, 0.5f, 0, {0.11f, 0.090f, 0.066f});
    Part& e = o.part(T_GLOW, 1, 0.0075f, 0.02f); for (float d : {-1.f, 1.f}) e.ell(HEAD, {0.152f * d, 0.165f, -0.198f}, {0.040f, 0.036f, 0.044f}, 0); e.paint = [=](const Spot& q) { V l = rigidInverse(b[HEAD]).pt(q.p); float r = std::sqrt((l.y - 0.165f) * (l.y - 0.165f) + (l.z + 0.208f) * (l.z + 0.208f)); return lerp(V{0.008f, 0.005f, 0.004f}, V{0.42f, 0.11f, 0.018f}, smooth(0.0045f, 0.0075f, std::fabs(l.z + 0.208f) + 0.2f * std::fabs(l.y - 0.165f)) * (1 - smooth(0.024f, 0.030f, r))); };
    return o.build();
}

// The player: black leather gloves, a jacket sleeve. Bone 0 is the hand, bone 1 the forearm.
SculptMesh playerHand(int pose, bool mirrored) {
    mat4 b[2]; V w = WRIST[pose], elbow = pose == HP_CUP ? w + V{-0.12f, -0.16f, 0.22f} : w + V{0.03f, -0.10f, 0.27f}; b[1] = foreFrame(w, elbow, {0, 1, 0}); Sculptor o(b, 2);
    Part& g = o.part(T_GLOVE, 27, 0.0015f, 0.030f); hand(g, 0, 1, pose, 1, 1.10f, 0.010f); g.cone(1, {0, 0, -0.004f}, {0, 0, 0.040f}, 0.0255f, 0.0285f, 0.02f, {1.12f, 0.88f, 1});
    V pk = pose == HP_CUP ? V{0.043f, -0.027f, 0} : V{0.0235f, 0, -0.045f}; g.bump = [=](V q) { float c = cloth3(q, {0.30f, 0.45f, 0.85f}, 260, 301) - 0.5f, m = 0.45f + 0.8f * near(q, pk, 0.030f) + 0.7f * near(q, w, 0.045f); return 0.0011f * m * c + 0.0012f * (fbm3(q * 130, 2, 303) - 0.5f); };
    g.paint = finish({0.027f, 0.024f, 0.023f}, 0.15f, 0.8f);
    // the jacket: creases that run aslant and die out, a lapped seam and a hem, both sewn with thick thread, a snap on the cuff
    struct Crease { float z, a, slant, reach, wide, high; };
    static const Crease CREASES[] = {{0.078f, -0.9f, 0.006f, 1.2f, 0.0075f, 0.0026f}, {0.094f, 0.5f, -0.010f, 1.1f, 0.0080f, 0.0030f}, {0.112f, -1.5f, 0.014f, 1.0f, 0.0085f, 0.0034f}, {0.124f, -0.2f, 0.012f, 0.9f, 0.0080f, 0.0026f}, {0.142f, 0.9f, -0.016f, 1.2f, 0.0095f, 0.0036f}, {0.156f, -1.0f, 0.022f, 1.1f, 0.0100f, 0.0038f}, {0.180f, 0.0f, -0.020f, 0.9f, 0.0095f, 0.0028f}, {0.200f, -1.6f, 0.018f, 1.0f, 0.0110f, 0.0040f}, {0.218f, 0.7f, 0.026f, 1.0f, 0.0110f, 0.0034f}, {0.250f, -0.6f, -0.030f, 1.1f, 0.0120f, 0.0042f},
        {0.288f, -1.5f, 0.030f, 1.0f, 0.0130f, 0.0042f}, {0.305f, 0.3f, -0.034f, 1.0f, 0.0125f, 0.0038f}, {0.350f, -0.7f, 0.035f, 1.1f, 0.0140f, 0.0046f}, {0.400f, 0.2f, -0.030f, 1.0f, 0.0140f, 0.0044f}, {0.450f, -1.0f, 0.030f, 1.0f, 0.0140f, 0.0046f}, {0.105f, 2.7f, 0.010f, 1.2f, 0.0090f, 0.0032f}, {0.150f, 2.4f, -0.016f, 1.1f, 0.0100f, 0.0036f}, {0.210f, 2.9f, 0.022f, 1.2f, 0.0110f, 0.0040f}, {0.290f, 2.5f, -0.024f, 1.2f, 0.0130f, 0.0044f}};
    const float SIDE = pose == HP_CUP ? 1.f : -1.f, SEAM = 0.62f * SIDE; constexpr float RAD = 0.048f; auto turn = [](float a) { return a > PI ? a - 2 * PI : a < -PI ? a + 2 * PI : a; };
    Part& c = o.part(T_LEATHER, 23, 0.0017f, 0.03f); c.cone(1, {0, 0, 0.052f}, {0, 0, 0.30f}, 0.0405f, 0.0520f, 0.01f, {1.08f, 0.96f, 1}).cone(1, {0, 0, 0.30f}, {0, 0, 0.52f}, 0.0520f, 0.0590f, 0.02f, {1.08f, 0.96f, 1});
    c.bump = [=](V q) {
        const V l = rigidInverse(b[1]).pt(q); const float a = std::atan2(l.x, l.y); float h = 0;
        for (auto& e : CREASES) { const float u = turn(a - e.a), t = std::fabs(u) / e.reach; if (t > 1) continue; const float d = (l.z - e.z - e.slant * u - 0.004f * std::sin(u * 2.3f + e.z * 90)) / e.wide; if (std::fabs(d) > 3) continue; h += e.high * (1 - smooth(0.35f, 1.f, t)) * (std::exp(-d * d) - 0.75f * std::exp(-(d - 1.25f) * (d - 1.25f) * 9)); }
        const float along = turn(a - SEAM) * RAD; if (std::fabs(along) < 0.016f) h += 0.0011f * smooth(-0.0007f, 0.0007f, along) * (1 - smooth(0.006f, 0.015f, along)) - 0.0013f * std::exp(-along * along / (0.0011f * 0.0011f));
        return h + 0.0030f * (fbm3(l * 24, 2, 311) - 0.5f) + 0.0007f * (cloth3(l, {0.5f, 0.4f, 0.7f}, 170, 313) - 0.5f); };
    c.paint = finish({0.040f, 0.031f, 0.026f}, 0.18f, 1.1f);
    Part& s = o.part(T_LEATHER, 23, 0.0015f, 0.03f); s.cone(1, {0, 0, 0.030f}, {0, 0, 0.066f}, 0.0400f, 0.0418f, 0.002f, {1.10f, 0.94f, 1}).cone(1, {0, 0, -0.02f}, {0, 0, 0.012f}, 0.0355f, 0.0355f, 0.0015f, {1.10f, 0.94f, 1}).carve();  // cuff
    s.bump = [=](V q) { const V l = rigidInverse(b[1]).pt(q); return 0.0016f * (fbm3(l * 40, 2, 317) - 0.5f) - 0.0009f * std::exp(-(l.z - 0.0640f) * (l.z - 0.0640f) / (0.0012f * 0.0012f)); }; s.paint = c.paint;
    Part& y = o.part(T_FABRIC, 40, 0.0008f, 0.03f); Part& n = o.part(T_CHROME, 9, 0.0010f, 0.03f);
    auto on = [&](const Part& p, float a, float z) { const V out{std::sin(a), std::cos(a), 0}; V l = V{0, 0, z} + out * 0.085f; for (int i = 0; i < 30; i++) l = l - out * (p.full(b[1].pt(l)) * 0.8f); return l + out * 0.0002f; };
    for (int row = 0; row < 2; row++) for (float z = 0.074f; z < 0.33f; z += 0.0050f) { const float a = SEAM + (row ? 0.0092f : 0.0042f) / RAD; y.cone(1, on(c, a, z), on(c, a, z + 0.0032f), 0.00065f, 0.00065f, 0.0002f); }
    for (int i = 0; i < 52; i++) { const float a = i * 2 * PI / 52; y.cone(1, on(s, a, 0.0560f), on(s, a + 0.078f, 0.0560f), 0.00065f, 0.00065f, 0.0002f); }
    { const float a = 0.30f * SIDE; const V p = on(s, a, 0.044f), u{std::sin(a), std::cos(a), 0}; n.cone(1, p - u * 0.004f, p - u * 0.0030f, 0.0062f, 0.0056f, 0.0005f); n.ell(1, p + u * 0.0012f, {0.0034f, 0.0034f, 0.0034f}, 0.0008f); }
    y.paint = finish({0.085f, 0.068f, 0.046f}, 0.25f, 0.4f); n.paint = finish({0.075f, 0.062f, 0.040f}, 0.25f, 1.0f);
    SculptMesh m = o.build(); if (mirrored) { for (auto& v : m.v) { v.p.x = -v.p.x; v.n.x = -v.n.x; } for (size_t i = 0; i + 2 < m.ix.size(); i += 3) std::swap(m.ix[i + 1], m.ix[i + 2]); m.inv[1] = rigidInverse(mirrorX(b[1])); }
    return m;
}
SculptMesh kickBoot() {  // sole towards -z, toe up
    mat4 b[1]; Sculptor o(b, 1); Part& l = o.part(T_LEATHER, 11, 0.0032f), &s = o.part(T_PLASTIC_BLACK, 6, 0.0030f), &t = o.part(T_FABRIC, 9, 0.0045f);
    l.cone(0, {0, -0.055f, -0.02f}, {0, -0.050f, 0.24f}, 0.050f, 0.062f).cone(0, {0, -0.04f, -0.045f}, {0, 0.090f, -0.070f}, 0.048f, 0.043f, 0.04f, {1, 1, 0.95f}).ell(0, {0, 0.125f, -0.082f}, {0.052f, 0.066f, 0.040f}, 0.03f).ell(0, {0, -0.065f, -0.045f}, {0.046f, 0.052f, 0.050f}, 0.03f);
    // toe cap, the two flaps that the laces pull together, the tongue between them, and the laces themselves, each laid on the leather
    l.ell(0, {0, 0.130f, -0.083f}, {0.0550f, 0.0640f, 0.0425f}, 0.0015f);
    auto top = [&](float x, float y, float z, V out) { V q{x, y, z}; out = normalize(out); q = q + out * 0.05f; for (int i = 0; i < 24; i++) q = q - out * l.dist(q); return q; };
    struct Eye { float y, z; V out; }; const Eye E[] = {{0.066f, -0.02f, {0, 0.1f, 1}}, {0.046f, -0.015f, {0, 0.15f, 1}}, {0.027f, -0.01f, {0, 0.45f, 1}}, {0.012f, 0.012f, {0, 1, 0.9f}}, {0.0f, 0.036f, {0, 1, 0.35f}}, {0.0f, 0.062f, {0, 1, 0.1f}}, {0.0f, 0.090f, {0, 1, 0}}, {0.0f, 0.120f, {0, 1, 0}}, {0.0f, 0.152f, {0, 1, 0}}};
    Part& w = o.part(T_FABRIC, 26, 0.0016f); Part& y = o.part(T_CHROME, 9, 0.0014f); const int NE = 9; V side[2][9], mid[9];
    for (int i = 0; i < NE; i++) { mid[i] = top(0, E[i].y, E[i].z, E[i].out); for (int k = 0; k < 2; k++) { const float x = k ? 0.0235f : -0.0235f; side[k][i] = top(x, E[i].y, E[i].z, E[i].out + V{k ? 0.35f : -0.35f, 0, 0}); } }
    for (int i = 0; i + 1 < NE; i++) for (int k = 0; k < 2; k++) l.cone(0, side[k][i], side[k][i + 1], 0.0052f, 0.0052f, 0.003f);
    for (int i = 0; i < NE; i++) for (int k = 0; k < 2; k++) {
        const V u = normalize(E[i].out), e = side[k][i] + u * 0.0046f; y.ell(0, e, {0.0036f, 0.0036f, 0.0036f}, 0.0005f);
        if (i + 1 < NE) { const V u2 = normalize(E[i + 1].out), far = side[1 - k][i + 1] + u2 * 0.0062f, c = (mid[i] + mid[i + 1]) * 0.5f + normalize(u + u2) * (k ? 0.0078f : 0.0052f); w.cone(0, e + u * 0.0018f, c, 0.0024f, 0.0024f, 0.0005f).cone(0, c, far, 0.0024f, 0.0024f, 0.0005f); }
    }
    w.paint = finish({0.055f, 0.050f, 0.044f}, 0.3f, 1.0f); y.paint = finish({0.20f, 0.19f, 0.17f}, 0.3f, 1.2f);
    l.bump = [](V q) { return 0.0050f * (cloth3(q, {0.2f, 0.5f, 0.8f}, 70, 321) - 0.5f) * smooth(0.02f, -0.02f, q.y - 0.03f) + 0.0014f * (fbm3(q * 70, 2, 4) - 0.5f); }; l.paint = finish({0.030f, 0.024f, 0.019f}, 0.35f, 1.8f);
    s.box(0, {0, 0.050f, -0.126f}, {0.050f, 0.104f, 0.013f}, 0.009f, 0.02f).ell(0, {0, 0.135f, -0.126f}, {0.062f, 0.072f, 0.016f}, 0.012f).box(0, {0, -0.085f, -0.122f}, {0.042f, 0.038f, 0.017f}, 0.008f, 0.004f); for (int i = 0; i < 8; i++) s.box(0, {0, -0.112f + i * 0.040f, -0.142f}, {0.036f, 0.010f, 0.008f}, 0.003f, 0.002f); s.paint = finish({0.034f, 0.033f, 0.032f}, 0.3f, 1.2f);
    t.cone(0, {0, -0.048f, 0.20f}, {0, -0.034f, 0.46f}, 0.069f, 0.078f).cone(0, {0, -0.034f, 0.46f}, {0, -0.020f, 0.88f}, 0.078f, 0.092f, 0.03f); t.bump = [](V q) { return 0.013f * (cloth3(q, {0.15f, 0.25f, 0.95f}, 38, 331) - 0.5f) * smooth(0.55f, 0.22f, q.z) + 0.007f * (cloth3(q, {0.3f, 0.7f, 0.4f}, 60, 337) - 0.5f) + 0.005f * (cloth3(q, {0.7f, 0.2f, 0.5f}, 90, 333) - 0.5f); }; t.paint = finish({0.0075f, 0.0085f, 0.012f}, 0.45f, 1.0f); return o.build();
}
}  // namespace

const std::vector<SculptMesh>& bodies() {
    static const std::vector<SculptMesh> all = [] { std::vector<SculptMesh> v(B_COUNT); static_assert(B_GUEST + GUESTS == B_COUNT);
        auto make = [](int i) -> SculptMesh { switch (i) { case B_GRUNT: return grunt(); case B_BRUTE: return brute(); case B_WATCHER: return watcher(); case B_CRAWLER: return crawler(); case B_BOSS: return boss(); case B_TRIGGER_R: return playerHand(HP_TRIGGER, false); case B_WRAP_R: return playerHand(HP_WRAP, false); case B_WRAP_L: return playerHand(HP_WRAP, true); case B_CUP_L: return playerHand(HP_CUP, false); case B_BOOT: return kickBoot(); case B_LAUNCHER: return launcherBody(); case B_ROTARY: return rotaryBody(); case B_PUMPGUN: return pumpGunBody(); case B_SLIDE: return pumpGunSlide(); case B_SHRINK: return shrinkBody(); default: return guestBody(i - B_GUEST); } };
        std::atomic<int> next{0}; std::vector<std::thread> crew; for (int t = 0; t < 5; t++) crew.emplace_back([&] { for (int i; (i = next++) < B_COUNT;) v[size_t(i)] = make(i); }); for (auto& t : crew) t.join(); return v; }();  // several at a time, each of them has long stretches for one processor
    return all;
}
