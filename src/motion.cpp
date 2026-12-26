// How bodies carry themselves. Standing feet are locked to the ground and only move by stepping, so nothing slides.
// The dead are points tied together by the lengths of their bones: they fall the way they were hit and come to rest on whatever is there.
#include "motion.h"
#include "bodies.inl"

// ================================================================ feet
namespace {
struct Walk {
    int n; float top, slow, fast, dutySlow, dutyFast, lift, step, slack;  // feet, top speed, metres per cycle at a stroll and at top speed, part of a cycle on the ground, step height, seconds for a lone step, how far a standing foot may be left behind
};
const Walk WALKS[E_TYPES] = {{2, 3.9f, 1.10f, 2.05f, 0.60f, 0.39f, 0.13f, 0.26f, 0.13f}, {2, 3.0f, 1.05f, 1.80f, 0.62f, 0.44f, 0.12f, 0.32f, 0.15f}, {}, {8, 6.4f, 0.42f, 0.95f, 0.60f, 0.50f, 0.07f, 0.12f, 0.10f}, {2, 2.9f, 2.2f, 3.4f, 0.63f, 0.56f, 0.36f, 0.62f, 0.34f}};
float offsetOf(const Walk& W, int i) { return W.n == 2 ? i * 0.5f : ((i >> 1) + i) % 2 * 0.5f + (i >> 1) * 0.06f; }  // spiders walk on alternating fours
// Where a foot stands when nothing is going on, in the body's own frame.
V homeOf(EnemyType t, int i, float run, float fight = 0) {  // fight: standing with the gun up, feet wide apart and one ahead of the other
    if (t == E_CRAWLER) { const float fan[4] = {0.95f, 0.32f, -0.30f, -0.92f}, d = i & 1 ? -1.f : 1.f; const int k = i >> 1; return {d * (0.10f + 0.455f * std::cos(fan[k])), 0, -0.112f + k * 0.072f - 0.455f * std::sin(fan[k])}; }
    const Frame_& f = t == E_GRUNT ? GRUNT : t == E_BRUTE ? BRUTE : BOSS; const float d = i ? -1.f : 1.f, leg = f.thigh + f.shin; if (t == E_BOSS) fight = 0; return {d * f.hipW * lerp(lerp(1.32f, 1.66f, fight), 0.72f, run), 0, d * leg * lerp(0.15f, 0.265f, fight) * (1 - run)};  // left foot forward, the way a shooter stands
}
float ease(float u) { return u * u * (3 - 2 * u); }
}  // namespace

unsigned gaitTick(const World& w, Gait& g, EnemyType type, vec3 pos, float yaw, vec3 vel, float scale, bool ground, float dt) {
    const Walk& W = WALKS[type]; if (dt <= 0) return 0; g.swayV += (g.sway * -190.f - g.swayV * 15.f) * dt; g.sway += g.swayV * dt; g.kick *= std::exp(-dt * 13);
    const float cy = std::cos(yaw), sy = std::sin(yaw); auto out = [&](V v) { return V{v.x * cy + v.z * sy, v.y, -v.x * sy + v.z * cy}; }; auto in = [&](V v) { return V{v.x * cy - v.z * sy, v.y, v.x * sy + v.z * cy}; };
    auto floorAt = [&](V p) { RayHit h; if (!w.raycast({p.x, pos.y + 0.55f * scale, p.z}, {0, -1, 0}, 1.15f * scale, h)) return pos.y; return pos.y + 0.55f * scale - h.t; };
    const float rise = vel.y / scale; vel.y = 0; V v = in(vel) / scale; const float sp = length(v), k = 1 - std::exp(-dt * 11);
    if (!g.ready) { g.ready = true; g.y = pos.y; g.vel = v; for (int i = 0; i < W.n; i++) { Foot& f = g.foot[i]; f = {}; f.at = pos + out(homeOf(type, i, 0) * scale); f.at.y = floorAt(f.at); f.yaw = yaw; } }
    // --- the body
    V was = g.vel; g.vel = lerp(g.vel, v, k); V acc = (g.vel - was) / dt; g.lean = lerp(g.lean, V{clampv(-acc.z * 0.014f, -0.22f, 0.22f), 0, clampv(-acc.x * 0.012f, -0.18f, 0.18f)}, 1 - std::exp(-dt * 7));
    if (!W.n) { g.vel.y = lerp(g.vel.y, rise, k); return 0; }  // it floats
    g.moving = sp > (g.moving ? 0.22f : 0.40f); g.walk = lerp(g.walk, g.moving ? sat(sp / 0.8f) : 0, 1 - std::exp(-dt * 8)); g.run = lerp(g.run, sat(sp / W.top), k); g.y = ground ? lerp(g.y, pos.y, 1 - std::exp(-dt * 13)) : pos.y; g.y = clampv(g.y, pos.y - 0.4f * scale, pos.y + 0.4f * scale);
    float to = 0, fw = 1; if (g.moving) { to = std::atan2(-g.vel.x, -g.vel.z); fw = std::cos(to); if (std::fabs(to) > 1.75f) to = wrapAngle(to + PI); to = clampv(to, -0.85f, 0.85f); } g.hipYaw = lerp(g.hipYaw, W.n == 2 ? to : 0, 1 - std::exp(-dt * 9)); g.fw = lerp(g.fw, fw, 1 - std::exp(-dt * 9));
    // --- the feet
    const float cycle = lerp(W.slow, W.fast, sat(sp / W.top)); g.duty = lerp(W.dutySlow, W.dutyFast, g.run); const float period = cycle / std::max(sp, 0.2f), stand = g.duty * period, swing = (1 - g.duty) * period; if (g.moving) g.phase = std::fmod(g.phase + dt / period, 1.f);
    const float leg = type == E_CRAWLER ? 0 : [&] { const Frame_& f = type == E_GRUNT ? GRUNT : type == E_BRUTE ? BRUTE : BOSS; return f.thigh + f.shin; }(), limit = W.n == 2 ? leg * 0.56f : cycle * 0.62f; float dip = 0;
    unsigned landed = 0; int busy = 0; for (int i = 0; i < W.n; i++) busy += g.foot[i].u < 1;
    for (int i = 0; i < W.n; i++) {
        Foot& f = g.foot[i]; const float ph = std::fmod(g.phase + offsetOf(W, i), 1.f), fight = type == E_BOSS ? 0 : g.raise * (1 - g.walk); V home = pos + out(homeOf(type, i, g.run * g.walk, fight) * scale); const float splay = W.n == 2 ? (i ? 0.17f : lerp(-0.17f, -0.58f, fight)) * (1 - 0.7f * g.run) : 0, face = yaw + g.hipYaw + splay; float pitch = 0;
        if (!ground) { f.u = 1; f.at = lerp(f.at, home + V{0, W.n == 2 ? -0.02f : 0.05f, 0}, 1 - std::exp(-dt * 16)); f.yaw = face; f.pitch = lerp(f.pitch, -0.5f, k); continue; }
        if (f.u >= 1) {
            V off = f.at - home; off.y = 0; const float left = length(off) / scale, turned = std::fabs(wrapAngle(f.yaw - face)); bool go;
            if (g.moving) go = (ph >= g.duty && ph < g.duty + 0.6f * (1 - g.duty)) || left > limit; else go = (left > lerp(W.slack, 0.075f, fight) || turned > 0.42f) && busy < (W.n == 2 ? 1 : 4) && (W.n == 2 || g.foot[i ^ 1].u >= 1); go = go || left > limit;
            if (left > 1.6f * std::max(1.f, W.top * 0.4f)) { f.at = home; f.yaw = face; go = false; }  // moved by something other than legs
            if (go) { f.from = f.at; f.yawFrom = f.yaw; f.u = 0; busy++; }
        }
        if (f.u < 1) {
            if (g.moving && ph >= g.duty) f.u = std::max(f.u + dt * 0.2f, (ph - g.duty) / (1 - g.duty)); else f.u += dt / std::min(W.step, g.moving ? swing : W.step); f.u = std::min(f.u, 1.f);
            V land = home; if (g.moving) land = home + vel * ((1 - f.u) * swing + stand * 0.47f); land.y = floorAt(land); const float e = ease(f.u); f.at = lerp(f.from, land, e); f.at.y = lerp(f.from.y, land.y, smooth(0, 0.55f, f.u)) + W.lift * scale * (g.moving ? lerp(0.65f, 1.15f, g.run) : 0.55f) * std::sin(PI * std::pow(f.u, 0.85f)); f.yaw = f.yawFrom + wrapAngle(face - f.yawFrom) * e;
            const float fwd = std::max(0.f, g.fw) * lerp(0.6f, 1.f, g.run); pitch = g.moving ? fwd * (f.u < 0.3f ? lerp(-0.70f, -1.0f, f.u / 0.3f) : lerp(-1.0f, 0.34f, smooth(0.3f, 0.92f, f.u))) - (1 - fwd) * 0.25f * std::sin(PI * f.u) : -0.30f * std::sin(PI * f.u);
            if (f.u >= 1) { landed |= 1u << i; busy--; f.at = land; }
        } else {
            f.at.y = lerp(f.at.y, floorAt(f.at), 1 - std::exp(-dt * 30)); if (g.moving) { const float s = ph / g.duty, fwd = std::max(0.f, g.fw); pitch = s < 1 ? fwd * (0.34f * (1 - smooth(0, 0.16f, s)) - 0.70f * smooth(0.58f, 1.0f, s)) : -0.70f * fwd; }
        }
        f.pitch = lerp(f.pitch, pitch, 1 - std::exp(-dt * 38));
        if (W.n == 2 && f.u >= 1) { V off = f.at - home; off.y = 0; const float far = std::max(0.f, length(off) / scale - 0.13f * leg); dip = std::max(dip, leg * lerp(0.965f, 0.925f, g.run) - std::sqrt(std::max(0.f, leg * leg * 0.985f - far * far))); }
    }
    g.dip = lerp(g.dip, clampv(dip, 0.f, 0.17f * leg), 1 - std::exp(-dt * 14));
    return landed;
}
void gaitHit(Gait& g, vec3 arm, vec3 push) { V t = cross(arm, push); float l = length(t); if (l > 9) t = t * (9 / l); g.swayV += t; l = length(g.swayV); if (l > 12) g.swayV *= 12 / l; }

// ================================================================ falling
namespace {
struct Tie { int a, b; float lo, hi; };
struct Doll { std::vector<Tie> ties; float r[RAG_N]; float fore; V front, back, head, nose, toe; V stock, muzzle, mag; mat4 handOnFore[2]; float legs, arms; };
const Frame_& frameOf(EnemyType t) { return t == E_GRUNT ? GRUNT : t == E_BRUTE ? BRUTE : BOSS; }
Doll makeDoll(EnemyType t) {
    const Frame_& f = frameOf(t); Doll d; const bool boss = t == E_BOSS, brute = t == E_BRUTE; d.fore = boss ? 1.52f : f.fore; d.legs = f.thigh + f.shin; d.arms = f.arm + d.fore;
    d.front = boss ? V{0, 0.45f, -0.30f} : brute ? V{0, 0.14f, -0.165f} : V{0, 0.20f, -0.105f}; d.back = boss ? V{0, 0.80f, 0.50f} : brute ? V{0, 0.33f, 0.115f} : V{0, 0.24f, 0.115f};
    d.head = boss ? V{0, 0.12f, 0.02f} : brute ? V{0, 0.045f, -0.02f} : V{0, 0.038f, 0.015f}; d.nose = boss ? V{0, 0.02f, -0.50f} : brute ? V{0, -0.03f, -0.27f} : V{0, 0.020f, -0.170f}; d.toe = V{0, -f.ankle * 0.66f, -f.ankle * (boss ? 1.7f : 2.0f)};
    const float gs = brute ? 1.12f : 1; d.stock = (brute ? V{0, -0.02f, 0.34f} : V{0, 0.04f, 0.29f}) * gs; d.muzzle = (brute ? V{0, 0.08f, -0.60f} : V{0, 0.068f, -0.475f}) * gs; d.mag = (brute ? V{0, -0.072f, 0.02f} : V{0, -0.062f, -0.09f}) * gs;
    // the straight body, from which all the lengths are measured
    V p[RAG_N]; const V ch{0, f.waist, 0}, hd = ch + V{0, f.neckY + f.neck, f.neckZ}; for (int i = 0; i < 2; i++) { const float s = i ? -1.f : 1.f; p[R_HIP_R + i] = {s * f.hipW, 0, 0}; p[R_SHO_R + i] = ch + V{s * f.shoulderW, f.shoulderY, 0}; p[R_ELB_R + i] = p[R_SHO_R + i] - V{0, f.arm, 0}; p[R_HAND_R + i] = p[R_ELB_R + i] - V{0, d.fore, 0}; p[R_KNEE_R + i] = p[R_HIP_R + i] - V{0, f.thigh, 0}; p[R_ANK_R + i] = p[R_KNEE_R + i] - V{0, f.shin, 0}; p[R_TOE_R + i] = p[R_ANK_R + i] + d.toe; }
    p[R_WAIST] = ch; p[R_FRONT] = ch + d.front; p[R_BACK] = ch + d.back; p[R_HEAD] = hd + d.head; p[R_NOSE] = hd + d.nose; p[R_STOCK] = d.stock; p[R_MUZZLE] = d.muzzle; p[R_MAG] = d.mag;
    auto tie = [&](int a, int b, float lo, float hi) { const float l = length(p[a] - p[b]); d.ties.push_back({a, b, l * lo, l * hi}); }; auto apart = [&](int a, int b, float lo) { d.ties.push_back({a, b, lo, 1e9f}); };
    const int chest[5] = {R_SHO_R, R_SHO_L, R_WAIST, R_FRONT, R_BACK}; for (int i = 0; i < 5; i++) for (int j = 0; j < i; j++) tie(chest[i], chest[j], 1, 1);
    tie(R_HIP_R, R_HIP_L, 1, 1); tie(R_HEAD, R_NOSE, 1, 1); tie(R_HEAD, R_WAIST, 0.90f, 1.03f); tie(R_HEAD, R_FRONT, 0.80f, 1.14f); tie(R_HEAD, R_BACK, 0.84f, 1.16f); tie(R_NOSE, R_FRONT, 0.72f, 1.25f); tie(R_NOSE, R_BACK, 0.86f, 1.10f);
    tie(R_STOCK, R_MUZZLE, 1, 1); tie(R_STOCK, R_MAG, 1, 1); tie(R_MUZZLE, R_MAG, 1, 1);
    for (int i = 0; i < 2; i++) {
        const int hip = R_HIP_R + i, sho = R_SHO_R + i, elb = R_ELB_R + i, hand = R_HAND_R + i, knee = R_KNEE_R + i, ank = R_ANK_R + i, toe = R_TOE_R + i;
        tie(hip, R_WAIST, 1, 1); tie(hip, sho, 0.86f, 1.03f); tie(hip, R_SHO_R + 1 - i, 0.86f, 1.03f); tie(hip, R_FRONT, 0.72f, 1.12f); tie(hip, R_BACK, 0.84f, 1.10f); tie(R_HEAD, sho, 0.86f, 1.10f); tie(R_NOSE, sho, 0.66f, 1.22f);
        tie(sho, elb, 1, 1); tie(elb, hand, 1, 1); tie(hip, knee, 1, 1); tie(knee, ank, 1, 1); tie(ank, toe, 1, 1); apart(sho, hand, d.arms * 0.40f); apart(hip, ank, d.legs * 0.46f);
        const float tl = length(d.toe); auto at = [&](float deg) { return std::sqrt(f.shin * f.shin + tl * tl - 2 * f.shin * tl * std::cos(deg * DEG)); }; d.ties.push_back({knee, toe, at(82), at(150)});
        const float wide = f.shoulderW; apart(elb, R_WAIST, wide * 0.95f); apart(elb, R_BACK, wide * 0.80f); apart(elb, R_FRONT, wide * 0.72f); apart(hand, R_WAIST, wide * 0.85f); apart(hand, R_FRONT, wide * 0.62f); apart(hand, R_BACK, wide * 0.80f); apart(hand, R_HEAD, wide * 0.75f); apart(knee, R_FRONT, wide * 1.7f); apart(knee, R_BACK, f.thigh * 0.95f); apart(hand, R_HIP_R + i, wide * 0.55f);
    }
    apart(R_KNEE_R, R_KNEE_L, f.hipW * 1.5f); apart(R_ANK_R, R_ANK_L, f.hipW * 1.25f); apart(R_KNEE_R, R_ANK_L, f.hipW * 1.3f); apart(R_KNEE_L, R_ANK_R, f.hipW * 1.3f); apart(R_HAND_R, R_HAND_L, f.hand * 0.09f);
    const float q = boss ? 2.6f : brute ? 1.35f : 1; const float r[RAG_N] = {0.100f * q, 0.100f * q, 0.070f * q, 0.070f * q, 0.100f * q, 0.062f * q, 0.080f * q, 0.070f * q, 0.030f * q, 0.045f * q, 0.045f * q, 0.036f * q, 0.036f * q, 0.066f * q, 0.066f * q, 0.056f * q, 0.056f * q, 0.028f * q, 0.028f * q, 0.022f, 0.014f, 0.016f}; for (int i = 0; i < RAG_N; i++) d.r[i] = r[i];
    if (boss) { d.r[R_BACK] = 0.24f; d.r[R_HEAD] = 0.21f; d.r[R_NOSE] = 0.10f; d.r[R_HAND_R] = d.r[R_HAND_L] = 0.17f; d.r[R_ELB_R] = d.r[R_ELB_L] = 0.17f; } if (brute) { d.r[R_FRONT] = 0.115f; d.r[R_HEAD] = 0.110f; d.r[R_NOSE] = 0.055f; }
    // a dead hand hangs from its forearm the way it was modelled
    EnemyPose rp{}; rp.type = t; rp.attack = boss ? 0 : 0.2f; mat4 b[WALKER_BONES]; poseWalker(f, rp, b); for (int i = 0; i < 2; i++) { const int F = i ? FORE_L : FORE_R; d.handOnFore[i] = rigidInverse(b[F]) * b[F + 1]; } return d;
}
const Doll& dollOf(EnemyType t) { static const Doll all[3] = {makeDoll(E_GRUNT), makeDoll(E_BRUTE), makeDoll(E_BOSS)}; return all[t == E_GRUNT ? 0 : t == E_BRUTE ? 1 : 2]; }
mat4 axes(V x, V y, V z, V o) { mat4 m; for (int i = 0; i < 3; i++) { m.m[i] = x[i]; m.m[4 + i] = y[i]; m.m[8 + i] = z[i]; m.m[12 + i] = o[i]; } return m; }
mat4 gunFrame(V stock, V muzzle, V mag) { V z = normalize(stock - muzzle), y = normalize((stock + muzzle) * 0.5f - mag), x = normalize(cross(y, z)); return axes(x, cross(z, x), z, muzzle); }
struct Trunk { V x, y, z; };
Trunk trunkOf(const V* p) { V mid = (p[R_SHO_R] + p[R_SHO_L]) * 0.5f, x = normalize(p[R_SHO_R] - p[R_SHO_L]), z = normalize(cross(x, mid - p[R_WAIST])); return {x, cross(z, x), z}; }
constexpr int KEEP[8][2] = {{R_HIP_R, R_ANK_R}, {R_HIP_L, R_ANK_L}, {R_SHO_R, R_HAND_R}, {R_SHO_L, R_HAND_L}, {R_KNEE_R, R_FRONT}, {R_KNEE_L, R_FRONT}, {R_KNEE_R, R_TOE_R}, {R_KNEE_L, R_TOE_L}};
}  // namespace

void ragStart(Rag& r, EnemyType type, const mat4* b, const mat4& gun, float scale, vec3 vel, vec3 at, vec3 push, uint32_t seed) {
    const Frame_& f = frameOf(type); const Doll& d = dollOf(type); r = {}; r.on = true; r.scale = scale; Rng rng(seed); V* p = r.p;
    for (int i = 0; i < 2; i++) { const int H = i ? THIGH_L : THIGH_R, A = i ? ARM_L : ARM_R; p[R_HIP_R + i] = b[H].pt({}); p[R_KNEE_R + i] = b[H + 1].pt({}); p[R_ANK_R + i] = b[H + 2].pt({}); p[R_TOE_R + i] = b[H + 2].pt(d.toe); p[R_SHO_R + i] = b[A].pt({}); p[R_ELB_R + i] = b[A + 1].pt({}); p[R_HAND_R + i] = b[A + 1].pt({0, -d.fore, 0}); }
    p[R_WAIST] = b[CHEST].pt({}); p[R_FRONT] = b[CHEST].pt(d.front); p[R_BACK] = b[CHEST].pt(d.back); p[R_HEAD] = b[HEAD].pt(d.head); p[R_NOSE] = b[HEAD].pt(d.nose); p[R_STOCK] = gun.pt(d.stock); p[R_MUZZLE] = gun.pt(d.muzzle); p[R_MAG] = gun.pt(d.mag);
    // Muscles let go at different moments: some drop on the spot, others go over like a tree.
    r.tone = rng.range(0.05f, 0.45f); r.hold = rng.range(0.18f, 0.55f); r.grip = rng.range(0.10f, 0.45f); r.buckle = rng.f(); for (int i = 0; i < 8; i++) r.keep[i] = length(p[KEEP[i][0]] - p[KEEP[i][1]]);
    const float H = f.thigh + f.shin + f.waist + f.neckY, reach = 0.30f * H * scale, dt = 1 / 120.f; V side = b[CHEST].dir({1, 0, 0});
    for (int i = 0; i < RAG_N; i++) { V v = vel; if (i < R_STOCK) { const float l = length(p[i] - at) / reach; v += push * std::exp(-l * l) + push * 0.18f; } else v += side * (i == R_MAG ? rng.range(-1.1f, 1.1f) : 0.f) + V{0, i == R_MUZZLE ? rng.range(-0.4f, 0.9f) : 0.3f, 0}; if (i == R_KNEE_R || i == R_KNEE_L) v += b[PELVIS].dir({0, 0, -1}) * rng.range(0.1f, 0.9f); r.q[i] = p[i] - v * dt; }
}
unsigned ragTick(const World& w, Rag& r, EnemyType type, float dt) {
    if (!r.on || r.rest) return 0;
    const Doll& d = dollOf(type); const bool boss = type == E_BOSS; const float s = r.scale; thread_local std::vector<AABB> near_; AABB box{r.p[0], r.p[0]}; for (auto& p : r.p) { box.lo = vmin(box.lo, p); box.hi = vmax(box.hi, p); } const V m{0.5f, 0.6f, 0.5f}; w.nearSolids({box.lo - m, box.hi + m}, near_);
    unsigned ev = 0; const int steps = clampv(int(std::ceil(dt * 120)), 1, 12); const float h = dt / steps, k = h * 120; float fastest = 0; const int last = boss ? R_STOCK : RAG_N;
    for (int st = 0; st < steps; st++) {
        r.t += h; const float drag = std::pow(r.t < 1.0f ? 0.996f : r.t < 2.2f ? 0.985f : 0.955f, k), tone = r.tone * sat(1 - r.t / r.hold);
        for (int i = 0; i < last; i++) { V v = (r.p[i] - r.q[i]) * drag; const float l = length(v), cap = 14 * h; if (l > cap) v *= cap / l; r.q[i] = r.p[i]; r.p[i] += v + V{0, -12.5f * h * h, 0}; }
        for (int it = 0; it < 9; it++) {
            for (const Tie& t : d.ties) { if (t.a >= last) continue; V e = r.p[t.b] - r.p[t.a]; const float l = length(e), lo = t.lo * s, hi = t.hi * s, want = clampv(l, lo, hi); if (l == want || l < 1e-5f) continue; e = e * ((l - want) / l * (t.lo == t.hi ? 0.5f : 0.35f)); r.p[t.a] += e; r.p[t.b] -= e; }
            if (tone > 0.001f) for (int i = 0; i < 8; i++) { const float weak = i == (r.buckle < 0.5f ? 0 : 1) || i == (r.buckle < 0.5f ? 4 : 5) ? 0.15f : 1; V &a = r.p[KEEP[i][0]], &b = r.p[KEEP[i][1]]; V e = b - a; const float l = length(e); if (l < 1e-5f) continue; e = e * ((l - r.keep[i]) / l * 0.5f * tone * weak); a += e; b -= e; }
            if (!boss && r.t < r.grip) { mat4 g = gunFrame(r.p[R_STOCK], r.p[R_MUZZLE], r.p[R_MAG]) * rigidInverse(gunFrame(d.stock, d.muzzle, d.mag)); V e = (r.p[R_HAND_R] - g.pt({0.011f, -0.010f, 0.082f})) * 0.4f; for (int i = R_STOCK; i < RAG_N; i++) r.p[i] += e; }
            const Trunk c = trunkOf(r.p); const V hx = normalize(r.p[R_HIP_R] - r.p[R_HIP_L]), pf = normalize(cross(c.y, hx));  // the way the hips face is -z, and this is it
            for (int i = 0; i < 2; i++) {  // knees bend one way, elbows the other
                V &hip = r.p[R_HIP_R + i], &knee = r.p[R_KNEE_R + i], &ank = r.p[R_ANK_R + i]; const float t0 = length(knee - hip) / std::max(1e-4f, length(knee - hip) + length(ank - knee)); float a = dot(knee - lerp(hip, ank, t0), pf), need = 0.012f * s; if (a < need) { V e = pf * ((need - a) * 0.4f); knee += e; hip -= e * 0.35f; ank -= e * 0.5f; }
                a = dot(knee - hip, pf); need = -0.20f * d.legs * s; if (a < need) { V e = pf * ((need - a) * 0.4f); knee += e; hip -= e * 0.5f; }  // a thigh does not go far back
                V &sh = r.p[R_SHO_R + i], &el = r.p[R_ELB_R + i], &ha = r.p[R_HAND_R + i]; a = dot(el - (sh + ha) * 0.5f, c.z); if (a < -0.02f * s) { V e = c.z * ((-0.02f * s - a) * 0.3f); el += e; ha -= e * 0.5f; }
            }
            for (int i = 0; i < last; i++) {
                V& p = r.p[i]; const float R = d.r[i] * s;
                for (const AABB& b : near_) {
                    V c2 = vmax(b.lo, vmin(b.hi, p)), n = p - c2; float l2 = dot(n, n); if (l2 >= R * R) continue; float push;
                    if (l2 > 1e-10f) { const float l = std::sqrt(l2); n = n / l; push = R - l; } else { float best = 1e9f; push = 0; const float dd[6] = {p.x - b.lo.x, b.hi.x - p.x, 1e8f, b.hi.y - p.y, p.z - b.lo.z, b.hi.z - p.z}; const V nn[6] = {{-1, 0, 0}, {1, 0, 0}, {0, -1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1}}; for (int j = 0; j < 6; j++) { const float bias = j == 3 ? dd[j] - 0.12f : dd[j]; if (bias < best) { best = bias; n = nn[j]; push = dd[j] + R; } } }
                    p += n * push; V v = p - r.q[i]; const float vn = dot(v, n); V vt = v - n * vn; const bool foot = i >= R_ANK_R && i <= R_TOE_L; if (it == 0) { if (vn < -0.0f && std::fabs(vn) / h > 1.6f && i <= R_BACK) ev |= RAG_THUD; const float grip = 1 - std::pow(foot ? 0.30f : 0.62f, k); r.q[i] += vt * grip; }
                }
            }
        }
        if (st == steps - 1) for (int i = 0; i < last; i++) fastest = std::max(fastest, length(r.p[i] - r.q[i]) / h);
    }
    if (fastest < 0.10f) r.still += dt; else r.still = 0;
    if (r.still > 0.35f || r.t > 7) r.rest = true;
    return ev;
}
void ragPose(const Rag& r, EnemyType type, mat4* o, mat4& gun) {
    const Frame_& f = frameOf(type); const Doll& d = dollOf(type); const V* p = r.p; const float s = r.scale; const Trunk c = trunkOf(p); const mat4 S = mScale({s, s, s});
    const mat4 ch = axes(c.x, c.y, c.z, p[R_WAIST]); o[CHEST] = ch;
    const V mid = (p[R_HIP_R] + p[R_HIP_L]) * 0.5f, hx = normalize(p[R_HIP_R] - p[R_HIP_L]), hz = normalize(cross(hx, normalize(p[R_WAIST] - mid) * 0.5f + c.y * 0.5f)); o[PELVIS] = axes(hx, cross(hz, hx), hz, mid);
    // --- head on its neck
    const V root = ch.pt(V{0, f.neckY, f.neckZ} * s), fz = normalize(p[R_HEAD] - p[R_NOSE]), up = p[R_HEAD] - root; V x = normalize(normalize(cross(up, fz)) + c.x * 0.35f); x = normalize(x - fz * dot(x, fz)); const mat4 h0 = axes(x, cross(fz, x), fz, {}); const float tilt = std::atan2(d.head.y - d.nose.y, d.head.z - d.nose.z); mat4 hr = h0 * mRotX(tilt);
    V top = p[R_HEAD] - hr.dir(d.head * s); top = root + normalize(top - root) * (f.neck * s); o[NECK] = boneTo(root + (top - root), root, normalize(x + c.x)); for (int i = 0; i < 3; i++) o[NECK].m[12 + i] = root[i];
    for (int i = 0; i < 3; i++) hr.m[12 + i] = top[i]; o[HEAD] = hr; o[JAW] = hr * mRotX(-0.10f - 0.30f * sat(r.t * 3));
    // --- limbs: the hinge gives the twist where the joint is bent, the trunk where it is straight
    for (int i = 0; i < 2; i++) {
        const int H = i ? THIGH_L : THIGH_R, A = i ? ARM_L : ARM_R; const V a = p[R_HIP_R + i], k = p[R_KNEE_R + i], n = p[R_ANK_R + i], t = p[R_TOE_R + i]; V lx = normalize(hx * 0.12f + cross(normalize(n - k), normalize(k - a))); o[H] = boneTo(a, k, lx); o[H + 1] = boneTo(k, n, lx);
        const V z = normalize(n - t); V fx = normalize(lx - z * dot(lx, z)); o[H + 2] = axes(fx, cross(z, fx), z, n) * mRotX(std::atan2(-d.toe.y, -d.toe.z));
        const V sh = p[R_SHO_R + i], e = p[R_ELB_R + i], w = p[R_HAND_R + i]; V ax = normalize(c.x * 0.12f + cross(normalize(e - sh), normalize(w - e))); o[A] = boneTo(sh, e, ax); o[A + 1] = boneTo(e, w, ax);
    }
    for (int i = 0; i < WALKER_BONES; i++) if (i != HAND_R && i != HAND_L) o[i] = o[i] * S;
    for (int i = 0; i < 2; i++) { const int F = i ? FORE_L : FORE_R; o[F + 1] = o[F] * (type == E_BOSS ? mTranslate({0, -f.fore, 0}) : d.handOnFore[i]); }
    gun = gunFrame(p[R_STOCK], p[R_MUZZLE], p[R_MAG]) * rigidInverse(gunFrame(d.stock, d.muzzle, d.mag)) * S;
}
