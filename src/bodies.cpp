#include "bodies.inl"

// ---------------------------------------------------------------- skeletons
const vec3 WRIST[3] = {{0.011f, -0.010f, 0.082f}, {0.011f, -0.006f, 0.080f}, {-0.062f, -0.052f, 0.034f}};
mat4 foreFrame(V w, V e, V up) { V z = normalize(e - w), x = normalize(cross(up, z)), y = cross(z, x); mat4 m; for (int i = 0; i < 3; i++) { m.m[i] = x[i]; m.m[4 + i] = y[i]; m.m[8 + i] = z[i]; m.m[12 + i] = w[i]; } return m; }

const Frame_ GRUNT{0.445f, 0.430f, 0.086f, 0.092f, 0.085f, 0.178f, 0.405f, 0.455f, 0.005f, 0.085f, 0.290f, 0.265f, 0.14f, 1.05f, {0.085f, -0.075f, -0.275f}, {0.075f, -0.225f, -0.265f}, {0, 0.050f, -0.235f}};
const Frame_ BRUTE{0.470f, 0.440f, 0.098f, 0.128f, 0.110f, 0.262f, 0.475f, 0.500f, -0.045f, 0.075f, 0.335f, 0.300f, 0.17f, 1.38f, {0.120f, -0.120f, -0.350f}, {0.100f, -0.330f, -0.340f}, {0, 0.028f, -0.330f}};
const Frame_ BOSS{0.98f, 0.94f, 0.21f, 0.27f, 0.24f, 0.62f, 1.10f, 1.16f, -0.12f, 0.20f, 0.70f, 0.62f, 0.20f, 2.4f, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}};

namespace {
// The stance every body is modelled in: knees and elbows slightly bent, the gun up. Skin is weighted in this pose, so it must not change.
mat4 restWalker(const Frame_& f, const EnemyPose& p, mat4* o) {
    const bool boss = f.aimAt.z == 0; mat4 pel = T(0, f.thigh + f.shin + f.ankle, 0); float low = 9;
    for (int i = 0; i < 2; i++) { const float d = i ? -1.f : 1.f; const int H = i ? THIGH_L : THIGH_R; o[H] = pel * T(f.hipW * d, 0, 0) * mRotY(-0.16f * d) * mRotZ(0.045f * d) * mRotX(0.24f); o[H + 1] = o[H] * T(0, -f.thigh, 0) * mRotX(-0.40f); o[H + 2] = o[H + 1] * T(0, -f.shin, 0) * mRotX(0.16f * 0.92f); low = std::min(low, o[H + 2].pt({0, -f.ankle, 0}).y); }
    const mat4 fix = T(0, -low, 0); pel = fix * pel; for (int i = THIGH_R; i <= FOOT_L; i++) o[i] = fix * o[i]; o[PELVIS] = pel;
    const mat4 ch = pel * T(0, f.waist, 0) * mRotX(-f.lean) * mRotY(boss ? 0 : -0.24f); o[CHEST] = ch; o[NECK] = ch * T(0, f.neckY, f.neckZ) * mRotX(-0.24f); o[HEAD] = o[NECK] * T(0, f.neck, 0) * mRotX(f.lean + 0.24f) * mRotY(boss ? 0 : 0.22f); o[JAW] = o[HEAD] * mRotX(-0.04f - 0.315f * p.attack);
    if (boss) { for (int i = 0; i < 2; i++) { const float d = i ? -1.f : 1.f; const int A = i ? ARM_L : ARM_R; o[A] = ch * T(f.shoulderW * d, f.shoulderY, 0) * mRotZ(0.20f * d) * mRotX(0.30f + f.lean); o[A + 1] = o[A] * T(0, -f.arm, 0) * mRotX(1.15f); o[A + 2] = o[A + 1] * T(0, -f.fore, 0); } for (int i = 0; i < WALKER_BONES; i++) o[i] = p.base * o[i]; return p.base; }
    const V sh[2] = {ch.pt({f.shoulderW, f.shoulderY, 0}), ch.pt({-f.shoulderW, f.shoulderY, 0})}; const float up = smooth(0.0f, 0.4f, p.attack); const mat4 gun = T((sh[0] + sh[1]) * 0.5f + lerp(f.readyAt, f.aimAt, up)) * mRotY(lerp(0.42f, 0.0f, up)) * mRotX(lerp(-0.42f, 0.0f, up) + 0.05f * p.attack);
    for (int i = 0; i < 2; i++) { const float d = i ? -1.f : 1.f; const int A = i ? ARM_L : ARM_R; const mat4 h = i ? gun * T(f.gripL) : gun; V w = (i ? WRIST[HP_CUP] : WRIST[HP_TRIGGER]) * f.hand; const V t = h.pt(w); reach(sh[i], t, V{d * 0.75f, -1.f, 0.35f}, f.arm, f.fore, o[A], o[A + 1]); o[A + 2] = T(o[A + 1].pt({0, -f.fore, 0}) - t) * h; }
    for (int i = 0; i < WALKER_BONES; i++) o[i] = p.base * o[i];
    return p.base * gun;
}
mat4 turn(V r) { const float a = length(r); if (a < 1e-5f) return {}; const V n = r / a; const float c = std::cos(a), s = std::sin(a), t = 1 - c; mat4 m; m.m[0] = t * n.x * n.x + c; m.m[1] = t * n.x * n.y + s * n.z; m.m[2] = t * n.x * n.z - s * n.y; m.m[4] = t * n.x * n.y - s * n.z; m.m[5] = t * n.y * n.y + c; m.m[6] = t * n.y * n.z + s * n.x; m.m[8] = t * n.x * n.z + s * n.y; m.m[9] = t * n.y * n.z - s * n.x; m.m[10] = t * n.z * n.z + c; return m; }
}  // namespace

mat4 poseWalker(const Frame_& f, const EnemyPose& p, mat4* o) {
    if (!p.gait) return restWalker(f, p, o);
    const Gait& g = *p.gait; const bool boss = f.aimAt.z == 0; const float leg = f.thigh + f.shin, k = leg / 0.875f, t = p.time, w = g.walk, run = g.run * w, fw = g.fw, ph = g.phase * 2 * PI, mid = ph - PI * g.duty, up = smooth(0, 1, g.raise) * (boss ? 1 : 1 - 0.62f * smooth(0.15f, 0.9f, g.hurt));
    const mat4& B = p.base; const float s2 = B.m[0] * B.m[0] + B.m[1] * B.m[1] + B.m[2] * B.m[2], yaw = std::atan2(-B.m[2], B.m[0]); auto in = [&](V q) { q = q - V{B.m[12], B.m[13], B.m[14]}; return V{(q.x * B.m[0] + q.y * B.m[1] + q.z * B.m[2]) / s2, (q.x * B.m[4] + q.y * B.m[5] + q.z * B.m[6]) / s2, (q.x * B.m[8] + q.y * B.m[9] + q.z * B.m[10]) / s2}; };
    // --- pelvis: carried over the standing leg, low where the foot takes the weight of a run, high in the middle of a stroll
    const float shift = std::sin(t * 0.43f) * (1 - w) * (1 - 0.6f * up), breath = std::sin(t * lerp(1.7f, 3.1f, up)), heavy = boss ? 1.5f : f.lean > 0.16f ? 1.3f : 1.f;
    V at{k * (0.024f * std::cos(mid) * w * (1 - 0.4f * run) * heavy + 0.030f * shift), f.ankle + leg * lerp(lerp(0.978f, boss ? 0.945f : lerp(0.892f, 0.940f, w), up), 0.925f, run) + k * w * heavy * (0.013f * (1 - run) - 0.036f * run) * std::cos(2 * mid) + (g.y - B.m[13]) / std::sqrt(s2) + 0.002f * k * breath - g.dip, k * 0.02f * up * (1 - w)};
    const mat4 hips = turn(g.sway * 0.35f) * mRotY(g.hipYaw * 0.70f + 0.15f * std::cos(ph) * w * fw - (boss ? 0 : 0.16f * up * (1 - w))) * mRotZ((0.060f * std::cos(mid) * w * heavy + 0.045f * shift) + g.lean.z * 0.4f) * mRotX(-0.07f * run * std::max(0.f, fw));
    mat4 pel; V foot[2]; mat4 sole[2];
    auto ankle = [&](int i, float pitch) { const Foot& q = g.foot[i]; const float d = pitch < 0 ? -f.ankle * 1.55f : f.ankle * 0.65f; const mat4 r = mRotY(q.yaw - yaw) * mRotX(pitch); const V under = in(q.at) + mRotY(q.yaw - yaw).pt({0, 0, d}); sole[i] = r; return under - r.pt({0, -f.ankle, d}); };
    for (int pass = 0; pass < 3; pass++) {
        pel = T(at) * hips; float drop = 0;
        for (int i = 0; i < 2; i++) {  // a leg that is too short first lifts its heel, then pulls the hips down
            const V hip = pel.pt({f.hipW * (i ? -1.f : 1.f), 0, 0}); float pitch = g.foot[i].pitch; foot[i] = ankle(i, pitch); const float far = leg * 0.996f;
            for (int n = 0; n < 10 && length(hip - foot[i]) > far && pitch > -0.95f; n++) { pitch -= 0.10f; foot[i] = ankle(i, pitch); }
            const V e = hip - foot[i]; if (length(e) > far && g.foot[i].u >= 1) drop = std::max(drop, e.y - std::sqrt(std::max(0.f, far * far - e.x * e.x - e.z * e.z)));
        }
        if (drop < 0.002f || pass == 2) break;
        at.y -= std::min(drop, 0.010f * k);
    }
    o[PELVIS] = pel;
    for (int i = 0; i < 2; i++) {
        const float d = i ? -1.f : 1.f, turned = g.foot[i].yaw - yaw, a = turned - 2 * PI * std::round(turned / (2 * PI)); const int H = i ? THIGH_L : THIGH_R; const V hip = pel.pt({f.hipW * d, 0, 0}), pole = mRotY(lerp(a, g.hipYaw, 0.35f) - 0.10f * d).pt({0, 0, -1}); V n = foot[i] - hip; const float l = length(n), L = clampv(l, leg * 0.42f, leg * 0.998f); n = n / std::max(l, 1e-4f); const V end = hip + n * L;
        const float c = clampv((f.thigh * f.thigh + L * L - f.shin * f.shin) / (2 * f.thigh * L), -1.f, 1.f); const V b = normalize(pole - n * dot(pole, n)), knee = hip + n * (f.thigh * c) + b * (f.thigh * std::sqrt(1 - c * c)), x = normalize(cross(n, b)); o[H] = boneTo(hip, knee, x); o[H + 1] = boneTo(knee, end, x); o[H + 2] = T(end) * sole[i];
    }
    // --- trunk: leans into the run, turns against the hips, takes the recoil
    const float bend = f.lean * lerp(0.75f, boss ? 1.05f : 1.45f, up) + 0.27f * run * std::max(0.f, fw) - 0.10f * run * std::max(0.f, -fw) + g.lean.x + 0.12f * g.hurt, look = p.aim * up;
    const mat4 trunk = turn(g.sway) * mRotY((boss ? 0 : lerp(-0.10f, -0.30f, up)) + g.hipYaw * 0.18f - (0.13f - 0.05f * up) * std::cos(ph) * w * fw - 0.05f * g.kick) * mRotX(-bend + 0.38f * look + 0.055f * g.kick + 0.010f * breath) * mRotZ(-0.030f * std::cos(mid) * w - 0.030f * shift + g.lean.z);
    const mat4 ch = T(pel.pt({0, f.waist, 0})) * trunk; o[CHEST] = ch; o[NECK] = ch * T(0, f.neckY + 0.003f * k * breath, f.neckZ) * mRotX(-0.24f + 0.55f * (bend - f.lean) + 0.20f * look);
    // --- head: kept level and on the target, a little behind when the body is knocked about
    const float idle = (1 - up) * (1 - w), glance = (0.40f * std::sin(t * 0.37f) * smooth(-0.2f, 0.5f, std::sin(t * 0.21f)) + 0.10f * std::sin(t * 0.83f)) * idle + 0.03f * std::sin(t * 0.8f) * up; const V hp = o[NECK].pt({0, f.neck, 0});
    o[HEAD] = T(hp) * turn(g.sway * 0.55f - g.swayV * 0.022f) * mRotY(glance + g.hipYaw * 0.25f * (1 - up)) * mRotX(0.75f * look - 0.05f * idle - 0.28f * g.hurt - 0.03f * g.kick - 0.04f * run) * mRotZ(0.05f * std::sin(t * 0.53f) * idle - g.lean.z * 0.5f); o[JAW] = o[HEAD] * mRotX(-0.04f - 0.45f * std::max(p.attack * 0.7f, g.hurt) - 0.05f * run - 0.012f * breath);
    const V sh[2] = {ch.pt({f.shoulderW, f.shoulderY + 0.005f * k * breath, 0}), ch.pt({-f.shoulderW, f.shoulderY + 0.005f * k * breath, 0})}; mat4 gun = T(0, 0, 0);
    if (boss) {  // both forearms are guns
        for (int i = 0; i < 2; i++) { const float d = i ? -1.f : 1.f; const int A = i ? ARM_L : ARM_R; const float a = 0.30f + 0.9f * look + 0.10f * std::cos(ph) * w * d + 0.02f * breath, b = 1.15f - 0.05f * p.attack + 0.10f * g.kick; o[A] = ch * T(f.shoulderW * d, f.shoulderY, 0.05f * g.kick) * mRotZ(0.20f * d) * mRotX(a + bend); o[A + 1] = o[A] * T(0, -f.arm, 0) * mRotX(b); o[A + 2] = o[A + 1] * T(0, -f.fore, 0); }
    } else {
        const V high = mRotX(0.85f * p.aim).pt(f.aimAt), low = f.readyAt + V{0.012f * std::cos(ph) * w, 0.014f * std::cos(2 * mid) * w, 0}; const V hold = lerp(low, high, up) + V{0, 0.003f * breath + 0.012f * g.kick, 0.045f * g.kick};
        gun = T((sh[0] + sh[1]) * 0.5f + hold) * turn(g.sway * 0.85f) * mRotY(lerp(0.46f + 0.07f * std::cos(ph) * w, 0.006f * std::sin(t * 1.3f), up)) * mRotX(lerp(-0.46f, 0.0f, up) + look + (f.hand > 1.2f ? 0.20f : 0.10f) * g.kick + 0.004f * breath);
        for (int i = 0; i < 2; i++) { const float d = i ? -1.f : 1.f; const int A = i ? ARM_L : ARM_R; const mat4 h = i ? gun * T(f.gripL) : gun; const V wr = (i ? WRIST[HP_CUP] : WRIST[HP_TRIGGER]) * f.hand, e = h.pt(wr); reach(sh[i], e, V{d * 0.75f, -1.f, 0.35f}, f.arm, f.fore, o[A], o[A + 1]); o[A + 2] = T(o[A + 1].pt({0, -f.fore, 0}) - e) * h; }
    }
    for (int i = 0; i < WALKER_BONES; i++) o[i] = B * o[i];
    return B * gun;
}
mat4 mirrorX(const mat4& m) { mat4 r = m; for (int i : {1, 2, 4, 8, 12}) r.m[i] = -r.m[i]; return r; }

void poseWatcher(const EnemyPose& p, mat4* o) {
    const float down = sat(p.dead); const V drift = p.gait && down <= 0 ? p.gait->vel : V{};  // it banks into its way and its tendrils trail behind
    mat4 b = T(0, 0.55f + 0.04f * std::sin(p.time * 1.6f) * (1 - down), 0) * (p.gait ? turn(p.gait->sway * 1.6f) : mat4{}) * mRotX(p.aim * 0.8f - p.pain * 0.4f + drift.z * 0.045f + (p.gait ? 0.16f * p.gait->kick - 1.6f * p.gait->lean.x : 0)) * mRotZ(0.07f * std::sin(p.time * 1.1f) - drift.x * 0.07f + (p.gait ? 1.5f * p.gait->lean.z : 0)); o[0] = b;
    float blink = std::max(0.f, 1 - std::fabs(std::fmod(p.time, 3.7f) - 0.1f) * 12), open = lerp(0.10f, -0.22f, std::max(blink, down)) + 0.16f * p.attack; mat4 h = b * T(0, 0.004f, -0.060f); o[1] = h * mRotX(open); o[2] = h * mRotX(-open);
    for (int i = 0; i < 3; i++) { mat4 k = b * T(-0.10f + i * 0.10f, -0.225f + 0.02f * (i == 1), 0.02f + 0.07f * (i == 1)); for (int j = 0; j < 4; j++) { k = k * mRotX(0.16f * std::sin(p.time * 1.7f + i * 2.1f + j * 0.8f) * (1 - down) + drift.z * 0.050f * (1 + 0.3f * j) + (j == 0 ? 1.15f - 0.4f * i : 0.12f) * down) * mRotZ(0.12f * std::cos(p.time * 1.3f + i * 1.7f + j * 0.7f) * (1 - down) - drift.x * 0.055f * (1 + 0.3f * j) + (0.35f - 0.3f * i) * down); o[3 + i * 4 + j] = k; k = k * T(0, -0.130f, 0); } }
    for (int i = 0; i < WATCHER_BONES; i++) o[i] = p.base * o[i];
}
namespace {
// A frame that hinges round z, the way the spider's legs were modelled: y along the bone, x away from the body.
mat4 legTo(V a, V b, V z) { V y = normalize(a - b), x = normalize(cross(y, z)); z = cross(x, y); mat4 m; for (int i = 0; i < 3; i++) { m.m[i] = x[i]; m.m[4 + i] = y[i]; m.m[8 + i] = z[i]; m.m[12 + i] = a[i]; } return m; }
}  // namespace
void poseCrawler(const EnemyPose& p, mat4* o) {
    const Gait* g = p.dead > 0 ? nullptr : p.gait; const float down = sat(p.dead), w = g ? g->walk : 0, ph = g ? g->phase * 2 * PI : 0;
    mat4 b = T(0, 0.22f + 0.014f * std::cos(2 * ph) * w + (g ? g->y - p.base.m[13] + 0.004f * std::sin(p.time * 2.3f) - 0.045f * p.attack * (1 - w) : 0), 0) * (g ? turn(g->sway) * mRotZ(0.05f * std::sin(ph) * w) * mRotY(0.06f * std::cos(ph) * w) : mat4{}) * mRotX(0.10f + 0.30f * p.attack + (g ? 0.6f * g->lean.x : 0)); o[0] = b; o[1] = b * T(0, 0.02f, 0.14f) * mRotX(-0.20f + 0.04f * std::sin(p.time * 3) - (g ? 0.5f * g->lean.x : 0)) * mRotY(g ? -0.10f * std::cos(ph) * w : 0); const float bite = 0.10f + 0.35f * p.attack * std::fabs(std::sin(p.time * 9)) + 0.05f * std::max(0.f, std::sin(p.time * 5.3f));
    for (int i = 0; i < 2; i++) { float d = i ? -1.f : 1.f; o[2 + i] = b * T(0.024f * d, 0.0f, -0.205f) * mRotX(bite) * mRotZ(0.12f * d + bite * d * 0.5f); }
    const mat4& B = p.base; const float s2 = B.m[0] * B.m[0] + B.m[1] * B.m[1] + B.m[2] * B.m[2]; auto in = [&](V q) { q = q - V{B.m[12], B.m[13], B.m[14]}; return V{(q.x * B.m[0] + q.y * B.m[1] + q.z * B.m[2]) / s2, (q.x * B.m[4] + q.y * B.m[5] + q.z * B.m[6]) / s2, (q.x * B.m[8] + q.y * B.m[9] + q.z * B.m[10]) / s2}; };
    for (int i = 0; i < 4; i++) for (int k = 0; k < 2; k++) {
        const float d = k ? -1.f : 1.f; const int U = 4 + (i * 2 + k) * 2; const V hip{0.100f * d, 0.0f, -0.112f + i * 0.072f};
        if (g) {  // the foot is where it stands; the knee stands high above the line to it
            const V a = b.pt(hip), t = in(g->foot[i * 2 + k].at) + V{0, 0.012f, 0}; V n = t - a; const float l = length(n), L = clampv(l, 0.20f, 0.738f); n = n / std::max(l, 1e-4f); const V r = normalize(V{n.x, 0, n.z}), up = normalize(V{0, 1, 0} - n * n.y); const float c = clampv((0.300f * 0.300f + L * L - 0.445f * 0.445f) / (2 * 0.300f * L), -1.f, 1.f);
            const V knee = a + n * (0.300f * c) + up * (0.300f * std::sqrt(1 - c * c)), z = cross(r, V{0, 1, 0}) * d; o[U] = legTo(a, knee, z); o[U + 1] = legTo(knee, a + n * L, z); continue;
        }
        const float curl = 0.9f * down, fan[4] = {0.95f, 0.32f, -0.30f, -0.92f}, jerk = down > 0 ? 0.10f * std::sin(p.time * 0 + i * 2.1f + k * 1.3f) : 0; const mat4 q = b * T(hip) * mRotY((fan[i] + jerk) * d) * mRotZ(d * (PI / 2 + 0.62f - curl * 0.8f + jerk)); o[U] = q; o[U + 1] = q * T(0, -0.300f, 0) * mRotZ(-d * (1.62f + curl + jerk)); }
    for (int i = 0; i < CRAWLER_BONES; i++) o[i] = p.base * o[i];
}
