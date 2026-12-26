#include "sculpt.h"
#include "world.h"
#include <array>

static uint32_t hash3(int x, int y, int z, uint32_t s) { return hash2(x + z * 7919, y - z * 6151, s + uint32_t(z) * 2654435761u); }
float noise3(vec3 p, uint32_t s) {
    int x = int(std::floor(p.x)), y = int(std::floor(p.y)), z = int(std::floor(p.z)); vec3 f{p.x - x, p.y - y, p.z - z};
    auto e = [](float t) { return t * t * (3 - 2 * t); }; f = {e(f.x), e(f.y), e(f.z)};
    auto h = [&](int i, int j, int k) { return (hash3(x + i, y + j, z + k, s) & 0xFFFFFF) * (1.0f / 16777216.0f); };
    auto face = [&](int k) { return lerp(lerp(h(0, 0, k), h(1, 0, k), f.x), lerp(h(0, 1, k), h(1, 1, k), f.x), f.y); };
    return lerp(face(0), face(1), f.z);
}
float fbm3(vec3 p, int oct, uint32_t s) { float r = 0, a = 0.5f, n = 0; for (int i = 0; i < oct; i++) { r += a * noise3(p, s + uint32_t(i) * 13); n += a; a *= 0.5f; p = p * 2.03f + vec3{3.1f, 1.7f, 5.3f}; } return r / n; }
float cloth3(vec3 p, vec3 dir, float freq, uint32_t s) {
    float w = noise3(p * (freq * 0.22f), s) * 5.5f + noise3(p * (freq * 0.6f), s + 3) * 1.6f, t = std::sin(dot(p, dir) * freq + w); t = std::sqrt(t * t + 0.05f) * 0.98f;
    return t * (0.35f + 0.65f * smooth(0.30f, 0.62f, noise3(p * (freq * 0.30f), s + 7)));
}
mat4 rigidInverse(const mat4& m) {
    // columns may carry an even scale
    mat4 r; vec3 c[3], t{m.m[12], m.m[13], m.m[14]}; for (int i = 0; i < 3; i++) { c[i] = {m.m[i * 4], m.m[i * 4 + 1], m.m[i * 4 + 2]}; c[i] = c[i] / dot(c[i], c[i]); }
    for (int i = 0; i < 3; i++) { for (int j = 0; j < 3; j++) r.m[j * 4 + i] = c[i][j]; r.m[12 + i] = -dot(c[i], t); }
    return r;
}

// ---------------------------------------------------------------- solids
using Part = Sculptor::Part;
static mat4 turn(vec3 r) { return mRotY(r.y) * mRotX(r.x) * mRotZ(r.z); }
Part& Part::cone(int bone, vec3 a, vec3 b, float r0, float r1, float k, vec3 q) {
    vec3 iq{1 / q.x, 1 / q.y, 1 / q.z}, mid = a;  // the squash is measured from a
    s.push_back({CONE, false, bone, k, mScale(iq) * mTranslate(-mid) * rigidInverse(owner->rest[size_t(bone)]), {0, 0, 0}, (b - mid) * iq, q, r0, r1, std::min(q.x, std::min(q.y, q.z))}); return *this;
}
Part& Part::ell(int bone, vec3 c, vec3 r, float k, vec3 rot) { s.push_back({ELL, false, bone, k, rigidInverse(owner->rest[size_t(bone)] * mTranslate(c) * turn(rot)), {}, {}, r, 0, 0, 1}); return *this; }
Part& Part::box(int bone, vec3 c, vec3 h, float rd, float k, vec3 rot) { rd = std::min(rd, std::min(h.x, std::min(h.y, h.z))); s.push_back({BOX, false, bone, k, rigidInverse(owner->rest[size_t(bone)] * mTranslate(c) * turn(rot)), {}, {}, h - vec3{rd, rd, rd}, rd, 0, 1}); return *this; }

static float shapeDist(const Sculptor::Shape& s, vec3 w) {
    vec3 p = s.inv.pt(w);
    switch (s.kind) {
    case Sculptor::CONE: {  // two balls and the tangent cone between them
        vec3 ba = s.b - s.a; float l2 = dot(ba, ba), rr = s.r0 - s.r1, a2 = l2 - rr * rr; if (l2 < 1e-10f || a2 < 1e-10f) return (length(p - (s.r0 >= s.r1 ? s.a : s.b)) - std::max(s.r0, s.r1)) * s.mn;
        float il2 = 1 / l2; vec3 pa = p - s.a; float y = dot(pa, ba), z = y - l2; vec3 xx = pa * l2 - ba * y; float x2 = dot(xx, xx), y2 = y * y * l2, z2 = z * z * l2, k = (rr > 0 ? 1 : rr < 0 ? -1 : 0) * rr * rr * x2;
        float d; if ((z > 0 ? 1 : -1) * a2 * z2 > k) d = std::sqrt(x2 + z2) * il2 - s.r1; else if ((y > 0 ? 1 : -1) * a2 * y2 < k) d = std::sqrt(x2 + y2) * il2 - s.r0; else d = (std::sqrt(x2 * a2 * il2) + y * rr) * il2 - s.r0; return d * s.mn; }
    case Sculptor::ELL: { vec3 a{p.x / s.q.x, p.y / s.q.y, p.z / s.q.z}, b{a.x / s.q.x, a.y / s.q.y, a.z / s.q.z}; float k0 = length(a), k1 = length(b); return k1 < 1e-6f ? -std::min(s.q.x, std::min(s.q.y, s.q.z)) : k0 * (k0 - 1) / k1; }
    default: { vec3 q{std::fabs(p.x) - s.q.x, std::fabs(p.y) - s.q.y, std::fabs(p.z) - s.q.z}; vec3 o = vmax(q, {0, 0, 0}); return length(o) + std::min(std::max(q.x, std::max(q.y, q.z)), 0.0f) - s.r0; }
    }
}
static float join(float a, float b, float k) { float h = std::max(k - std::fabs(a - b), 0.0f); return std::min(a, b) - (k > 0 ? h * h / k * 0.25f : 0); }
float Part::dist(vec3 p, const std::vector<int>* only) const {
    if (shape) return shape(p);
    float d = 1e3f; const int n = only ? int(only->size()) : int(s.size());
    for (int i = 0; i < n; i++) { const Shape& q = s[size_t(only ? (*only)[size_t(i)] : i)]; float e = shapeDist(q, p); d = q.cut ? -join(-d, e, q.k) : join(d, e, q.k); }
    return d;
}
float Part::within(vec3 p, float reach) const {
    if (shape) return shape(p);
    float d = 1e3f; const float r = reach + 2 * widest;  // a solid farther than this cannot touch the answer, not even through a blend
    for (auto& q : s) { if (!q.cut) { vec3 o = p - q.mid; float m = r + q.rad; if (dot(o, o) > m * m) continue; } float e = shapeDist(q, p); d = q.cut ? -join(-d, e, q.k) : join(d, e, q.k); }
    return d;
}
float Part::full(vec3 p, const std::vector<int>* only) const { float d = dist(p, only); if (bump && std::fabs(d) < 0.05f) d -= bump(p); return d; }
Part& Sculptor::part(int tex, float scale, float cell, float soft) { parts.push_back({tex, scale, cell, soft, {}, this, {}, {}, {}, {}, {}}); return parts.back(); }
float Sculptor::Part::away(vec3 p) const { vec3 o = vmax(vmax(lo - p, p - hi), {0, 0, 0}); return length(o); }
float Sculptor::field(vec3 p, float reach) const { float d = reach; for (auto& q : parts) if (q.away(p) < d) d = std::min(d, q.within(p, d)); return d; }

// ---------------------------------------------------------------- meshing (surface nets on a sparse grid)
void Sculptor::Part::measure() {
    lo = {1e9f, 1e9f, 1e9f}; hi = -lo; widest = 0; for (auto& q : s) widest = std::max(widest, q.k);
    for (auto& s : this->s) if (!s.cut) {
        // corners of the shape's own box, carried into the world
        mat4 f; { mat4 iv = s.inv; float a = iv.m[0], b = iv.m[4], c = iv.m[8], d = iv.m[1], e = iv.m[5], g = iv.m[9], i = iv.m[2], j = iv.m[6], k = iv.m[10], det = a * (e * k - g * j) - b * (d * k - g * i) + c * (d * j - e * i), q = 1 / det; f.m[0] = (e * k - g * j) * q; f.m[4] = (c * j - b * k) * q; f.m[8] = (b * g - c * e) * q; f.m[1] = (g * i - d * k) * q; f.m[5] = (a * k - c * i) * q; f.m[9] = (c * d - a * g) * q; f.m[2] = (d * j - e * i) * q; f.m[6] = (b * i - a * j) * q; f.m[10] = (a * e - b * d) * q; vec3 t = f.dir({iv.m[12], iv.m[13], iv.m[14]}); f.m[12] = -t.x; f.m[13] = -t.y; f.m[14] = -t.z; }
        vec3 l, u; if (s.kind == CONE) { l = vmin(s.a - vec3{s.r0, s.r0, s.r0}, s.b - vec3{s.r1, s.r1, s.r1}); u = vmax(s.a + vec3{s.r0, s.r0, s.r0}, s.b + vec3{s.r1, s.r1, s.r1}); } else { u = s.q + (s.kind == BOX ? vec3{s.r0, s.r0, s.r0} : vec3{0, 0, 0}); l = -u; }
        s.mid = f.pt((l + u) * 0.5f); s.rad = 0; for (int i = 0; i < 8; i++) { vec3 q = f.pt({i & 1 ? u.x : l.x, i & 2 ? u.y : l.y, i & 4 ? u.z : l.z}); lo = vmin(lo, q); hi = vmax(hi, q); s.rad = std::max(s.rad, length(q - s.mid)); }
    }
}
void Sculptor::mesh(const Part& pt, float h, SculptMesh& out) const {
    if (pt.s.empty()) return;
    const float pad = 0.02f + 2 * h; const vec3 lo = pt.lo - vec3{pad, pad, pad}, hi = pt.hi + vec3{pad, pad, pad};
    const int B = 8, nx = int((hi.x - lo.x) / h) / B * B + B + 1, ny = int((hi.y - lo.y) / h) / B * B + B + 1, nz = int((hi.z - lo.z) / h) / B * B + B + 1, bx = nx / B, by = ny / B, bz = nz / B;
    auto id = [&](int x, int y, int z) { return (size_t(z) * size_t(ny) + size_t(y)) * size_t(nx) + size_t(x); }; auto at = [&](int x, int y, int z) { return lo + vec3{x * h, y * h, z * h}; };
    std::vector<float> d(id(0, 0, nz), 1.0f); std::vector<int> vi(d.size(), -1); std::vector<std::vector<int>> use(size_t(bx) * size_t(by) * size_t(bz)); const float R = h * B * 0.5f * 1.7321f; float kmax = 0; for (auto& s : pt.s) kmax = std::max(kmax, s.k);
    parallelFor(bz, 1, [&](int k) { for (int j = 0; j < by; j++) for (int i = 0; i < bx; i++) {
        vec3 c = at(i * B, j * B, k * B) + vec3{R, R, R} * 0.57735f; float m = pt.dist(c); auto& u = use[(size_t(k) * size_t(by) + size_t(j)) * size_t(bx) + size_t(i)];
        const bool far = std::fabs(m) > R * 1.5f + 0.02f; if (!far) { for (size_t q = 0; q < pt.s.size(); q++) if (shapeDist(pt.s[q], c) < (pt.s[q].cut ? 0 : std::max(m, 0.0f)) + 2 * R + kmax + 0.01f) u.push_back(int(q)); }
        for (int z = k * B; z < (k + 1) * B + (k == bz - 1); z++) for (int y = j * B; y < (j + 1) * B + (j == by - 1); y++) for (int x = i * B; x < (i + 1) * B + (i == bx - 1); x++) d[id(x, y, z)] = far ? m : pt.full(at(x, y, z), &u);
    } });
    std::vector<std::array<int, 3>> cells; for (int z = 0; z + 1 < nz; z++) for (int y = 0; y + 1 < ny; y++) for (int x = 0; x + 1 < nx; x++) { bool a = d[id(x, y, z)] < 0, mixed = false; for (int c = 1; c < 8 && !mixed; c++) mixed = (d[id(x + (c & 1), y + ((c >> 1) & 1), z + (c >> 2))] < 0) != a; if (mixed) { vi[id(x, y, z)] = int(cells.size()); cells.push_back({x, y, z}); } }
    const int base = int(out.v.size()); out.v.resize(size_t(base) + cells.size()); std::vector<char> buried(cells.size());  // deep under another part, never seen
    parallelFor(int(cells.size()), 256, [&](int q) {
        auto [x, y, z] = cells[size_t(q)]; float c[8]; for (int i = 0; i < 8; i++) c[i] = d[id(x + (i & 1), y + ((i >> 1) & 1), z + (i >> 2))]; vec3 s; int n = 0;
        for (int i = 0; i < 8; i++) for (int b : {1, 2, 4}) if (!(i & b) && (c[i] < 0) != (c[i | b] < 0)) { float t = c[i] / (c[i] - c[i | b]); s += vec3{float(i & 1) + (b == 1 ? t : 0), float((i >> 1) & 1) + (b == 2 ? t : 0), float(i >> 2) + (b == 4 ? t : 0)}; n++; }
        vec3 p = at(x, y, z) + s * (h / float(n)); const auto& u = use[(size_t(std::min(z / B, bz - 1)) * size_t(by) + size_t(std::min(y / B, by - 1))) * size_t(bx) + size_t(std::min(x / B, bx - 1))]; const float e = h * 0.45f; vec3 g; float d0 = 0, lap = 0;
        for (int it = 0; it < 2; it++) { d0 = pt.full(p, &u); float a[6]; for (int i = 0; i < 6; i++) { vec3 o; o[i / 2] = i & 1 ? -e : e; a[i] = pt.full(p + o, &u); } g = {a[0] - a[1], a[2] - a[3], a[4] - a[5]}; lap = (a[0] + a[1] + a[2] + a[3] + a[4] + a[5] - 6 * d0) / (e * e); g = normalize(g); if (!it) p = p - g * clampv(d0, -h * 0.5f, h * 0.5f); }
        float bd[MAX_BONES]; for (float& f : bd) f = 1e3f; float mn = 1e3f; for (int i : u) if (!pt.s[size_t(i)].cut) { float f = shapeDist(pt.s[size_t(i)], p); float& t = bd[pt.s[size_t(i)].bone]; t = std::min(t, f); mn = std::min(mn, f); }
        std::pair<float, int> best[4] = {{0, 0}, {0, 0}, {0, 0}, {0, 0}}; for (int i = 0; i < MAX_BONES; i++) { float f = 1 - (bd[i] - mn) / pt.soft; if (f <= 0) continue; f *= f; std::pair<float, int> t{f, i}; for (auto& b : best) if (t.first > b.first) std::swap(t, b); }
        const float sum = best[0].first + best[1].first + best[2].first + best[3].first;
        // hidden for good only if what covers it hangs on the same bone: an arm at rest in front of the belly moves away later
        if (best[0].first > 0.92f * sum) for (auto& other : parts) if (&other != &pt && other.away(p) <= 0 && other.within(p, 0) < -2.5f * pt.cell) {
            float near = 1e3f; int bone = -1; for (auto& t : other.s) if (!t.cut) { float f = shapeDist(t, p); if (f < near) near = f, bone = t.bone; }
            if (bone == best[0].second) { buried[size_t(q)] = 1; break; }
        }
        SkinVert& o = out.v[size_t(base + q)]; o.p = p; o.n = g;
        // broad shape of the crease, from the smooth body
        Spot sp{p, g, 1, clampv(lap * 0.004f, -1.f, 1.f)}; float occ = buried[size_t(q)] ? 2 : 0, w = 1; if (!occ) for (float r : {0.012f, 0.03f, 0.06f, 0.11f, 0.19f}) { occ += w * clampv((r - field(p + g * r, r)) / r, 0.f, 1.f); w *= 0.72f; } sp.ao = clampv(1 - occ * 0.30f, 0.f, 1.f);
        o.ao = sp.ao; o.tex = float(pt.tex); o.scale = pt.scale; o.paint = pt.paint ? pt.paint(sp) : vec3{1, 1, 1};
        int left = 255; for (int i = 3; i >= 0; i--) { int v = i ? int(best[i].first / sum * 255) : left; left -= v; o.bone[i] = uint8_t(best[i].second); o.weight[i] = uint8_t(v); }
    });
    // one face for every grid edge that crosses the surface
    for (auto& c : cells) { int x = c[0], y = c[1], z = c[2]; bool a = d[id(x, y, z)] < 0; auto face = [&](int i0, int i1, int i2, int i3, bool flip) { if (i0 < 0 || i1 < 0 || i2 < 0 || i3 < 0) return; uint32_t q[4] = {uint32_t(base + i0), uint32_t(base + i1), uint32_t(base + i2), uint32_t(base + i3)}; if (buried[size_t(i0)] && buried[size_t(i1)] && buried[size_t(i2)] && buried[size_t(i3)]) return; if (!flip) std::swap(q[1], q[3]); out.ix.insert(out.ix.end(), {q[0], q[1], q[2], q[0], q[2], q[3]}); };
        if (y && z && a != (d[id(x + 1, y, z)] < 0)) face(vi[id(x, y, z)], vi[id(x, y - 1, z)], vi[id(x, y - 1, z - 1)], vi[id(x, y, z - 1)], a);
        if (x && z && a != (d[id(x, y + 1, z)] < 0)) face(vi[id(x, y, z)], vi[id(x, y, z - 1)], vi[id(x - 1, y, z - 1)], vi[id(x - 1, y, z)], a);
        if (x && y && a != (d[id(x, y, z + 1)] < 0)) face(vi[id(x, y, z)], vi[id(x - 1, y, z)], vi[id(x - 1, y - 1, z)], vi[id(x, y - 1, z)], a); }
}
SculptMesh Sculptor::build() {
    for (auto& p : parts) p.measure();
    SculptMesh m; m.bones = int(rest.size()); for (int i = 0; i < m.bones; i++) m.inv[i] = rigidInverse(rest[size_t(i)]); const float step[LODS] = {1.12f, 1.8f, 2.8f, 4.3f, 6.5f};
    for (int l = 0; l < LODS; l++) { m.first[l] = int(m.ix.size()); for (auto& p : parts) mesh(p, p.cell * step[l], m); m.count[l] = int(m.ix.size()) - m.first[l]; }
    std::vector<int> to(m.v.size(), -1); std::vector<SkinVert> v; for (auto& i : m.ix) { int& t = to[i]; if (t < 0) { t = int(v.size()); v.push_back(m.v[i]); } i = uint32_t(t); } m.v = std::move(v);
    return m;
}

void grow(SculptMesh& m, const Fur& f) {
    // further away fewer and wider ones, so none gets thinner than about a pixel
    static const float PART[LODS] = {1, 0.42f, 0.16f, 0, 0}, WIDE[LODS] = {1, 2.0f, 3.6f, 1, 1};
    std::vector<uint32_t> ix; ix.reserve(m.ix.size() * 5 / 4); Rng r(f.seed); auto any = [&] { return vec3{r.range(-1, 1), r.range(-1, 1), r.range(-1, 1)}; };
    for (int l = 0; l < LODS; l++) {
        const size_t i0 = size_t(m.first[l]), n = size_t(m.count[l]), from = ix.size(); ix.insert(ix.end(), m.ix.begin() + std::ptrdiff_t(i0), m.ix.begin() + std::ptrdiff_t(i0 + n));
        if (PART[l] > 0) for (size_t i = i0; i < i0 + n; i += 3) {
            const SkinVert a = m.v[m.ix[i]], b = m.v[m.ix[i + 1]], c = m.v[m.ix[i + 2]]; if (int(a.tex + 0.5f) != f.tex) continue;
            float want = length(cross(b.p - a.p, c.p - a.p)) * 0.5f * f.perM2 * PART[l]; if (f.keep) want *= f.keep(a);
            for (int k = int(want + r.f()); k > 0; k--) {
                float u = r.f(), v = r.f(); if (u + v > 1) u = 1 - u, v = 1 - v; const float w0 = 1 - u - v; SkinVert o = a; vec3 nn = normalize(a.n * w0 + b.n * u + c.n * v); if (f.out) nn = f.out(a.p * w0 + b.p * u + c.p * v, nn); const vec3 paint = (a.paint * w0 + b.paint * u + c.paint * v) * r.range(0.72f, 1.30f); const float ao = a.ao * w0 + b.ao * u + c.ao * v;
                vec3 q = a.p * w0 + b.p * u + c.p * v + nn * f.rise, t = f.flow ? f.flow(q, nn) : any(); t = normalize(t - nn * dot(t, nn) + any() * (f.mess * 1.4f)); vec3 d = normalize(t * (1 - f.lift) + nn * f.lift + any() * f.mess); if (const float off = dot(d, nn) - f.lift - f.stray; off > 0) d = normalize(d - nn * off);
                const vec3 side = normalize(cross(d, f.lift > 0.5f ? any() : nn) + any() * 0.15f), axis = normalize(any()), shade = normalize(nn + side * r.range(-0.55f, 0.55f) + d * 0.10f); const float L = f.len * r.range(0.5f, 1.4f) / f.segs, w = f.width * WIDE[l] * r.range(0.7f, 1.3f); const uint32_t base = uint32_t(m.v.size());
                for (int s = 0; s <= f.segs; s++) {
                    const float e = float(s) / f.segs; o.n = shade; o.paint = paint * lerp(f.root, f.tip, e); o.ao = lerp(ao * 0.8f, std::min(1.f, ao + 0.15f), e); const float half = w * (1 - 0.75f * e);
                    if (s < f.segs) { o.p = q - side * half; m.v.push_back(o); o.p = q + side * half; m.v.push_back(o); } else { o.p = q; m.v.push_back(o); }
                    q += d * L; d = normalize(d + (t * 0.4f - nn) * f.curl + cross(axis, d) * f.coil);
                }
                for (int s = 0; s < f.segs; s++) { const uint32_t p = base + uint32_t(s) * 2; auto tri = [&](uint32_t x, uint32_t y, uint32_t z) { for (uint32_t j : {x, y, z, x, z, y}) ix.push_back(j); }; tri(p, p + 1, p + 2); if (s + 1 < f.segs) tri(p + 1, p + 3, p + 2); }  // seen from both sides
            }
        }
        m.first[l] = int(from); m.count[l] = int(ix.size() - from);
    }
    m.ix = std::move(ix);
}
