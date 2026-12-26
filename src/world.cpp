#include "world.h"
#include <atomic>
#include <numeric>
#include <thread>

void parallelFor(int n, int chunk, const std::function<void(int)>& fn) {
    int nt = std::max(1u, std::thread::hardware_concurrency());
    std::atomic<int> next{0};
    std::vector<std::thread> ts;
    for (int t = 0; t < nt; t++) ts.emplace_back([&] {
        for (;;) { int i = next.fetch_add(chunk); if (i >= n) return; for (int k = i; k < std::min(n, i + chunk); k++) fn(k); }
    });
    for (auto& t : ts) t.join();
}

// ================================================================ Builder
void Builder::quad(vec3 a, vec3 b, vec3 c, vec3 d, int tex, const vec2* uv) {
    Quad q; q.p[0] = xf(a); q.p[1] = xf(b); q.p[2] = xf(c); q.p[3] = xf(d);
    vec3 nn = cross(q.p[1] - q.p[0], q.p[2] - q.p[0]) + cross(q.p[2] - q.p[0], q.p[3] - q.p[0]);
    q.n = normalize(nn);
    if (length(q.n) < 0.5f) return;
    if (uv) for (int i = 0; i < 4; i++) q.uv[i] = uv[i];
    else if (s.fit || tex >= SIGN_BASE) { q.uv[0] = {0, 1}; q.uv[1] = {1, 1}; q.uv[2] = {1, 0}; q.uv[3] = {0, 0}; }
    else {
        vec3 l[4] = {a, b, c, d}, n = normalize(cross(b - a, c - a) + cross(c - a, d - a));
        for (int i = 0; i < 4; i++) {
            float u, v;
            if (std::fabs(n.y) > 0.8f) { u = l[i].x; v = l[i].z * (n.y > 0 ? 1 : -1); }
            else if (std::fabs(n.x) > std::fabs(n.z)) { u = n.x > 0 ? -l[i].z : l[i].z; v = -(l[i].y - s.vy); }
            else { u = n.z > 0 ? l[i].x : -l[i].x; v = -(l[i].y - s.vy); }
            q.uv[i] = {u * s.scale, v * s.scale};
        }
    }
    q.tex = tex; q.tint = s.tint; q.mat = s.mat; q.emit = s.emit; q.dens = s.dens; q.shadow = s.shadow; q.hidden = s.hidden;
    w.quads.push_back(q);
}
void Builder::solid(vec3 a, vec3 b) {
    vec3 lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
    for (int i = 0; i < 8; i++) { vec3 p = xf({i & 1 ? a.x : b.x, i & 2 ? a.y : b.y, i & 4 ? a.z : b.z}); lo = vmin(lo, p); hi = vmax(hi, p); }
    w.solids.push_back({lo, hi}); w.solidExact.push_back(0);
}
void Builder::box(vec3 a, vec3 b, Faces f) {
    vec3 l = vmin(a, b), h = vmax(a, b);
    if (h.x - l.x < 1e-4f || h.y - l.y < 1e-4f || h.z - l.z < 1e-4f) return;
    if (s.solid) {
        solid(l, h);
        float q = yaw / (PI / 2);
        w.solidExact.back() = s.shadow && std::fabs(q - std::round(q)) < 1e-3f;
    }
    if (!(s.skip & SKIP_PX) && f.px >= 0) quad({h.x, l.y, h.z}, {h.x, l.y, l.z}, {h.x, h.y, l.z}, {h.x, h.y, h.z}, f.px);
    if (!(s.skip & SKIP_NX) && f.nx >= 0) quad({l.x, l.y, l.z}, {l.x, l.y, h.z}, {l.x, h.y, h.z}, {l.x, h.y, l.z}, f.nx);
    if (!(s.skip & SKIP_PZ) && f.pz >= 0) quad({l.x, l.y, h.z}, {h.x, l.y, h.z}, {h.x, h.y, h.z}, {l.x, h.y, h.z}, f.pz);
    if (!(s.skip & SKIP_NZ) && f.nz >= 0) quad({h.x, l.y, l.z}, {l.x, l.y, l.z}, {l.x, h.y, l.z}, {h.x, h.y, l.z}, f.nz);
    if (!(s.skip & SKIP_PY) && f.py >= 0) quad({l.x, h.y, h.z}, {h.x, h.y, h.z}, {h.x, h.y, l.z}, {l.x, h.y, l.z}, f.py);
    if (!(s.skip & SKIP_NY) && f.ny >= 0) quad({l.x, l.y, l.z}, {h.x, l.y, l.z}, {h.x, l.y, h.z}, {l.x, l.y, h.z}, f.ny);
}
void Builder::cyl(vec3 base, float r0, float r1, float h, int n, int side, int cap, bool collide) {
    auto ring = [&](int i, float r, float y) { float a = 2 * PI * (i % n) / n; return vec3{base.x + r * std::cos(a), y, base.z - r * std::sin(a)}; };
    float len = 2 * PI * std::max(r0, r1);
    for (int i = 0; i < n; i++) {
        vec2 uv[4]; float u0 = i / float(n), u1 = (i + 1) / float(n), rep = s.fit ? 1 : std::max(1.0f, std::round(len * s.scale)), vr = s.fit ? 1 : h * s.scale;
        uv[0] = {u0 * rep, vr}; uv[1] = {u1 * rep, vr}; uv[2] = {u1 * rep, 0}; uv[3] = {u0 * rep, 0};
        const size_t had = w.quads.size(); quad(ring(i, r0, base.y), ring(i + 1, r0, base.y), ring(i + 1, r1, base.y + h), ring(i, r1, base.y + h), side, uv); size_t made = w.quads.size() - had;
        if (made && n > 4) { Quad& q = w.quads.back(); q.round = true; const float sl = h > 1e-4f ? (r0 - r1) / h : 0; for (int k = 0; k < 4; k++) { float a = 2 * PI * ((k == 0 || k == 3 ? i : i + 1) % n) / n; q.vn[k] = xd(normalize(vec3{std::cos(a), sl, -std::sin(a)})); } }
    }
    if (cap >= 0) for (int i = 0; i < n; i += 2) {
        auto cuv = [&](int k) { float a = 2 * PI * (k % n) / n; return vec2{0.5f + 0.5f * std::cos(a), 0.5f + 0.5f * std::sin(a)}; };
        vec2 uv[4] = {{0.5f, 0.5f}, cuv(i), cuv(i + 1), cuv(i + 2)};
        if (r1 > 0.01f) quad({base.x, base.y + h, base.z}, ring(i, r1, base.y + h), ring(i + 1, r1, base.y + h), ring(i + 2, r1, base.y + h), cap, uv);
        vec2 uw[4] = {{0.5f, 0.5f}, cuv(i + 2), cuv(i + 1), cuv(i)};
        if (r0 > 0.01f) quad(base, ring(i + 2, r0, base.y), ring(i + 1, r0, base.y), ring(i, r0, base.y), cap, uw);
    }
    if (collide) { float r = std::max(r0, r1) * 0.88f; solid({base.x - r, base.y, base.z - r}, {base.x + r, base.y + h, base.z + r}); }
}
void Builder::slab(float x0, float z0, float x1, float z1, float y0, float y1, Faces f, const std::vector<Rect>& holes) {
    std::vector<float> zs{z0, z1};
    for (auto& h : holes) { if (h.z0 > z0 && h.z0 < z1) zs.push_back(h.z0); if (h.z1 > z0 && h.z1 < z1) zs.push_back(h.z1); }
    std::sort(zs.begin(), zs.end());
    for (size_t i = 0; i + 1 < zs.size(); i++) {
        float a = zs[i], b = zs[i + 1], m = (a + b) / 2;
        if (b - a < 1e-3f) continue;
        std::vector<std::pair<float, float>> cut;
        for (auto& h : holes) if (h.z0 < m && h.z1 > m) cut.push_back({h.x0, h.x1});
        std::sort(cut.begin(), cut.end());
        float x = x0;
        for (auto& c : cut) { if (c.first > x) box({x, y0, a}, {c.first, y1, b}, f); x = std::max(x, c.second); }
        if (x < x1) box({x, y0, a}, {x1, y1, b}, f);
    }
}
void Builder::wall(char axis, float c, float a0, float a1, float y0, float y1, float th, int neg, int pos, std::vector<Opening> ops, int trim) {
    std::sort(ops.begin(), ops.end(), [](const Opening& a, const Opening& b) { return a.a < b.a; });
    auto P = [&](float a, float y, float t) { return axis == 'x' ? vec3{a, y, c + t} : vec3{c + t, y, a}; };
    Faces f = axis == 'x' ? Faces{trim, trim, trim, trim, pos, neg} : Faces{pos, neg, trim, trim, trim, trim};
    float h = th / 2, cur = a0;
    float vyOld = s.vy; s.vy = y0;
    auto skirt = [&](float a, float b2) { // a board along the foot of painted and papered walls
        const float foot = y0 < 0.19f && y0 > -0.01f ? 0.18f : y0; if (b2 - a < 0.05f || y1 - y0 < 1.8f) return;
        for (int k = 0; k < 2; k++) { const int t = k ? pos : neg; const bool paper = t == T_WALLPAPER || t == T_WALLPAPER2; if (!paper && t != T_PLASTER) continue; Scope sc(*this); s.solid = false; s.shadow = false; s.scale = 1; s.tint = paper ? vec3{0.8f, 0.8f, 0.8f} : vec3{1, 1, 1}; const float q = k ? 1.f : -1.f, i = q * h, u = q * (h + 0.022f), v = q * (h + 0.012f); box(P(a, foot, std::min(i, u)), P(b2, foot + 0.095f, std::max(i, u)), paper ? T_WOOD_DARK : T_PLASTIC_BLACK); if (paper) box(P(a, foot + 0.095f, std::min(i, v)), P(b2, foot + 0.12f, std::max(i, v)), T_WOOD_DARK); } };
    { float at = a0; for (auto& o : ops) { if (o.y0 < std::max(y0, 0.18f) + 0.2f) { skirt(at, o.a); at = o.b; } } skirt(at, a1); }
    for (auto& o : ops) {
        if (o.a > cur) box(P(cur, y0, -h), P(o.a, y1, h), f);
        if (o.y1 < y1) box(P(o.a, o.y1, -h), P(o.b, y1, h), f);
        if (o.y0 > y0) box(P(o.a, y0, -h), P(o.b, o.y0, h), f);
        cur = o.b;
        auto frame = [&](int tex, float t, float d) {
            Scope sc(*this); s.solid = false; s.scale = 1;
            box(P(o.a, o.y0, -d), P(o.a + t, o.y1, d), tex); box(P(o.b - t, o.y0, -d), P(o.b, o.y1, d), tex);
            box(P(o.a + t, o.y1 - t, -d), P(o.b - t, o.y1, d), tex);
        };
        auto world = [&](vec3 a, vec3 b) { vec3 p = xf(a), q = xf(b); return AABB{vmin(p, q), vmax(p, q)}; };
        bool swap = std::fabs(std::sin(yaw)) > 0.7f; char wa = swap ? (axis == 'x' ? 'z' : 'x') : axis;
        switch (o.kind) {
        case O_GLASS: {
            frame(T_METAL_DARK, 0.06f, h + 0.02f);
            { Scope sc(*this); s.solid = false; box(P(o.a, o.y0, -h - 0.03f), P(o.b, o.y0 + 0.05f, h + 0.03f), T_METAL_DARK); }
            int n = std::max(1, int(std::round((o.b - o.a) / 2.2f))); float st = (o.b - o.a) / n;
            for (int i = 0; i < n; i++) {
                w.glass.push_back({world(P(o.a + i * st, o.y0 + 0.05f, -0.03f), P(o.a + (i + 1) * st, o.y1 - 0.05f, 0.03f))});
                if (i) { Scope sc(*this); s.solid = false; box(P(o.a + i * st - 0.03f, o.y0, -0.05f), P(o.a + i * st + 0.03f, o.y1, 0.05f), T_METAL_DARK); }
            }
            break; }
        case O_HINGE: case O_AUTO: case O_SLIDE: case O_LOCKED:
            frame(o.kind == O_AUTO ? T_METAL_DARK : T_WOOD_DARK, 0.07f, h + 0.03f);
            w.doors.push_back({world(P(o.a + 0.07f, o.y0, -0.05f), P(o.b - 0.07f, o.y1 - 0.07f, 0.05f)), wa,
                               o.kind == O_HINGE ? DK_HINGE : o.kind == O_AUTO ? DK_AUTO : o.kind == O_SLIDE ? DK_SLIDE : DK_LOCKED, o.key, o.tex, o.tint});
            break;
        case O_WINDOW: {
            Scope sc(*this); s.fit = true; s.solid = true; s.shadow = true;
            Faces g = axis == 'x' ? Faces{trim, trim, trim, trim, T_WINDOW_FAKE, T_WINDOW_FAKE} : Faces{T_WINDOW_FAKE, T_WINDOW_FAKE, trim, trim, trim, trim};
            box(P(o.a, o.y0, -h + 0.12f), P(o.b, o.y1, h - 0.12f), g);
            break; }
        default: break;
        }
    }
    if (cur < a1) box(P(cur, y0, -h), P(a1, y1, h), f);
    s.vy = vyOld;
}
void Builder::stairs(vec3 p, vec3 d, float width, float rise, float run, int n, Faces f, float thick) {
    vec3 side{-d.z, 0, d.x};
    for (int i = 0; i < n; i++) {
        vec3 a = p + d * (run * i) - side * (width / 2), b = p + d * (run * (i + 1)) + side * (width / 2);
        a.y = p.y + rise * (i + 1) - std::max(thick, rise); b.y = p.y + rise * (i + 1);
        if (thick > 50) a.y = p.y;
        box(a, b, f);
    }
}
void Builder::sign(vec3 c, float width, float height, vec3 facing, int tex, float depth, float emit) {
    Scope sc(*this); s.solid = false; s.scale = 1;
    vec3 r = normalize(cross({0, 1, 0}, facing)), u{0, 1, 0};
    vec3 a = c - r * (width / 2) - u * (height / 2) - facing * (depth / 2), b = c + r * (width / 2) + u * (height / 2) + facing * (depth / 2);
    if (depth > 0.001f) box(a, b, T_METAL_DARK);
    vec3 f = facing * (depth / 2 + 0.012f), hr = r * (width / 2 - 0.02f), hu = u * (height / 2 - 0.02f);
    vec2 uv[4] = {{0, 1}, {1, 1}, {1, 0}, {0, 0}};
    s.shadow = false; s.emit = emit;
    quad(c + f - hr - hu, c + f + hr - hu, c + f + hr + hu, c + f - hr + hu, tex, uv);
}
void Builder::decal(vec3 c, float width, float depth, float rot, int tex) {
    Scope sc(*this, c, rot); s.shadow = false; s.solid = false; s.fit = true;
    float x = width / 2, z = depth / 2;
    quad({-x, 0, z}, {x, 0, z}, {x, 0, -z}, {-x, 0, -z}, tex);
}

// ================================================================ Collision
constexpr float CELL = 2.0f, GRID0 = -170.0f; constexpr int GRIDN = 170;
int World::cellIndex(float x, float z) const {
    int i = clampv(int((x - GRID0) / CELL), 0, GRIDN - 1), k = clampv(int((z - GRID0) / CELL), 0, GRIDN - 1);
    return k * GRIDN + i;
}
void World::buildCollision() {
    cells.assign(GRIDN * GRIDN, {});
    for (size_t s = 0; s < solids.size(); s++) {
        auto& b = solids[s];
        int x0 = clampv(int((b.lo.x - GRID0) / CELL), 0, GRIDN - 1), x1 = clampv(int((b.hi.x - GRID0) / CELL), 0, GRIDN - 1);
        int z0 = clampv(int((b.lo.z - GRID0) / CELL), 0, GRIDN - 1), z1 = clampv(int((b.hi.z - GRID0) / CELL), 0, GRIDN - 1);
        for (int z = z0; z <= z1; z++) for (int x = x0; x <= x1; x++) cells[z * GRIDN + x].push_back(int(s));
    }
}
bool World::insideSolid(vec3 p) const {
    for (int i : cells[cellIndex(p.x, p.z)]) if (solidExact[i] && solids[i].contains(p)) return true;
    return false;
}
void World::nearSolids(const AABB& b, std::vector<AABB>& out) const {
    out.clear();
    int x0 = clampv(int((b.lo.x - GRID0) / CELL), 0, GRIDN - 1), x1 = clampv(int((b.hi.x - GRID0) / CELL), 0, GRIDN - 1);
    int z0 = clampv(int((b.lo.z - GRID0) / CELL), 0, GRIDN - 1), z1 = clampv(int((b.hi.z - GRID0) / CELL), 0, GRIDN - 1);
    for (int z = z0; z <= z1; z++) for (int x = x0; x <= x1; x++) for (int i : cells[z * GRIDN + x]) if (solids[i].overlaps(b)) out.push_back(solids[i]);
    for (auto& d : dyn) if (d.overlaps(b)) out.push_back(d);
}
bool World::boxBlocked(const AABB& b) const { thread_local std::vector<AABB> tmp; nearSolids(b, tmp); return !tmp.empty(); }

MoveResult World::move(vec3& pos, float r, float h, vec3 d, float step, bool snapDown) const {
    MoveResult res; thread_local std::vector<AABB> c;
    const float E = 0.002f;
    AABB sweep{{pos.x - r - std::fabs(d.x) - 0.05f, pos.y - std::fabs(d.y) - step - 0.05f, pos.z - r - std::fabs(d.z) - 0.05f},
               {pos.x + r + std::fabs(d.x) + 0.05f, pos.y + h + std::fabs(d.y) + step + 0.05f, pos.z + r + std::fabs(d.z) + 0.05f}};
    nearSolids(sweep, c);
    auto boxAt = [&](vec3 p) { return AABB{{p.x - r, p.y, p.z - r}, {p.x + r, p.y + h, p.z + r}}; };
    auto free = [&](vec3 p) { AABB b = boxAt(p); for (auto& s : c) if (s.overlaps(b)) return false; return true; };
    // Pop out of anything we already overlap (closing doors, lifts).
    for (int it = 0; it < 3; it++) {
        AABB b = boxAt(pos); bool any = false;
        for (auto& s : c) if (s.overlaps(b)) {
            float px = std::min(s.hi.x - b.lo.x, b.hi.x - s.lo.x), pz = std::min(s.hi.z - b.lo.z, b.hi.z - s.lo.z), up = s.hi.y - b.lo.y;
            if (up <= step + 0.3f && up < std::min(px, pz) + 0.3f) { pos.y = s.hi.y + E; res.ground = true; }
            else if (px < pz) pos.x += (s.hi.x - b.lo.x < b.hi.x - s.lo.x ? 1 : -1) * (px + E);
            else pos.z += (s.hi.z - b.lo.z < b.hi.z - s.lo.z ? 1 : -1) * (pz + E);
            any = true; break;
        }
        if (!any) break;
    }
    for (int k = 0; k < 2; k++) {
        int ax = k == 0 ? 0 : 2;
        if (std::fabs(d[ax]) < 1e-7f) continue;
        vec3 np = pos; np[ax] += d[ax];
        AABB b = boxAt(np); float top = -1e9f, lim = np[ax]; bool hit = false;
        for (auto& s : c) if (s.overlaps(b)) { hit = true; top = std::max(top, s.hi.y); lim = d[ax] > 0 ? std::min(lim, s.lo[ax] - r - E) : std::max(lim, s.hi[ax] + r + E); }
        if (!hit) { pos = np; continue; }
        if (step > 0 && top - pos.y <= step) {
            vec3 up = np; up.y = top + E; vec3 lift = pos; lift.y = up.y;
            if (free(up) && free(lift)) { res.stepped += up.y - pos.y; pos = up; res.ground = true; continue; }
        }
        pos[ax] = (d[ax] > 0 ? std::max(lim, std::min(pos[ax], np[ax])) : std::min(lim, std::max(pos[ax], np[ax])));
        res.wall = true;
    }
    {
        vec3 np = pos; np.y += d.y; AABB b = boxAt(np);
        if (d.y <= 0) {
            float top = -1e9f; for (auto& s : c) if (s.overlaps(b)) top = std::max(top, s.hi.y);
            if (top > -1e8f) { np.y = std::min(pos.y, top + E); res.ground = true; }
        } else {
            float bot = 1e9f; for (auto& s : c) if (s.overlaps(b)) bot = std::min(bot, s.lo.y);
            if (bot < 1e8f) { np.y = std::max(pos.y, bot - h - E); res.ceil = true; }
        }
        pos = np;
    }
    if (snapDown && !res.ground && d.y <= 0) {
        AABB b = boxAt(pos); b.lo.y -= step; float top = -1e9f;
        for (auto& s : c) if (s.overlaps(b) && s.hi.y <= pos.y + E) top = std::max(top, s.hi.y);
        if (top > -1e8f) { res.stepped -= pos.y - top; pos.y = top + E; res.ground = true; }
    }
    return res;
}

// ================================================================ BVH
void World::buildBVH() {
    fast.resize(quads.size()); order.clear(); nodes.clear();
    std::vector<vec3> lo(quads.size()), hi(quads.size()), mid(quads.size());
    for (size_t i = 0; i < quads.size(); i++) {
        auto& q = quads[i]; auto& f = fast[i];
        f.n = q.n; f.d = dot(q.n, (q.p[0] + q.p[1] + q.p[2] + q.p[3]) * 0.25f);
        lo[i] = hi[i] = q.p[0];
        for (int k = 0; k < 4; k++) {
            vec3 e = q.p[(k + 1) % 4] - q.p[k]; f.e[k] = cross(q.n, e); f.ed[k] = dot(f.e[k], q.p[k]);
            lo[i] = vmin(lo[i], q.p[k]); hi[i] = vmax(hi[i], q.p[k]);
        }
        mid[i] = (lo[i] + hi[i]) * 0.5f;
        if (q.shadow) order.push_back(int(i));
    }
    nodes.reserve(order.size() * 2 + 2);
    struct Job { int node, a, b; };
    nodes.push_back({}); std::vector<Job> st{{0, 0, int(order.size())}};
    while (!st.empty()) {
        Job j = st.back(); st.pop_back();
        vec3 L{1e9f, 1e9f, 1e9f}, H{-1e9f, -1e9f, -1e9f}, cl = L, ch = H;
        for (int i = j.a; i < j.b; i++) { int q = order[i]; L = vmin(L, lo[q]); H = vmax(H, hi[q]); cl = vmin(cl, mid[q]); ch = vmax(ch, mid[q]); }
        nodes[j.node].lo = L - vec3{1e-3f, 1e-3f, 1e-3f}; nodes[j.node].hi = H + vec3{1e-3f, 1e-3f, 1e-3f};
        int n = j.b - j.a; int bestAx = -1, bestB = 0; float best = 1e30f;
        const int B = 16;
        auto area = [](vec3 a, vec3 b) { vec3 d = b - a; return d.x * d.y + d.y * d.z + d.z * d.x; };
        if (n > 4) for (int ax = 0; ax < 3; ax++) {
            float ext = ch[ax] - cl[ax]; if (ext < 1e-4f) continue;
            vec3 bl[B], bh[B]; int bc[B] = {0};
            for (int i = 0; i < B; i++) { bl[i] = {1e9f, 1e9f, 1e9f}; bh[i] = {-1e9f, -1e9f, -1e9f}; }
            for (int i = j.a; i < j.b; i++) { int q = order[i], k = std::min(B - 1, int((mid[q][ax] - cl[ax]) / ext * B)); bc[k]++; bl[k] = vmin(bl[k], lo[q]); bh[k] = vmax(bh[k], hi[q]); }
            float ra[B]; int rc[B]; vec3 a{1e9f, 1e9f, 1e9f}, b{-1e9f, -1e9f, -1e9f}; int c = 0;
            for (int i = B - 1; i > 0; i--) { if (bc[i]) { a = vmin(a, bl[i]); b = vmax(b, bh[i]); } c += bc[i]; ra[i] = c ? area(a, b) : 0; rc[i] = c; }
            a = {1e9f, 1e9f, 1e9f}; b = {-1e9f, -1e9f, -1e9f}; c = 0;
            for (int i = 0; i < B - 1; i++) { if (bc[i]) { a = vmin(a, bl[i]); b = vmax(b, bh[i]); } c += bc[i]; if (!c || !rc[i + 1]) continue; float cost = area(a, b) * c + ra[i + 1] * rc[i + 1]; if (cost < best) { best = cost; bestAx = ax; bestB = i; } }
        }
        if (bestAx < 0) { nodes[j.node].left = j.a; nodes[j.node].count = n; continue; }
        float ext = ch[bestAx] - cl[bestAx];
        auto m = std::partition(order.begin() + j.a, order.begin() + j.b, [&](int q) { return std::min(B - 1, int((mid[q][bestAx] - cl[bestAx]) / ext * B)) <= bestB; });
        int k = int(m - order.begin()), l = int(nodes.size());
        nodes.push_back({}); nodes.push_back({});
        nodes[j.node].left = l; nodes[j.node].count = 0;
        st.push_back({l, j.a, k}); st.push_back({l + 1, k, j.b});
    }
}
static inline bool slab(const vec3& o, const vec3& inv, const vec3& lo, const vec3& hi, float maxT, float& tn) {
    float a = (lo.x - o.x) * inv.x, b = (hi.x - o.x) * inv.x, t0 = std::min(a, b), t1 = std::max(a, b);
    a = (lo.y - o.y) * inv.y; b = (hi.y - o.y) * inv.y; t0 = std::max(t0, std::min(a, b)); t1 = std::min(t1, std::max(a, b));
    a = (lo.z - o.z) * inv.z; b = (hi.z - o.z) * inv.z; t0 = std::max(t0, std::min(a, b)); t1 = std::min(t1, std::max(a, b));
    tn = t0; return t1 >= std::max(t0, 0.0f) && t0 < maxT;
}
static inline vec3 safeInv(vec3 d) { auto f = [](float v) { return 1.0f / (std::fabs(v) < 1e-8f ? (v < 0 ? -1e-8f : 1e-8f) : v); }; return {f(d.x), f(d.y), f(d.z)}; }
bool World::raycast(vec3 o, vec3 d, float maxT, RayHit& h) const {
    if (nodes.empty()) return false;
    vec3 inv = safeInv(d); int st[64], sp = 0, best = -1; st[sp++] = 0; float t;
    while (sp) {
        const Node& n = nodes[st[--sp]];
        if (!::slab(o, inv, n.lo, n.hi, maxT, t)) continue;
        if (n.count) {
            for (int i = n.left; i < n.left + n.count; i++) {
                const FastQuad& f = fast[order[i]]; float dn = dot(f.n, d);
                if (std::fabs(dn) < 1e-9f) continue;
                float tt = (f.d - dot(f.n, o)) / dn; if (tt <= 1e-4f || tt >= maxT) continue;
                vec3 p = o + d * tt; bool in = true;
                for (int k = 0; k < 4 && in; k++) in = dot(f.e[k], p) >= f.ed[k] - 1e-4f;
                if (in) { maxT = tt; best = order[i]; }
            }
        } else {
            float ta, tb; bool a = ::slab(o, inv, nodes[n.left].lo, nodes[n.left].hi, maxT, ta), b = ::slab(o, inv, nodes[n.left + 1].lo, nodes[n.left + 1].hi, maxT, tb);
            if (a && b) { if (ta < tb) { st[sp++] = n.left + 1; st[sp++] = n.left; } else { st[sp++] = n.left; st[sp++] = n.left + 1; } }
            else if (a) st[sp++] = n.left; else if (b) st[sp++] = n.left + 1;
        }
    }
    if (best < 0) return false;
    h.t = maxT; h.quad = best; h.n = quads[best].n; if (dot(h.n, d) > 0) h.n = -h.n;
    return true;
}
bool World::occluded(vec3 o, vec3 d, float maxT) const {
    if (nodes.empty()) return false;
    vec3 inv = safeInv(d); int st[64], sp = 0; st[sp++] = 0; float t;
    while (sp) {
        const Node& n = nodes[st[--sp]];
        if (!::slab(o, inv, n.lo, n.hi, maxT, t)) continue;
        if (!n.count) { st[sp++] = n.left; st[sp++] = n.left + 1; continue; }
        for (int i = n.left; i < n.left + n.count; i++) {
            const FastQuad& f = fast[order[i]]; float dn = dot(f.n, d);
            if (std::fabs(dn) < 1e-9f) continue;
            float tt = (f.d - dot(f.n, o)) / dn; if (tt <= 1e-3f || tt >= maxT) continue;
            vec3 p = o + d * tt; bool in = true;
            for (int k = 0; k < 4 && in; k++) in = dot(f.e[k], p) >= f.ed[k] - 1e-4f;
            if (in) return true;
        }
    }
    return false;
}

// ================================================================ Navigation
void World::buildNav(const std::vector<AABB>& extra) {
    nav.clear(); navHead.assign(NAV_NX * NAV_NZ, -1); navCount.assign(NAV_NX * NAV_NZ, 0);
    const float R = 0.3f, H = 1.75f;
    std::vector<AABB> c; auto keep = dyn; dyn = extra;
    for (int z = 0; z < NAV_NZ; z++) for (int x = 0; x < NAV_NX; x++) {
        float px = NAV_X0 + (x + 0.5f) * NAV_CELL, pz = NAV_Z0 + (z + 0.5f) * NAV_CELL;
        nearSolids({{px - R, -20, pz - R}, {px + R, 60, pz + R}}, c);
        std::vector<float> tops; for (auto& b : c) tops.push_back(b.hi.y);
        std::sort(tops.begin(), tops.end());
        int col = z * NAV_NX + x; float last = -1e9f;
        for (float t : tops) {
            if (t - last < 0.05f || t > 45) continue;
            bool ok = true; for (auto& b : c) if (b.lo.y < t + H && b.hi.y > t + 0.02f) { ok = false; break; }
            if (!ok) continue;
            last = t; if (navHead[col] < 0) navHead[col] = int(nav.size());
            navCount[col]++; NavNode n; n.y = t; n.x = int16_t(x); n.z = int16_t(z); for (int& q : n.nb) q = -1; nav.push_back(n);
        }
    }
    dyn = keep;
    static const int DX[8] = {1, -1, 0, 0, 1, 1, -1, -1}, DZ[8] = {0, 0, 1, -1, 1, -1, 1, -1};
    auto find = [&](int x, int z, float y) {
        if (x < 0 || z < 0 || x >= NAV_NX || z >= NAV_NZ) return -1;
        int col = z * NAV_NX + x, h = navHead[col]; if (h < 0) return -1;
        for (int i = 0; i < navCount[col]; i++) if (std::fabs(nav[h + i].y - y) <= 0.56f) return h + i;
        return -1;
    };
    for (auto& n : nav) for (int k = 0; k < 4; k++) n.nb[k] = find(n.x + DX[k], n.z + DZ[k], n.y);
    for (auto& n : nav) for (int k = 4; k < 8; k++) {
        int a = find(n.x + DX[k], n.z, n.y), b = find(n.x, n.z + DZ[k], n.y);
        if (a >= 0 && b >= 0) n.nb[k] = find(n.x + DX[k], n.z + DZ[k], n.y);
    }
    navDist.assign(nav.size(), 1e9f);
}
vec3 World::navPos(int i) const { return {NAV_X0 + (nav[i].x + 0.5f) * NAV_CELL, nav[i].y, NAV_Z0 + (nav[i].z + 0.5f) * NAV_CELL}; }
int World::navAt(vec3 p, float tol) const {
    int x = int((p.x - NAV_X0) / NAV_CELL), z = int((p.z - NAV_Z0) / NAV_CELL);
    for (int ring = 1; ring <= 3; ring++) {  // widen the search only when standing somewhere tight
        int best = -1; float bd = 1e9f;
        for (int dz = -ring; dz <= ring; dz++) for (int dx = -ring; dx <= ring; dx++) {
            int a = x + dx, b = z + dz; if (a < 0 || b < 0 || a >= NAV_NX || b >= NAV_NZ) continue;
            int h = navHead[b * NAV_NX + a]; if (h < 0) continue;
            for (int i = 0; i < navCount[b * NAV_NX + a]; i++) {
                float dy = std::fabs(nav[h + i].y - p.y); if (dy > tol) continue;
                vec3 q = navPos(h + i); float d = dy * 2 + std::fabs(q.x - p.x) + std::fabs(q.z - p.z);
                if (d < bd) { bd = d; best = h + i; }
            }
        }
        if (best >= 0) return best;
    }
    return -1;
}
void World::flood(vec3 from, float maxDist, std::vector<float>& dist, const std::vector<AABB>* blocked) const {
    dist.assign(nav.size(), 1e9f);
    int s = navAt(from, 3.0f); if (s < 0) return;
    // Two bucketed frontiers keep straight and diagonal steps close to true distance.
    std::vector<int> cur{s}, nxt; dist[s] = 0;
    while (!cur.empty()) {
        nxt.clear();
        for (int i : cur) {
            float d = dist[i]; if (d > maxDist) continue;
            for (int k = 0; k < 8; k++) {
                int j = nav[i].nb[k]; if (j < 0) continue;
                float nd = d + (k < 4 ? NAV_CELL : NAV_CELL * 1.4142f);
                if (nd < dist[j] - 1e-3f) {
                    if (blocked) { vec3 p = navPos(j); p.y += 0.8f; bool b = false; for (auto& a : *blocked) if (a.contains(p)) { b = true; break; } if (b) continue; }
                    dist[j] = nd; nxt.push_back(j);
                }
            }
        }
        cur.swap(nxt);
    }
}
