// Light baking: soft-shadowed lamps, moon, sky light and two bounces, traced on all cores.
#include "world.h"
#include <atomic>

const vec3 SUN_DIR = normalize({0.90f, 0.33f, 0.03f});  // the moon, low over the end of the boulevard
const vec3 SUN_COLOR{0.11f, 0.15f, 0.235f};

// Keep in step with sky() in shaders.h.
vec3 skyColor(vec3 d) {
    float h = std::max(d.y, 0.0f), s = std::max(dot(d, SUN_DIR), 0.0f), l = std::sqrt(d.x * d.x + d.z * d.z) + 1e-5f, az = (d.x * 0.894f - d.z * 0.447f) / l * 0.5f + 0.5f; az *= az;
    vec3 hor = lerp(vec3{0.026f, 0.027f, 0.040f}, vec3{0.105f, 0.060f, 0.036f}, az);
    vec3 c = lerp(hor, vec3{0.013f, 0.016f, 0.030f}, smooth(0, 0.34f, h)); c = lerp(c, vec3{0.005f, 0.007f, 0.017f}, smooth(0.25f, 0.9f, h));
    c += vec3{0.10f, 0.12f, 0.16f} * std::pow(s, 40.0f);
    if (d.y < 0) c = lerp(hor * 0.5f, vec3{0.006f, 0.006f, 0.008f}, smooth(0, 0.2f, -d.y));
    return c;
}

namespace {
constexpr uint32_t BAKE_VERSION = 28;
constexpr float SKY_BOOST = 2.8f;
const vec3 FLOOR{0.0200f, 0.0222f, 0.0300f};  // the darkest anything gets, so black corners stay readable

uint32_t packRGB9E5(vec3 c) {
    float m = std::max({c.x, c.y, c.z, 1e-9f}); m = std::min(m, 65000.0f);
    int e = std::max(-16, int(std::floor(std::log2(m)))) + 1 + 15; e = clampv(e, 0, 31);
    float d = std::pow(2.0f, float(e - 15 - 9));
    if (int(m / d + 0.5f) == 512) { d *= 2; e++; }
    auto q = [&](float v) { return uint32_t(clampv(int(std::max(v, 0.0f) / d + 0.5f), 0, 511)); };
    return q(c.x) | q(c.y) << 9 | q(c.z) << 18 | uint32_t(e) << 27;
}
struct Hash { uint64_t h = 1469598103934665603ull; void add(const void* p, size_t n) { auto b = (const uint8_t*)p; for (size_t i = 0; i < n; i++) { h ^= b[i]; h *= 1099511628211ull; } } template <class T> void v(const T& x) { add(&x, sizeof x); } };
void basis(vec3 n, vec3& a, vec3& b) { a = normalize(cross(std::fabs(n.y) > 0.9f ? vec3{1, 0, 0} : vec3{0, 1, 0}, n)); b = cross(n, a); }
float lum(vec3 c) { return c.x * 0.3f + c.y * 0.55f + c.z * 0.15f; }
float attenuate(float d2, float r) { float k = d2 / (r * r); if (k >= 1) return 0; k = 1 - k * k; return k * k / (d2 + 0.6f); }
}  // namespace

// Where two faces lie in one plane, the graphics chip shows now one, now the other. The plainer or larger of the two sinks in by a hair.
int World::settle(bool move) {
    struct Row { int64_t key; float u0; int i; }; std::vector<Row> rows; const int n = int(quads.size()); std::vector<vec3> lo(static_cast<size_t>(n)), hi(static_cast<size_t>(n)); std::vector<float> area(static_cast<size_t>(n));
    for (int i = 0; i < n; i++) {
        const Quad& q = quads[size_t(i)]; if (q.round || q.hidden) continue; int ax = 0; while (ax < 3 && std::fabs((&q.n.x)[ax]) < 0.9999f) ax++; if (ax == 3) continue;
        vec3 a = q.p[0], b = a; for (auto& p : q.p) { a = vmin(a, p); b = vmax(b, p); } lo[size_t(i)] = a; hi[size_t(i)] = b; area[size_t(i)] = length(cross(q.p[1] - q.p[0], q.p[3] - q.p[0]));
        rows.push_back({int64_t(std::floor((&a.x)[ax] * 50)) * 8 + ax * 2 + ((&q.n.x)[ax] > 0), (&a.x)[(ax + 1) % 3], i});  // slices of 2 cm
    }
    std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.key != b.key ? a.key < b.key : a.u0 != b.u0 ? a.u0 < b.u0 : a.i < b.i; });
    auto in = [](const Quad& q, vec3 p) { const bool turn = dot(cross(q.p[1] - q.p[0], q.p[3] - q.p[0]), q.n) < 0; for (int k = 0; k < 4; k++) if ((dot(cross(q.p[(k + 1) & 3] - q.p[k], p - q.p[k]), q.n) < 0) != turn) return false; return true; };
    struct Pair { int a, b; float d, over; }; std::vector<std::vector<Pair>> found(rows.size());
    parallelFor(int(rows.size()), 256, [&](int r) {
        const Row& R = rows[size_t(r)]; const Quad& a = quads[size_t(R.i)]; const int ax = int(R.key & 7) >> 1, u = (ax + 1) % 3, v = (ax + 2) % 3; const vec3 A0 = lo[size_t(R.i)], A1 = hi[size_t(R.i)];
        for (int step = 0; step < 2; step++) {
            size_t k = step ? size_t(std::lower_bound(rows.begin(), rows.end(), R.key + 8, [](const Row& x, int64_t key) { return x.key < key; }) - rows.begin()) : size_t(r) + 1;
            for (; k < rows.size() && rows[k].key == R.key + 8 * step && rows[k].u0 < (&A1.x)[u]; k++) {
                const int j = rows[k].i; const vec3 l = vmax(A0, lo[size_t(j)]), h = vmin(A1, hi[size_t(j)]); const float du = (&h.x)[u] - (&l.x)[u], dv = (&h.x)[v] - (&l.x)[v]; if (du < 0.006f || dv < 0.006f) continue;
                const float d = ((&lo[size_t(j)].x)[ax] - (&A0.x)[ax]) * (&a.n.x)[ax]; if (std::fabs(d) > 0.02f) continue; const Quad& b = quads[size_t(j)]; int seen = 0;
                for (int g = 0; g < 49; g++) { vec3 p = a.p[0]; (&p.x)[u] = (&l.x)[u] + du * (float(g % 7) + 0.5f) / 7; (&p.x)[v] = (&l.x)[v] + dv * (float(g / 7) + 0.5f) / 7; if (in(a, p) && in(b, p) && !insideSolid(p + a.n * 0.004f)) seen++; }
                if (seen) found[size_t(r)].push_back({R.i, j, d, du * dv * float(seen) / 49});
            }
        }
    });
    int count = 0; std::vector<Pair> all; std::vector<float> room(size_t(n), 1), sink(size_t(n), 0); constexpr float SAME = 0.0012f;
    for (auto& f : found) for (auto& p : f) { if (std::fabs(p.d) < SAME) { count++; all.push_back(p); } else { float& w = room[size_t(p.d > 0 ? p.b : p.a)]; w = std::min(w, std::fabs(p.d)); } }
    if (!move) return count;
    auto plain = [&](int i) { const int t = quads[size_t(i)].tex; return t == T_CONCRETE || t == T_WHITE ? 1 : 0; };
    auto before = [&](int a, int b) { if (plain(a) != plain(b)) return plain(a) < plain(b); const float s = area[size_t(a)], t = area[size_t(b)]; if (std::fabs(s - t) > 0.001f) return s < t; return a > b; };  // a stays in front of b
    for (auto& p : all) if (!before(p.a, p.b)) std::swap(p.a, p.b);
    std::sort(all.begin(), all.end(), [&](const Pair& x, const Pair& y) { return x.a != y.a ? before(x.a, y.a) : x.b < y.b; });
    for (auto& p : all) { const float step = clampv(0.002f + 0.002f * p.over, 0.002f, 0.008f); float& s = sink[size_t(p.b)]; s = std::max(s, sink[size_t(p.a)] + step); if (room[size_t(p.b)] < 0.9f) s = std::min(s, room[size_t(p.b)] * 0.6f); }
    for (int i = 0; i < n; i++) if (sink[size_t(i)] > 0) for (auto& p : quads[size_t(i)].p) p = p - quads[size_t(i)].n * sink[size_t(i)];
    return count;
}
void World::bake(const TextureData& tex, const std::string& cachePath, const std::function<void(float, const char*)>& progress) {
    // 1. Drop faces that are completely buried in other solids.
    std::vector<uint8_t> hide(quads.size(), 0);
    parallelFor(int(quads.size()), 64, [&](int i) {
        auto& q = quads[i];
        float ls = length(q.p[1] - q.p[0]), lt = length(q.p[3] - q.p[0]);
        int ns = clampv(int(ls / 0.3f) + 2, 3, 60), nt = clampv(int(lt / 0.3f) + 2, 3, 60);
        for (int b = 0; b < nt; b++) for (int a = 0; a < ns; a++) {
            float s = lerp(0.01f, 0.99f, a / float(ns - 1)), t = lerp(0.01f, 0.99f, b / float(nt - 1));
            if (!insideSolid(lerp(lerp(q.p[0], q.p[1], s), lerp(q.p[3], q.p[2], s), t) + q.n * 0.004f)) return;
        }
        hide[i] = 1;
    });
    size_t n = 0; for (size_t i = 0; i < quads.size(); i++) if (!hide[i]) quads[n++] = quads[i];
    quads.resize(n); shared = settle(true); for (int k = 0; k < 4 && settle(true) > 0; k++) {}
    buildBVH();

    // 2. Pack one rectangle per face into lightmap pages.
    std::vector<int> idx(n); size_t texels = 0; std::vector<size_t> off(n);
    for (size_t i = 0; i < n; i++) {
        auto& q = quads[i]; idx[i] = int(i);
        float ls = std::max(length(q.p[1] - q.p[0]), length(q.p[2] - q.p[3])), lt = std::max(length(q.p[3] - q.p[0]), length(q.p[2] - q.p[1]));
        q.lw = clampv(int(std::ceil(ls * q.dens)) + 1, 2, 1400); q.lh = clampv(int(std::ceil(lt * q.dens)) + 1, 2, 1400);
        if (q.hidden) q.lw = q.lh = 3;
        off[i] = texels; texels += size_t(q.lw) * q.lh;
    }
    std::sort(idx.begin(), idx.end(), [&](int a, int b) { return quads[a].lh != quads[b].lh ? quads[a].lh > quads[b].lh : a < b; });
    int page = 0, x = 0, y = 0, row = 0;
    for (int i : idx) {
        auto& q = quads[i];
        if (x + q.lw > LM_SIZE) { x = 0; y += row; row = 0; }
        if (y + q.lh > LM_SIZE) { page++; x = y = row = 0; }
        q.page = page; q.lx = x; q.ly = y; x += q.lw; row = std::max(row, q.lh);
    }
    pages.assign(page + 1, std::vector<uint32_t>(LM_SIZE * LM_SIZE, 0)); dirPages = pages;

    Hash h; h.v(BAKE_VERSION); h.v(SUN_DIR); h.v(SUN_COLOR);
    for (auto& q : quads) { h.add(q.p, sizeof q.p); h.v(q.tint); h.v(q.tex); h.v(q.lx); h.v(q.ly); h.v(q.page); }
    for (auto& l : lights) { h.v(l.p); h.v(l.c); h.v(l.r); h.v(l.size); }
    probes.assign(size_t(PR_NX) * PR_NY * PR_NZ, {}); probeOk.assign(probes.size(), 0);
    if (!cachePath.empty()) if (FILE* f = std::fopen(cachePath.c_str(), "rb")) {
        uint64_t k = 0; bool ok = std::fread(&k, 8, 1, f) == 1 && k == h.h;
        for (auto* set : {&pages, &dirPages}) for (auto& p : *set) ok = ok && std::fread(p.data(), 4, p.size(), f) == p.size();
        ok = ok && std::fread(probes.data(), sizeof(ProbeCell), probes.size(), f) == probes.size() && std::fread(probeOk.data(), 1, probeOk.size(), f) == probeOk.size();
        std::fclose(f);
        if (ok) { progress(1, "LIGHTS ON"); return; }
    }
    std::printf("Baking light: %zu faces, %zu texels, %d pages, %zu lamps\n", n, texels, page + 1, lights.size());

    std::vector<vec3> direct(texels), indirect(texels), next(texels), dirD(texels), dirI(texels), nextD(texels); std::vector<float> open(texels, 1.f), nextO(texels, 1.f);  // light, where it comes from, how open the spot is
    std::vector<uint8_t> valid(texels, 0);
    std::vector<vec3> albedo(n);
    for (size_t i = 0; i < n; i++) albedo[i] = textureAverage(tex, quads[i].tex) * quads[i].tint * 0.92f;
    auto texelPos = [&](const Quad& q, int a, int b) {
        float ls = length(q.p[1] - q.p[0]), lt = length(q.p[3] - q.p[0]), most = q.round ? 0.03f : 0.25f, es = std::min(most, 0.035f / std::max(ls, 0.01f)), et = std::min(most, 0.035f / std::max(lt, 0.01f));
        float s = clampv(a / float(q.lw - 1), es, 1 - es), t = clampv(b / float(q.lh - 1), et, 1 - et);
        return lerp(lerp(q.p[0], q.p[1], s), lerp(q.p[3], q.p[2], s), t) + q.n * 0.02f;
    };
    // Round things catch the light with their smooth normal, so that no facets show.
    auto texelN = [&](const Quad& q, int a, int b) { if (!q.round) return q.n; const float s = a / float(q.lw - 1), t = b / float(q.lh - 1); return normalize(lerp(lerp(q.vn[0], q.vn[1], s), lerp(q.vn[3], q.vn[2], s), t)); };
    // Report progress from the calling thread only, so the loading screen can draw.
    auto run = [&](float p0, float p1, const char* label, const std::function<void(int)>& fn) {
        const int parts = 24; int per = int((n + parts - 1) / parts);
        for (int k = 0; k < parts; k++) {
            int a = k * per, c = std::min(int(n), a + per) - a; if (c <= 0) break;
            parallelFor(c, 8, [&](int i) { fn(a + i); });
            progress(lerp(p0, p1, (k + 1) / float(parts)), label);
        }
    };
    vec3 sa, sb; basis(SUN_DIR, sa, sb);
    auto lightAt = [&](vec3 p, vec3 nrm, const std::vector<int>* list, Rng& rng, int samples, vec3* from = nullptr) {
        vec3 sum; int cnt = list ? int(list->size()) : int(lights.size());
        for (int k = 0; k < cnt; k++) {
            const Light& l = lights[list ? (*list)[k] : k]; vec3 d = l.p - p; float d2 = dot(d, d);
            if (d2 > l.r * l.r) continue;
            float dist = std::sqrt(d2), nl = dot(nrm, d) / std::max(dist, 1e-3f); if (nl <= 0) continue;
            float vis = 0;
            for (int j = 0; j < samples; j++) { vec3 e = d + rng.dir() * l.size; float el = length(e); if (!occluded(p, e / el, el - 0.12f)) vis += 1; }
            if (vis > 0) { vec3 c = l.c * (nl * attenuate(d2, l.r) * vis / samples); sum += c; if (from) *from += d * (lum(c) / std::max(dist, 1e-3f)); }
        }
        float nl = dot(nrm, SUN_DIR);
        if (nl > 0) { float vis = 0; for (int j = 0; j < samples; j++) { vec3 d = normalize(SUN_DIR + sa * rng.range(-0.025f, 0.025f) + sb * rng.range(-0.012f, 0.012f)); if (!occluded(p, d, 400)) vis += 1; } vec3 c = SUN_COLOR * (nl * vis / samples); sum += c; if (from) *from += SUN_DIR * lum(c); }
        return sum;
    };
    run(0, 0.35f, "SWITCHING ON THE LAMPS", [&](int i) {
        auto& q = quads[i]; Rng rng(i + 1); std::vector<int> list;
        vec3 lo = q.p[0], hi = q.p[0]; for (auto& p : q.p) { lo = vmin(lo, p); hi = vmax(hi, p); }
        for (size_t k = 0; k < lights.size(); k++) { auto& l = lights[k]; vec3 c = vmin(vmax(l.p, lo), hi) - l.p; if (dot(c, c) < l.r * l.r && (q.round || dot(q.n, l.p - q.p[0]) > -0.2f)) list.push_back(int(k)); }
        for (int b = 0; b < q.lh; b++) for (int a = 0; a < q.lw; a++) {
            size_t o = off[i] + size_t(b) * q.lw + a; vec3 p = texelPos(q, a, b);
            if (insideSolid(p)) continue;
            valid[o] = 1; direct[o] = lightAt(p, texelN(q, a, b), &list, rng, 6, &dirD[o]);
        }
    });
    auto radiance = [&](const RayHit& rh, vec3 p) {
        const Quad& q = quads[rh.quad]; vec3 e = q.p[1] - q.p[0], f = q.p[3] - q.p[0], r = p - q.p[0];
        int a = clampv(int(dot(r, e) / dot(e, e) * (q.lw - 1) + 0.5f), 0, q.lw - 1), b = clampv(int(dot(r, f) / dot(f, f) * (q.lh - 1) + 0.5f), 0, q.lh - 1);
        size_t o = off[rh.quad] + size_t(b) * q.lw + a; return (direct[o] + indirect[o]) * albedo[rh.quad];
    };
    for (int pass = 0; pass < 2; pass++) {
        int rays = pass ? 56 : 20;
        run(pass ? 0.5f : 0.35f, pass ? 0.9f : 0.5f, pass ? "HANGING THE MOON" : "BOUNCING LIGHT", [&](int i) {
            auto& q = quads[i]; Rng rng(i * 7 + pass * 131 + 3); vec3 ta, tb; basis(q.n, ta, tb);
            for (int b = 0; b < q.lh; b++) for (int a = 0; a < q.lw; a++) {
                size_t o = off[i] + size_t(b) * q.lw + a; if (!valid[o]) continue;
                if (q.round) basis(texelN(q, a, b), ta, tb); const vec3 up = texelN(q, a, b); vec3 p = texelPos(q, a, b), sum, from; float jit = rng.f(), shut = 0;
                for (int k = 0; k < rays; k++) {
                    float u = (k + rng.f()) / rays, v = 2 * PI * (k * 0.61803399f + jit), r = std::sqrt(u);
                    vec3 d = ta * (r * std::cos(v)) + tb * (r * std::sin(v)) + up * std::sqrt(1 - u); RayHit rh;
                    vec3 c; if (raycast(p, d, 300, rh)) { c = radiance(rh, p + d * rh.t); shut += 1 - smooth(0, 1.3f, rh.t); } else c = skyColor(d) * SKY_BOOST;
                    sum += c; from += d * lum(c);
                }
                next[o] = sum / float(rays); nextD[o] = from / float(rays); nextO[o] = 1 - shut / rays;
            }
        });
        // Smooth the noisy bounce light inside each face, ignoring buried texels.
        run(pass ? 0.9f : 0.5f, pass ? 0.92f : 0.5f, "POLISHING CHROME", [&](int i) {
            auto& q = quads[i]; size_t m = size_t(q.lw) * q.lh; std::vector<vec3> t(m), td(m); std::vector<float> to(m);
            for (int it = 0; it < 3; it++) {
                for (int b = 0; b < q.lh; b++) for (int a = 0; a < q.lw; a++) {
                    vec3 s, sd; float w = 0, so = 0;
                    for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) {
                        int c = a + x, d = b + y; if (c < 0 || d < 0 || c >= q.lw || d >= q.lh) continue;
                        size_t o = off[i] + size_t(d) * q.lw + c; if (!valid[o]) continue;
                        float k = (x ? 1.f : 2.f) * (y ? 1.f : 2.f); s += next[o] * k; sd += nextD[o] * k; so += nextO[o] * k; w += k;
                    }
                    size_t e = size_t(b) * q.lw + a; t[e] = w > 0 ? s / w : vec3{}; td[e] = w > 0 ? sd / w : vec3{}; to[e] = w > 0 ? so / w : 1;
                }
                std::copy(t.begin(), t.end(), next.begin() + off[i]); std::copy(td.begin(), td.end(), nextD.begin() + off[i]); if (it == 0) std::copy(to.begin(), to.end(), nextO.begin() + off[i]);
            }
        });
        indirect = next; dirI = nextD; open = nextO;
    }
    // Fill buried texels from their neighbours so bilinear filtering never pulls in black, then store.
    run(0.92f, 0.95f, "POLISHING CHROME", [&](int i) {
        auto& q = quads[i]; struct T { vec3 c, d; float o; }; std::vector<T> c(size_t(q.lw) * q.lh); std::vector<uint8_t> ok(c.size());
        for (size_t k = 0; k < c.size(); k++) { size_t o = off[i] + k; c[k] = {direct[o] + indirect[o], dirD[o] + dirI[o], open[o]}; ok[k] = valid[o]; }
        for (int it = 0; it < 4; it++) {
            auto c2 = c; auto ok2 = ok;
            for (int b = 0; b < q.lh; b++) for (int a = 0; a < q.lw; a++) {
                if (ok[size_t(b) * q.lw + a]) continue;
                T s{{}, {}, 0}; float w = 0;
                for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) { int e = a + x, d = b + y; if (e < 0 || d < 0 || e >= q.lw || d >= q.lh || !ok[size_t(d) * q.lw + e]) continue; const T& t = c[size_t(d) * q.lw + e]; s.c += t.c; s.d += t.d; s.o += t.o; w++; }
                if (w > 0) { c2[size_t(b) * q.lw + a] = {s.c / w, s.d / w, s.o / w}; ok2[size_t(b) * q.lw + a] = 1; }
            }
            c.swap(c2); ok.swap(ok2);
        }
        auto b8 = [](float v) { return uint32_t(sat(v) * 255 + 0.5f); };
        for (int b = 0; b < q.lh; b++) for (int a = 0; a < q.lw; a++) { const T& t = c[size_t(b) * q.lw + a]; size_t o = size_t(q.ly + b) * LM_SIZE + q.lx + a; pages[q.page][o] = packRGB9E5(t.c + FLOOR); vec3 d = t.d / std::max(lum(t.c), 1e-5f); float l = length(d); if (l > 1) d = d / l; dirPages[q.page][o] = b8(d.x * 0.5f + 0.5f) | b8(d.y * 0.5f + 0.5f) << 8 | b8(d.z * 0.5f + 0.5f) << 16 | b8(t.o) << 24; }
    });
    // Light probes for everything that moves.
    static const vec3 AX[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    for (int yy = 0; yy < PR_NY; yy++) {
        parallelFor(PR_NZ * PR_NX, 16, [&](int k) {
            size_t o = size_t(yy) * PR_NZ * PR_NX + k; vec3 p{PR_X0 + (k % PR_NX) * PR_STEP, PR_Y0 + yy * PR_STEP, PR_Z0 + (k / PR_NX) * PR_STEP};
            if (insideSolid(p)) return;
            probeOk[o] = 1; Rng rng(uint32_t(o) + 99); vec3 acc[6]; float w[6] = {0};
            for (int r = 0; r < 64; r++) {
                vec3 d = rng.dir(), c; RayHit rh; if (raycast(p, d, 300, rh)) c = radiance(rh, p + d * rh.t); else c = skyColor(d) * SKY_BOOST;
                for (int a = 0; a < 6; a++) { float q = dot(d, AX[a]); if (q > 0) { acc[a] += c * q; w[a] += q; } }
            }
            for (int a = 0; a < 6; a++) { vec3 c = acc[a] / std::max(w[a], 1e-3f) + lightAt(p, AX[a], nullptr, rng, 1) + FLOOR * 1.4f; for (int j = 0; j < 3; j++) probes[o].c[a][j] = c[j]; }
        });
        progress(lerp(0.95f, 1.0f, (yy + 1) / float(PR_NY)), "WAKING THE NEIGHBOURS");
    }
    if (!cachePath.empty()) if (FILE* f = std::fopen(cachePath.c_str(), "wb")) {
        bool ok = std::fwrite(&h.h, 8, 1, f) == 1;
        for (auto* set : {&pages, &dirPages}) for (auto& p : *set) ok = ok && std::fwrite(p.data(), 4, p.size(), f) == p.size();
        ok = ok && std::fwrite(probes.data(), sizeof(ProbeCell), probes.size(), f) == probes.size() && std::fwrite(probeOk.data(), 1, probeOk.size(), f) == probeOk.size();
        std::fclose(f); if (!ok) std::remove(cachePath.c_str());
    }
}

void World::ambientAt(vec3 p, vec3 out[6]) const {
    float fx = clampv((p.x - PR_X0) / PR_STEP, 0.f, PR_NX - 1.001f), fy = clampv((p.y - PR_Y0) / PR_STEP, 0.f, PR_NY - 1.001f), fz = clampv((p.z - PR_Z0) / PR_STEP, 0.f, PR_NZ - 1.001f);
    int x = int(fx), y = int(fy), z = int(fz); fx -= x; fy -= y; fz -= z;
    float tw = 0; for (int a = 0; a < 6; a++) out[a] = {0, 0, 0};
    if (probes.empty()) { for (int a = 0; a < 6; a++) out[a] = {0.5f, 0.5f, 0.5f}; return; }
    for (int k = 0; k < 8; k++) {
        int a = x + (k & 1), b = y + ((k >> 1) & 1), c = z + (k >> 2);
        size_t o = (size_t(b) * PR_NZ + c) * PR_NX + a; if (!probeOk[o]) continue;
        float w = ((k & 1) ? fx : 1 - fx) * (((k >> 1) & 1) ? fy : 1 - fy) * ((k >> 2) ? fz : 1 - fz) + 0.001f;
        // Ignore probes on the other side of a wall.
        vec3 pp{PR_X0 + a * PR_STEP, PR_Y0 + b * PR_STEP, PR_Z0 + c * PR_STEP}, d = pp - p; float l = length(d);
        if (l > 0.1f && occluded(p, d / l, l)) w *= 0.02f;
        tw += w; for (int i = 0; i < 6; i++) for (int j = 0; j < 3; j++) out[i][j] += probes[o].c[i][j] * w;
    }
    if (tw > 0) for (int i = 0; i < 6; i++) out[i] = out[i] / tw; else for (int i = 0; i < 6; i++) out[i] = {0.12f, 0.11f, 0.13f};
}
