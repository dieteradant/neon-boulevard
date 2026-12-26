// Reads the photo-scanned surfaces. The JPG reader knows only what those files use: baseline, 8 bit, grey or colour.
#include "scans.h"
#include "textures.h"
#include <cstdio>

namespace {
struct Huff { uint8_t len[17] = {}, sym[256] = {}; int lo[18] = {}, at[17] = {}; bool ok = false; };
struct Comp { int id = 0, h = 1, v = 1, q = 0, dc = 0, ac = 0, last = 0, w = 0, rows = 0; std::vector<uint8_t> px; };
struct Reader {
    const std::vector<uint8_t>& b; size_t i = 0; uint32_t bits = 0; int n = 0; bool bad = false;
    explicit Reader(const std::vector<uint8_t>& d) : b(d) {}
    int bit() {
        if (!n) { uint8_t c = 0; if (i < b.size()) { c = b[i]; if (c == 0xFF) { if (i + 1 < b.size() && b[i + 1] == 0) i += 2; else c = 0, bad = i + 1 >= b.size(); } else i++; } else bad = true; bits = c; n = 8; }
        return (bits >> --n) & 1;
    }
    int get(int k) { int v = 0; while (k-- > 0) v = v * 2 + bit(); return v; }
    int value(int k) { if (!k) return 0; const int v = get(k); return v < (1 << (k - 1)) ? v - (1 << k) + 1 : v; }
    int code(const Huff& t) { int c = 0; for (int l = 1; l <= 16; l++) { c = c * 2 + bit(); if (t.len[l] && c - t.lo[l] >= 0 && c - t.lo[l] < t.len[l]) return t.sym[(t.at[l] + c - t.lo[l]) & 255]; } bad = true; return 0; }
};
constexpr uint8_t ZIG[64] = {0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5, 12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28, 35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63};
struct Waves { float c[8][8]; Waves() { for (int x = 0; x < 8; x++) for (int u = 0; u < 8; u++) c[x][u] = (u ? 0.5f : 0.35355339f) * std::cos((2 * x + 1) * u * PI / 16); } };
void unwave(const float* in, uint8_t* out, int stride) {
    static const Waves W; float t[64];
    for (int v = 0; v < 8; v++) for (int x = 0; x < 8; x++) { float s = 0; for (int u = 0; u < 8; u++) s += W.c[x][u] * in[v * 8 + u]; t[v * 8 + x] = s; }
    for (int x = 0; x < 8; x++) for (int y = 0; y < 8; y++) { float s = 128.5f; for (int v = 0; v < 8; v++) s += W.c[y][v] * t[v * 8 + x]; out[y * stride + x] = uint8_t(clampv(s, 0.f, 255.f)); }
}
std::string folder;

// One picture made to fit: `size` pixels hold the photo `times` times. Averages when it shrinks, blends when it grows.
void fit(const Jpeg& j, int part, std::vector<vec3>& out) {
    out.resize(size_t(part) * part); const float sx = float(j.w) / part, sy = float(j.h) / part;
    for (int y = 0; y < part; y++) for (int x = 0; x < part; x++) {
        const int nx = std::max(1, int(std::ceil(sx))), ny = std::max(1, int(std::ceil(sy))); vec3 s;
        for (int b = 0; b < ny; b++) for (int a = 0; a < nx; a++) {
            float fx = (x + (a + 0.5f) / nx) * sx - 0.5f, fy = (y + (b + 0.5f) / ny) * sy - 0.5f; const int xi = int(std::floor(fx)), yi = int(std::floor(fy)); fx -= xi; fy -= yi;
            auto P = [&](int u, int v) { const uint8_t* q = &j.rgb[(size_t((v % j.h + j.h) % j.h) * j.w + (u % j.w + j.w) % j.w) * 3]; return vec3{q[0] / 255.f, q[1] / 255.f, q[2] / 255.f}; };
            s += lerp(lerp(P(xi, yi), P(xi + 1, yi), fx), lerp(P(xi, yi + 1), P(xi + 1, yi + 1), fx), fy);
        }
        out[size_t(y) * part + x] = s / float(nx * ny);
    }
}

ScanUse useOf(int id) {
    //                            name                 times swap  grain slope relief hue light loose
    switch (id) {
    case T_ASPHALT:        return {"asphalt_02",              1, true,  1.0f, 1.3f, 1.6f, 0.6f, 1.00f, false};
    case T_SIDEWALK:       return {"gravel_concrete_03",      2, false, 1.0f, 1.4f};
    case T_CONCRETE:       return {"concrete_wall_007",       2, true,  1.0f, 1.2f, 0, 0.6f, 1.00f, true};
    case T_CONCRETE_PANEL: return {"concrete_wall_007",       2, false, 1.0f, 0.6f};
    case T_CINDER:         return {"gravel_concrete_03",      2, false, 0.7f, 0.6f};
    case T_BRICK_RED:      return {"brick_wall_006",          1, true,  1.0f, 1.0f, 2.6f, 0.35f, 0.95f, false};
    case T_BRICK_TAN:      return {"factory_brick",           3, true,  1.0f, 1.0f, 2.2f, 0.6f, 1.00f, false};
    case T_BRICK_DARK:     return {"red_brick_03",            4, true,  1.0f, 1.0f, 2.2f, 0.4f, 1.00f, false};
    case T_STONE:          return {"concrete_brick_wall_001", 2, true,  1.1f, 1.2f, 3.0f, 0.5f, 1.00f, false};
    case T_STUCCO:         return {"white_stucco",            2, false, 1.2f, 1.6f};
    case T_PLASTER:        return {"painted_plaster_wall",    2, true,  1.2f, 1.2f, 0, 0.7f, 1.00f, true};
    case T_WALLPAPER: case T_WALLPAPER2: return {"painted_plaster_wall", 2, false, 0.9f, 0.7f};
    case T_WOOD_FLOOR:     return {"wood_floor_worn",         2, true,  1.0f, 1.0f, 0.8f, 0.6f, 0.95f, false};
    case T_WOOD_PLANK:     return {"weathered_planks",        2, true,  1.0f, 1.1f, 1.6f, 0.5f, 0.85f, false};
    case T_WOOD_PANEL:     return {"dark_wood",               2, false, 0.45f, 0.35f, 0, 0, 1, false, 0, true};
    case T_WOOD_DARK:      return {"dark_wood",               2, true,  1.0f, 1.0f, 0, 0.6f, 1.00f, false};
    case T_DOOR_WOOD: return {"dark_wood",      2, false, 0.7f, 0.7f, 0, 0, 1, false, 0, true};
    case T_CRATE:          return {"weathered_planks",        2, false, 0.7f, 0.7f, 0, 0, 1, false, 0, true};
    case T_METAL: case T_METAL_DARK: case T_DOOR_METAL: case T_BARREL: return {"blue_metal_plate", 2, false, 0.9f, 0.8f};
    case T_CORRUGATED:     return {"corrugated_iron_02",      2, true,  1.0f, 1.0f, 4.0f, 0.6f, 1.00f, false};
    case T_SHUTTER:        return {"painted_metal_shutter",   2, true,  1.0f, 1.0f, 3.0f, 0.6f, 1.00f, false};
    case T_RUST:           return {"rusty_metal_02",          2, true,  1.0f, 1.0f, 0, 0.7f, 1.00f, true};
    case T_DIAMOND:        return {"metal_plate",             4, true,  1.0f, 0.9f, 1.2f, 0.3f, 0.80f, false};
    case T_LINO:           return {"worn_tile_floor",         3, true,  0.8f, 1.0f, 0, 0.7f, 0.90f, false, 4};
    case T_TILE_CHECK: case T_TILE_WHITE: case T_TILE_SUBWAY: case T_COUNTER: return {"concrete_floor_worn_001", 1, false, 0.9f, 0.5f};
    case T_ROOF_GRAVEL:    return {"gravel_concrete_03",      2, true,  1.2f, 2.0f, 2.6f, 0.6f, 1.90f, false};
    case T_ROOF_TAR: return {"gravel_concrete_03", 2, false, 1.0f, 1.5f};
    case T_CARPET_CINEMA: case T_CARPET_ARCADE: case T_CARPET_GREY: case T_CARPET_HOTEL: case T_CARPET_BLUE: return {"dirty_carpet", 4, false, 0.5f, 0.7f};
    case T_LEATHER_RED:    return {"brown_leather",           4, false, 1.0f, 1.2f};
    case T_FABRIC:         return {"denim_fabric_05",         1, false, 1.0f, 1.1f};
    case T_SEAT_RED: case T_CURTAIN: return {"velour_velvet",  4, false, 0.9f, 1.0f};
    case T_LEATHER:        return {"brown_leather",           1, false, 0.9f, 1.0f};
    case T_PALM_BARK:      return {"palm_tree_bark",          2, true,  1.0f, 1.2f, 3.0f, 0.4f, 0.90f, false};
    case T_FAC_CONCRETE: case T_FAC_TAN: case T_FAC_DECO: return {"concrete_wall_007", 2, false, 0.9f, 0.9f};
    case T_FAC_BRICK:      return {"concrete_floor_worn_001", 1, false, 0.8f, 0.5f};
    default: return {};
    }
}
float bump3(float t) { return t * t * (3 - 2 * t); }
}  // namespace

bool readJpeg(const std::string& file, Jpeg& out) {
    std::vector<uint8_t> b; { FILE* f = std::fopen(file.c_str(), "rb"); if (!f) return false; std::fseek(f, 0, SEEK_END); const long n = std::ftell(f); std::fseek(f, 0, SEEK_SET); if (n > 0 && n < 64000000) { b.resize(size_t(n)); if (std::fread(b.data(), 1, b.size(), f) != b.size()) b.clear(); } std::fclose(f); }
    if (b.size() < 4 || b[0] != 0xFF || b[1] != 0xD8) return false;
    uint16_t q[4][64] = {}; Huff dc[4], ac[4]; std::vector<Comp> cs; int W = 0, H = 0, hm = 1, vm = 1; size_t i = 2;
    while (i + 4 <= b.size()) {
        if (b[i] != 0xFF) { i++; continue; } const int m = b[i + 1]; if (m == 0xFF) { i++; continue; } if (m == 0xD9) return false;
        const size_t len = size_t(b[i + 2]) << 8 | b[i + 3], s = i + 4, e = i + 2 + len; if (len < 2 || e > b.size()) return false;
        if (m == 0xDB) { size_t k = s; while (k < e) { const int t = b[k] & 3, wide = b[k] >> 4; k++; if (k + (wide ? 128 : 64) > e) return false; for (int z = 0; z < 64; z++) { q[t][ZIG[z]] = wide ? uint16_t(b[k] << 8 | b[k + 1]) : b[k]; k += wide ? 2 : 1; } } }
        else if (m == 0xC4) { size_t k = s; while (k + 17 <= e) { Huff& t = (b[k] >> 4 ? ac : dc)[b[k] & 3]; t = Huff(); int n = 0, code = 0; for (int l = 1; l <= 16; l++) { t.len[l] = b[k + l]; t.at[l] = n; t.lo[l] = code; n += t.len[l]; code = (code + t.len[l]) * 2; } k += 17; if (n > 256 || k + n > e) return false; for (int z = 0; z < n; z++) t.sym[z] = b[k + z]; k += n; t.ok = true; } }
        else if (m == 0xC0 || m == 0xC1) {
            if (e < s + 6 || b[s] != 8) return false; H = b[s + 1] << 8 | b[s + 2]; W = b[s + 3] << 8 | b[s + 4]; const int n = b[s + 5]; if (W < 8 || H < 8 || W > 8192 || H > 8192 || (n != 1 && n != 3) || s + 6 + n * 3 > e) return false;
            cs.assign(n, {}); for (int c = 0; c < n; c++) { Comp& o = cs[c]; o.id = b[s + 6 + c * 3]; o.h = b[s + 7 + c * 3] >> 4; o.v = b[s + 7 + c * 3] & 15; o.q = b[s + 8 + c * 3] & 3; if (o.h < 1 || o.h > 2 || o.v < 1 || o.v > 2) return false; hm = std::max(hm, o.h); vm = std::max(vm, o.v); }
        } else if (m == 0xC2 || (m == 0xDD && len >= 4 && (b[s] || b[s + 1]))) return false;  // progressive files and restart marks are not used here
        else if (m == 0xDA) {
            if (cs.empty() || e < s + 1 || b[s] != cs.size() || s + 1 + cs.size() * 2 > e) return false; for (size_t c = 0; c < cs.size(); c++) for (auto& o : cs) if (o.id == b[s + 1 + c * 2]) { o.dc = b[s + 2 + c * 2] >> 4 & 3; o.ac = b[s + 2 + c * 2] & 3; }
            if (cs.size() == 1) cs[0].h = cs[0].v = hm = vm = 1;
            const int mx = (W + 8 * hm - 1) / (8 * hm), my = (H + 8 * vm - 1) / (8 * vm); for (auto& o : cs) { o.w = mx * o.h * 8; o.rows = my * o.v * 8; o.px.resize(size_t(o.w) * o.rows); if (!dc[o.dc].ok || !ac[o.ac].ok) return false; }
            Reader r(b); r.i = e;
            for (int y = 0; y < my; y++) for (int x = 0; x < mx; x++) for (auto& o : cs) for (int v = 0; v < o.v; v++) for (int h = 0; h < o.h; h++) {
                float f[64] = {}; const int t = r.code(dc[o.dc]); if (t > 15) return false; o.last += r.value(t); f[0] = float(o.last) * q[o.q][0];
                for (int k = 1; k < 64; k++) { const int c = r.code(ac[o.ac]), run = c >> 4, sz = c & 15; if (!sz) { if (run < 15) break; k += 15; continue; } k += run; if (k > 63) return false; f[ZIG[k]] = float(r.value(sz)) * q[o.q][ZIG[k]]; }
                unwave(f, &o.px[size_t((y * o.v + v) * 8) * o.w + (x * o.h + h) * 8], o.w); if (r.bad) return false;
            }
            out.w = W; out.h = H; out.rgb.resize(size_t(W) * H * 3);
            for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
                float c[3] = {0, 128, 128}; for (size_t k = 0; k < cs.size(); k++) { const Comp& o = cs[k]; if (o.h == hm && o.v == vm) c[k] = o.px[size_t(y) * o.w + x]; else { float fx = (x + 0.5f) * o.h / hm - 0.5f, fy = (y + 0.5f) * o.v / vm - 0.5f; const int xi = int(std::floor(fx)), yi = int(std::floor(fy)); fx -= xi; fy -= yi; auto P = [&](int u, int w) { return float(o.px[size_t(clampv(w, 0, o.rows - 1)) * o.w + clampv(u, 0, o.w - 1)]); }; c[k] = lerp(lerp(P(xi, yi), P(xi + 1, yi), fx), lerp(P(xi, yi + 1), P(xi + 1, yi + 1), fx), fy); } }
                const float cb = c[1] - 128, cr = c[2] - 128; uint8_t* p = &out.rgb[(size_t(y) * W + x) * 3]; auto u8 = [](float v) { return uint8_t(clampv(v + 0.5f, 0.f, 255.f)); };
                p[0] = u8(c[0] + 1.402f * cr); p[1] = u8(c[0] - 0.344136f * cb - 0.714136f * cr); p[2] = u8(c[0] + 1.772f * cb);
            }
            return true;
        }
        i = e;
    }
    return false;
}

void scanFolder(const std::string& dir) { folder = dir; }
bool scanned(int tex) { const ScanUse u = useOf(tex); if (!u.name || folder.empty()) return false; FILE* f = std::fopen((folder + "/" + u.name + ".jpg").c_str(), "rb"); if (f) std::fclose(f); return f != nullptr; }

bool loadScan(int tex, int size, Scan& s) {
    s.use = useOf(tex); if (!s.use.name || folder.empty()) return false; const std::string base = folder + "/" + s.use.name;
    Jpeg c, n, a, h; if (!readJpeg(base + ".jpg", c) || !readJpeg(base + "_n.jpg", n) || !readJpeg(base + "_a.jpg", a) || !readJpeg(base + "_h.jpg", h)) return false;
    const int part = size / s.use.times; std::vector<vec3> C, G, A, D; fit(c, part, C); fit(n, part, G); fit(a, part, A); fit(h, part, D); std::vector<ScanDot> one(C.size()); float lo = 9, hi = -9; for (auto& d : D) { lo = std::min(lo, d.x); hi = std::max(hi, d.x); }
    for (size_t i = 0; i < one.size(); i++) { ScanDot& o = one[i]; const vec3 g = G[i] * 2.f - vec3{1, 1, 1}; const float z = std::max(g.z, 0.25f); o.c = C[i]; o.dx = -g.x / z; o.dy = g.y / z; o.ao = A[i].x; o.r = A[i].y; o.m = A[i].z; o.h = (D[i].x - lo) / std::max(0.02f, hi - lo); s.mean += o.c; s.rough += o.r; }
    if (s.use.turn) { std::vector<ScanDot> t(one.size()); for (int y = 0; y < part; y++) for (int x = 0; x < part; x++) { ScanDot o = one[size_t(x) * part + y]; std::swap(o.dx, o.dy); t[size_t(y) * part + x] = o; } one.swap(t); }
    s.mean = s.mean / float(one.size()); s.rough = (s.rough - 0.8f) / float(one.size()); s.lum = std::max(0.02f, dot(s.mean, {0.3f, 0.59f, 0.11f})); s.size = size; s.p.resize(size_t(size) * size);
    for (int y = 0; y < size; y++) for (int x = 0; x < size; x++) {
        auto at = [&](int u, int v) -> const ScanDot& { return one[size_t(((v % part) + part) % part) * part + ((u % part) + part) % part]; }; ScanDot o = at(x, y);
        if (s.use.cells) { const int n = s.use.cells * s.use.times, cx = x * n / size, cy = y * n / size; const float px = float(size) / n; const uint32_t r = hash2(cx, cy, 900u + uint32_t(tex)); float lx = x + 0.5f - cx * px, ly = y + 0.5f - cy * px; const bool fx = r & 1, fy = r & 2; if (fx) lx = px - lx; if (fy) ly = px - ly; o = at(int(((r >> 4) % s.use.cells) * px + lx), int(((r >> 9) % s.use.cells) * px + ly)); if (fx) o.dx = -o.dx; if (fy) o.dy = -o.dy; }
        if (s.use.loose) { // big soft patches of a second copy, shifted; contrast is put back where the two mix
            const float u = 2 * PI * x / size, v = 2 * PI * y / size; const float k = bump3(sat((std::sin(u + 1.3f * std::sin(v)) + std::sin(2 * v + 1.7f * std::cos(u) + 1) + 0.6f * std::sin(3 * u - v + 2)) * 0.9f + 0.5f)); const ScanDot& w = at(x + part * 3 / 7, y + part * 5 / 11); const float back = 1 / std::sqrt(k * k + (1 - k) * (1 - k));
            auto mix = [&](float p, float q, float mean) { return mean + (lerp(p, q, k) - mean) * back; }; o.c = {mix(o.c.x, w.c.x, s.mean.x), mix(o.c.y, w.c.y, s.mean.y), mix(o.c.z, w.c.z, s.mean.z)}; o.dx = lerp(o.dx, w.dx, k) * back; o.dy = lerp(o.dy, w.dy, k) * back; o.r = lerp(o.r, w.r, k); o.ao = lerp(o.ao, w.ao, k); o.h = lerp(o.h, w.h, k); }
        s.p[size_t(y) * size + x] = o;
    }
    return true;
}
