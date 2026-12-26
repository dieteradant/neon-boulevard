// The people of Fairview on a Friday night in 1996, dressed for it. They dance, serve and stand about; when shots fall they get down.
#include "people.h"
#include "bodies.inl"

namespace {
enum Cut { HR_CROP, HR_CURTAIN, HR_LONG, HR_TAIL, HR_CURLY, HR_CAP, HR_BALD };
enum Top { TP_FLANNEL, TP_DENIM, TP_TRACK, TP_KNIT, TP_TEE, TP_BAR, TP_SUIT, TP_POLO };
struct Look { float size; bool woman; V skin, hair; int cut, top; V a, b, legs; bool denim, boots; V shoe; bool cup; };
const V BLACK{0.016f, 0.016f, 0.018f}, WHITE{0.52f, 0.51f, 0.48f};
const Look LOOKS[GUESTS] = {
    {1.03f, false, {0.40f, 0.255f, 0.185f}, {0.060f, 0.034f, 0.018f}, HR_CURTAIN, TP_FLANNEL, {0.250f, 0.028f, 0.024f}, {0.018f, 0.018f, 0.022f}, {0.075f, 0.112f, 0.180f}, true, false, {0.46f, 0.45f, 0.42f}, false},
    {0.94f, true, {0.44f, 0.290f, 0.215f}, {0.300f, 0.190f, 0.075f}, HR_LONG, TP_DENIM, {0.115f, 0.165f, 0.250f}, WHITE, {0.020f, 0.020f, 0.024f}, false, true, {0.03f, 0.03f, 0.03f}, false},
    {1.02f, false, {0.105f, 0.058f, 0.037f}, {0.010f, 0.009f, 0.009f}, HR_CROP, TP_TRACK, {0.012f, 0.160f, 0.170f}, {0.120f, 0.030f, 0.210f}, {0.018f, 0.021f, 0.040f}, false, false, {0.50f, 0.49f, 0.46f}, false},
    {0.95f, true, {0.240f, 0.142f, 0.092f}, {0.022f, 0.013f, 0.009f}, HR_CURLY, TP_KNIT, {0.290f, 0.235f, 0.160f}, {0.215f, 0.168f, 0.108f}, {0.060f, 0.092f, 0.150f}, true, true, {0.09f, 0.05f, 0.03f}, true},
    {0.99f, false, {0.330f, 0.200f, 0.135f}, {0.030f, 0.018f, 0.012f}, HR_CAP, TP_TEE, {0.020f, 0.020f, 0.022f}, {0.440f, 0.330f, 0.030f}, {0.050f, 0.060f, 0.075f}, true, false, {0.10f, 0.10f, 0.11f}, false},
    {0.96f, true, {0.380f, 0.235f, 0.165f}, {0.095f, 0.030f, 0.014f}, HR_TAIL, TP_BAR, WHITE, BLACK, {0.018f, 0.018f, 0.020f}, false, true, {0.03f, 0.03f, 0.03f}, false},
    {1.10f, false, {0.135f, 0.078f, 0.050f}, {0.010f, 0.009f, 0.009f}, HR_BALD, TP_SUIT, {0.017f, 0.017f, 0.020f}, WHITE, {0.017f, 0.017f, 0.020f}, false, true, {0.02f, 0.02f, 0.02f}, false},
    {0.98f, false, {0.420f, 0.275f, 0.205f}, {0.110f, 0.055f, 0.022f}, HR_CROP, TP_POLO, {0.270f, 0.026f, 0.022f}, WHITE, {0.105f, 0.090f, 0.062f}, false, false, {0.07f, 0.06f, 0.05f}, false},
};
Frame_ frameOf(const Look& l) {
    Frame_ f{}; f.thigh = 0.440f; f.shin = 0.425f; f.ankle = 0.082f; f.hipW = l.woman ? 0.088f : 0.092f; f.waist = 0.105f; f.shoulderW = l.woman ? 0.150f : l.top == TP_SUIT ? 0.182f : 0.167f;
    f.shoulderY = 0.350f; f.neckY = 0.416f; f.neckZ = 0.004f; f.neck = 0.094f; f.arm = 0.290f; f.fore = 0.255f; f.hand = 1; return f;
}
const mat4& cupGrip() { static const mat4 m = mRotX(-PI / 2) * T(WRIST[HP_WRAP] * -1.f); return m; }  // from the end of the forearm to an upright grip

// Standing easy, arms a little away from the body. The skin is weighted in this pose.
void restGuest(const Look& l, const Frame_& f, mat4* o) {
    const mat4 pel = T(0, f.thigh + f.shin + f.ankle - 0.006f, 0); o[PELVIS] = pel;
    for (int i = 0; i < 2; i++) {
        const float d = i ? -1.f : 1.f; const int H = i ? THIGH_L : THIGH_R, A = i ? ARM_L : ARM_R;
        o[H] = pel * T(f.hipW * d, 0, 0) * mRotY(-0.10f * d) * mRotZ(0.055f * d) * mRotX(0.07f); o[H + 1] = o[H] * T(0, -f.thigh, 0) * mRotX(-0.12f);
        o[H + 2] = T(o[H + 1].pt({0, -f.shin, 0})) * mRotY(-0.14f * d);
        const mat4 ch = pel * T(0, f.waist, 0); o[A] = ch * T(f.shoulderW * d, f.shoulderY, 0) * mRotZ(0.56f * d) * mRotX(0.10f); o[A + 1] = o[A] * T(0, -f.arm, 0) * mRotX(0.32f); o[A + 2] = o[A + 1] * T(0, -f.fore, 0);
    }
    if (l.cup) o[HAND_R] = o[HAND_R] * cupGrip();
    o[CHEST] = pel * T(0, f.waist, 0); o[NECK] = o[CHEST] * T(0, f.neckY, f.neckZ) * mRotX(-0.16f); o[HEAD] = o[NECK] * T(0, f.neck, 0) * mRotX(0.16f); o[JAW] = o[HEAD];
}

// ---------------------------------------------------------------- skin
// A relaxed hand hanging from the wrist: fingers down, thumb forward, palm towards the body.
void openHand(Part& o, Part& nail, int bone, float d, float s) {
    auto P = [&](float palm, float down, float fore) { return V{-palm * d, -down, -fore} * s; };
    const float fore[4] = {0.0265f, 0.0085f, -0.0095f, -0.0260f}, len[4] = {0.94f, 1.04f, 0.97f, 0.76f}, knuckle[4] = {0.0865f, 0.0900f, 0.0865f, 0.0790f}, curl[4] = {0.27f, 0.40f, 0.50f, 0.58f};
    for (int i = 0; i < 4; i++) {
        o.cone(bone, P(0, 0.006f, fore[i] * 0.55f), P(-0.001f, knuckle[i], fore[i]), 0.0138f * s, 0.0106f * s, 0.013f * s);
        V a = P(-0.001f, knuckle[i], fore[i]); float turn = curl[i] * 0.6f; const float seg[3] = {0.0420f, 0.0260f, 0.0200f}; float r = (i == 3 ? 0.0078f : 0.0090f) * s;
        for (int k = 0; k < 3; k++) { const V e = a + V{-std::sin(turn) * d, -std::cos(turn), -fore[i] * 1.6f * (k == 0)} * (seg[k] * len[i] * s); o.cone(bone, a, e, r, r * 0.92f, k ? 0.003f * s : 0.006f * s); if (k == 2) { const V back{std::cos(turn) * d, -std::sin(turn), 0}, tip = normalize(e - a); nail.ell(bone, e - tip * (0.0008f * s) + back * (r * 0.74f), V{0.0020f, 0.0062f, r * 0.66f / s} * s, 0, {0, 0, -turn * d}); } a = e; r *= 0.93f; turn += curl[i] * (k ? 0.7f : 1.1f); }
    }
    o.ell(bone, P(0.007f, 0.045f, 0.020f), V{0.013f, 0.028f, 0.016f} * s, 0.012f * s);
    o.cone(bone, P(0.004f, 0.024f, 0.020f), P(0.012f, 0.058f, 0.043f), 0.0125f * s, 0.0108f * s, 0.010f * s).cone(bone, P(0.012f, 0.058f, 0.043f), P(0.017f, 0.086f, 0.047f), 0.0104f * s, 0.0094f * s, 0.004f * s).cone(bone, P(0.017f, 0.086f, 0.047f), P(0.021f, 0.107f, 0.044f), 0.0094f * s, 0.0076f * s, 0.003f * s);
    nail.ell(bone, P(0.0200f, 0.1035f, 0.0505f), V{0.0050f, 0.0066f, 0.0020f} * s, 0, {-0.12f, 0, 0});
}
// How high above the hairline a spot on the head is, in metres: over the forehead, back at the temples, down in front of the ear, round it and down to the nape.
float hairline(const Look& L, V l) {
    static const float AT[14] = {0, 18, 34, 46, 56, 66, 72, 84, 90, 100, 112, 122, 136, 181}, MAN[14] = {0.118f, 0.118f, 0.125f, 0.118f, 0.096f, 0.074f, 0.034f, 0.031f, 0.064f, 0.071f, 0.064f, 0.030f, 0.004f, -0.006f}, WOMAN[14] = {0.121f, 0.120f, 0.121f, 0.113f, 0.094f, 0.076f, 0.058f, 0.056f, 0.066f, 0.071f, 0.064f, 0.034f, 0.012f, 0.004f};
    const float* y = L.woman ? WOMAN : MAN; const float a = std::atan2(std::fabs(l.x), -l.z) * 180 / PI; int i = 0; while (i < 12 && a > AT[i + 1]) i++;
    return l.y - lerp(y[i], y[i + 1], smooth(0, 1, (a - AT[i]) / (AT[i + 1] - AT[i]))) + (L.cut == HR_TAIL ? 0.0010f : 0.0025f) * (noise3(l * 240, 3) - 0.5f) + 0.005f * (noise3(l * 60, 4) - 0.5f);
}
bool close(const Look& L) { return L.cut == HR_CROP || L.cut == HR_CAP || L.cut == HR_TAIL; }  // hair that lies on the head and thins out at its edge
V tone(V skin, const Spot& q) { return skin * (0.93f + 0.14f * fbm3(q.p * 8, 3, 5)) * (0.97f + 0.06f * fbm3(q.p * 60, 2, 9)) * lerp(0.74f, 1.f, smooth(0.10f, 0.80f, q.ao)); }
void face(Sculptor& o, const Look& L, const mat4* b) {
    const bool w = L.woman; const float seed = L.skin.x * 91 + L.hair.x * 57, jaw = 1 + 0.13f * std::sin(seed), beak = 1 + (w ? 0.05f : 0.14f) * std::sin(seed * 2.3f + 1) - (w ? 0.05f : 0.f), full = 1 + 0.12f * std::sin(seed * 3.7f + 2), chin = 0.0045f * std::sin(seed * 5.1f), snub = 0.0030f * std::sin(seed * 1.7f + 3), wide = 1 + 0.08f * std::sin(seed * 4.3f + 1), plump = (w ? 1.10f : 1.f) + 0.16f * std::sin(seed * 2.9f), brow = 0.0022f * std::sin(seed * 6.1f);  // no two faces alike
    const float M = 0.0262f * wide; auto seamAt = [=](float x) { const float t = clampv(x / M, 0.f, 1.f); return -0.0174f + 0.0004f * std::exp(-x * x / 0.000012f) * -1.f + 0.0016f * t * t; };  // the line between the lips, a touch higher at the corners
    Part& h = o.part(T_HUMAN, 9, 0.0019f, 0.05f);
    h.cone(NECK, {0, -0.075f, 0.014f}, {0, 0.075f, 0.004f}, w ? 0.050f : 0.058f, w ? 0.046f : 0.054f).ell(HEAD, {0, 0.088f, 0.010f}, {0.0735f, 0.0790f, 0.0930f}, 0.03f).ell(HEAD, {0, 0.092f, -0.042f}, {0.0600f, 0.0560f, 0.0440f}, 0.03f).ell(HEAD, {0, 0.022f, -0.036f}, {0.0545f, 0.0660f, 0.0500f}, 0.03f);
    for (float d : {-1.f, 1.f}) {
        h.cone(HEAD, {(w ? 0.0425f : 0.0445f) * d * jaw, 0.002f, -0.004f}, {0.017f * d * jaw, -0.046f - chin, -0.066f}, w ? 0.0125f : 0.0150f, w ? 0.0100f : 0.0130f, 0.030f);
        h.ell(HEAD, {0.043f * d * full, 0.026f, -0.056f}, {0.0190f, 0.0140f, 0.0210f}, 0.02f).ell(HEAD, {0.029f * d, -0.002f, -0.057f}, {0.0220f, 0.0260f, 0.0215f}, 0.02f);
        h.cone(HEAD, {0.010f * d, 0.0685f, -0.0850f}, {0.044f * d, 0.0680f, -0.0680f}, w ? 0.0052f : 0.0086f, w ? 0.0048f : 0.0074f, 0.012f);
    }
    h.ell(HEAD, {0, -0.047f - chin, -0.0740f}, {w ? 0.0145f : 0.0190f, 0.0135f, 0.0145f}, 0.012f).ell(HEAD, {0, -0.014f, -0.0705f}, {0.0280f, 0.0240f, 0.0240f}, 0.02f);
    for (float d : {-1.f, 1.f}) h.ell(HEAD, {0.0320f * d, 0.0500f, -0.0900f}, {0.0185f, 0.0125f, 0.0130f}, 0.010f).carve();
    h.cone(HEAD, {0, 0.0560f, -0.0855f}, {0, 0.0205f + snub, w ? -0.1040f : -0.1070f}, (w ? 0.0052f : 0.0066f) * beak, (w ? 0.0058f : 0.0070f) * beak, 0.010f).ell(HEAD, {0, 0.0140f + snub, w ? -0.1090f : -0.1120f}, {0.0074f * beak, 0.0068f, 0.0082f}, 0.007f);
    for (float d : {-1.f, 1.f}) {
        h.ell(HEAD, {0.0088f * d * beak, 0.0116f + snub, -0.0975f}, {0.0054f, 0.0060f, 0.0100f}, 0.0088f); h.ell(HEAD, {0.0061f * d * beak, 0.0052f + snub, -0.1025f}, {0.0031f, 0.0042f, 0.0060f}, 0.0018f, {0, 0.25f * d, 0}).carve();
        h.ell(HEAD, {0.0315f * d, 0.0500f, -0.0665f}, {0.0148f, 0.0138f, 0.0138f}, 0.004f);
        h.cone(HEAD, {M * 0.98f * d, seamAt(M) + 0.0002f, -0.0790f}, {0.0052f * d, -0.0134f, -0.0940f}, 0.0014f, 0.0034f * plump, 0.0040f).cone(HEAD, {M * 0.90f * d, seamAt(M) - 0.0018f, -0.0795f}, {0.0040f * d, -0.0222f, -0.0926f}, 0.0016f, 0.0045f * plump, 0.0045f);
        h.cone(NECK, {0.041f * d, 0.085f, 0.018f}, {0.012f * d, -0.050f, -0.036f}, w ? 0.0100f : 0.0135f, w ? 0.0070f : 0.0095f, 0.02f);
    }
    h.cone(HEAD, {0, 0.0000f, -0.0985f}, {0, -0.0092f, -0.1000f}, 0.0016f, 0.0022f, 0.0045f).carve(); h.cone(HEAD, {-0.0090f, -0.0325f - 0.4f * chin, -0.0930f}, {0.0090f, -0.0325f - 0.4f * chin, -0.0930f}, 0.0034f, 0.0034f, 0.0080f).carve();  // the groove above the lip, and the one below it
    for (float d : {-1.f, 1.f}) { h.cone(HEAD, {M * 0.84f * d, seamAt(M * 0.84f), -0.0862f}, {0.0120f * d, seamAt(0.012f), -0.0942f}, 0.0009f, 0.0012f, 0.0024f).carve().cone(HEAD, {0.0120f * d, seamAt(0.012f), -0.0942f}, {0, seamAt(0), -0.0990f}, 0.0012f, 0.0014f, 0.0024f).carve(); h.ell(HEAD, {0.0318f * d, 0.0498f, -0.0815f}, {0.0130f, w ? 0.0056f : 0.0048f, 0.0092f}, 0.0015f).carve(); }
    if (!w) h.ell(NECK, {0, 0.022f, -0.051f}, {0.0080f, 0.0110f, 0.0080f}, 0.014f);
    const mat4 in = rigidInverse(b[HEAD]); const V skin = L.skin, hair = L.hair; const bool bald = L.cut == HR_BALD, made = w && L.top != TP_BAR;
    const float crease = (w ? 0.55f : 0.95f) * (1 + 0.35f * std::sin(seed * 7.7f));
    h.bump = [=](V q) {
        const V l = in.pt(q); float d = 0.0012f * (fbm3(q * 34, 3, 4) - 0.5f) + 0.0006f * (fbm3(q * 150, 2, 8) - 0.5f);
        if (l.z < -0.055f && l.y < 0.03f && l.y > -0.04f) {  // the fold from the nose past the corner of the mouth: a soft dip, and the cheek resting on it
            const float x = std::fabs(l.x), t = (0.0120f - l.y) / 0.0290f, line = lerp(0.0172f, 0.0335f * wide, clampv(t, 0.f, 1.2f)) + 0.0030f * std::sin(PI * clampv(t, 0.f, 1.f)), away = x - line, on = smooth(-0.15f, 0.20f, t) * smooth(1.25f, 0.65f, t);
            d += crease * on * (-0.0012f * std::exp(-away * away / 0.0000070f) + 0.0011f * std::exp(-(away - 0.0060f) * (away - 0.0060f) / 0.0000300f)); }
        return d; };
    h.paint = [=](const Spot& q) {
        const V l = in.pt(q.p); const float x = std::fabs(l.x); V c = tone(skin, q); auto ball = [&](V p, float r) { return 1 - smooth(r * 0.1f, r, length(V{x, l.y, l.z} - p)); };
        c = lerp(c, c * V{1.18f, 0.84f, 0.80f}, std::max({(w ? 0.42f : 0.28f) * ball({0.043f, 0.014f, -0.070f}, 0.042f), 0.40f * ball({0, 0.012f, -0.115f}, 0.022f), 0.30f * ball({0.066f, 0.034f, 0.004f}, 0.034f)}));
        c = c * lerp(1.f, 0.84f, ball({0.034f, 0.047f, -0.080f}, 0.018f));
        if (!w) c = c * lerp(V{1, 1, 1}, V{0.70f, 0.72f, 0.77f}, smooth(0.004f, -0.014f, l.y - 0.10f * x) * smooth(0.010f, -0.02f, l.z) * smooth(-0.085f, -0.060f, l.y) * (0.5f + 0.5f * noise3(q.p * 420, 3)));
        const float out = clampv(x / M, 0.f, 1.f), seam = seamAt(x), upper = 0.0068f * plump * (1 - std::pow(out, 1.7f)) * (1 - 0.26f * std::exp(-x * x / 0.000009f) + 0.08f * std::exp(-(x - 0.0055f) * (x - 0.0055f) / 0.000012f)), lower = 0.0088f * plump * std::sqrt(std::max(0.f, 1 - out * out)) * (1 - 0.30f * out), lip = l.y > seam ? l.y - seam - upper : seam - lower - l.y;
        if (l.z < -0.074f && x < M) c = lerp(c, made ? V{0.170f, 0.038f, 0.038f} : c * V{0.88f, 0.62f, 0.60f}, smooth(0.0009f, -0.0009f, lip) * smooth(0.0002f, 0.0030f, l.y > seam ? upper : lower) * (0.88f + 0.24f * noise3({l.x * 900, l.y * 90, 0}, 6)));
        c = c * lerp(1.f, 0.42f, smooth(0.0024f, 0.0002f, std::fabs(l.y - seam)) * smooth(M * 1.06f, M * 0.86f, x) * smooth(-0.074f, -0.078f, l.z));
        { const float nx = (x - 0.0061f * beak) / 0.0034f, ny = (l.y - 0.0040f - snub) / 0.0036f; c = c * lerp(1.f, 0.16f, smooth(1.25f, 0.55f, std::sqrt(nx * nx + ny * ny)) * smooth(-0.092f, -0.096f, l.z)); }  // nostrils
        { const V pq = l * 620; const float dots = noise3(pq, 41) * noise3(l * 90, 43); if (L.skin.x > 0.36f && L.hair.x > 0.09f) c = lerp(c, c * V{0.70f, 0.52f, 0.42f}, 0.30f * smooth(0.36f, 0.56f, dots) * std::max(ball({0.026f, 0.022f, -0.092f}, 0.036f), 0.4f * ball({0, 0.090f, -0.080f}, 0.05f))); }  // freckles
        c = lerp(c, c * V{1.10f, 0.86f, 0.82f}, 0.8f * std::max(ball({0.0150f, 0.0060f, -0.094f}, 0.0085f), 0.6f * ball({0.0300f, 0.0360f, -0.082f}, 0.012f)));  // redder beside the nose and under the eyes
        c = c * lerp(1.f, 0.90f, smooth(0.0040f, 0.0f, std::fabs(x - 0.0185f - 0.55f * (0.010f - l.y))) * smooth(-0.014f, -0.004f, l.y) * smooth(0.016f, 0.008f, l.y) * smooth(-0.05f, -0.07f, l.z));
        const float along = (x - 0.011f) / 0.038f, arch = 0.0705f + brow + 0.0058f * std::sin(PI * clampv(along, 0.f, 1.f) * 0.78f), thick = (w ? 0.0024f : 0.0040f) * (1 - 0.55f * clampv(along, 0.f, 1.f));
        if (l.z < -0.03f) { c = lerp(c, lerp(hair * 0.75f, c, 0.12f), smooth(thick + 0.0014f, thick - 0.0010f, std::fabs(l.y - arch)) * smooth(-0.05f, 0.03f, along) * smooth(1.06f, 0.94f, along)); const float ex = (x - 0.0318f) / 0.0136f, ey = (l.y - 0.0500f) / (w ? 0.0066f : 0.0056f); c = c * lerp(1.f, made ? 0.12f : 0.30f, smooth(1.30f, 0.95f, std::sqrt(ex * ex + ey * ey)) * smooth(-0.6f, 0.1f, ey)); const float lid = ey - 1.95f + 0.55f * ex * ex; c = c * (1 - 0.34f * std::exp(-lid * lid / 0.030f) * smooth(1.15f, 0.6f, std::fabs(ex))) * (1 - 0.16f * smooth(-1.2f, -1.7f, ey) * smooth(-3.6f, -2.2f, ey) * smooth(1.3f, 0.6f, std::fabs(ex + 0.1f))); }
        if (close(L)) c = lerp(c, hair * 0.85f, 0.85f * smooth(-0.0065f, 0.0035f, hairline(L, l)) * (0.45f + 0.55f * noise3({l.x * 700, l.y * 160, l.z * 700}, 8)));
        if (bald) c = lerp(c, c * V{0.62f, 0.62f, 0.64f}, smooth(0.070f, 0.100f, l.y + 0.5f * l.z) * (0.4f + 0.6f * noise3(q.p * 380, 6)));
        return c;
    };
    Part& ear = o.part(T_HUMAN, 9, 0.0012f, 0.02f);  // u runs backwards, v up, w away from the head
    for (float d : {-1.f, 1.f}) {
        const float big = (w ? 0.93f : 1.02f) * (1 + 0.05f * std::sin(seed * 3.1f)); const V tilt{0.17f, 0.42f * d, 0}; const mat4 E = T(0.0655f * d, 0.0370f, 0.0000f) * mRotY(tilt.y) * mRotX(tilt.x);
        auto at = [&](float u, float v, float w) { return E.pt({w * d * big, v * big, u * big}); }; auto lump = [&](float u, float v, float w, float ru, float rv, float rw, float k) -> Part& { return ear.ell(HEAD, at(u, v, w), V{rw, rv, ru} * big, k, tilt); };
        lump(0.0135f, 0.0030f, -0.0010f, 0.0165f, 0.0295f, 0.0040f, 0); lump(0.0125f, -0.0030f, -0.0050f, 0.0120f, 0.0150f, 0.0042f, 0.004f); lump(0.0030f, -0.0010f, -0.0070f, 0.0080f, 0.0200f, 0.0085f, 0.005f); lump(0.0040f, -0.0190f, -0.0050f, 0.0060f, 0.0080f, 0.0070f, 0.005f);
        lump(0.0112f, -0.0035f, 0.0046f, 0.0086f, 0.0118f, 0.0074f, 0.0022f).carve(); lump(0.0125f, 0.0200f, 0.0040f, 0.0050f, 0.0052f, 0.0036f, 0.0020f).carve();
        const float groove[4][2] = {{0.0215f, 0.0230f}, {0.0258f, 0.0130f}, {0.0258f, 0.0000f}, {0.0210f, -0.0120f}}; for (int i = 0; i < 3; i++) ear.cone(HEAD, at(groove[i][0], groove[i][1], 0.0052f), at(groove[i + 1][0], groove[i + 1][1], 0.0052f), 0.0024f * big, 0.0024f * big, 0.0016f).carve();
        const float rim[11][3] = {{0.0070f, 0.0020f, 0.0008f}, {0.0010f, 0.0085f, 0.0010f}, {-0.0005f, 0.0190f, 0.0012f}, {0.0045f, 0.0285f, 0.0018f}, {0.0130f, 0.0325f, 0.0024f}, {0.0225f, 0.0290f, 0.0030f}, {0.0288f, 0.0195f, 0.0034f}, {0.0300f, 0.0070f, 0.0032f}, {0.0276f, -0.0060f, 0.0026f}, {0.0222f, -0.0165f, 0.0016f}, {0.0150f, -0.0235f, 0.0008f}};
        auto along = [&](float t) { const int i = std::min(int(t), 9); const float f = t - i; auto get = [&](int k) { k = std::clamp(k, 0, 10); return V{rim[k][0], rim[k][1], rim[k][2]}; }; const V p0 = get(i - 1), p1 = get(i), p2 = get(i + 1), p3 = get(i + 2), p = (p1 * 2 + (p2 - p0) * f + (p0 * 2 - p1 * 5 + p2 * 4 - p3) * (f * f) + (p1 * 3 - p0 - p2 * 3 + p3) * (f * f * f)) * 0.5f; return at(p.x, p.y, p.z); };
        auto fat = [&](float t) { return lerp(0.0014f, 0.0027f - 0.00007f * t, smooth(0, 1.4f, t)) * big; }; for (int i = 0; i < 26; i++) { const float t0 = i * 10.f / 26, t1 = (i + 1) * 10.f / 26; ear.cone(HEAD, along(t0), along(t1), fat(t0), fat(t1), 0.0010f); }
        ear.cone(HEAD, at(0.0190f, 0.0160f, 0.0012f), at(0.0210f, 0.0040f, 0.0024f), 0.0026f * big, 0.0029f * big, 0.0020f).cone(HEAD, at(0.0210f, 0.0040f, 0.0024f), at(0.0165f, -0.0130f, 0.0022f), 0.0029f * big, 0.0025f * big, 0.0020f).cone(HEAD, at(0.0190f, 0.0160f, 0.0012f), at(0.0140f, 0.0265f, 0.0004f), 0.0025f * big, 0.0018f * big, 0.0020f).cone(HEAD, at(0.0190f, 0.0130f, 0.0012f), at(0.0070f, 0.0130f, 0.0000f), 0.0022f * big, 0.0016f * big, 0.0020f);
        lump(0.0012f, -0.0035f, 0.0030f, 0.0034f, 0.0056f, 0.0032f, 0.0024f); lump(0.0120f, -0.0165f, 0.0022f, 0.0042f, 0.0026f, 0.0024f, 0.0024f); lump(0.0090f, -0.0245f, 0.0002f, 0.0078f, 0.0080f, 0.0036f, 0.0040f);
    }
    ear.bump = [](V q) { return 0.0005f * (fbm3(q * 90, 2, 14) - 0.5f); }; ear.paint = [=](const Spot& q) { const V c = tone(skin, q); return lerp(c, c * V{1.20f, 0.82f, 0.77f}, 0.45f) * (1 + 0.40f * std::min(q.cav, 0.f)) * lerp(0.62f, 1.f, smooth(0.15f, 0.75f, q.ao)); };
    Part& e = o.part(T_GLOW, 1, 0.0012f, 0.01f); for (float d : {-1.f, 1.f}) e.ell(HEAD, {0.0315f * d, 0.0500f, -0.0665f}, {0.0122f, 0.0122f, 0.0122f}, 0);
    const V iris = L.skin.x > 0.35f ? V{0.060f, 0.090f, 0.095f} : V{0.045f, 0.022f, 0.012f};
    const float white = lerp(0.60f, 1.0f, clampv(L.skin.x / 0.40f, 0.f, 1.f)); e.paint = [=](const Spot& q) { const V l = in.pt(q.p); const float x = std::fabs(l.x) - 0.0312f, y = l.y - 0.0500f, r = std::sqrt(x * x + y * y); V c = lerp(V{0.300f, 0.275f, 0.250f}, V{0.230f, 0.125f, 0.100f}, smooth(0.0065f, 0.0118f, std::fabs(x))) * white; c = lerp(c, c * V{1.0f, 0.62f, 0.55f}, 0.45f * smooth(0.62f, 0.80f, noise3({x * 900, y * 2600, 3}, 12)) * smooth(0.005f, 0.010f, std::fabs(x))); const float ray = noise3({std::atan2(y, x) * 9, r * 260, 2}, 7); c = lerp(c, lerp(iris * (0.55f + 1.1f * ray), iris * 0.22f, smooth(0.0044f, 0.0058f, r)), smooth(0.0062f, 0.0056f, r)); c = lerp(c, V{0.004f, 0.004f, 0.004f}, smooth(0.0027f, 0.0021f, r)) * lerp(0.26f, 1.0f, smooth(0.0056f, 0.0006f, y)) * lerp(0.55f, 1.0f, smooth(0.0125f, 0.0065f, std::fabs(x))); const float gx = l.x - (l.x > 0 ? 0.0312f : -0.0312f) + 0.0018f, gy = y - 0.0020f; return lerp(c, V{0.95f, 0.95f, 0.95f}, smooth(0.0011f, 0.0006f, std::sqrt(gx * gx + gy * gy))); };
}
void hair(Sculptor& o, const Look& L, const mat4* b) {
    if (L.cut == HR_BALD) return;
    const int cut = L.cut; Part& h = o.part(T_HAIR, 6, close(L) ? 0.0021f : 0.0027f, 0.05f); const bool full = cut == HR_LONG || cut == HR_CURTAIN, big = cut == HR_CURLY; const float up = big ? 0.024f : full ? 0.012f : cut == HR_TAIL ? 0.0105f : 0.0100f;
    if (close(L)) {  // the skull's own shape, a little further out, thinning to nothing at the hairline
        const bool hat = cut == HR_CAP; const float thick = cut == HR_TAIL ? 0.0085f : hat ? 0.0060f : 0.0135f; h.ell(HEAD, {0, 0.088f, 0.010f}, {0.0735f, 0.0790f, 0.0930f}, 0.03f).ell(HEAD, {0, 0.092f, -0.042f}, {0.0600f, 0.0560f, 0.0440f}, 0.03f).ell(HEAD, {0, 0.022f, -0.036f}, {0.0545f, 0.0660f, 0.0500f}, 0.03f).cone(NECK, {0, -0.075f, 0.014f}, {0, 0.075f, 0.004f}, L.woman ? 0.050f : 0.058f, L.woman ? 0.046f : 0.054f, 0.03f);
        const Part skull = h; const mat4 to = rigidInverse(b[HEAD]); const bool tail = cut == HR_TAIL; Part pony = h; pony.s.clear();
        if (tail) { pony.cone(HEAD, {0, 0.126f, 0.090f}, {0, 0.121f, 0.128f}, 0.0150f, 0.0165f, 0.008f).cone(HEAD, {0, 0.121f, 0.128f}, {0, 0.070f, 0.152f}, 0.0175f, 0.0215f, 0.016f).cone(HEAD, {0, 0.070f, 0.152f}, {0, 0.005f, 0.146f}, 0.0215f, 0.0180f, 0.016f).cone(HEAD, {0, 0.005f, 0.146f}, {0, -0.085f, 0.126f}, 0.0180f, 0.0045f, 0.016f); for (const auto& c : pony.s) h.s.push_back(c); }
        h.ell(HEAD, {0, 0.090f, 0.010f}, {0.0935f, 0.1000f, 0.1130f}, 0); const Look look = L;
        h.shape = [=](V q) { const V l = to.pt(q); const float over = hairline(look, l), s = smooth(-0.004f, tail ? 0.034f : 0.052f, over), side = tail ? 1.f : lerp(0.55f, 1.f, smooth(0.06f, 0.14f, l.y)); const float cap = std::max({skull.dist(q) - thick * side * s + 0.0014f * (1 - s), -0.006f - over, hat ? l.y - 0.106f : -1.f}); if (!tail) return cap; const float d = pony.dist(q), k = std::max(0.014f - std::fabs(cap - d), 0.f); return std::min(cap, d) - k * k / 0.056f; };
    } else {
    h.ell(HEAD, {0, 0.092f + up * 0.3f, 0.010f}, {0.0745f + up, 0.0790f + up, 0.0945f + up}, 0);
    h.box(HEAD, {0, 0.0f, -0.112f}, {0.2f, big ? 0.106f : L.woman ? 0.094f : 0.099f, 0.0700f}, 0.03f, 0.010f).carve().box(HEAD, {0, -0.10f, 0}, {0.3f, full || big ? 0.085f : cut == HR_TAIL ? 0.108f : 0.118f, 0.3f}, 0.004f, 0.012f).carve();
    }
    for (float d : {-1.f, 1.f}) {
        if (cut == HR_CURTAIN) h.cone(HEAD, {0.008f * d, 0.170f, -0.058f}, {0.048f * d, 0.132f, -0.086f}, 0.0150f, 0.0120f, 0.02f).cone(HEAD, {0.048f * d, 0.132f, -0.086f}, {0.070f * d, 0.066f, -0.058f}, 0.0120f, 0.0070f, 0.012f).cone(HEAD, {0.030f * d, 0.150f, -0.080f}, {0.064f * d, 0.090f, -0.070f}, 0.0100f, 0.0070f, 0.012f);
        if (cut == HR_LONG) h.cone(HEAD, {0.010f * d, 0.163f, -0.050f}, {0.058f * d, 0.124f, -0.066f}, 0.0130f, 0.0120f, 0.03f).cone(HEAD, {0.058f * d, 0.128f, -0.066f}, {0.077f * d, 0.030f, -0.038f}, 0.0120f, 0.0130f, 0.02f).cone(HEAD, {0.077f * d, 0.030f, -0.038f}, {0.084f * d, -0.050f, -0.030f}, 0.0140f, 0.0130f, 0.02f).cone(HEAD, {0.084f * d, -0.050f, -0.030f}, {0.070f * d, -0.128f, -0.036f}, 0.0130f, 0.0030f, 0.02f);
        if (cut == HR_CURLY) h.ell(HEAD, {0.078f * d, 0.050f, 0.012f}, {0.030f, 0.066f, 0.056f}, 0.02f).ell(HEAD, {0.062f * d, 0.138f, -0.050f}, {0.036f, 0.032f, 0.032f}, 0.02f);
    }
    if (cut == HR_LONG) for (int i = 0; i < 9; i++) { const float a = (i - 4) * 0.42f, s = std::sin(a), c = std::cos(a); h.cone(HEAD, {0.074f * s, 0.090f, 0.020f + 0.082f * c}, {0.090f * s, -0.116f - 0.026f * std::cos(i * 2.1f), 0.030f + 0.060f * c}, 0.0270f, 0.0120f, 0.035f); }
    if (cut == HR_CURTAIN) for (int i = 0; i < 7; i++) { const float a = (i - 3) * 0.42f, s = std::sin(a), c = std::cos(a); h.cone(HEAD, {0.074f * s, 0.080f, 0.018f + 0.080f * c}, {0.068f * s, -0.010f, 0.016f + 0.068f * c}, 0.0180f, 0.0100f, 0.02f); }
    if (cut == HR_CURLY) h.ell(HEAD, {0, 0.030f, 0.080f}, {0.070f, 0.066f, 0.048f}, 0.03f);
    if (cut == HR_TAIL) for (float d : {-1.f, 1.f}) h.cone(HEAD, {0.012f, 0.160f, -0.050f}, {0.016f + 0.044f * d, 0.118f, -0.072f}, 0.0110f, 0.0090f, 0.024f).cone(HEAD, {0.016f + 0.044f * d, 0.118f, -0.072f}, {0.071f * d, 0.050f, -0.040f}, 0.0085f, 0.0040f, 0.016f);
    if (cut == HR_TAIL) h.cone(HEAD, {0, 0.128f, 0.098f}, {0, 0.120f, 0.136f}, 0.0170f, 0.0230f, 0.008f).cone(HEAD, {0, 0.120f, 0.136f}, {0, 0.020f, 0.156f}, 0.0250f, 0.0230f, 0.016f).cone(HEAD, {0, 0.020f, 0.156f}, {0, -0.080f, 0.136f}, 0.0230f, 0.0060f, 0.016f);
    const mat4 in = rigidInverse(b[HEAD]);
    auto lock = [=](V q) { const V l = in.pt(q); if (cut == HR_TAIL && l.z < 0.104f) { const V n = normalize(l - V{0, 0.128f, 0.122f}); return 0.6f * noise3({n.x * 30, n.y * 30, n.z * 6}, 5) + 0.4f * noise3({n.x * 75, n.y * 75, n.z * 12}, 6); } if (cut == HR_CURLY) return 0.65f * noise3(l * 78, 5) + 0.35f * noise3(l * 170, 7); const float a = std::atan2(l.x, l.z - 0.012f); const float c = std::atan2(l.x, l.z - 0.045f), r = length(l - V{0, 0.170f, 0.045f}); return cut == HR_CROP || cut == HR_CAP ? 0.6f * noise3({std::sin(c) * 22, std::cos(c) * 22, r * 34}, 5) + 0.4f * noise3({std::sin(c) * 58, std::cos(c) * 58, r * 60}, 6) : 0.6f * noise3({a * 17, l.y * 11, l.y > 0.13f ? l.z * 40 : 0.f}, 5) + 0.4f * noise3({a * 44, l.y * 20, l.y > 0.13f ? l.z * 60 : 0.f}, 9); };
    const float rough = big ? 0.020f : close(L) ? 0.0016f : 0.0034f; h.bump = [=](V q) { return rough * (lock(q) - 0.5f); };
    const V col = L.hair; h.paint = [=](const Spot& q) { const float deep = big ? 0.f : 0.16f * smooth(0.02f, -0.10f, in.pt(q.p).y); return vmax(col * ((big ? 0.60f : 0.70f) - deep + (big ? 0.80f : 0.46f) * lock(q.p)) * lerp(0.45f, 1.f, smooth(0.15f, 0.8f, q.ao)), {0.004f, 0.004f, 0.004f}); };
    if (cut == HR_CAP) {
        Part& c = o.part(T_FABRIC, 16, 0.0030f, 0.03f); c.ell(HEAD, {0, 0.102f, 0.008f}, {0.0860f, 0.0860f, 0.1050f}, 0).box(HEAD, {0, 0.0f, 0}, {0.3f, 0.099f, 0.3f}, 0.002f, 0.004f).carve(); c.ell(HEAD, {0, 0.1020f, -0.0960f}, {0.0740f, 0.0085f, 0.0800f}, 0.003f, {0.12f, 0, 0}); c.ell(HEAD, {0, 0.188f, 0.008f}, {0.0070f, 0.0040f, 0.0070f}, 0.002f);
        c.bump = [=](V q) { const V l = in.pt(q); const float a = std::atan2(l.x, l.z - 0.008f) / (PI / 3); return -0.0016f * std::exp(-std::pow((a - std::round(a)) * 0.09f / 0.0030f, 2.f)) * smooth(0.10f, 0.12f, l.y); }; c.paint = fabric({0.150f, 0.020f, 0.022f}, false);
    }
}

// ---------------------------------------------------------------- clothes
struct Shell { float loose, hem, sleeve; };  // room between cloth and body, lower edge from the hips, length of the sleeve from the shoulder
Limb cloth(Sculptor& o, Part& s, const Look& L, const Frame_& f, Shell k, int i) {
    const float l = k.loose; Limb arm = sleeve(o, f, i, 0.056f, std::min(k.sleeve, f.arm + 0.045f), 1); const int A = i ? ARM_L : ARM_R, F = A + 1; const float w = L.woman ? 0.86f : 1.f;
    if (L.top == TP_SUIT) s.ell(A, {0, -0.012f, 0}, {0.045f * w + l, 0.056f, 0.050f * w + l}, 0.05f); else s.ell(A, {0, -0.022f, 0}, {0.039f * w + l, 0.046f, 0.045f * w + l}, 0.034f);  // only a suit is padded
    if (k.sleeve < f.arm) s.cone(A, {0, -0.03f, 0}, {0, -k.sleeve - 0.02f, 0}, 0.048f * w + l, 0.048f * w + l * 1.6f, 0.03f).box(A, {0, -k.sleeve - 0.10f, 0}, {0.11f, 0.10f, 0.14f}, 0.003f, 0.003f).carve();
    else {
        s.cone(A, {0, -0.03f, 0}, {0, -f.arm, 0}, 0.048f * w + l, 0.040f * w + l, 0.03f).cone(F, {0, 0, 0}, {0, -f.fore + 0.040f, 0}, 0.040f * w + l, 0.032f * w + l, 0.02f).ell(F, {0, -f.fore + 0.040f, 0}, {0.037f * w + l * 1.25f, 0.016f, 0.037f * w + l * 1.25f}, 0.012f).cone(F, {0, -f.fore + 0.030f, 0}, {0, -f.fore + 0.006f, 0}, 0.031f * w + l * 0.35f, 0.030f * w + l * 0.35f, 0.004f);
        for (int n = 0; n < 4; n++) { const float y = f.arm + f.fore - 0.050f - 0.021f * n, a0 = 75.f * n + 50 * i; arm.fold(a0, y, a0 + 176, y - 0.008f, 0.006f, 0.0080f, 0.0070f - 0.0011f * n); arm.fold(a0 + 166, y - 0.004f, a0 + 340, y + 0.004f, -0.006f, 0.0080f, 0.0064f - 0.0011f * n); }
    }
    return arm;
}
struct Worn { Part* p; Limb arm[2]; };
// Opens the front of a garment in a V: closed at height y0, wider by slope for every metre up.
void vneck(Part& p, const mat4& in, float y0, float slope) { const Part whole = p; p.shape = [whole, in, y0, slope](V q) { const float d = whole.dist(q); const V l = in.pt(q); return l.z > -0.01f ? d : std::max(d, std::min(slope * (l.y - y0) - std::fabs(l.x), -l.z)); }; }
// The part of a garment that goes round the trunk, then its two sleeves.
Worn garment(Sculptor& o, const Look& L, const Frame_& f, const mat4* b, int tex, float scale, float cell, Shell k, float folds) {
    Part& s = o.part(tex, scale, cell, 0.07f); const float l = k.loose, w = L.woman ? 0.88f : 1.f, sx = f.shoulderW - 0.050f;
    const float tail = (L.woman ? 0.122f : 0.127f) + (k.hem < -0.045f ? 0.014f : 0.f); if (k.hem < 0.02f) s.cone(PELVIS, {0, k.hem - 0.02f, 0.010f}, {0, 0.050f, 0.004f}, tail + 0.004f + l, tail + l, 0.03f, {1.31f, 1, 1});
    s.cone(PELVIS, {0, std::max(k.hem - 0.02f, 0.050f), 0.002f}, {0, 0.125f, 0}, k.hem < 0.02f ? tail + l : 0.117f + l, (!L.woman && (L.top == TP_FLANNEL || L.top == TP_TEE || L.top == TP_POLO) ? 0.119f : 0.104f * w) + l, 0.03f, {1.31f, 1, 1}).ell(CHEST, {0, 0.165f, 0.002f}, {0.146f * w + l, 0.190f, 0.106f * w + l}, 0.07f).ell(CHEST, {0, 0.285f, 0.006f}, {0.163f * w + l, 0.135f, 0.108f * w + l}, 0.06f);
    const bool pad = L.top == TP_SUIT; s.cone(CHEST, {-sx, pad ? 0.340f : 0.324f, 0.008f}, {sx, pad ? 0.340f : 0.324f, 0.008f}, 0.050f * w + l, 0.050f * w + l, pad ? 0.06f : 0.045f); if (L.woman) s.ell(CHEST, {0, 0.240f, -0.052f}, {0.118f + l, 0.078f, 0.058f + l}, 0.06f);
    for (float d : {-1.f, 1.f}) s.cone(CHEST, {(pad ? sx - 0.005f : sx + 0.020f) * d, pad ? 0.356f : 0.344f, 0.012f}, {0.044f * d, 0.398f, 0.018f}, (pad ? 0.034f : 0.024f) + l * 0.8f, 0.030f + l * 0.5f, pad ? 0.05f : 0.036f);
    s.ell(NECK, {0, 0.004f, 0.008f}, {0.0600f * (L.woman ? 0.92f : 1.f) + l * 0.7f, 0.0360f, 0.0620f + l * 0.7f}, 0.006f).carve();
    if (k.hem < -0.045f) for (int i = 0; i < 2; i++) s.cone(i ? THIGH_L : THIGH_R, {0, 0, 0}, {0, -0.10f, 0}, 0.092f, 0.092f, 0.012f);
    s.box(PELVIS, {0, k.hem - 0.20f, 0}, {0.36f, 0.20f, 0.36f}, 0.004f, 0.002f).carve();
    Worn r{&s, {}}; for (int i = 0; i < 2; i++) if (k.sleeve > 0) r.arm[i] = cloth(o, s, L, f, k, i);
    const mat4 in = rigidInverse(b[CHEST]); const Limb a0 = r.arm[0], a1 = r.arm[1]; const float sleeve = k.sleeve, side = f.shoulderW, hem = k.hem - f.waist; const V pit[2] = {b[CHEST].pt({side - 0.03f, 0.30f, -0.03f}), b[CHEST].pt({0.03f - side, 0.30f, -0.03f})};
    s.bump = [=](V q) {
        const V c = in.pt(q); float v = 0, body = 1; const float near2 = std::max(near(q, pit[0], 0.16f), near(q, pit[1], 0.16f)), low = smooth(hem + 0.16f, hem + 0.02f, c.y);
        if (sleeve > 0) { const Limb& arm = c.x > 0 ? a0 : a1; float a, h; arm.at(q, a, h); const float off = arm.off(q), on = smooth(side - 0.070f, side - 0.020f, std::fabs(c.x)) * smooth(-0.060f, 0.0f, h) * smooth(0.082f + l, 0.060f + l, off); body = 1 - on * smooth(0.05f, 0.13f, h); v = on * (arm.height(a, h) * folds - 0.0015f * std::exp(-std::pow((h - 0.012f - 0.012f * std::cos(a)) / 0.0080f, 2.f))); }
        const float edge = smooth(hem - 0.002f, hem + 0.014f, c.y); v -= 0.0011f * std::exp(-std::pow((c.y - hem - 0.024f) / 0.0040f, 2.f)) * body; return v * edge + edge * folds * (0.0085f * near2 * body * (cloth3(q, {c.x > 0 ? 0.55f : -0.55f, 0.8f, 0.2f}, 34, 51) - 0.5f) + 0.0100f * low * body * (cloth3(q, {0.85f, 0.45f, 0.5f}, 30, 53) - 0.36f) + 0.0042f * (cloth3(q, {-0.6f, 0.7f, 0.4f}, 40, 57) - 0.5f));
    };
    return r;
}
// A shirt under a jacket: only the strip down the front and the neck, or it would push through when the arms move.
void beneath(Part& p, const mat4& in, float half) { const Part whole = p; p.shape = [whole, in, half](V q) { const V l = in.pt(q); return std::max(whole.dist(q), std::min(std::max(std::fabs(l.x) - half, l.z + 0.02f), std::max(std::sqrt(l.x * l.x + (l.z - 0.012f) * (l.z - 0.012f)) - 0.086f, 0.350f - l.y))); }; }
// Where a spot lies on the cloth as it was cut: along the thread one way and the other, in metres. True on a sleeve.
bool weft(const Worn& g, const mat4& in, float side, V q, float& u, float& v) {
    const V c = in.pt(q); const Limb& arm = c.x > 0 ? g.arm[0] : g.arm[1]; float a, h; arm.at(q, a, h); if (std::fabs(c.x) > side - 0.035f && h > 0.015f && arm.off(q) < 0.074f) { u = a * 0.056f; v = h; return true; }
    u = std::atan2(c.x, -c.z) * 0.125f; v = c.y; return false;
}
// The same as a distance, above 0 on a sleeve, for a seam without teeth.
float armhole(const Worn& g, const mat4& in, float side, V q) { const V c = in.pt(q); const Limb& arm = c.x > 0 ? g.arm[0] : g.arm[1]; float a, h; arm.at(q, a, h); return std::min(std::min(std::fabs(c.x) - side + 0.035f, h - 0.015f), 0.074f - arm.off(q)); }
// A shirt collar: a low stand round the neck, and a leaf folded over it that lies on the shirt and ends in two points.
void collar(Part& c, const Part& shirt, const mat4* b, float drop, float open, const Part* over = nullptr) {
    const mat4 in = rigidInverse(b[NECK]); const Part under = shirt, vest = over ? *over : shirt; const bool two = over; c.cell = 0.0026f; auto both = [](float a, float b, float r) { const float k = std::max(r - std::fabs(a - b), 0.f); return std::max(a, b) + k * k / (4 * r); }; c.ell(CHEST, rigidInverse(b[CHEST]).pt(b[NECK].pt({0, 0, 0.008f})), {0.170f, 0.120f, 0.170f}, 0);
    c.shape = [=](V q) {
        const V l = in.pt(q), e = l - V{0, 0.004f, 0.008f}; const float th = std::fabs(std::atan2(e.x, -e.z)), flat = std::sqrt(e.x * e.x + e.z * e.z), rho = std::sqrt(flat * flat + 1.7f * e.y * e.y), top = two ? std::min(under.full(q), vest.full(q)) : under.full(q), point = std::exp(-std::pow((th - open - 0.10f) / 0.30f, 2.f));
        const float leaf = both(both(top - 0.0072f, rho - 0.066f - drop * (1 + 0.75f * point), 0.006f), std::max({-0.016f - top, 0.050f - rho, (open - th) * flat}), 0.004f), stand = std::max(both(flat - 0.0664f + 0.12f * l.y, l.y - 0.017f - 0.004f * std::cos(th), 0.005f), std::max({0.050f - flat, -0.030f - l.y, (open * 0.75f - th) * flat}));
        const float wide = two ? 0.020f : 0.010f, k = std::max(wide - std::fabs(leaf - stand), 0.f); return std::min(leaf, stand) - k * k / (4 * wide); };
}
void clothes(Sculptor& o, const Look& L, const Frame_& f, const mat4* b) {
    const mat4 in = rigidInverse(b[CHEST]), hips = rigidInverse(b[PELVIS]); const float side = f.shoulderW, wrist = f.arm + f.fore; const V a = L.a, c2 = L.b;
    trousers(o, f, 1, L.top == TP_TEE || L.top == TP_FLANNEL ? 0.096f : L.woman ? 0.082f : 0.088f, L.woman ? 0.052f : 0.060f, 0.104f, L.legs, false, T_FABRIC, true);
    if (const float over = L.top == TP_FLANNEL ? -0.086f : L.top == TP_TEE ? -0.072f : L.top == TP_KNIT ? -0.050f : L.top == TP_DENIM || L.top == TP_TRACK ? 0.010f : 1.f; over < 1) { auto old = o.parts.back().bump; o.parts.back().bump = [=](V q) { return old(q) - 0.014f * smooth(over - 0.004f, over + 0.022f, hips.pt(q).y); }; }  // out of the way under the shirt
    if (L.denim) { const V base = L.legs; const mat4 t[2] = {rigidInverse(b[THIGH_R]), rigidInverse(b[THIGH_L])}; o.parts.back().paint = [=](const Spot& q) { const V l = t[hips.pt(q.p).x > 0 ? 0 : 1].pt(q.p); const float worn = smooth(0.035f, 0.085f, -l.z) * smooth(0.02f, -0.12f, l.y) * smooth(-0.62f, -0.40f, l.y) * (0.6f + 0.8f * fbm3(q.p * 9, 2, 5)); V c = fabric(base, false)(q); c = lerp(c, vmin(base * 2.3f + V{0.05f, 0.05f, 0.05f}, {0.42f, 0.46f, 0.52f}) * (0.8f + 0.4f * fbm3(q.p * 70, 2, 9)), clampv(worn * 0.55f + 0.5f * std::max(q.cav, 0.f), 0.f, 0.8f)); return c; }; }
    if (L.top == TP_BAR || L.top == TP_POLO) { Part& t = o.part(T_LEATHER, 9, 0.0046f, 0.05f); t.cone(PELVIS, {0, 0.050f, 0}, {0, 0.095f, 0}, 0.1230f, 0.1230f, 0.002f, {1.30f, 1, 1}).box(PELVIS, {0, 0.292f, 0}, {0.3f, 0.20f, 0.3f}, 0.003f, 0.010f).carve().box(PELVIS, {0, -0.147f, 0}, {0.3f, 0.20f, 0.3f}, 0.003f, 0.010f).carve(); t.paint = finish({0.030f, 0.022f, 0.016f}, 0.3f, 1.2f); }
    auto stripes = [](float x, float period, float from, float to) { const float t = x / period - std::floor(x / period); return smooth(from - 0.03f, from + 0.03f, t) * smooth(to + 0.03f, to - 0.03f, t); };
    auto front = [&](Part& p, float half) { p.box(CHEST, {0, 0.12f, -0.215f}, {half, 0.42f, 0.200f}, 0.004f, 0.004f).carve(); };
    auto tee = [&](V col, float loose, float hem) -> Worn { Worn t = garment(o, L, f, b, T_FABRIC, 11, 0.0052f, {loose, hem, 0.0f}, 0.8f); t.p->paint = fabric(col, false); Part& n = o.part(T_FABRIC, 14, 0.0036f, 0.04f); for (int i = 0; i < 16; i++) { const float t0 = i * PI / 8, t1 = (i + 1) * PI / 8; if (std::cos(t0 + PI / 16) < -0.1f) continue; auto at = [&](float q) { return V{0.0600f * std::sin(q), -0.022f - 0.020f * std::cos(q), 0.010f - 0.0600f * std::cos(q)}; }; n.cone(NECK, at(t0), at(t1), 0.0060f, 0.0060f, 0.002f); } n.paint = fabric(col * 0.9f, false); return t; };
    switch (L.top) {
    case TP_FLANNEL: {
        beneath(*tee(WHITE, 0.0f, -0.050f).p, in, 0.066f); const Worn g = garment(o, L, f, b, T_FABRIC, 9, 0.0042f, {0.014f, -0.086f, wrist}, 0.90f); front(*g.p, 0.042f);
        g.p->paint = [=](const Spot& q) { float u, v; weft(g, in, side, q.p, u, v); const float x = stripes(u, 0.074f, 0.12f, 0.58f), y = stripes(v, 0.074f, 0.12f, 0.58f), t = std::max(stripes(u, 0.074f, 0.80f, 0.86f), stripes(v, 0.074f, 0.80f, 0.86f)); V c = lerp(a, c2, 0.46f * x + 0.46f * y); c = lerp(c, V{0.30f, 0.25f, 0.13f}, t * 0.55f); return fabric(c, false)(q); };
        Part& c = o.part(T_FABRIC, 9, 0.0036f, 0.04f); collar(c, *g.p, b, 0.036f, 0.42f); c.paint = [=](const Spot& q) { const V l = in.pt(q.p); return fabric(lerp(a, c2, 0.46f * stripes(l.x, 0.074f, 0.12f, 0.58f) + 0.46f * stripes(l.z, 0.074f, 0.12f, 0.58f)), false)(q); }; break; }
    case TP_DENIM: {
        beneath(*tee(c2, 0.0f, 0.045f).p, in, 0.066f); const Worn g = garment(o, L, f, b, T_FABRIC, 9, 0.0048f, {0.013f, 0.010f, wrist}, 0.75f); front(*g.p, 0.044f); auto old = g.p->bump; g.p->bump = [=](V q) { const V l = in.pt(q); const float yoke = std::fabs(l.y - 0.335f), seam = std::fabs(std::fabs(l.x) - 0.088f - 0.10f * (l.y - 0.1f)); return old(q) - 0.0026f * (std::fabs(l.x) < side - 0.03f ? std::exp(-std::pow(yoke / 0.0040f, 2.f)) + (l.y < 0.33f ? std::exp(-std::pow(seam / 0.0040f, 2.f)) : 0.f) : 0.f); };
        g.p->paint = [=](const Spot& q) { const float n = fbm3(q.p * 11, 3, 21); return lerp(fabric(a, false)(q), V{0.30f, 0.36f, 0.43f} * (0.8f + 0.4f * fbm3(q.p * 70, 2, 9)), clampv(0.75f * smooth(0.50f, 0.72f, n) * 0.6f + 0.6f * std::max(q.cav, 0.f), 0.f, 0.75f)); };
        Part& c = o.part(T_FABRIC, 9, 0.0036f, 0.04f); collar(c, *g.p, b, 0.036f, 0.46f); for (float d : {-1.f, 1.f}) c.box(CHEST, {0.090f * d, 0.300f, -0.128f}, {0.032f, 0.0130f, 0.0055f}, 0.004f, 0.002f, {0.05f, 0.35f * d, 0}); c.paint = fabric(a * 0.92f, false);
        Part& m = o.part(T_CHROME, 9, 0.0018f, 0.02f); for (int i = 0; i < 5; i++) m.ell(CHEST, {-0.058f, 0.040f + i * 0.062f, -0.1235f - 0.006f * std::sin(i * 0.8f)}, {0.0065f, 0.0065f, 0.0035f}, 0); m.paint = finish({0.34f, 0.27f, 0.16f}, 0.2f, 0.8f); break; }
    case TP_TRACK: {
        const Worn g = garment(o, L, f, b, T_FABRIC, 15, 0.0032f, {0.016f, 0.010f, wrist}, 0.95f);
        g.p->paint = [=](const Spot& q) { float u, v; const bool arm = weft(g, in, side, q.p, u, v); const V l = in.pt(q.p); (void)arm; V c = lerp(a, WHITE, smooth(0.0150f, 0.0090f, std::fabs(u - 0.056f * PI / 2))); { const float chev = l.y - 0.235f - 0.30f * std::fabs(l.x); V t = lerp(a, c2, smooth(-0.003f, 0.003f, chev)); t = lerp(t, WHITE, smooth(0.0125f, 0.0065f, std::fabs(chev + 0.004f))); if (l.z < 0) t = lerp(t, V{0.03f, 0.03f, 0.03f}, smooth(0.0050f, 0.0032f, std::fabs(l.x))); c = lerp(t, c, smooth(-0.004f, 0.003f, armhole(g, in, side, q.p))); } return fabric(c, false)(q); };
        Part& c = o.part(T_FABRIC, 15, 0.0028f, 0.04f); const mat4 nk = rigidInverse(b[NECK]); c.cone(NECK, {0, -0.060f, 0.012f}, {0, 0.034f, 0.004f}, 0.0860f, 0.0800f);
        c.shape = [nk](V q) { const V l = nk.pt(q); const float t = clampv((l.y + 0.060f) / 0.086f, 0.f, 1.f), flat = std::sqrt(l.x * l.x + (l.z - lerp(0.012f, 0.004f, t)) * (l.z - lerp(0.012f, 0.004f, t))), r = lerp(0.0760f, 0.0660f, t), y = -0.060f + 0.086f * t; return std::sqrt((flat - r) * (flat - r) + (l.y - y) * (l.y - y)) - 0.0046f - 0.0010f * std::sin(std::atan2(l.x, l.z) * 5 + l.y * 60); };
        c.paint = [=](const Spot& q) { const V l = nk.pt(q.p); return fabric(l.z < 0 ? lerp(c2, V{0.03f, 0.03f, 0.03f}, smooth(0.0050f, 0.0032f, std::fabs(l.x))) : c2, false)(q); };
        Part& z = o.part(T_CHROME, 12, 0.0020f, 0.02f); z.box(CHEST, {0, 0.392f, -0.106f}, {0.0042f, 0.0110f, 0.0040f}, 0.002f, 0.001f); z.paint = finish({0.4f, 0.4f, 0.42f}, 0.2f, 0.8f); break; }
    case TP_KNIT: {
        const Worn g = garment(o, L, f, b, T_FABRIC, 6, 0.0038f, {0.014f, -0.050f, wrist}, 0.5f); auto old = g.p->bump; auto ribs = [=](V q) { float u, v; const bool arm = weft(g, in, side, q, u, v); const float p = 0.026f, x = u / p - std::floor(u / p) - 0.5f, cable = 0.5f + 0.5f * std::cos((v / 0.045f + 0.5f * smooth(-0.22f, 0.22f, x)) * 2 * PI); const float hem = arm ? smooth(wrist - 0.075f, wrist - 0.065f, v) : smooth(-0.095f, -0.105f, v); return lerp((1 - 4 * x * x) * (0.55f + 0.45f * cable), 0.5f + 0.5f * std::sin(u / 0.013f * 2 * PI), hem); };
        g.p->bump = [=](V q) { return old(q) + 0.0040f * (ribs(q) - 0.5f); }; g.p->paint = [=](const Spot& q) { return fabric(lerp(c2, a, smooth(0.0f, 0.8f, ribs(q.p))) * 0.80f, false)(q); };
        Part& c = o.part(T_FABRIC, 6, 0.0040f, 0.04f); c.cone(NECK, {0, -0.055f, 0.012f}, {0, 0.018f, 0.004f}, 0.0640f, 0.0560f).cone(NECK, {0, 0.004f, 0.005f}, {0, 0.026f, 0.004f}, 0.0610f, 0.0600f, 0.006f); c.bump = [](V q) { return 0.0022f * std::sin(std::atan2(q.x, q.z) * 30); }; c.paint = fabric(a, false); break; }
    case TP_TEE: {
        const Worn g = garment(o, L, f, b, T_FABRIC, 11, 0.0025f, {0.012f, -0.072f, 0.215f}, 0.85f); g.p->ell(NECK, {0, 0.012f, 0.008f}, {0.0740f, 0.0440f, 0.0760f}, 0.006f).carve();
        g.p->paint = [=](const Spot& q) { const V l = in.pt(q.p); V c = a; if (l.z < -0.03f && std::fabs(l.x) < 0.1f) { const float x = l.x, y = l.y - 0.235f, r = std::sqrt(x * x + y * y); static const float B[6][2] = {{0.014f, 0.049f}, {-0.024f, -0.005f}, {-0.003f, -0.005f}, {-0.014f, -0.049f}, {0.024f, 0.009f}, {0.003f, 0.009f}}; float bolt = 1; bool in2 = false; for (int i = 0, j = 5; i < 6; j = i++) { const float ex = B[j][0] - B[i][0], ey = B[j][1] - B[i][1], wx = x - B[i][0], wy = y - B[i][1], t = clampv((wx * ex + wy * ey) / (ex * ex + ey * ey), 0.f, 1.f); bolt = std::min(bolt, std::hypot(wx - ex * t, wy - ey * t)); if ((B[i][1] > y) != (B[j][1] > y) && x < ex * (y - B[i][1]) / ey + B[i][0]) in2 = !in2; } if (in2) bolt = -bolt;
            const float ink = std::max(smooth(0.0014f, -0.0014f, std::fabs(r - 0.066f) - 0.0042f), smooth(0.0014f, -0.0014f, bolt)); c = lerp(c, c2, ink * (0.62f + 0.38f * smooth(0.34f, 0.50f, fbm3(q.p * 130, 3, 77)))); } return fabric(c, false)(q); };
        Part& n = o.part(T_FABRIC, 14, 0.0036f, 0.04f); for (int i = 0; i < 16; i++) { const float t0 = i * PI / 8, t1 = (i + 1) * PI / 8; auto at = [&](float q) { return V{0.0640f * std::sin(q), -0.018f - 0.020f * std::cos(q), 0.010f - 0.0640f * std::cos(q)}; }; n.cone(NECK, at(t0), at(t1), 0.0105f, 0.0105f, 0.002f); } n.paint = fabric(a, false);
        Part& p = o.part(T_PLASTIC_BLACK, 6, 0.0030f, 0.02f); for (int i = 0; i < 12; i++) { const float t0 = (i - 6) * 0.262f, t1 = (i - 5) * 0.262f; auto at = [](float q) { return V{0.0960f * std::sin(q), 0.0900f + 0.1060f * std::cos(q), 0.018f}; }; p.cone(HEAD, at(t0), at(t1), 0.0075f, 0.0075f, 0.002f); } for (float d : {-1.f, 1.f}) p.ell(HEAD, {0.082f * d, 0.038f, 0.012f}, {0.0140f, 0.0400f, 0.0350f}, 0.004f).ell(HEAD, {0.095f * d, 0.038f, 0.012f}, {0.0120f, 0.0310f, 0.0280f}, 0.003f); p.paint = finish({0.026f, 0.026f, 0.028f}, 0.2f, 1.0f); break; }
    case TP_BAR: {
        const Worn g = garment(o, L, f, b, T_FABRIC, 13, 0.0048f, {0.004f, 0.072f, wrist}, 0.80f); g.p->paint = fabric(a, false); Part& c = o.part(T_FABRIC, 13, 0.0032f, 0.04f); c.paint = fabric(a, false);
        const Worn v = garment(o, L, f, b, T_FABRIC, 17, 0.0046f, {0.017f, 0.060f, 0.0f}, 0.25f); for (float d : {-1.f, 1.f}) v.p->ell(CHEST, {(side + 0.016f) * d, 0.345f, 0.0f}, {0.080f, 0.150f, 0.200f}, 0.004f).carve(); const Part uncut = *v.p; v.p->ell(NECK, {0, 0, 0.008f}, {0.0800f, 0.0560f, 0.0820f}, 0.004f).carve(); vneck(*v.p, in, 0.165f, 0.30f); collar(c, *g.p, b, 0.024f, 0.13f, &uncut); v.p->paint = fabric(c2, false);
        Part& t = o.part(T_FABRIC, 17, 0.0024f, 0.03f); for (float d : {-1.f, 1.f}) t.cone(NECK, {0.006f * d, -0.036f, -0.086f}, {0.036f * d, -0.036f, -0.082f}, 0.0060f, 0.0150f, 0.002f, {1, 1, 0.45f}); t.box(NECK, {0, -0.036f, -0.089f}, {0.0070f, 0.0080f, 0.0060f}, 0.003f, 0.001f); t.paint = fabric({0.150f, 0.012f, 0.016f}, false);
        Part& k = o.part(T_CHROME, 9, 0.0016f, 0.02f); for (int i = 0; i < 4; i++) k.ell(CHEST, {0, 0.020f + i * 0.042f, -0.1250f - 0.0035f * i}, {0.0050f, 0.0050f, 0.0040f}, 0); k.paint = finish({0.30f, 0.24f, 0.13f}, 0.2f, 0.8f); break; }
    case TP_SUIT: {
        const Worn s = garment(o, L, f, b, T_FABRIC, 13, 0.0050f, {0.002f, 0.020f, 0.0f}, 0.3f); Part& c = o.part(T_FABRIC, 13, 0.0032f, 0.04f); collar(c, *s.p, b, 0.024f, 0.10f); beneath(*s.p, in, 0.084f); s.p->paint = fabric(c2, false); c.paint = fabric(c2, false);
        Part& t = o.part(T_FABRIC, 17, 0.0030f, 0.04f); t.cone(CHEST, {0, 0.395f, -0.1000f}, {0, 0.380f, -0.1060f}, 0.0130f, 0.0100f, 0.002f, {1, 1, 0.7f}).cone(CHEST, {0, 0.375f, -0.1050f}, {0, 0.140f, -0.1200f}, 0.0120f, 0.0260f, 0.002f, {1, 1, 0.30f}); t.paint = fabric({0.030f, 0.030f, 0.034f}, false);
        const Worn g = garment(o, L, f, b, T_FABRIC, 17, 0.0050f, {0.018f, -0.140f, wrist}, 0.40f); g.p->box(CHEST, {0, -0.10f, -0.230f}, {0.0040f, 0.22f, 0.100f}, 0.002f, 0.002f).carve(); const Part whole = *g.p; g.p->ell(NECK, {0, 0, 0.008f}, {0.0790f, 0.0600f, 0.0810f}, 0.004f).carve(); vneck(*g.p, in, 0.140f, 0.27f); g.p->paint = fabric(a, false);
        Part& r = o.part(T_FABRIC, 17, 0.0036f, 0.05f); r.s = whole.s; r.paint = fabric(a * 1.5f, false);
        r.shape = [whole, in](V q) {  // lapels: a band of the jacket's own surface along the opening, a little further out, with a notch
            const V l = in.pt(q); const float x = std::fabs(l.x), open = 0.27f * (l.y - 0.140f), wide = l.y < 0.330f ? 0.010f + 0.250f * (l.y - 0.140f) : 0.040f, notch = 0.0030f - std::fabs(l.y - 0.331f - 0.25f * (x - open - 0.02f));
            const float band = std::max({open - x, x - open - wide, 0.146f - l.y, l.y - 0.418f, l.z + 0.005f, x > open + 0.018f ? notch : -1.f}), skin = whole.full(q) - 0.0060f, k = std::max(0.004f - std::fabs(band - skin), 0.f); return std::max(band, skin) + k * k / 0.016f; };
        Part& bt = o.part(T_PLASTIC_BLACK, 6, 0.0020f, 0.03f); bt.ell(CHEST, {0.012f, 0.118f, -0.1265f}, {0.0085f, 0.0085f, 0.0040f}, 0).ell(CHEST, {0.012f, 0.020f, -0.1265f}, {0.0085f, 0.0085f, 0.0040f}, 0); bt.paint = finish({0.02f, 0.02f, 0.02f}, 0.1f, 0.6f);
        Part& p = o.part(T_PLASTIC_BLACK, 6, 0.0018f, 0.02f); for (float d : {-1.f, 1.f}) p.ell(HEAD, {0.0320f * d, 0.0480f, -0.0925f}, {0.0275f, 0.0170f, 0.0065f}, 0.001f, {0.05f, 0.34f * d, -0.06f * d}).cone(HEAD, {0.0550f * d, 0.0560f, -0.0900f}, {0.0800f * d, 0.0540f, 0.0080f}, 0.0026f, 0.0026f, 0.002f); p.cone(HEAD, {-0.010f, 0.0560f, -0.1000f}, {0.010f, 0.0560f, -0.1000f}, 0.0026f, 0.0026f, 0.002f); p.paint = finish({0.010f, 0.010f, 0.011f}, 0.1f, 0.6f); break; }
    default: {
        const Worn g = garment(o, L, f, b, T_FABRIC, 13, 0.0040f, {0.008f, 0.072f, 0.215f}, 0.75f); g.p->paint = [=](const Spot& q) { const V l = in.pt(q.p); V c = lerp(a, c2, smooth(0.0125f, 0.0070f, std::fabs(l.y - 0.290f)) * (std::fabs(l.x) < side - 0.02f ? 1.f : 0.f)); return fabric(c, false)(q); };
        Part& c = o.part(T_FABRIC, 13, 0.0034f, 0.04f); collar(c, *g.p, b, 0.026f, 0.20f); c.paint = fabric(c2, false); Part& t = o.part(T_PAPER, 9, 0.0028f, 0.03f); t.box(CHEST, {0.074f, 0.255f, -0.1180f}, {0.0260f, 0.0100f, 0.0030f}, 0.002f, 0.001f, {0.02f, -0.36f, 0}); t.paint = [=](const Spot& q) { const V l = in.pt(q.p); return std::fabs(l.y - 0.253f) < 0.0035f && std::fabs(l.x - 0.074f) < 0.016f ? V{0.03f, 0.03f, 0.05f} : V{0.55f, 0.54f, 0.50f}; }; }
    }
}
void shoes(Sculptor& o, const Look& L, const Frame_& f) {
    if (L.boots) { boots(o, 0.94f, f.shin, f.ankle, L.woman ? 0.86f : 1.f); const V c = L.shoe; o.parts[o.parts.size() - 2].paint = finish(c, 0.3f, 1.2f); return; }
    Part& u = o.part(T_FABRIC, 18, 0.0038f), &s = o.part(T_WHITE, 5, 0.0040f), &l = o.part(T_FABRIC, 26, 0.0022f); const float y = -f.ankle;
    for (int F : {FOOT_R, FOOT_L}) {
        u.ell(F, {0, y + 0.050f, 0.028f}, {0.0370f, 0.0440f, 0.0460f}, 0.03f).cone(F, {0, y + 0.080f, 0.020f}, {0, y + 0.060f, -0.010f}, 0.0380f, 0.0380f, 0.02f).cone(F, {0, y + 0.058f, -0.005f}, {0, y + 0.038f, -0.115f}, 0.0375f, 0.0310f, 0.03f).ell(F, {0, y + 0.034f, -0.142f}, {0.0420f, 0.0270f, 0.0510f}, 0.02f);
        s.box(F, {0, y + 0.0125f, -0.046f}, {0.0400f, 0.0125f, 0.1000f}, 0.009f, 0.02f).ell(F, {0, y + 0.0125f, -0.142f}, {0.0465f, 0.0135f, 0.0610f}, 0.012f).ell(F, {0, y + 0.0150f, 0.034f}, {0.0420f, 0.0160f, 0.0480f}, 0.012f);
        for (int i = 0; i < 5; i++) { const float z = -0.026f - i * 0.0165f, h = y + 0.0955f - 0.0052f * i; for (float d : {-1.f, 1.f}) l.cone(F, {0.0210f * d, h - 0.0075f, z}, {-0.0210f * d, h - 0.0075f, z - 0.0165f}, 0.0030f, 0.0030f, 0.001f).cone(F, {0.0210f * d, h - 0.0075f, z}, {0, h - 0.0005f, z - 0.0080f}, 0.0030f, 0.0030f, 0.001f); }
    }
    u.paint = finish(L.shoe, 0.10f, 0.4f, 0.05f); u.bump = [=](V q) { return 0.0016f * (cloth3(q, {0.2f, 0.4f, 0.9f}, 80, 321) - 0.5f); }; s.paint = finish({0.40f, 0.39f, 0.36f}, 0.15f, 0.4f, 0.03f); l.paint = finish({0.46f, 0.45f, 0.42f}, 0.1f, 0.3f);
}
}  // namespace

SculptMesh guestBody(int look) {
    const Look& L = LOOKS[look]; const Frame_ f = frameOf(L); mat4 b[WALKER_BONES]; restGuest(L, f, b); Sculptor o(b, WALKER_BONES);
    shoes(o, L, f); clothes(o, L, f, b); face(o, L, b); hair(o, L, b);
    Part& a = o.part(T_HUMAN, 9, 0.0026f, 0.04f), &nail = o.part(T_GLOW, 9, 0.0012f, 0.02f); const float w = L.woman ? 0.88f : 1.f; const bool bare = L.top == TP_TEE || L.top == TP_POLO;
    for (int i = 0; i < 2; i++) {
        const int A = i ? ARM_L : ARM_R, F = A + 1, H = A + 2; const float d = i ? -1.f : 1.f;
        if (bare) a.cone(A, {0, -0.12f, 0}, {0, -f.arm, 0}, 0.0440f, 0.0370f).cone(F, {0, 0, 0}, {0, -f.fore * 0.34f, 0.004f}, 0.0370f, 0.0405f, 0.03f);
        a.cone(F, {0, -f.fore * (bare ? 0.34f : 0.70f), bare ? 0.004f : 0.f}, {0, -f.fore, 0}, (bare ? 0.0405f : 0.0310f) * w, 0.0255f * w, 0.03f);
        if (!i && L.cup) hand(a, H, 1, HP_WRAP, 1, 0.92f, 0.011f); else openHand(a, nail, H, d, w * 0.99f);
    }
    a.bump = [](V q) { return 0.0010f * (fbm3(q * 60, 2, 4) - 0.5f); }; const V skin = L.skin * V{1.03f, 0.93f, 0.90f}; a.paint = [=](const Spot& q) { return tone(skin, q) * (1 + 0.50f * std::min(q.cav, 0.f)); };
    { const V c = L.woman && L.top != TP_BAR ? V{0.120f, 0.012f, 0.016f} : lerp(skin * V{1.22f, 1.02f, 0.98f}, V{0.36f, 0.25f, 0.21f}, 0.30f); nail.paint = [=](const Spot& q) { return c * lerp(0.45f, 1.f, smooth(0.35f, 0.9f, q.ao)); }; }
    if (L.cup) { Part& c = o.part(T_WHITE, 5, 0.0017f); c.cone(HAND_R, {0, -0.050f, -0.012f}, {0, 0.080f, -0.012f}, 0.0215f, 0.0330f).box(HAND_R, {0, 0.114f, 0}, {0.1f, 0.034f, 0.1f}, 0.001f, 0.002f).carve().box(HAND_R, {0, -0.094f, 0}, {0.1f, 0.036f, 0.1f}, 0.001f, 0.002f).carve().cone(HAND_R, {0, 0.040f, -0.012f}, {0, 0.110f, -0.012f}, 0.0262f, 0.0322f, 0.001f).carve(); c.paint = finish({0.330f, 0.016f, 0.018f}, 0.05f, 0.3f); }
    for (auto& p : o.parts) if (p.cell > 0.0045f) p.cell *= 1.28f;  // plain cloth needs no fine mesh, faces and patterns do
    SculptMesh m = o.build(); const mat4 head = rigidInverse(b[HEAD]); auto turn = [head](V d) { return V{head.m[0] * d.x + head.m[1] * d.y + head.m[2] * d.z, head.m[4] * d.x + head.m[5] * d.y + head.m[6] * d.z, head.m[8] * d.x + head.m[9] * d.y + head.m[10] * d.z}; };
    if (L.cut != HR_BALD) {
        const int cut = L.cut; Fur h{T_HAIR, 70000, 0.030f, 0.0007f, 0.06f}; h.segs = 3; h.curl = 0.13f; h.mess = 0.07f; h.seed = uint32_t(look) + 5;
        if (cut == HR_CROP || cut == HR_CAP) { h.perM2 = 130000; h.perM2 = 210000; h.len = 0.0125f; h.width = 0.00032f; h.lift = 0.10f; h.mess = 0.12f; h.curl = 0.12f; h.segs = 2; h.stray = 0.08f; h.rise = 0.0004f; } if (cut == HR_CURLY) { h.perM2 = 50000; h.len = 0.046f; h.lift = 0.5f; h.segs = 10; h.curl = 0; h.coil = 0.72f; h.mess = 0.2f; h.width = 0.00036f; h.tip = 1.0f; } if (cut == HR_LONG) h.len = 0.042f; if (cut == HR_TAIL) { h.perM2 = 190000; h.width = 0.00026f; h.lift = 0.018f; h.len = 0.028f; h.rise = 0.0009f; h.segs = 4; h.mess = 0.028f; h.curl = 0.060f; h.stray = 0.03f; } if (cut == HR_LONG || cut == HR_CURTAIN) { h.perM2 = 150000; h.width = 0.00034f; h.stray = 0.05f; h.segs = 4; h.curl = 0.06f; h.lift = 0.05f; h.rise = 0.0004f; h.tip = 1.15f; h.root = 0.70f; } if (cut == HR_CAP) h.keep = [=](const SkinVert& v) { const V l = head.pt(v.p); return l.y < 0.088f ? smooth(-0.003f, 0.006f, hairline(L, l)) : 0.f; }; else if (close(L)) h.keep = [=](const SkinVert& v) { const float over = hairline(L, head.pt(v.p)); return smooth(-0.005f, 0.004f, over) * (1 + 0.8f * smooth(0.022f, 0.006f, over)); };
        h.out = [=](V p, V n) { V l = head.pt(p); if (cut == HR_CURLY || (cut == HR_TAIL && l.z > 0.104f)) return n; l = V{l.x, std::max(l.y, 0.086f), l.z} - V{0, 0.086f, 0.010f}; const V egg = normalize(turn({l.x / 0.0054f, l.y / 0.0062f, l.z / 0.0086f})); return cut == HR_CROP || cut == HR_CAP ? egg : normalize(egg * 0.35f + n); };
        h.flow = [=](V p, V) { const V l = head.pt(p); V d = l - V{0, 0.215f, 0.045f}; if (cut == HR_LONG || cut == HR_CURTAIN) { const float s = l.x > 0 ? 1.f : -1.f; d = lerp(V{s, -0.25f, l.z < 0 ? -0.35f : 0.35f}, V{0.10f * s, -1, 0}, smooth(0.160f, 0.112f, l.y)); } if (cut == HR_TAIL) d = l.z > 0.108f ? V{0, -1, 0.05f} : V{0, 0.128f, 0.112f} - l; return turn(d); };
        grow(m, h);
    }
    { Fur e{T_HUMAN, 800000, 0.0075f, 0.00028f, 0.22f}; e.seed = uint32_t(look) + 31; const V skin = L.skin; e.keep = [=](const SkinVert& v) { const V l = head.pt(v.p); return l.z < -0.05f && l.y > 0.052f && l.y < 0.084f && (l.y < 0.0575f || l.y > 0.0640f) && std::fabs(l.x) > 0.008f && std::fabs(l.x) < 0.066f ? smooth(0.80f, 0.45f, (v.paint.x + v.paint.y) / (skin.x + skin.y)) : 0.f; }; e.flow = [=](V p, V) { const V l = head.pt(p); return turn({l.x > 0 ? 1.f : -1.f, 0.45f - 14 * (std::fabs(l.x) - 0.012f), 0.2f}); }; grow(m, e); }  // eyebrows grow where they are painted
    return m;
}

// ---------------------------------------------------------------- movement
void poseGuest(const GuestPose& p, mat4* o) {
    const Look& L = LOOKS[p.look]; const Frame_ f = frameOf(L); const float leg = f.thigh + f.shin, k = smooth(0, 1, p.duck), t = p.time + p.phase, beat = p.time * (124.f / 60) + (p.act <= ACT_HANDSUP ? 0.f : p.phase), dip = 0.5f - 0.5f * std::cos(2 * PI * beat), swing = std::sin(PI * beat), slow = std::sin(PI * beat * 0.5f), own = 0.85f + 0.3f * (p.phase - std::floor(p.phase)), breath = std::sin(t * 1.6f);
    V foot[2] = {{0.115f, 0, 0.01f}, {-0.115f, 0, -0.01f}}, hand[2] = {{0.25f, -0.10f, -0.05f}, {-0.25f, -0.10f, -0.05f}}, pole[2] = {{0.5f, -0.2f, 1}, {-0.5f, -0.2f, 1}}, at{0, 0, 0}, lean{0.02f, 0, 0}, nod{0, 0, 0}; float low = 0.012f, hipYaw = 0, hipRoll = 0, wrist[2] = {0.05f, 0.05f};
    auto fist = [&](int i, V h, V q) { const float d = i ? -1.f : 1.f; hand[i] = {h.x * d, h.y, h.z}; pole[i] = {q.x * d, q.y, q.z}; };
    switch (p.act) {
    case ACT_STEP: {  // two steps right, two steps left
        const float u = beat + std::floor(p.phase * 4), c = u - 4 * std::floor(u / 4); auto go = [&](float from) { return smooth(0.05f, 0.75f, clampv(c - from, 0.f, 1.f)); }; const float r = 0.34f * own * (go(0) - go(3)), l = 0.34f * own * (go(1) - go(2)); auto hop = [&](float from) { const float x = clampv((c - from - 0.05f) / 0.70f, 0.f, 1.f); return 0.055f * std::sin(PI * x); };
        foot[0] = {-0.06f + r, hop(0) + hop(3), 0}; foot[1] = {-0.28f + l, hop(1) + hop(2), 0}; at.x = (foot[0].x + foot[1].x) * 0.5f; low = 0.022f + 0.040f * dip * own; hipYaw = 0.16f * slow; lean = {0.07f + 0.04f * dip, -0.22f * slow, 0.05f * std::cos(PI * beat * 0.5f)};
        fist(0, {0.24f, 0.13f + 0.06f * swing, -0.27f - 0.05f * swing}, {0.8f, -0.8f, 0.4f}); fist(1, {0.24f, 0.13f - 0.06f * swing, -0.27f + 0.05f * swing}, {0.8f, -0.8f, 0.4f}); nod = {-0.10f * dip, 0.16f * slow, 0.05f * slow}; break; }
    case ACT_PUMP: {  // rooted to the spot, fists going like pistons
        foot[0] = {0.165f, 0, -0.05f}; foot[1] = {-0.165f, 0, 0.06f}; low = 0.040f + 0.055f * dip * own; at.x = 0.022f * swing; hipYaw = -0.12f * swing; hipRoll = 0.05f * swing; lean = {0.13f + 0.05f * dip, 0.24f * swing, 0};
        fist(0, {0.17f, 0.24f + 0.13f * swing * own, -0.30f}, {1, -0.6f, 0.3f}); fist(1, {0.17f, 0.24f - 0.13f * swing * own, -0.30f}, {1, -0.6f, 0.3f}); nod = {-0.18f * dip, -0.12f * swing, 0}; break; }
    case ACT_HANDSUP: {  // everybody in the house
        foot[0] = {0.150f, 0, 0}; foot[1] = {-0.150f, 0, 0.02f}; at.x = 0.050f * swing; low = 0.026f + 0.045f * dip * own; hipRoll = 0.07f * swing; lean = {-0.02f, 0.10f * slow, -0.09f * swing};
        fist(0, {0.27f + 0.05f * swing, 0.70f + 0.05f * dip, -0.12f}, {1, -0.2f, -0.35f}); fist(1, {0.27f - 0.05f * swing, 0.70f + 0.05f * dip, -0.12f}, {1, -0.2f, -0.35f}); nod = {0.10f - 0.06f * dip, 0.10f * slow, 0.07f * swing}; wrist[0] = wrist[1] = -0.15f; break; }
    case ACT_SWAY: {
        at.x = 0.034f * slow; low = 0.014f + 0.010f * dip; hipRoll = 0.05f * slow; foot[0] = {0.12f, 0, -0.02f}; foot[1] = {-0.12f, 0, 0.03f}; lean = {0.02f, 0.05f * slow, -0.035f * slow}; nod = {-0.05f * dip, 0.35f * std::sin(t * 0.31f), 0.03f * slow};
        fist(0, {0.17f, 0.10f + 0.006f * breath, -0.25f}, {0.7f, -1, 0.5f}); if (!L.cup) fist(0, {0.222f, -0.140f, -0.07f}, {0.2f, 0, 1}); fist(1, {0.220f, -0.145f, -0.04f + 0.015f * slow}, {0.2f, 0, 1}); break; }
    case ACT_DJ: {
        foot[0] = {0.13f, 0, 0}; foot[1] = {-0.13f, 0, 0.05f}; low = 0.018f + 0.026f * dip; lean = {0.16f, 0.12f * std::sin(t * 0.4f), 0.03f * slow}; nod = {-0.16f - 0.13f * dip, 0.22f * std::sin(t * 0.27f), 0.06f};
        fist(0, {0.115f, 0.535f, -0.045f}, {1, -0.6f, -0.5f}); const float scratch = std::sin(t * 0.7f) > 0.2f ? std::sin(t * 13) * 0.03f : 0.f; fist(1, {0.19f, 0.045f, -0.40f + scratch}, {0.9f, 0.2f, 0.5f}); wrist[1] = 0.55f; break; }
    case ACT_SERVE: {
        foot[0] = {0.11f, 0, 0.03f}; foot[1] = {-0.11f, 0, -0.03f}; at.x = 0.02f * std::sin(t * 0.6f); lean = {0.17f, 0.07f * std::sin(t * 1.9f), 0}; nod = {-0.10f + 0.16f * smooth(-0.2f, 0.4f, std::sin(t * 0.33f)), 0.42f * std::sin(t * 0.29f), 0};
        fist(0, {0.10f + 0.07f * std::cos(t * 1.9f), 0.080f, -0.36f + 0.045f * std::sin(t * 1.9f)}, {1, 0, 0.7f}); fist(1, {0.23f, 0.080f, -0.33f}, {1, 0.1f, 0.7f}); wrist[0] = wrist[1] = 0.70f; break; }
    case ACT_GUARD: {
        foot[0] = {0.165f, 0, 0}; foot[1] = {-0.165f, 0, 0}; low = 0.014f; lean = {-0.02f + 0.008f * breath, 0, 0}; nod = {0, 0.50f * std::sin(t * 0.23f) * smooth(-0.3f, 0.5f, std::sin(t * 0.11f)), 0};
        fist(0, {0.055f, -0.030f, -0.205f}, {1, -0.35f, 0.35f}); fist(1, {0.020f, -0.045f, -0.240f}, {1, -0.35f, 0.35f}); break; }
    default: at.x = 0.022f * std::sin(t * 0.4f); hipRoll = 0.03f * std::sin(t * 0.4f); lean = {0.015f + 0.01f * breath, 0.03f * std::sin(t * 0.5f), 0}; nod = {0, 0.40f * std::sin(t * 0.26f), 0.02f * std::sin(t * 0.7f)}; fist(0, {0.222f, -0.150f, -0.045f}, {0.15f, 0, 1}); fist(1, {0.222f, -0.148f, -0.030f}, {0.15f, 0, 1});
    }
    // --- down on the floor, folded over the knees
    const float tremble = 0.004f * std::sin(t * 31) * k; for (int i = 0; i < 2; i++) { const float d = i ? -1.f : 1.f; foot[i] = lerp(foot[i], V{0.135f * d, 0, i ? 0.10f : -0.10f}, k); }
    const float stand = f.ankle + leg - low, squat = 0.36f; at = lerp(at, V{0, 0, 0.13f}, k); lean = lerp(lean, V{0.86f, 0, 0}, k); nod = lerp(nod, V{-0.42f, 0, 0}, k); hipYaw *= 1 - k; hipRoll *= 1 - k; at.y = lerp(stand, squat, k) + tremble;
    V ankle[2]; mat4 sole[2]; for (int i = 0; i < 2; i++) { const float d = i ? -1.f : 1.f, pitch = -4.5f * foot[i].y - (i ? 0.62f : 0.10f) * k; sole[i] = mRotY(-0.16f * d) * mRotX(pitch); const V ball{0, -f.ankle, -0.10f}; ankle[i] = foot[i] + V{0, f.ankle, 0} + (mRotY(-0.16f * d).pt(ball) - sole[i].pt(ball)); }
    mat4 pel; for (int n = 0; n < 3; n++) { pel = T(at) * mRotY(hipYaw) * mRotZ(hipRoll) * mRotX(-0.45f * k); float drop = 0; for (int i = 0; i < 2; i++) { const V e = pel.pt({f.hipW * (i ? -1.f : 1.f), 0, 0}) - ankle[i]; const float far = leg * 0.995f; if (length(e) > far) drop = std::max(drop, e.y - std::sqrt(std::max(0.f, far * far - e.x * e.x - e.z * e.z))); } if (drop < 1e-4f) break; at.y -= drop; }
    o[PELVIS] = pel;
    for (int i = 0; i < 2; i++) { const float d = i ? -1.f : 1.f; const int H = i ? THIGH_L : THIGH_R; const V hip = pel.pt({f.hipW * d, 0, 0}); V n = ankle[i] - hip; const float l = clampv(length(n), leg * 0.30f, leg * 0.998f); n = normalize(n); const V end = hip + n * l, fore = mRotY(-0.16f * d + hipYaw * 0.5f).pt({0, 0, -1}), q = normalize(fore - n * dot(fore, n)); const float c = clampv((f.thigh * f.thigh + l * l - f.shin * f.shin) / (2 * f.thigh * l), -1.f, 1.f); const V knee = hip + n * (f.thigh * c) + q * (f.thigh * std::sqrt(1 - c * c)), x = normalize(cross(n, q)); o[H] = boneTo(hip, knee, x); o[H + 1] = boneTo(knee, end, x); o[H + 2] = T(end) * sole[i]; }
    const mat4 ch = T(pel.pt({0, f.waist, 0})) * mRotY(lean.y) * mRotX(-lean.x) * mRotZ(lean.z); o[CHEST] = ch; o[NECK] = ch * T(0, f.neckY, f.neckZ) * mRotX(-0.16f + 0.35f * nod.x + 0.35f * lean.x * (1 - k)) * mRotY(0.4f * nod.y); o[HEAD] = T(o[NECK].pt({0, f.neck, 0})) * mRotY(lean.y * 0.4f + nod.y) * mRotX(nod.x - 0.70f * k) * mRotZ(nod.z); o[JAW] = o[HEAD];
    for (int i = 0; i < 2; i++) {
        const float d = i ? -1.f : 1.f; const int A = i ? ARM_L : ARM_R; const V s = ch.pt({f.shoulderW * d, f.shoulderY, 0}), over = o[HEAD].pt({0.062f * d, 0.150f, 0.060f}), to = lerp(ch.pt(hand[i]), over, k), side = ch.dir(lerp(pole[i], V{d * 0.75f, 0.1f, -0.75f}, k)); V x = to - s; const float far = (f.arm + f.fore) * 0.995f; const V end = length(x) > far ? s + normalize(x) * far : to;
        reach(s, end, side, f.arm, f.fore, o[A], o[A + 1]); o[A + 2] = o[A + 1] * T(0, -f.fore, 0) * mRotX(lerp(wrist[i], 0.35f, k)); if (!i && L.cup) o[A + 2] = o[A + 2] * cupGrip();
    }
    const mat4 base = p.base * mScale({L.size, L.size, L.size}); for (int i = 0; i < WALKER_BONES; i++) o[i] = base * o[i];
}
void drawGuest(Frame& f, const GuestPose& p, int lod) {
    Actor a; a.mesh = B_GUEST + p.look; a.lod = lod; for (int i = 0; i < 6; i++) a.amb[i] = f.solid.amb[i]; a.oct = f.solid.oct;
    mat4 b[WALKER_BONES]; poseGuest(p, b); const SculptMesh& s = bodies()[size_t(a.mesh)]; for (int i = 0; i < WALKER_BONES; i++) a.bone[i] = b[i] * s.inv[i]; f.actors.push_back(a);
}
