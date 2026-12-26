// Turns the simulation state into meshes, sprites and lights for the renderer.
#include "game.h"
#include "render.h"
#include "cars.h"
#include "people.h"

static mat4 face(vec3 p, vec3 d) { d = normalize(d); return mTranslate(p) * mRotY(std::atan2(-d.x, -d.z)) * mRotX(std::asin(clampv(d.y, -1.f, 1.f))); }

static void drawDoor(Frame& f, const World& w, const Door& d) {
    const AABB& b = d.d.box; DynMesh& m = f.solid; vec3 c = b.center(); bool ax = d.d.axis == 'x'; float len = ax ? b.hi.x - b.lo.x : b.hi.z - b.lo.z, h = b.hi.y - b.lo.y, base = ax ? 0 : -PI / 2; vec3 start = ax ? vec3{b.lo.x, b.lo.y, c.z} : vec3{c.x, b.lo.y, b.lo.z};
    m.ambient(w, c); vec3 t = d.d.tint; int edge = d.d.tex == T_DOOR_WOOD ? T_WOOD_DARK : T_METAL_DARK; float a = d.open * d.open * (3 - 2 * d.open); bool glass = d.d.tex == T_DOOR_GLASS;
    auto leaf = [&](const mat4& q, float x0, float x1, float th) {
        if (!glass) m.box(q, {x0, 0, -th}, {x1, h, th}, Faces{edge, edge, edge, edge, d.d.tex, d.d.tex}, t);
        else { const vec3 al{0.30f, 0.31f, 0.32f}; const float e = 0.065f, mid = std::min(1.02f, h * 0.42f); // anodised frame, kick rail, push bar on brackets
            m.box(q, {x0, 0, -th}, {x0 + e, h, th}, T_PAINT, al); m.box(q, {x1 - e, 0, -th}, {x1, h, th}, T_PAINT, al); m.box(q, {x0 + e, h - 0.085f, -th}, {x1 - e, h, th}, T_PAINT, al); m.box(q, {x0 + e, 0, -th}, {x1 - e, 0.19f, th}, T_PAINT, al);
            for (float g : {x0 + e, x1 - e - 0.012f}) for (float z : {-th * 0.45f, th * 0.45f - 0.006f}) m.box(q, {g, 0.19f, z}, {g + 0.012f, h - 0.085f, z + 0.006f}, T_PLASTIC_BLACK);
            for (float z : {-th - 0.045f, th + 0.045f}) { m.box(q, {x0 + 0.02f, mid - 0.022f, z - 0.012f}, {x1 - 0.02f, mid + 0.022f, z + 0.012f}, T_PAINT, al * 1.5f); for (float g : {x0 + 0.03f, x1 - 0.06f}) m.box(q, {g, mid - 0.016f, std::min(z, 0.f)}, {g + 0.03f, mid + 0.016f, std::max(z, 0.f)}, T_PAINT, al); } }
        if (glass) { f.blend.amb[0] = m.amb[0]; for (int i = 0; i < 6; i++) f.blend.amb[i] = m.amb[i]; vec2 uv[4] = {{0, 1}, {1, 1}, {1, 0}, {0, 0}}; size_t n = f.blend.v.size(); f.blend.quad(q.pt({x0, 0, 0}), q.pt({x1, 0, 0}), q.pt({x1, h, 0}), q.pt({x0, h, 0}), uv, T_GLASS, {0.6f, 0.75f, 0.8f}, 0, 0.16f, true); for (; n < f.blend.v.size(); n++) { auto& v = f.blend.v[n]; vec3 l = m.lit(v.n); v.col[0] *= l.x; v.col[1] *= l.y; v.col[2] *= l.z; } }
    };
    if (d.d.kind == DK_SECRET) { mat4 q = mTranslate(start + vec3{0, -a * (h - 0.02f), 0}) * mRotY(base); float th = ax ? (b.hi.z - b.lo.z) / 2 : (b.hi.x - b.lo.x) / 2; if (a < 0.98f) m.box(q, {0, 0, -th}, {len, h, th}, Faces{d.d.tex, d.d.tex, d.d.tex, d.d.tex, d.d.tex, d.d.tex}, t, 0, {1, 1}, d.d.tex == T_VHS ? 0.8f : 0.5f); return; }
    if (d.d.kind == DK_HINGE || d.d.kind == DK_LOCKED) {
        bool two = len > 1.35f; float l = two ? len / 2 : len;
        for (int i = 0; i < (two ? 2 : 1); i++) { vec3 along = ax ? vec3{1, 0, 0} : vec3{0, 0, 1}; vec3 piv = i ? start + along * len : start; mat4 q = mTranslate(piv) * mRotY(base + (i ? PI : 0) + a * 1.52f * d.swing * (i ? -1.f : 1.f)); leaf(q, 0, l - 0.01f, 0.028f); for (float z : {-0.07f, 0.07f}) m.box(q, {l - 0.13f, h * 0.44f, z - 0.02f}, {l - 0.08f, h * 0.49f, z + 0.02f}, T_CHROME, {1, 0.85f, 0.5f}); }
        return;
    }
    mat4 q = mTranslate(start) * mRotY(base); float half = len / 2, off = a * (half - 0.06f); if (d.d.tex == T_DOOR_METAL) { leaf(mTranslate(ax ? vec3{a * (len - 0.05f), 0, 0} : vec3{0, 0, a * (len - 0.05f)}) * q, 0, len, 0.04f); return; }
    leaf(q, -off, half - off - 0.005f, 0.035f); leaf(q, half + off + 0.005f, len + off, 0.035f);
}
static void drawLift(Frame& f, const Lift& l) {
    AABB c = l.d.cab; mat4 I; DynMesh& m = f.solid; m.flat({0.62f, 0.58f, 0.5f}); vec3 o{0, l.y, 0}; float x0 = c.lo.x, x1 = c.hi.x, z0 = c.lo.z, z1 = c.hi.z, H = 2.62f; auto B = [&](vec3 a, vec3 b, int t, vec3 tint = {1, 1, 1}, float e = 0, float s = 0.5f) { m.box(I, a + o, b + o, t, tint, e, {1, 1}, s); };
    B({x0, -0.14f, z0}, {x1, 0.012f, z1}, T_CARPET_HOTEL); B({x0, H, z0}, {x1, H + 0.1f, z1}, T_METAL); B({x0, 0, z0}, {x0 + 0.05f, H, z1}, T_WOOD_PANEL); B({x1 - 0.05f, 0, z0}, {x1, H, z1}, T_WOOD_PANEL); B({x0, 0, z0}, {x1, H, z0 + 0.05f}, T_CHROME, {0.7f, 0.68f, 0.62f}, 0, 0); for (float x : {x0 + 0.05f, x1 - 0.12f}) B({x, 0.95f, z0 + 0.05f}, {x + 0.07f, 1.02f, z1 - 0.3f}, T_CHROME, {1, 0.8f, 0.45f}, 0, 0);
    m.box(I, vec3{(x0 + x1) / 2 - 0.8f, H - 0.03f, (z0 + z1) / 2 - 0.5f} + o, vec3{(x0 + x1) / 2 + 0.8f, H, (z0 + z1) / 2 + 0.5f} + o, T_LIGHT_PANEL, {1, 1, 1}); B({x1 - 0.09f, 1.15f, z1 - 0.75f}, {x1 - 0.05f, 1.65f, z1 - 0.45f}, T_METAL, {0.8f, 0.8f, 0.8f}, 0, 0); for (int i = 0; i < 2; i++) B({x1 - 0.105f, 1.25f + i * 0.2f, z1 - 0.64f}, {x1 - 0.085f, 1.33f + i * 0.2f, z1 - 0.56f}, T_LED, l.to == i ? vec3{1, 0.55f, 0.1f} : vec3{0.6f, 0.6f, 0.6f}, l.to == i ? 1.5f : 0.1f, 0);
    f.lights.push_back({{(x0 + x1) / 2, l.y + 2.3f, (z0 + z1) / 2}, 4.5f, {2.2f, 2.0f, 1.6f}});
}

// Which lamps throw the shadows of moving things: those that shine most on foes and furniture near the camera, each narrowed to a cone around them.
void Game::pickShades(Frame& f) {
    struct Cast { vec3 c; float r, k; }; std::vector<Cast> cast; const vec3 look = dirFromAngles(f.yaw, f.pitch);
    auto add = [&](vec3 c, float r, float far, float k) { vec3 d = c - f.eye; float l = length(d); if (l > far || (l > 6 && dot(d, look) < -4)) return; cast.push_back({c, r, k * (1 - l / far) / (1 + 0.12f * l)}); };
    for (auto& e : foes) if (!e.gone) { const float h = ENEMIES[e.type].h * e.scale; add(e.st == ES_DEAD ? e.pos + vec3{0, 0.3f, 0} : e.center(), h * 0.6f + 0.2f, 34, 1); }
    for (auto& p : props) if (!p.broken) add(p.box.center(), 0.5f * length(p.box.hi - p.box.lo), 16, 0.35f);
    if (cast.empty()) return;
    struct Cand { float s; const Light* l; }; std::vector<Cand> cand;
    auto shine = [](const Light& l, vec3 p) { vec3 d = p - l.p; float d2 = dot(d, d), k = d2 / (l.r * l.r); if (k >= 1) return 0.f; k = 1 - k * k; return std::max(l.c.x, std::max(l.c.y, l.c.z)) * k * k / (d2 + 0.6f); };
    for (auto& l : w.lights) { if (length(l.p - f.eye) > l.r + 34) continue; float s = 0; for (auto& c : cast) s += shine(l, c.c) * c.k; if (s > 0.002f) cand.push_back({s, &l}); }
    size_t n = std::min<size_t>(12, cand.size()); std::partial_sort(cand.begin(), cand.begin() + long(n), cand.end(), [](auto& a, auto& b) { return a.s > b.s; }); cand.resize(n);
    std::vector<std::pair<float, Shade>> got;
    for (auto& q : cand) {
        const Light& l = *q.l; std::vector<std::pair<vec3, float>> dir; vec3 aim; float s = 0;
        for (auto& c : cast) { float k = shine(l, c.c) * c.k; if (k < 0.0004f) continue; vec3 d = c.c - l.p; float t = length(d); if (t < c.r * 0.6f) continue; d = d / t; if (w.occluded(l.p + d * 0.1f, d, t - 0.25f)) continue; s += k; aim += d * k; dir.push_back({d, std::asin(std::min(0.95f, c.r / t))}); }
        if (s < 0.0015f) continue; aim = normalize(aim); float wide = 0.12f; for (auto& [d, a] : dir) { float t = std::acos(clampv(dot(d, aim), -1.f, 1.f)) + a; wide = std::max(wide, std::min(t, 1.13f)); }
        Shade h; h.p = l.p; h.r = l.r; h.c = l.c; h.size = clampv(l.size * 0.8f, 0.05f, 0.30f); h.weight = 1; h.aim = aim; h.fov = std::min(2 * wide * 1.06f, 2.30f); got.push_back({s, h});
    }
    std::sort(got.begin(), got.end(), [](auto& a, auto& b) { return a.first > b.first; }); const float fifth = got.size() > SHADES ? got[SHADES].first : 0.0015f;
    for (size_t i = 0; i < got.size() && i < SHADES; i++) { got[i].second.weight = sat((got[i].first - fifth) / got[i].first * 3); if (got[i].second.weight > 0.02f) f.shades.push_back(got[i].second); }  // the last one fades in and out instead of popping
    if (std::getenv("NB_SHADE")) { for (auto& h : f.shades) std::printf("shade %.1f %.1f %.1f r %.1f col %.2f fov %.0f weight %.2f\n", h.p.x, h.p.y, h.p.z, h.r, h.c.x, h.fov / DEG, h.weight); if (*std::getenv("NB_SHADE") == '0') f.shades.clear(); }
}

void Game::sceneOnly(Frame& f) {
    f.time = time; const vec3 eye = f.eye, look = dirFromAngles(f.yaw, f.pitch); DynMesh& m = f.solid;
    auto vis = [&](vec3 p, float r, float maxD) { vec3 d = p - eye; float l2 = dot(d, d); if (l2 < (r + 5) * (r + 5)) return true; if (l2 > maxD * maxD) return false; return dot(d, look) > -r || dot(d, look) > std::sqrt(l2) * 0.25f; };
    // Is any part of a thing this size in view, or is it all behind solid walls? Fences and glass do not count as walls.
    auto seen = [&](vec3 c, float r, float h) {
        vec3 d = c - eye; if (dot(d, d) < 36) return true; vec3 side = normalize(vec3{-d.z, 0, d.x}) * r;
        auto grid = [&](int nx, int ny) { for (int j = 0; j < ny; j++) for (int i = 0; i < nx; i++) { vec3 q = c + side * (2.f * i / (nx - 1) - 1) + vec3{0, h * (j / float(ny - 1) - 0.5f), 0} - eye; float l = length(q); if (!w.occluded(eye, q / l, l - 0.05f)) return true; } return false; };
        return grid(3, 5) || (dot(d, d) < 1600 && grid(6, 8));
    };
    f.reflectY = eye.y < -2 ? -6.97f : eye.y > 25 ? 30.03f : 0.18f; for (auto& q : w.lifts) { (void)q; }
    { float best = 99; const float Y[] = {0.02f, 0.18f}; (void)best; f.reflectY = eye.y < -2 ? -6.97f : eye.y > 25 ? 30.03f : Y[1]; Trace t = trace(eye, {0, -1, 0}, 30, 0); if (t.kind == H_WORLD && t.n.y > 0.9f) { const Quad& q = w.quads[size_t(t.idx)]; if (q.mat == M_WET || q.mat == M_POLISH) f.reflectY = t.p.y; else if (eye.y > -2 && eye.y < 25) f.reflectY = t.p.y < 0.1f || q.mat == 0 ? std::min(t.p.y, 0.18f) : 0.18f; } }
    // Parked cars. Their light never changes, so it is gathered once, from the air around each end.
    if (carActors.size() != w.cars.size()) { carActors.clear(); for (auto& c : w.cars) {
        Actor a; const int s = carShape(c.kind); const float tall = carTall(c.kind); a.mesh = B_COUNT + s; const bool bag = c.kind == CAR_KINDS; a.bone[0] = mTranslate(c.pos) * mRotY(c.yaw); if (bag) a.bone[0] = a.bone[0] * mScale(c.coat); a.car = bag ? -1 : SIGN_COUNT + c.kind * CAR_VIEWS; a.coat = c.coat; a.lamps = c.lights ? 1.f : 0.f; a.ends = {-1.7f, 1.7f};
        if (bag) { f.gunAdd.ambient(w, c.pos + vec3{0, 0.5f, 0}); for (int i = 0; i < 6; i++) a.amb[i] = f.gunAdd.amb[i]; a.oct = f.gunAdd.oct; carActors.push_back(a); continue; }
        for (int e = 0; e < 2; e++) { vec3 got[6]; float z = e ? 1.7f : -1.7f; const vec3 at[5] = {{1.45f, 0.9f, z}, {-1.45f, 0.9f, z}, {0, tall + 0.45f, z * 0.8f}, {0, 0.9f, z * 1.75f}, {0, tall + 0.45f, 0}}; vec3 sum[6]; float n[6] = {0};
            for (int k = 0; k < 5; k++) { vec3 lp = a.bone[0].pt(at[k]), out = normalize(lp - a.bone[0].pt({0, 0.7f, z * 0.6f})); w.ambientAt(lp, got); for (int i = 0; i < 6; i++) { vec3 ax; ax[i / 2] = i & 1 ? -1.f : 1.f; float q = std::max(0.f, dot(ax, out)); q = q * q + 0.02f; sum[i] += got[i] * q; n[i] += q; } }
            for (int i = 0; i < 6; i++) (e ? a.amb2 : a.amb)[i] = sum[i] / n[i]; }
        for (int i = 0; i < 6; i++) f.gunAdd.amb[i] = (a.amb[i] + a.amb2[i]) * 0.5f;
        for (auto& q : w.fires) if (length(q.pos - c.pos) < 3) { a.burnP = q.pos; a.burn = 1; }
        f.gunAdd.setAmbient(); a.oct = f.gunAdd.oct; carActors.push_back(a); } }
    for (size_t i = 0; i < carActors.size(); i++) {
        const CarDef& c = w.cars[i]; const bool bag = c.kind == CAR_KINDS; vec3 mid = c.pos + vec3{0, bag ? 0.35f : 0.7f, 0}; if (!vis(mid, bag ? 0.5f : 2.8f, bag ? 60 : 130)) continue; float d = length(mid - eye); Actor& a = carActors[i];
        if (bag) { if (!seen(mid, 0.35f, 0.6f)) continue; a.lod = lodFor(d, 0.013f); f.actors.push_back(a); f.blend.shadow(c.pos + vec3{0, 0.012f, 0}, 0.42f, 0.5f); continue; }
        if (d > 7) { bool any = false; const float tall = carTall(c.kind); for (int k = 0; k < 13 && !any; k++) { vec3 q = k == 12 ? vec3{0, tall + 0.1f, 0} : vec3{k & 1 ? 1.12f : -1.12f, k & 2 ? tall * 0.75f : 0.25f, (k >> 2) == 0 ? -2.65f : (k >> 2) == 1 ? 2.65f : 0.f}; vec3 r = a.bone[0].pt(q) - eye; float l = length(r); any = !w.occluded(eye, r / l, l - 0.02f); } if (!any) continue; }
        a.lod = lodFor(std::max(0.f, d - 1.5f), 0.013f); f.actors.push_back(a); const CarCab cab = carCab(c.kind); f.blend.under(a.bone[0], cab.wide, cab.half, 0.88f);
    }
    for (auto& d : doors) if (vis(d.d.box.center(), 2.5f, 90)) drawDoor(f, w, d);
    for (auto& l : lifts) if (vis({l.d.cab.center().x, l.y + 1, l.d.cab.center().z}, 4, 60)) drawLift(f, l);
    for (auto& p : props) { vec3 c = p.box.center(); if (!vis(c, 1.5f, 75) || !seen(c, 0.5f * length(p.box.hi - p.box.lo) + 0.1f, p.box.hi.y - p.box.lo.y + 0.2f)) continue; m.detail = length(c - eye) < 13 ? 2 : 0; m.ambient(w, c + dirFromAngles(p.d.yaw, 0) * 0.5f); mat4 b = mTranslate(p.d.pos) * mRotY(p.d.yaw); if (p.t > 0) b = b * mRotZ(std::sin(p.t * 80) * p.t * 0.25f); drawProp(m, p.d.type, b, p.d.var, p.broken); if (p.d.type == P_ARCADE && !p.broken && length(c - eye) < 16) f.lights.push_back({c + dirFromAngles(p.d.yaw, 0) * 0.7f, 2.6f, {0.45f, 0.4f, 0.75f}}); if (p.d.type != P_CRACKWALL && p.d.type != P_CURTAIN && !(p.broken && (p.d.type == P_BARREL || p.d.type == P_CRATE || p.d.type == P_TRASH))) f.blend.shadow({c.x, p.box.lo.y + 0.012f, c.z}, std::max(p.box.hi.x - p.box.lo.x, p.box.hi.z - p.box.lo.z) * 0.72f, 0.4f); }
    for (auto& q : picks) { if (q.taken || !vis(q.d.pos, 1, 60) || !seen(q.d.pos + vec3{0, 0.4f, 0}, 0.4f, 0.8f)) continue; m.detail = length(q.d.pos - eye) < 10 ? 2 : 0; m.ambient(w, q.d.pos + vec3{0, 0.5f, 0}); for (auto& a : m.amb) a = a * 1.2f + vec3{0.05f, 0.05f, 0.05f}; drawPickup(m, q.d.type, q.d.pos, time); f.blend.shadow(q.d.pos + vec3{0, 0.012f, 0}, 0.28f, 0.35f); bool big = q.d.type == K_BLUE || q.d.type == K_RED || q.d.type == K_MEGA; if (big) { vec3 c = q.d.type == K_RED ? vec3{4, 0.6f, 0.4f} : vec3{0.6f, 1.6f, 5}; f.lights.push_back({q.d.pos + vec3{0, 0.5f, 0}, 5, c}); f.add.push_back({q.d.pos + vec3{0, 0.4f, 0}, 0.7f, {c.x * 0.12f, c.y * 0.12f, c.z * 0.12f, 0.6f}, 0, 0}); } }
    for (size_t i = 0; i < guests.size(); i++) {
        const GuestDef& g = w.guests[i]; const float duck = smooth(0, 1, guests[i].duck); const vec3 c = g.pos + vec3{0, lerp(0.92f, 0.45f, duck), 0}; if (!vis(c, 1.1f, 60) || !seen(c, 0.55f, 1.9f)) continue;
        m.ambient(w, c); const vec3 lift{0.016f, 0.017f, 0.021f}; for (auto& a : m.amb) a = a * 1.15f + lift; GuestPose p; p.look = g.look; p.act = g.act; p.base = mTranslate(g.pos) * mRotY(g.yaw); p.time = time; p.phase = float(i) * 0.618f; p.duck = guests[i].duck;
        drawGuest(f, p, lodFor(length(c - eye), 0.0060f)); f.blend.shadow(g.pos + vec3{0, 0.014f, 0}, lerp(0.40f, 0.55f, duck), 0.55f);
    }
    for (auto& e : foes) {
        if (e.gone || !vis(e.center(), ENEMIES[e.type].h, 110)) continue;
        if (e.type == E_WATCHER && e.st != ES_DEAD) if (e.attack > 0.05f) f.lights.push_back({e.center(), 3.5f, vec3{0.5f, 1.2f, 1.9f} * (e.attack * 1.5f)});
        { float h = ENEMIES[e.type].h * e.scale; if (e.type != E_BOSS && !seen(e.center(), e.st == ES_DEAD ? h : ENEMIES[e.type].r * e.scale + 0.5f, h + 0.5f)) continue; } m.ambient(w, e.center()); vec3 lift{0.016f, 0.017f, 0.021f}; for (auto& a : m.amb) a = a * 1.15f + lift; float ed = length(e.center() - eye) / (e.type == E_BOSS ? 2.5f : 1.f); m.detail = ed < 9 ? 3 : ed < 20 ? 2 : ed < 45 ? 1 : ed < 60 ? 0 : -1;
        drawEnemy(f, e.pose(time), lodFor(ed, 0.0065f));
        if (e.st != ES_DEAD) { float y = e.pos.y + 0.015f; if (e.type == E_WATCHER) { RayHit h; if (w.raycast(e.center(), {0, -1, 0}, 6, h)) y = e.center().y - h.t + 0.015f; } f.blend.shadow({e.pos.x, y, e.pos.z}, ENEMIES[e.type].r * 1.7f * e.scale, 0.55f); }
    }
    m.detail = 2;
    for (auto& p : projs) {
        if (p.kind == PJ_LASER || p.kind == PJ_PLASMA || p.kind == PJ_SHRINK) { vec3 c = p.kind == PJ_LASER ? vec3{1, 0.18f, 0.12f} : p.kind == PJ_PLASMA ? vec3{0.25f, 0.65f, 1} : vec3{0.25f, 1, 0.4f}; mat4 b = face(p.p, p.v); (void)b; if (length(p.p - eye) > 0.8f) { if (p.kind == PJ_LASER) f.add.push_back({p.p, 0.075f, {3.4f, 0.42f, 0.22f, 1}, 0, FX_BOLT, normalize(p.v) * 0.62f, 0, std::fabs(std::sin(p.v.x * 7 + p.v.z))}); else f.add.push_back({p.p, p.kind == PJ_PLASMA ? 0.34f : 0.24f, {c.x * 2.6f, c.y * 2.6f, c.z * 2.6f, 1}, 0, FX_ORB, {}, 0, std::fabs(std::sin(p.v.x * 7 + p.v.z))}); } f.lights.push_back({p.p, 4.5f, c * 3}); if (length(p.p - eye) > 1.3f) f.add.push_back({p.p, p.kind == PJ_LASER ? 0.42f : 0.7f, {c.x, c.y, c.z, 0.35f}, 0, FX_GLOW}); }
        else { m.ambient(w, p.p); if (p.kind == PJ_ROCKET) { mat4 b = face(p.p, p.v) * mRotX(-PI / 2); m.cyl(b, 0.055f, 0.055f, -0.25f, 0.12f, 8, T_CAMO, {1.5f, 1.6f, 1.2f}); m.cyl(b, 0.055f, 0.004f, 0.12f, 0.28f, 8, T_PAINT, {0.8f, 0.1f, 0.06f}); for (int i = 0; i < 2; i++) m.box(b * mRotY(i * PI / 2), {-0.13f, -0.26f, -0.006f}, {0.13f, -0.12f, 0.006f}, T_METAL_DARK); f.lights.push_back({p.p, 7, {5, 2.6f, 0.9f}}); }
            else { GunPose g; g.glow = 0.5f + 0.5f * std::sin(time * 12); drawWeapon(m, mTranslate(p.p) * mRotY(p.rot * 0.3f) * mRotX(p.rot + (p.rest ? 0.f : 0.f)) * mRotZ(PI / 2) * mScale({1.3f, 1.3f, 1.3f}), W_PIPE, g); } }
    }
    for (auto& g : gibs) { if (!vis(g.p, 0.5f, 40)) continue; m.ambient(w, g.p + vec3{0, 0.1f, 0}); mat4 q = mTranslate(g.p) * mRotY(g.rot.y) * mRotX(g.rot.x) * mRotZ(g.rot.z) * mScale(vec3{1, 1, 1} * std::min(1.f, g.life));
        if (g.tex == T_CHROME || (g.tex == T_PAINT && g.size.x < 0.02f)) { q = q * mRotX(PI / 2); const float r = g.size.x * 0.62f, h = g.size.z * 0.72f; const vec3 brass{0.55f, 0.38f, 0.17f}; m.cyl(q, r, r, -h, h, 12, g.tex, g.tex == T_CHROME ? brass : g.tint * 0.45f, 0, true, T_PLASTIC_BLACK); m.cyl(q, r * 1.12f, r * 1.12f, -h, -h * 0.78f, 12, T_CHROME, brass); }
        else m.box(q, -g.size, g.size, g.tex, g.tint); }
    for (auto& t : tracers) { const vec3 d = (t.b - t.a) * 0.5f; f.add.push_back({t.a + d, t.w, {t.c.x * 1.5f, t.c.y * 1.5f, t.c.z * 1.5f, 0.8f}, 99, FX_TRACER, d}); }
    for (auto& d : decals) { if (!vis(d.p, 0.5f, 45)) continue; vec3 u = std::fabs(d.n.y) > 0.9f ? vec3{1, 0, 0} : normalize(cross(vec3{0, 1, 0}, d.n)), v = cross(d.n, u); float c = std::cos(d.rot) * d.size, s = std::sin(d.rot) * d.size; vec3 a = u * c + v * s, b = v * c - u * s; f.blend.ambient(w, d.p + d.n * 0.3f); vec3 l = f.blend.lit(d.n) * d.tint; const vec2 uv[4] = {{0, 1}, {1, 1}, {1, 0}, {0, 0}}; f.blend.quad(d.p - a - b, d.p + a - b, d.p + a + b, d.p - a + b, uv, d.tex, l, 0, 0.9f, true); }
    for (auto& g : panes) { if (g.broken || !vis(g.box.center(), 3, 120)) continue; const AABB& b = g.box; bool ax = b.hi.x - b.lo.x > b.hi.z - b.lo.z; vec3 c = b.center(); f.blend.ambient(w, eye.y > -100 ? c + (ax ? vec3{0, 0, eye.z > c.z ? 0.6f : -0.6f} : vec3{eye.x > c.x ? 0.6f : -0.6f, 0, 0}) : c); vec2 uv[4] = {{0, 1}, {1, 1}, {1, 0}, {0, 0}}; vec3 p0 = ax ? vec3{b.lo.x, b.lo.y, c.z} : vec3{c.x, b.lo.y, b.hi.z}, p1 = ax ? vec3{b.hi.x, b.lo.y, c.z} : vec3{c.x, b.lo.y, b.lo.z}; vec3 up{0, b.hi.y - b.lo.y, 0}; if (ax ? eye.z < c.z : eye.x < c.x) std::swap(p0, p1); vec3 n = normalize(cross(p1 - p0, up)), l = f.blend.lit(n), V = normalize(eye - c); float fr = std::pow(1 - std::fabs(dot(n, V)), 4.f); vec3 sky = skyColor(n * (2 * dot(n, V)) - V) * 0.5f * sat(l.x * 2 + 0.1f); f.blend.quad(p0, p1, p1 + up, p0 + up, uv, T_GLASS, l * vec3{0.35f, 0.45f, 0.5f} + sky, 0, 0.10f + 0.4f * fr, true); }
    for (auto& p : parts) {
        const float k = p.life / p.max, age = 1 - k, l = length(p.v); float a = p.a; vec3 c = p.c, dir{};
        switch (p.kind) { case FX_SMOKE: a *= std::min(1.f, age * 10) * std::min(1.f, k * 3); break; case FX_HAZE: a *= std::min(1.f, age * 9) * k; break; case FX_SPRAY: a *= std::min(1.f, k * 1.8f); break; case FX_FIREBALL: a *= std::min(1.f, k * 5); break; case FX_SPARK: case FX_SPLASH: a *= std::min(1.f, k * 3); break; case FX_DROP: case FX_CHIP: case FX_SHARD: a *= std::min(1.f, k * 6); break; default: a *= k; }
        if (l > 0.01f && (p.kind == FX_SPARK || p.kind == FX_DROP)) dir = p.v * (clampv(l * (p.kind == FX_SPARK ? 0.010f : 0.009f), p.size * 1.3f, p.kind == FX_SPARK ? 0.32f : 0.09f) / l);
        if (!p.add) { vec3 am[6]; w.ambientAt(p.p, am); vec3 lit = (am[2] * 0.6f + am[0] * 0.2f + am[4] * 0.2f + vec3{0.03f, 0.03f, 0.03f}) * 1.4f; for (auto& q : flashes) { const float d = length(q.p - p.p) / q.r; if (d < 1) lit += q.c * (q.life / q.max * (1 - d) * (1 - d) * 0.16f); } c = c * lit; }
        Sprite s{p.p, p.size, {c.x, c.y, c.z, a}, p.kind == FX_SPARK && p.add ? 99.f : p.rot, float(p.kind), dir, age, p.seed}; (p.add ? f.add : f.alpha).push_back(s);
    }
    for (auto& q : w.fires) { if (!vis(q.pos, 2, 90)) continue; const float sd = std::fabs(std::sin(q.pos.x * 12.9f + q.pos.z * 7.1f));
        for (int i = 0; i < 4; i++) { const float k = std::fmod(sd * 7 + i * 0.37f, 1.f), h = (i ? 0.40f + 0.22f * k : 0.72f) * q.size, a = i * 2.2f + sd * 6; f.add.push_back({q.pos + vec3{std::cos(a) * (i ? 0.26f : 0.f), h - 0.06f, std::sin(a) * (i ? 0.20f : 0.f)} * q.size, h, {k, 0.8f, 0, 0.75f}, 0.62f, 4}); }
        Rng r(uint32_t(sd * 9999)); for (int i = 0; i < 9; i++) { const float sp = r.range(0.45f, 0.9f), T = time * sp + r.f() * 5, ph = T - std::floor(T), g = hashf(i, int(T), 3), a = g * 6.28f, wob = std::sin(time * 6 + i * 2.1f) * 0.06f; f.add.push_back({q.pos + vec3{std::cos(a) * (0.12f + 0.30f * ph) + wob, 0.25f + ph * 1.9f, std::sin(a) * (0.12f + 0.30f * ph)}, 0.007f, {5.5f, 2.0f, 0.4f, (1 - ph) * 0.9f}, a, 2}); }
        for (int i = 0; i < 9; i++) { const float T = time * 0.23f + i / 9.f, ph = T - std::floor(T), a = hashf(i, int(T), 5) * 6.28f; vec3 am[6]; const float gl = std::max(0.f, 1 - ph * 2.2f); (void)am; f.alpha.push_back({q.pos + vec3{std::cos(a) * 0.12f + 0.55f * ph * ph, 1.05f + ph * 3.4f, std::sin(a) * 0.12f + 0.25f * ph * ph}, 0.24f + 0.85f * ph, {0.016f + 0.11f * gl, 0.015f + 0.045f * gl, 0.015f + 0.012f * gl, 0.42f * std::min(1.f, ph * 6) * (1 - ph)}, a + ph * 1.3f, 1}); } }
    for (auto& a : w.animLights) { float d = length(a.pos - eye); if (d > a.r + 45) continue; vec3 c = a.col; switch (a.mode) { case 0: c = c * (0.8f + 0.2f * std::sin(time * 11 + a.pos.x) * std::sin(time * 7.3f)); break; case 1: { float b = std::floor(time * 2.066f); vec3 h{0.5f + 0.5f * std::cos(b * 1.7f), 0.5f + 0.5f * std::cos(b * 1.7f + 2.1f), 0.5f + 0.5f * std::cos(b * 1.7f + 4.2f)}; float pu = 0.55f + 0.7f * std::exp(-4 * std::fmod(time * 2.066f, 1.f)); h = lerp(vec3{1.0f, 0.62f, 0.36f}, lerp(vec3{0.95f, 0.13f, 0.06f}, vec3{0.20f, 0.30f, 0.75f}, h.z), 0.75f); c = c * h * (pu * 0.55f); for (int k = 0; k < 3; k++) { float an = time * 0.9f + k * 2.1f; vec3 h2{0.5f + 0.5f * std::cos(k * 2.1f + time), 0.5f + 0.5f * std::cos(k * 2.1f + time + 2), 0.5f + 0.5f * std::cos(k * 2.1f + time + 4)}; h2 = k == 0 ? vec3{1.0f, 0.16f, 0.07f} : k == 1 ? vec3{0.9f, 0.55f, 0.28f} : vec3{0.16f, 0.26f, 0.80f}; f.lights.push_back({a.pos + vec3{std::cos(an) * 4, -3.4f, std::sin(an) * 4}, 6, h2 * 3.2f}); } break; } case 2: { float T = std::fmod(time, 34.f), fl = T < 4 ? 0.8f + 0.3f * std::sin(time * 6.28f) : 0.75f + 0.35f * std::sin(time * 1.3f) * std::sin(time * 3.1f); c = c * fl; break; } default: { float n = float(hash2(int(time * 13), 7) & 255) / 255, q = float(hash2(int(time * 21), 3) & 255) / 255; c = c * (n > 0.12f ? (q > 0.3f ? 1.f : 0.75f) : 0.02f); } } f.lights.push_back({a.pos, a.r, c}); }
    for (auto& q : flashes) f.lights.push_back({q.p, q.r, q.c * (q.life / q.max)});
    auto score = [&](const DLight& l) { float d = length(l.p - eye); float k = std::max(l.c.x, std::max(l.c.y, l.c.z)); return k * l.r / (1 + d) * (dot(l.p - eye, look) < -l.r ? 0.1f : 1.f); }; if (f.lights.size() > 24) std::nth_element(f.lights.begin(), f.lights.begin() + 24, f.lights.end(), [&](const DLight& a, const DLight& b) { return score(a) > score(b); });
    // The brightest near flash, fire or shot throws shadows all round. It goes first in the list.
    { size_t n = std::min<size_t>(24, f.lights.size()), pick = n; float top = 0.10f; for (size_t i = 0; i < n; i++) { const DLight& l = f.lights[i]; if (l.r < 3.9f) continue; float s = score(l); if (s > top) { top = s; pick = i; } } if (pick < n) { std::swap(f.lights[0], f.lights[pick]); f.hero = true; } }
    pickShades(f);
    if (torch) { vec3 rt{std::cos(f.yaw), 0, -std::sin(f.yaw)}; f.torch = true; f.torchP = eye + rt * 0.20f + vec3{0, -0.16f, 0} + look * 0.12f; RayHit h; float far = w.raycast(eye, look, 30, h) ? std::max(2.5f, h.t) : 30.f; f.torchD = normalize(eye + look * far - f.torchP); }
    // Lamps that show in the haze: the brightest near ones, each faded by how much of it can be seen from here.
    std::vector<std::pair<float, DLight>> air; auto hang = [&](vec3 p, vec3 c, float r) { vec3 d = p - eye; float l = length(d); if (l > 95) return; air.push_back({std::max(c.x, std::max(c.y, c.z)) / (3 + l) * (dot(d, look) < -3 ? 0.1f : 1.f), {p, r, c}}); };
    for (auto& l : w.lights) hang(l.p, l.c, l.r); for (auto& l : f.lights) hang(l.p, l.c * 0.3f, l.r);
    size_t n = std::min<size_t>(30, air.size()); std::partial_sort(air.begin(), air.begin() + long(n), air.end(), [](auto& a, auto& b) { return a.first > b.first; });
    for (size_t i = 0; i < n; i++) { DLight l = air[i].second; float see = 0; for (vec3 o : {vec3{0, 0, 0}, vec3{0.35f, 0.1f, 0.35f}, vec3{-0.35f, -0.1f, 0.35f}, vec3{0, 0.25f, -0.4f}}) { vec3 d = l.p + o * 0.8f - eye; float t = length(d); if (t < 0.4f || !w.occluded(eye, d / t, t - 0.3f)) see += 0.25f; } if (see > 0) { l.c = l.c * see; f.glow.push_back(l); } }
    // Eyes adapt: darker places are lifted a little, bright rooms held back.
    vec3 am[6]; w.ambientAt(eye, am); float e = 0; for (auto& a : am) e += dot(a, {0.3f, 0.55f, 0.15f}) / 6; f.exposure = clampv(std::pow(0.16f / (e + 0.012f), 0.34f), 0.72f, 2.3f) * 1.75f;
    int sky = 0; for (int i = 0; i < 9; i++) { float a = i * 0.785f; if (!w.occluded(eye, i == 8 ? vec3{0, 1, 0} : normalize(vec3{std::cos(a), 1.1f, std::sin(a)}), 60)) sky++; } f.haze = lerp(0.0004f, 0.00072f, sky / 9.f);
}

void Game::view(Frame& f, float bobScale) {
    const Player& p = pl; float amp = p.bobAmp * bobScale; vec3 r{std::cos(p.yaw), 0, -std::sin(p.yaw)};
    f.eye = p.eyePos() + vec3{0, std::fabs(std::sin(p.bob)) * 0.045f * amp - 0.02f * amp, 0} + r * (std::sin(p.bob) * 0.025f * amp);
    float s = p.shake * p.shake * 0.05f; f.yaw = p.yaw + s * std::sin(time * 57); f.pitch = clampv(p.pitch + s * std::sin(time * 71 + 2), -1.55f, 1.55f); f.roll = p.roll + s * std::sin(time * 43 + 1); sceneOnly(f);
    f.flash = p.hurtFlash > p.pickFlash ? vec3{0.75f, 0.05f, 0.03f} : vec3{1, 0.85f, 0.35f}; f.flashA = std::max(p.hurtFlash * 0.42f, p.pickFlash * 0.28f); if (p.hp <= 0) { f.flash = {0.35f, 0.01f, 0.01f}; f.flashA = std::min(0.45f, p.dead * 0.4f); f.desat = std::min(0.7f, p.dead); return; } if (p.hp < 25) f.desat = 0.35f * (1 - p.hp / 25);
    // --- hands and weapon, in camera space
    mat4 cam = mTranslate(f.eye) * mRotY(f.yaw) * mRotX(f.pitch) * mRotZ(f.roll); DynMesh& g = f.gun; g.detail = 4; g.ambient(w, f.eye); for (auto& a : g.amb) a = a * 1.7f + vec3{0.028f, 0.030f, 0.035f};
    float down = 1 - p.raise; down = down * down; float bx = std::sin(p.bob) * 0.014f * amp, by = -std::fabs(std::cos(p.bob)) * 0.012f * amp, air = clampv(p.vel.y * -0.0025f, -0.025f, 0.025f) + p.landDip * 0.12f * -1.f; mat4 sway = cam * mTranslate({bx, by + air - down * 0.42f, 0}) * mRotX(-down * 0.7f);
    GunPose q; float sf = p.sinceFire; const uint32_t shot = uint32_t(p.ammo[p.cur]) * 7919u;
    // Burning gas at the muzzle: a tongue along the barrel seen from both sides, and a ragged puff across it. Two or three frames, never the same twice.
    auto flash = [&](const mat4& mz, float len, float wid, float age) {
        DynMesh& h = f.gunAdd; Rng rr(shot + 17); float k = std::exp(-age * 34), spin = rr.range(0, 6.3f); const vec2 uv[4] = {{0, 1}, {1, 1}, {1, 0}, {0, 0}}; const vec3 c = vec3{1, 0.80f, 0.55f}; len *= rr.range(0.75f, 1.2f); wid *= rr.range(0.8f, 1.15f);
        for (int i = 0; i < 2; i++) { mat4 t = mz * mRotZ(spin + i * PI / 2); h.quad(t.pt({-wid * 0.42f, 0, len * 0.10f}), t.pt({wid * 0.42f, 0, len * 0.10f}), t.pt({wid * 0.42f, 0, -len}), t.pt({-wid * 0.42f, 0, -len}), uv, SC_FLASH + 1, c, k); }
        mat4 t = mz * mRotZ(spin * 1.7f); float w2 = wid * 0.8f; h.quad(t.pt({-w2, -w2, -len * 0.12f}), t.pt({w2, -w2, -len * 0.12f}), t.pt({w2, w2, -len * 0.12f}), t.pt({-w2, w2, -len * 0.12f}), uv, SC_FLASH, c, k);
    };
    switch (p.cur) {
    case W_BOOT: drawHands(f, sway * mTranslate({0, -0.205f, -0.46f}) * mRotX(-0.35f), W_BOOT, q, cam); break;
    case W_PISTOL: { q.slide = sf < 0.09f ? std::sin(sf / 0.09f * PI) : p.clip == 0 ? 1.f : 0.f; q.reload = p.reload > 0 ? std::sin(sat(1 - p.reload / 0.95f) * PI) : 0; float k = std::exp(-sf * 16); mat4 b = sway * mTranslate({0.095f, -0.175f - q.reload * 0.045f, -0.44f + k * 0.035f}) * mRotY(0.045f) * mRotX(0.02f + k * 0.16f + q.reload * 0.25f) * mRotZ(q.reload * -0.25f); drawWeapon(g, b, W_PISTOL, q); drawHands(f, b, W_PISTOL, q, cam); if (sf < 0.06f) flash(b * mTranslate({0, 0.074f, -0.158f}), 0.11f, 0.10f, sf); break; }
    case W_SHOTGUN: { float k = std::exp(-sf * 9); q.pump = sf > 0.3f && sf < 0.75f ? std::sin((sf - 0.3f) / 0.45f * PI) : 0; mat4 b = sway * mTranslate({0.125f, -0.215f - q.pump * 0.015f, -0.30f + k * 0.08f}) * mRotY(0.045f) * mRotX(0.035f + k * 0.13f + q.pump * 0.05f) * mRotZ(q.pump * 0.10f); q.held = true; drawBody(f, b, B_PUMPGUN); drawBody(f, b * mTranslate({0, 0, q.pump * 0.115f}), B_SLIDE); drawWeapon(g, b, W_SHOTGUN, q); drawHands(f, b, W_SHOTGUN, q, cam); if (sf < 0.07f) flash(b * mTranslate({0, 0.084f, -0.645f}), 0.24f, 0.17f, sf); break; }
    case W_CHAINGUN: { q.spin = p.spin; bool on = sf < 0.09f; float j = on ? 0.0035f : 0; mat4 b = sway * mTranslate({0.150f + j * std::sin(time * 90), -0.285f + j * std::sin(time * 117), -0.36f + (on ? 0.014f : 0)}) * mRotY(0.045f) * mRotX(0.05f); q.held = true; drawBody(f, b, B_ROTARY); drawWeapon(g, b, W_CHAINGUN, q); drawHands(f, b, W_CHAINGUN, q, cam); if (sf < 0.05f) flash(b * mTranslate({0, 0.126f, -0.615f}), 0.17f, 0.13f, sf); break; }
    case W_RPG: { float k = std::exp(-sf * 6); q.loaded = p.ammo[W_RPG] > 0 && sf > 0.45f; mat4 b = sway * mTranslate({0.190f, -0.225f - 0.03f * k, -0.37f + k * 0.13f}) * mRotY(0.05f) * mRotX(0.02f + k * 0.12f); q.held = true; drawBody(f, b, B_LAUNCHER); drawWeapon(g, b, W_RPG, q); drawHands(f, b, W_RPG, q, cam); break; }
    case W_PIPE: { float th = sat(sf / 0.32f), hide = sf < 0.32f ? std::sin(th * PI) : 0; mat4 b = sway * mTranslate({0.165f, -0.185f + hide * 0.08f, -0.44f - hide * 0.14f}) * mRotX(-0.25f - hide * 1.0f) * mRotZ(-0.15f); q.glow = 0.5f + 0.5f * std::sin(time * 6); if (p.ammo[W_PIPE] > 0 && !(sf < 0.45f && sf > 0.1f)) { drawWeapon(g, b, W_PIPE, q); drawHands(f, b, W_PIPE, q, cam); } bool armed = std::any_of(projs.begin(), projs.end(), [](const Proj& z) { return z.kind == PJ_PIPE; }); if (armed || p.press < 0.4f) { float pr = std::exp(-p.press * 14); drawDetonator(f, sway * mTranslate({-0.165f, -0.185f, -0.43f + pr * 0.02f}) * mRotY(0.25f) * mRotX(-0.2f - pr * 0.1f), pr, armed && std::fmod(time, 0.4f) < 0.2f, cam); } break; }
    case W_SHRINK: { float k = std::exp(-sf * 8); q.glow = 0.5f + 0.2f * std::sin(time * 5) + k * 2; mat4 b = sway * mTranslate({0.135f, -0.215f, -0.38f + k * 0.05f}) * mRotY(0.045f) * mRotX(0.03f + k * 0.12f) * mRotZ(k * 0.08f); q.held = true; drawBody(f, b, B_SHRINK); drawWeapon(g, b, W_SHRINK, q); drawHands(f, b, W_SHRINK, q, cam); break; }
    default: break;
    }
    if (p.kick < 0.42f) { float k = p.kick, a = k < 0.13f ? k / 0.13f : 1 - (k - 0.13f) / 0.29f; a = a * a * (3 - 2 * a); drawBoot(f, cam * mTranslate({-0.06f, -0.62f + 0.42f * a, -0.35f - 0.4f * a}) * mRotX(-0.15f + 0.2f * a) * mRotY(0.05f)); }
    // the muzzle flash also lights the weapon itself
    float glow = p.cur != W_BOOT && p.cur != W_PIPE ? std::exp(-sf * 28) : 0; if (glow > 0.02f) f.lights.push_back({f.eye + dirFromAngles(f.yaw, f.pitch) * 0.7f + r * 0.1f, 1.6f, vec3{2.0f, 1.25f, 0.5f} * glow}); if (f.lights.size() > 24) std::swap(f.lights[23], f.lights.back());
}
